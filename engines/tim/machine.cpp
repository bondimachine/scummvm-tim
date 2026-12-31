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

#include "common/stream.h"

#include "tim/kinds.h"
#include "tim/level.h"

/*
 * Machines the player builds from nothing, and the files they are kept in.
 */

namespace Tim {

/** What the game starts a new machine with. */
static const int16 kNewAirPressure = 67;
static const int16 kNewGravity = 272;
static const uint16 kNewMusic = 1001;

/** These go at the head of a file. */
static const uint16 kFileMagic = 0xaced;
static const uint16 kMachineVersion = 0x0102;
static const uint16 kFileMagicLater = 0xacee;
static const uint16 kGoalVersion = 0x0104;    ///< from this one on, it says what it is to do
static const uint16 kOwnBinVersion = 0x0105;  ///< and from this one on, it may have a bin

/** And at the head of those of The Incredible Machine 2, which also have these. */
static const uint16 kLaterFileMagic = 0xacef;
static const uint16 kLaterFileVersion = 0x0113;
static const uint16 kNewestFileVersion = 0x0115;  ///< with any color, and the pictures there are since Contraptions
static const uint16 kNewLaterMusic = 1000;
static const byte kLaterBackground = 3;
static const uint kMostLaterNotes = 8;       ///< as many hints, and as many goals

/** Bits of flags1 that a file has set. */
static const uint16 kStaysPut = 0x4000;
static const uint16 kListedFixed = 0x2000;
static const uint16 kListedMoving = 0x1000;

/** A part as it comes out of the bin. */
struct FreshPart {
	uint16 type;
	uint16 flags1, flags2, flags3;
	uint16 appearance;
	int16 width1, height1, width2, height2;
	byte beltX, beltY, beltSize;
	byte ropeX, ropeY, ropeX2, ropeY2;
};

/** Every part there is to build with, in the order the bin has them. */
static const FreshPart kFreshParts[] = {
	{kPartBowlingBall, 0x0800, 0x0000, 8, 0, 32, 32, 32, 32, 0, 0, 0, 0, 0, 0, 0},
	{kPartBasketball, 0x0800, 0x0000, 8, 0, 32, 32, 32, 32, 0, 0, 0, 0, 0, 0, 0},
	{kPartCannonball, 0x0800, 0x0000, 8, 0, 24, 23, 24, 23, 0, 0, 0, 0, 0, 0, 0},
	{kPartBaseball, 0x0800, 0x0000, 8, 0, 16, 15, 15, 15, 0, 0, 0, 0, 0, 0, 0},
	{kPartTennisBall, 0x0800, 0x0000, 8, 0, 16, 15, 15, 15, 0, 0, 0, 0, 0, 0, 0},
	{kPartBalloon, 0x0820, 0x0004, 8, 0, 32, 48, 32, 48, 0, 0, 0, 16, 47, 0, 0},
	{kPartTeeter, 0x4c00, 0x000c, 0, 0, 80, 36, 80, 32, 0, 0, 0, 5, 27, 73, 3},
	{kPartBellows, 0x4c00, 0x0000, 8, 0, 64, 48, 64, 48, 0, 0, 0, 0, 0, 0, 0},
	{kPartBoxingGlove, 0x4c00, 0x0000, 8, 0, 48, 31, 48, 31, 0, 0, 0, 0, 0, 0, 0},
	{kPartTrampoline, 0x4800, 0x1000, 0, 0, 48, 28, 48, 28, 0, 0, 0, 0, 0, 0, 0},
	{kPartBelt, 0x4800, 0x0000, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
	{kPartGear, 0x4800, 0x0001, 0, 0, 40, 35, 32, 32, 13, 13, 8, 0, 0, 0, 0},
	{kPartConveyor, 0x4800, 0x0081, 0, 28, 96, 16, 96, 16, 59, 0, 14, 0, 0, 0, 0},
	{kPartJackInTheBox, 0x4c00, 0x1001, 0, 0, 32, 32, 32, 32, 8, 9, 14, 0, 0, 0, 0},
	{kPartWindmill, 0x4c00, 0x0801, 8, 0, 40, 48, 40, 48, 15, 15, 8, 0, 0, 0, 0},
	{kPartRope, 0x4800, 0x0000, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
	{kPartHook, 0x4a00, 0x0004, 8, 0, 16, 16, 16, 16, 0, 0, 0, 7, 1, 0, 0},
	{kPartPulley, 0x4800, 0x0004, 8, 0, 16, 16, 16, 16, 0, 0, 0, 0, 8, 15, 8},
	{kPartPistol, 0x4c00, 0x1004, 8, 0, 64, 31, 64, 31, 0, 0, 0, 18, 18, 0, 0},
	{kPartScissors, 0x4c00, 0x1000, 8, 0, 40, 34, 40, 32, 0, 0, 0, 0, 0, 0, 0},
	{kPartOutlet, 0x4a00, 0x1000, 2, 0, 48, 32, 48, 32, 0, 0, 0, 0, 0, 0, 0},
	{kPartGenerator, 0x4800, 0x1001, 2, 0, 80, 32, 72, 32, 56, 18, 12, 0, 0, 0, 0},
	{kPartSolarPanel, 0x4800, 0x1000, 2, 0, 72, 32, 72, 32, 0, 0, 0, 0, 0, 0, 0},
	{kPartFan, 0x4c00, 0x1000, 9, 0, 32, 32, 32, 32, 0, 0, 0, 0, 0, 0, 0},
	{kPartMotor, 0x4c00, 0x0001, 9, 0, 56, 47, 56, 47, 0, 13, 18, 0, 0, 0, 0},
	{kPartMagnifier, 0x4c00, 0x0000, 8, 0, 16, 37, 16, 37, 0, 0, 0, 0, 0, 0, 0},
	{kPartFlashlight, 0x4c00, 0x0000, 8, 0, 32, 17, 32, 16, 0, 0, 0, 0, 0, 0, 0},
	{kPartBulb, 0x4a00, 0x1004, 8, 0, 32, 54, 32, 32, 0, 0, 0, 21, 51, 0, 0},
	{kPartCannon, 0x4c00, 0x1000, 12, 0, 64, 52, 64, 52, 0, 0, 0, 0, 0, 0, 0},
	{kPartDynamite, 0x0c20, 0x1000, 12, 0, 48, 28, 48, 28, 0, 0, 0, 0, 0, 0, 0},
	{kPartRocket, 0x0800, 0x1000, 12, 0, 16, 66, 16, 52, 0, 0, 0, 0, 0, 0, 0},
	{kPartCandle, 0x0820, 0x1000, 12, 0, 34, 32, 32, 32, 0, 0, 0, 0, 0, 0, 0},
	{kPartPlunger, 0x4c00, 0x1004, 8, 0, 135, 48, 135, 47, 0, 0, 0, 114, 0, 0, 0},
	{kPartBucket, 0x0820, 0x0004, 8, 0, 40, 48, 37, 48, 0, 0, 0, 18, 0, 0, 0},
	{kPartBirdcage, 0x0820, 0x0004, 8, 0, 48, 64, 48, 64, 0, 0, 0, 21, 2, 0, 0},
	{kPartCat, 0x0c00, 0x8000, 8, 0, 40, 41, 40, 41, 0, 0, 0, 0, 0, 0, 0},
	{kPartMouse, 0x0c00, 0x8000, 8, 0, 24, 11, 24, 11, 0, 0, 0, 0, 0, 0, 0},
	{kPartMouseCage, 0x4c00, 0x0801, 0, 0, 48, 32, 48, 32, 30, 4, 12, 0, 0, 0, 0},
	{kPartFishbowl, 0x4800, 0x1000, 0, 0, 48, 48, 48, 48, 0, 0, 0, 0, 0, 0, 0},
	{kPartMonkey, 0x4c00, 0x1805, 8, 0, 92, 79, 92, 79, 47, 60, 9, 75, 45, 0, 0},
	{kPartBrickWall, 0x4840, 0x0180, 0, 0, 32, 16, 32, 16, 0, 0, 0, 0, 0, 0, 0},
	{kPartPipeWall, 0x4840, 0x0180, 0, 0, 32, 16, 32, 16, 0, 0, 0, 0, 0, 0, 0},
	{47, 0x4e00, 0x0000, 0, 0, 32, 32, 32, 32, 0, 0, 0, 0, 0, 0, 0},
	{kPartWoodWall, 0x4840, 0x0180, 0, 0, 32, 16, 32, 16, 0, 0, 0, 0, 0, 0, 0},
	{kPartHoop, 0x4e00, 0x0080, 0, 1, 32, 32, 32, 32, 0, 0, 0, 0, 0, 0, 0},

	// From here on only in The Even More Incredible Machine.
	{kPartVacuum, 0x4c00, 0x1000, 9, 0, 50, 50, 50, 50, 0, 0, 0, 0, 0, 0, 0},
	{kPartCheese, 0x0800, 0x0000, 8, 0, 32, 18, 30, 18, 0, 0, 0, 0, 0, 0, 0},
	{kPartNail, 0x4800, 0x0000, 8, 0, 16, 17, 14, 17, 0, 0, 0, 0, 0, 0, 0},
	{kPartMel, 0x0c00, 0x0000, 8, 0, 16, 24, 14, 24, 0, 0, 0, 0, 0, 0, 0},
	{kPartMelHouse, 0x4800, 0x1000, 0, 0, 48, 64, 48, 64, 0, 0, 0, 0, 0, 0, 0},
	{kPartSuperBall, 0x0800, 0x0000, 8, 0, 24, 23, 24, 23, 0, 0, 0, 0, 0, 0, 0},
	{kPartDirtWall, 0x4840, 0x0180, 0, 0, 32, 16, 32, 16, 0, 0, 0, 0, 0, 0, 0},
	{kPartAlligator, 0x4c00, 0x1000, 0, 0, 80, 16, 80, 16, 0, 0, 0, 0, 0, 0, 0},
	{kPartTeapot, 0x0c20, 0x1000, 8, 0, 30, 22, 30, 22, 0, 0, 0, 0, 0, 0, 0},
	{kPartEightBall, 0x0800, 0x0000, 8, 0, 24, 23, 24, 23, 0, 0, 0, 0, 0, 0, 0},
	{kPartBumper, 0x4800, 0x0000, 8, 0, 40, 39, 40, 40, 0, 0, 0, 0, 0, 0, 0},
};

uint16 usualFlags3(uint16 type) {
	for (uint i = 0; i < ARRAYSIZE(kFreshParts); i++) {
		if (kFreshParts[i].type == type)
			return kFreshParts[i].flags3;
	}

	return 0;
}

void Level::startFreeform(Common::Array<Part> &kinds, bool evenMore) {
	_format = kFormatTim1;
	_title.clear();
	_goal.clear();
	_ownBin = false;
	_parts.clear();
	_hints.clear();
	_bonus1 = 0;
	_bonus2 = 0;
	_airPressure = kNewAirPressure;
	_gravity = kNewGravity;
	_music = kNewMusic;
	_originX = 8;
	_originY = 8;

	kinds.clear();

	for (uint i = 0; i < ARRAYSIZE(kFreshParts); i++) {
		const FreshPart &fresh = kFreshParts[i];
		Part part;

		if (fresh.type == kPartVacuum && !evenMore)
			break;

		part.type = fresh.type;
		part.flags1 = fresh.flags1;
		part.flags2 = fresh.flags2;
		part.flags3 = fresh.flags3;
		part.appearance = fresh.appearance;
		part.width1 = fresh.width1;
		part.height1 = fresh.height1;
		part.width2 = fresh.width2;
		part.height2 = fresh.height2;
		part.beltAnchorX = fresh.beltX;
		part.beltAnchorY = fresh.beltY;
		part.beltAnchorSize = fresh.beltSize;
		part.ropeAnchorX = fresh.ropeX;
		part.ropeAnchorY = fresh.ropeY;
		part.ropeAnchorX2 = fresh.ropeX2;
		part.ropeAnchorY2 = fresh.ropeY2;
		part.placement = kPlacementBin;
		part.unjoin();
		kinds.push_back(part);
	}
}

bool Level::loadMachine(Common::SeekableReadStream &stream) {
	const uint16 magic = stream.readUint16LE();
	const uint16 version = stream.readUint16LE();

	if (!(magic == kFileMagic && version == kMachineVersion) && !(magic == kFileMagicLater && version <= kOwnBinVersion))
		return false;

	_format = kFormatTim1;
	_title.clear();
	_goal = version >= kGoalVersion ? stream.readString() : Common::String();
	_ownBin = false;
	_parts.clear();
	_hints.clear();
	_bonus1 = 0;
	_bonus2 = 0;
	_airPressure = stream.readSint16LE();
	_gravity = stream.readSint16LE();
	_music = stream.readUint16LE();
	_originX = 8;
	_originY = 8;

	const uint numFixed = stream.readUint16LE();
	const uint numMoving = stream.readUint16LE();

	const uint numInBin = stream.readUint16LE();

	for (uint i = 0; i < numFixed + numMoving; i++) {
		if (!readPart(stream, i < numFixed ? kPlacementFixed : kPlacementMoving, false))
			return false;
	}

	_ownBin = version >= kOwnBinVersion && stream.readUint16LE();

	for (uint i = 0; _ownBin && i < numInBin; i++) {
		if (!readPart(stream, kPlacementBin, false))
			return false;

		_parts.back().unjoin();
	}

	if (stream.err())
		return false;

	for (uint i = 0; i < numFixed + numMoving; i++) {
		if (!_parts[i].makesSense(_parts.size()) || (_parts[i].isLink() && (_parts[i].linkA < 0 || _parts[i].linkB < 0)))
			return false;
	}

	return true;
}

/**
 * Write a part, as all of the games keep them.
 *
 * @param numbers  where each of the parts goes in the file
 * @param index    which of them it is, or -1 for one in the bin
 */
static void writePart(Common::WriteStream &stream, const Part &part, uint16 flags1, const Common::Array<Part> &parts,
					  const Common::Array<int16> &numbers, int index, bool later) {
	const bool rope = part.isLink() && !part.drivesLink();
	const auto number = [&](int other) {
		return (int16)(other >= 0 && other < (int)numbers.size() ? numbers[other] : -1);
	};

	stream.writeUint16LE(part.type);
	stream.writeUint16LE(flags1);
	stream.writeUint16LE(part.flags2);
	stream.writeUint16LE(part.flags3);
	stream.writeUint16LE(part.appearance);
	stream.writeUint16LE(part.unknownA);
	stream.writeSint16LE(part.width1);
	stream.writeSint16LE(part.height1);
	stream.writeSint16LE(part.width2);
	stream.writeSint16LE(part.height2);
	stream.writeSint16LE(part.x);
	stream.writeSint16LE(part.y);
	stream.writeUint16LE(part.behavior);

	stream.writeUint16LE(part.drivesLink() ? 1 : 0);
	stream.writeByte(part.beltAnchorX);
	stream.writeByte(part.beltAnchorY);
	stream.writeUint16LE(part.beltAnchorSize);

	if (part.drivesLink()) {
		stream.writeSint16LE(number(part.linkA));
		stream.writeSint16LE(number(part.linkB));
	}

	// Where ropes are tied. The first of the two has the rope itself.
	stream.writeUint16LE(rope || part.isPulley() ? 1 : 0);
	stream.writeByte(part.isLink() ? 0 : part.ropeAnchorX);
	stream.writeByte(part.isLink() ? 0 : part.ropeAnchorY);

	if (rope || part.isPulley()) {
		stream.writeSint16LE(rope ? number(part.linkA) : -1);
		stream.writeSint16LE(rope ? number(part.linkB) : -1);
		stream.writeByte(rope ? part.ropeSlotA : 0);
		stream.writeByte(rope ? part.ropeSlotB : 0);
	}

	stream.writeUint16LE(0);
	stream.writeByte(part.isLink() ? 0 : part.ropeAnchorX2);
	stream.writeByte(part.isLink() ? 0 : part.ropeAnchorY2);

	stream.writeSint16LE(part.isLink() ? -1 : number(part.isPulley() ? part.ropeNeighbourA : part.connected1));
	stream.writeSint16LE(part.isLink() ? -1 : number(part.isPulley() ? part.ropeNeighbourB : part.connected2));
	stream.writeSint16LE(part.isLink() ? -1 : number(part.plugA));
	stream.writeSint16LE(part.isLink() ? -1 : number(part.plugB));

	if (part.isPulley()) {
		int over = -1;

		for (uint k = 0; k < parts.size() && over < 0 && index >= 0; k++) {
			if (!parts[k].isLink() || parts[k].drivesLink())
				continue;

			Common::Array<uint> path;

			followRope(parts, parts[k], path);

			for (uint m = 0; m < path.size(); m++) {
				if ((int)path[m] == index)
					over = k;
			}
		}

		stream.writeSint16LE(number(over));
	}

	if (part.type == kPartProgrammableBall && later) {
		for (uint i = 0; i < ARRAYSIZE(part.ball); i++)
			stream.writeSint16LE(part.ball[i]);
	}
}

void Level::saveMachine(Common::WriteStream &stream, const Common::Array<Part> &parts, bool evenMore,
						const Common::Array<Part> *bin) const {
	Common::Array<uint> order;
	Common::Array<int16> numbers;
	uint numFixed = 0;

	numbers.resize(parts.size());

	// What stays put comes first, and everything goes by its place in the file.
	for (uint pass = 0; pass < 2; pass++) {
		for (uint i = 0; i < parts.size(); i++) {
			if (((parts[i].flags1 & kStaysPut) != 0) == (pass == 0)) {
				numbers[i] = (int16)order.size();
				order.push_back(i);
			}
		}

		if (!pass)
			numFixed = order.size();
	}

	stream.writeUint16LE(evenMore ? kFileMagicLater : kFileMagic);
	stream.writeUint16LE(evenMore ? kOwnBinVersion : kMachineVersion);

	if (evenMore) {
		stream.writeString(_goal);
		stream.writeByte(0);
	}

	stream.writeSint16LE(_airPressure);
	stream.writeSint16LE(_gravity);
	stream.writeUint16LE(_music);
	stream.writeUint16LE(numFixed);
	stream.writeUint16LE(order.size() - numFixed);
	stream.writeUint16LE(bin ? bin->size() : 0);

	const uint onBoard = order.size();
	const uint inBin = bin ? bin->size() : 0;

	for (uint i = 0; i < onBoard + inBin; i++) {
		if (i == onBoard)
			stream.writeUint16LE(1);

		const Part &part = i < onBoard ? parts[order[i]] : (*bin)[i - onBoard];

		writePart(stream, part, (part.flags1 & ~(kListedFixed | kListedMoving))
				  | (i < numFixed ? kListedFixed : i < onBoard ? kListedMoving : 0),
				  parts, numbers, i < onBoard ? (int)order[i] : -1, false);
	}

	if (evenMore && !inBin)
		stream.writeUint16LE(bin ? 1 : 0);
}

void Level::startLater() {
	*this = Level();
	_format = kFormatTim2;
	_airPressure = kNewAirPressure;
	_gravity = kNewGravity;
	_music = kNewLaterMusic;
	_backgroundColor = kLaterBackground;
}

void Level::saveLater(Common::WriteStream &stream, const Common::Array<Part> &parts, const Kinds &kinds) const {
	Common::Array<uint> order;
	Common::Array<int16> numbers;
	uint numFixed = 0;

	numbers.resize(parts.size());

	for (uint pass = 0; pass < 2; pass++) {
		for (uint i = 0; i < parts.size(); i++) {
			numbers[i] = pass ? numbers[i] : -1;

			if (parts[i].type >= kinds.count() || parts[i].placement == kPlacementBin)
				continue;

			if (((kinds[parts[i].type].flags1 & kStaysPut) != 0) == (pass == 0)) {
				numbers[i] = (int16)order.size();
				order.push_back(i);
			}
		}

		if (!pass)
			numFixed = order.size();
	}

	stream.writeUint16LE(kLaterFileMagic);
	// Only one from the palette fits where it used to be.
	const bool newest = _backgroundColor > 0xff || !_formerPictures;

	stream.writeUint16LE(newest ? kNewestFileVersion : kLaterFileVersion);
	stream.writeByte(0);

	if (newest)
		stream.writeUint32LE(_backgroundColor);
	else
		stream.writeByte(_backgroundColor);

	stream.writeString(_title);
	stream.writeByte(0);
	stream.writeString(_goal);
	stream.writeByte(0);
	stream.writeUint16LE(MIN<uint>(_hints.size(), kMostLaterNotes));

	for (uint i = 0; i < kMostLaterNotes; i++) {
		const Hint hint = i < _hints.size() ? _hints[i] : Hint();

		stream.writeSint16LE(hint.x);
		stream.writeSint16LE(hint.y);
		stream.writeUint16LE(hint.iconFlip);
		stream.writeString(hint.text);
		stream.writeByte(0);
	}

	stream.writeSint16LE(_airPressure);
	stream.writeSint16LE(_gravity);
	stream.writeUint16LE(0);
	stream.writeUint16LE(0);
	stream.writeUint16LE(_music);
	stream.writeUint16LE(numFixed);
	stream.writeUint16LE(order.size() - numFixed);
	stream.writeUint16LE(0);

	for (uint i = 0; i < order.size(); i++)
		writePart(stream, parts[order[i]], parts[order[i]].flags1, parts, numbers, order[i], true);

	Common::Array<LevelGoal> goals;

	for (uint i = 0; i < _goals.size() && goals.size() < kMostLaterNotes; i++) {
		LevelGoal goal = _goals[i];

		if (goal.part < 0 || goal.part >= (int)numbers.size() || numbers[goal.part] < 0)
			continue;

		goal.part = numbers[goal.part];
		goals.push_back(goal);
	}

	stream.writeUint16LE(goals.empty() ? 0 : 1);

	for (uint i = 0; i < kMostLaterNotes; i++) {
		const LevelGoal goal = i < goals.size() ? goals[i] : LevelGoal();

		stream.writeSint16LE(goal.part);
		stream.writeSint16LE(goal.from);
		stream.writeSint16LE(goal.to);
		stream.writeSint16LE(goal.count);
		stream.writeSint16LE(goal.x);
		stream.writeSint16LE(goal.y);
		stream.writeSint16LE(goal.width);
		stream.writeSint16LE(goal.height);
	}

	stream.writeUint16LE(_goalHold);
}

} // End of namespace Tim
