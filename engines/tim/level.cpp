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

#include "common/debug.h"
#include "common/stream.h"
#include "common/textconsole.h"

#include "tim/level.h"
#include "tim/maths.h"
#include "tim/shapes.h"

namespace Tim {

/** Show whether something is plugged into one of the sockets of a part. */
static void showPlug(Part &part, uint slot, bool in) {
	if (part.type == kPartLaserOutlet) {
		const uint16 color = part.appearance % kLaserColors;
		const uint16 plugs = part.appearance / kLaserColors;

		part.appearance = color + (in ? plugs | 1 << slot : plugs & ~(1 << slot)) * kLaserColors;
		return;
	}

	const uint16 bit = (part.type == kPartGenerator ? 4 : 1) << slot;

	part.appearance = in ? (part.appearance | bit) : (part.appearance & ~bit);
}

/** The same, for all the sockets of a part of The Incredible Machine 2. */
static void showPlugs(Part &part) {
	const uint16 in = (part.plugA >= 0 ? 1 : 0) | (part.plugB >= 0 ? 2 : 0);

	if (part.type == kPartLaserOutlet)
		part.appearance = part.appearance % kLaserColors + in * kLaserColors;
	else
		part.appearance = (part.appearance & ~3) | in;
}

/** What is behind the puzzles that do not say. */
static const byte kUsualBackground = 3;

/** How near a socket a part has to stand to be plugged into it. */
static const int kPlugReach = 8;

/**
 * Base size of a part record, in bytes. A handful of part types carry extra
 * data past the common fields; kPartExtraSize lists how much.
 */
static const uint kPartSize = 48;
static const uint kPartSizeDemo = 42;

/** Extra bytes stored after the common fields and what it is plugged into, by part type. */
static uint partExtraSize(uint16 type, bool demo) {
	if (demo) {
		switch (type) {
		case kPartBelt:
			return 46 - kPartSizeDemo;
		case kPartRope:
			return 48 - kPartSizeDemo;
		case kPartPulley:
			return 46 - kPartSizeDemo;
		default:
			return 0;
		}
	}

	switch (type) {
	case kPartBelt:
		return 52 - kPartSize;
	case kPartRope:
	case kPartSteelCable:
		return 54 - kPartSize;
	case kPartPulley:
		return 56 - kPartSize;
	case kPartProgrammableBall:
		return 60 - kPartSize;
	default:
		return 0;
	}
}

bool isBallType(uint16 type) {
	switch (type) {
	case 0:  // bowling ball
	case 9:  // basketball
	case 28: // baseball
	case 43: // cannonball
	case 44: // tennis ball
	case kPartSuperBall:
	case kPartEightBall:
		return true;
	default:
		return false;
	}
}

bool isMovableType(uint16 type) {
	switch (type) {
	case kPartBalloon:
	case kPartBirdcage:
	case kPartCat:
	case kPartBucket:
	case kPartDynamite:
	case kPartBullet:
	case kPartRocket:
	case kPartMouse:
	case kPartCandle:
	case kPartLooseEnd:
	case kPartCheese:
	case kPartMel:
	case kPartTeapot:
	case kPartTitleWord:
	case kPartCredit:
	case kPartTitleBall:
		return true;
	default:
		return isBallType(type);
	}
}

bool isLinkType(uint16 type) {
	return type == kPartBelt || type == kPartRope || type == kPartSteelCable;
}

Part::Part() :
		type(0), flags1(0), flags2(0), flags3(0), appearance(0),
		width1(0), height1(0), width2(0), height2(0), x(0), y(0),
		unknownA(0), unknownB(0),
		behavior(0), beltAnchorX(0), beltAnchorY(0), beltAnchorSize(0),
		linkA(-1), linkB(-1), ropeAnchorX(0), ropeAnchorY(0), ropeAnchorX2(0), ropeAnchorY2(0),
		ropeSlotA(0), ropeSlotB(0), plugA(-1), plugB(-1),
		ropeNeighbourA(-1), ropeNeighbourB(-1),
		connected1(-1), connected2(-1), placement(kPlacementFixed), binSlot(-1) {
	for (uint i = 0; i < ARRAYSIZE(ball); i++)
		ball[i] = 0;

}

bool Part::makesSense(uint numParts) const {
	static const int farthest = 4096;
	const int16 sizes[] = {width1, height1, width2, height2};
	const int16 joined[] = {linkA, linkB, plugA, plugB, connected1, connected2, ropeNeighbourA, ropeNeighbourB};

	for (uint i = 0; i < ARRAYSIZE(sizes); i++) {
		if (sizes[i] < 0 || sizes[i] > farthest)
			return false;
	}

	if (ABS<int>(x) > farthest || ABS<int>(y) > farthest)
		return false;

	// A rope keeps other things than parts in all but the first two.
	for (uint i = 0; i < (isLink() ? 2 : ARRAYSIZE(joined)); i++) {
		if (joined[i] < -1 || joined[i] >= (int)numParts)
			return false;
	}

	return true;
}

uint16 teeterSide(const Part &part, uint16 side) {
	if (!part.flipHoriz() || side == kTeeterLevel)
		return side;

	return (side == kTeeterLeftDown) ? kTeeterRightDown : kTeeterLeftDown;
}

void followRope(const Common::Array<Part> &parts, const Part &rope, Common::Array<uint> &path) {
	path.clear();

	if (rope.linkA < 0 || rope.linkB < 0)
		return;

	if ((uint)rope.linkA >= parts.size() || (uint)rope.linkB >= parts.size())
		return;

	const uint target = (uint)rope.linkB;
	uint previous = (uint)rope.linkA;

	path.push_back(previous);

	// Step from pulley to pulley, each time taking whichever neighbour is
	// not the one just came from.
	uint current = (uint)parts.size();

	// A see-saw can have a rope on each end, and says where each one goes.
	const int16 first = rope.ropeSlotA ? parts[previous].connected2 : parts[previous].connected1;
	const bool known = first >= 0 && (uint)first < parts.size();

	if (known && parts[first].isPulley())
		current = (uint)first;

	for (uint i = 0; i < parts.size() && !known; i++) {
		if (!parts[i].isPulley())
			continue;

		if ((uint)parts[i].ropeNeighbourA == previous || (uint)parts[i].ropeNeighbourB == previous) {
			current = i;
			break;
		}
	}

	while (current < parts.size() && parts[current].isPulley() && path.size() < parts.size()) {
		path.push_back(current);

		const int16 a = parts[current].ropeNeighbourA;
		const int16 b = parts[current].ropeNeighbourB;
		const int16 next = ((uint)a == previous) ? b : a;

		previous = current;

		if (next < 0 || (uint)next >= parts.size())
			break;

		current = (uint)next;

		if (current == target)
			break;
	}

	path.push_back(target);
}

void Part::unjoin() {
	linkA = linkB = -1;
	plugA = plugB = -1;
	ropeNeighbourA = ropeNeighbourB = -1;
	connected1 = connected2 = -1;
}

void untieRope(Common::Array<Part> &parts, const Part &rope) {
	Common::Array<uint> path;

	followRope(parts, rope, path);

	if (path.empty())
		return;

	(rope.ropeSlotA ? parts[path[0]].connected2 : parts[path[0]].connected1) = -1;
	(rope.ropeSlotB ? parts[path.back()].connected2 : parts[path.back()].connected1) = -1;

	for (uint i = 1; i + 1 < path.size(); i++)
		parts[path[i]].ropeNeighbourA = parts[path[i]].ropeNeighbourB = -1;
}

void tieRope(Common::Array<Part> &parts, const Part &rope, const Common::Array<uint> &pulleys, bool later) {
	const int16 from = rope.linkA;
	const int16 to = rope.linkB;
	const bool any = !pulleys.empty();

	(rope.ropeSlotA ? parts[from].connected2 : parts[from].connected1) = any ? (int16)pulleys[0] : to;
	(rope.ropeSlotB ? parts[to].connected2 : parts[to].connected1) = any ? (int16)pulleys.back() : from;

	for (uint i = 0; i < pulleys.size(); i++) {
		Part &pulley = parts[pulleys[i]];

		pulley.ropeNeighbourA = i + 1 < pulleys.size() ? (int16)pulleys[i + 1] : to;
		pulley.ropeNeighbourB = i ? (int16)pulleys[i - 1] : from;
	}

	turnPulleys(parts, rope, later);
}

/** Which way a pulley is from what the rope goes to next. */
static uint16 pullOn(const Part &pulley, const Part &other, uint slot, bool later) {
	int x = 0, y = 0;

	if (later) {
		if (!other.isPulley()) {
			x = slot ? other.ropeAnchorX2 : other.ropeAnchorX;
			y = slot ? other.ropeAnchorY2 : other.ropeAnchorY;
		}
	} else if (!other.isPulley() && !ropePoint(other.type, other.appearance, other.flipHoriz(), other.flipVert(), slot, x, y)) {
		x = other.ropeAnchorX;
		y = other.ropeAnchorY;
	}

	return (uint16)(angleOf(pulley.x - other.x - x, pulley.y - other.y - y) + 0x2000);
}

void turnPulleys(Common::Array<Part> &parts, const Part &rope, bool later) {
	Common::Array<uint> path;

	followRope(parts, rope, path);

	for (uint i = 1; i + 1 < path.size(); i++) {
		Part &pulley = parts[path[i]];

		const uint16 in = pullOn(pulley, parts[path[i - 1]], i == 1 ? rope.ropeSlotA : 0, later);
		const uint16 out = pullOn(pulley, parts[path[i + 1]], i + 2 == path.size() ? rope.ropeSlotB : 0, later);
		const uint16 between = out - in;
		const bool ahead = between < 0x8000;

		// It faces half way between the two, and the rope goes round it from
		// one side to the other.
		const uint16 middle = ahead ? in + (between >> 1) : out + ((uint16)(in - out) >> 1);
		const uint way = middle >> 14;
		const bool upright = !(way & 1);
		const bool near = (way == 0 || way == 1) == ahead;

		// The wheel of the later games is bigger, and the rope is on the far
		// side of it.
		const byte low = later && !upright ? 4 : 0;
		const byte high = low + (later ? 17 : 15);
		const byte start = near ? low : high;
		const byte stop = near ? high : low;
		const byte side = later ? (way == 1 || way == 2 ? 17 : 4) : (way == 1 || way == 2 ? 6 : 10);

		pulley.appearance = way;

		if (upright) {
			pulley.ropeAnchorX = start;
			pulley.ropeAnchorX2 = stop;
			pulley.ropeAnchorY = pulley.ropeAnchorY2 = side;
		} else {
			pulley.ropeAnchorX = pulley.ropeAnchorX2 = side;
			pulley.ropeAnchorY = start;
			pulley.ropeAnchorY2 = stop;
		}
	}
}

void unplug(Common::Array<Part> &parts, uint index) {
	Part &part = parts[index];
	int16 *const plugs[2] = {&part.plugA, &part.plugB};

	for (uint i = 0; i < 2; i++) {
		if (*plugs[i] < 0 || *plugs[i] >= (int)parts.size())
			continue;

		Part &other = parts[*plugs[i]];

		if (part.flags3 & kPartGivesPower) {
			other.plugA = -1;
			showPlug(part, i, false);
		} else {
			const uint slot = other.plugB == (int)index ? 1 : 0;

			(slot ? other.plugB : other.plugA) = -1;
			showPlug(other, slot, false);
		}

		*plugs[i] = -1;
	}
}

void plugIn(Common::Array<Part> &parts, uint index) {
	Part &part = parts[index];
	const int was = part.plugA;

	for (int i = (int)parts.size() - 1; i >= 0; i--) {
		Part &source = parts[i];

		if (i == (int)index || !(source.flags3 & kPartGivesPower) || source.placement == kPlacementBin)
			continue;

		if (part.x > source.x + source.width1 + kPlugReach || source.x > part.x + part.width1 + kPlugReach
			|| part.y > source.y + source.height1 + kPlugReach || source.y > part.y + part.height1 + kPlugReach)
			continue;

		if (i == was)
			return;

		if (source.plugA >= 0 && source.plugB >= 0)
			continue;

		unplug(parts, index);

		const uint slot = source.plugA >= 0 ? 1 : 0;

		(slot ? source.plugB : source.plugA) = (int16)index;
		part.plugA = (int16)i;
		showPlug(source, slot, true);
		return;
	}

	unplug(parts, index);
}

Level::Level() :
		_format(kFormatUnknown), _bonus1(0), _bonus2(0), _airPressure(0), _gravity(0),
		_originX(0), _originY(0), _music(0), _backgroundColor(0), _ownBin(false), _goalHold(0),
		_formerPictures(true) {
}

bool Level::readPart(Common::SeekableReadStream &stream, PartPlacement placement, bool demo) {
	Part part;

	part.placement = placement;
	part.type = stream.readUint16LE();
	part.flags1 = stream.readUint16LE();
	part.flags2 = stream.readUint16LE();
	part.flags3 = demo ? usualFlags3(part.type) : stream.readUint16LE();
	part.appearance = stream.readUint16LE();
	part.unknownA = stream.readUint16LE();
	part.width1 = stream.readSint16LE();
	part.height1 = stream.readSint16LE();
	part.width2 = stream.readSint16LE();
	part.height2 = stream.readSint16LE();
	part.x = stream.readSint16LE();
	part.y = stream.readSint16LE();
	part.behavior = stream.readUint16LE();
	part.unknownB = stream.readUint16LE();
	part.beltAnchorX = stream.readByte();
	part.beltAnchorY = stream.readByte();
	part.beltAnchorSize = stream.readUint16LE();

	// These four fields mean different things depending on the part. A belt
	// names the two parts it joins in the first pair, a rope names them in
	// the second, and everything else uses them for the points a rope ties on
	// to.
	const uint16 field32 = stream.readUint16LE();
	const uint16 field34 = stream.readUint16LE();
	const uint16 field36 = stream.readUint16LE();
	const uint16 field38 = stream.readUint16LE();

	part.ropeAnchorX = field34 & 0xff;
	part.ropeAnchorY = field34 >> 8;

	if (part.type == kPartBelt) {
		part.linkA = (int16)field32;
		part.linkB = (int16)field34;
	} else if (part.type == kPartRope || part.type == kPartSteelCable) {
		part.linkA = (int16)field36;
		part.linkB = (int16)field38;
	}

	// A link in the bin carries the two parts the puzzle's own answer ties
	// it to. It is not tied to them until the player strings it up, and
	// stringing it up names its ends afresh, so the pair is left alone here.
	part.connected1 = stream.readSint16LE();
	part.connected2 = stream.readSint16LE();

	if (part.type == kPartRope || part.type == kPartSteelCable) {
		part.ropeSlotA = part.connected1 & 1;
		part.ropeSlotB = (part.connected1 >> 8) & 1;
	}

	// The last two fields of the record name what the part is plugged into,
	// except on a pulley, where the second is the rope's next stop instead.
	// There was nothing to plug in yet when the demo was made.
	if (!demo || part.isPulley()) {
		part.plugA = stream.readSint16LE();
		part.plugB = stream.readSint16LE();
	}

	part.ropeNeighbourA = part.plugB;

	const uint extra = partExtraSize(part.type, demo);

	if (extra) {
		if (part.type == kPartProgrammableBall && extra == sizeof(part.ball)) {
			for (uint i = 0; i < ARRAYSIZE(part.ball); i++)
				part.ball[i] = stream.readSint16LE();
		} else if (part.isPulley() && extra >= 2) {
			part.ropeNeighbourB = stream.readSint16LE();
			stream.skip(extra - 2);
		} else {
			stream.skip(extra);
		}
	}

	if (part.isPulley()) {
		part.ropeAnchorX2 = part.plugA & 0xff;
		part.ropeAnchorY2 = (part.plugA >> 8) & 0xff;
		part.plugA = -1;
		part.plugB = -1;
	} else {
		part.ropeNeighbourA = -1;
		part.ropeNeighbourB = -1;

		if (!part.isLink()) {
			part.ropeAnchorX2 = field38 & 0xff;
			part.ropeAnchorY2 = field38 >> 8;
		}
	}

	if ((part.flags3 & kPartGivesPower) && _format != kFormatTim2) {
		showPlug(part, 0, part.plugA >= 0);
		showPlug(part, 1, part.plugB >= 0);
	}

	// The demo writes down the outline of each part too, always that of its kind.
	if (demo)
		stream.skip(stream.readUint16LE() * 2);

	// In it a birdcage stays put but for the rope that pulls it up.
	if (demo && part.type == kPartBirdcage && placement == kPlacementFixed)
		part.placement = kPlacementMoving;

	if (stream.eos()) {
		warning("Level::readPart: file ended inside a part record");
		return false;
	}

	_parts.push_back(part);

	return true;
}

bool Level::loadTim1(Common::SeekableReadStream &stream, uint16 magic1, uint16 magic2) {
	_format = kFormatTim1;

	_title = stream.readString();
	_goal = stream.readString();

	_bonus1 = stream.readUint16LE();
	_bonus2 = stream.readUint16LE();
	_airPressure = stream.readSint16LE();
	_gravity = stream.readSint16LE();
	_originX = -stream.readSint16LE();
	_originY = -stream.readSint16LE();
	_music = stream.readUint16LE();

	const uint16 numFixed = stream.readUint16LE();
	const uint16 numMoving = stream.readUint16LE();
	const uint16 numInBin = stream.readUint16LE();

	for (uint16 i = 0; i < numFixed; i++) {
		if (!readPart(stream, kPlacementFixed, false))
			return false;
	}

	for (uint16 i = 0; i < numMoving; i++) {
		if (!readPart(stream, kPlacementMoving, false))
			return false;
	}

	// The Even More Incredible Machine slips an extra field in before the bin.
	if (magic1 == 0xACEE && magic2 == 0x0105)
		stream.readUint16LE();

	for (uint16 i = 0; i < numInBin; i++) {
		if (!readPart(stream, kPlacementBin, false))
			return false;
	}

	return true;
}

bool Level::loadTim1Demo(Common::SeekableReadStream &stream) {
	_format = kFormatTim1Demo;

	_title = stream.readString();
	_goal = stream.readString();

	_bonus1 = stream.readUint16LE();
	_bonus2 = stream.readUint16LE();
	_airPressure = stream.readSint16LE();
	_gravity = stream.readSint16LE();
	_originX = -stream.readSint16LE();
	_originY = -stream.readSint16LE();
	_music = stream.readUint16LE();

	const uint16 numFixed = stream.readUint16LE();
	const uint16 numMoving = stream.readUint16LE();
	const uint16 numInBin = stream.readUint16LE();

	for (uint16 i = 0; i < numFixed; i++) {
		if (!readPart(stream, kPlacementFixed, true))
			return false;
	}

	for (uint16 i = 0; i < numMoving; i++) {
		if (!readPart(stream, kPlacementMoving, true))
			return false;
	}

	for (uint16 i = 0; i < numInBin; i++) {
		if (!readPart(stream, kPlacementBin, true))
			return false;
	}

	return true;
}

bool Level::loadTim2(Common::SeekableReadStream &stream, uint16 magic2) {
	_format = kFormatTim2;

	if (magic2 == 0x0113 || magic2 == 0x0114) {
		stream.readByte(); // unknown
		_backgroundColor = stream.readByte();
	} else if (magic2 == 0x0115) {
		stream.readByte(); // unknown
		_backgroundColor = stream.readUint32LE();
		_formerPictures = false;
	}

	_title = stream.readString();
	_goal = stream.readString();

	if (magic2 == 0x0111) {
		// This revision stores an empty fixed size hint block.
		stream.skip(42);
	} else {
		const uint16 numHints = stream.readUint16LE();

		// There are always eight hint slots on disk, however many are used.
		for (uint i = 0; i < 8; i++) {
			Hint hint;

			hint.x = stream.readSint16LE();
			hint.y = stream.readSint16LE();
			hint.iconFlip = stream.readUint16LE();
			hint.text = stream.readString();

			if (i < numHints)
				_hints.push_back(hint);
		}
	}

	_airPressure = stream.readSint16LE();
	_gravity = stream.readSint16LE();
	stream.readUint16LE(); // unknown
	stream.readUint16LE(); // unknown
	_music = stream.readUint16LE();

	const uint16 numFixed = stream.readUint16LE();
	const uint16 numMoving = stream.readUint16LE();
	stream.readUint16LE(); // unknown

	for (uint16 i = 0; i < numFixed; i++) {
		if (!readPart(stream, kPlacementFixed, false))
			return false;
	}

	for (uint16 i = 0; i < numMoving; i++) {
		if (!readPart(stream, kPlacementMoving, false))
			return false;
	}

	// What is not locked where it stands is for the player to put there.
	for (uint i = 0; i < _parts.size(); i++) {
		if (!(_parts[i].flags3 & kPartLocked))
			_parts[i].placement = kPlacementBin;
	}

	// Some levels were made when the jack-in-the-box was a pixel narrower,
	// which shows in one that is turned about.
	for (uint i = 0; i < _parts.size(); i++) {
		Part &part = _parts[i];

		if (part.type == kPartJackInTheBox)
			part.width2 = part.width1;
	}

	// What a remote control sets off comes with it.
	for (uint i = 0; i < _parts.size(); i++) {
		const int16 remote = _parts[i].connected2;

		if (_parts[i].type != kPartDetonator || remote < 0 || (uint)remote >= _parts.size())
			continue;

		if (_parts[remote].placement == kPlacementBin)
			_parts[i].placement = kPlacementBin;
		else if (_parts[i].placement == kPlacementBin)
			_parts[remote].placement = kPlacementBin;
	}

	// Nor are two parts plugged into each other until both are there.
	for (uint i = 0; i < _parts.size(); i++) {
		Part &part = _parts[i];
		int16 *const plugs[2] = {&part.plugA, &part.plugB};

		for (uint slot = 0; slot < 2 && !part.isLink() && !part.isPulley(); slot++) {
			const int16 other = *plugs[slot];

			if (other < 0 || (uint)other >= _parts.size() || _parts[other].placement == part.placement)
				continue;

			*plugs[slot] = -1;
		}

		if (part.flags3 & kPartGivesPower)
			showPlugs(part);
	}

	// Whether there is anything to do at all, and not how much of it.
	const bool hasGoals = stream.readUint16LE() != 0;

	for (uint i = 0; i < 8; i++) {
		LevelGoal goal;

		goal.part = stream.readSint16LE();
		goal.from = goal.to = stream.readSint16LE();

		// The oldest ones only had one picture to wait for.
		if (magic2 > 0x0109)
			goal.to = stream.readSint16LE();

		goal.count = stream.readSint16LE();
		goal.x = stream.readSint16LE();
		goal.y = stream.readSint16LE();
		goal.width = stream.readSint16LE();
		goal.height = stream.readSint16LE();

		if (hasGoals && goal.part >= 0)
			_goals.push_back(goal);
	}

	_goalHold = stream.readUint16LE();

	return true;
}

bool Level::load(Common::SeekableReadStream &stream) {
	_title.clear();
	_goal.clear();
	_parts.clear();
	_hints.clear();
	_goals.clear();
	_goalHold = 0;
	_formerPictures = true;
	_format = kFormatUnknown;
	_bonus1 = 0;
	_bonus2 = 0;
	_originX = 0;
	_originY = 0;
	_backgroundColor = kUsualBackground;

	const uint16 magic1 = stream.readUint16LE();
	const uint16 magic2 = stream.readUint16LE();

	switch (magic1 & 0xff) {
	case 0xEF:
		return loadTim2(stream, magic2);

	case 0xED:
		if (magic1 == 0xACED && magic2 == 0x0100)
			return loadTim1Demo(stream);

		return loadTim1(stream, magic1, magic2);

	case 0xEE:
		return loadTim1(stream, magic1, magic2);

	default:
		warning("Level::load: unrecognised level signature %04x %04x", magic1, magic2);
		return false;
	}
}

} // End of namespace Tim
