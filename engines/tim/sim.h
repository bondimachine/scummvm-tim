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
#include "common/array.h"
#include "common/rect.h"
#include "common/scummsys.h"

namespace Tim {

/** How long everything must stand still before the machine is called done. */
static const uint32 kSettleTicks = 120;

class Level;
class Renderer;
struct Part;

/** How a moving part answers to gravity, and what shape it collides as. */
enum BodyKind {
	kBodyBall = 0, ///< a circle that falls, bounces and rolls
	kBodyHanging,  ///< a box that falls, such as a bucket
	kBodyFloating, ///< a box that rises, such as a balloon
	kBodyRocket    ///< a box that stays put until lit, then climbs
};

/** A part the simulation moves, in screen coordinates. */
struct Body {
	uint part;    ///< which entry of the board this is
	BodyKind kind;
	uint16 type;
	uint16 appearance;
	float x, y;   ///< centre
	float vx, vy; ///< pixels per tick
	int radius;   ///< for a ball
	int halfW;    ///< for a box
	int halfH;
	bool active;  ///< cleared once it leaves the playfield
	bool fellOut; ///< and it went out by the bottom rather than the side
	bool loaded;  ///< a bucket that has had something dropped into it
	bool popped;  ///< a balloon that has burst

	int contact;      ///< the part it last ran into, or -1
	int contactAngle; ///< which way the surface it met faces
	uint contactSide; ///< which side of the other part's outline that was
	bool resting;     ///< lying against it rather than having just hit it
	bool heldLeft;    ///< held up to the left of its middle
	bool heldRight;   ///< and to the right

	Body() : part(0), kind(kBodyBall), type(0), appearance(0), x(0), y(0),
			 vx(0), vy(0), radius(0), halfW(0), halfH(0),
			 active(true), fellOut(false), loaded(false), popped(false),
			 contact(-1), contactAngle(0), contactSide(0), resting(false),
			 heldLeft(false), heldRight(false) {}
};

/**
 * Light brought to a point by a glass, from the point back to the glass.
 *
 * The game draws it as a wedge rather than a line, narrow at the fuse it is
 * heating, so the spread is half how wide it is at the glass.
 */
struct Beam {
	int x1, y1, x2, y2;
	int spread;

	Beam() : x1(0), y1(0), x2(0), y2(0), spread(0) {}
	Beam(int a, int b, int c, int d, int s) :
			x1(a), y1(b), x2(c), y2(d), spread(s) {}
};

/** A rope tying two parts together, which can pull but never push. */
struct Rope {
	uint part;                 ///< the rope's own entry on the board
	Common::Array<uint> path;  ///< from one end, over any pulleys, to the other
	uint slots[2];             ///< which end of a see-saw either end is on

	/**
	 * How much rope there is between either end and what it goes to first.
	 * What one end takes the other gives up, the rest never changing.
	 */
	int allowed[2];
	int slack;                 ///< steps of a see-saw it has been let out by

	Rope() : part(0), slack(0) {
		slots[0] = slots[1] = 0;
		allowed[0] = allowed[1] = -1;
	}
};

/**
 * The machine running.
 *
 * Things move the way they do in the original game: in whole steps thirty or
 * so times a second, in fractions of a pixel, and against an outline drawn
 * round each part rather than against its picture. What the parts then do to
 * one another, such as light and whatever goes off, is still worked
 * out from how the game behaves and is only close to it.
 */
class Simulation {
public:
	Simulation();
	~Simulation();

	/**
	 * Take a snapshot of the board and put every ball back at its start.
	 *
	 * @param renderer  used to rasterise the scenery
	 * @param level     supplies gravity, air pressure and the playfield origin
	 * @param parts     everything on the board, including parts the player placed
	 */
	void build(Renderer &renderer, const Level &level, const Common::Array<Part> &parts,
			   int width, int height, const Goal &goal);

	/**
	 * The board as the simulation currently has it.
	 *
	 * Some parts change as the machine runs, a teeter-totter most visibly, so
	 * this is what should be drawn rather than the board the player built.
	 */
	const Common::Array<Part> &parts() const { return _parts; }

	/** Advance one frame. */
	void tick();

	const Common::Array<Body> &bodies() const { return _bodies; }

	/** Whether the given part has gone off. */
	bool hasFired(uint part) const {
		return part < _firedAt.size() && _firedAt[part] != 0;
	}

	/** Whether the given body has come to rest walled in on both sides. */
	bool isBoxedIn(const Body &body) const;

	/** Which way the given part is being turned, if at all. */
	int8 driveOf(uint part) const {
		return part < _drive.size() ? _drive[part] : 0;
	}

	/** Whether the given part has power. */
	bool isPowered(uint part) const {
		return part < _powered.size() && _powered[part];
	}

	/** Where light is falling, for drawing. */
	const Common::Array<Beam> &beams() const { return _beams; }

	/** The ropes on the board, with the length each was tied at. */
	const Common::Array<Rope> &ropes() const { return _ropes; }

	/** The gaps balls have to drop through, in screen coordinates. */
	const Common::Array<Common::Rect> &hoops() const { return _hoops; }

	bool won() const { return _won; }

	/** Whether the machine has stopped doing anything. */
	bool hasSettled() const { return _stillFor > kSettleTicks; }

	/** Sounds the machine has asked for since the last time they were taken. */
	const Common::Array<uint16> &pendingSounds() const { return _pendingSounds; }
	void clearPendingSounds() { _pendingSounds.clear(); }

	/**
	 * Work out which parts are being turned, and which way.
	 *
	 * A mouse cage is the only thing that turns under its own power, though
	 * a windmill does while something is blowing on it. Every
	 * belt passes that motion on to the part at its other end, so a conveyor
	 * only runs once a chain of belts joins it to a cage. The result is one
	 * entry per part: 1 or -1 for the direction it turns, 0 for stopped.
	 */
	void computeDrive(const Common::Array<Part> &parts, Common::Array<int8> &drive) const;

private:
	void freeMasks();

	/** Rasterise the scenery, for telling what is in the way of light. */
	void rebuildMasks();

	/** Step every part that is being turned through its pictures. */
	void updateAnimations();

	/** Bring whatever light a glass stands by to a point on the fuse beyond it. */
	void updateLight();

	/** The box a part occupies on screen. */
	Common::Rect partBox(const Part &part) const;


	/** Snip any rope lying in a pair of scissors that has been set off. */
	void updateScissors();
	Common::Rect gloveButton(const Part &part) const;

	/** Whether a rope runs across a level line. */
	bool ropeCrosses(const Rope &rope, int left, int right, int y) const;

	/** Take away a rope that has been cut or has nothing to hold. */
	void loseRope(uint index);

	/** The body standing for a part, or -1 if the part does not move. */
	int bodyForPart(uint part) const;

	/** Write each body's position back so the board matches what is drawn. */
	void syncParts();

	bool solidAt(int x, int y) const;
	/** Score a ball that has just dropped through a hoop. */
	void checkHoops(Body &body, float previousY);

	/** See whether what the puzzle asks for has happened. */
	void checkGoal();

	/** Note a ball that has just dropped into a bucket, and score it if asked. */
	void checkBuckets(Body &body, float previousY);

	/** Light any bulb whose pull chain has been tugged. */
	void updateBulbs();

	/** Work out what has power, and set the fans turning. */
	void updatePower();

	/** Set off anything that has been knocked, lit or pulled. */
	void updateTriggers();

	/** Push whatever is close in front of a part that has just gone off. */
	void shove(uint index);

	/** Burst any balloon that has drifted onto something sharp or turning. */
	void updateBalloons();
	void burst(uint body, uint on);

	/** A corner of an outline, and which way the side after it faces. */
	struct Corner {
		int x, y;
		int angle;

		Corner() : x(0), y(0), angle(0) {}
		Corner(int cx, int cy) : x(cx), y(cy), angle(0) {}
	};

	/** The shape of a part, clockwise from its top left. */
	struct Outline {
		bool built;
		int picture;  ///< what it was drawn round, to tell when it is stale
		bool flipped;
		int width, height;
		Common::Array<Corner> corners;

		Outline() : built(false), picture(0), flipped(false), width(0), height(0) {}
	};

	/** A body over the course of one step, measured from its top left. */
	struct Mover {
		int x, y;         ///< in pixels
		int fromX, fromY; ///< and where the step started
		int fineX, fineY; ///< in fractions of a pixel
		int vx, vy;       ///< in fractions of a pixel a step
		int pull;         ///< what gravity adds each step, negative for up
		int top;          ///< the fastest it can go
		float shownX;     ///< where the last step left it to be seen
		float shownY;
		bool placed;      ///< and whether there has been one
		int64 force;      ///< how hard it hits
		int mass;         ///< with whatever is riding in it
		int bucket;       ///< the body it is being carried in, or -1
		bool still;       ///< takes no part in this step
		bool dealt;       ///< has already been knocked by another
		bool meetsFixed, meetsLoose;

		Mover() : x(0), y(0), fromX(0), fromY(0), fineX(0), fineY(0), vx(0), vy(0),
				  pull(0), top(0), shownX(0), shownY(0), placed(false), force(0), mass(0), bucket(-1), still(false), dealt(false),
				  meetsFixed(false), meetsLoose(false) {}
	};

	// Everything from here to answerHit() is in physics.cpp.
	void setUpPhysics();

	/** Move everything on by one step. */
	void moveBodies();
	void moveBody(uint index);

	/** Bring the outline of a part up to date with its picture. */
	void buildOutline(uint index);
	void partPlace(uint index, int &x, int &y) const;

	/** Stop a body at whatever it has run into on the way. */
	void findContact(uint index, int except);
	bool meet(uint index, uint other, bool hadContact, int hadAngle);
	bool meetSides(uint index, uint other, int move, bool hadContact, int hadAngle);
	bool meetCorners(uint index, uint other, int move, bool hadContact, int hadAngle);
	void noteContact(uint index, uint other, int angle, uint side);

	void settlePlace(Mover &mover, bool across, bool down);
	void limitSpeed(Mover &mover) const;
	int contactSlope(const Body &body) const;

	/** What becomes of a body lying on, hitting, or knocking another. */
	void rest(uint index);
	void bounce(uint index);
	void knock(uint index);

	/** How a rope runs from one of its ends to what it goes to first. */
	int ropeRun(const Rope &rope, uint end, int &dx, int &dy) const;

	/** Where a rope is tied on, or passes over a pulley. */
	void ropePixel(const Rope &rope, uint at, uint slot, int &x, int &y) const;

	/** What moving one end of a rope, up or down, does to the other. */
	int ropeEffect(const Rope &rope, uint end, bool down) const;

	/** Hold a body to its rope, drawing on what is at the other end. */
	bool pullRope(uint index);

	/**
	 * Have a rope haul on what it is tied to.
	 *
	 * @param trying  only ask, changing nothing
	 * @return true if it will not give
	 */
	bool tug(uint from, Rope &rope, uint end, int effect, bool trying, int64 force);

	/** Whether the ropes on a see-saw keep it from tipping. */
	bool teeterHeld(uint teeter, int except, bool trying);

	/** Take the pistols and what they have fired a step further. */
	void updateBullets();

	/** Mark what is riding in a bucket, which goes where the bucket goes. */
	void loadBucket(uint index);

	/** Blow on whatever is in front of a part. */
	void blow(uint from, int strength, int reach, int windmillReach);

	/** Have the fans blow, and any bellows that has been landed on. */
	void blowWinds();

	/** Tip the see-saws that were hit, throwing what is on them. */
	void swingTeeters();

	/** Let a part answer being hit; false if that is all there is to it. */
	bool answerHit(uint index);


	Renderer *_renderer;
	const Level *_level;

	/** The board, with the changes the running machine has made to it. */
	Common::Array<Part> _parts;

	/** Set when a part has moved and the masks no longer match the board. */
	int _animTick;
	bool _masksDirty;

	Common::Array<int> _aimed;       ///< what each glass is heating, or -1
	Common::Array<int> _heated;      ///< how long each fuse has been heated

	byte *_solid;
	int _width;
	int _height;

	/** Ask for a sound, unless the same one is already waiting. */
	void requestSound(uint16 id);

	Common::Array<Beam> _beams;

	/** Which parts have power, one entry per part on the board. */
	Common::Array<bool> _powered;

	/** Which way each part is being turned, worked out once a tick. */
	Common::Array<int8> _drive;

	/** Which parts have gone off, and how long ago. */
	Common::Array<uint32> _firedAt;

	/** Counts up while the machine runs, for turning things that spin. */
	uint32 _spin;

	/** How long everything has been still, so a machine can be called done. */
	uint32 _stillFor;
	Common::Array<uint16> _pendingSounds;
	Common::Array<Body> _bodies;
	Common::Array<Mover> _movers;
	Common::Array<Rope> _ropes;

	// One entry per part on the board.
	Common::Array<Outline> _outlines;
	Common::Array<int> _bodyOf;      ///< the body that stands for it, or -1
	Common::Array<float> _struck;    ///< how fast something has just hit it
	Common::Array<int> _tilts;       ///< which way a see-saw was just knocked
	Common::Array<int64> _tiltForce; ///< and how hard
	Common::Array<bool> _stuck;      ///< a see-saw its ropes would not let tip
	Common::Array<bool> _freed;      ///< and one they are already known to let
	bool _startled;                  ///< something has run into a cat
	Common::Array<bool> _tugged;     ///< something with a rope hauling on it
	Common::Array<int> _blown;       ///< how much longer a windmill will turn
	Common::Array<int> _springs;     ///< how far a trampoline has got in its throw
	Common::Array<Common::Rect> _hoops;

	Goal _goal;
	bool _won;
};

} // End of namespace Tim

#endif
