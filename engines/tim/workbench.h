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

#ifndef TIM_WORKBENCH_H
#define TIM_WORKBENCH_H

#include "common/array.h"
#include "common/rect.h"

#include "tim/level.h"

namespace Tim {

class Renderer;

/** What there is to do to the part that is picked out, with a little picture each. */
enum ToolKind {
	kToolNone = -1,
	kToolLeft = 0, ///< the first four stretch it
	kToolRight,
	kToolTop,
	kToolBottom,
	kToolTurn,
	kToolLock,     ///< it can be moved about, and this puts an end to that
	kToolUnlock,
	kToolTrash,
	kToolSettings,
	kToolInfo,
	kToolGoal,
	kToolFront,
	kToolBack,
	kToolMove,     ///< that one has no picture: it is the part itself
	kToolTurnOver  ///< only in the first of the games, where the other turns it about
};

/** One of those, and where it is. */
struct BoardTool {
	ToolKind kind;
	Common::Rect box;

	BoardTool(ToolKind k = kToolNone, int x = 0, int y = 0, int size = kSize) :
		kind(k), box(x, y, x + size, y + size) {}

	BoardTool(ToolKind k, const Common::Rect &b) : kind(k), box(b) {}

	static const int kSize = 36;
};

/** How many there are of a kind of part in the bin. */
struct BinEntry {
	uint16 type; ///< or whatever else the bin knows them by
	uint count; ///< 0 for as many as anybody may want

	BinEntry(uint16 t = 0, uint c = 0) : type(t), count(c) {}
};

/**
 * A board with a machine that is being built, in any of the games: what is on
 * it, and what can be done to that. How things fit together, and what the bin
 * is like, is for each of the games to say.
 */
class Workbench {
public:
	Workbench(Renderer &renderer, bool later) : _renderer(renderer), _later(later), _end(0) {}
	virtual ~Workbench() {}

	/** All there are, with those that do not show yet. */
	const Common::Array<Part> &parts() const { return _parts; }
	Part &part(uint index) { return _parts[index]; }

	bool isThere(uint part) const;
	bool isEmpty() const;

	/** Work out again how everything looks. */
	virtual void refresh() {}

	/**
	 * Take a part out of the bin, and get its number, or -1. It can be made to
	 * look, and to act, like one that is on the board.
	 */
	virtual int take(uint16 type, int like = -1) = 0;

	/**
	 * Put one back where it came from, with whatever is tied to it. The rest
	 * may have other numbers after that.
	 */
	virtual void putBack(uint part) = 0;

	/** The other one of a pair of parts that go together, or -1. */
	virtual int mateOf(uint part) const { return -1; }

	/** Take hold of a part that is on the board. */
	virtual void lift(uint part) {}

	/** Carry a part to where the pointer has it by some point of it. */
	virtual void carry(uint part, int x, int y) = 0;

	/** Take it off the board while it is somewhere else. */
	virtual void hide(uint part);

	/** Have it back as it was before it was carried away. */
	void restore(uint part, const Part &was);

	/** Whether it can stay where it is. */
	virtual bool fits(uint part) const = 0;

	/** Leave it there, plugged in if it has to be. It may get another number. */
	virtual uint settle(uint part) = 0;

	/** Make it reach as far as a point with one of its sides, or as near as it can. */
	virtual void stretch(uint part, ToolKind side, int to) = 0;

	/** Where it is on the board: a belt or rope, where the end last picked out is. */
	virtual Common::Rect boxOf(uint part) const = 0;
	void pickEnd(uint end) { _end = end; }
	uint pickedEnd() const { return _end; }

	/** Where a new one is held by, from its corner. */
	virtual Common::Point middleOf(uint part) const = 0;

	/** What there is around it to do things to it. */
	virtual void listTools(uint part, bool withInfo, Common::Array<BoardTool> &tools) const = 0;

	/** What can be picked out at a point, or -1. */
	virtual int partAt(int x, int y, int chosen, bool scenery) const = 0;

	void setLocked(uint part, bool locked);
	bool isLocked(uint part) const { return (_parts[part].flags3 & kPartLocked) != 0; }

	// Belts, ropes and cables.

	/** What a belt, or a rope, could go on to at a point, or -1. */
	virtual int linkable(const Part &link, int x, int y, uint &slot) const = 0;

	/** The middle of the wheel, or where the rope is tied. */
	Common::Point anchorOf(const Part &link, uint part, uint slot) const;

	/** Whether a belt gets from one to the other. */
	virtual bool beltReaches(uint from, uint to) const = 0;

	/** Join two parts, with a rope over some pulleys. */
	void join(uint link, uint from, uint fromSlot, uint to, uint toSlot, const Common::Array<uint> &pulleys);

	/** The belt or rope whose end is at a point, and which of the ends, or -1. */
	virtual int linkAt(int x, int y, uint &end) const = 0;

	/** Undo a belt or rope, without it going back to the bin. */
	void release(uint link);

	/** Pulleys that a rope goes over, from its first end. */
	void pulleysOf(uint link, Common::Array<uint> &pulleys) const;

protected:
	/** Mark a part as being on the board. */
	virtual void place(uint part) { _parts[part].placement = kPlacementMoving; }

	Renderer &_renderer;
	const bool _later;
	Common::Array<Part> _parts;
	uint _end;
};

} // End of namespace Tim

#endif
