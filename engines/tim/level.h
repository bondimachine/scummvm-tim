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
class WriteStream;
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

/** How many kinds of box there are, going by their pictures. */
static const uint kBoxKinds = 5;

/** Part types that need special handling when drawing or parsing. */
enum PartType {
	kPartBowlingBall = 0,
	kPartBrickWall = 1,
	kPartHoop = 2,       ///< the incline; its shortest one makes a hoop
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
	kPartBaseball = 28,
	kPartFlashlight = 25,
	kPartFan = 24,
	kPartCannon = 18,
	kPartDynamite = 19,
	kPartBullet = 20,     ///< never in a puzzle, only out of a pistol
	kPartOutlet = 21,
	kPartPlunger = 22,
	kPartPistol = 27,
	kPartBulb = 29,
	kPartGenerator = 26,
	kPartMotor = 50,
	kPartMagnifier = 30,
	kPartMonkey = 31,
	kPartBoxingGlove = 35,
	kPartRocket = 36,
	kPartWindmill = 40,
	kPartExplosion = 41, ///< likewise, but out of dynamite
	kPartMouse = 42,
	kPartCannonball = 43,
	kPartTennisBall = 44,
	kPartScissors = 37,
	kPartSolarPanel = 38,
	kPartTrampoline = 39,
	kPartPulley = 7,
	kPartBelt = 8,
	kPartRope = 10,
	kPartPipeWall = 46,
	kPartWoodWall = 48,
	kPartLooseEnd = 49,   ///< of a rope that has been cut
	kPartVacuum = 51,     ///< this and the next three only in The Even More Incredible Machine
	kPartCheese = 52,
	kPartNail = 53,
	kPartMel = 54,
	kPartTitleWord = 55,  ///< only in the title and the credits, as the next two
	kPartTitlePlate = 56,
	kPartCredit = 57,
	kPartMelHouse = 58,   ///< and so are these, up to the last
	kPartSuperBall = 59,
	kPartDirtWall = 60,
	kPartAlligator = 61,
	kPartTeapot = 62,
	kPartEightBall = 63,
	kPartBumper = 64,
	kPartTitleBall = 65,
	kPartBox = 71,        ///< or a basket: other things go into it
	kPartSteelCable = 76,
	kPartSnips = 77,
	kPartFlint = 78,
	kPartSmallGear = 86,
	kPartProgrammableBall = 87,
	kPartMirror = 94,
	kPartLaserOutlet = 96,
	kPartScale = 108,     ///< a bucket that says what is in it
	kPartPoolCue = 117,
	kPartElectricPlug = 120,
	kPartLaterTeeter = 139,
	kPartLaserDetector = 148
};

/** How many colours the outlets that run on laser light come in. */
static const uint16 kLaserColors = 7;

/** Those of The Incredible Machine 2 that are something else in the first. */
enum LaterPartType {
	kPartDetonator = 22,
	kPartPhazer = 27,
	kPartCautionWall = 56,
	kPartCurvedPipe = 57,
	kPartMouseHole = 66,
	kPartMatch = 75,
	kPartColorBlock = 127,
	kPartMessage = 136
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
enum PartFlipFlags {
	kMayFlipHoriz = 0x0400,
	kMayFlipVert = 0x0200
};

/** What the flags of a part say about how it behaves. */
enum PartBehaviorFlags {
	kPartOwn = 0x8000,   ///< in flags1: came with the puzzle, not out of the parts bin
	kPartMoves = 0x1000, ///< in flags1: is not one of those that stay where they are
	kPartDrags = 0x20,   ///< in flags1: does not roll
	kPartTies = 4,       ///< in flags2: a rope can be tied to it
	kPartTiesTwo = 8,    ///< in flags2: and another to its other end
	kPartFirm = 0x8000,  ///< in flags2: is hit as if it were fixed down, and hits so
	kPartStacked = 0x1000, ///< in flags2: put together from several pictures
	kPartWider = 0x80,   ///< in flags2: comes in more than one width
	kPartTaller = 0x100, ///< in flags2: and in more than one height
	kPartDrives = 0x800, ///< in flags2: turns on its own, whatever its belt does
	kPartNeedsPower = 1, ///< in flags3: runs off a socket
	kPartGivesPower = 2, ///< in flags3: has a pair of sockets
	kPartBurns = 4,      ///< in flags3: has a fuse
	kPartGoesAnywhere = 8, ///< in flags3: is not kept to the grid the others are built on
	kPartLocked = 0x40,   ///< in flags3: stays where it is until it is let go of
	kPartScenery = 0x1000 ///< in flags3: only there to be looked at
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

class Kinds;
struct Part;

/**
 * Which end of a see-saw is down, told apart from which of its pictures is
 * showing. Turning it about mirrors the picture, so the two swap over.
 */
uint16 teeterSide(const Part &part, uint16 side);

/** Loose round parts that the simulation moves around. */
bool isBallType(uint16 type);

/**
 * Parts the simulation moves rather than leaving as scenery.
 *
 * Balls roll, a bucket hangs and falls, and a balloon rises. Anything else
 * stays where it was put.
 */
bool isMovableType(uint16 type);

/** Belts, ropes and cables, which join two parts instead of standing alone. */
bool isLinkType(uint16 type);

/** What a part of this type has in flags3 to begin with. */
uint16 usualFlags3(uint16 type);

/** One part placed on the board or waiting in the parts bin. */
struct Part {
	uint16 type;
	uint16 flags1;
	uint16 flags2;
	uint16 flags3;
	uint16 appearance;
	int16 width1;
	int16 height1;
	uint16 unknownA;
	uint16 unknownB;
	int16 width2;
	int16 height2;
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

	/**
	 * What a ball that can be set up is like: its density, bounce, friction,
	 * pull, mass and picture.
	 */
	int16 ball[6];

	/** On one out of the parts bin, its place there, or -1. */
	int16 binSlot;

	Part();

	bool isWall() const {
		return type == kPartBrickWall || type == kPartPipeWall ||
			   type == kPartWoodWall || type == kPartDirtWall;
	}

	bool flipHoriz() const { return (flags2 & kAppearanceFlipHoriz) != 0; }
	bool flipVert() const { return (flags2 & kAppearanceFlipVert) != 0; }

	bool mayFlipHoriz() const { return (flags1 & kMayFlipHoriz) != 0; }
	bool mayFlipVert() const { return (flags1 & kMayFlipVert) != 0; }

	bool isMovable() const { return isMovableType(type); }
	bool isPulley() const { return type == kPartPulley; }

	/** Which side of a pulley the rope to a neighbour leaves from. */
	uint ropeSide(uint neighbour) const { return ropeNeighbourA == (int)neighbour ? 1 : 0; }

	/** Whether one that was read from a file, along with some others, will do. */
	bool makesSense(uint numParts) const;

	bool isLink() const { return isLinkType(type); }

	/** Whether this part passes turning motion along to whatever it joins. */
	bool drivesLink() const { return type == kPartBelt; }

	/** Whether a belt can be strung around this part. */
	bool takesBelt() const { return beltAnchorSize > 0; }

	/** How many ropes can be tied to it. Pulleys are another matter. */
	uint ropeEnds() const {
		if (isPulley() || !(flags2 & kPartTies))
			return 0;

		return (flags2 & kPartTiesTwo) ? 2 : 1;
	}

	/** Forget everything this part is joined to. */
	void unjoin();

	int beltRadius() const { return beltAnchorSize / 2; }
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

/** Tie the ends its rope names to each other, over some pulleys in turn. */
void tieRope(Common::Array<Part> &parts, const Part &rope, const Common::Array<uint> &pulleys, bool later = false);

/** Undo that, leaving the rope with the ends it had. */
void untieRope(Common::Array<Part> &parts, const Part &rope);

/**
 * Turn the pulleys a rope goes over to face the way it pulls on them.
 *
 * @param later  whether they are those of The Incredible Machine 2, which know
 *               where they are tied
 */
void turnPulleys(Common::Array<Part> &parts, const Part &rope, bool later = false);

/**
 * Plug a part that runs off a socket into the one it is standing next to,
 * if there is one free, and out of any that it has been taken away from.
 */
void plugIn(Common::Array<Part> &parts, uint index);

/** Take out whatever is plugged into a part, or unplug it. */
void unplug(Common::Array<Part> &parts, uint index);

/** One of the pop-up hints attached to a TIM2 puzzle. */
struct Hint {
	int16 x;
	int16 y;
	uint16 iconFlip;
	Common::String text;

	Hint() : x(0), y(0), iconFlip(0) {}
};

/** Something that has to come about for a TIM2 puzzle to be solved. */
struct LevelGoal {
	int16 part;
	int16 from;   ///< the pictures the part may show
	int16 to;
	int16 count;  ///< how many like it there have to be, or 0 for just itself
	int16 x;      ///< or else where on the board it has to get
	int16 y;
	int16 width;  ///< -1 for anywhere off the board
	int16 height;

	LevelGoal() : part(-1), from(0), to(0), count(0), x(0), y(0), width(0), height(0) {}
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

	/** Start on an empty board, and list everything there is to put on it. */
	void startFreeform(Common::Array<Part> &kinds, bool evenMore);

	/**
	 * Read a machine the player built, or write one that the game can read.
	 *
	 * The Even More Incredible Machine keeps what it is meant to do in it, and
	 * may have only some parts in the bin, for somebody else to solve it.
	 */
	bool loadMachine(Common::SeekableReadStream &stream);
	void saveMachine(Common::WriteStream &stream, const Common::Array<Part> &parts, bool evenMore,
					 const Common::Array<Part> *bin) const;

	/** Whether what a machine has in its bin is all there is to use. */
	bool ownBin() const { return _ownBin; }

	/** Start on an empty board of The Incredible Machine 2. */
	void startLater();

	/** Write a machine that The Incredible Machine 2 can read, with what it is meant to do. */
	void saveLater(Common::WriteStream &stream, const Common::Array<Part> &parts, const Kinds &kinds) const;

	/** On a color of the board that is not from the palette. */
	static const uint32 kMixedColor = 0x10000;

	void setAirPressure(int16 airPressure) { _airPressure = airPressure; }
	void setGravity(int16 gravity) { _gravity = gravity; }
	void setMusic(uint16 music) { _music = music; }
	void setGoal(const Common::String &goal) { _goal = goal; }
	void setTitle(const Common::String &title) { _title = title; }
	void setBackgroundColor(uint32 color) { _backgroundColor = color; }
	void setGoalHold(uint16 steps) { _goalHold = steps; }
	void setFormerPictures(bool former) { _formerPictures = former; }
	void setOrigin(int16 x, int16 y) {
		_originX = x;
		_originY = y;
	}

	LevelFormat format() const { return _format; }
	const Common::String &title() const { return _title; }
	const Common::String &goal() const { return _goal; }
	const Common::Array<Part> &parts() const { return _parts; }
	Common::Array<Part> &parts() { return _parts; }
	const Common::Array<Hint> &hints() const { return _hints; }
	const Common::Array<LevelGoal> &goals() const { return _goals; }
	Common::Array<Hint> &hints() { return _hints; }
	Common::Array<LevelGoal> &goals() { return _goals; }

	/** How many steps they have to go on for. */
	uint16 goalHold() const { return _goalHold; }

	/** Whether its goals go by the pictures there were before Contraptions. */
	bool hasFormerPictures() const { return _formerPictures; }
	uint16 bonus1() const { return _bonus1; }
	uint16 bonus2() const { return _bonus2; }
	int16 airPressure() const { return _airPressure; }
	int16 gravity() const { return _gravity; }
	uint16 music() const { return _music; }

	/**
	 * What is behind everything, where a puzzle has its own: one of the palette,
	 * or with kMixedColor, five bits each of red, green and blue.
	 */
	uint32 backgroundColor() const { return _backgroundColor; }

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
	uint32 _backgroundColor;
	bool _ownBin;
	Common::Array<Part> _parts;
	Common::Array<LevelGoal> _goals;
	uint16 _goalHold;
	bool _formerPictures;
	Common::Array<Hint> _hints;
};

} // End of namespace Tim

#endif
