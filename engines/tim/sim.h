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

#include "tim/physics.h"

namespace Tim {

class Renderer;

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

/** Puzzle 78 as it is in the demo, where nothing lures the cat away. */
static const uint kMiceOfDemo = 178;

/** Puzzle 88 with a fishbowl to look after, which only the later demo has. */
static const uint kMelAndBobOfDemo = 188;

/**
 * A running machine of The Incredible Machine, or of The Even More Incredible
 * Machine, which goes thirty or so steps a second.
 */
class Simulation : public Physics {
public:
	Simulation();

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

	/** Advance one frame, which is half a step of the machine. */
	void tick();

	/** Where light is falling, for drawing. */
	const Common::Array<Beam> &beams() const { return _beams; }

private:
	bool isEvenMore() const { return _rules == kRulesEvenMore; }

	void clear();

	// Building the machine, in sim.cpp.
	Body *newBody(uint16 type);
	/**
	 * Whether something goes before another as heavy in the lists. That is
	 * from the bottom right up in The Even More Incredible Machine; in the
	 * first game it only hung on which was there first.
	 */
	bool goesAhead(const Body *body, const Body *other) const;
	void addFixed(Body *body);

	/** Where a part goes among the ones that stand still, in the later release. */
	uint placeAmong(const Common::Array<uint> &standing, uint index) const;
	void addLoose(Body *body);
	void addPart(Body *body);
	void joinRopes(const Common::Array<Body *> &bodies);
	void joinGears();
	void syncParts();
	void noteMoves();
	/** Bring where the ropes on a part are tied up to date with its picture. */
	void tie(Body *body) const;

	void buildOutline(Body *body) const;
	void boxOutline(Body *body, int right, int bottom) const;
	static void setAngles(Body *body, uint count);
	void setAcross(Body *body, int x) const;
	void setDown(Body *body, int y) const;

	/** Look for fuses in a box. */
	void lookForFuses(Body *from, int left, int right, int top, int bottom);
	/** Or for things lying across a line, measured from its corner. */
	void lookAlong(Body *from, const int line[4]);

	void place(Body *body) const override;
	void work(Body *body) override;
	void react(Body *body) override;
	bool pulled(Body *from, Body *body, int slot, int effect, int mass, int32 force) override;
	bool passesThrough(uint16 type, uint16 other) const override;
	void beginStep() override;
	void endStep() override;
	bool isElastic(const Body *body) const override { return body->type == kPartEightBall; }
	void stray(Body *body) const override;
	void land(const Body *body) override;
	int middleOf(const Body *body) const override;
	void standsAt(const Body *body, int &middle, int &foot) const override;
	int roomAcross(const Body *body) const override;

	/** Let a part answer being hit; false if that is all there is to it. */
	bool answerHit(Body *mover);

	// How the parts work, in sim.cpp.
	void workTeeter(Body *body);
	void tipTeeter(Body *body);
	void workBalloon(Body *body);
	void workConveyor(Body *body);
	void workMouseCage(Body *body);
	void workCat(Body *body);
	void workJack(Body *body);
	void workGear(Body *body);
	void workFishbowl(Body *body);
	void workBellows(Body *body);
	void workCannon(Body *body);
	void workDynamite(Body *body);
	void workBullet(Body *body);
	void workPlunger(Body *body);
	void workFan(Body *body);
	void workFlashlight(Body *body);
	void workGenerator(Body *body);
	void workPistol(Body *body);
	void workBulb(Body *body);
	void workMagnifier(Body *body);
	void workMonkey(Body *body);
	void workGlove(Body *body);
	void workRocket(Body *body);
	void workScissors(Body *body);
	void workSolarPanel(Body *body);
	void workTrampoline(Body *body);
	void workWindmill(Body *body);
	void workExplosion(Body *body);
	void workMouse(Body *body);
	void workCandle(Body *body);
	void workMotor(Body *body);
	void workVacuum(Body *body);
	void workMel(Body *body);
	void workMelHouse(Body *body);
	void workAlligator(Body *body);
	void workTeapot(Body *body);
	void workBumper(Body *body);

	/** Something has gone up the hose of a vacuum cleaner. */
	void swallow(Body *body);
	/** Mel has run into something, or it into him. */
	void landMel(Body *mel, const Body *other, int angle);
	/** @return whether what hit it should go on to bounce off it */
	bool hitAlligator(Body *mover, Body *alligator);

	bool hitTeeter(Body *mover, Body *teeter);
	bool hitGear(Body *mover, Body *gear);
	bool hitOutlet(Body *mover, Body *outlet);
	bool hitTrampoline(Body *mover, Body *trampoline);

	void power(Body *body);
	void turnBelt(Body *body, int run);
	bool geared(const Body *body) const;
	void startCage(Body *cage);
	void startMonkey(Body *monkey);
	void breakBowl(Body *bowl);
	void explode(Body *dynamite);
	Body *addExplosion(int x, int y);
	void cutWall(Body *wall, const Body *explosion);
	void scareCat(Body *cat);
	void singe(Body *from, int left, int right, int top, int bottom);
	void blow(Body *from, int strength);
	void tripUnder(Body *teeter, bool down, int across);
	void punchAbove(Body *body, int middle);
	bool roomFor(const Body *body);
	bool turnGears(Body *from, Body *body, bool same, bool jammed);
	void moveGears(Body *body, bool jammed);
	void cutRopes(Body *scissors);
	void shoot(Body *from, uint16 type, int x, int y, int backX, int backY, int vy);
	void flipSwitch(Body *outlet);

	/** What becomes of two loose things that run into each other. */
	void knock(Body *body);
	static int angleBetween(const Body *a, const Body *b);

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
	Kinds _ownKinds;
	bool _betweenSteps;
	int _goalCount;                       ///< for goals that have to last
	Common::Array<bool> _hasRun;
	uint _puzzle;
	bool _leftOver;                       ///< whether there are pistols still in the bin

	Common::Array<Beam> _beams;
};

} // End of namespace Tim

#endif
