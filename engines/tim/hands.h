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

#ifndef TIM_HANDS_H
#define TIM_HANDS_H

#include "common/array.h"
#include "common/rect.h"

#include "tim/touch.h"
#include "tim/workbench.h"

namespace Tim {

/**
 * What the player has in their hands, and what they have picked out on the
 * board, in any of the games. Things are carried by dragging them, or else
 * by taking them with a click and letting go of them with another.
 *
 * A finger only does the latter with what comes out of the bin. On the board
 * it picks out what it taps, and moves what it drags.
 */
class Hands {
public:
	/** What there is in them. */
	enum Holding {
		kNothing,
		kPart,
		kSide,  ///< of a part that is being stretched
		kLink   ///< a belt or a rope
	};

	/** What became of trying something. */
	enum Outcome {
		kDidNothing,
		kDropped, ///< it is on the board
		kHooked,  ///< there is one end of it, or some more, on something
		kBlocked, ///< it cannot be there
		kGone,    ///< it is back in the bin
		kReturned ///< it is where it was on the board
	};

	Hands(Workbench &bench, const Touch &touch);

	/** Whether things can be dragged there in one go. */
	void setDragging(bool may) { _mayDrag = may; }

	/** Whether there is something to be read about the parts. */
	void setWithInfo(bool withInfo) { _withInfo = withInfo; }

	Holding holding() const { return _holding; }
	bool isEmpty() const { return _holding == kNothing; }
	int held() const { return _held; }

	/** Whether it is a finger that has it, or it waits for one to say where it goes. */
	bool isWaiting() const { return isByFinger() && _holding != kNothing && !_dragging; }

	/** Whether it has just come out of the bin. */
	bool isNew() const { return _isNew; }
	bool isOutside() const { return _outside; }
	bool fits() const { return _fits; }
	ToolKind side() const { return _side; }

	/** The part that is picked out, or -1, and what can be done to it. */
	int chosen() const { return _chosen; }
	const Common::Array<BoardTool> &tools() const { return _tools; }
	void choose(int part);
	const BoardTool *toolAt(int x, int y) const;

	// Taking hold of something. Outside is over the bin.
	int take(uint16 type, int like, const Common::Point &mouse, bool outside);
	void pickUp(uint part, const Common::Point &mouse, bool outside);
	void stretch(uint part, ToolKind side, const Common::Point &mouse);
	void takeOff(uint link, uint end, const Common::Point &mouse, bool outside);

	/** The pointer is somewhere else, or what is held has changed. */
	void move(const Common::Point &mouse, bool outside);

	/**
	 * A finger is down again, with something in hand from before. It is still
	 * to be moved there if it did nothing.
	 */
	Outcome touchAgain(const Common::Point &mouse, bool outside);

	/** Something was pressed with that in hand. */
	Outcome press(const Common::Point &mouse);

	/** The button was let go of. Whether what is in hand is to be, too. */
	bool release(const Common::Point &mouse);

	/** Put what is in hand, or some part, back in the bin. */
	void putBack() { putBack(_held); }
	void putBack(uint part);

	/** Leave everything as it was before it was taken. */
	void giveUp();

	/** Likewise, but on a copy of the board. */
	void giveUpOn(Workbench &bench) const;

	/** There is another board, so nothing on it is held any more. */
	void forget();

	/** The part a belt or rope comes from, or -1, and what it goes over. */
	int linkFrom() const { return _linkFrom; }
	uint linkSlot() const { return _linkSlot; }
	const Common::Array<uint> &linkPulleys() const { return _linkPulleys; }

private:
	void hold(uint part, const Common::Point &grab, const Common::Point &mouse, bool outside);
	void holdLink(uint part, const Common::Point &mouse, bool outside);
	void letGo();
	Outcome drop(const Common::Point &mouse);
	/** A tour has a pointer of its own, whatever there is to press. */
	bool isByFinger() const { return _touch && _mayDrag; }
	Outcome comeBack();
	Outcome linkTo(const Common::Point &mouse);

	Workbench &_bench;
	const Touch &_touch;
	bool _mayDrag;
	bool _withInfo;

	int _chosen;
	Common::Array<BoardTool> _tools;

	Holding _holding;
	int _held;
	bool _isNew;
	Part _was; ///< how it was before, if it was on the board
	Common::Point _grab;
	ToolKind _side;
	Common::Point _pressedAt;
	bool _dragging; ///< the button has not been let go of since it was taken
	bool _tapped; ///< it was taken without going anywhere with it, by a finger
	bool _outside;
	bool _fits;

	// A belt or rope on its way.
	int _linkFrom;
	uint _linkSlot;
	uint _linkEnd; ///< which end is loose
	Common::Array<uint> _linkPulleys;
	Common::Array<uint> _wasPulleys;
};

} // End of namespace Tim

#endif
