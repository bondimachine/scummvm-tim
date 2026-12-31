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

#include "tim/hands.h"

namespace Tim {

Hands::Hands(Workbench &bench, const Touch &touch) :
	_bench(bench), _touch(touch), _mayDrag(true), _withInfo(true) {
	forget();
}

void Hands::letGo() {
	_holding = kNothing;
	_held = -1;
	_isNew = false;
	_outside = false;
	_dragging = false;
	_tapped = false;
	_fits = true;
	_linkFrom = -1;
	_linkSlot = 0;
	_linkEnd = 1;
	_linkPulleys.clear();
	_wasPulleys.clear();
}

void Hands::forget() {
	letGo();
	_side = kToolNone;
	choose(-1);
}

void Hands::choose(int part) {
	_chosen = part;
	_tools.clear();

	if (part >= 0)
		_bench.listTools(part, _withInfo, _tools);
}

const BoardTool *Hands::toolAt(int x, int y) const {
	static const int kToolSlack = 10;

	// What is right on the part is for the part.
	const bool atPart = _chosen >= 0 && _bench.boxOf(_chosen).contains(x, y);
	Nearest nearest(x, y, atPart ? 0 : _touch.slack(kToolSlack));

	for (uint i = 0; i < _tools.size(); i++)
		nearest.add(i, _tools[i].box);

	return nearest.found() ? &_tools[nearest.id()] : nullptr;
}

// Taking hold of something

void Hands::hold(uint part, const Common::Point &grab, const Common::Point &mouse, bool outside) {
	letGo();
	_holding = kPart;
	_held = part;
	_was = _bench.parts()[part];
	_grab = grab;
	_pressedAt = mouse;
	_dragging = _mayDrag;
	choose(-1);
	move(mouse, outside);
}

void Hands::holdLink(uint part, const Common::Point &mouse, bool outside) {
	letGo();
	_holding = kLink;
	_held = part;
	_pressedAt = mouse;
	_dragging = _mayDrag;
	_outside = outside;
	choose(-1);
}

int Hands::take(uint16 type, int like, const Common::Point &mouse, bool outside) {
	const int part = _bench.take(type, like);

	if (part < 0)
		return -1;

	if (_bench.parts()[part].isLink())
		holdLink(part, mouse, outside);
	else
		hold(part, _bench.middleOf(part), mouse, outside);

	_isNew = true;

	return part;
}

void Hands::pickUp(uint part, const Common::Point &mouse, bool outside) {
	const Common::Rect box = _bench.boxOf(part);

	_bench.lift(part);
	hold(part, Common::Point(mouse.x - box.left, mouse.y - box.top), mouse, outside);
}

void Hands::stretch(uint part, ToolKind side, const Common::Point &mouse) {
	letGo();
	_holding = kSide;
	_side = side;
	_held = part;
	_pressedAt = mouse;
	_dragging = _mayDrag;
}

void Hands::takeOff(uint link, uint end, const Common::Point &mouse, bool outside) {
	const Part was = _bench.parts()[link];
	Common::Array<uint> pulleys;

	if (!was.drivesLink())
		_bench.pulleysOf(link, pulleys);

	_bench.release(link);
	_bench.refresh();
	holdLink(link, mouse, outside);

	// The other end stays where it is.
	_was = was;
	_wasPulleys = pulleys;
	_linkEnd = end;
	_linkFrom = end ? was.linkA : was.linkB;
	_linkSlot = end ? was.ropeSlotA : was.ropeSlotB;

	for (uint i = 0; i < pulleys.size(); i++)
		_linkPulleys.push_back(pulleys[end ? i : pulleys.size() - 1 - i]);
}

// And what to do with it then

void Hands::move(const Common::Point &mouse, bool outside) {
	switch (_holding) {
	case kLink:
		_outside = outside;
		break;

	case kSide:
		_bench.stretch(_held, _side, _side == kToolLeft || _side == kToolRight ? mouse.x : mouse.y);
		choose(_held);
		break;

	case kPart:
		_outside = outside;

		if (!outside) {
			_bench.carry(_held, mouse.x - _grab.x, mouse.y - _grab.y);
			_fits = _bench.fits(_held);
			choose(_held);
		} else {
			_bench.hide(_held);
			choose(-1);
		}

		break;

	default:
		break;
	}
}

bool Hands::release(const Common::Point &mouse) {
	if (!_dragging)
		return false;

	_dragging = false;

	const bool moved = _touch.hasMoved(_pressedAt, mouse, kDragDistance);

	if (!_touch)
		return moved;

	if (!moved)
		_tapped = true;

	// Only what is still over the bin, and what is tied, is left for later.
	return moved || _holding == kSide || (_holding == kPart && !_outside);
}

Hands::Outcome Hands::comeBack() {
	if (_isNew) {
		putBack();
		return kGone;
	}

	giveUp();
	return kReturned;
}

Hands::Outcome Hands::touchAgain(const Common::Point &mouse, bool outside) {
	static const int kPartSlack = 12;

	if (!isByFinger() || _holding == kNothing || _holding == kSide)
		return kDidNothing;

	if (outside)
		return comeBack();

	if (_holding == kPart && !_outside) {
		// It could not stay where it is. It is taken on from there, and what
		// is not right on it is to be rid of it.
		Common::Rect box = _bench.boxOf(_held);

		box.grow(_touch.slack(kPartSlack));

		if (box.contains(mouse))
			_grab = Common::Point(mouse.x - box.left - _touch.slack(kPartSlack), mouse.y - box.top - _touch.slack(kPartSlack));
		else if (!_tapped)
			return comeBack();
	}

	_dragging = true;
	_pressedAt = mouse;

	return kDidNothing;
}

Hands::Outcome Hands::press(const Common::Point &mouse) {
	if (_holding == kNothing)
		return kDidNothing;

	if (_outside) {
		putBack();
		return kGone;
	}

	if (_holding != kLink)
		return drop(mouse);

	const Outcome outcome = linkTo(mouse);

	// What was on the board is not left hanging from a finger that is gone.
	return isByFinger() && outcome == kDidNothing && !_isNew ? comeBack() : outcome;
}

Hands::Outcome Hands::drop(const Common::Point &mouse) {
	if (_holding == kPart && !_fits)
		return kBlocked;

	const bool moved = _holding == kPart;
	const Common::Point grab = _grab;
	const uint part = _bench.settle(_held);

	letGo();
	choose(part);

	// What sets it off comes after it, held as the other was.
	const int mate = moved ? _bench.mateOf(part) : -1;

	if (mate >= 0 && !_bench.isThere(mate)) {
		hold(mate, grab, mouse, false);
		_isNew = true;
		_dragging = false;
		_tapped = true;
	}

	return kDropped;
}

Hands::Outcome Hands::linkTo(const Common::Point &mouse) {
	const Part &link = _bench.parts()[_held];
	uint slot;
	const int part = _bench.linkable(link, mouse.x, mouse.y, slot);

	// The last pulley again is to go back.
	if (!_linkPulleys.empty() && _bench.boxOf(_linkPulleys.back()).contains(mouse)) {
		_linkPulleys.pop_back();
		return kDidNothing;
	}

	if (part < 0 || part == _linkFrom)
		return kDidNothing;

	if (_bench.parts()[part].isPulley()) {
		if (_linkFrom < 0)
			return kDidNothing;

		for (uint i = 0; i < _linkPulleys.size(); i++) {
			if (_linkPulleys[i] == (uint)part)
				return kDidNothing;
		}

		_linkPulleys.push_back(part);
		return kHooked;
	}

	if (_linkFrom < 0) {
		_linkFrom = part;
		_linkSlot = slot;
		return kHooked;
	}

	if (link.drivesLink() && !_bench.beltReaches(_linkFrom, part))
		return kBlocked;

	if (_linkEnd) {
		_bench.join(_held, _linkFrom, _linkSlot, part, slot, _linkPulleys);
	} else {
		// It was the first of its ends that was loose, and still is that.
		Common::Array<uint> pulleys;

		for (uint i = _linkPulleys.size(); i-- > 0;)
			pulleys.push_back(_linkPulleys[i]);

		_bench.join(_held, part, slot, _linkFrom, _linkSlot, pulleys);
	}

	letGo();

	return kDropped;
}

void Hands::putBack(uint part) {
	letGo();
	choose(-1);
	_bench.putBack(part);
}

void Hands::giveUpOn(Workbench &bench) const {
	if (_holding == kNothing || _holding == kSide)
		return;

	if (_isNew) {
		bench.putBack(_held);
	} else if (_holding == kLink) {
		bench.join(_held, _was.linkA, _was.ropeSlotA, _was.linkB, _was.ropeSlotB, _wasPulleys);
	} else {
		bench.restore(_held, _was);
		bench.settle(_held);
	}
}

void Hands::giveUp() {
	giveUpOn(_bench);
	letGo();
	choose(-1);
}

} // End of namespace Tim
