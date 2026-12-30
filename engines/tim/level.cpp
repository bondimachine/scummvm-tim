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

namespace Tim {

/**
 * Base size of a part record, in bytes. A handful of part types carry extra
 * data past the common fields; kPartExtraSize lists how much.
 */
static const uint kPartSize = 48;
static const uint kPartSizeDemo = 42;

/** Extra bytes stored after the common fields, by part type. */
static uint partExtraSize(uint16 type, bool demo) {
	if (demo) {
		switch (type) {
		case kPartBelt:
			return 46 - kPartSizeDemo;
		case kPartRope:
			return 48 - kPartSizeDemo;
		case kPartPulley:
			return 50 - kPartSizeDemo;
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
		return true;
	default:
		return false;
	}
}

/**
 * Which puzzle asks for what.
 *
 * Only the ones worked out so far are listed; the rest run but cannot yet
 * be won.
 */
static const struct {
	const char *level;
	GoalKind goal;
	uint16 subject;
} kLevelGoals[] = {
	// put the ball in the hoop / basketball on the moon
	{"L1.LEV",  kGoalBallThroughHoop, kPartBasketball},
	{"L80.LEV", kGoalBallThroughHoop, kPartBasketball},

	// lower the buckets, all of them to stand at this height
	{"L9.LEV",  kGoalBucketsLowered, 248},
	{"L43.LEV", kGoalBucketsLowered, 280},

	// make a ball fall off the bottom of the screen
	{"L4.LEV",  kGoalBallOffBottom, 0},  // the bowling ball
	{"L29.LEV", kGoalBallOffBottom, 28}, // the baseball

	// put a ball in the bucket
	{"L72.LEV", kGoalBallInBucket, 28},  // the baseball
	{"L81.LEV", kGoalBallInBucket, 43},  // the cannonball

	// turn on all the fans
	{"L11.LEV", kGoalFansOn, 0},

	// shoot all the guns
	{"L10.LEV", kGoalAllFired, kPartPistol},
	{"L32.LEV", kGoalAllFired, kPartPistol},

	// fire all the cannons
	{"L14.LEV", kGoalAllFired, kPartCannon},
	{"L15.LEV", kGoalAllFired, kPartCannon},
	{"L64.LEV", kGoalAllFired, kPartCannon},
	{"L73.LEV", kGoalAllFired, kPartCannon},

	// launch all the rockets
	{"L53.LEV", kGoalAllFired, kPartRocket},
	{"L54.LEV", kGoalAllFired, kPartRocket},
	{"L63.LEV", kGoalAllFired, kPartRocket},
	{"L67.LEV", kGoalAllFired, kPartRocket},
	{"L87.LEV", kGoalAllFired, kPartRocket},

	// set off all the dynamite
	{"L42.LEV", kGoalAllFired, kPartDynamite},
	{"L75.LEV", kGoalAllFired, kPartDynamite},

	// break the fishbowl
	{"L7.LEV",  kGoalAllFired, kPartFishbowl},
	{"L51.LEV", kGoalAllFired, kPartFishbowl},

	// get the monkeys pedalling
	{"L19.LEV", kGoalAllFired, kPartMonkey},
	{"L48.LEV", kGoalAllFired, kPartMonkey},

	// make the jack-in-the-box spring up
	{"L34.LEV", kGoalAllFired, kPartJackInTheBox},

	// set Mort running in his cage
	{"L6.LEV",  kGoalAllFired, kPartMouseCage},
	{"L58.LEV", kGoalAllFired, kPartMouseCage},

	// make the mice leave by the bottom
	{"L74.LEV", kGoalBallOffBottom, kPartMouse},

	// turn every gear
	{"L13.LEV", kGoalGearsTurning, 0},

	// drop the cage on the animal
	{"L39.LEV", kGoalCreatureCaged, kPartCat},
	{"L52.LEV", kGoalCreatureCaged, kPartMouse},
	{"L61.LEV", kGoalCreatureCaged, kPartMouse},
	{"L68.LEV", kGoalCreatureCaged, kPartMouse},

	// pop the balloons
	{"L3.LEV",  kGoalBalloonsPopped, 0},
	{"L8.LEV",  kGoalBalloonsPopped, 0},
	{"L22.LEV", kGoalBalloonsPopped, 0}, // "any three of the four", taken as all
	{"L25.LEV", kGoalBalloonsPopped, 0}, // "the two rightmost", taken as all
	{"L27.LEV", kGoalBalloonsPopped, 0},
	{"L30.LEV", kGoalBalloonsPopped, 0},
	{"L33.LEV", kGoalBalloonsPopped, 0},
	{"L45.LEV", kGoalBalloonsPopped, 0},
	{"L50.LEV", kGoalBalloonsPopped, 0},
	{"L62.LEV", kGoalBalloonsPopped, 0},

	// keep the balloons whole
	{"L24.LEV", kGoalNonePopped, 0},
	{"L76.LEV", kGoalNonePopped, 0},

	// land a ball in a container built out of scenery
	{"L2.LEV",  kGoalContained, 0},               // both bowling balls
	{"L5.LEV",  kGoalContained, 28},              // baseball up to the pipes
	{"L12.LEV", kGoalContained, 44},              // tennis ball into the pipe hole
	{"L26.LEV", kGoalContained, 0},               // bowling ball into the cave
	{"L28.LEV", kGoalContained, 28},
	{"L31.LEV", kGoalContained, kPartBasketball},
	{"L35.LEV", kGoalContained, 0},
	{"L38.LEV", kGoalContained, 0},
	{"L40.LEV", kGoalContained, kPartBasketball},
	{"L44.LEV", kGoalContained, 44},              // over the net and down
	{"L47.LEV", kGoalContained, kPartBucket},     // two pails onto the pipes
	{"L49.LEV", kGoalContained, 28},              // sort: the baseballs
	{"L59.LEV", kGoalContained, kPartBucket},
	{"L66.LEV", kGoalContained, 28},
	{"L71.LEV", kGoalContained, 28},
	{"L77.LEV", kGoalContained, 43},
	{"L79.LEV", kGoalContained, 0},
	{"L82.LEV", kGoalContained, kPartBasketball},
	{"L84.LEV", kGoalContained, 43},
	{"L85.LEV", kGoalContained, kPartBirdcage},

	// send an animal off the bottom, or out of the puzzle
	{"L21.LEV", kGoalBallOffBottom, kPartCat},
	{"L57.LEV", kGoalBallOffBottom, kPartMouse},
	{"L60.LEV", kGoalBallOffBottom, kPartCat},
	{"L18.LEV", kGoalBallOffBottom, kPartMouse},
	{"L37.LEV", kGoalBallOffBottom, kPartMouse},
	{"L41.LEV", kGoalBallOffBottom, kPartCat},
	{"L86.LEV", kGoalBallOffBottom, kPartMouse},
	{"L46.LEV", kGoalBallOffBottom, 43},          // the cannonball, sparing Bob

	// set something off
	{"L17.LEV", kGoalAllFired, kPartDynamite},
	{"L55.LEV", kGoalAllFired, kPartBoxingGlove},
	{"L65.LEV", kGoalAllFired, kPartFishbowl},
	{"L36.LEV", kGoalShootout, kPartPistol},
	{"L23.LEV", kGoalContained, 28},              // the baseballs, not the tennis balls
	{"L20.LEV", kGoalContained, kPartBasketball}, // across the gaps and to rest
	{"L78.LEV", kGoalAllFired, kPartMouseCage},   // the mice must run
	{"L70.LEV", kGoalNonePopped, 0},              // no fishbowl smashed, taken as none popped

	// turn on the lights
	{"L69.LEV", kGoalBulbsLit, 0},

	// light the candles
	{"L16.LEV", kGoalCandlesLit, 0},
	{"L56.LEV", kGoalCandlesLit, 0},
	{"L83.LEV", kGoalCandlesLit, 0}
};

Goal goalForLevel(const Common::String &name) {
	for (uint i = 0; i < ARRAYSIZE(kLevelGoals); i++) {
		if (name.equalsIgnoreCase(kLevelGoals[i].level))
			return Goal(kLevelGoals[i].goal, kLevelGoals[i].subject);
	}

	return Goal();
}

bool isMovableType(uint16 type) {
	// Animals wander about rather than sit still, but for now they simply
	// answer to gravity like anything else that is not fixed down.
	return isBallType(type) || type == kPartBucket || type == kPartBalloon
		|| type == kPartRocket || type == kPartCat || type == kPartMouse
		|| type == kPartBirdcage;
}

bool isTriggerType(uint16 type) {
	switch (type) {
	case kPartCannon:
	case kPartDynamite:
	case kPartPistol:
	case kPartRocket:
	case kPartJackInTheBox: // springs up
	case kPartFishbowl:     // breaks
	case kPartBellows:      // puffs
	case kPartPlunger:      // pushed down
	case kPartMonkey:       // starts pedalling
	case kPartBoxingGlove:  // throws a punch
	case kPartMouseCage:    // Mort starts running
		return true;
	default:
		return false;
	}
}

uint16 animationPhases(uint16 type) {
	switch (type) {
	case kPartConveyor:  // one for each tooth of the belt going by
		return 7;
	case kPartMouseCage: // Mort's two strides
	case kPartMouse:
		return 2;
	case kPartGear:
	case kPartWindmill:
		return 4;
	default:
		return 1;
	}
}

uint16 oneShotFrames(uint16 type) {
	switch (type) {
	case kPartBoxingGlove:
		// The whole punch: the arm reaching out and then sagging as it loses
		// its power, the later pictures standing taller as the fist drops
		// below where the glove is mounted.
		return 10;
	default:
		return 1;
	}
}

bool isLinkType(uint16 type) {
	return type == kPartBelt || type == kPartRope || type == kPartSteelCable;
}

Part::Part() :
		type(0), flags1(0), flags2(0), flags3(0), appearance(0),
		animation(0),
		width1(0), height1(0), width2(0), height2(0), x(0), y(0),
		unknownA(0), unknownB(0),
		behavior(0), beltAnchorX(0), beltAnchorY(0), beltAnchorSize(0),
		linkA(-1), linkB(-1), ropeAnchorX(0), ropeAnchorY(0), ropeAnchorX2(0), ropeAnchorY2(0),
		ropeSlotA(0), ropeSlotB(0), plugA(-1), plugB(-1),
		ropeNeighbourA(-1), ropeNeighbourB(-1),
		connected1(-1), connected2(-1), placement(kPlacementFixed) {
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

Level::Level() :
		_format(kFormatUnknown), _bonus1(0), _bonus2(0), _airPressure(0), _gravity(0),
		_originX(0), _originY(0), _music(0) {
}

bool Level::readPart(Common::SeekableReadStream &stream, PartPlacement placement, bool demo) {
	Part part;

	part.placement = placement;
	part.type = stream.readUint16LE();
	part.flags1 = stream.readUint16LE();
	part.flags2 = stream.readUint16LE();
	part.flags3 = stream.readUint16LE();
	part.appearance = stream.readUint16LE();
	part.animation = 0;
	part.unknownA = stream.readUint16LE();
	// A part may be given a width or a height that reads as negative, which
	// means it reaches back from where it stands rather than forward. The
	// wall running up the right of the seventy-eighth puzzle is one.
	const int16 width1 = (int16)stream.readUint16LE();
	const int16 height1 = (int16)stream.readUint16LE();
	const int16 width2 = (int16)stream.readUint16LE();
	const int16 height2 = (int16)stream.readUint16LE();

	part.x = stream.readSint16LE();
	part.y = stream.readSint16LE();

	if (width1 < 0) {
		part.x += width1;
		part.width1 = -width1;
		part.width2 = (width2 < 0) ? -width2 : width2;
	} else {
		part.width1 = width1;
		part.width2 = (width2 < 0) ? -width2 : width2;
	}

	if (height1 < 0) {
		part.y += height1;
		part.height1 = -height1;
		part.height2 = (height2 < 0) ? -height2 : height2;
	} else {
		part.height1 = height1;
		part.height2 = (height2 < 0) ? -height2 : height2;
	}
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
	part.plugA = stream.readSint16LE();
	part.plugB = stream.readSint16LE();
	part.ropeNeighbourA = part.plugB;

	const uint extra = partExtraSize(part.type, demo);

	if (extra) {
		if (part.isPulley() && extra >= 2) {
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
	}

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
		stream.readByte(); // background colour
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

	// The solution that follows is not read yet.

	return true;
}

bool Level::load(Common::SeekableReadStream &stream) {
	_title.clear();
	_goal.clear();
	_parts.clear();
	_hints.clear();
	_format = kFormatUnknown;
	_bonus1 = 0;
	_bonus2 = 0;
	// Every shipped puzzle uses this, and TIM2 has no field for it.
	_originX = 8;
	_originY = 8;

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
