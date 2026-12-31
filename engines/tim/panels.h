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

#ifndef TIM_PANELS_H
#define TIM_PANELS_H

#include "common/rect.h"
#include "common/str.h"
#include "graphics/surface.h"

namespace Graphics {
class Font;
}

namespace Tim {

class Bitmap;
class Renderer;

/** Colours of the game's, by their place in its palette. */
enum Color {
	kColorBlack = 0,
	kColorBoard = 3,
	kColorInk = 5,
	kColorBrown = 6,
	kColorGreen = 10,
	kColorBin = 11,
	kColorRed = 12,
	kColorYellow = 14,
	kColorWhite = 15
};

/** Draws the wood, brass and paper that all the game's screens are made of. */
class Panels {
public:
	Panels(Graphics::Surface &screen, const Renderer &renderer, const Bitmap &border,
		   const Bitmap &controls, const Graphics::Font &font);

	/** What to write with instead of black with a white edge, and how much higher. */
	void setInk(byte ink, byte edge, int rise);

	/** The frame round the board, and the column down its side. */
	void boardFrame();

	/** Have wood instead of black outside the round corners of that frame. */
	void woodenCorners();

	const Graphics::Surface *wood() const;

	/** A board of wood that a screen is put on, with a shadow if it is up over another. */
	void window(int x1, int y1, int x2, int y2, bool shadow);

	/** A brass plate with something written on it. */
	void plate(const Common::String &text, int x, int y, int width);

	/** A button with something written on it, as wide as that needs. */
	void button(const Common::String &text, int x, int y, bool pressed);
	Common::Rect buttonRect(const Common::String &text, int x, int y) const;
	static int roundUp(int width) { return (width + 7) & ~7; }

	/** A sheet of paper pinned to the wood. */
	void paper(int x, int y, int width, int height);

	/** A brass square for a button with a picture. */
	void keyPlate(int x, int y, int width, int height);

	/** A hole in the wood with something behind it. */
	void box(int x, int y, int width, int height, byte color);
	void boxEdge(int x, int y, int width, int height);

	void text(const Common::String &text, int x, int y, byte color);
	byte ink() const { return _ink; }

	/** Text in the middle of a space, in as many lines as it takes. */
	void textBlock(const Common::String &text, int x, int y, int width, int height, bool edge = true);

	/** One of the pictures of the control panel. */
	void control(uint frame, int x, int y);

	/** Cover a space with copies of a picture. */
	void tile(const Bitmap &art, uint frame, int x, int y, int width, int height);

private:
	void border(uint frame, int x, int y);
	void put(const Bitmap &art, uint frame, int x, int y);

	Graphics::Surface &_screen;
	const Renderer &_renderer;
	const Bitmap &_border;
	const Bitmap &_controls;
	const Graphics::Font &_font;
	byte _ink;
	byte _edge;
	int _rise;
};

} // End of namespace Tim

#endif
