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

#ifndef TIM_SIM_H
#define TIM_SIM_H

#include "common/array.h"
#include "common/rect.h"
#include "common/scummsys.h"

#include "tim/level.h"
#include "tim/shapes.h"

namespace Tim {

class Renderer;
struct RunningRope;

/**
 * Light brought to a point by a glass, from the point back to the glass.
 *
 * The game draws it as a wedge rather than a line, narrow at the fuse it is
 * heating and as tall as the glass at the other end.
 */
struct Beam {
	int x, y;                           ///< the fuse it falls on
	int glassX, glassTop, glassBottom;  ///< the glass it comes from

	Beam() : x(0), y(0), glassX(0), glassTop(0), glassBottom(0) {}
	Beam(int a, int b, int c, int d, int e) :
			x(a), y(b), glassX(c), glassTop(d), glassBottom(e) {}
};

/** Where the light of a laser goes, from one mirror to the next. */
struct LightRun {
	uint part;
	byte color;
	Common::Array<Common::Point> points;
};

/** A stretch of rope between two points, in screen coordinates. */
struct RopeRun {
	int x1, y1, x2, y2;
	int sag;         ///< how much longer the rope is than the way it has to go
	bool knot1, knot2; ///< whether it is tied at either end, not over a pulley
	bool isCable;    ///< whether it is made of steel

	RopeRun() : x1(0), y1(0), x2(0), y2(0), sag(0), knot1(false), knot2(false), isCable(false) {}
	RopeRun(int a, int b, int c, int d) :
			x1(a), y1(b), x2(c), y2(d), sag(0), knot1(false), knot2(false), isCable(false) {}
};

/** A part of the machine while it runs, in the coordinates of the puzzle. */
struct Piece {
	uint part;       ///< its entry on the board
	uint16 type;
	bool own;        ///< came with the puzzle rather than out of the parts bin
	bool loose;      ///< moves, rather than being fixed down
	bool drags;      ///< does not roll
	bool drives;     ///< turns on its own, whatever its belt does
	bool burns;      ///< has a fuse
	bool firm;       ///< is hit as if it were fixed down, and hits so
	bool turned, upsideDown;

	bool gone;       ///< used up, burst or eaten
	bool home;       ///< Mel is, or something had what it was after
	bool eaten;
	bool sucked;     ///< into a vacuum cleaner
	bool punched;    ///< by a boxing glove
	bool done;       ///< has already had its go this step
	bool held;       ///< a see-saw its ropes will not let tip
	bool freed;      ///< and one they are already known to let
	bool asked;      ///< and one whose ropes are being tried right now

	Piece *next;     ///< in the list it is on
	Piece *near;     ///< in whatever was last looked for
	int nearX, nearY; ///< and how far off it was

	int picture, lastPicture, earlierPicture;
	int restPicture; ///< what it showed before anything ran
	int run;         ///< whether it is going, and which way
	int counter;
	int heat;

	int x, y, lastX, lastY, earlierX, earlierY;
	int startX, startY;
	int fineX, fineY; ///< in fractions of a pixel
	int drawX, drawY; ///< where its picture goes
	int vx, vy;       ///< in fractions of a pixel a step
	int width, height;
	int fullWidth, fullHeight;   ///< of its picture at rest
	int solidWidth, solidHeight; ///< of the room it takes up
	int mass;        ///< with whatever is riding in it
	int force;       ///< how hard it hits

	bool resting;    ///< lying against something rather than having just hit it
	bool metFixed, metLoose;
	bool knocked;    ///< has already been hit by something else this step
	bool riding;     ///< being carried in a bucket

	Piece *hit;      ///< what it last ran into
	int hitAngle;    ///< which way the surface it met faces
	int hitSide;     ///< and which side of the outline that is
	bool heldLeft, heldRight; ///< on which sides of its middle it is held up

	/** A corner of its outline, and which way the side after it faces. */
	struct Corner {
		int x, y;
		int angle;
	};

	bool solid;      ///< whether it has an outline at all
	uint corners;
	Corner outline[kMaxCorners];

	Piece *link[4];  ///< what its ropes go to first, or the gears it meshes with
	Piece *plug[2];
	Piece *belt;     ///< what is at the other end of its belt
	RunningRope *rope[2];
	int tieX[2], tieY[2]; ///< where a rope is tied, from its picture

	Piece *target;   ///< what a glass is heating

	Piece();
	int middleX() const { return x + width / 2; }
	int middleY() const { return y + height / 2; }
};

/** A rope tying two parts together, which can pull but never push. */
struct RunningRope {
	Piece *end[2];
	int slot[2];     ///< which end of a see-saw either end is on
	int x[2], y[2];  ///< where the ends were when the last step was over
	int lastX[2], lastY[2], earlierX[2], earlierY[2];
	bool noted;      ///< whether that has been brought up to date this step

	/**
	 * How much rope there is between either end and what it goes to first.
	 * What one end takes the other gives up, the rest never changing.
	 */
	int allowed[2];
	int slack;       ///< steps of a see-saw it has been let out by

	RunningRope();
};

/**
 * The machine running.
 *
 * Things move the way they do in the original game: in whole steps thirty or
 * so times a second, in fractions of a pixel, and against an outline drawn
 * round each part rather than against its picture. The order everything has
 * its go in is the game's too, as a puzzle can hang on it.
 */
class Simulation {
public:
	Simulation();
	~Simulation();

	/**
	 * Take a copy of the board and set everything on it to its start.
	 *
	 * @param renderer  knows how big the pictures are
	 * @param level     supplies gravity and air pressure
	 * @param parts     everything on the board, including parts the player placed
	 * @param puzzle    which puzzle it is, for telling when it is solved
	 * @param leftOver  whether there are pistols the player has not put out
	 * @param evenMore  whether to go by the rules of The Even More Incredible Machine
	 */
	void build(Renderer &renderer, const Level &level, const Common::Array<Part> &parts, uint puzzle,
			   bool leftOver, bool evenMore);

	/**
	 * Whether the last of some parts has room among the others. What things
	 * are built from takes up its box, and anything loose its outline.
	 */
	static bool lastFits(Renderer &renderer, const Level &level, const Common::Array<Part> &parts, bool evenMore);

	/**
	 * The board as the simulation currently has it, which is what should be
	 * drawn rather than the board the player built. Things come and go as the
	 * machine runs, so there can be more on it.
	 */
	const Common::Array<Part> &parts() const { return _parts; }

	/** Advance one frame, which is half a step of the machine. */
	void tick();

	/** Where light is falling, for drawing. */
	const Common::Array<Beam> &beams() const { return _beams; }

	/** Where the ropes run, for drawing. */
	void ropeRuns(Common::Array<RopeRun> &runs) const;

	bool won() const { return _won; }

	/** Sounds the machine has asked for since the last time they were taken. */
	const Common::Array<uint16> &pendingSounds() const { return _pendingSounds; }
	void clearPendingSounds() { _pendingSounds.clear(); }

private:
	/** What to look through for something. */
	enum Which {
		kWhichFixed = 1,
		kWhichLoose = 2,
		kWhichBoth = 3
	};

	/** What moving one end of a rope does to the other. */
	enum RopeEffect {
		kRopeSlack = 1,
		kRopeUp = 2,
		kRopeDown = 4,
		kRopeLeft = 8,
		kRopeRight = 0x10,
		kRopeTrying = 0x8000 ///< only asking, so nothing is to change
	};

	/** A see-saw that has been knocked, waiting for its turn to tip. */
	struct Tipping {
		Piece *piece;
		int force;

		Tipping() : piece(nullptr), force(0) {}
		Tipping(Piece *p, int f) : piece(p), force(f) {}
	};

	/** Something moving, against what it may be running into. */
	struct Meeting;

	void clear();
	void requestSound(uint16 id);

	// Building the machine, in sim.cpp.
	Piece *newPiece(uint16 type);
	/**
	 * Whether something goes before another as heavy in the lists. That is
	 * from the bottom right up in The Even More Incredible Machine; in the
	 * first game it only hung on which was there first.
	 */
	bool goesAhead(const Piece *piece, const Piece *other) const;
	void addFixed(Piece *piece);

	/** Where a part goes among the ones that stand still, in the later release. */
	uint placeAmong(const Common::Array<uint> &standing, uint index) const;
	void addLoose(Piece *piece);
	void addPart(Piece *piece);
	void joinRopes(const Common::Array<Piece *> &pieces);
	void joinGears();
	void syncParts();
	void noteMoves();
	/** Bring where the ropes on a part are tied up to date with its picture. */
	void tie(Piece *piece) const;

	/** The first of everything, and the one after another. */
	Piece *first(int which) const;
	Piece *after(const Piece *piece, int which) const;

	/** Bring the size of a part and where it is drawn up to date. */
	void place(Piece *piece) const;
	void buildOutline(Piece *piece) const;
	void boxOutline(Piece *piece, int right, int bottom) const;
	static void setAngles(Piece *piece, uint count);
	void setAcross(Piece *piece, int x) const;
	void setDown(Piece *piece, int y) const;

	/** Look for things near a part, measured from its edges. */
	void lookAround(Piece *from, int which, int left, int right, int above, int below);
	/** Or in a box, measured from its corner. */
	void lookInBox(Piece *from, int which, int left, int right, int top, int bottom);
	/** Or for fuses in one. */
	void lookForFuses(Piece *from, int left, int right, int top, int bottom);
	/** Or for things lying across a line, measured from its corner. */
	void lookAlong(Piece *from, const int line[4]);

	/** One step of the machine. */
	void step();

	/** Let a part do whatever it does by itself. */
	void work(Piece *piece);

	/** Let a part answer being hit; false if that is all there is to it. */
	bool answerHit(Piece *mover);

	// How the parts work, in sim.cpp.
	void workTeeter(Piece *piece);
	void tipTeeter(Piece *piece);
	void workBalloon(Piece *piece);
	void workConveyor(Piece *piece);
	void workMouseCage(Piece *piece);
	void workCat(Piece *piece);
	void workJack(Piece *piece);
	void workGear(Piece *piece);
	void workFishbowl(Piece *piece);
	void workBellows(Piece *piece);
	void workCannon(Piece *piece);
	void workDynamite(Piece *piece);
	void workBullet(Piece *piece);
	void workPlunger(Piece *piece);
	void workFan(Piece *piece);
	void workFlashlight(Piece *piece);
	void workGenerator(Piece *piece);
	void workPistol(Piece *piece);
	void workBulb(Piece *piece);
	void workMagnifier(Piece *piece);
	void workMonkey(Piece *piece);
	void workGlove(Piece *piece);
	void workRocket(Piece *piece);
	void workScissors(Piece *piece);
	void workSolarPanel(Piece *piece);
	void workTrampoline(Piece *piece);
	void workWindmill(Piece *piece);
	void workExplosion(Piece *piece);
	void workMouse(Piece *piece);
	void workCandle(Piece *piece);
	void workMotor(Piece *piece);
	void workVacuum(Piece *piece);
	void workMel(Piece *piece);
	void workMelHouse(Piece *piece);
	void workAlligator(Piece *piece);
	void workTeapot(Piece *piece);
	void workBumper(Piece *piece);

	/** Something has gone up the hose of a vacuum cleaner. */
	void swallow(Piece *piece);
	/** Mel has run into something, or it into him. */
	void landMel(Piece *mel, const Piece *other, int angle);
	/** @return whether what hit it should go on to bounce off it */
	bool hitAlligator(Piece *mover, Piece *alligator);
	/** Whether something goes right past something else instead of into it. */
	bool passesThrough(uint16 type, uint16 other) const;

	bool hitTeeter(Piece *mover, Piece *teeter);
	bool hitGear(Piece *mover, Piece *gear);
	bool hitOutlet(Piece *mover, Piece *outlet);
	bool hitTrampoline(Piece *mover, Piece *trampoline);

	void power(Piece *piece);
	void turnBelt(Piece *piece, int run);
	bool geared(const Piece *piece) const;
	void startCage(Piece *cage);
	void startMonkey(Piece *monkey);
	void breakBowl(Piece *bowl);
	void explode(Piece *dynamite);
	Piece *addExplosion(int x, int y);
	void cutWall(Piece *wall, const Piece *explosion);
	void scareCat(Piece *cat);
	void singe(Piece *from, int left, int right, int top, int bottom);
	void blow(Piece *from, int strength);
	void tripUnder(Piece *teeter, bool down, int across);
	void punchAbove(Piece *piece, int middle);
	bool roomFor(const Piece *piece);
	bool turnGears(Piece *from, Piece *piece, bool same, bool jammed);
	void moveGears(Piece *piece, bool jammed);
	void cutRopes(Piece *scissors);
	void shoot(Piece *from, uint16 type, int x, int y, int backX, int backY, int vy);
	void flipSwitch(Piece *outlet);

	// Everything from here to pullRope() is in physics.cpp.
	void setGravity(const Level &level);
	int pullOn(const Piece *piece) const { return _pull[piece->type]; }
	void limitSpeed(Piece *piece) const;
	void fall(Piece *piece);
	void move(Piece *piece);

	/** Stop something at whatever it has run into on the way. */
	bool findContact(Piece *piece);
	bool meetSides(Meeting &meeting);
	bool meetCorners(Meeting &meeting);

	/** What becomes of something lying on, hitting, or knocking another. */
	void rest(Piece *piece);
	void bounce(Piece *piece);
	void knock(Piece *piece);
	void thud(const Piece *piece);
	int contactSlope(const Piece *piece) const;
	static int angleBetween(const Piece *a, const Piece *b);
	void throwOff(Piece *piece, int angle, int speed) const;

	/** What is riding in a bucket, which goes where the bucket goes. */
	void findRiders(Piece *bucket);
	void loadBucket(Piece *bucket) const;
	void carryRiders(Piece *bucket);

	/** Where the ends of a rope are, kept from one step to the next. */
	void noteEnds(RunningRope *rope) const;
	void tieLengths(RunningRope *rope) const;

	/** How a rope runs from one of its ends to what it goes to first. */
	int ropeRun(const RunningRope *rope, int end, int &dx, int &dy) const;
	int notedRun(const RunningRope *rope, int end) const;
	int ropeEffect(const RunningRope *rope, int end, bool down) const;

	/** Have a rope haul on what it is tied to; true if it will not give. */
	bool tug(Piece *from, Piece *piece, int slot, int effect, int mass, int force);
	bool tugTeeter(Piece *from, Piece *teeter, int slot, int effect, int mass, int force);
	/** Whether the ropes on a see-saw keep it from tipping. */
	bool teeterHeld(Piece *from, Piece *teeter, int trying, int mass, int force);
	/** Have a see-saw wait its turn to tip; false if something harder hit it. */
	bool queueTipping(Piece *teeter, int force);
	/** Hold something to its rope, drawing on what is at the other end. */
	bool pullRope(Piece *piece);
	void slipOffPulley(RunningRope *rope, int end, int &missing);

	/** Whether what the puzzle asks for has happened, in goals.cpp. */
	bool solved();
	bool solvedSpecially(bool holds, bool listed);
	/** Whether something has gone on holding for more than so many steps. */
	bool lasts(bool holds, int steps);
	/** Whether everything of a type has its corner inside of somewhere. */
	bool allInside(uint16 type, const Common::Rect &room) const;
	/** How much brick wall there is left, and how much there was. */
	int wallLeft(int &whole) const;

	Renderer *_renderer;
	int _originX, _originY;

	Common::Array<Part> _parts;
	Common::Array<Piece *> _pieces;       ///< everything there is, to be let go of
	Common::Array<RunningRope *> _ropes;
	Piece *_fixed;
	Piece *_loose;
	Common::Array<Tipping> _tipping;      ///< the hardest hit first

	enum { kTypeCount = 128 };
	int _pull[kTypeCount];                ///< what gravity adds each step, negative for up
	int _top[kTypeCount];                 ///< and the fastest it can go

	bool _betweenSteps;
	bool _evenMore;                       ///< going by the rules of The Even More Incredible Machine
	uint32 _steps;
	int _goalCount;                       ///< for goals that have to last
	Common::Array<bool> _hasRun;
	uint _puzzle;
	bool _leftOver;                       ///< whether there are pistols still in the bin
	bool _won;

	Common::Array<Beam> _beams;
	Common::Array<uint16> _pendingSounds;
};

} // End of namespace Tim

#endif
