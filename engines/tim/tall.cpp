/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "common/system.h"
#include "common/util.h"
#include "engines/util.h"
#include "graphics/paletteman.h"

#include "tim/tall.h"
#include "tim/touch.h"

namespace Tim {

/** The bar that shows which part of the board there is, and how much room there is to press it. */
static const int kBarHeight = 10;
static const int kBarRoom = 26;

/** A finger that went further than this at once, or a while ago, is another one. */
static const int kOneFinger = 60;
static const uint32 kSameFinger = 150;

/** How near the edge something is carried for the board to move, and how fast it goes. */
static const int kEdge = 28;
static const int kEdgeStep = 6;

/** There is some room round what is shown by itself. */
static const int kMargin = 6;

/** The bottom of the screen is where some devices have a bar of their own. */
static const int kRoomBelow = 12;

/** How near the board may be looked at. As it was drawn it looks best, so that is easy to come by. */
static const float kNearest = 2.5f;
static const float kAsItWas = 0.07f;

TallScreen::TallScreen(Touch &touch, int width, int height, const Graphics::PixelFormat &format) : _touch(touch), _fullWidth(width), _fullHeight(height), _format(format),
	_width(width), _height(height), _density(1), _nextBackdrop(nullptr), _backdrop(nullptr), _nextFixed(0), _nextWidth(kWidth), _below(0), _zoom(1), _left(0), _top(0), _wasTall(false), _pinchTime(0),
	_lastTime(0), _down(false), _downOnBoard(false), _moved(false), _sliding(false) {
}

TallScreen::~TallScreen() {
	_picture.free();
	_behind.free();
}

bool TallScreen::isTall() const {
	return g_system->getOverlayHeight() > g_system->getOverlayWidth();
}

void TallScreen::showArea(const Common::Rect &area) {
	_next.clear();
	_nextBoard = Common::Rect();
	_nextArea = area;
}

void TallScreen::showPieces(int width) {
	showArea(Common::Rect());
	_nextWidth = width;
	_below = 0;
}

void TallScreen::showBoard(const Common::Rect &board, int fixed) {
	_next.clear();
	_nextBoard = board;
	_nextFixed = fixed;
	_nextWidth = kWidth;
	_below = board.height() + kBarRoom;
}

void TallScreen::add(const Common::Rect &from, int x, int y) {
	add(from, Common::Rect(x, y, x + from.width(), y + from.height()), from);
}

void TallScreen::add(const Common::Rect &from, const Common::Rect &to, const Common::Rect &target) {
	_next.push_back(Piece(from, to, target));
	_below = MAX<int>(_below, to.bottom);
}

void TallScreen::add(const Graphics::Surface &picture, const Common::Rect &target, int x, int y) {
	add(Common::Rect(picture.w, picture.h), Common::Rect(x, y, x + picture.w, y + picture.h), target);
	_next.back().picture = &picture;
}

void TallScreen::addRow(const Common::Array<Common::Rect> &pieces, const Common::Rect &room) {
	addRow(pieces, pieces, room);
}

void TallScreen::addRow(const Common::Array<Common::Rect> &pieces, const Common::Array<Common::Rect> &targets, const Common::Rect &room) {
	int across = 0;
	int highest = 0;

	for (uint i = 0; i < pieces.size(); i++) {
		across += pieces[i].width();
		highest = MAX<int>(highest, pieces[i].height());
	}

	if (!across || !highest)
		return;

	// All of them by the same.
	int part = across;
	int whole = across;

	if (part > room.width())
		part = room.width();

	if (highest * part > room.height() * whole) {
		part = room.height();
		whole = highest;
	}

	const int gap = MAX<int>(0, room.width() - across * part / whole) / (pieces.size() + 1);
	int x = room.left + gap;

	for (uint i = 0; i < pieces.size(); i++) {
		const int width = MAX(1, pieces[i].width() * part / whole);
		const int height = MAX(1, pieces[i].height() * part / whole);
		const int y = room.top + (room.height() - height) / 2;

		add(pieces[i], Common::Rect(x, y, x + width, y + height), targets[i]);
		x += width + gap;
	}
}

void TallScreen::resize(int width, int height, int density) {
	if (width == _width && height == _height && density == _density)
		return;

	if (_format.bytesPerPixel == 1) {
		byte palette[256 * 3];

		g_system->getPaletteManager()->grabPalette(palette, 0, 256);
		initGraphics(width * density, height * density);
		g_system->getPaletteManager()->setPalette(palette, 0, 256);
	} else {
		initGraphics(width * density, height * density, &_format);
	}

	_width = width;
	_height = height;
	_density = density;
}

float TallScreen::zoom() const {
	return _zoom > 1 - kAsItWas && _zoom < 1 + kAsItWas ? 1 : _zoom;
}

void TallScreen::scrollTo(float x, float y) {
	const float scale = zoom();
	const int width = CLIP<int>((int)(_view.width() / scale + 0.5f), 1, _board.width());
	const int height = CLIP<int>((int)(_view.height() / scale + 0.5f), 1, _board.height());

	_left = CLIP<float>(x, 0, _board.width() - width);
	_top = CLIP<float>(y, 0, _board.height() - height);
	_from = Common::Rect(width, height);
	_from.translate(_board.left + (int)_left, _board.top + (int)_top);

	// Where it is smaller than what there is for it, it goes in the middle.
	_to = Common::Rect(MIN<int>(_view.width(), (int)(width * scale + 0.5f)), MIN<int>(_view.height(), (int)(height * scale + 0.5f)));
	_to.translate(_view.left + (_view.width() - _to.width()) / 2, _view.top + (_view.height() - _to.height()) / 2);
}

void TallScreen::pinch(const Common::Point &at, float by) {
	const uint32 now = g_system->getMillis();
	const Common::Point last = now - _pinchTime < kSameFinger ? _pinchedAt : at;
	const float was = zoom();
	const float farthest = MIN(1.0f, MIN((float)_view.width() / _board.width(), (float)_view.height() / _board.height()));

	// What is between the fingers stays there.
	const float x = _left + (last.x - _to.left) / was;
	const float y = _top + (last.y - _to.top) / was;

	_zoom = CLIP(_zoom * by, farthest, kNearest);
	scrollTo(_left, _top);
	scrollTo(x - (at.x - _to.left) / zoom(), y - (at.y - _to.top) / zoom());

	_pinchedAt = _last = at;
	_pinchTime = _lastTime = now;
}

Common::Point TallScreen::onBoard(const Common::Point &at) const {
	return Common::Point(_from.left + (CLIP<int>(at.x, _to.left, _to.right - 1) - _to.left) * _from.width() / _to.width(),
						 _from.top + (CLIP<int>(at.y, _to.top, _to.bottom - 1) - _to.top) * _from.height() / _to.height());
}

Common::Rect TallScreen::bar() const {
	return Common::Rect(kMargin, _view.bottom + (kBarRoom - kBarHeight) / 2, _width - kMargin,
						_view.bottom + (kBarRoom + kBarHeight) / 2);
}

void TallScreen::setRound(const Common::Rect &target, Sign sign) {
	for (uint i = 0; i < _next.size(); i++) {
		if (_next[i].target == target) {
			_next[i].round = true;
			_next[i].sign = sign;
		}
	}
}

void TallScreen::setBare(const Common::Rect &target, const byte *colors, uint count) {
	for (uint i = 0; i < _next.size(); i++) {
		if (_next[i].target == target)
			_next[i].bare = Common::Array<byte>(colors, count);
	}
}

/** Go from the edges of a picture as far as there is nothing but some colours, and make that the first of them. */
static void makeBare(Graphics::Surface &picture, const Common::Array<byte> &colors) {
	Common::Array<bool> seen;
	Common::Array<Common::Point> left;
	const auto look = [&](int x, int y) {
		if (x < 0 || y < 0 || x >= picture.w || y >= picture.h || seen[y * picture.w + x])
			return;

		seen[y * picture.w + x] = true;

		if (Common::find(colors.begin(), colors.end(), *(const byte *)picture.getBasePtr(x, y)) != colors.end())
			left.push_back(Common::Point(x, y));
	};

	seen.resize(picture.w * picture.h);

	for (int x = 0; x < picture.w; x++) {
		look(x, 0);
		look(x, picture.h - 1);
	}

	for (int y = 0; y < picture.h; y++) {
		look(0, y);
		look(picture.w - 1, y);
	}

	while (!left.empty()) {
		const Common::Point at = left.back();

		left.pop_back();
		*(byte *)picture.getBasePtr(at.x, at.y) = colors[0];
		look(at.x - 1, at.y);
		look(at.x + 1, at.y);
		look(at.x, at.y - 1);
		look(at.x, at.y + 1);
	}

	// What is left of the corners of the frame is only a few dots, which touch nothing
	const uint kFewest = 12;

	Common::fill(seen.begin(), seen.end(), false);

	for (int y = 0; y < picture.h; y++) {
		for (int x = 0; x < picture.w; x++) {
			Common::Array<Common::Point> dots;
			const auto join = [&](int atX, int atY) {
				if (atX < 0 || atY < 0 || atX >= picture.w || atY >= picture.h || seen[atY * picture.w + atX] ||
						*(const byte *)picture.getBasePtr(atX, atY) == colors[0])
					return;

				seen[atY * picture.w + atX] = true;
				dots.push_back(Common::Point(atX, atY));
			};

			join(x, y);

			for (uint i = 0; i < dots.size(); i++) {
				const Common::Point at = dots[i];

				for (int j = 0; j < 9; j++)
					join(at.x + j % 3 - 1, at.y + j / 3 - 1);
			}

			if (dots.size() < kFewest) {
				for (const Common::Point &dot : dots)
					*(byte *)picture.getBasePtr(dot.x, dot.y) = colors[0];
			}
		}
	}
}

void TallScreen::addTray(const Common::Rect &to, uint32 fill, uint32 light, uint32 dark) {
	Tray tray;

	tray.to = to;
	tray.fill = fill;
	tray.light = light;
	tray.dark = dark;
	_nextTrays.push_back(tray);
}

void TallScreen::drawTray(const Tray &tray) {
	Common::Rect box(tray.to.left * _density, tray.to.top * _density, tray.to.right * _density, tray.to.bottom * _density);
	const uint32 edges[] = {tray.dark, tray.light, tray.light, tray.dark};

	for (int i = 0; i < (int)ARRAYSIZE(edges) * _density / 2; i++) {
		_picture.frameRect(box, edges[i * 2 / _density]);
		box.grow(-1);
	}

	_picture.fillRect(box, tray.fill);
}

void TallScreen::drawBackdrop() {
	const Graphics::Surface *const tile = _nextBackdrop;

	if (!tile || !tile->w || !tile->h) {
		_backdrop = nullptr;
		_picture.fillRect(Common::Rect(_picture.w, _picture.h), _format.bytesPerPixel == 1 ? 0 : _format.RGBToColor(0, 0, 0));
		return;
	}

	if (tile != _backdrop || _nextOrigin != _origin || _behind.w != _picture.w || _behind.h != _picture.h) {
		_behind.free();
		_behind.create(_picture.w, _picture.h, _picture.format);
		_backdrop = tile;
		_origin = _nextOrigin;

		// Where the first of them is, or would be.
		const int right = 2 * tile->w - (_origin.x % (2 * tile->w) + 2 * tile->w) % (2 * tile->w);
		const int below = 2 * tile->h - (_origin.y % (2 * tile->h) + 2 * tile->h) % (2 * tile->h);
		const int bytes = _picture.format.bytesPerPixel;
		const bool turned = bytes > 1;

		for (int y = 0; y < _behind.h; y++) {
			int down = (y / _density + below) % (2 * tile->h);

			// What was not made to go on for ever is turned over each time.
			if (down >= tile->h)
				down = turned ? 2 * tile->h - 1 - down : down - tile->h;

			for (int x = 0; x < _behind.w; x++) {
				int across = (x / _density + right) % (2 * tile->w);

				if (across >= tile->w)
					across = turned ? 2 * tile->w - 1 - across : across - tile->w;

				memcpy(_behind.getBasePtr(x, y), tile->getBasePtr(across, down), bytes);
			}
		}
	}

	_picture.copyRectToSurface(_behind, 0, 0, Common::Rect(_behind.w, _behind.h));
}

void TallScreen::draw(const Graphics::Surface &source, const Common::Rect &from, const Common::Rect &to, int circle, Sign sign) {
	const Graphics::Surface area = source.getSubArea(from);
	const Common::Rect all(to.left * _density, to.top * _density, to.right * _density, to.bottom * _density);
	Common::Rect seen = all;

	seen.clip(Common::Rect(_picture.w, _picture.h));

	if (seen.isEmpty())
		return;

	Common::Rect part = seen;

	part.translate(-all.left, -all.top);

	if (circle) {
		// There is a circle at the bottom. A sign over it is a part of a larger
		// one, between two lines. All of it is told in halves of the button,
		// from its middle.
		struct SignShape {
			float x, y, half;           // the circle that it is a part of
			float leftAt, leftSlope;    // the lines: where they are in the middle of
			float rightAt, rightSlope;  // the button, and how much they go out going up
		};

		static const SignShape kSigns[] = {
			{0.066f, -0.44f, 1.27f, 0.0f, 1.04f, 0.09f, 0.70f},
			{-0.008f, -0.49f, 1.20f, 0.0f, 0.665f, 0.07f, 1.03f},
			{0.099f, -0.54f, 1.18f, 0.1f, 0.91f, 0.075f, 0.70f}
		};

		Graphics::Surface *const other = area.scale(all.width(), all.height(), _format.bytesPerPixel > 1);
		const float down = circle * _density / 2.0f;
		// With a sign that is wider than the button it is at the left
		const float across = sign == kSignNone ? all.width() / 2.0f : down;
		const float middle = all.height() - down;

		for (int y = part.top; y < part.bottom; y++) {
			for (int x = part.left; x < part.right; x++) {
				const float dx = (x + 0.5f - across) / across;
				const float dy = (y + 0.5f - middle) / down;
				const float far = dx * dx + dy * dy;

				bool inside = far <= (sign == kSignNone ? 1.0f : 0.96f);

				if (!inside && sign != kSignNone && dy < 0) {
					const SignShape &shape = kSigns[sign - kSignLeft];
					const float fromX = dx - shape.x;
					const float fromY = dy - shape.y;

					inside = fromX * fromX + fromY * fromY <= shape.half * shape.half &&
						dx >= shape.leftAt + shape.leftSlope * dy && dx <= shape.rightAt - shape.rightSlope * dy;
				}

				if (inside)
					memcpy(_picture.getBasePtr(x + all.left, y + all.top), other->getBasePtr(x, y), _format.bytesPerPixel);
			}
		}

		other->free();
		delete other;
	} else if (area.w == all.width() && area.h == all.height()) {
		_picture.copyRectToSurface(area, seen.left, seen.top, part);
	} else {
		// When each pixel only becomes a few of them there is nothing to smooth.
		const bool even = !(all.width() % area.w) && !(all.height() % area.h);
		Graphics::Surface *const other = area.scale(all.width(), all.height(), _format.bytesPerPixel > 1 && !even);

		_picture.copyRectToSurface(*other, seen.left, seen.top, part);
		other->free();
		delete other;
	}
}

void TallScreen::show(const Graphics::Surface &screen, uint32 dark, uint32 light) {
	const bool tall = isTall();
	const auto clear = [&]() {
		if (_picture.w != _width * _density || _picture.h != _height * _density) {
			_picture.free();
			_picture.create(_width * _density, _height * _density, screen.format);
		}

		drawBackdrop();
	};

	_pieces.clear();
	_board = _view = _from = _to = Common::Rect();

	// How much of it there is to see is not the same any more.
	if (tall != _wasTall) {
		_wasTall = tall;
		_zoom = 1;
		_left = _top = 0;
	}

	// Of what is not as large as it was drawn there has to be enough left.
	// In true colour the wide screen is large already, and is smoothed.
	const int density = tall || (_touch && _format.bytesPerPixel == 1) ? 2 : 1;

	if (!tall) {
		resize(_fullWidth, _fullHeight, density);

		if (_touch && !_nextBoard.isEmpty()) {
			_board = _nextBoard;
			_board.left += _nextFixed;
			_view = _board;
			scrollTo(_left, _top);
		}

		if (density == 1 && !isPart()) {
			g_system->copyRectToScreen(screen.getPixels(), screen.pitch, 0, 0, _fullWidth, _fullHeight);
		} else {
			const Common::Rect all(_fullWidth, _fullHeight);

			clear();
			draw(screen, all, all);

			if (isPart())
				draw(screen, _from, _to);

			g_system->copyRectToScreen(_picture.getPixels(), _picture.pitch, 0, 0, _picture.w, _picture.h);
		}
	} else {
		const Common::Rect safe = g_system->getSafeOverlayArea();
		const int across = MAX<int>(safe.width(), 1);
		const int down = MAX<int>(safe.height(), 1);
		const auto fit = [&](int width, int height) {
			// As large as it goes, with all of that on it.
			const int needed = MAX(MAX(width, (int)kWidth), (height * across + down - 1) / down);

			resize(needed, needed * down / across, density);
		};

		if (!_nextBoard.isEmpty() || !_next.empty()) {
			fit(_nextWidth, _below + kRoomBelow);

			const int left = (_width - _nextWidth) / 2;
			const int top = MAX(0, _height - _below - kRoomBelow) / 3;

			if (!_nextBoard.isEmpty()) {
				_board = _nextBoard;

				if (_nextFixed) {
					const Common::Rect from(_board.left, _board.top, _board.left + _nextFixed, _board.bottom);

					_pieces.push_back(Piece(from, Common::Rect(0, top, _nextFixed, top + _board.height()), from));
					_board.left += _nextFixed;
				}

				_view = Common::Rect(_nextFixed, top, MIN(_width, _nextFixed + _board.width()), top + _board.height());
				scrollTo(_left, _top);
			}

			for (uint i = 0; i < _next.size(); i++) {
				_pieces.push_back(_next[i]);
				_pieces.back().to.translate(left, top);
			}

			for (uint i = 0; i < _nextTrays.size(); i++)
				_nextTrays[i].to.translate(left, top);
		} else {
			Common::Rect area = _nextArea.isEmpty() ? Common::Rect(_fullWidth, _fullHeight) : _nextArea;

			if (!_nextArea.isEmpty() && !_nextBackdrop)
				area.grow(kMargin);

			area.clip(Common::Rect(_fullWidth, _fullHeight));
			fit(area.width(), area.height());

			// Next to it there may be more room than for this.
			const int wide = MIN<int>(_width, area.width());
			const int high = MIN<int>(_height, area.height());
			const int x = CLIP((area.left + area.right - wide) / 2, 0, _fullWidth - wide);
			const int y = CLIP((area.top + area.bottom - high) / 2, 0, _fullHeight - high);
			const int left = (_width - wide) / 2;
			const int top = (_height - high) / 3;
			const Common::Rect from(x, y, x + wide, y + high);

			_pieces.push_back(Piece(from, Common::Rect(left, top, left + wide, top + high), from));
			_nextOrigin += Common::Point(left - x, top - y);
		}

		clear();

		if (!_board.isEmpty())
			draw(screen, _from, _to);

		for (uint i = 0; i < _nextTrays.size(); i++)
			drawTray(_nextTrays[i]);

		for (uint i = 0; i < _pieces.size(); i++) {
			const Piece &piece = _pieces[i];
			const int circle = piece.round ? piece.to.height() * piece.target.height() / piece.from.height() : 0;

			if (piece.bare.empty()) {
				draw(piece.picture ? *piece.picture : screen, piece.from, piece.to, circle, piece.sign);
			} else {
				Graphics::Surface bare;

				bare.copyFrom(screen.getSubArea(piece.from));
				makeBare(bare, piece.bare);
				draw(bare, Common::Rect(bare.w, bare.h), piece.to);
				bare.free();
			}
		}

		if (!_board.isEmpty() && _from.width() < _board.width()) {
			const Common::Rect all = bar();
			const int left = all.left + (_from.left - _board.left) * all.width() / _board.width();
			const Common::Rect part(left, all.top, left + _from.width() * all.width() / _board.width(), all.bottom);

			_picture.fillRect(Common::Rect(all.left * _density, all.top * _density, all.right * _density, all.bottom * _density), dark);
			_picture.fillRect(Common::Rect(part.left * _density, part.top * _density, part.right * _density, part.bottom * _density), light);
		}

		g_system->copyRectToScreen(_picture.getPixels(), _picture.pitch, 0, 0, _picture.w, _picture.h);
	}

	_touch.setAcross((int)(MIN(_width, _height) / (_board.isEmpty() ? 1 : zoom())));

	_next.clear();
	_nextTrays.clear();
	_nextBackdrop = nullptr;
	_nextArea = _nextBoard = Common::Rect();
}

bool TallScreen::find(const Common::Point &at, bool nearest, Common::Point &found) const {
	if (!_wasTall) {
		// All but the board is where it always is.
		found = isPart() && _view.contains(at) ? onBoard(at) : at;
		return true;
	}

	int best = -1;

	if (!_board.isEmpty()) {
		best = Common::Point(CLIP<int>(at.x, _to.left, _to.right - 1), CLIP<int>(at.y, _to.top, _to.bottom - 1)).sqrDist(at);
		found = onBoard(at);
	}

	for (uint i = 0; i < _pieces.size(); i++) {
		const Common::Rect &box = _pieces[i].to;
		const Common::Rect &target = _pieces[i].target;
		const Common::Point in(CLIP<int>(at.x, box.left, box.right - 1), CLIP<int>(at.y, box.top, box.bottom - 1));
		const int distance = in.sqrDist(at);

		if (best < 0 || distance < best) {
			best = distance;
			found = Common::Point(target.left + (in.x - box.left) * target.width() / box.width(),
								  target.top + (in.y - box.top) * target.height() / box.height());
		}
	}

	return !best || (nearest && best > 0);
}

bool TallScreen::translate(Common::Event &event, bool carrying) {
	const bool isDown = event.type == Common::EVENT_LBUTTONDOWN;
	const bool isUp = event.type == Common::EVENT_LBUTTONUP;
	const bool isMove = event.type == Common::EVENT_MOUSEMOVE;
	const bool isPinch = event.type == Common::EVENT_PINCH;

	if (!isDown && !isUp && !isMove && !isPinch && event.type != Common::EVENT_RBUTTONDOWN && event.type != Common::EVENT_RBUTTONUP)
		return true;

	const Common::Point at(event.mouse.x / _density, event.mouse.y / _density);

	if (isPinch) {
		// What only waits for a finger to say where it goes is not in the way.
		if (!_board.isEmpty() && !(carrying && _down))
			pinch(at, event.pinch / 1000.0f);

		return false;
	}

	const Common::Point last = _last;
	const uint32 now = g_system->getMillis();
	const bool same = now - _lastTime < kSameFinger && at.sqrDist(last) < kOneFinger * kOneFinger;

	_last = at;
	_lastTime = now;

	if (isDown) {
		_downOnBoard = !_board.isEmpty() && _view.contains(at);
		_moved = false;
	}

	if (!_board.isEmpty() && (_wasTall || isPart())) {
		const Common::Rect all = bar();
		const bool onBar = _wasTall && _from.width() < _board.width() && at.y >= _view.bottom && at.y < _view.bottom + kBarRoom;

		if (isUp && _sliding) {
			_sliding = false;
			return false;
		}

		if (isDown)
			_sliding = onBar;

		// A mouse also moves with nothing pressed, and then it only points at things.
		if (_sliding || (_touch && isMove && !_down && onBar)) {
			scrollTo((at.x - all.left) * _board.width() / all.width() - _from.width() / 2, _top);
			return false;
		}

		// Nothing goes along with the finger, so the board does.
		if (isMove && (_down ? _downOnBoard : (bool)_touch) && !carrying && _view.contains(at)) {
			_moved = true;

			// While it is down it is the same one, however fast it goes.
			if ((same || _down) && _view.contains(last))
				scrollTo(_left - (at.x - last.x) / zoom(), _top - (at.y - last.y) / zoom());

			return false;
		}
	}

	// What was let go of has to be known wherever that is.
	Common::Point found = at;
	const bool there = (_board.isEmpty() && _pieces.empty()) || find(at, !isDown || _board.isEmpty() || carrying, found);

	if (isDown)
		_down = there;
	else if (isUp)
		_down = false;

	event.mouse = found;
	return there;
}

bool TallScreen::carry(Common::Point &mouse) {
	// A finger that is not there any more does not take it any further.
	// Nor do two of them.
	if (_board.isEmpty() || !_view.contains(_last))
		return false;

	if (_touch && !_down && (_lastTime == _pinchTime || g_system->getMillis() - _lastTime > kSameFinger))
		return false;

	const Common::Rect was = _from;
	const float step = kEdgeStep / zoom();
	float x = _left;
	float y = _top;

	if (_last.x < _view.left + kEdge)
		x -= step;
	else if (_last.x >= _view.right - kEdge)
		x += step;

	if (_last.y < _view.top + kEdge)
		y -= step;
	else if (_last.y >= _view.bottom - kEdge)
		y += step;

	scrollTo(x, y);

	if (_from == was)
		return false;

	mouse = onBoard(_last);
	return true;
}

Common::Point TallScreen::follow(const Common::Point &point) {
	Common::Point found = point;

	if (_board.contains(point)) {
		const int edge = (int)(kEdge / zoom());

		if (isPart()) {
			const bool across = point.x < _from.left + edge || point.x >= _from.right - edge;
			const bool down = point.y < _from.top + edge || point.y >= _from.bottom - edge;

			scrollTo(across ? point.x - _board.left - _from.width() / 2 : _left, down ? point.y - _board.top - _from.height() / 2 : _top);
		}

		found = Common::Point(_to.left + (point.x - _from.left) * _to.width() / _from.width(),
							  _to.top + (point.y - _from.top) * _to.height() / _from.height());
	} else {
		for (uint i = 0; i < _pieces.size(); i++) {
			const Piece &piece = _pieces[i];

			if (piece.target.contains(point)) {
				found = Common::Point(piece.to.left + (point.x - piece.target.left) * piece.to.width() / piece.target.width(),
									  piece.to.top + (point.y - piece.target.top) * piece.to.height() / piece.target.height());
				break;
			}
		}
	}

	return Common::Point(found.x * _density, found.y * _density);
}

} // End of namespace Tim
