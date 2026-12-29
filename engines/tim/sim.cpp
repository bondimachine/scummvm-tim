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

#include "common/debug.h"
#include "common/scummsys.h"
#include "common/textconsole.h"
#include "common/util.h"
#include "graphics/surface.h"

#include "tim/detection.h"
#include "tim/gfx.h"
#include "tim/level.h"
#include "tim/sim.h"

namespace Tim {

/** Downward acceleration, in pixels per tick squared, at the usual gravity. */
static const float kBaseGravity = 0.12f;

/** The gravity value every ordinary puzzle uses. */
static const float kNormalGravity = 272.0f;

/** How much of its approach speed a ball keeps when it bounces. */
static const float kRestitution = 0.45f;

/** A trampoline gives back rather more than it takes. */
static const float kTrampolineRestitution = 1.05f;

/** How much a ball is slowed along a surface it scrapes against. */
static const float kSurfaceFriction = 0.88f;

/** Anything that is not a ball keeps its feet rather than rolling on. */
static const float kStandingFriction = 0.25f;

/** How far a beam of light has opened out by the time it lands. */
static const int kLightSpread = 7;

/** How hard a knock has to be before it is worth hearing. */
static const float kAudibleImpact = 2.5f;

/** Numbers of the sounds the machine plays, from the bank's own table. */
static const uint16 kSoundBounce[3] = {3, 4, 5};
static const uint16 kSoundTeeter = 18;
static const uint16 kSoundShears = 16;
static const uint16 kSoundSwitch = 17;
static const uint16 kSoundCannon = 6;
static const uint16 kSoundGunshot = 11;
static const uint16 kSoundExplode = 8;
static const uint16 kSoundRocket = 15;

/** How close the walls of a container have to be to count as holding a ball. */
/** How much of the length of a pair of scissors is handle. */
static const int kScissorsHandleShare = 60;

/** How far the tip of the second blade hangs past the box round the pair. */
static const int kScissorsTipOverhang = 4;

/**
 * How near a balloon has to come to something sharp to burst on it.
 *
 * Resting against a part touches it exactly, which does not count as an
 * overlap, and the teeth of a gear stand a little proud of the box drawn
 * round it.
 */
static const int kSharpTouch = 2;

/** How far below a see-saw something can be and still be bearing on it. */
static const int kTeeterBearing = 12;

/**
 * How hard the rising end of a see-saw throws what was riding on it.
 *
 * The push is the same however heavy the weight that came down on the other
 * end and however far it fell, which is how the game does it. What changes
 * the flight is what is being thrown: a light thing goes higher and further
 * than a heavy one off the same see-saw, so the push is shared out by size.
 * The reckoning is made against a cannonball, which is the middling one.
 */
/** How many ticks a part that moves on the spot holds each of its pictures. */
static const int kAnimationEvery = 4;

static const float kTeeterThrow = 3.8f;
static const float kTeeterThrowSpan = 11.0f;
static const float kTeeterThrowLeast = 1.5f;
static const float kTeeterThrowMost = 8.0f;

/** How much of the throw carries the load sideways rather than upwards. */
static const float kTeeterThrowAside = 0.3f;





static const int kContainerReach = 48;
static const int kFloorReach = 20;

static const uint16 kSoundPop = 14;

/** How hard something has to arrive to set a trigger off. */
static const float kTriggerSpeed = 1.5f;

/** How far the blast from a stick of dynamite reaches. */
static const int kBlastReach = 48;

/** How far a punch or a puff of air carries, and how hard it lands. */
static const int kShoveReach = 12;

/** How long something lying on Mort's cage takes to set him running. */
static const uint32 kMortWinding = 40;

/** How wide the button on the back of a boxing glove is. */
static const int kGloveButton = 12;

/** How far a fist is thrown out on the end of its arm. */
static const int kPunchReach = 48;

/** How far past its nozzle a puff of air from a bellows still carries. */
static const int kPuffReach = 96;
static const float kShoveSpeed = 6.0f;

static const uint16 kSoundGlass = 10;
static const uint16 kSoundMouse = 13;
static const uint16 kSoundBike = 2;

/** How hard a rocket climbs once it is lit. */
static const float kRocketThrust = 0.5f;
static const uint16 kSoundWhew = 19;

/** How hard a balloon pulls upwards, against the gravity of the puzzle. */
static const float kBalloonLift = 0.55f;

/** How fast a conveyor belt carries a ball, in pixels per tick. */
static const float kBeltSpeed = 3.8f;

/** How far above the playfield anything at all may go and still come back. */
static const float kHighest = 16000.0f;

/** Speed cap, kept below the ball radius so nothing tunnels through a wall. */
static const float kMaxSpeed = 12.0f;

/** How far a ball may be backed out of a surface in one go. */
static const int kMaxPushOut = 6;

/** Distance between the two posts of a hoop. */
static const int kHoopSpan = 64;

Simulation::Simulation() :
		_renderer(nullptr), _level(nullptr), _masksDirty(false), _lightDirty(true),
		_spin(0), _stillFor(0), _solid(nullptr), _belt(nullptr), _bouncy(nullptr), _width(0), _height(0),
		_gravity(kBaseGravity), _drag(1.0f), _won(false), _animTick(0) {
}

Simulation::~Simulation() {
	freeMasks();
}

void Simulation::freeMasks() {
	delete[] _solid;
	delete[] _belt;
	delete[] _bouncy;

	_solid = nullptr;
	_belt = nullptr;
	_bouncy = nullptr;
}

bool Simulation::solidAt(int x, int y) const {
	if (x < 0 || y < 0 || x >= _width || y >= _height)
		return false;

	return _solid[y * _width + x] != 0;
}

int8 Simulation::beltAt(int x, int y) const {
	if (x < 0 || y < 0 || x >= _width || y >= _height)
		return 0;

	return _belt[y * _width + x];
}

bool Simulation::bouncyAt(int x, int y) const {
	if (!_bouncy || x < 0 || y < 0 || x >= _width || y >= _height)
		return false;

	return _bouncy[y * _width + x] != 0;
}

/** Whether two gears are close enough to be meshing. */
static bool gearsMesh(const Part &a, const Part &b) {
	const int ax = a.x + a.width1 / 2;
	const int ay = a.y + a.height1 / 2;
	const int bx = b.x + b.width1 / 2;
	const int by = b.y + b.height1 / 2;

	const int dx = ax - bx;
	const int dy = ay - by;
	const int reach = a.width1 / 2 + b.width1 / 2;

	return dx * dx + dy * dy < reach * reach;
}

void Simulation::computeDrive(const Common::Array<Part> &parts, Common::Array<int8> &drive) const {
	drive.clear();
	drive.resize(parts.size());

	for (uint i = 0; i < parts.size(); i++)
		drive[i] = 0;

	// A windmill turns under its own steam, but Mort sits still in his cage
	// until something startles him into running. Which way round each goes is
	// set by flipping it.
	for (uint i = 0; i < parts.size(); i++) {
		if (parts[i].placement == kPlacementBin)
			continue;

		if (parts[i].type == kPartMouseCage && !hasFired(i))
			continue;

		if (parts[i].type == kPartMouseCage || parts[i].type == kPartWindmill)
			drive[i] = parts[i].flipHoriz() ? -1 : 1;
	}

	// Carry that along the belts, and from each gear to the ones it is
	// touching. Chains are short, so repeating until nothing changes is
	// simpler than walking the graph properly.
	bool changed = true;

	while (changed) {
		changed = false;

		for (uint i = 0; i < parts.size(); i++) {
			const Part &belt = parts[i];

			// Only a belt passes turning motion on. A rope pulls, which is
			// a different matter.
			if (!belt.drivesLink() || belt.linkA < 0 || belt.linkB < 0)
				continue;

			if ((uint)belt.linkA >= parts.size() || (uint)belt.linkB >= parts.size())
				continue;

			const int8 a = drive[belt.linkA];
			const int8 b = drive[belt.linkB];

			// A belt joining two wheels turns them the same way.
			if (a && !b) {
				drive[belt.linkB] = a;
				changed = true;
			} else if (b && !a) {
				drive[belt.linkA] = b;
				changed = true;
			}
		}

		for (uint i = 0; i < parts.size(); i++) {
			if (parts[i].type != kPartGear || parts[i].placement == kPlacementBin)
				continue;

			for (uint j = i + 1; j < parts.size(); j++) {
				if (parts[j].type != kPartGear || parts[j].placement == kPlacementBin)
					continue;

				if (!gearsMesh(parts[i], parts[j]))
					continue;

				// Teeth push the other way round.
				if (drive[i] && !drive[j]) {
					drive[j] = -drive[i];
					changed = true;
				} else if (drive[j] && !drive[i]) {
					drive[i] = -drive[j];
					changed = true;
				}
			}
		}
	}
}

void Simulation::build(Renderer &renderer, const Level &level, const Common::Array<Part> &parts,
					   int width, int height, const Goal &goal) {
	freeMasks();

	_spin = 0;
	_stillFor = 0;
	_powered.clear();
	_firedAt.clear();
	_beams.clear();
	_bodies.clear();
	_ropes.clear();
	_hoops.clear();
	_won = false;

	_renderer = &renderer;
	_level = &level;
	_parts = parts;
	_goal = goal;

	_width = width;
	_height = height;

	_gravity = kBaseGravity * (level.gravity() / kNormalGravity);

	// Thin air lets a ball keep its speed; the usual pressure bleeds a little
	// off every tick.
	_drag = 1.0f - level.airPressure() * 0.00004f;

	renderer.setOrigin(level.originX(), level.originY());

	rebuildMasks();

	// Two hoop posts stand a fixed distance apart with the right one
	// mirrored, and a ball scores by dropping through the gap between them.
	for (uint i = 0; i < parts.size(); i++) {
		const Part &left = parts[i];

		if (!left.isHoopHalf() || left.flipHoriz())
			continue;

		for (uint j = 0; j < parts.size(); j++) {
			const Part &right = parts[j];

			if (!right.isHoopHalf() || !right.flipHoriz())
				continue;

			if (right.y != left.y || right.x != left.x + kHoopSpan)
				continue;

			_hoops.push_back(Common::Rect(left.x + left.width1 + level.originX(),
										  left.y + level.originY(),
										  right.x + level.originX(),
										  right.y + right.height1 + level.originY()));
		}
	}

	// Every part the simulation moves becomes a body, starting at rest where
	// the board puts it.
	for (uint i = 0; i < _parts.size(); i++) {
		const Part &part = _parts[i];

		if (!part.isMovable() || part.placement == kPlacementBin)
			continue;

		Body body;

		body.part = i;
		body.type = part.type;
		body.appearance = part.appearance;
		body.x = part.x + level.originX() + part.width1 / 2.0f;
		body.y = part.y + level.originY() + part.height1 / 2.0f;

		if (part.type == kPartRocket) {
			body.kind = kBodyRocket;
			body.halfW = MAX(part.width1 / 2 - 1, 1);
			body.halfH = MAX(part.height1 / 2 - 1, 1);
		} else if (part.isBall()) {
			body.kind = kBodyBall;
			// The artwork does not quite fill its box, and starting a ball a
			// pixel clear of what it rests on keeps it from being shoved out
			// on the first tick.
			body.radius = MAX(part.width1 / 2 - 1, 1);
		} else {
			body.kind = (part.type == kPartBalloon) ? kBodyFloating : kBodyHanging;
			body.halfW = MAX(part.width1 / 2 - 1, 1);
			body.halfH = MAX(part.height1 / 2 - 1, 1);
		}

		body.startY = body.y;

		_bodies.push_back(body);
	}

	// Ropes hold whatever they were tied at the length of.
	for (uint i = 0; i < _parts.size(); i++) {
		const Part &part = _parts[i];

		if (!part.isLink() || part.drivesLink() || part.placement == kPlacementBin)
			continue;

		if (part.linkA < 0 || part.linkB < 0)
			continue;

		if ((uint)part.linkA >= _parts.size() || (uint)part.linkB >= _parts.size())
			continue;

		Rope rope;

		rope.part = i;

		followRope(_parts, part, rope.path);

		if (rope.path.size() < 2)
			continue;

		// The length it was tied at is the whole path, pulleys and all.
		rope.restLength = 0.0f;

		for (uint k = 0; k + 1 < rope.path.size(); k++) {
			float ax, ay, bx, by;

			ropeEnd(rope.path[k], ax, ay);
			ropeEnd(rope.path[k + 1], bx, by);

			rope.restLength += sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
		}

		_ropes.push_back(rope);
	}

	_firedAt.resize(_parts.size());

	for (uint i = 0; i < _parts.size(); i++)
		_firedAt[i] = 0;

	debugC(1, kDebugLevel, "Simulation: %d moving part(s), %d rope(s), %d hoop(s), gravity %.3f",
		   (int)_bodies.size(), (int)_ropes.size(), (int)_hoops.size(), _gravity);
}

void Simulation::rebuildMasks() {
	if (!_renderer || !_level)
		return;

	delete[] _solid;
	delete[] _belt;
	delete[] _bouncy;

	_solid = new byte[_width * _height];
	_belt = new int8[_width * _height];
	_bouncy = new byte[_width * _height];

	memset(_belt, 0, _width * _height);
	memset(_bouncy, 0, _width * _height);

	// Going through the drawing code means anything that draws is something a
	// ball can hit, with no per part geometry to keep in step.
	Graphics::Surface scratch;

	scratch.create(_width, _height, Graphics::PixelFormat::createFormatCLUT8());

	const byte empty = 0xff;

	scratch.fillRect(Common::Rect(_width, _height), empty);
	_renderer->drawParts(scratch, _parts, kDrawScenery);

	for (int y = 0; y < _height; y++) {
		const byte *line = (const byte *)scratch.getBasePtr(0, y);

		for (int x = 0; x < _width; x++)
			_solid[y * _width + x] = (line[x] != empty) ? 1 : 0;
	}

	// The conveyor belts again on their own, this time recording which way
	// each one carries a ball. A conveyor that no motor is driving is just a
	// surface to roll on.
	Common::Array<int8> drive;

	computeDrive(_parts, drive);

	for (uint i = 0; i < _parts.size(); i++) {
		const Part &part = _parts[i];

		if (part.type != kPartConveyor || !drive[i])
			continue;

		scratch.fillRect(Common::Rect(_width, _height), empty);
		_renderer->drawPart(scratch, part);

		const int8 direction = part.flipHoriz() ? -drive[i] : drive[i];

		for (int y = 0; y < _height; y++) {
			const byte *line = (const byte *)scratch.getBasePtr(0, y);

			for (int x = 0; x < _width; x++) {
				if (line[x] != empty)
					_belt[y * _width + x] = direction;
			}
		}
	}

	// And the trampolines, so that landing on one can be told apart from
	// landing on anything else.
	for (uint i = 0; i < _parts.size(); i++) {
		const Part &part = _parts[i];

		if (part.type != kPartTrampoline || part.placement == kPlacementBin)
			continue;

		scratch.fillRect(Common::Rect(_width, _height), empty);
		_renderer->drawPart(scratch, part);

		for (int y = 0; y < _height; y++) {
			const byte *line = (const byte *)scratch.getBasePtr(0, y);

			for (int x = 0; x < _width; x++) {
				if (line[x] != empty)
					_bouncy[y * _width + x] = 1;
			}
		}
	}

	scratch.free();

	_masksDirty = false;
	_lightDirty = true;
}

/**
 * Which end of a see-saw is down, told apart from which of its pictures is
 * showing.
 *
 * Turning the plank about mirrors its artwork, so the picture that leans one
 * way unturned leans the other way turned. The two readings swap by the same
 * rule either way round, so one function does for both.
 */
static uint16 teeterSide(const Part &part, uint16 side) {
	if (!part.flipHoriz() || side == kTeeterLevel)
		return side;

	return (side == kTeeterLeftDown) ? kTeeterRightDown : kTeeterLeftDown;
}

void Simulation::updateAnimations() {
	// A part that is being turned steps through its pictures as it goes, so
	// Mort takes his strides, a gear comes round and the teeth of a conveyor
	// travel along it.
	if (++_animTick < kAnimationEvery)
		return;

	_animTick = 0;

	for (uint i = 0; i < _parts.size(); i++) {
		Part &part = _parts[i];

		if (part.placement == kPlacementBin)
			continue;

		// One that puts on a show when it goes off runs through its pictures
		// once and stays on the last of them.
		const uint16 once = oneShotFrames(part.type);

		if (once > 1) {
			if (hasFired(i) && part.animation + 1 < once)
				part.animation++;

			continue;
		}

		if (animationPhases(part.type) < 2)
			continue;

		const int8 turning = (i < _drive.size()) ? _drive[i] : 0;

		if (!turning)
			continue;

		// Which way round it goes with it, so a belt driven backwards runs
		// backwards.
		const uint16 phases = animationPhases(part.type);
		const bool back = (turning < 0) != part.flipHoriz();

		part.animation = (part.animation + (back ? phases - 1 : 1)) % phases;
	}
}

void Simulation::updateTeeters() {
	if (!_level)
		return;

	for (uint i = 0; i < _parts.size(); i++) {
		Part &part = _parts[i];

		if (part.type != kPartTeeter || part.placement == kPlacementBin)
			continue;

		const int left = part.x + _level->originX();
		const int top = part.y + _level->originY();
		const int middle = left + part.width1 / 2;

		int onLeft = 0;
		int onRight = 0;

		for (uint b = 0; b < _bodies.size(); b++) {
			const Body &body = _bodies[b];

			if (!body.active)
				continue;

			// Anything resting on the plank bears down on its end.
			if (body.x < left || body.x > left + part.width1)
				continue;

			// The plank swings through the whole of the part, so something
			// bearing on the end that is down sits near the bottom of it,
			// and something on the end that is up rides above the top.
			if (body.y + body.radius < top - 4
				|| body.y - body.radius > top + part.height1 + kTeeterBearing)
				continue;

			if (body.x < middle)
				onLeft++;
			else
				onRight++;
		}

		// A see-saw with nothing on it stays where it was left rather than
		// righting itself, which is how the puzzles set them up.
		if (!onLeft && !onRight)
			continue;

		const uint16 wantedSide = (onLeft > onRight) ? kTeeterLeftDown
								: (onRight > onLeft) ? kTeeterRightDown
								: kTeeterLevel;
		const uint16 wanted = teeterSide(part, wantedSide);

		if (wanted == part.appearance)
			continue;

		// The end that has just come up throws whatever was riding on it,
		// which is what a see-saw is for: drop something heavy on one end
		// and the other end sends its load flying.
		const uint16 wasSide = teeterSide(part, part.appearance);
		const bool leftRose = (wasSide == kTeeterLeftDown);
		const bool rightRose = (wasSide == kTeeterRightDown);

		if (leftRose || rightRose) {
			for (uint b = 0; b < _bodies.size(); b++) {
				Body &body = _bodies[b];

				if (!body.active || body.part == i)
					continue;

				// Only what is riding the end that is coming up.
				if (leftRose ? (body.x >= middle) : (body.x < middle))
					continue;

				if (body.x < left || body.x > left + part.width1)
					continue;

				const int spanY = (body.kind == kBodyBall) ? body.radius : body.halfH;

				if (body.y + spanY < top - 4
					|| body.y - spanY > top + part.height1 + kTeeterBearing)
					continue;

				// Thrown up and away from the middle, the way the plank
				// swings it. It is lifted clear of the plank first, or the
				// board that has just swung up under it would catch it again
				// and the throw would come to nothing.
				const int span = (body.kind == kBodyBall)
								 ? body.radius : MAX(body.halfW, body.halfH);
				const float thrown = CLIP(kTeeterThrow * kTeeterThrowSpan
										  / (float)MAX(span, 1),
										  kTeeterThrowLeast, kTeeterThrowMost);

				body.y = (float)(top - spanY - 1);
				body.vy = -thrown;
				body.vx += (leftRose ? -1.0f : 1.0f) * thrown * kTeeterThrowAside;

				debugC(1, kDebugLevel, "Simulation: see-saw %d threw body %d", i, b);
			}
		}

		part.appearance = wanted;
		_masksDirty = true;
		requestSound(kSoundTeeter);
	}
}

bool Simulation::overlaps(const Body &body, int cx, int cy) const {
	if (body.kind != kBodyBall) {
		// Anything that is not a ball collides as the box it occupies.
		for (int dy = -body.halfH; dy <= body.halfH; dy++) {
			for (int dx = -body.halfW; dx <= body.halfW; dx++) {
				if (solidAt(cx + dx, cy + dy))
					return true;
			}
		}

		return false;
	}

	const int r = body.radius;

	for (int dy = -r; dy <= r; dy++) {
		for (int dx = -r; dx <= r; dx++) {
			if (dx * dx + dy * dy > r * r)
				continue;

			if (solidAt(cx + dx, cy + dy))
				return true;
		}
	}

	return false;
}

int Simulation::bodyForPart(uint part) const {
	for (uint i = 0; i < _bodies.size(); i++) {
		if (_bodies[i].part == part)
			return (int)i;
	}

	return -1;
}

void Simulation::ropeEnd(uint part, float &x, float &y) const {
	if (part >= _parts.size()) {
		x = y = 0.0f;
		return;
	}

	const Part &p = _parts[part];
	const int body = bodyForPart(part);

	int ox = p.ropeAnchorX;
	int oy = p.ropeAnchorY;

	// Turning a part over moves the point the rope is tied to along with its
	// picture, so the renderer is asked where that has ended up.
	if (_renderer)
		_renderer->ropeAnchorOffset(p, ox, oy);

	if (body >= 0) {
		// A part that moves carries its tie point along with it.
		x = _bodies[body].x - p.width1 / 2.0f + ox;
		y = _bodies[body].y - p.height1 / 2.0f + oy;
		return;
	}

	x = (float)(p.x + _level->originX() + ox);
	y = (float)(p.y + _level->originY() + oy);
}

bool Simulation::ropeCrosses(const Rope &rope, const Common::Rect &box) const {
	// Walk each straight run of the rope a step at a time and see whether any
	// of it lies between the blades.
	for (uint i = 0; i + 1 < rope.path.size(); i++) {
		float ax, ay, bx, by;

		ropeEnd(rope.path[i], ax, ay);
		ropeEnd(rope.path[i + 1], bx, by);

		const float dx = bx - ax;
		const float dy = by - ay;
		const int steps = (int)(MAX(ABS(dx), ABS(dy))) + 1;

		for (int step = 0; step <= steps; step++) {
			const float t = (float)step / steps;

			if (box.contains((int)(ax + dx * t), (int)(ay + dy * t)))
				return true;
		}
	}

	return false;
}

/**
 * Where the lens of a magnifying glass sits.
 *
 * The glass is drawn as an oval on a stem, so the light goes through the
 * round part at the top rather than through the middle of the sprite.
 */
static void lensOf(const Common::Rect &box, float &x, float &y) {
	x = box.left + box.width() / 2.0f;
	y = box.top + box.width() / 2.0f;
}

/** The box a part occupies on screen. */
Common::Rect Simulation::partBox(const Part &part) const {
	return Common::Rect(part.x + _level->originX(), part.y + _level->originY(),
						part.x + _level->originX() + part.width1,
						part.y + _level->originY() + part.height1);
}

bool Simulation::lightReaches(float fromX, float fromY, const Common::Rect &target) const {
	// Step towards the middle of the target and see whether the scenery gets
	// in the way. Glass and candles never do.
	const float toX = target.left + target.width() / 2.0f;
	const float toY = target.top + target.height() / 2.0f;
	const float dx = toX - fromX;
	const float dy = toY - fromY;
	const int steps = (int)MAX(ABS(dx), ABS(dy));

	for (int i = 1; i < steps; i++) {
		const int x = (int)(fromX + dx * i / steps);
		const int y = (int)(fromY + dy * i / steps);

		if (target.contains(x, y))
			return true;

		if (!solidAt(x, y))
			continue;

		bool excused = false;

		for (uint k = 0; k < _parts.size() && !excused; k++) {
			const Part &part = _parts[k];

			if (part.placement == kPlacementBin)
				continue;

			if (part.type != kPartMagnifier && part.type != kPartCandle)
				continue;

			excused = partBox(part).contains(x, y);
		}

		if (!excused)
			return false;
	}

	return true;
}

void Simulation::updateLight() {
	_beams.clear();

	for (uint i = 0; i < _parts.size(); i++) {
		const Part &source = _parts[i];

		if (source.placement == kPlacementBin)
			continue;

		// A flashlight always shines. A bulb only does once it has been
		// switched on, which its appearance says.
		const bool shining = (source.type == kPartFlashlight)
						  || (source.type == kPartBulb && (source.appearance & 1));

		if (!shining)
			continue;

		float x = (float)(source.x + _level->originX()
						  + (source.flipHoriz() ? 0 : source.width1));
		float y = (float)(source.y + _level->originY() + source.height1 / 2);
		float dirX = source.flipHoriz() ? -1.0f : 1.0f;
		float dirY = 0.0f;

		Common::Array<uint> used;
		bool focused = false;

		// Follow the light, letting each glass it meets aim it onwards.
		for (int leg = 0; leg < 8; leg++) {
			const float fromX = x, fromY = y;
			int hitGlass = -1;

			// A lit bulb is drawn with a halo around it that is wider than
			// the part itself, so the whole sprite has to be excused.
			Common::Rect ownBox = partBox(source);

			if (_renderer) {
				const Graphics::Surface *sprite = _renderer->spriteForPart(source);

				if (sprite) {
					ownBox.right = MAX<int16>(ownBox.right,
											  source.x + _level->originX() + sprite->w);
					ownBox.bottom = MAX<int16>(ownBox.bottom,
											   source.y + _level->originY() + sprite->h);
				}
			}

			ownBox.grow(1);

			while (x > -8.0f && x < _width + 8.0f && y > -8.0f && y < _height + 8.0f) {
				// Light is not stopped by the lamp it comes out of.
				bool blocked = solidAt((int)x, (int)y) && !ownBox.contains((int)x, (int)y);

				for (uint k = 0; k < _parts.size(); k++) {
					const Part &part = _parts[k];

					if (part.placement == kPlacementBin)
						continue;

					if (part.type != kPartMagnifier && part.type != kPartCandle)
						continue;

					if (!partBox(part).contains((int)x, (int)y))
						continue;

					blocked = false;

					if (part.type == kPartCandle && focused) {
						if (_parts[k].appearance == 0) {
							_parts[k].appearance = 1;
							_lightDirty = true;
							requestSound(kSoundShears);
							debugC(1, kDebugLevel, "Simulation: candle %d lit", k);
						}

						// The light ends on what it has set burning.
						blocked = true;
					}

					if (part.type == kPartMagnifier) {
						bool already = false;

						for (uint u = 0; u < used.size(); u++)
							already |= (used[u] == k);

						if (!already)
							hitGlass = (int)k;
					}
				}

				if (blocked || hitGlass >= 0)
					break;

				x += dirX;
				y += dirY;
			}

			_beams.push_back(Beam((int)fromX, (int)fromY, (int)x, (int)y,
								  kLightSpread, focused));

			if (hitGlass < 0)
				break;

			used.push_back((uint)hitGlass);

			// Past a glass the light is brought to a point, and hot.
			focused = true;

			// The glass aims the light at whatever it could light: an unlit
			// candle for choice, otherwise the next glass along.
			const Common::Rect glass = partBox(_parts[hitGlass]);
			float gx, gy;

			lensOf(glass, gx, gy);

			int aim = -1;
			float best = 0.0f;

			for (int wantCandle = 1; wantCandle >= 0 && aim < 0; wantCandle--) {
				for (uint k = 0; k < _parts.size(); k++) {
					const Part &part = _parts[k];

					if (part.placement == kPlacementBin || (int)k == hitGlass)
						continue;

					if (wantCandle) {
						if (part.type != kPartCandle || part.appearance != 0)
							continue;
					} else {
						if (part.type != kPartMagnifier)
							continue;

						bool already = false;
						for (uint u = 0; u < used.size(); u++)
							already |= (used[u] == k);
						if (already)
							continue;
					}

					const Common::Rect box = partBox(part);
					float aimX = box.left + box.width() / 2.0f;
					float aimY = box.top + box.height() / 2.0f;

					if (part.type == kPartMagnifier)
						lensOf(box, aimX, aimY);

					const float tx = aimX - gx;
					const float ty = aimY - gy;

					// Only onwards, never back the way the light came.
					if (tx * dirX + ty * dirY <= 0.0f)
						continue;

					if (!lightReaches(gx, gy, box))
						continue;

					const float distance = tx * tx + ty * ty;

					if (aim < 0 || distance < best) {
						aim = (int)k;
						best = distance;
					}
				}
			}

			if (aim < 0)
				break;

			const Common::Rect box = partBox(_parts[aim]);
			float aimX = box.left + box.width() / 2.0f;
			float aimY = box.top + box.height() / 2.0f;

			if (_parts[aim].type == kPartMagnifier)
				lensOf(box, aimX, aimY);

			const float tx = aimX - gx;
			const float ty = aimY - gy;
			const float span = sqrt(tx * tx + ty * ty);

			if (span < 1.0f)
				break;

			x = gx;
			y = gy;
			dirX = tx / span;
			dirY = ty / span;
		}
	}
}

Common::Rect Simulation::scissorsHandles(const Part &part) const {
	Common::Rect box = partBox(part);
	const int width = part.width1 * kScissorsHandleShare / 100;

	// The handles are the near end of the artwork, which turning the pair
	// about puts at the other side.
	if (part.flipHoriz())
		box.left = box.right - width;
	else
		box.right = box.left + width;

	return box;
}

Common::Rect Simulation::scissorsBlades(const Part &part) const {
	Common::Rect box = partBox(part);
	const Common::Rect handles = scissorsHandles(part);

	// The tips reach a little past the box the part is measured by, and it
	// is the tips something is most likely to be touched by.
	if (part.flipHoriz()) {
		box.right = handles.left;
		box.left -= kScissorsTipOverhang;
	} else {
		box.left = handles.right;
		box.right += kScissorsTipOverhang;
	}

	return box;
}

void Simulation::updateScissors() {
	for (uint i = 0; i < _parts.size(); i++) {
		Part &part = _parts[i];

		if (part.type != kPartScissors || part.placement == kPlacementBin)
			continue;

		if (part.appearance == kScissorsShut)
			continue;

		const Common::Rect blades(part.x + _level->originX(), part.y + _level->originY(),
								  part.x + _level->originX() + part.width1,
								  part.y + _level->originY() + part.height1);

		// Something resting on them touches them exactly, which does not
		// count as an overlap, so give the reach a pixel either way.
		Common::Rect touching = blades;

		touching.grow(2);

		// Only a knock on the handles works them; something landing on the
		// blades is what they are meant to cut. Which end has been hit goes
		// by the middle of whatever hit them, as a ball is wider than the
		// pair is and would otherwise reach the handles whatever it came
		// down on.
		const Common::Rect handles = scissorsHandles(part);

		bool knocked = false;

		for (uint b = 0; b < _bodies.size() && !knocked; b++) {
			const Body &body = _bodies[b];

			if (!body.active)
				continue;

			const int spanX = (body.kind == kBodyBall) ? body.radius : body.halfW;
			const int spanY = (body.kind == kBodyBall) ? body.radius : body.halfH;
			const Common::Rect reach((int)body.x - spanX, (int)body.y - spanY,
									 (int)body.x + spanX, (int)body.y + spanY);

			// The boxes have to meet before it is worth asking which end of
			// the pair was hit.
			if (!touching.intersects(reach))
				continue;

			if ((int)body.x < handles.left || (int)body.x >= handles.right)
				continue;

			knocked = true;
		}

		if (!knocked)
			continue;

		part.appearance = kScissorsShut;
		_masksDirty = true;
		requestSound(kSoundShears);

		// Whatever was lying between the blades parts company.
		for (uint r = _ropes.size(); r > 0; r--) {
			const Rope &rope = _ropes[r - 1];

			if (!ropeCrosses(rope, blades))
				continue;

			debugC(1, kDebugLevel, "Simulation: scissors %d cut rope %d", i, rope.part);

			if (rope.part < _parts.size()) {
				_parts[rope.part].linkA = -1;
				_parts[rope.part].linkB = -1;
			}

			_ropes.remove_at(r - 1);
		}
	}
}

void Simulation::applyRopes() {
	// A rope can pull but never push, so it only acts once its path has been
	// drawn out longer than the length it was tied at. Only the ends move,
	// so letting one down draws the other up over the pulleys between them.
	// Solving the ropes a few times over settles a chain of them.
	for (int pass = 0; pass < 4; pass++) {
		for (uint i = 0; i < _ropes.size(); i++) {
			const Rope &rope = _ropes[i];

			if (rope.path.size() < 2)
				continue;

			float length = 0.0f;

			for (uint k = 0; k + 1 < rope.path.size(); k++) {
				float ax, ay, bx, by;

				ropeEnd(rope.path[k], ax, ay);
				ropeEnd(rope.path[k + 1], bx, by);

				length += sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
			}

			if (length <= rope.restLength)
				continue;

			const uint first = rope.path[0];
			const uint last = rope.path[rope.path.size() - 1];
			const int bodyA = bodyForPart(first);
			const int bodyB = bodyForPart(last);
			const int movable = (bodyA >= 0 ? 1 : 0) + (bodyB >= 0 ? 1 : 0);

			if (!movable)
				continue;

			const float slack = (length - rope.restLength) / movable;

			// Each loose end is drawn back towards whatever the rope next
			// touches, which is the pulley above it when there is one.
			if (bodyA >= 0)
				haulIn(_bodies[bodyA], first, rope.path[1], slack);

			if (bodyB >= 0)
				haulIn(_bodies[bodyB], last, rope.path[rope.path.size() - 2], slack);
		}
	}
}

void Simulation::haulIn(Body &body, uint from, uint towards, float distance) {
	float ax, ay, bx, by;

	ropeEnd(from, ax, ay);
	ropeEnd(towards, bx, by);

	const float dx = bx - ax;
	const float dy = by - ay;
	const float span = sqrt(dx * dx + dy * dy);

	if (span < 0.001f)
		return;

	const float nx = dx / span;
	const float ny = dy / span;

	body.x += nx * distance;
	body.y += ny * distance;

	// Take out whatever part of the speed was stretching the rope.
	const float along = body.vx * nx + body.vy * ny;

	if (along < 0.0f) {
		body.vx -= along * nx;
		body.vy -= along * ny;
	}
}

void Simulation::syncParts() {
	// Put each body back on the board so that the ropes, and anything else
	// that reads a part's position, follow what the simulation has done.
	for (uint i = 0; i < _bodies.size(); i++) {
		const Body &body = _bodies[i];

		if (body.part >= _parts.size())
			continue;

		Part &part = _parts[body.part];

		part.x = (int16)(body.x - part.width1 / 2.0f - _level->originX());
		part.y = (int16)(body.y - part.height1 / 2.0f - _level->originY());
	}
}

void Simulation::requestSound(uint16 id) {
	// One of each is plenty; a ball settling knocks many times a tick.
	for (uint i = 0; i < _pendingSounds.size(); i++) {
		if (_pendingSounds[i] == id)
			return;
	}

	_pendingSounds.push_back(id);
}

void Simulation::resolveContact(Body &body) {
	if (!overlaps(body, (int)body.x, (int)body.y))
		return;

	const int cx = (int)body.x;
	const int cy = (int)body.y;
	const bool round = (body.kind == kBodyBall);
	const int r = body.radius;
	const int spanX = round ? r : body.halfW;
	const int spanY = round ? r : body.halfH;

	// The direction to push is the average of the directions away from every
	// solid pixel the body has swallowed.
	float pushX = 0.0f, pushY = 0.0f;
	bool sprung = false;

	for (int dy = -spanY; dy <= spanY; dy++) {
		for (int dx = -spanX; dx <= spanX; dx++) {
			if (round && dx * dx + dy * dy > r * r)
				continue;

			if (!solidAt(cx + dx, cy + dy))
				continue;

			if (bouncyAt(cx + dx, cy + dy))
				sprung = true;

			pushX -= dx;
			pushY -= dy;
		}
	}

	float length = sqrt(pushX * pushX + pushY * pushY);

	if (length < 0.001f) {
		// Buried with no way out that is any better than another: go up.
		pushX = 0.0f;
		pushY = -1.0f;
		length = 1.0f;
	}

	const float nx = pushX / length;
	const float ny = pushY / length;

	// A body never moves more than about a pixel between checks, so it only
	// ever has to back out by a pixel or two.
	for (int step = 0; step < kMaxPushOut; step++) {
		body.x += nx;
		body.y += ny;

		if (!overlaps(body, (int)body.x, (int)body.y))
			break;
	}

	// Bounce, keeping part of the speed along the surface.
	const float approach = body.vx * nx + body.vy * ny;

	if (approach >= 0.0f)
		return;

	if (body.kind == kBodyBall && -approach > kAudibleImpact)
		requestSound(kSoundBounce[body.part % ARRAYSIZE(kSoundBounce)]);

	// A trampoline throws things back instead of soaking the knock up, and
	// does not scrub off the speed along its surface either. Anything that is
	// not a ball does not roll, so it holds its ground instead of creeping.
	const float bounce = sprung ? kTrampolineRestitution : kRestitution;
	const float friction = sprung ? 1.0f
						 : ((body.kind == kBodyBall) ? kSurfaceFriction : kStandingFriction);

	const float tangentX = body.vx - approach * nx;
	const float tangentY = body.vy - approach * ny;

	body.vx = tangentX * friction - approach * bounce * nx;
	body.vy = tangentY * friction - approach * bounce * ny;
}

void Simulation::applyBelts(Body &body) {
	// Look at the strip of floor the ball is standing on.
	const int cy = (int)body.y + body.radius;
	int direction = 0;

	for (int dx = -body.radius / 2; dx <= body.radius / 2 && !direction; dx++) {
		for (int dy = 0; dy <= 2; dy++) {
			const int8 belt = beltAt((int)body.x + dx, cy + dy);

			if (belt) {
				direction = belt;
				break;
			}
		}
	}

	if (!direction)
		return;

	const float target = kBeltSpeed * direction;

	// Ease towards the belt speed rather than snapping to it, so a ball
	// dropped onto a moving belt visibly picks up speed.
	body.vx += (target - body.vx) * 0.25f;
}

void Simulation::checkHoops(Body &body, float previousY) {
	for (uint i = 0; i < _hoops.size(); i++) {
		const Common::Rect &hoop = _hoops[i];

		if (body.x < hoop.left || body.x > hoop.right)
			continue;

		// Only a downward crossing of the top edge counts.
		if (previousY > hoop.top || body.y <= hoop.top)
			continue;

		debugC(1, kDebugLevel, "Simulation: part type %d dropped through a hoop", body.type);

		if (_goal.kind == kGoalBallThroughHoop && body.type == _goal.subject) {
			_won = true;
			requestSound(kSoundWhew);
		}
	}
}

void Simulation::tick() {
	// A teeter-totter that has just tipped changes what the balls can hit.
	_spin++;

	// What is turning what only changes when the board does, so it is worked
	// out once here and read by everything that needs it.
	computeDrive(_parts, _drive);

	updateAnimations();
	updateTeeters();
	updateScissors();
	updateBulbs();
	updatePower();
	updateTriggers();
	updateBalloons();

	// Light falls on parts that stay put, so it is only worth working out
	// again once something has changed rather than every tick.
	if (_lightDirty) {
		updateLight();
		_lightDirty = false;
	}

	if (_masksDirty)
		rebuildMasks();

	for (uint i = 0; i < _bodies.size(); i++) {
		Body &body = _bodies[i];

		if (!body.active)
			continue;

		if (body.kind == kBodyRocket) {
			// A rocket sits where it was put until it is lit, then climbs.
			if (!hasFired(body.part))
				continue;

			body.vy -= kRocketThrust;
		} else {
			// A balloon is lighter than the air and goes the other way.
			body.vy += (body.kind == kBodyFloating) ? -_gravity * kBalloonLift : _gravity;
		}
		body.vx *= _drag;
		body.vy *= _drag;

		if (body.kind == kBodyBall)
			applyBelts(body);

		// Cap the speed before working out how finely to step, so that a
		// ball flung out of a bad contact cannot ask for a huge step count.
		float speed = sqrt(body.vx * body.vx + body.vy * body.vy);

		if (!(speed < kMaxSpeed)) {
			// Also catches a speed that has gone to NaN.
			const float scale = (speed > 0.001f) ? (kMaxSpeed / speed) : 0.0f;

			body.vx *= scale;
			body.vy *= scale;
			speed = kMaxSpeed;
		}

		// Move a pixel at a time so a fast ball cannot skip over a wall.
		const int steps = CLIP<int>((int)(speed + 0.5f), 1, (int)kMaxSpeed + 1);

		for (int step = 0; step < steps; step++) {
			const float previousY = body.y;

			body.x += body.vx / steps;
			body.y += body.vy / steps;

			resolveContact(body);
			checkHoops(body, previousY);
			checkBuckets(body, previousY);
		}

		// Anything that has left the playfield is gone for good.
		if (body.x < -32 || body.x > _width + 32 || body.y > _height + 32) {
			body.active = false;
			body.fellOut = body.y > _height;
		}

		// What is thrown out over the top comes back down, so it is left to.
		// A loose balloon or a rocket only goes on climbing, and is gone once
		// it is a whole playfield up. The far limit is for anything else that
		// never turns round, before its place stops fitting on the board.
		const bool climbs = (body.kind == kBodyFloating || body.kind == kBodyRocket);

		if ((climbs && body.vy < 0.0f && body.y < -_height) || body.y < -kHighest)
			body.active = false;
	}

	applyRopes();
	syncParts();

	// Once nothing is moving any more the machine has finished, which is what
	// the puzzles asking for nothing to happen are waiting on.
	float fastest = 0.0f;

	for (uint i = 0; i < _bodies.size(); i++) {
		if (!_bodies[i].active)
			continue;

		const float speed = _bodies[i].vx * _bodies[i].vx + _bodies[i].vy * _bodies[i].vy;

		fastest = MAX(fastest, speed);
	}

	if (fastest < 0.09f)
		_stillFor++;
	else
		_stillFor = 0;

	checkGoal();
}

void Simulation::checkBuckets(Body &body, float previousY) {
	if (body.kind != kBodyBall)
		return;

	// Bodies do not yet knock into one another, so a ball would drop clean
	// through a bucket. Catching it crossing the rim on the way down is
	// enough to say it went in.
	for (uint i = 0; i < _bodies.size(); i++) {
		Body &bucket = _bodies[i];

		if (bucket.type != kPartBucket || !bucket.active)
			continue;

		const float rim = bucket.y - bucket.halfH;

		if (body.x < bucket.x - bucket.halfW || body.x > bucket.x + bucket.halfW)
			continue;

		if (previousY > rim || body.y <= rim)
			continue;

		if (!bucket.loaded) {
			bucket.loaded = true;
			debugC(1, kDebugLevel, "Simulation: part type %d dropped into a bucket", body.type);
		}

		if (!_won && _goal.kind == kGoalBallInBucket && body.type == _goal.subject) {
			_won = true;
			requestSound(kSoundWhew);
		}

		return;
	}
}

bool Simulation::lightFallsOn(const Common::Rect &box) const {
	for (uint i = 0; i < _beams.size(); i++) {
		const Beam &beam = _beams[i];

		// Only light brought to a point by a glass will set anything off.
		if (!beam.focused)
			continue;

		const float dx = (float)(beam.x2 - beam.x1);
		const float dy = (float)(beam.y2 - beam.y1);
		const int steps = (int)MAX(ABS(dx), ABS(dy)) + 1;

		for (int step = 0; step <= steps; step++) {
			const float t = (float)step / steps;

			if (box.contains((int)(beam.x1 + dx * t), (int)(beam.y1 + dy * t)))
				return true;
		}
	}

	return false;
}

Common::Rect Simulation::gloveButton(const Part &part) const {
	Common::Rect box = partBox(part);

	// The fist points left on a glove that has not been turned about, so the
	// button that works it is the other end, on the right.
	if (part.flipHoriz())
		box.right = box.left + kGloveButton;
	else
		box.left = box.right - kGloveButton;

	return box;
}

void Simulation::shove(uint index) {
	const Part &part = _parts[index];
	// A punch, a puff of air or a jack springing up all push whatever is
	// close in front of them. A jack goes up; the others go the way they
	// face, except that a fist is drawn pointing the other way from the
	// rest, so it throws its punch away from its button.
	float away = part.flipHoriz() ? -1.0f : 1.0f;

	if (part.type == kPartBoxingGlove)
		away = -away;

	const bool upwards = (part.type == kPartJackInTheBox);

	Common::Rect reach = partBox(part);

	// A jack only reaches as far as it can stretch, but a puff of air
	// carries well past the nozzle and a fist is thrown out on the end of
	// its arm, so those two reach out in front rather than being a box drawn
	// round the part.
	const int forward = (part.type == kPartBellows) ? kPuffReach
					  : (part.type == kPartBoxingGlove) ? kPunchReach : 0;

	if (forward) {
		if (away < 0.0f)
			reach.left -= forward;
		else
			reach.right += forward;
	}

	reach.grow(kShoveReach);

	for (uint b = 0; b < _bodies.size(); b++) {
		Body &body = _bodies[b];

		if (!body.active || body.part == index)
			continue;

		const int spanX = (body.kind == kBodyBall) ? body.radius : body.halfW;
		const int spanY = (body.kind == kBodyBall) ? body.radius : body.halfH;

		if (!reach.intersects(Common::Rect((int)body.x - spanX, (int)body.y - spanY,
										   (int)body.x + spanX, (int)body.y + spanY)))
			continue;

		if (upwards)
			body.vy -= kShoveSpeed;
		else
			body.vx += away * kShoveSpeed;
	}
}

void Simulation::updateBalloons() {
	// A balloon bursts on anything sharp or spinning: a turning gear, the
	// blades of a pair of scissors, or something that has just gone off.
	for (uint b = 0; b < _bodies.size(); b++) {
		Body &balloon = _bodies[b];

		if (balloon.type != kPartBalloon || !balloon.active || balloon.popped)
			continue;

		const Common::Rect skin((int)balloon.x - balloon.halfW, (int)balloon.y - balloon.halfH,
								(int)balloon.x + balloon.halfW, (int)balloon.y + balloon.halfH);

		for (uint i = 0; i < _parts.size(); i++) {
			const Part &part = _parts[i];

			if (part.placement == kPlacementBin)
				continue;

			bool sharp = (part.type == kPartGear && _drive[i])
					  || (isTriggerType(part.type) && hasFired(i));

			Common::Rect edge = partBox(part);

			// The blades of a pair of scissors are sharp whether the pair is
			// open or shut. The handles never are, so a balloon working them
			// shuts the scissors and comes away whole. It has to be properly
			// against the blades to burst, or one at the handles would go on
			// the pixel of blade beside it.
			if (part.type == kPartScissors) {
				sharp = true;
				edge = scissorsBlades(part);

				// Touching them anywhere at all is enough, as a balloon
				// blown on to the tips meets them with its edge and no
				// more. What saves it is being at the finger holes, where
				// it works the pair and comes away whole; one there laps a
				// few pixels on to the blades beside it, which is not a cut.
				const Common::Rect holes = scissorsHandles(part);

				if ((int)balloon.x >= holes.left && (int)balloon.x < holes.right)
					continue;
			}

			if (!sharp)
				continue;

			edge.grow(kSharpTouch);

			// The boxes have to meet before it is worth looking closer.
			if (!edge.intersects(skin))
				continue;

			// A cog is round, so the corners of the box drawn round it are
			// empty air. Going by that box alone burst a balloon that had not
			// come near the teeth, and on the third puzzle it went before the
			// machine had carried it anywhere near them.
			if (part.type == kPartGear) {
				const int acrossX = (edge.left + edge.right) / 2 - (int)balloon.x;
				const int acrossY = (edge.top + edge.bottom) / 2 - (int)balloon.y;
				const int teeth = MIN(edge.width(), edge.height()) / 2;
				const int span = teeth + MIN(balloon.halfW, balloon.halfH);

				if (acrossX * acrossX + acrossY * acrossY > span * span)
					continue;
			}

			balloon.popped = true;
			balloon.active = false;
			requestSound(kSoundPop);
			debugC(1, kDebugLevel, "Simulation: a balloon burst on part %d", i);
			break;
		}
	}
}

bool Simulation::isBoxedIn(const Body &body) const {
	// Something that has come to rest with something underneath it and walls
	// rising on either side has landed in a container rather than merely on
	// the floor.
	if (body.vx * body.vx + body.vy * body.vy > 0.25f)
		return false;

	const int spanX = (body.kind == kBodyBall) ? body.radius : body.halfW;
	const int spanY = (body.kind == kBodyBall) ? body.radius : body.halfH;
	const int cx = (int)body.x;
	const int cy = (int)body.y;

	bool below = false;

	for (int step = 1; step <= kFloorReach; step++)
		below |= solidAt(cx, cy + spanY + step);

	if (!below)
		return false;

	// A container is wider than what sits in it, so the walls are looked for
	// some way out. What tells a wall from the floor it is standing on is
	// that the wall is there at more than one height, so both the height it
	// has settled at and a way further up have to run into something.
	const int heights[2] = {cy, cy - spanY};

	for (int side = -1; side <= 1; side += 2) {
		for (uint h = 0; h < ARRAYSIZE(heights); h++) {
			bool found = false;

			for (int step = 1; step <= kContainerReach && !found; step++)
				found = solidAt(cx + side * (spanX + step), heights[h]);

			if (!found)
				return false;
		}
	}

	return true;
}

void Simulation::updateTriggers() {
	for (uint i = 0; i < _parts.size(); i++) {
		Part &part = _parts[i];

		if (!isTriggerType(part.type) || part.placement == kPlacementBin)
			continue;

		if (_firedAt[i])
			continue;

		Common::Rect box = partBox(part);
		Common::Rect knock = box;

		knock.grow(2);

		bool set = false;

		// A boxing glove is worked by the button on the back of it rather
		// than by being run into anywhere, and leaning on a button is enough
		// to press it.
		const bool byButton = (part.type == kPartBoxingGlove);
		Common::Rect button;

		if (byButton) {
			button = gloveButton(part);
			button.grow(2);
		}

		// Something running into it. Resting against one is not enough, or
		// a puzzle whose parts are stacked would go off before it started.
		for (uint b = 0; b < _bodies.size() && !set; b++) {
			const Body &body = _bodies[b];

			if (!body.active || body.part == i)
				continue;

			const int spanX = (body.kind == kBodyBall) ? body.radius : body.halfW;
			const int spanY = (body.kind == kBodyBall) ? body.radius : body.halfH;
			const Common::Rect reach((int)body.x - spanX, (int)body.y - spanY,
									 (int)body.x + spanX, (int)body.y + spanY);

			if (byButton) {
				set = button.intersects(reach);
				continue;
			}

			if (body.vx * body.vx + body.vy * body.vy < kTriggerSpeed * kTriggerSpeed) {
				// Something has to arrive against a trigger to work it, or a
				// puzzle whose parts are stacked would go off before it
				// started. Mort is the exception: anything that moves, on
				// touching his cage, sets him running a moment later,
				// whatever it weighs and whether it arrived or was lying
				// there all along. The third puzzle rests a cannonball on
				// him. A wall the cage stands against is no body at all and
				// so does not count.
				if (part.type != kPartMouseCage || _spin < kMortWinding)
					continue;
			}

			set = knock.intersects(reach);
		}

		// A flame or a beam of light on the fuse.
		if (!set)
			set = lightFallsOn(box);

		// A rope tied to it and hauled on, which is how a trigger is pulled.
		for (uint r = 0; r < _ropes.size() && !set; r++) {
			const Rope &rope = _ropes[r];

			if (rope.path.size() < 2)
				continue;

			const uint ends[2] = {rope.path[0], rope.path[rope.path.size() - 1]};

			for (uint e = 0; e < 2 && !set; e++) {
				if (ends[e] != i)
					continue;

				const int body = bodyForPart(ends[1 - e]);

				set = (body >= 0) && (_bodies[body].loaded
					  || _bodies[body].y > _bodies[body].startY + 8.0f);
			}
		}

		// And a blast next door sets off the next stick along.
		for (uint k = 0; k < _parts.size() && !set; k++) {
			if (k == i || _parts[k].type != kPartDynamite || !_firedAt[k])
				continue;

			Common::Rect blast = partBox(_parts[k]);

			blast.grow(kBlastReach);
			set = blast.intersects(box);
		}

		if (!set)
			continue;

		_firedAt[i] = _spin ? _spin : 1;

		switch (part.type) {
		case kPartCannon:
			requestSound(kSoundCannon);
			break;

		case kPartDynamite:
			requestSound(kSoundExplode);
			break;

		case kPartPistol:
			requestSound(kSoundGunshot);
			break;

		case kPartFishbowl:
			requestSound(kSoundGlass);
			break;

		case kPartMouseCage:
			// He may be the one turning a conveyor, so which way the belts
			// carry has to be worked out again.
			_masksDirty = true;
			requestSound(kSoundMouse);
			break;

		case kPartMonkey:
			requestSound(kSoundBike);
			break;

		case kPartPlunger:
			// The plunger fires whatever it is wired to.
			requestSound(kSoundSwitch);

			for (uint k = 0; k < _parts.size(); k++) {
				if (_parts[k].type != kPartDynamite || _parts[k].placement == kPlacementBin)
					continue;

				if (_parts[k].plugA == (int16)i || _parts[k].plugB == (int16)i
					|| part.plugA == (int16)k || part.plugB == (int16)k)
					_firedAt[k] = _spin ? _spin : 1;
			}
			break;

		case kPartJackInTheBox:
		case kPartBoxingGlove:
		case kPartBellows:
			// These shove whatever is in front of them.
			shove(i);
			requestSound(kSoundSwitch);
			break;

		default:
			requestSound(kSoundRocket);
			break;
		}

		// Show it going off, and let the light be worked out again since a
		// flame is something that can set other things alight.
		part.appearance = 1;
		_lightDirty = true;

		debugC(1, kDebugLevel, "Simulation: part %d (type %d) went off", i, part.type);
	}
}

void Simulation::updatePower() {
	_powered.clear();
	_powered.resize(_parts.size());

	for (uint i = 0; i < _parts.size(); i++)
		_powered[i] = false;

	const Common::Array<int8> &drive = _drive;

	// Two things make electricity: a generator with something turning it,
	// and a wall switch that has been flipped on.
	for (uint i = 0; i < _parts.size(); i++) {
		const Part &part = _parts[i];

		if (part.placement == kPlacementBin)
			continue;

		if (part.type == kPartGenerator && drive[i])
			_powered[i] = true;

		if (part.type == kPartOutlet && part.flipHoriz())
			_powered[i] = true;
	}

	// Current runs along the leads from socket to socket.
	bool changed = true;

	while (changed) {
		changed = false;

		for (uint i = 0; i < _parts.size(); i++) {
			const Part &part = _parts[i];

			if (part.placement == kPlacementBin)
				continue;

			const int16 ends[2] = {part.plugA, part.plugB};

			for (uint e = 0; e < 2; e++) {
				const int16 other = ends[e];

				if (other < 0 || (uint)other >= _parts.size())
					continue;

				if (_powered[i] == _powered[other])
					continue;

				_powered[i] = true;
				_powered[other] = true;
				changed = true;
			}
		}
	}

	// A device standing against a live socket is plugged into it.
	for (uint i = 0; i < _parts.size(); i++) {
		const Part &part = _parts[i];

		if (part.type != kPartOutlet || part.placement == kPlacementBin || !_powered[i])
			continue;

		Common::Rect reach = partBox(part);

		reach.grow(8);

		for (uint k = 0; k < _parts.size(); k++) {
			if (_parts[k].type != kPartFan || _parts[k].placement == kPlacementBin)
				continue;

			if (reach.intersects(partBox(_parts[k])))
				_powered[k] = true;
		}
	}

	// A fan with power turns, which its appearance shows.
	for (uint i = 0; i < _parts.size(); i++) {
		Part &part = _parts[i];

		if (part.type != kPartFan || part.placement == kPlacementBin)
			continue;

		const uint16 wanted = _powered[i] ? (uint16)(1 + (_spin / 4) % 4) : 0;

		if (wanted != part.appearance)
			part.appearance = wanted;
	}
}

void Simulation::updateBulbs() {
	// A bulb is not wired to anything: it has a pull chain, and a bucket is
	// hung on the chain so that dropping something in tugs it on.
	for (uint i = 0; i < _ropes.size(); i++) {
		const Rope &rope = _ropes[i];

		if (rope.path.size() < 2)
			continue;

		const uint ends[2] = {rope.path[0], rope.path[rope.path.size() - 1]};

		for (uint e = 0; e < 2; e++) {
			const uint bulb = ends[e];
			const uint other = ends[1 - e];

			if (bulb >= _parts.size() || _parts[bulb].type != kPartBulb)
				continue;

			if (_parts[bulb].appearance & 1)
				continue;

			const int body = bodyForPart(other);

			if (body < 0 || !_bodies[body].loaded)
				continue;

			_parts[bulb].appearance |= 1;
			_lightDirty = true;
			requestSound(kSoundSwitch);
			debugC(1, kDebugLevel, "Simulation: bulb %d pulled on", bulb);
		}
	}
}

void Simulation::checkGoal() {
	if (_won)
		return;

	if (_goal.kind == kGoalBallOffBottom) {
		// Every one of them has to go, not just the first: one puzzle wants
		// all of its mice off the bottom.
		bool any = false;

		for (uint i = 0; i < _bodies.size(); i++) {
			const Body &body = _bodies[i];

			if (body.type != _goal.subject)
				continue;

			any = true;

			if (body.active || !body.fellOut)
				return;
		}

		if (any) {
			_won = true;
			requestSound(kSoundWhew);
		}

		return;
	}

	if (_goal.kind == kGoalAllFired) {
		bool any = false;

		for (uint i = 0; i < _parts.size(); i++) {
			if (_parts[i].type != _goal.subject || _parts[i].placement == kPlacementBin)
				continue;

			any = true;

			if (!hasFired(i))
				return;
		}

		if (any) {
			_won = true;
			requestSound(kSoundWhew);
		}

		return;
	}

	if (_goal.kind == kGoalBalloonsPopped || _goal.kind == kGoalNonePopped) {
		bool any = false;
		bool allGone = true;

		for (uint i = 0; i < _bodies.size(); i++) {
			if (_bodies[i].type != kPartBalloon)
				continue;

			any = true;

			if (!_bodies[i].popped)
				allGone = false;
			else if (_goal.kind == kGoalNonePopped)
				return; // one has burst, so the puzzle is lost rather than won
		}

		if (!any)
			return;

		// Keeping them all whole is only settled once nothing is moving.
		if (_goal.kind == kGoalNonePopped ? hasSettled() : allGone) {
			_won = true;
			requestSound(kSoundWhew);
		}

		return;
	}

	if (_goal.kind == kGoalContained) {
		bool any = false;

		for (uint i = 0; i < _bodies.size(); i++) {
			const Body &body = _bodies[i];

			if (body.type != _goal.subject)
				continue;

			any = true;

			if (!body.active || !isBoxedIn(body))
				return;
		}

		if (any) {
			_won = true;
			requestSound(kSoundWhew);
		}

		return;
	}

	if (_goal.kind == kGoalBulbsLit) {
		bool any = false;

		for (uint i = 0; i < _parts.size(); i++) {
			if (_parts[i].type != kPartBulb || _parts[i].placement == kPlacementBin)
				continue;

			any = true;

			if (!(_parts[i].appearance & 1))
				return;
		}

		if (any) {
			_won = true;
			requestSound(kSoundWhew);
		}

		return;
	}

	if (_goal.kind == kGoalCreatureCaged) {
		// The cage comes down over the animal, so the animal ends up inside
		// the space the cage takes up.
		for (uint i = 0; i < _bodies.size(); i++) {
			const Body &cage = _bodies[i];

			if (cage.type != kPartBirdcage || !cage.active)
				continue;

			const Common::Rect inside((int)cage.x - cage.halfW, (int)cage.y - cage.halfH,
									  (int)cage.x + cage.halfW, (int)cage.y + cage.halfH);

			for (uint k = 0; k < _bodies.size(); k++) {
				const Body &animal = _bodies[k];

				if (animal.type != _goal.subject || !animal.active)
					continue;

				if (!inside.contains((int)animal.x, (int)animal.y))
					continue;

				_won = true;
				requestSound(kSoundWhew);
				return;
			}
		}

		return;
	}

	if (_goal.kind == kGoalGearsTurning) {
		const Common::Array<int8> &drive = _drive;
		bool any = false;

		for (uint i = 0; i < _parts.size(); i++) {
			if (_parts[i].type != kPartGear || _parts[i].placement == kPlacementBin)
				continue;

			any = true;

			if (!drive[i])
				return;
		}

		if (any) {
			_won = true;
			requestSound(kSoundWhew);
		}

		return;
	}

	if (_goal.kind == kGoalFansOn) {
		bool any = false;

		for (uint i = 0; i < _parts.size(); i++) {
			if (_parts[i].type != kPartFan || _parts[i].placement == kPlacementBin)
				continue;

			any = true;

			if (!isPowered(i))
				return;
		}

		if (any) {
			_won = true;
			requestSound(kSoundWhew);
		}

		return;
	}

	if (_goal.kind == kGoalCandlesLit) {
		bool any = false;

		for (uint i = 0; i < _parts.size(); i++) {
			if (_parts[i].type != kPartCandle || _parts[i].placement == kPlacementBin)
				continue;

			any = true;

			if (_parts[i].appearance == 0)
				return;
		}

		if (any) {
			_won = true;
			requestSound(kSoundWhew);
		}

		return;
	}

	if (_goal.kind != kGoalBucketsLowered)
		return;

	// Every bucket has to end up well below where it was hanging. One that
	// has left the playfield altogether has certainly come down.
	const float kLowered = 24.0f;
	bool any = false;

	for (uint i = 0; i < _bodies.size(); i++) {
		const Body &body = _bodies[i];

		if (body.type != kPartBucket)
			continue;

		any = true;

		if (body.active && body.y < body.startY + kLowered)
			return;
	}

	if (!any)
		return;

	_won = true;
	requestSound(kSoundWhew);
}

} // End of namespace Tim
