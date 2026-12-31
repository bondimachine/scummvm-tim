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

#ifndef TIM_PHYSICS_H
#define TIM_PHYSICS_H

#include "common/array.h"

#include "tim/body.h"
#include "tim/level.h"
#include "tim/maths.h"

namespace Tim {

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

/** Whose way of doing things a machine goes by, each adding to those before. */
enum Rules {
	kRulesFirst,    ///< The Incredible Machine
	kRulesEvenMore, ///< The Even More Incredible Machine
	kRulesLater,    ///< The Incredible Machine 2 and 3
	kRulesNewest    ///< Contraptions, and all since
};

/**
 * How things move, meet, and hold each other up, in all of the games.
 *
 * Things move in whole steps, in fractions of a pixel, and against an outline
 * drawn round each part rather than against its picture. The order everything
 * has its go in is the games' too, as a puzzle can hang on it. What the parts
 * do by themselves is up to the games.
 */
class Physics {
public:
	Physics(Rules rules);
	virtual ~Physics();

	/** Go on by one step. */
	void step();

	/**
	 * The board as the machine currently has it, which is what should be
	 * drawn rather than the board the player built. Things come and go as the
	 * machine runs, so there can be more on it.
	 */
	const Common::Array<Part> &parts() const { return _parts; }

	/** Where the ropes run, for drawing. */
	void ropeRuns(Common::Array<RopeRun> &runs) const;

	/** Whether what was asked for has happened. */
	bool won() const { return _won; }

	/** Sounds the machine has asked for since the last time they were taken. */
	const Common::Array<uint16> &pendingSounds() const { return _pendingSounds; }
	void clearPendingSounds() { _pendingSounds.clear(); }

protected:
	/** What to look through for something. */
	enum Which {
		kFixedOnes = 1,
		kLooseOnes = 2,
		kAllOnes = 3
	};

	/** What a pull on a rope does to the other end of it. */
	enum RopeEffect {
		kSlack = 1,
		kUp = 2,
		kDown = 4,
		kSidewaysLeft = 8,
		kSidewaysRight = 0x10,
		kTrying = 0x8000 ///< only asking, so nothing is to change
	};

	/** A see-saw that has been knocked, waiting for its turn to tip. */
	struct Tipping {
		Body *body;
		int32 force;
	};

	/** Something moving, against what it may be running into. */
	struct Meeting;

	// What each of the games has a say in.

	/** Work out the size of a body and where it shows. */
	virtual void place(Body *body) const = 0;

	/** Let a part do whatever it does by itself. */
	virtual void work(Body *body) = 0;

	/** What becomes of something once everything is where it was going. */
	virtual void react(Body *body) = 0;

	/** Whether a part holds against a pull on its rope. */
	virtual bool pulled(Body *from, Body *body, int slot, int effect, int mass, int32 force) = 0;

	/** Whether something goes right past something else instead of into it. */
	virtual bool passesThrough(uint16 type, uint16 other) const = 0;

	/** Before anything has moved, and after everything has. */
	virtual void beginStep() {}
	virtual void endStep() = 0;

	/** Whether a part works out what it does after it has moved, as what rolls can. */
	virtual bool rollsAfterwards(const Body *body) const { return false; }

	/** Whether something comes off whatever it hits as fast as it went in. */
	virtual bool isElastic(const Body *body) const = 0;

	/** Something is off the board by a long way. */
	virtual void stray(Body *body) const = 0;

	/** Something is about to bounce off what it hit. */
	virtual void land(const Body *body) {}

	/** Where the middle of something is, for which side of an edge it stands on. */
	virtual int middleOf(const Body *body) const { return body->x + (body->solidWidth >> 1); }

	/** Where something in a bucket has its middle and its foot, from its corner. */
	virtual void standsAt(const Body *body, int &middle, int &foot) const;

	/** Whether what is near a part goes by its place rather than its picture. */
	virtual bool isWhereItShows(const Body *body) const { return true; }

	/** How wide something is to what looks for it in a box. */
	virtual int roomAcross(const Body *body) const { return body->solidWidth; }

	void clear();
	void requestSound(uint16 id);

	/** The first of everything, and the one after another. */
	Body *first(int which) const;
	Body *after(const Body *body, int which) const;

	void setPlace(Body *body, int x, int y) const;
	void keepHistory();

	/** Look for things near a part, measured from its edges. */
	void findNear(Body *body, int which, int left, int right, int up, int down) const;
	/** Or in a box, measured from its corner. */
	void findIn(Body *body, int which, int left, int right, int top, int bottom) const;

	// Moving, in physics.cpp.
	int pullOn(const Body *body) const;
	int bounceOf(const Body *body) const;
	int frictionOf(const Body *body) const;
	void limitSpeed(Body *body) const;
	void fall(Body *body) const;
	void advance(Body *body) const;
	void move(Body *body);
	static void launch(Body *body, int angle, int speed);

	/** Stop something at whatever it has run into on the way. */
	bool findContact(Body *body);
	uint sides(const Body *body) const;
	bool meetSides(Meeting &meeting) const;
	bool meetCorners(Meeting &meeting) const;

	/** What becomes of something lying on another, or bouncing off it. */
	int contactSlope(const Body *body) const;
	void rest(Body *body) const;
	void bounce(Body *body);
	/** Put something right at the edge of the pixel it is in, on the side it is going to. */
	void settle(Body *body) const;
	static void turn(int &x, int &y, int angle);

	/** What is riding in a bucket, which goes where the bucket goes. */
	static bool rides(const Body *bucket, const Body *body);
	void findRiders(Body *bucket) const;
	void loadBucket(Body *bucket) const;
	void carryRiders(Body *bucket) const;

	// Ropes, in ropes.cpp.

	/** Where a rope is tied to a part, on the board. */
	int tiedX(const Body *body, int slot) const;
	int tiedY(const Body *body, int slot) const;

	/** Where the ends of a rope are, kept from one step to the next. */
	void noteEnds(Rope *rope) const;
	void tieLengths(Rope *rope) const;

	/** How far it is from one end of a rope to what it goes to first. */
	int notedRun(const Rope *rope, int end) const;
	int ropeRun(const Rope *rope, int end, int &dx, int &dy) const;
	int ropeEffect(const Rope *rope, int end, bool down) const;

	/** Hold something to its rope, drawing on what is at the other end. */
	bool pullRope(Body *body);
	void slipOffPulley(Rope *rope, int end, int &missing) const;

	/** Have a see-saw wait its turn to tip; false if something harder hit it. */
	bool queueTipping(Body *teeter, int32 force);

	/** Whether the ropes on a see-saw keep it from tipping. */
	bool pulledThrough(const Body *from, Body *body, bool trying, int mass, int32 force);

	// What some parts do when their rope is pulled.
	bool pulledTeeter(Body *from, Body *body, int slot, int effect, int mass, int32 force);
	bool heldByWeight(Body *from, Body *body, int slot, int effect, int mass, int32 force);
	bool pulledCage(Body *from, Body *body, int slot, int effect, int mass, int32 force);
	bool pulledPistol(Body *from, Body *body, int slot, int effect, int mass, int32 force);
	static bool heavier(const Body *from, const Body *body, int32 force);
	static bool easesOff(Body *body, int effect);

	Rules _rules;
	const Kinds *_kinds;
	Common::Array<Part> _parts;
	Common::Array<Body *> _bodies;      ///< everything there is, to be let go of
	Common::Array<Rope *> _ropes;
	Common::Array<Tipping> _tipping;    ///< the hardest hit first
	Common::Array<uint16> _pendingSounds;
	Body *_fixed;
	Body *_loose;
	int _originX, _originY;             ///< where the ropes are drawn from
	uint _steps;
	bool _won;
};

} // End of namespace Tim

#endif
