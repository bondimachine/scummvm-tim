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
	float startY; ///< where it began, for goals that ask how far it has come
	int radius;   ///< for a ball
	int halfW;    ///< for a box
	int halfH;
	bool active;  ///< cleared once it leaves the playfield
	bool fellOut; ///< and it went out by the bottom rather than the side
	bool loaded;  ///< a bucket that has had something dropped into it
	bool popped;  ///< a balloon that has burst

	Body() : part(0), kind(kBodyBall), type(0), appearance(0), x(0), y(0),
			 vx(0), vy(0), startY(0), radius(0), halfW(0), halfH(0),
			 active(true), fellOut(false), loaded(false), popped(false) {}
};

/**
 * A run of light, spreading out from where it starts to where it stops.
 *
 * The game draws light as a wedge rather than a line, narrow at the lamp or
 * lens it comes from and wider where it lands, so the spread is how far it
 * has opened out by the far end.
 */
struct Beam {
	int x1, y1, x2, y2;
	int spread;

	/**
	 * Whether the light has been through a glass.
	 *
	 * Plain light is not hot enough to set anything alight; it has to be
	 * brought to a point by a magnifying glass first.
	 */
	bool focused;

	Beam() : x1(0), y1(0), x2(0), y2(0), spread(0), focused(false) {}
	Beam(int a, int b, int c, int d, int s, bool f) :
			x1(a), y1(b), x2(c), y2(d), spread(s), focused(f) {}
};

/** A rope tying two parts together, which can pull but never push. */
struct Rope {
	uint part;                 ///< the rope's own entry on the board
	Common::Array<uint> path;  ///< from one end, over any pulleys, to the other
	float restLength;          ///< the whole path, as it was tied

	Rope() : part(0), restLength(0.0f) {}
};

/**
 * The machine running.
 *
 * The original game's physics lives in its own overlay and has not been
 * reverse engineered, so this is an approximation rather than a port: balls
 * fall, bounce and roll against whatever the scenery draws, conveyor belts
 * carry them along, and a ball dropping through a hoop scores.
 *
 * Collision is tested against a bitmap of the scenery rather than against
 * per part shapes, which is what lets sloped parts such as inclines and pipe
 * elbows work without describing their geometry anywhere.
 */
class Simulation {
public:
	Simulation();
	~Simulation();

	/**
	 * Take a snapshot of the board and put every ball back at its start.
	 *
	 * @param renderer  used to rasterise the scenery into the collision masks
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
	 * A mouse cage is the only thing that turns under its own power. Every
	 * belt passes that motion on to the part at its other end, so a conveyor
	 * only runs once a chain of belts joins it to a cage. The result is one
	 * entry per part: 1 or -1 for the direction it turns, 0 for stopped.
	 */
	void computeDrive(const Common::Array<Part> &parts, Common::Array<int8> &drive) const;

private:
	void freeMasks();

	/** Rasterise the scenery into the collision and belt masks. */
	void rebuildMasks();

	/** Tip each teeter-totter towards whichever side is carrying more. */
	void updateAnimations();
	void updateTeeters();

	/** Trace the light from every bulb and flashlight, lighting what it finds. */
	void updateLight();

	/** The box a part occupies on screen. */
	Common::Rect partBox(const Part &part) const;

	/** Whether light could get from a point to a target unobstructed. */
	bool lightReaches(float fromX, float fromY, const Common::Rect &target) const;

	/** Snip any rope lying in a pair of scissors that has been set off. */
	void updateScissors();
	Common::Rect gloveButton(const Part &part) const;
	Common::Rect scissorsHandles(const Part &part) const;
	Common::Rect scissorsBlades(const Part &part) const;

	/** Whether a rope's path runs through the given box. */
	bool ropeCrosses(const Rope &rope, const Common::Rect &box) const;

	/** Hold every rope to the length it was tied at. */
	void applyRopes();

	/** Draw one end of a rope back towards whatever the rope next touches. */
	void haulIn(Body &body, uint from, uint towards, float distance);

	/** Where a part's rope is tied on, following it if the part moves. */
	void ropeEnd(uint part, float &x, float &y) const;

	/** The body standing for a part, or -1 if the part does not move. */
	int bodyForPart(uint part) const;

	/** Write each body's position back so the board matches what is drawn. */
	void syncParts();

	bool solidAt(int x, int y) const;
	int8 beltAt(int x, int y) const;

	/** Whether the scenery at this point throws things back. */
	bool bouncyAt(int x, int y) const;

	/** Whether a ball centred at (cx, cy) is inside any scenery. */
	bool overlaps(const Body &body, int cx, int cy) const;

	/** Push a ball out of whatever it is overlapping and bounce it. */
	void resolveContact(Body &body);

	/** Speed up a ball resting on a conveyor belt. */
	void applyBelts(Body &body);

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

	/** Whether a body has come to rest boxed in on both sides and below. */

	/** Whether focused light is falling anywhere on the given box. */
	bool lightFallsOn(const Common::Rect &box) const;

	Renderer *_renderer;
	const Level *_level;

	/** The board, with the changes the running machine has made to it. */
	Common::Array<Part> _parts;

	/** Set when a part has moved and the masks no longer match the board. */
	int _animTick;
	bool _masksDirty;

	/** Set when something that casts or catches light has changed. */
	bool _lightDirty;

	byte *_solid;
	int8 *_belt;
	byte *_bouncy;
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
	Common::Array<Rope> _ropes;
	Common::Array<Common::Rect> _hoops;

	Goal _goal;
	float _gravity;
	float _drag;
	bool _won;
};

} // End of namespace Tim

#endif
