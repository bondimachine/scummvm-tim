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

#ifndef TIM_TALL_H
#define TIM_TALL_H

#include "common/array.h"
#include "common/events.h"
#include "common/rect.h"
#include "graphics/surface.h"

namespace Tim {

class Touch;

/**
 * What is on a screen that is held upright. The games draw on a wide one, as
 * they always do, and pieces of it are put one below the other here. The board
 * is larger than that has room for, so it moves from side to side. Where there
 * is a mouse, or the screen is wide, everything is shown as it is.
 */
class TallScreen {
public:
	/** How much of the width is for the board, and for what goes below it. */
	static const int kWidth = 320;

	/** What is left free next to the last row, where the backend has a button. */
	static const int kCorner = 64;

	/** @param canBeTall  whether the game says what goes where. Otherwise it is always shown as it is. */
	TallScreen(const Touch &touch, int width, int height, bool canBeTall = true);
	~TallScreen();

	/** Whether the screen is upright, and so whether there is any need to say what goes where. */
	bool isTall() const;

	/** For the next picture, show only what is round this. Without it there is everything. */
	void showArea(const Common::Rect &area);

	/** For the next picture, show only what is put on it from now on. */
	void showPieces();

	/** For the next picture, show the board, with some of it at the left that stays where it is. */
	void showBoard(const Common::Rect &board, int fixed = 0);

	/** Put some piece of the screen there, below the board if there is one. */
	void add(const Common::Rect &from, int x, int y);

	/** Likewise, but drawn anew for this, and standing for that piece of the screen. */
	void add(const Graphics::Surface &picture, const Common::Rect &from, int x, int y);

	/** What is above has taken up this much, with the bar to move the board. */
	int below() const { return _below; }

	/** Put the picture on the screen. */
	void show(const Graphics::Surface &screen, byte dark, byte light);

	/**
	 * Say where on the wide screen something happened. What only moves the
	 * board is not for the game.
	 *
	 * @param carrying  there is something in the player's hands
	 * @return whether the game is to know
	 */
	bool translate(Common::Event &event, bool carrying);

	/** What is carried to the edge moves the board. Whether it did, and where the pointer is then. */
	bool carry(Common::Point &mouse);

	/** Have a point of the wide screen show. Where on the screen it is then. */
	Common::Point follow(const Common::Point &point);

private:
	struct Piece {
		Common::Rect from;
		Common::Point to;
		const Graphics::Surface *picture;

		Piece() : picture(nullptr) {}
		Common::Rect box() const { return Common::Rect(to.x, to.y, to.x + from.width(), to.y + from.height()); }
	};

	void resize(int width, int height);
	bool find(const Common::Point &at, bool nearest, Common::Point &found) const;
	Common::Rect bar() const;
	void scrollTo(int x);

	const Touch &_touch;
	const int _fullWidth;
	const int _fullHeight;
	const bool _canBeTall;
	int _width;
	int _height;
	Graphics::Surface _picture;

	/** What was asked for the next picture. */
	Common::Array<Piece> _next;
	Common::Rect _nextArea;
	Common::Rect _nextBoard;
	int _nextFixed;
	int _below;

	/** What is on the screen now, for what is pressed on it. */
	Common::Array<Piece> _pieces;
	Common::Rect _board; ///< of the wide screen, or empty
	Common::Rect _view;  ///< where the part of it that moves is
	int _scroll;

	Common::Point _last;
	uint32 _lastTime;
	bool _down;
	bool _sliding;
};

} // End of namespace Tim

#endif
