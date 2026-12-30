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

#ifndef TIM_WORKBENCH1_H
#define TIM_WORKBENCH1_H

#include "tim/workbench.h"

namespace Tim {

/** What there is of the board to put things on. */
static const int kPlayfieldWidth = 568;  ///< up to where the column begins
static const int kPlayfieldHeight = 360; ///< up to the frame along the bottom

/** One kind of part waiting in the bin, and how many of it are left. */
struct BinSlot {
	Part part;
	uint count;

	BinSlot() : count(0) {}
};

/**
 * A board of the first of the games, or of The Even More Incredible Machine.
 *
 * Only what is on the board is among the parts, in the order that it was put
 * there. The bin is kept apart, and what it knows its parts by is the place
 * they have in it.
 */
class FirstWorkbench : public Workbench {
public:
	FirstWorkbench(Renderer &renderer, bool evenMore);

	/** Put a puzzle on the board, or with all the kinds there are, nothing. */
	void open(const Level &level, const Common::Array<Part> *kinds);

	/** Likewise with a machine that the player had kept. */
	void openMachine(const Level &level, const Common::Array<Part> &kinds);

	/** Have the board as it was once, with the player's own from some part on. */
	void setParts(const Common::Array<Part> &parts, uint placedFirst);
	uint placedFirst() const { return _placedFirst; }

	/** Put everything where the puzzle's own answer has it, and return how many there were. */
	int layOutAnswer();

	// The bin.
	const Common::Array<BinSlot> &bin() const { return _bin; }
	void setCount(uint slot, uint count) { _bin[slot].count = count; }

	/** Where in the bin a part goes, which may take a new place in it. */
	uint slotFor(const Part &part);

	/** What there is left in it. */
	void listBin(Common::Array<BinEntry> &bin) const;
	void clearBin();

	/** Whether there are no more parts than there are in the bin. */
	bool isOwnBin() const { return _ownBin; }
	void setOwnBin(bool own) { _ownBin = own; }

	int take(uint16 slot, int like = -1) override;
	void putBack(uint part) override;
	void lift(uint part) override;
	void carry(uint part, int x, int y) override;
	bool fits(uint part) const override;
	uint settle(uint part) override;
	void stretch(uint part, ToolKind side, int to) override;
	void turn(uint part, bool over);

	Common::Rect boxOf(uint part) const override;
	Common::Point middleOf(uint part) const override;
	void listTools(uint part, bool withInfo, Common::Array<BoardTool> &tools) const override;
	int partAt(int x, int y, int chosen = -1, bool scenery = true) const override;

	/** The part that has one of its tools at a point, or -1. */
	int partWithToolAt(int x, int y) const;

	int linkable(const Part &link, int x, int y, uint &slot) const override;
	bool beltReaches(uint from, uint to) const override;
	int linkAt(int x, int y, uint &end) const override;

protected:
	void place(uint part) override;

private:
	bool isEndless() const { return _freeform && !_ownBin; }
	bool mayLock() const { return _freeform && _evenMore; }
	void creditToBin(const Part &part);
	void connect(uint part);
	void setLength(Part &part, int wanted, ToolKind by) const;
	void keepOnBoard(const Part &part, int &x, int &y) const;
	Common::Rect trashOf(const Part &link, uint end) const;
	Common::Rect lockOf(const Part &link, uint end) const;
	Common::Point endOf(const Part &link, uint end) const;

	const Level *_level;
	bool _evenMore;
	bool _freeform;
	bool _ownBin;

	/** The ones before this came with the puzzle, and stay where they are. */
	uint _placedFirst;
	Common::Array<BinSlot> _bin;

	/** How what is being carried goes on the board. */
	PartPlacement _placement;
};

} // End of namespace Tim

#endif
