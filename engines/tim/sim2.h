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

#ifndef TIM_SIM2_H
#define TIM_SIM2_H

#include "common/array.h"
#include "common/random.h"

#include "tim/body.h"
#include "tim/level.h"
#include "tim/maths.h"
#include "tim/sim.h"

namespace Tim {

class Animation;
class Renderer;

/**
 * A running machine of The Incredible Machine 2.
 *
 * It goes by the same rules as those before it, but every part has a say in
 * more of what happens to it, and what they look like and how they move comes
 * from the game's own files.
 */
class LaterSimulation {
public:
	LaterSimulation();
	~LaterSimulation();

	void build(Renderer &renderer, Kinds &kinds, const Level &level, const Common::Array<Part> &parts);

	/** Go on by one step. */
	void step();

	const Common::Array<Part> &parts() const { return _parts; }
	void ropeRuns(Common::Array<RopeRun> &runs) const;
	void lightRuns(Common::Array<LightRun> &runs) const;

	/** Whether everything that was asked for has been so for long enough. */
	bool won() const { return _won; }

	const Common::Array<uint16> &pendingSounds() const { return _pendingSounds; }
	void clearPendingSounds() { _pendingSounds.clear(); }

	/** Whether a part of the board is in the way of another, or the other way about. */
	bool isBlocked(uint part) const;

	/** Whether a point of the board is within the outline of a part, or -1 if it has none. */
	int isWithin(uint part, int x, int y) const;

	/** Turn a part that may be turned about to the next of the ways it can be. */
	void turnAbout(Part &part) const;

private:
	/** What a kind of part does. */
	struct Routines {
		/** Something has run into it: whether that is to bounce off. */
		bool (LaterSimulation::*hit)(Body *other);
		void (LaterSimulation::*work)(Body *body);
		void (LaterSimulation::*setUp)(Body *body);

		/** Whether it holds against a pull on its rope. */
		bool (LaterSimulation::*pulled)(Body *from, Body *body, int slot, int effect, int mass, int32 force);
	};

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
		kTrying = 0x8000
	};

	/** Something that has to be so for the machine to be done. */
	struct Goal {
		const Body *body;
		int from, to;   ///< the pictures it may show
		int count;      ///< how many like it have to be there, or 0 for just itself
		int x, y, width, height;
	};

	struct Tipping {
		Body *body;
		int32 force;
	};

	struct Meeting;

	void clear();
	Body *newBody(uint16 type);
	void initBody(Body *body, uint16 type) const;
	Body *spentBody(uint16 type);
	void add(Body *body, bool loose);
	void reset();
	void syncParts();
	const Body *bodyOf(uint part) const;
	void checkGoals();
	bool goalsHold(const Body *first, bool loose) const;
	int goalOf(const Body *body) const;
	void keepHistory();
	const Routines &routinesOf(uint16 type) const;
	void requestSound(uint16 id);

	/** Find the ropes and belts there are among the parts of the board. */
	void joinParts(const Common::Array<Body *> &bodies);
	void joinGears(Body *gear);
	bool turnGear(Body *gear, Body *other, bool meshed, bool stuck);
	void showGear(Body *gear, bool stuck);

	void workGear(Body *body);
	void setUpGear(Body *body);
	void workBall(Body *body);
	void setUpBall(Body *body);
	void setUpProgrammable(Body *body);
	void workProgrammable(Body *body);
	bool alwaysHit(Body *body) { return true; }
	void doNothing(Body *body) {}
	void setUpPlain(Body *body) { setOutline(body, 0); }
	bool gives(Body *from, Body *body, int slot, int effect, int mass, int32 force) { return false; }

	/** What there is to each kind of part, and what hits it, moves it and pulls at it. */
	bool hitTeeter(Body *other);
	bool hitBalloon(Body *other);
	bool hitConveyor(Body *other);
	bool hitMouseCage(Body *other);
	bool hitCat(Body *other);
	bool hitBowl(Body *other);
	bool hitBellows(Body *other);
	bool hitDynamite(Body *other);
	bool hitBullet(Body *other);
	bool hitOutlet(Body *other);
	bool hitDetonator(Body *other);
	bool hitFlashlight(Body *other);
	bool hitMonkey(Body *other);
	bool setsOff(Body *other);
	bool hitFlyer(Body *other);
	bool hitGlove(Body *other);
	bool hitScissors(Body *other);
	bool hitTrampoline(Body *other);
	bool hitVacuum(Body *other);
	bool hitNail(Body *other);
	bool hitMel(Body *other);
	bool hitBlimp(Body *other);
	bool hitPipe(Body *other);
	bool hitSuperBall(Body *other);
	bool hitAlligator(Body *other);
	bool hitBumper(Body *other);
	bool hitGear(Body *other);
	bool hitTitleBall(Body *other);
	bool hitBigRocket(Body *other);
	bool hitWeightSwitch(Body *other);
	bool hitBomb(Body *other);
	bool hitFlint(Body *other);
	bool hitAirship(Body *other);
	bool hitGeyser(Body *other);
	bool hitFunnel(Body *other);
	bool hitBoot(Body *other);
	bool hitStraightPipe(Body *other);
	bool hitCrossPipe(Body *other);
	bool hitBlimpAnimal(Body *other);
	bool hitCatapult(Body *other);
	bool hitCue(Body *other);
	bool hitHole(Body *other);
	bool hitTimer(Body *other);
	bool hitSpring(Body *other);

	void workTeeter(Body *body);
	void workBalloon(Body *body);
	void workConveyor(Body *body);
	void workMouseCage(Body *body);
	void workCat(Body *body);
	void workJack(Body *body);
	void workBowl(Body *body);
	void workBellows(Body *body);
	void workCannon(Body *body);
	void workDynamite(Body *body);
	void workBullet(Body *body);
	void workOutlet(Body *body);
	void workDetonator(Body *body);
	void workHook(Body *body);
	void workFan(Body *body);
	void workFlashlight(Body *body);
	void workGenerator(Body *body);
	void workPistol(Body *body);
	void workBulb(Body *body);
	void workMagnifier(Body *body);
	void workMonkey(Body *body);
	void workWanderer(Body *body);
	void workFlyer(Body *body);
	void workLamp(Body *body);
	void workGlove(Body *body);
	void workRocket(Body *body);
	void workScissors(Body *body);
	void workSolarPanel(Body *body);
	void workTrampoline(Body *body);
	void workWindmill(Body *body);
	void workExplosion(Body *body);
	void workMouse(Body *body);
	void workCannonball(Body *body);
	void workCandle(Body *body);
	void workMotor(Body *body);
	void workVacuum(Body *body);
	void workMel(Body *body);
	void workBlimp(Body *body);
	void workMelHouse(Body *body);
	void workSuperBall(Body *body);
	void workAlligator(Body *body);
	void workTeapot(Body *body);
	void workEightBall(Body *body);
	void workBumper(Body *body);
	void workTitleBall(Body *body);
	void workMouseHole(Body *body);
	void workCurtain(Body *body);
	void workLifter(Body *body);
	void workBigRocket(Body *body);
	void workMatchEnd(Body *body);
	void workWeightSwitch(Body *body);
	void workBomb(Body *body);
	void workMatch(Body *body);
	void workFlint(Body *body);
	void workAirship(Body *body);
	void workFirework(Body *body);
	void workGeyser(Body *body);
	void workFunnel(Body *body);
	void workBoot(Body *body);
	void workLift(Body *body);
	void workLaser(Body *body);
	void workMixer(Body *body);
	void workLaserPlug(Body *body);
	void workWhirl(Body *body);
	void workScale(Body *body);
	void workBlimpAnimal(Body *body);
	void workCue(Body *body);
	void workPlug(Body *body);
	void workSpring(Body *body);
	void workTorch(Body *body);
	void workDetector(Body *body);

	void setUpWall(Body *body);
	void setUpRamp(Body *body);
	void setUpTeeter(Body *body);
	void setUpBalloon(Body *body);
	void setUpConveyor(Body *body);
	void setUpMouseCage(Body *body);
	void setUpCage(Body *body);
	void setUpTurned(Body *body);
	void setUpJack(Body *body);
	void setUpBellows(Body *body);
	void setUpBucket(Body *body);
	void setUpCannon(Body *body);
	void setUpDynamite(Body *body);
	void setUpOutlet(Body *body);
	void setUpDetonator(Body *body);
	void setUpHook(Body *body);
	void setUpGenerator(Body *body);
	void setUpPistol(Body *body);
	void setUpBulb(Body *body);
	void setUpMonkey(Body *body);
	void setUpWanderer(Body *body);
	void setUpGlove(Body *body);
	void setUpRocket(Body *body);
	void setUpScissors(Body *body);
	void setUp(Body *body);
	void setUpSolarPanel(Body *body);
	void setUpWindmill(Body *body);
	void setUpBare(Body *body);
	void setUpCandle(Body *body);
	void setUpAsPictured(Body *body);
	void setUpMotor(Body *body);
	void setUpNail(Body *body);
	void setUpMel(Body *body);
	void setUpStopped(Body *body);
	void setUpBigRocket(Body *body);
	void setUpMatchEnd(Body *body);
	void setUpWeightSwitch(Body *body);
	void setUpMatch(Body *body);
	void setUpFlint(Body *body);
	void setUpAirship(Body *body);
	void setUpFirework(Body *body);
	void setUpFunnel(Body *body);
	void setUpBoot(Body *body);
	void setUpLift(Body *body);
	void setUpLaser(Body *body);
	void setUpMixer(Body *body);
	void setUpLaserPlug(Body *body);
	void setUpStraightPipe(Body *body);
	void setUpScale(Body *body);
	void setUpCue(Body *body);
	void setUpRoundWall(Body *body);
	void setUpHole(Body *body);
	void setUpPlug(Body *body);
	void setUpSpring(Body *body);
	void setUpTorch(Body *body);
	void setUpDetector(Body *body);

	bool pulledTeeter(Body *from, Body *body, int slot, int effect, int mass, int32 force);
	bool heldByWeight(Body *from, Body *body, int slot, int effect, int mass, int32 force);
	bool pulledCage(Body *from, Body *body, int slot, int effect, int mass, int32 force);
	bool pulledDetonator(Body *from, Body *body, int slot, int effect, int mass, int32 force);
	bool pulledPistol(Body *from, Body *body, int slot, int effect, int mass, int32 force);
	bool pulledBulb(Body *from, Body *body, int slot, int effect, int mass, int32 force);
	bool pulledMonkey(Body *from, Body *body, int slot, int effect, int mass, int32 force);
	bool pulledAirship(Body *from, Body *body, int slot, int effect, int mass, int32 force);
	bool pulledBoot(Body *from, Body *body, int slot, int effect, int mass, int32 force);
	bool pulledLift(Body *from, Body *body, int slot, int effect, int mass, int32 force);

	// What those have to do with each other.
	uint side(const Body *part, const Body *other) const;
	int below(int limit) { return _random.getRandomNumber(limit - 1); }
	int startOf(const Body *body, int sequence) const;
	int sequenceAt(const Body *body) const;
	int nthStart(const Body *body, int count, int from = 0) const;
	bool idles(const Body *body, int most = 200, int least = 0x28);
	void setSized(Body *body, uint shape) const;
	void setBox(Body *body, int left, int top, int right, int bottom) const;
	void findAngles(Body *body) const;
	void remove(Body *body) const { body->looks |= kBodyGone; }
	Body *create(uint16 type, int x, int y, bool loose);
	void explosionAt(int x, int y) { create(0x29, x, y, false); }
	bool isWhereItShows(const Body *body) const;
	void findNear(Body *body, int which, int left, int right, int up, int down) const;
	void findIn(Body *body, int which, int left, int right, int top, int bottom) const;
	void burnIn(Body *body, int left, int right, int top, int bottom);
	void tripIn(Body *body, bool rising, int left, int right, int top, int bottom);
	void trip(Body *body, bool rising, const Common::Rect &box);
	bool blocked(const Body *body) const;
	static bool outlinesCross(const Body *a, const Body *b);
	static bool holds(const Body *a, const Body *b);
	static bool heavier(const Body *from, const Body *body, int32 force);
	static bool easesOff(Body *body, int effect);
	static int pushOn(const Body *body, int most, int least);
	static void launch(Body *body, int angle, int speed);
	void stun(Body *body) const;
	static void blowOut(Body *body);
	void passPower(Body *body) const;
	static int plugsIn(const Body *body);
	static bool jammed(const Body *body);
	void handRope(Body *from, Body *to) const;
	void letGo(Body *body);
	void strikeFace(Body *body);
	void startMouse(Body *cage) const;
	void breakBowl(Body *bowl) const;
	void blowDynamite(Body *body);
	void blowBlimp(Body *body);
	void blowBomb(Body *body);
	void blowBigRocket(Body *body);
	void blowAnimal(Body *body);
	void splitWall(Body *wall, const Body *blast);
	void cutRopes(Body *scissors, const Line &blades);
	uint nailFacing(const Body *nail) const;
	uint group(const Body *body, int second, int third) const;
	bool givesLight(const Body *body) const;
	bool pulledThrough(const Body *from, Body *body, bool trying, int mass, int32 force);
	void tugRope(Body *body, bool down, int32 force);
	void swat(Body *body, int push);
	void throwOff(Body *thrower, Body *body);
	int beamAngle(const Body *cue) const { return cue->picture / 7; }

	// Pipes.
	int pipeEnds(const Body *pipe, int way, Common::Point &in, Common::Point &out) const;
	Body *nextPipe(const Body *pipe, int &way, Common::Point &out) const;
	int funnelWay(const Body *funnel) const;
	bool enterPipe(Body *body, Body *pipe, int way);
	void comeOut(const Body *pipe, Body *body, int way, const Common::Point &out, bool shot, bool bent);

	// Beams of light.
	void planBeam(Body *body, int way);
	void shine(Body *body);
	bool lightUp(Body *laser, Body *target, int side);
	static bool beamMeets(const Body *body, const Common::Point &from, Common::Point &to, int &side);

	/** Work out the size of a body and where it shows. */
	void place(Body *body) const;
	void setPlace(Body *body, int x, int y) const;
	void setOutline(Body *body, uint shape) const;

	Body *first(int which) const;
	Body *after(const Body *body, int which) const;

	/** Whether something rides in a bucket. */
	static bool rides(const Body *bucket, const Body *body);
	static bool passesThrough(uint16 type, uint16 other);

	int pullOn(const Body *body) const;
	int bounceOf(const Body *body) const;
	int frictionOf(const Body *body) const;
	void limitSpeed(Body *body) const;
	void fall(Body *body) const;
	void advance(Body *body) const;
	void move(Body *body);
	void work(Body *body);

	/** Whether a part works out what it does after it has moved, as what rolls does. */
	bool rollsAfterwards(const Body *body) const;
	bool findContact(Body *body);
	bool meetSides(Meeting &meeting);
	bool meetCorners(Meeting &meeting);
	int contactSlope(const Body *body) const;
	void react(Body *body);
	void rest(Body *body) const;
	void bounce(Body *body) const;
	void knock(Body *body);
	static int angleBetween(const Body *a, const Body *b);

	void findRiders(Body *bucket) const;
	void loadBucket(Body *bucket) const;
	void carryRiders(Body *bucket) const;

	/** How long the end of a rope is, as it was some steps ago. */
	int notedRun(const Rope *rope, int end, int ago = 0) const;
	int ropeRun(const Rope *rope, int end, int &dx, int &dy) const;
	void noteEnds(Rope *rope) const;
	void tieLengths(Rope *rope) const;
	int ropeEffect(const Rope *rope, int end, bool down) const;
	bool pullRope(Body *body);
	void slipOffPulley(Rope *rope, int end, int &missing) const;
	bool queueTipping(Body *teeter, Body *by);

	Renderer *_renderer;
	const Kinds *_kinds;
	Common::Array<Part> _parts;
	Common::Array<Body *> _bodies;
	Common::Array<Rope *> _ropes;
	Common::Array<Tipping> _tipping;
	Common::Array<uint16> _pendingSounds;
	Body *_fixed;
	Body *_loose;
	int _airPressure;
	int _gravity;
	uint _steps;
	uint _goalSteps;
	bool _won;
	Common::Array<Goal> _goals;
	uint _goalHold;
	Common::RandomSource _random;

	/** How long it is until those that fidget do so. */
	int _idle[kKindCount];
};

} // End of namespace Tim

#endif
