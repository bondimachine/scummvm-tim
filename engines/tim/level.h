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

#ifndef TIM_LEVEL_H
#define TIM_LEVEL_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"
#include "common/util.h"

namespace Common {
class SeekableReadStream;
}

namespace Tim {

/** Which of the incompatible ".LEV" layouts a file uses. */
enum LevelFormat {
	kFormatUnknown = 0,
	kFormatTim1,     ///< The Incredible Machine and The Even More Incredible Machine
	kFormatTim1Demo, ///< The shareware demo, whose part records are smaller
	kFormatTim2      ///< The Incredible Machine 2 and 3
};

/** Where a part starts out: bolted down, loose on the board, or in the bin. */
enum PartPlacement {
	kPlacementFixed = 0,
	kPlacementMoving,
	kPlacementBin
};

/** Part types that need special handling when drawing or parsing. */
enum PartType {
	kPartBrickWall = 1,
	kPartHoop = 2,       ///< also the incline, told apart by Part::isHoopHalf()
	kPartTeeter = 3,
	kPartBalloon = 4,
	kPartConveyor = 5,
	kPartBasketball = 9,
	kPartMouseCage = 6,
	kPartGear = 14,
	kPartBirdcage = 11,
	kPartCat = 12,
	kPartJackInTheBox = 13,
	kPartFishbowl = 15,
	kPartBellows = 16,
	kPartBucket = 17,
	kPartCandle = 45,
	kPartHook = 23,
	kPartFlashlight = 25,
	kPartFan = 24,
	kPartCannon = 18,
	kPartDynamite = 19,
	kPartBullet = 20,     ///< never in a puzzle, only out of a pistol
	kPartOutlet = 21,
	kPartPlunger = 22,
	kPartPistol = 27,
	kPartBulb = 29,
	kPartGenerator = 50,
	kPartMagnifier = 30,
	kPartMonkey = 31,
	kPartBoxingGlove = 35,
	kPartRocket = 36,
	kPartWindmill = 40,
	kPartMouse = 42,
	kPartScissors = 37,
	kPartTrampoline = 39,
	kPartPulley = 7,
	kPartBelt = 8,
	kPartRope = 10,
	kPartPipeWall = 46,
	kPartWoodWall = 48,
	kPartDirtWall = 60,
	kPartSteelCable = 76,
	kPartProgrammableBall = 87
};

/** Bits of Part::flags2 that affect how the part is drawn. */
enum PartAppearanceFlags {
	kAppearanceFlipHoriz = 0x10,
	kAppearanceFlipVert = 0x20
};

/**
 * Bits of Part::flags1 saying which way round a part may be turned.
 *
 * Every part that is turned about in any of the puzzles carries the first of
 * these, and the only two that carry it without ever being turned are the
 * teeter-totter and the pipe elbow, both of which plainly could be. The
 * second is on the incline, the pipe elbow, the hook, the wall socket and the
 * lamp, which are the ones it makes sense to turn upside down, and the hook
 * is the only one any puzzle actually does it to.
 */
/**
 * Where the second blade sits on a pair of open scissors.
 *
 * The artwork has no placement of its own, so this is measured from the top
 * left of the pair to put the blade on the rivet the way the game does.
 */
enum ScissorsBlade {
	kScissorsBladeX = 20,
	kScissorsBladeY = 16
};

enum PartFlipFlags {
	kMayFlipHoriz = 0x0400,
	kMayFlipVert = 0x0200
};

/**
 * What a puzzle asks for.
 *
 * The goal is not written down anywhere in the level file: the original
 * keeps it in its own code, so each puzzle's is named in a table here.
 */
enum GoalKind {
	kGoalUnknown = 0,      ///< nothing to check, so the puzzle cannot be won
	kGoalBallThroughHoop,  ///< a ball drops between a pair of hoop posts
	kGoalBucketsLowered,   ///< every bucket comes to stand at a given height
	kGoalBallOffBottom,    ///< a ball of the named type leaves by the bottom
	kGoalBallInBucket,     ///< a ball of the named type drops into a bucket
	kGoalCandlesLit,       ///< every candle on the board is burning
	kGoalFansOn,           ///< every fan on the board is turning
	kGoalAllFired,         ///< every one of the named part has gone off
	kGoalGearsTurning,     ///< every gear on the board is being driven
	kGoalCreatureCaged,    ///< the named animal is underneath the cage
	kGoalBalloonsPopped,   ///< every balloon on the board has burst
	kGoalNonePopped,       ///< no balloon has burst by the time it all settles
	kGoalContained,        ///< the named part comes to rest boxed in by scenery
	kGoalShootout,         ///< every pistol fired, sparing the cat and the fish
	kGoalBulbsLit          ///< every bulb on the board is alight
};

/** What a puzzle asks for, and which part it asks it of. */
struct Goal {
	GoalKind kind;
	uint16 subject; ///< the part type the goal is about, where it needs one

	Goal() : kind(kGoalUnknown), subject(0) {}
	Goal(GoalKind k, uint16 s = 0) : kind(k), subject(s) {}
};

/** The goal of the named puzzle, or an unknown one if it is not worked out. */
Goal goalForLevel(const Common::String &name);

/** Scissors rest open and stay shut once they have snipped. */
enum ScissorsState {
	kScissorsOpen = 0,
	kScissorsSecondBlade = 1, ///< drawn on top of the open pair, not a state
	kScissorsShut = 2
};

/**
 * The three states a teeter-totter's plank can be in, which are also the
 * frames of its artwork.
 */
enum TeeterState {
	kTeeterLeftDown = 0,
	kTeeterLevel = 1,
	kTeeterRightDown = 2
};

struct Part;

/**
 * Which end of a see-saw is down, told apart from which of its pictures is
 * showing. Turning it about mirrors the picture, so the two swap over.
 */
uint16 teeterSide(const Part &part, uint16 side);

/** Loose round parts that the simulation moves around. */
bool isBallType(uint16 type);

/** Parts that go off once, when something sets them off. */
bool isTriggerType(uint16 type);

/**
 * Parts the simulation moves rather than leaving as scenery.
 *
 * Balls roll, a bucket hangs and falls, and a balloon rises. Anything else
 * stays where the player put it.
 */
bool isMovableType(uint16 type);

/** Belts, ropes and cables, which join two parts instead of standing alone. */
bool isLinkType(uint16 type);

/**
 * How many pictures a part cycles through while it is running, or one for a
 * part that does not move on the spot.
 *
 * The pictures follow the one the part is resting on, so a conveyor of a
 * given length has seven of them and Mort has two, one for each stride.
 */
uint16 animationPhases(uint16 type);

/**
 * How many pictures a part runs through once when it goes off, or one for a
 * part that does not put on a show.
 *
 * A boxing glove throws its whole punch this way, the arm coming out and
 * going back, the way a jack in the box springs up.
 */
uint16 oneShotFrames(uint16 type);

/** One part placed on the board or waiting in the parts bin. */
struct Part {
	uint16 type;
	uint16 flags1;
	uint16 flags2;
	uint16 flags3;
	uint16 appearance;
	uint16 animation;  ///< how far into its cycle a part that moves has got
	uint16 width1;
	uint16 height1;
	uint16 unknownA;
	uint16 unknownB;
	uint16 width2;
	uint16 height2;
	int16 x;
	int16 y;
	uint16 behavior;

	/**
	 * The pulley a belt is strung around, as a box within the part. Parts
	 * that no belt can be attached to leave the size at zero.
	 */
	byte beltAnchorX;
	byte beltAnchorY;
	uint16 beltAnchorSize;

	/**
	 * On a belt, rope or cable, the two parts it joins, or -1 while it is
	 * loose. A belt keeps them in the fields a rope uses for its anchors and
	 * a rope keeps them two fields further along, so the part type decides
	 * which pair is read.
	 */
	int16 linkA;
	int16 linkB;

	/** Where a rope is tied on, relative to the part. */
	byte ropeAnchorX;
	byte ropeAnchorY;

	/** And on a pulley, where it leaves on the other side. */
	byte ropeAnchorX2;
	byte ropeAnchorY2;

	/** On a rope, which end of a see-saw it is tied to, if it is to one. */
	byte ropeSlotA;
	byte ropeSlotB;

	/** What this part is plugged into, or -1. Sockets pair both ways. */
	int16 plugA;
	int16 plugB;

	/**
	 * On a pulley, the two things the rope running over it goes on to,
	 * which is how a rope's path from one end to the other is followed.
	 */
	int16 ropeNeighbourA;
	int16 ropeNeighbourB;

	/** What the ropes tied here go to first, one for each end of a see-saw. */
	int16 connected1;
	int16 connected2;
	PartPlacement placement;

	Part();

	bool isWall() const {
		return type == kPartBrickWall || type == kPartPipeWall ||
			   type == kPartWoodWall || type == kPartDirtWall;
	}

	bool flipHoriz() const { return (flags2 & kAppearanceFlipHoriz) != 0; }
	bool flipVert() const { return (flags2 & kAppearanceFlipVert) != 0; }

	bool mayFlipHoriz() const { return (flags1 & kMayFlipHoriz) != 0; }
	bool mayFlipVert() const { return (flags1 & kMayFlipVert) != 0; }

	bool isBall() const { return isBallType(type); }
	bool isMovable() const { return isMovableType(type); }
	bool isPulley() const { return type == kPartPulley; }

	/** Which side of a pulley the rope to a neighbour leaves from. */
	uint ropeSide(uint neighbour) const { return ropeNeighbourA == (int)neighbour ? 1 : 0; }

	bool isLink() const { return isLinkType(type); }

	/** Whether this part passes turning motion along to whatever it joins. */
	bool drivesLink() const { return type == kPartBelt; }

	/** Whether a belt can be strung around this part. */
	bool takesBelt() const { return beltAnchorSize > 0; }

	/** Centre of the pulley a belt runs on, relative to the part. */
	int beltCentreX() const { return beltAnchorX + beltAnchorSize / 2; }
	int beltCentreY() const { return beltAnchorY + beltAnchorSize / 2; }
	int beltRadius() const { return beltAnchorSize / 2; }

	/**
	 * Half of a hoop. Two of these sixteen pixel posts stand sixty four
	 * pixels apart, the right one mirrored, and a ball scores by dropping
	 * through the gap between them. The same part type with any other
	 * appearance is an incline instead.
	 */
	bool isHoopHalf() const { return type == kPartHoop && appearance == 0 && width1 == 16; }
};

/**
 * Follow a rope from one end to the other, listing the parts it touches.
 *
 * A rope names only the two things it is tied to; the pulleys it runs over
 * each name the elements either side of them, so the path is walked one
 * pulley at a time. The result always starts at one end and finishes at the
 * other, with any pulleys in between.
 */
void followRope(const Common::Array<Part> &parts, const Part &rope, Common::Array<uint> &path);

/** One of the pop-up hints attached to a TIM2 puzzle. */
struct Hint {
	int16 x;
	int16 y;
	uint16 iconFlip;
	Common::String text;

	Hint() : x(0), y(0), iconFlip(0) {}
};

/**
 * A puzzle or saved machine.
 *
 * The three formats share a part record layout but disagree on the header that
 * precedes it, so the magic number at the start of the file selects the parser.
 */
class Level {
public:
	Level();

	/** Parse a level, returning false if the format is not understood. */
	bool load(Common::SeekableReadStream &stream);

	LevelFormat format() const { return _format; }
	const Common::String &title() const { return _title; }
	const Common::String &goal() const { return _goal; }
	const Common::Array<Part> &parts() const { return _parts; }
	const Common::Array<Hint> &hints() const { return _hints; }
	uint16 bonus1() const { return _bonus1; }
	uint16 bonus2() const { return _bonus2; }
	int16 airPressure() const { return _airPressure; }
	int16 gravity() const { return _gravity; }
	uint16 music() const { return _music; }

	/**
	 * Where the playfield starts on screen. Part positions are stored
	 * relative to this, and every puzzle in the game shipped with (8, 8).
	 */
	int16 originX() const { return _originX; }
	int16 originY() const { return _originY; }

private:
	bool loadTim1(Common::SeekableReadStream &stream, uint16 magic1, uint16 magic2);
	bool loadTim1Demo(Common::SeekableReadStream &stream);
	bool loadTim2(Common::SeekableReadStream &stream, uint16 magic2);

	/** Read one part record, whose total size depends on its type. */
	bool readPart(Common::SeekableReadStream &stream, PartPlacement placement, bool demo);

	LevelFormat _format;
	Common::String _title;
	Common::String _goal;
	uint16 _bonus1;
	uint16 _bonus2;
	int16 _airPressure;
	int16 _gravity;
	int16 _originX;
	int16 _originY;
	uint16 _music;
	Common::Array<Part> _parts;
	Common::Array<Hint> _hints;
};

} // End of namespace Tim

#endif
