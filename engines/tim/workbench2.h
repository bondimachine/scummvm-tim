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

#ifndef TIM_WORKBENCH2_H
#define TIM_WORKBENCH2_H

#include "tim/sim2.h"
#include "tim/workbench.h"

namespace Tim {

/**
 * A board of The Incredible Machine 2 with a machine that is being built.
 *
 * All the parts of a puzzle are kept together, with those that are in the
 * bin marked so, for whatever goes by their numbers to hold all along.
 */
/** What the bin of Contraptions can be asked to show, in the order of its buttons. */
enum BinSort {
	kSortAll,
	kSortScenery,
	kSortGear,
	kSortRope,
	kSortBalls,
	kSortWalls,
	kSortElectric,
	kSortFire,
	kSortLaser,
	kSortCritter,
	kSortProgram,
	kSortOther,
	kSortCount
};

class LaterWorkbench : public Workbench {
public:
	LaterWorkbench(Renderer &renderer, Kinds &kinds);

	/** Put a puzzle on it, or a machine to work on, which may use any part. */
	void open(const Level &level, bool workshop);

	const Kinds &kinds() const { return _kinds; }

	/** The parts as they look, which has the same numbers for them. */
	const Common::Array<Part> &shown() const { return _machine.parts(); }

	Level &level() { return _level; }
	const Level &level() const { return _level; }
	bool isWorkshop() const { return _workshop; }

	/** Get a machine ready to run with what is on it. */
	void start(LaterSimulation &machine) const;

	void refresh() override;

	/** What there is in the bin, of the parts that do something or of the scenery. A demo has its own first. */
	void listBin(bool scenery, bool demo, Common::Array<BinEntry> &bin) const;

	/** The same in Contraptions, where there are more sorts of them than those two. */
	void listSorted(BinSort sort, Common::Array<BinEntry> &bin) const;

	int take(uint16 type, int like = -1) override;
	void putBack(uint part) override;
	int mateOf(uint part) const override;
	void carry(uint part, int x, int y) override;
	void hide(uint part) override;
	bool fits(uint part) const override;
	uint settle(uint part) override;

	/** Turn it about, if there is room for it. */
	bool turn(uint part, bool evenIfBlocked = false);
	bool canTurn(uint part) const;

	void stretch(uint part, ToolKind side, int to) override;

	/** Make it longer or shorter, wherever it is. */
	void resize(uint part, int by);

	Common::Rect boxOf(uint part) const override;
	Common::Point middleOf(uint part) const override;
	void listTools(uint part, bool withInfo, Common::Array<BoardTool> &tools) const override;

	/** Whether something is right on a part, and not just in its box. */
	bool isOn(uint part, int x, int y) const { return _machine.isWithin(part, x, y) == 1; }

	int partAt(int x, int y, int chosen, bool scenery) const override;

	bool lockAll(bool locked);

	/** Bring a part to the front of the others, or send it to the back. */
	uint reorder(uint part, bool front);

	// Belts, ropes and cables.

	int linkable(const Part &link, int x, int y, uint &slot) const override;
	bool beltReaches(uint from, uint to) const override;
	int linkAt(int x, int y, uint &end) const override;

private:
	void makeFresh(Part &part) const;
	void setLength(Part &part, bool across, int length) const;
	void place(uint part) override;
	void remove(uint part);
	/** All that there is, in the order of the bin. */
	void listAll(bool demo, Common::Array<uint16> &types) const;
	bool isScenery(uint16 type) const;
	void dropLinks(uint part);
	bool beltsReach(uint part) const;
	void swapParts(uint a, uint b);

	Kinds &_kinds;
	Level _level;
	LaterSimulation _machine;
	bool _workshop;

	Common::Rect boxOfEnd(const Part &link, uint end) const;
};

} // End of namespace Tim

#endif
