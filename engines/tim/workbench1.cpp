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

#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/sim.h"
#include "tim/workbench1.h"

/*
 * The board of the first of the games while a machine is put together on it.
 */

namespace Tim {

/** The room that a tool takes, and the trash can of a belt. */
static const int kToolSize = 11;
static const int kTrashWidth = 16;
static const int kTrashHeight = 12;

/** Walls are built from tiles of this size, and only get so long. */
static const int kWallTileSize = 16;
static const int kLongestWall = 240;

/**
 * What things are built from is kept to the grid that the walls of every
 * puzzle are on. The rest goes anywhere.
 */
static const int kPlacementGrid = 16;

/** How much of a part that goes anywhere has to show at the edges. */
static const int kLeastShown = 12;
static const int kFurthestAcross = 565;
static const int kFurthestDown = 357;

/** There is always something to point at. */
static const int kLeastSize = 8;

/** How far apart, across or down, a belt can join things. */
static const int kBeltReach = 140;

/** How near the pointer has to come to an end before it answers. */
static const int kLinkEndReach = 8;

FirstWorkbench::FirstWorkbench(Renderer &renderer, bool evenMore) :
	Workbench(renderer, false), _level(nullptr), _evenMore(evenMore), _freeform(false), _ownBin(false),
	_placedFirst(0), _placement(kPlacementMoving) {
}

// What is on the board, and in the bin

/** Whether two parts go under the same picture in the bin. */
static bool sameKind(const Part &a, const Part &b) {
	// A wall that stands is another thing from one that lies.
	if (a.isWall() && (a.width1 < a.height1) != (b.width1 < b.height1))
		return false;

	return a.type == b.type && a.appearance == b.appearance;
}

uint FirstWorkbench::slotFor(const Part &part) {
	for (uint i = 0; i < _bin.size(); i++) {
		if (sameKind(_bin[i].part, part))
			return i;
	}

	BinSlot slot;

	slot.part = part;
	slot.part.unjoin();
	slot.part.flags3 &= ~kPartLocked;
	slot.part.placement = kPlacementBin;
	slot.part.binSlot = _bin.size();
	_bin.push_back(slot);

	return _bin.size() - 1;
}

void FirstWorkbench::open(const Level &level, const Common::Array<Part> *kinds) {
	// There is one of everything there is, and nothing on the board.
	const Common::Array<Part> &parts = kinds ? *kinds : level.parts();

	_level = &level;
	_freeform = kinds != nullptr;
	_ownBin = false;
	_parts.clear();
	_bin.clear();

	for (uint i = 0; i < parts.size(); i++) {
		// Bin entries repeat once per copy the player is given.
		if (parts[i].placement == kPlacementBin)
			_bin[slotFor(parts[i])].count++;
		else
			_parts.push_back(parts[i]);
	}

	_placedFirst = _parts.size();
}

void FirstWorkbench::openMachine(const Level &level, const Common::Array<Part> &kinds) {
	open(level, &kinds);

	if (level.ownBin())
		clearBin();

	for (uint i = 0; i < level.parts().size(); i++) {
		const Part &part = level.parts()[i];

		if (part.placement == kPlacementBin) {
			_bin[slotFor(part)].count++;
		} else {
			_parts.push_back(part);
			_parts.back().binSlot = -1;
		}
	}

	// All of it is the player's.
	_placedFirst = 0;
}

void FirstWorkbench::setParts(const Common::Array<Part> &parts, uint placedFirst) {
	_parts = parts;
	_placedFirst = placedFirst;
}

void FirstWorkbench::listBin(Common::Array<BinEntry> &bin) const {
	bin.clear();

	// There is no end to them when building something of one's own.
	for (uint i = 0; i < _bin.size(); i++) {
		if (isEndless() || _bin[i].count)
			bin.push_back(BinEntry(i, isEndless() ? 0 : _bin[i].count));
	}
}

void FirstWorkbench::clearBin() {
	for (uint i = 0; i < _bin.size(); i++)
		_bin[i].count = 0;

	_ownBin = true;
}

void FirstWorkbench::creditToBin(const Part &part) {
	if (isEndless())
		return;

	if (part.binSlot >= 0 && part.binSlot < (int)_bin.size())
		_bin[part.binSlot].count++;
	else if (_freeform)
		_bin[slotFor(part)].count++;
}

int FirstWorkbench::take(uint16 slot, int like) {
	if (slot >= _bin.size() || !(_bin[slot].count || isEndless()))
		return -1;

	if (!isEndless())
		_bin[slot].count--;

	_placement = kPlacementMoving;
	_parts.push_back(_bin[slot].part);

	return _parts.size() - 1;
}

void FirstWorkbench::putBack(uint index) {
	if (index < _placedFirst || index >= _parts.size())
		return;

	Common::Array<bool> doomed;

	doomed.resize(_parts.size());

	for (uint i = 0; i < _parts.size(); i++)
		doomed[i] = false;

	doomed[index] = true;

	// Nor can a rope do without a pulley that it goes over.
	for (uint i = _placedFirst; i < _parts.size(); i++) {
		if (!_parts[i].isLink() || _parts[i].drivesLink())
			continue;

		Common::Array<uint> path;

		followRope(_parts, _parts[i], path);

		for (uint k = 0; k < path.size(); k++)
			doomed[i] = doomed[i] || path[k] == index;
	}

	// A belt cannot stay up once either of the parts it is strung between
	// has gone, and taking that belt down may in turn strand another.
	bool changed = true;

	while (changed) {
		changed = false;

		for (uint i = 0; i < _parts.size(); i++) {
			const Part &part = _parts[i];

			if (doomed[i] || !part.isLink())
				continue;

			const bool lostA = part.linkA >= 0 && doomed[part.linkA];
			const bool lostB = part.linkB >= 0 && doomed[part.linkB];

			if (lostA || lostB) {
				doomed[i] = true;
				changed = true;
			}
		}
	}

	for (uint i = 0; i < _parts.size(); i++) {
		if (!doomed[i])
			continue;

		if (!_parts[i].isLink())
			unplug(_parts, i);
		else if (!_parts[i].drivesLink() && _parts[i].linkA >= 0 && _parts[i].linkB >= 0)
			untieRope(_parts, _parts[i]);
	}

	// Parts name the ones they are joined to by position in this list, so rebuilding
	// it means remapping every one of those references.
	Common::Array<int> remap;
	Common::Array<Part> kept;

	remap.resize(_parts.size());

	for (uint i = 0; i < _parts.size(); i++) {
		if (doomed[i]) {
			remap[i] = -1;

			if (i >= _placedFirst)
				creditToBin(_parts[i]);

			continue;
		}

		remap[i] = (int)kept.size();
		kept.push_back(_parts[i]);
	}

	for (uint i = 0; i < kept.size(); i++) {
		Part &part = kept[i];

		int16 *const joined[] = {&part.linkA, &part.linkB, &part.plugA, &part.plugB, &part.connected1,
								 &part.connected2, &part.ropeNeighbourA, &part.ropeNeighbourB};

		for (uint k = 0; k < ARRAYSIZE(joined); k++) {
			// A rope keeps other things than parts in the last few.
			if (part.isLink() && k >= 2)
				break;

			if (*joined[k] >= 0 && *joined[k] < (int)remap.size())
				*joined[k] = (int16)remap[*joined[k]];
		}
	}

	_parts = kept;
}

int FirstWorkbench::layOutAnswer() {
	// The pieces come after the puzzle's own parts in the file, so a belt
	// naming the two it joins names them by the same numbers the board uses.
	const Common::Array<Part> &shipped = _level->parts();
	int placed = 0;

	for (uint i = 0; i < shipped.size(); i++) {
		const Part &piece = shipped[i];

		if (piece.placement != kPlacementBin)
			continue;

		// A belt belongs to the two parts it is strung between; everything
		// else belongs somewhere on the board.
		if (piece.isLink()) {
			if (piece.linkA < 0 || piece.linkB < 0
				|| piece.linkA >= (int16)_parts.size() || piece.linkB >= (int16)_parts.size())
				continue;
		} else if (piece.x <= 0 && piece.y <= 0) {
			continue;
		}

		Part copy = piece;

		copy.unjoin();
		copy.placement = kPlacementMoving;

		for (uint b = 0; b < _bin.size(); b++) {
			if (_bin[b].count && sameKind(_bin[b].part, piece)) {
				copy.binSlot = b;
				_bin[b].count--;
				break;
			}
		}

		_parts.push_back(copy);

		if (piece.isLink())
			join(_parts.size() - 1, piece.linkA, piece.ropeSlotA, piece.linkB, piece.ropeSlotB, Common::Array<uint>());
		else
			connect(_parts.size() - 1);

		placed++;
	}

	return placed;
}

// Moving a part about

void FirstWorkbench::place(uint part) {
	if (_parts[part].placement == kPlacementBin)
		_parts[part].placement = _parts[part].isLink() ? kPlacementMoving : _placement;
}

void FirstWorkbench::connect(uint part) {
	if (_parts[part].flags3 & kPartNeedsPower)
		plugIn(_parts, part);

	// The ropes the player tied to it may pull another way now.
	for (uint i = _placedFirst; i < _parts.size(); i++) {
		if (isThere(i) && _parts[i].isLink() && !_parts[i].drivesLink())
			turnPulleys(_parts, _parts[i]);
	}
}

void FirstWorkbench::lift(uint part) {
	_placement = _parts[part].placement;

	// What is plugged into it does not come along.
	if (_parts[part].flags3 & kPartGivesPower)
		unplug(_parts, part);
}

void FirstWorkbench::keepOnBoard(const Part &part, int &x, int &y) const {
	const int width = MAX<int>(part.width1, 8);
	const int height = MAX<int>(part.height1, 8);
	int left = x + _level->originX();
	int top = y + _level->originY();

	// Things may hang over the edges, as long as some of them shows.
	if (part.flags3 & kPartGoesAnywhere) {
		left = CLIP(left, kLeastShown - width, kFurthestAcross);
		top = CLIP(top, kLeastShown - height, kFurthestDown);
	} else {
		left = CLIP(left, 1 - width, kPlayfieldWidth - 1) & ~(kPlacementGrid - 1);
		top = CLIP(top, 1 - height, kPlayfieldHeight - 1) & ~(kPlacementGrid - 1);

		if (left + width <= 0)
			left += kPlacementGrid;

		if (top + height <= 0)
			top += kPlacementGrid;
	}

	x = left - _level->originX();
	y = top - _level->originY();
}

void FirstWorkbench::carry(uint part, int x, int y) {
	x -= _level->originX();
	y -= _level->originY();
	keepOnBoard(_parts[part], x, y);
	_parts[part].x = (int16)x;
	_parts[part].y = (int16)y;
	place(part);
	connect(part);
}

bool FirstWorkbench::fits(uint part) const {
	Common::Array<Part> parts;

	for (uint i = 0; i < _parts.size(); i++) {
		if (isThere(i) && !_parts[i].isLink() && i != part)
			parts.push_back(_parts[i]);
	}

	// The last of them is the one that is asked about.
	parts.push_back(_parts[part]);
	parts.back().placement = kPlacementMoving;

	for (uint i = 0; i < parts.size(); i++)
		parts[i].unjoin();

	return Simulation::lastFits(_renderer, *_level, parts, _evenMore);
}

uint FirstWorkbench::settle(uint part) {
	connect(part);

	// A belt that is too long by now comes off.
	for (uint i = _parts.size(); i > _placedFirst; i--) {
		const Part &belt = _parts[i - 1];

		if (isThere(i - 1) && belt.drivesLink() && belt.linkA >= 0 && belt.linkB >= 0
			&& !beltReaches(belt.linkA, belt.linkB)) {
			putBack(i - 1);

			if (i - 1 < part)
				part--;
		}
	}

	return part;
}

void FirstWorkbench::turn(uint part, bool over) {
	_parts[part].flags2 ^= over ? kAppearanceFlipVert : kAppearanceFlipHoriz;
	connect(part);
}

void FirstWorkbench::setLength(Part &part, int wanted, ToolKind by) const {
	const bool upright = by == kToolTop || by == kToolBottom;
	const bool fromStart = by == kToolLeft || by == kToolTop;

	if (part.isWall()) {
		// Stretching one the other way stands it up, or lays it down.
		const int now = CLIP(wanted & ~(kWallTileSize - 1), part.type == kPartBrickWall ? 16 : 32, kLongestWall);

		if (fromStart && upright)
			part.y = (int16)(part.y - (now - part.height1));
		else if (fromStart)
			part.x = (int16)(part.x - (now - part.width1));

		part.width1 = part.width2 = (int16)(upright ? kWallTileSize : now);
		part.height1 = part.height2 = (int16)(upright ? now : kWallTileSize);
		return;
	}

	// Otherwise the artwork holds the lengths it comes in, so take whichever
	// is nearest what is being asked for.
	const Bitmap *bitmap = _renderer.bitmapForPart(part.type);

	if (!bitmap || !bitmap->frameCount())
		return;

	int best = -1, bestGap = 0;

	for (uint i = 0; i < bitmap->frameCount(); i++) {
		const Graphics::Surface *frame = bitmap->frame(i);

		if (!frame || !frame->w)
			continue;

		const int gap = ABS(frame->w - wanted);

		if (best < 0 || gap < bestGap) {
			best = (int)i;
			bestGap = gap;
		}
	}

	if (best < 0 || best == (int)part.appearance)
		return;

	// Some of the pictures are a little wider than what they are of.
	const int now = bitmap->frame(best)->w & ~(kWallTileSize - 1);

	if (fromStart)
		part.x = (int16)(part.x - (now - part.width2));

	part.appearance = (uint16)best;
	part.width1 = part.width2 = (int16)now;

	// The wheel of a conveyor is somewhere else in each of its lengths, and
	// each has a picture for every step of its going round.
	static const byte wheels[] = {9, 23, 38, 44, 59};

	if (part.type == kPartConveyor && best / 7 < ARRAYSIZE(wheels))
		part.beltAnchorX = wheels[best / 7];
}

void FirstWorkbench::stretch(uint index, ToolKind side, int to) {
	// Stretching follows the pointer over the grid, with the far end staying
	// put, as far as there is room for it.
	const bool upright = side == kToolTop || side == kToolBottom;
	const bool fromStart = side == kToolLeft || side == kToolTop;
	const Part before = _parts[index];
	const int near = upright ? before.y + _level->originY() : before.x + _level->originX();
	const int far = near + (upright ? before.height2 : before.width2);
	const int at = CLIP<int>(to, 0, (upright ? kPlayfieldHeight : kPlayfieldWidth) - 1) & ~(kWallTileSize - 1);
	bool isGood = false;

	for (int wanted = fromStart ? far - at : at + kWallTileSize - near; !isGood; wanted -= kWallTileSize) {
		_parts[index] = before;
		setLength(_parts[index], wanted, side);
		isGood = fits(index);

		if (wanted <= kWallTileSize)
			break;
	}

	if (!isGood)
		_parts[index] = before;

	connect(index);
}

// Picking something out

Common::Point FirstWorkbench::endOf(const Part &link, uint end) const {
	const int on = end ? link.linkB : link.linkA;

	if (on < 0 || on >= (int)_parts.size())
		return Common::Point(-1000, -1000);

	return anchorOf(link, on, end ? link.ropeSlotB : link.ropeSlotA);
}

Common::Rect FirstWorkbench::boxOf(uint index) const {
	const Part &part = _parts[index];

	if (part.isLink()) {
		const Common::Point at = endOf(part, _end);

		return Common::Rect(at.x - kLinkEndReach, at.y - kLinkEndReach, at.x + kLinkEndReach + 1, at.y + kLinkEndReach + 1);
	}

	const int left = part.x + _level->originX();
	const int top = part.y + _level->originY();

	return Common::Rect(left, top, left + MAX<int>(part.width1, kLeastSize), top + MAX<int>(part.height1, kLeastSize));
}

Common::Point FirstWorkbench::middleOf(uint part) const {
	return Common::Point(MAX<int>(_parts[part].width1, kLeastSize) / 2, MAX<int>(_parts[part].height1, kLeastSize) / 2);
}

Common::Rect FirstWorkbench::trashOf(const Part &link, uint end) const {
	const Common::Point at = endOf(link, end);
	const int on = end ? link.linkB : link.linkA;
	const int away = (on >= 0 && on < (int)_parts.size() ? MAX(_parts[on].beltRadius(), 4) : 4) + 2;

	// Up and to the right of the end, clear of the ring drawn round it.
	return Common::Rect(at.x + away, at.y - away - kTrashHeight, at.x + away + kTrashWidth, at.y - away);
}

Common::Rect FirstWorkbench::lockOf(const Part &link, uint end) const {
	if (!mayLock())
		return Common::Rect();

	// Next to the trash can.
	const Common::Rect trash = trashOf(link, end);

	return Common::Rect(trash.right + 1, trash.top, trash.right + 1 + kToolSize, trash.bottom);
}

void FirstWorkbench::listTools(uint index, bool withInfo, Common::Array<BoardTool> &tools) const {
	const Part &part = _parts[index];
	const Common::Rect box = boxOf(index);
	const bool locked = isLocked(index);
	const auto add = [&](ToolKind kind, int x, int y) {
		tools.push_back(BoardTool(kind, Common::Rect(x, y, x + kToolSize, y + kToolSize)));
	};

	tools.clear();

	if (part.isLink()) {
		if (!locked)
			tools.push_back(BoardTool(kToolTrash, trashOf(part, _end)));

		if (mayLock())
			tools.push_back(BoardTool(locked ? kToolUnlock : kToolLock, lockOf(part, _end)));

		return;
	}

	// All round the part, one at each corner and one in the middle of each side.
	if (!locked) {
		add(kToolTrash, box.left - kToolSize - 1, box.top - kToolSize);

		if (part.mayFlipHoriz())
			add(kToolTurn, box.left - kToolSize - 1, box.bottom + 1);

		if (part.mayFlipVert())
			add(kToolTurnOver, box.right, box.bottom + 1);
	}

	if (mayLock())
		add(locked ? kToolUnlock : kToolLock, box.right, box.top - kToolSize);

	if (locked)
		return;

	if (part.flags2 & kPartWider) {
		add(kToolLeft, box.left - kToolSize - 1, box.top + box.height() / 2 - 5);
		add(kToolRight, box.right, box.top + box.height() / 2 - 5);
	}

	if (part.flags2 & kPartTaller) {
		add(kToolTop, box.left + box.width() / 2 - 6, box.top - kToolSize);
		add(kToolBottom, box.left + box.width() / 2 - 6, box.bottom + 1);
	}
}

int FirstWorkbench::partAt(int x, int y, int chosen, bool scenery) const {
	int locked = -1;

	// Later parts are drawn on top, so search backwards.
	for (uint i = _parts.size(); i-- > _placedFirst;) {
		if (!isThere(i) || _parts[i].isLink() || !boxOf(i).contains(x, y))
			continue;

		// Something that is locked only counts where there is nothing else.
		if (!isLocked(i))
			return i;

		if (locked < 0)
			locked = i;
	}

	return locked;
}

int FirstWorkbench::partWithToolAt(int x, int y) const {
	Common::Array<BoardTool> tools;

	for (uint i = _parts.size(); i-- > _placedFirst;) {
		if (!isThere(i) || _parts[i].isLink())
			continue;

		listTools(i, false, tools);

		for (uint k = 0; k < tools.size(); k++) {
			if (tools[k].box.contains(x, y))
				return i;
		}
	}

	return -1;
}

// Belts and ropes

bool FirstWorkbench::beltReaches(uint from, uint to) const {
	return ABS(_parts[from].x - _parts[to].x) <= kBeltReach && ABS(_parts[from].y - _parts[to].y) <= kBeltReach;
}

int FirstWorkbench::linkable(const Part &link, int x, int y, uint &slot) const {
	int best = -1;
	uint nearest = 0;

	slot = 0;

	// Anywhere on a part will do, but where they overlap it is the nearest
	// wheel, or end to tie something to, that the player was aiming at.
	for (uint i = 0; i < _parts.size(); i++) {
		const Part &part = _parts[i];
		uint at = 0;

		if (!isThere(i) || part.isLink() || !boxOf(i).contains(x, y))
			continue;

		if (link.drivesLink()) {
			bool taken = !part.takesBelt();

			// One wheel carries one belt.
			for (uint k = 0; k < _parts.size() && !taken; k++)
				taken = isThere(k) && _parts[k].drivesLink() && (_parts[k].linkA == (int)i || _parts[k].linkB == (int)i);

			if (taken)
				continue;
		} else if (part.isPulley()) {
			if (part.ropeNeighbourA >= 0 || part.ropeNeighbourB >= 0)
				continue;
		} else {
			if (!part.ropeEnds())
				continue;

			// Only one rope can be tied to each end of a thing.
			if (part.type == kPartTeeter && ABS(x - anchorOf(link, i, 1).x) < ABS(x - anchorOf(link, i, 0).x))
				at = 1;

			if ((at ? part.connected2 : part.connected1) >= 0)
				continue;
		}

		const uint away = anchorOf(link, i, at).sqrDist(Common::Point(x, y));

		if (best < 0 || away < nearest) {
			best = i;
			slot = at;
			nearest = away;
		}
	}

	return best;
}

int FirstWorkbench::linkAt(int x, int y, uint &end) const {
	int best = -1;
	uint nearest = 0;

	// Only what the player strung up can be unhooked, and the end nearest
	// the pointer wins when two of them sit on the same pulley.
	for (uint i = _placedFirst; i < _parts.size(); i++) {
		if (!_parts[i].isLink() || !isThere(i))
			continue;

		for (uint k = 0; k < 2; k++) {
			const uint away = endOf(_parts[i], k).sqrDist(Common::Point(x, y));

			// The tools count as part of the end, so that they stay up while
			// the pointer travels onto them.
			if (away > kLinkEndReach * kLinkEndReach && !trashOf(_parts[i], k).contains(x, y)
				&& !lockOf(_parts[i], k).contains(x, y))
				continue;

			if (best < 0 || away < nearest) {
				best = i;
				nearest = away;
				end = k;
			}
		}
	}

	return best;
}

} // End of namespace Tim
