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

#include "common/array.h"

#include "tim/font.h"
#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/panels.h"

namespace Tim {

/** The pictures that run along an edge show once every so many pixels. */
static const int kEdgeStep = 8;

/** Text never takes more lines than this. */
static const uint kMostLines = 7;

Panels::Panels(Graphics::Surface &screen, const Renderer &renderer, const Bitmap &border,
			   const Bitmap &controls, const Graphics::Font &font) :
		_screen(screen), _renderer(renderer), _border(border), _controls(controls), _font(font),
		_ink(kColorInk), _edge(kColorWhite), _rise(0) {
}

void Panels::put(const Bitmap &art, uint frame, int x, int y) {
	if (const Graphics::Surface *picture = art.frame(frame))
		_renderer.blit(_screen, *picture, x, y);
}

void Panels::border(uint frame, int x, int y) {
	put(_border, frame, x, y);
}

void Panels::control(uint frame, int x, int y) {
	put(_controls, frame, x, y);
}

void Panels::tile(const Bitmap &art, uint frame, int x, int y, int width, int height) {
	const Graphics::Surface *picture = art.frame(frame);
	Common::Rect box(x, y, x + width, y + height);

	box.clip(Common::Rect(_screen.w, _screen.h));

	if (!picture || !picture->w || !picture->h || box.isEmpty())
		return;

	Graphics::Surface area = _screen.getSubArea(box);

	for (int down = 0; down < area.h; down += picture->h) {
		for (int across = 0; across < area.w; across += picture->w)
			_renderer.blit(area, *picture, across, down);
	}
}

const Graphics::Surface *Panels::wood() const {
	return _border.frame(42);
}

/** How wide the board is, with the frame round it. */
static const int kFrameWidth = 576;

void Panels::boardFrame() {
	for (int x = 16; x < 559; x += kEdgeStep) {
		border(6, x, 0);
		border(7, x, 360);
	}

	for (int y = 8; y < 354; y += kEdgeStep)
		border(4, 0, y);

	border(0, 0, 0);
	border(1, 560, 0);
	border(2, 0, 352);
}

void Panels::woodenCorners() {
	static const int kCorner = 16;
	const Graphics::Surface *const picture = wood();

	if (!picture || !picture->w || !picture->h)
		return;

	for (int side = 0; side < 2; side++) {
		// It is not the first of the colours that is outside
		const byte outside = *(const byte *)_screen.getBasePtr(side ? kFrameWidth - 1 : 0, 0);

		for (int y = 0; y < kCorner; y++) {
			// From the outside, up to where the frame is
			for (int i = 0; i < kCorner; i++) {
				const int x = side ? kFrameWidth - 1 - i : i;
				byte *const pixel = (byte *)_screen.getBasePtr(x, y);

				if (*pixel != outside)
					break;

				*pixel = *(const byte *)picture->getBasePtr(x % picture->w, y % picture->h);
			}
		}
	}
}

void Panels::window(int x1, int y1, int x2, int y2, bool shadow) {
	if (shadow) {
		_screen.fillRect(Common::Rect(x1 - 12, y1 + 12, x2 - 12, y2 + 12), kColorBlack);
		border(37, x1 - 15, y1 + 7);
		border(38, x1 - 15, y2 - 9);
		border(39, x2 - 32, y2 - 9);
	}

	static const uint kWood = 42;
	static const uint kPlanks = 32;
	static const int kPlankWidth = 32;
	static const int kPlankHeight = 8;

	if (_border.frame(kWood)) {
		tile(_border, kWood, x1, y1, x2 - x1, y2 - y1);
	} else {
		// The demo has only the four planks that it is made of.
		for (int down = 0; y1 + down * kPlankHeight < y2; down++) {
			for (int across = 0; x1 + across * kPlankWidth < x2; across++) {
				const int x = x1 + across * kPlankWidth;
				const int y = y1 + down * kPlankHeight;

				tile(_border, kPlanks + (across + down) % 4, x, y, MIN(kPlankWidth, x2 - x), MIN(kPlankHeight, y2 - y));
			}
		}
	}

	for (int x = x1; x < x2; x += kEdgeStep) {
		border(18, x, y1 - 4);
		border(19, x, y2);
	}

	for (int y = y1; y < y2; y += kEdgeStep) {
		border(16, x1 - 4, y);
		border(17, x2, y);
	}

	border(12, x1 - 7, y1 - 7);
	border(13, x2 - 17, y1 - 7);
	border(14, x1 - 7, y2 - 17);
	border(15, x2 - 17, y2 - 17);
}

void Panels::setInk(byte ink, byte edge, int rise) {
	_ink = ink;
	_edge = edge;
	_rise = rise;
}

void Panels::text(const Common::String &text, int x, int y, byte color) {
	_font.drawString(&_screen, text, x, y, _screen.w - x, color);
}

void Panels::plate(const Common::String &caption, int x, int y, int width) {
	control(0, x, y);

	for (int across = x + 24; across < x + width - 24; across += kEdgeStep)
		control(1, across, y + 2);

	control(2, x + width - 24, y);

	const int left = x + (width - _font.getStringWidth(caption)) / 2;

	text(caption, left - 1, y + 6 - _rise, _edge);
	text(caption, left, y + 5 - _rise, _ink);
}

Common::Rect Panels::buttonRect(const Common::String &caption, int x, int y) const {
	return Common::Rect(x, y, x + roundUp(_font.getStringWidth(caption)) + 16, y + 20);
}

void Panels::button(const Common::String &caption, int x, int y, bool pressed) {
	const int textWidth = _font.getStringWidth(caption);
	const int width = roundUp(textWidth);
	const uint down = pressed ? 1 : 0;

	control(44 + down, x, y);

	for (int across = x + 8; across < x + width + 8; across += kEdgeStep)
		control(46 + down, across, y);

	control(48 + down, x + width + 8, y);
	text(caption, x + 8 + (width - textWidth) / 2 - down, y + 4 + 2 * down - _rise, _ink);
}

void Panels::paper(int x, int y, int width, int height) {
	static const uint kPaper = 58;

	if (_controls.frame(kPaper)) {
		tile(_controls, kPaper, x, y, width, height);
	} else {
		// The demo does without a picture of it.
		for (int down = 0; down < height; down++) {
			for (int across = 0; across < width; across++)
				_screen.setPixel(x + across, y + down, (across + down) % 2 ? kColorYellow : kColorWhite);
		}
	}

	_screen.hLine(x, y + 1, x + width - 1, kColorWhite);
	_screen.vLine(x + width - 1, y, y + height - 1, kColorWhite);
	_screen.hLine(x, y, x + width - 1, kColorYellow);
	_screen.vLine(x + width, y, y + height - 1, kColorBrown);

	for (int down = y + 19; down < y + height - 16; down += kEdgeStep)
		control(14, x - 2, down);

	for (int across = x + 16; across < x + width - 16; across += kEdgeStep)
		control(15, across, y + height - 4);

	control(10, x - 7, y - 4);
	control(11, x + width - 16, y - 4);
	control(12, x - 7, y + height - 16);
	control(13, x + width - 19, y + height - 14);
}

void Panels::keyPlate(int x, int y, int width, int height) {
	tile(_controls, 43, x, y, width, height);

	for (int down = y; down < y + height; down += kEdgeStep) {
		control(54, x, down);
		control(55, x + width - 8, down);
	}

	for (int across = x; across < x + width; across += kEdgeStep) {
		control(56, across, y);
		control(57, across, y + height - 8);
	}

	control(50, x, y);
	control(51, x + width - 16, y);
	control(52, x, y + height - 16);
	control(53, x + width - 16, y + height - 16);
}

void Panels::box(int x, int y, int width, int height, byte color) {
	_screen.fillRect(Common::Rect(x, y, x + width, y + height), color);
	boxEdge(x, y, width, height);
}

void Panels::boxEdge(int x, int y, int width, int height) {
	for (int across = x; across < x + width; across += kEdgeStep) {
		border(26, across, y - 8);
		border(27, across, y + height);
	}

	for (int down = y; down < y + height; down += kEdgeStep) {
		border(24, x - 8, down);
		border(25, x + width, down);
	}

	border(20, x - 8, y - 8);
	border(21, x + width - 8, y - 8);
	border(22, x - 8, y + height - 5);
	border(23, x + width - 8, y + height - 8);
}

void Panels::textBlock(const Common::String &words, int x, int y, int width, int height, bool edge) {
	Common::Array<Common::String> lines;
	const int widest = _font.wordWrapText(words, width, lines);
	const uint count = MIN<uint>(lines.size(), kMostLines);
	const int left = x + (width - widest - 1) / 2;
	int top = y + (height - (int)count * _font.getFontHeight() - 1) / 2 + 1;

	for (uint i = 0; i < count; i++) {
		if (edge)
			text(lines[i], left - 1, top + 1, _edge);

		text(lines[i], left, top, _ink);
		top += _font.getFontHeight();
	}
}

} // End of namespace Tim
