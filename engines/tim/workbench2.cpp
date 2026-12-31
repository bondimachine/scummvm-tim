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

#include "tim/anm.h"
#include "tim/gfx.h"
#include "tim/kinds.h"
#include "tim/workbench2.h"

/*
 * The board of The Incredible Machine 2 while a machine is put together on it.
 */

namespace Tim {

/** Of a part that is gone for good, whose number something else can have. */
static const uint16 kNoType = 0xffff;

/** What comes in the bin along with something else. */
static const uint16 kRemote = 0x37;

/** The board, and how much of a part has to show at its edges. */
static const int kBoardRight = 560;
static const int kBoardBottom = 376;
static const int kLeastShown = 4;

/** Most parts go on a grid, that begins halfway through one of its squares. */
static const int kGrid = 16;
static const int kFineGrid = 8;

/** How far a belt goes, squared. */
static const int kLongestBelt = 0x4c90;

/** What there is around a tie to grab a rope by. */
static const int kTieWidth = 16;
static const int kTieHeight = 14;

/**
 * The order in which the bin has the parts. The scenery comes after the rest,
 * which is how it is on file, but they are never seen together.
 */
static const byte kBinOrder[] = {
	0x00, 0x09, 0x44, 0x2b, 0x3b, 0x3f, 0x57, 0x1c, 0x2c, 0x01, 0x7d, 0x53, 0x54, 0x30, 0x55, 0x38,
	0x3c, 0x52, 0x2e, 0x2f, 0x61, 0x62, 0x39, 0x58, 0x6a, 0x69, 0x68, 0x67, 0x66, 0x7e, 0x65, 0x02,
	0x64, 0x63, 0x76, 0x77, 0x75, 0x49, 0x35, 0x04, 0x4f, 0x6d, 0x8b, 0x03, 0x0a, 0x4c, 0x07, 0x17,
	0x4d, 0x25, 0x1b, 0x11, 0x6c, 0x0b, 0x19, 0x1d, 0x1e, 0x8a, 0x2d, 0x4e, 0x4b, 0x12, 0x13, 0x24,
	0x50, 0x46, 0x4a, 0x16, 0x43, 0x6b, 0x3e, 0x18, 0x33, 0x51, 0x89, 0x32, 0x1a, 0x78, 0x15, 0x26,
	0x60, 0x5b, 0x5c, 0x5d, 0x5f, 0x5e, 0x94, 0x06, 0x1f, 0x05, 0x08, 0x0e, 0x56, 0x28, 0x59, 0x5a,
	0x10, 0x45, 0x27, 0x40, 0x74, 0x0d, 0x23, 0x3a, 0x42, 0x34, 0x2a, 0x0c, 0x0f, 0x3d, 0x36, 0x47,
	0x88, 0x20, 0x21, 0x22, 0x41, 0x7f, 0x79, 0x7a, 0x7b, 0x7c, 0x6e, 0x8d, 0x6f, 0x8e, 0x70, 0x8c,
	0x71, 0x72, 0x8f, 0x73, 0x80, 0x90, 0x91, 0x81, 0x92, 0x93, 0x85, 0x86, 0x87, 0x82, 0x83, 0x84
};

/** Those that only turn up on some days of the year, or in the puzzles. */
static bool isSeldomSeen(uint16 type) {
	return type >= 0x20 && type <= 0x22;
}

// What the machine has to say about the parts

const Body *LaterSimulation::bodyOf(uint part) const {
	for (uint i = 0; i < _bodies.size(); i++) {
		if (_bodies[i]->part == (int)part)
			return _bodies[i];
	}

	return nullptr;
}

bool LaterSimulation::isBlocked(uint part) const {
	const Body *const body = bodyOf(part);

	return body && blocked(body);
}

int LaterSimulation::isWithin(uint part, int x, int y) const {
	const Body *const body = bodyOf(part);
	bool within = false;

	if (!body || body->corners < 3)
		return -1;

	x -= body->x;
	y -= body->y;

	for (uint i = 0; i < body->corners; i++) {
		const Corner &from = body->outline[i];
		const Corner &to = body->cornerAfter(i);

		if ((from.y > y) != (to.y > y) && x < (to.x - from.x) * (y - from.y) / (to.y - from.y) + from.x)
			within = !within;
	}

	return within;
}

/** Whichever of some looks comes after the one that a part has. */
static int lookAfter(int look, const int *looks, uint count) {
	uint at = 0;

	for (uint i = 0; i < count; i++) {
		if (looks[i] == look)
			at = i;
	}

	return looks[(at + 1) % count];
}

void LaterSimulation::turnAbout(Part &part) const {
	Body body;
	int looks[6];

	body.type = part.type;
	body.picture = (int16)part.appearance;

	const auto fromStarts = [&](const byte *starts, uint count) {
		for (uint i = 0; i < count; i++)
			looks[i] = startOf(&body, starts[i]);

		part.appearance = lookAfter(body.picture, looks, count);
	};

	switch (part.type) {
	case 0x03: case 0x8b:
		part.appearance = part.appearance ? 0 : 2;
		return;

	case 0x12: {
		static const byte kStarts[] = {0x01, 0x04, 0x29, 0x2f, 0x22, 0x07};

		// Not one after the other: it turns over first.
		fromStarts(kStarts, ARRAYSIZE(kStarts));
		return;
	}

	case 0x15:
		part.appearance = part.appearance < 4 ? 4 : 0;
		return;

	case 0x17: case 0x5a:
		part.flags2 ^= kAppearanceFlipVert;
		return;

	case 0x24: {
		static const byte kStarts[] = {0x02, 0x0c, 0x19};

		fromStarts(kStarts, ARRAYSIZE(kStarts));
		return;
	}

	case 0x2f: case 0x39: {
		static const byte kNext[] = {2, 0, 3, 1};

		part.appearance = kNext[part.appearance & 3];
		return;
	}

	case 0x35: {
		static const byte kStarts[] = {0x06, 0x0d, 0x08, 0x0b};

		fromStarts(kStarts, ARRAYSIZE(kStarts));
		return;
	}

	case 0x46: {
		static const byte kStarts[] = {0x02, 0x0d, 0x12};

		fromStarts(kStarts, ARRAYSIZE(kStarts));
		return;
	}

	case 0x58:
		if (body.picture < startOf(&body, 0x15)) {
			part.appearance = startOf(&body, 0x15);

			if (!part.flipVert())
				part.flags2 |= kAppearanceFlipHoriz;

			part.flags2 &= ~kAppearanceFlipVert;
		} else {
			part.appearance = 0;

			if (part.flipHoriz())
				part.flags2 |= kAppearanceFlipVert;

			part.flags2 &= ~kAppearanceFlipHoriz;
		}

		return;

	case 0x5b: case 0x5c: case 0x5d: case 0x5e:
		part.appearance = (part.appearance + 1) & 3;
		return;

	case 0x5f:
		for (uint i = 0; i < 4; i++)
			looks[i] = nthStart(&body, i * 8);

		part.appearance = lookAfter(body.picture, looks, 4);
		return;

	case 0x75:
		part.appearance = (part.appearance + 7) % 0x38;
		return;

	case 0x77:
		part.appearance = (part.appearance + 1) & 7;
		return;

	default:
		break;
	}

	if (part.mayFlipHoriz() && part.mayFlipVert())
		part.flags2 ^= part.flipHoriz() == part.flipVert() ? kAppearanceFlipHoriz : kAppearanceFlipVert;
	else
		part.flags2 ^= part.mayFlipVert() ? kAppearanceFlipVert : kAppearanceFlipHoriz;
}

// What is on the board, and in the bin

LaterWorkbench::LaterWorkbench(Renderer &renderer, Kinds &kinds) : Workbench(renderer, true), _kinds(kinds), _workshop(false) {
}

void LaterWorkbench::open(const Level &level, bool workshop) {
	_level = level;
	LaterSimulation::renewGoals(_renderer, _level);
	_parts = level.parts();
	_workshop = workshop;

	for (uint i = 0; i < _parts.size(); i++) {
		Part &part = _parts[i];

		if (part.type >= _kinds.count()) {
			part.placement = kPlacementBin;
			part.type = kNoType;
		} else if (workshop) {
			place(i);

			// Scenery is always kept as something that stays there.
			if (part.flags3 & kPartScenery)
				part.flags3 &= ~kPartLocked;
		}
	}

	// In the bin they come as the answer has them, and still tied together.
	for (uint i = 0; i < _parts.size(); i++) {
		Part &part = _parts[i];

		if (part.isLink() && (!isThere(i) || part.linkA < 0 || part.linkB < 0 || !isThere(part.linkA) || !isThere(part.linkB))) {
			release(i);
			part.placement = kPlacementBin;
		}
	}

	for (uint i = 0; i < _parts.size(); i++) {
		if (_parts[i].type == kNoType || isThere(i))
			continue;

		const int mate = _parts[i].type == kPartDetonator || _parts[i].type == kRemote ? _parts[i].connected2 : -1;

		makeFresh(_parts[i]);
		_parts[i].connected2 = mate;
	}

	refresh();

	for (uint i = 0; i < _parts.size(); i++) {
		if (isThere(i) && (_parts[i].flags3 & kPartNeedsPower))
			plugIn(_parts, i);
	}

	refresh();
}

void LaterWorkbench::start(LaterSimulation &machine) const {
	machine.build(_renderer, _kinds, _level, _parts);
}

void LaterWorkbench::refresh() {
	for (uint pass = 0; pass < 2; pass++) {
		_machine.build(_renderer, _kinds, _level, _parts);

		// How it looks hangs on which way it is, and so does where things are
		// tied to it.
		for (uint i = 0; i < _parts.size(); i++) {
			const Part &from = _machine.parts()[i];
			Part &part = _parts[i];

			if (!isThere(i) || part.isLink())
				continue;

			part.appearance = from.appearance;
			part.width1 = from.width1;
			part.height1 = from.height1;

			if (part.isPulley())
				continue;

			part.beltAnchorX = from.beltAnchorX;
			part.beltAnchorY = from.beltAnchorY;
			part.beltAnchorSize = from.beltAnchorSize;
			part.ropeAnchorX = from.ropeAnchorX;
			part.ropeAnchorY = from.ropeAnchorY;
			part.ropeAnchorX2 = from.ropeAnchorX2;
			part.ropeAnchorY2 = from.ropeAnchorY2;
		}

		bool pulleys = false;

		for (uint i = 0; i < _parts.size() && !pass; i++) {
			pulleys = pulleys || (isThere(i) && _parts[i].isPulley());

			if (isThere(i) && _parts[i].isLink() && !_parts[i].drivesLink() && _parts[i].linkA >= 0 && _parts[i].linkB >= 0)
				turnPulleys(_parts, _parts[i], true);
		}

		if (!pulleys)
			break;
	}
}

void LaterWorkbench::makeFresh(Part &part) const {
	const Kind &kind = _kinds[part.type];

	part.flags1 = kind.flags1;
	part.flags2 = kind.flags2;
	part.flags3 = kind.flags3;
	part.unjoin();
	part.appearance = 0;
	part.unknownA = 0;
	part.width1 = part.width2 = kind.width;
	part.height1 = part.height2 = kind.height;
	part.placement = kPlacementBin;

	// It is as heavy as the puzzle has it.
	if (part.type == kPartProgrammableBall)
		part.appearance = part.ball[5];
	else
		part.behavior = 0;
}

void LaterWorkbench::listAll(bool demo, Common::Array<uint16> &types) const {
	/** What the demos of TIM 2 and TIM 3 have, which comes first. */
	static const byte kSecond[] = {
		0x00, 0x1c, 0x06, 0x0e, 0x56, 0x08, 0x05, 0x45, 0x38, 0x65, 0x6d, 0x47, 0x61, 0x58, 0x4e, 0x50, 0x16,
		0xcb, 0xa9, 0x80, 0x99, 0x8e
	};
	static const byte kThird[] = {0x44, 0x01, 0x66, 0x04, 0x0a, 0x07, 0x8b, 0x23, 0x47, 0x27};

	/** The scenery that is on file by itself, and before which of the others it goes. */
	static const uint16 kAdded[][3] = {
		{0xcb, 0xcb, 0x6e}, {0xcd, 0xcd, 0x6e}, {0x10f, 0x10f, 0x6e}, {0x118, 0x118, 0x6e}, {0x96, 0xa7, 0x85}, {0xcb, 0xcb, 0},
		{0xa8, 0xca, 0}, {0xcc, 0x10b, 0}, {0x10f, 0x10f, 0}, {0x10c, 0x10e, 0}, {0x110, 0x118, 0}
	};

	types.clear();

	for (uint i = 0; demo && i < (_kinds.wide() ? ARRAYSIZE(kThird) : ARRAYSIZE(kSecond)); i++)
		types.push_back(_kinds.wide() ? kThird[i] : kSecond[i]);

	// There is nothing else to build with in the third one.
	if (demo && _workshop && _kinds.wide())
		return;

	for (uint i = 0; i <= ARRAYSIZE(kBinOrder); i++) {
		const uint16 type = i < ARRAYSIZE(kBinOrder) ? kBinOrder[i] : 0;

		for (uint k = 0; i && k < ARRAYSIZE(kAdded); k++) {
			for (uint16 added = kAdded[k][0]; kAdded[k][2] == type && added <= kAdded[k][1]; added++)
				types.push_back(added);
		}

		if (i < ARRAYSIZE(kBinOrder))
			types.push_back(type);
	}
}

bool LaterWorkbench::isScenery(uint16 type) const {
	return _kinds[type].flags3 & kPartScenery;
}

void LaterWorkbench::listBin(bool scenery, bool demo, Common::Array<BinEntry> &bin) const {
	Common::Array<uint16> types;

	listAll(demo, types);
	bin.clear();

	for (uint i = 0; i < types.size(); i++) {
		const uint16 type = types[i];
		uint count = 0;

		if (isScenery(type) != scenery)
			continue;

		if (_workshop) {
			// What a demo lacks is there to be looked at.
			if ((_kinds[type].isThere || demo) && !isSeldomSeen(type) && type != 0x41)
				bin.push_back(BinEntry(type));

			continue;
		}

		// Some are in there twice.
		for (uint k = 0; k < bin.size() && !count; k++)
			count = bin[k].type == type;

		if (count)
			continue;

		for (uint k = 0; k < _parts.size(); k++) {
			if (_parts[k].type == type && !isThere(k))
				count++;
		}

		if (count)
			bin.push_back(BinEntry(type, count));
	}
}

/** Whether a part is one of those that a button is for. */
static bool isOfSort(uint16 type, const Kind &kind, BinSort sort) {
	static const uint16 kGears = 0x0001, kRopes = 0x0004;                                       // of flags2
	static const uint16 kElectric = 0x0003, kFire = 0x0004, kPrograms = 0x0400, kSeldom = 0x80; // of flags3
	static const byte kNone = 0xff;

	if (!kind.isThere)
		return false;

	/** Those that belong there whatever is known about them. */
	static const byte kThese[kSortCount][28] = {
		{kNone},
		{kNone},
		{0x08, kNone},
		{0x0a, 0x4c, 0x4d, 0x25, kNone},
		{0x00, 0x09, 0x44, 0x2b, 0x3b, 0x3f, 0x57, 0x1c, 0x2c, kNone},
		{0x01, 0x7d, 0x53, 0x54, 0x30, 0x55, 0x38, 0x3c, 0x2e, 0x2f, 0x52, 0x66, 0x7e, 0x65, 0x02, 0x64, 0x63, 0x61, 0x62, 0x39, 0x58, 0x6a, 0x69, 0x68, 0x67, kNone},
		{kNone},
		{0x4b, 0x4a, 0x16, 0x4e, 0x1e, 0x1d, 0x19, kNone},
		{0x94, 0x5b, 0x5c, 0x5d, 0x5e, 0x5f, 0x60, kNone},
		{0x42, 0x34, 0x2a, 0x0c, 0x0f, 0x3d, 0x36, 0x3a, 0x1f, 0x06, kNone},
		{kNone},
		{0x76, 0x77, 0x75, 0x49, 0x3f, 0x35, 0x6d, 0x45, 0x27, 0x40, 0x74, 0x23, 0x47, 0x20, 0x21, 0x22, 0x41, 0x10, 0x3e, kNone}
	};

	const bool scenery = (kind.flags3 & kPartScenery) != 0;

	for (const byte *one = kThese[sort]; *one != kNone; one++) {
		if (*one == type)
			return true;
	}

	switch (sort) {
	case kSortAll:
		return !scenery;
	case kSortScenery:
		return scenery && !(kind.flags3 & kSeldom);
	case kSortGear:
		return (kind.flags2 & kGears) != 0;
	case kSortRope:
		return (kind.flags2 & kRopes) != 0;
	case kSortElectric:
		return (kind.flags3 & kElectric) != 0;
	case kSortFire:
		return (kind.flags3 & kFire) != 0;
	case kSortProgram:
		return (kind.flags3 & kPrograms) != 0 && type != 0x7f;
	default:
		return false;
	}
}

void LaterWorkbench::listSorted(BinSort sort, Common::Array<BinEntry> &bin) const {
	Common::Array<uint16> types;

	listAll(false, types);
	bin.clear();

	for (uint i = 0; i < types.size(); i++) {
		if (!isSeldomSeen(types[i]) && types[i] != 0x41 && isOfSort(types[i], _kinds[types[i]], sort))
			bin.push_back(BinEntry(types[i]));
	}
}

void LaterWorkbench::place(uint part) {
	_parts[part].placement = _kinds[_parts[part].type].flags1 & kBodyFirmKind ? kPlacementFixed : kPlacementMoving;
}

int LaterWorkbench::take(uint16 type, int like) {
	uint found = _parts.size();

	for (uint i = 0; i < _parts.size() && found == _parts.size(); i++) {
		if (_parts[i].type == (_workshop ? kNoType : type) && !isThere(i))
			found = i;
	}

	if (found == _parts.size()) {
		if (!_workshop)
			return -1;

		_parts.push_back(Part());
	}

	Part &part = _parts[found];
	const int mate = part.connected2;

	if (_workshop) {
		const Kind &kind = _kinds[type];
		const Animation *const art = _renderer.animationForPart(kPartProgrammableBall);
		const int16 ball[] = {(int16)kind.density, kind.bounce, kind.friction, 0, kind.mass, (int16)(art ? art->startOf(5) : 0)};

		part = Part();
		part.type = type;

		for (uint i = 0; i < ARRAYSIZE(ball); i++)
			part.ball[i] = ball[i];
	}

	makeFresh(part);

	// What can be made longer does not start as short as it can be.
	if ((part.flags2 & kPartWider) && _kinds[type].solidWidth)
		setLength(part, true, _kinds[type].solidWidth);

	if (like >= 0 && !part.isLink()) {
		static const uint16 kWays = kAppearanceFlipHoriz | kAppearanceFlipVert;
		const Part &other = _parts[like];

		part.appearance = other.appearance;
		part.flags2 = (part.flags2 & ~kWays) | (other.flags2 & kWays);
		part.width2 = other.width2;
		part.height2 = other.height2;

		if (type == kPartColorBlock || type == kPartMessage || type == kPartPhazer)
			part.behavior = other.behavior;

		if (type == kPartProgrammableBall) {
			for (uint i = 0; i < ARRAYSIZE(part.ball); i++)
				part.ball[i] = other.ball[i];
		}
	}

	if (!part.isLink())
		place(found);

	// There is no use for one of these without the other.
	if (type == kPartDetonator) {
		int other = mate;

		if (_workshop)
			other = take(kRemote);

		if (other >= 0 && other < (int)_parts.size()) {
			_parts[found].connected2 = other;
			_parts[other].connected2 = found;
			_parts[other].placement = kPlacementBin;
		}
	}

	refresh();

	return found;
}

int LaterWorkbench::mateOf(uint part) const {
	const Part &one = _parts[part];
	const int other = one.type == kPartDetonator || one.type == kRemote ? one.connected2 : -1;

	return other >= 0 && other < (int)_parts.size() ? other : -1;
}

void LaterWorkbench::remove(uint part) {
	Part &gone = _parts[part];

	gone.placement = kPlacementBin;

	if (!_workshop)
		return;

	gone.type = kNoType;

	// It cannot be waited for any more.
	Common::Array<LevelGoal> &goals = _level.goals();

	for (uint i = goals.size(); i-- > 0;) {
		if (goals[i].part == (int)part)
			goals.remove_at(i);
	}
}

void LaterWorkbench::dropLinks(uint part) {
	for (uint i = 0; i < _parts.size(); i++) {
		if (!isThere(i) || !_parts[i].isLink())
			continue;

		if (_parts[i].linkA == (int)part || _parts[i].linkB == (int)part) {
			release(i);
			remove(i);
			continue;
		}

		// A rope that went over a pulley goes on without it.
		if (_parts[part].isPulley() && !_parts[i].drivesLink()) {
			Common::Array<uint> pulleys;
			bool over = false;

			pulleysOf(i, pulleys);

			for (uint k = pulleys.size(); k-- > 0;) {
				if (pulleys[k] == part) {
					pulleys.remove_at(k);
					over = true;
				}
			}

			if (over) {
				untieRope(_parts, _parts[i]);
				tieRope(_parts, _parts[i], pulleys, true);
			}
		}
	}
}

void LaterWorkbench::putBack(uint part) {
	const int mate = mateOf(part);

	if (_parts[part].isLink()) {
		release(part);
	} else {
		dropLinks(part);

		if (!_parts[part].isPulley())
			unplug(_parts, part);
	}

	if (!_workshop)
		makeFresh(_parts[part]);

	remove(part);

	if (mate >= 0) {
		if (isThere(mate)) {
			dropLinks(mate);
			unplug(_parts, mate);
		}

		if (!_workshop)
			makeFresh(_parts[mate]);

		remove(mate);

		if (!_workshop) {
			_parts[part].connected2 = mate;
			_parts[mate].connected2 = part;
		}
	}

	refresh();
}

// Moving a part about

Common::Rect LaterWorkbench::boxOfEnd(const Part &link, uint end) const {
	const uint part = end ? link.linkB : link.linkA;
	const Common::Point at = anchorOf(link, part, end ? link.ropeSlotB : link.ropeSlotA);
	const int width = link.drivesLink() ? _parts[part].beltAnchorSize : kTieWidth;
	const int height = link.drivesLink() ? _parts[part].beltAnchorSize : kTieHeight;
	const int left = at.x - width / 2, top = at.y - height / 2;

	return Common::Rect(left, top, left + width, top + height);
}

Common::Point LaterWorkbench::middleOf(uint part) const {
	const Part &shown = _machine.parts()[part];

	switch (shown.type) {
	case 0x12: case 0x24: case 0x46: case 0x5b: case 0x5c: case 0x5d: case 0x5f: case 0x75: {
		// There is much more room around these than what is seen of them.
		const Animation *const art = _renderer.animationForPart(shown.type);
		const AnimationFrame *const frame = art ? art->frame(art->frameFor(shown.appearance)) : nullptr;

		if (frame)
			return Common::Point(frame->x + frame->width / 2, frame->y + frame->height / 2);

		break;
	}

	default:
		break;
	}

	return Common::Point(shown.width1 / 2, shown.height1 / 2);
}

Common::Rect LaterWorkbench::boxOf(uint part) const {
	if (_parts[part].isLink() && _parts[part].linkA >= 0 && _parts[part].linkB >= 0)
		return boxOfEnd(_parts[part], _end);

	const Part &shown = _machine.parts()[part];

	return Common::Rect(shown.x, shown.y, shown.x + MAX<int>(shown.width2, 1), shown.y + MAX<int>(shown.height2, 1));
}

void LaterWorkbench::carry(uint part, int x, int y) {
	Part &moved = _parts[part];
	const Common::Rect box = boxOf(part);
	int square = kGrid;

	switch (moved.type) {
	case 0x03: case 0x0e: case 0x56: case 0x8b:
		square = kFineGrid;
		x &= ~(kFineGrid - 1);
		y &= ~(kFineGrid - 1);
		break;

	case 0x39: case 0x58: case 0x61: case 0x62:
		x = (x & ~(kGrid - 1)) + kGrid / 2;
		y = (y & ~(kGrid - 1)) + 3;
		break;

	default:
		if (!(moved.flags3 & kPartGoesAnywhere)) {
			x = (x & ~(kGrid - 1)) + kGrid / 2;
			y = (y & ~(kGrid - 1)) + kGrid / 2;
		} else {
			square = 1;
		}

		break;
	}

	// At the edges, it goes back as many squares as it takes.
	const auto keep = [](int at, int size, int end, int square) {
		while (at + size <= kLeastShown)
			at += square;

		while (at > end - kLeastShown)
			at -= square;

		return at;
	};

	moved.x = keep(x, box.width(), kBoardRight, square);
	moved.y = keep(y, box.height(), kBoardBottom, square);
	place(part);
	refresh();
}

bool LaterWorkbench::beltReaches(uint from, uint to) const {
	int x1, y1, x2, y2;

	_renderer.beltAnchor(_parts[from], x1, y1);
	_renderer.beltAnchor(_parts[to], x2, y2);

	return (x1 - x2) * (x1 - x2) + (y1 - y2) * (y1 - y2) < kLongestBelt;
}

bool LaterWorkbench::beltsReach(uint part) const {
	for (uint i = 0; i < _parts.size(); i++) {
		const Part &belt = _parts[i];

		if (isThere(i) && belt.drivesLink() && (belt.linkA == (int)part || belt.linkB == (int)part)
			&& !beltReaches(belt.linkA, belt.linkB))
			return false;
	}

	return true;
}

bool LaterWorkbench::fits(uint part) const {
	return !_machine.isBlocked(part) && beltsReach(part);
}

uint LaterWorkbench::settle(uint part) {
	// What gives power may do so to anything that is near it now.
	for (uint i = 0; i < _parts.size(); i++) {
		if (isThere(i) && (_parts[i].flags3 & kPartNeedsPower) && (i == part || (_parts[part].flags3 & kPartGivesPower)))
			plugIn(_parts, i);
	}

	refresh();

	return part;
}

bool LaterWorkbench::canTurn(uint part) const {
	return _parts[part].mayFlipHoriz() || _parts[part].mayFlipVert();
}

bool LaterWorkbench::turn(uint part, bool evenIfBlocked) {
	static const uint kMostWays = 8;

	if (!canTurn(part))
		return false;

	const Part was = _parts[part];

	for (uint i = 0; i < kMostWays; i++) {
		_machine.turnAbout(_parts[part]);
		refresh();

		const Part &now = _parts[part];

		if (now.appearance == was.appearance && now.flipHoriz() == was.flipHoriz() && now.flipVert() == was.flipVert())
			return false;

		if (evenIfBlocked || fits(part))
			return true;
	}

	_parts[part] = was;
	refresh();

	return false;
}

void LaterWorkbench::setLength(Part &part, bool across, int length) const {
	(across ? part.width2 : part.height2) = length;

	// A wall, or a pipe, only goes one way.
	switch (part.type) {
	case 0x01: case 0x2e: case 0x30: case 0x38: case 0x3c:
	case 0x52: case 0x53: case 0x54: case 0x55: case 0x7d:
		(across ? part.height2 : part.width2) = 0x10;
		break;

	case 0x61:
		(across ? part.height2 : part.width2) = 0x26;
		break;

	case 0x76:
		(across ? part.height2 : part.width2) = 0x20;
		break;

	case 0x02: case 0x63: case 0x64: case 0x65: case 0x66: case 0x7e:
		part.appearance = length / kGrid - 1;
		break;

	default:
		break;
	}
}

void LaterWorkbench::resize(uint part, int by) {
	const Kind &kind = _kinds[_parts[part].type];
	const bool across = _parts[part].width2 >= _parts[part].height2 || !(_parts[part].flags2 & kPartTaller);
	const int length = (across ? _parts[part].width2 : _parts[part].height2) + by;

	if (!(_parts[part].flags2 & (across ? kPartWider : kPartTaller)))
		return;

	if (length < (across ? kind.leastWidth : kind.leastHeight) || length > (across ? kind.mostWidth : kind.mostHeight))
		return;

	setLength(_parts[part], across, length);
	refresh();
}

void LaterWorkbench::hide(uint part) {
	if (!isThere(part))
		return;

	_parts[part].placement = kPlacementBin;
	refresh();
}

void LaterWorkbench::stretch(uint part, ToolKind side, int to) {
	const Kind &kind = _kinds[_parts[part].type];
	const bool across = side == kToolLeft || side == kToolRight;
	const bool back = side == kToolLeft || side == kToolTop;
	const int least = across ? kind.leastWidth : kind.leastHeight;
	const int most = across ? kind.mostWidth : kind.mostHeight;
	const Part was = _parts[part];
	const int start = across ? was.x : was.y;
	const int length = across ? was.width2 : was.height2;
	const int grid = to & ~(kGrid - 1);
	int wanted = back ? start + length - (grid - kGrid / 2) : grid + kGrid / 2 - start;

	if (most < least)
		return;

	wanted = CLIP(wanted, least, most);

	if (wanted == length)
		return;

	for (; wanted >= least; wanted -= kGrid) {
		Part &now = _parts[part];

		now = was;
		setLength(now, across, wanted);

		if (back)
			(across ? now.x : now.y) = start + length - wanted;

		refresh();

		if (fits(part))
			return;
	}

	_parts[part] = was;
	refresh();
}

void LaterWorkbench::listTools(uint part, bool withInfo, Common::Array<BoardTool> &tools) const {
	static const int kSize = BoardTool::kSize;
	static const int kRight = 559;

	const Common::Rect box = boxOf(part);
	const Part &one = _parts[part];
	const Kind &kind = _kinds[one.type];
	const int left = box.left - kSize;
	const int top = box.top - kSize;
	const int middleX = box.left + (box.width() - kSize) / 2;
	const int middleY = box.top + (box.height() - kSize) / 2;
	const bool scenery = (one.flags3 & kPartScenery) != 0;
	const bool wider = (one.flags2 & kPartWider) != 0;
	const auto add = [&](ToolKind tool, int x, int y) { tools.push_back(BoardTool(tool, x, y)); };

	tools.clear();

	if (_workshop && !scenery) {
		const bool locked = isLocked(part);
		int x = box.right;
		int y = top;

		if (locked && kRight - kSize / 2 <= box.right)
			x = left + kSize / 2;

		if (locked && top < -kSize / 2) {
			x = left + kSize / 2;
			y = box.bottom - kSize / 2;
		}

		add(locked ? kToolUnlock : kToolLock, x, y);
	}

	if (withInfo && !scenery)
		add(kToolInfo, box.right, box.bottom);

	if (scenery) {
		add(kToolFront, box.right, top);
		add(kToolBack, box.right, box.bottom);
	}

	if (isLocked(part))
		return;

	add(kToolTrash, left, top);

	if (one.isLink())
		return;

	if (wider) {
		add(kToolLeft, left, middleY);
		add(kToolRight, box.right, middleY);
	}

	if (one.flags2 & kPartTaller) {
		add(kToolTop, middleX, top);
		add(kToolBottom, middleX, box.bottom);
	}

	if (canTurn(part))
		add(kToolTurn, left, box.bottom);

	if (kind.flags3 & 0x400) {
		if (wider)
			add(kToolSettings, left + kSize / 2 - 2, box.bottom - 8);
		else
			add(kToolSettings, box.right, middleY);
	}

	if (_workshop && (kind.flags3 & 0x8000))
		add(kToolGoal, middleX, top);
}

int LaterWorkbench::partAt(int x, int y, int chosen, bool scenery) const {
	int best = -1;
	int bestAway = 0;

	for (uint i = 0; i < _parts.size(); i++) {
		if (!isThere(i) || _parts[i].isLink() || (!_workshop && isLocked(i)))
			continue;

		if ((_parts[i].flags3 & kPartScenery) && !scenery)
			continue;

		const Common::Rect box = boxOf(i);

		if (!box.contains(x, y))
			continue;

		if ((int)i == chosen)
			return i;

		// One that is pointed at right on it goes before those that only have
		// the pointer near.
		const bool on = _machine.isWithin(i, x, y) == 1;
		const int away = ABS((box.left + box.right) / 2 - x) + ABS((box.top + box.bottom) / 2 - y) + (on ? 0 : 0x4000);

		if (best < 0 || away < bestAway) {
			best = i;
			bestAway = away;
		}
	}

	return best;
}

bool LaterWorkbench::lockAll(bool locked) {
	bool any = false;

	for (uint i = 0; i < _parts.size(); i++) {
		if (isThere(i) && !(_parts[i].flags3 & kPartScenery)) {
			setLocked(i, locked);
			any = true;
		}
	}

	return any;
}

void LaterWorkbench::swapParts(uint a, uint b) {
	SWAP(_parts[a], _parts[b]);

	const auto swapped = [&](int16 &number) {
		if (number == (int)a)
			number = b;
		else if (number == (int)b)
			number = a;
	};

	for (uint i = 0; i < _parts.size(); i++) {
		Part &part = _parts[i];

		swapped(part.linkA);
		swapped(part.linkB);
		swapped(part.plugA);
		swapped(part.plugB);
		swapped(part.ropeNeighbourA);
		swapped(part.ropeNeighbourB);
		swapped(part.connected1);
		swapped(part.connected2);
	}

	for (uint i = 0; i < _level.goals().size(); i++)
		swapped(_level.goals()[i].part);
}

uint LaterWorkbench::reorder(uint part, bool front) {
	// Those that come first are in front.
	while (front ? part > 0 : part + 1 < _parts.size()) {
		const uint next = front ? part - 1 : part + 1;

		swapParts(part, next);
		part = next;
	}

	refresh();

	return part;
}

// Belts and ropes

int LaterWorkbench::linkable(const Part &link, int x, int y, uint &slot) const {
	int best = -1;

	slot = 0;

	for (uint i = 0; i < _parts.size(); i++) {
		const Part &part = _parts[i];

		if (!isThere(i) || part.isLink() || !boxOf(i).contains(x, y))
			continue;

		if (link.drivesLink()) {
			bool taken = !(part.flags2 & 1);

			for (uint k = 0; k < _parts.size(); k++)
				taken = taken || (isThere(k) && _parts[k].drivesLink() && (_parts[k].linkA == (int)i || _parts[k].linkB == (int)i));

			if (!taken)
				best = i;

			continue;
		}

		if (part.isPulley()) {
			if (part.ropeNeighbourA < 0 && part.ropeNeighbourB < 0)
				best = i;

			continue;
		}

		const uint ends = part.ropeEnds();
		int nearest = 0;

		for (uint k = 0; k < ends; k++) {
			bool taken = false;

			for (uint m = 0; m < _parts.size(); m++) {
				const Part &rope = _parts[m];

				taken = taken || (isThere(m) && rope.isLink() && !rope.drivesLink()
								  && ((rope.linkA == (int)i && rope.ropeSlotA == k) || (rope.linkB == (int)i && rope.ropeSlotB == k)));
			}

			const Common::Point at = anchorOf(link, i, k);
			const int away = ABS(at.x - x) + ABS(at.y - y);

			if (!taken && (best != (int)i || away < nearest)) {
				best = i;
				slot = k;
				nearest = away;
			}
		}
	}

	return best;
}

int LaterWorkbench::linkAt(int x, int y, uint &end) const {
	for (uint i = 0; i < _parts.size(); i++) {
		const Part &link = _parts[i];

		if (!isThere(i) || !link.isLink() || (!_workshop && isLocked(i)) || link.linkA < 0 || link.linkB < 0)
			continue;

		for (end = 0; end < 2; end++) {
			if (boxOfEnd(link, end).contains(x, y))
				return i;
		}
	}

	return -1;
}

} // End of namespace Tim
