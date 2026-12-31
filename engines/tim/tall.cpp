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

TallScreen::TallScreen(const Touch &touch, int width, int height, const Graphics::PixelFormat &format) : _touch(touch), _fullWidth(width), _fullHeight(height), _format(format),
	_width(width), _height(height), _nextFixed(0), _nextWidth(kWidth), _below(0), _scroll(0), _lastTime(0), _down(false), _sliding(false) {
}

TallScreen::~TallScreen() {
	_picture.free();
}

bool TallScreen::isTall() const {
	return _touch && g_system->getOverlayHeight() > g_system->getOverlayWidth();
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

void TallScreen::resize(int width, int height) {
	if (width == _width && height == _height)
		return;

	if (_format.bytesPerPixel == 1) {
		byte palette[256 * 3];

		g_system->getPaletteManager()->grabPalette(palette, 0, 256);
		initGraphics(width, height);
		g_system->getPaletteManager()->setPalette(palette, 0, 256);
	} else {
		initGraphics(width, height, &_format);
	}

	_width = width;
	_height = height;
}

void TallScreen::scrollTo(int x) {
	_scroll = CLIP<int>(x, 0, MAX(0, _board.width() - _view.width()));
}

Common::Rect TallScreen::bar() const {
	return Common::Rect(kMargin, _view.bottom + (kBarRoom - kBarHeight) / 2, _width - kMargin,
						_view.bottom + (kBarRoom + kBarHeight) / 2);
}

void TallScreen::show(const Graphics::Surface &screen, uint32 dark, uint32 light) {
	_pieces.clear();
	_board = _view = Common::Rect();

	if (!isTall()) {
		resize(_fullWidth, _fullHeight);
		g_system->copyRectToScreen(screen.getPixels(), screen.pitch, 0, 0, _fullWidth, _fullHeight);
	} else {
		const Common::Rect safe = g_system->getSafeOverlayArea();
		const int across = MAX<int>(safe.width(), 1);
		const int down = MAX<int>(safe.height(), 1);
		const auto fit = [&](int width, int height) {
			// As large as it goes, with all of that on it.
			const int needed = MAX(MAX(width, (int)kWidth), (height * across + down - 1) / down);

			resize(needed, needed * down / across);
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
				scrollTo(_scroll);

				const Common::Rect from(_board.left + _scroll, _board.top, _board.left + _scroll + _view.width(), _board.bottom);

				_pieces.push_back(Piece(from, _view, from));
			}

			for (uint i = 0; i < _next.size(); i++) {
				_pieces.push_back(_next[i]);
				_pieces.back().to.translate(left, top);
			}
		} else {
			Common::Rect area = _nextArea.isEmpty() ? Common::Rect(_fullWidth, _fullHeight) : _nextArea;

			if (!_nextArea.isEmpty())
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
		}

		if (_picture.w != _width || _picture.h != _height) {
			_picture.free();
			_picture.create(_width, _height, screen.format);
		}

		_picture.fillRect(Common::Rect(_width, _height), _format.bytesPerPixel == 1 ? 0 : _format.RGBToColor(0, 0, 0));

		for (uint i = 0; i < _pieces.size(); i++) {
			const Piece &piece = _pieces[i];
			const Graphics::Surface area = (piece.picture ? *piece.picture : screen).getSubArea(piece.from);
			Common::Rect to = piece.to;

			to.clip(Common::Rect(_width, _height));

			if (to.isEmpty())
				continue;

			Common::Rect from = to;

			from.translate(-piece.to.left, -piece.to.top);

			if (area.w == piece.to.width() && area.h == piece.to.height()) {
				_picture.copyRectToSurface(area, to.left, to.top, from);
			} else {
				Graphics::Surface *const other = area.scale(piece.to.width(), piece.to.height(), _format.bytesPerPixel > 1);

				_picture.copyRectToSurface(*other, to.left, to.top, from);
				other->free();
				delete other;
			}
		}

		if (!_board.isEmpty() && _board.width() > _view.width()) {
			const Common::Rect all = bar();
			const int left = all.left + _scroll * all.width() / _board.width();

			_picture.fillRect(all, dark);
			_picture.fillRect(Common::Rect(left, all.top, left + _view.width() * all.width() / _board.width(), all.bottom), light);
		}

		g_system->copyRectToScreen(_picture.getPixels(), _picture.pitch, 0, 0, _width, _height);
	}

	_next.clear();
	_nextArea = _nextBoard = Common::Rect();
}

bool TallScreen::find(const Common::Point &at, bool nearest, Common::Point &found) const {
	int best = -1;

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

	if ((!isDown && !isUp && !isMove && event.type != Common::EVENT_RBUTTONDOWN && event.type != Common::EVENT_RBUTTONUP) || _pieces.empty())
		return true;

	const Common::Point at = event.mouse;
	const Common::Point last = _last;
	const uint32 now = g_system->getMillis();
	const bool same = now - _lastTime < kSameFinger && at.sqrDist(last) < kOneFinger * kOneFinger;

	_last = at;
	_lastTime = now;

	if (!_board.isEmpty()) {
		const Common::Rect all = bar();
		const bool onBar = _board.width() > _view.width() && at.y >= _view.bottom && at.y < _view.bottom + kBarRoom;

		if (isUp && _sliding) {
			_sliding = false;
			return false;
		}

		if (isDown)
			_sliding = onBar;

		if (_sliding || (isMove && !_down && onBar)) {
			scrollTo((at.x - all.left) * _board.width() / all.width() - _view.width() / 2);
			return false;
		}

		// Nothing goes along with the finger, so the board does.
		if (isMove && !_down && !carrying && _view.contains(at)) {
			if (same && _view.contains(last))
				scrollTo(_scroll - (at.x - last.x));

			return false;
		}
	}

	// What was let go of has to be known wherever that is.
	Common::Point found;
	const bool there = find(at, !isDown || _board.isEmpty() || carrying, found);

	if (isDown)
		_down = there;
	else if (isUp)
		_down = false;

	event.mouse = found;
	return there;
}

bool TallScreen::carry(Common::Point &mouse) {
	// A finger that is not there any more does not take it any further.
	if (_board.isEmpty() || !_view.contains(_last) || (!_down && g_system->getMillis() - _lastTime > kSameFinger))
		return false;

	const int was = _scroll;

	if (_last.x < _view.left + kEdge)
		scrollTo(_scroll - kEdgeStep);
	else if (_last.x >= _view.right - kEdge)
		scrollTo(_scroll + kEdgeStep);

	if (_scroll == was)
		return false;

	mouse = Common::Point(_board.left + _scroll + _last.x - _view.left, _board.top + _last.y - _view.top);
	return true;
}

Common::Point TallScreen::follow(const Common::Point &point) {
	if (_board.contains(point)) {
		if (point.x < _board.left + _scroll + kEdge || point.x >= _board.left + _scroll + _view.width() - kEdge)
			scrollTo(point.x - _board.left - _view.width() / 2);

		return Common::Point(_view.left + point.x - _board.left - _scroll, _view.top + point.y - _board.top);
	}

	for (uint i = 0; i < _pieces.size(); i++) {
		const Piece &piece = _pieces[i];

		if (piece.target.contains(point))
			return Common::Point(piece.to.left + (point.x - piece.target.left) * piece.to.width() / piece.target.width(),
								 piece.to.top + (point.y - piece.target.top) * piece.to.height() / piece.target.height());
	}

	return point;
}

} // End of namespace Tim
