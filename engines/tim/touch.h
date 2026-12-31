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

#ifndef TIM_TOUCH_H
#define TIM_TOUCH_H

#include "common/rect.h"
#include "common/scummsys.h"
#include "common/str.h"

namespace Tim {

/** How far a mouse goes for it to be dragging something. */
static const int kDragDistance = 6;

/**
 * What is different when there is a finger in place of a mouse, for all of the
 * games alike. With a mouse none of it changes anything.
 */
class Touch {
public:
	Touch();
	~Touch() { showKeyboard(false); }

	/** Whether it is with a finger. */
	explicit operator bool() const { return _on; }
	void set(bool on) { _on = on; }

	/** How far off a thing may be pressed, given how far a finger may. */
	int slack(int finger) const { return _on ? finger : 0; }

	/** Whether the pointer went somewhere, rather than just shake, given how far a mouse may. */
	bool hasMoved(const Common::Point &from, const Common::Point &to, int mouse) const;

	/** Ask for the keyboard on the screen, or put it away. */
	void showKeyboard(bool show);

private:
	bool _on;
	bool _keyboard;
};

/**
 * What the backend does with a finger unless the player chose otherwise. It
 * has to go straight to what is pressed, and nothing may lie over the board
 * but the button for the menu. The board is wide, and so is the screen.
 * It is put back when the engine goes, as it is the same for all games.
 */
class TouchDefaults {
public:
	TouchDefaults();
	~TouchDefaults();

private:
	static const int kSettings = 5;

	bool _changed[kSettings];
	Common::String _previous[kSettings];
};

/** Picks out the nearest of a few things to press, as long as it is near enough. */
class Nearest {
public:
	Nearest(int x, int y, int slack) : _x(x), _y(y), _slack(slack), _id(0), _distance(-1) {}

	void add(int id, const Common::Rect &box);

	bool found() const { return _distance >= 0; }
	int id() const { return _id; }

private:
	int _x;
	int _y;
	int _slack;
	int _id;
	int _distance;
};

} // End of namespace Tim

#endif
