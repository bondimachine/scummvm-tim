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
 * What is on a screen that is held upright, or in a window like that. The games
 * draw on a wide one, as they always do, and pieces of it are put one below the
 * other here. The board is larger than that has room for, so it moves from side
 * to side. Where the screen is wide, everything is shown as it is.
 *
 * With two fingers the board, and only that, is made larger or smaller, also
 * on a wide screen.
 */
class TallScreen {
public:
	/** How much of the width is for the board, and for what goes below it. */
	static const int kWidth = 320;

	/** What is left free next to the last row, where the backend has a button. */
	static const int kCorner = 64;

	TallScreen(Touch &touch, int width, int height, const Graphics::PixelFormat &format = Graphics::PixelFormat::createFormatCLUT8());
	~TallScreen();

	/** Whether the screen is upright, and so whether there is any need to say what goes where. */
	bool isTall() const;

	/** For the next picture, show only what is round this. Without it there is everything. */
	void showArea(const Common::Rect &area);

	/** For the next picture, show only what is put on it from now on, which is this wide at least. */
	void showPieces(int width = kWidth);

	/** For the next picture, show the board, with some of it at the left that stays where it is. */
	void showBoard(const Common::Rect &board, int fixed = 0);

	/** Put some piece of the screen there, below the board if there is one. */
	void add(const Common::Rect &from, int x, int y);

	/** Likewise, but made to fit there, and with another piece of the screen that is pressed with it. */
	void add(const Common::Rect &from, const Common::Rect &to, const Common::Rect &target);

	/** Likewise, but drawn anew for this, and standing for that piece of the screen. */
	void add(const Graphics::Surface &picture, const Common::Rect &target, int x, int y);

	/** Pieces next to each other, with the same room between them, and smaller if there is not enough. */
	void addRow(const Common::Array<Common::Rect> &pieces, const Common::Rect &room);
	void addRow(const Common::Array<Common::Rect> &pieces, const Common::Array<Common::Rect> &targets, const Common::Rect &room);

	/** What there is over a round button. */
	enum Sign {
		kSignNone,
		kSignLeft,  ///< one that leans to the left
		kSignRight,
		kSignMiddle ///< one that hardly leans
	};

	/** Have what is round, with or without a sign over it, go without its corners. */
	void setRound(const Common::Rect &target, Sign sign = kSignNone);

	/** Have what is at the edges of a piece, in some of these colours, become the first of them. */
	void setBare(const Common::Rect &target, const byte *colors, uint count);

	/** For the next picture, put a tray with an edge there, for what is added after it. */
	void addTray(const Common::Rect &to, uint32 fill, uint32 light, uint32 dark);

	/**
	 * For the next picture, have this behind everything. It is to stay, and
	 * what is in it too. One of them is where that is on the wide screen.
	 */
	void setBackdrop(const Graphics::Surface *tile, int x = 0, int y = 0) {
		_nextBackdrop = tile;
		_nextOrigin = Common::Point(x, y);
	}
	bool hasBackdrop() const { return _nextBackdrop != nullptr; }

	/** What is above has taken up this much, with the bar to move the board. */
	int below() const { return _below; }

	/** Put the picture on the screen. */
	void show(const Graphics::Surface &screen, uint32 dark, uint32 light);

	/**
	 * Say where on the wide screen something happened. What only moves the
	 * board is not for the game.
	 *
	 * @param carrying  there is something in the player's hands, or the button is for something else
	 * @return whether the game is to know
	 */
	bool translate(Common::Event &event, bool carrying);

	/** Whether the board went along with the finger that is or was down. */
	bool wasMoved() const { return _moved; }

	/** What is carried to the edge moves the board. Whether it did, and where the pointer is then. */
	bool carry(Common::Point &mouse);

	/** Have a point of the wide screen show. Where on the screen it is then. */
	Common::Point follow(const Common::Point &point);

private:
	struct Piece {
		Common::Rect from;
		Common::Rect to;
		Common::Rect target; ///< what it is that is pressed on the wide screen
		const Graphics::Surface *picture; ///< or null, if it is from the screen
		bool round;
		Sign sign;
		Common::Array<byte> bare;

		Piece() : picture(nullptr), round(false), sign(kSignNone) {}
		Piece(const Common::Rect &f, const Common::Rect &t, const Common::Rect &g) : from(f), to(t), target(g), picture(nullptr), round(false), sign(kSignNone) {}
	};

	struct Tray {
		Common::Rect to;
		uint32 fill;
		uint32 light;
		uint32 dark;
	};

	void resize(int width, int height, int density);
	void draw(const Graphics::Surface &source, const Common::Rect &from, const Common::Rect &to, int circle = 0, Sign sign = kSignNone);
	void drawBackdrop();
	void drawTray(const Tray &tray);
	bool find(const Common::Point &at, bool nearest, Common::Point &found) const;
	Common::Rect bar() const;
	bool isPart() const { return _from.width() < _board.width() || _from.height() < _board.height(); }
	float zoom() const;
	void scrollTo(float x, float y);
	void pinch(const Common::Point &at, float by);
	Common::Point onBoard(const Common::Point &at) const;

	Touch &_touch;
	const int _fullWidth;
	const int _fullHeight;
	const Graphics::PixelFormat _format;
	int _width;
	int _height;
	int _density; ///< how many pixels there are on the screen for each of those
	Graphics::Surface _picture;
	Graphics::Surface _behind; ///< the backdrop, over all of the screen
	const Graphics::Surface *_backdrop;
	Common::Point _origin;

	/** What was asked for the next picture. */
	Common::Array<Piece> _next;
	Common::Array<Tray> _nextTrays;
	const Graphics::Surface *_nextBackdrop;
	Common::Point _nextOrigin;
	Common::Rect _nextArea;
	Common::Rect _nextBoard;
	int _nextFixed;
	int _nextWidth;
	int _below;

	/** What is on the screen now, for what is pressed on it. */
	Common::Array<Piece> _pieces;
	Common::Rect _board; ///< of the wide screen, or empty
	Common::Rect _view;  ///< where the part of it that moves is
	Common::Rect _from;  ///< the part of the board that is seen
	Common::Rect _to;    ///< and where it is
	float _zoom;         ///< as the fingers have it
	float _left;         ///< of the board, what is not seen
	float _top;
	bool _wasTall;

	Common::Point _pinchedAt;
	uint32 _pinchTime;

	Common::Point _last;
	uint32 _lastTime;
	bool _down;
	bool _downOnBoard;
	bool _moved;
	bool _sliding;
};

} // End of namespace Tim

#endif
