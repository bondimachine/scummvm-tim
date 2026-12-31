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

#ifndef TIM_PALMSIM_H
#define TIM_PALMSIM_H

#include "common/array.h"
#include "common/rect.h"
#include "common/str.h"

namespace Tim {

/** The parts of the game for Palm OS, as its files number them. */
enum PalmKind {
	kPalmBall = 0,
	kPalmBricks,
	kPalmConveyor,
	kPalmPulley,
	kPalmFlashlight,
	kPalmMagnifier,
	kPalmCandle,
	kPalmRocket,
	kPalmOutlet,
	kPalmMotor,
	kPalmGenerator,
	kPalmFan,
	kPalmSolarCell,
	kPalmBulb,
	kPalmKindCount
};

/** What a part does, and what it lets the others do to it. */
enum PalmTrait {
	kPalmMoves     = 1 << 0,  ///< falls, and bumps into the others
	kPalmReaches   = 1 << 1,  ///< may get near of others, or away, while the machine runs
	kPalmFlips     = 1 << 2,  ///< can be turned around
	kPalmTakesBelt = 1 << 3,
	kPalmHasBelt   = 1 << 4,  ///< turns what takes one
	kPalmTakesLight = 1 << 5,
	kPalmShines    = 1 << 6,
	kPalmHasFuse   = 1 << 7,
	kPalmBurns     = 1 << 8,  ///< lights a fuse
	kPalmPlugs     = 1 << 9,  ///< needs electricity
	kPalmPowers    = 1 << 10, ///< has some
	kPalmBlows     = 1 << 11,
	kPalmLight     = 1 << 12, ///< goes along with the wind
	kPalmGoals     = 1 << 13, ///< can be what a puzzle is about
	kPalmSnaps     = 1 << 14  ///< goes on a grid
};

/** The four sides of a part. */
enum PalmSide {
	kPalmTop = 0,
	kPalmRight,
	kPalmBottom,
	kPalmLeft
};

/** What is always the same for all of the parts of a kind. */
struct PalmTraits {
	uint16 traits;
	byte layers;      ///< which of the four layers it draws something on
	byte width;
	byte height;
	int8 beltX;       ///< where the belt goes around
	int8 beltY;
	int8 fuseX;       ///< where it burns
	int8 fuseY;
	const uint16 *shape[2]; ///< what is solid of it, for either way it faces
	byte shapeWidth;  ///< how many of the bits of each row there are
	uint16 toolbarPicture;
	uint16 picture;   ///< the first one on the board
};

/** A part, on the board or as the toolbar has it. */
struct PalmPart {
	PalmKind kind;
	uint16 facing;
	bool fixed;       ///< belongs to the puzzle, the player can't have it
	bool goal;        ///< has to be reached to solve the puzzle

	Common::Point pos;
	int16 width;
	int16 height;
	Common::Point home; ///< where it was put

	// While the machine runs.
	bool colliding;
	bool ticking;
	bool reached;     ///< has been switched on or lit
	bool fuse;        ///< can still be lit
	bool lit;
	int16 x;          ///< in sixteenths of a pixel
	int16 y;
	int16 lastX;
	int16 lastY;
	int16 speedX;
	int16 speedY;
	int16 level;      ///< how much power there is, and which way it turns
	int16 phase;      ///< of what turns
	int16 countdown;  ///< for how long yet
	bool covered[4];  ///< by the part on that side

	// What it is connected to.
	PalmPart *source;
	PalmPart *out[2];
	int16 belt[8];

	explicit PalmPart(PalmKind kind);

	const PalmTraits &traits() const;
	bool has(PalmTrait trait) const { return traits().traits & trait; }
	Common::Rect box() const { return Common::Rect(pos.x, pos.y, pos.x + width, pos.y + height); }

	void place(int newX, int newY);
	void face(uint newFacing);
	void turn();
	void stop();
	void tick();
	void setLevel(int newLevel, int depth = 0);

	/** Whether the solid of both is at the same place. */
	bool touches(const PalmPart &other) const;

	/** Mark the sides where these two make up one longer piece. */
	void cover(PalmPart &other);

	/** Bump into @p other. */
	void collide(PalmPart &other, bool back = false);

	/** Connect to @p other if it got near, or let it go if it went away. */
	void approach(PalmPart &other, bool back = false);

	/** Forget about @p other. */
	void disconnect(PalmPart &other);
	void connect(PalmPart &other);

private:
	void move(int newX, int newY);
	void fall(bool rocket);
	void limitSpeed();
	int zoneOf(const PalmPart &other, int halfHeight) const;
	int bounceOff(const PalmPart &other);
	int landOn(const PalmPart &other);
	void bounceTogether(PalmPart &other);
	void reflect(int dx, int dy);
	void slideOff(const PalmPart &other);
	void layBelt(const PalmPart &other);
	Common::Rect lens() const;
	int gapTo(const PalmPart &other, int &off) const;
	const uint16 *shape() const { return traits().shape[facing ? 1 : 0]; }

	/** What is solid of one row, the leftmost pixel being the highest bit. */
	uint32 row(int at) const;
};

/** A machine for Palm OS: its board, what is in the toolbar, and what it is about. */
class PalmMachine {
public:
	static const uint kMaxParts = 32;
	static const uint kMaxCount = 9;     ///< of a kind in the toolbar
	static const uint kMaxSize = 0x300;  ///< of a puzzle in a file

	PalmMachine();
	~PalmMachine() { clear(); }

	Common::String _name;
	Common::String _goal;
	byte _backdrop;
	uint16 _counts[kPalmKindCount];
	Common::Array<PalmPart *> _parts;

	void clear();

	/** Read a puzzle, or return false for one of a newer version. */
	bool load(const Common::Array<byte> &data);
	Common::Array<byte> save() const;

	/** Add a part, or return nullptr if there are too many. */
	PalmPart *add(PalmKind kind);
	void remove(PalmPart *part);

	/** See which parts are near enough to be connected. */
	void connectParts();

	/** Whether there are parts over each other, and which. */
	bool findOverlaps(Common::Array<const PalmPart *> *overlaps = nullptr) const;

	/** Returns false if there are parts over each other. */
	bool start();
	void stop();
	bool isRunning() const { return _running; }

	/** One step. Returns whether the puzzle is solved. */
	bool step();

private:
	void restoreConnection(const byte *where, bool source);

	bool _running;
	Common::Array<PalmPart *> _movers;
	Common::Array<PalmPart *> _others;
	Common::Array<PalmPart *> _reachers;
	Common::Array<PalmPart *> _goals;
};

/** The order in which the toolbar has the parts. */
extern const PalmKind kPalmToolbar[kPalmKindCount];

} // End of namespace Tim

#endif
