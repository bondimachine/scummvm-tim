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

/** How far a beam of light has opened out by the time it lands. */
static const int kLightSpread = 7;

/** How near a glass a light or a fuse has to be, and how near it focuses. */
static const int kGlassReach = 32;
static const int kGlassFocus = 48;

/** How far down a glass the middle of the lens is. */
static const int kGlassMiddle = 8;

/** How long a fuse can be heated before it catches. */
static const int kCatchesFire = 20;

/** Numbers of the sounds the machine plays, from the bank's own table. */
static const uint16 kSoundShears = 16;
static const uint16 kSoundSwitch = 17;
static const uint16 kSoundCannon = 6;
static const uint16 kSoundGunshot = 11;
static const uint16 kSoundExplode = 8;
static const uint16 kSoundRocket = 15;

/** The picture a pistol comes to rest on once it has fired. */
static const uint16 kPistolSpent = 6;

/** The size of a bullet. */
static const int kBulletWidth = 12;
static const int kBulletHeight = 7;

/** Where the blades of a pair of scissors close, and across how much. */
static const int kScissorsCutX = 22;
static const int kScissorsCutY = 15;
static const int kScissorsCutWidth = 17;
static const int kScissorsCutTurned = 16;

/**
 * How near a balloon has to come to something sharp to burst on it.
 *
 * Resting against a part touches it exactly, which does not count as an
 * overlap, and the teeth of a gear stand a little proud of the box drawn
 * round it.
 */
static const int kSharpTouch = 2;

/** How many ticks a part that moves on the spot holds each of its pictures. */
static const int kAnimationEvery = 4;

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

static const float kShoveSpeed = 6.0f;

static const uint16 kSoundGlass = 10;
static const uint16 kSoundMouse = 13;
static const uint16 kSoundBike = 2;

static const uint16 kSoundWhew = 19;

/** How far above the playfield anything at all may go and still come back. */
static const float kHighest = 16000.0f;

/** Distance between the two posts of a hoop. */
static const int kHoopSpan = 64;

Simulation::Simulation() :
		_renderer(nullptr), _level(nullptr), _masksDirty(false),
		_spin(0), _stillFor(0), _solid(nullptr), _width(0), _height(0),
		_won(false), _startled(false), _animTick(0) {
}

Simulation::~Simulation() {
	freeMasks();
}

void Simulation::freeMasks() {
	delete[] _solid;

	_solid = nullptr;
}

bool Simulation::solidAt(int x, int y) const {
	if (x < 0 || y < 0 || x >= _width || y >= _height)
		return false;

	return _solid[y * _width + x] != 0;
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

	// A windmill turns while it is being blown on, and Mort sits still in his
	// cage until something startles him into running. Which way round each
	// goes is set by flipping it.
	for (uint i = 0; i < parts.size(); i++) {
		if (parts[i].placement == kPlacementBin)
			continue;

		if (parts[i].type == kPartMouseCage && !hasFired(i))
			continue;

		if (parts[i].type == kPartWindmill && (i >= _blown.size() || !_blown[i]))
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
	_aimed.clear();
	_heated.clear();
	_bodies.clear();
	_ropes.clear();
	_hoops.clear();
	_won = false;
	_startled = false;

	_renderer = &renderer;
	_level = &level;
	_parts = parts;
	_goal = goal;

	_width = width;
	_height = height;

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


		_bodies.push_back(body);
	}

	// Every pistol holds a bullet, out of sight until it is fired.
	for (uint i = 0, count = _parts.size(); i < count; i++) {
		if (_parts[i].type != kPartPistol || _parts[i].placement == kPlacementBin)
			continue;

		Part part;
		Body body;

		part.type = body.type = kPartBullet;
		part.appearance = body.appearance = 0;
		part.flags1 = part.flags2 = part.flags3 = 0;
		part.width1 = part.width2 = kBulletWidth;
		part.height1 = part.height2 = kBulletHeight;
		part.x = part.y = 0;
		part.placement = kPlacementBin;

		body.part = _parts.size();
		body.kind = kBodyHanging;
		body.halfW = kBulletWidth / 2;
		body.halfH = kBulletHeight / 2;
		body.active = false;

		_parts.push_back(part);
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
		rope.slots[0] = part.ropeSlotA;
		rope.slots[1] = part.ropeSlotB;

		followRope(_parts, part, rope.path);

		if (rope.path.size() < 2)
			continue;

		_ropes.push_back(rope);
	}

	_firedAt.resize(_parts.size());

	for (uint i = 0; i < _parts.size(); i++)
		_firedAt[i] = 0;

	setUpPhysics();

	debugC(1, kDebugLevel, "Simulation: %d moving part(s), %d rope(s), %d hoop(s)",
		   (int)_bodies.size(), (int)_ropes.size(), (int)_hoops.size());
}

void Simulation::rebuildMasks() {
	if (!_renderer || !_level)
		return;

	delete[] _solid;

	_solid = new byte[_width * _height];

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

	scratch.free();

	_masksDirty = false;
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

int Simulation::bodyForPart(uint part) const {
	for (uint i = 0; i < _bodies.size(); i++) {
		if (_bodies[i].part == part)
			return (int)i;
	}

	return -1;
}

bool Simulation::ropeCrosses(const Rope &rope, int left, int right, int y) const {
	for (uint i = 0; i + 1 < rope.path.size(); i++) {
		const uint from = rope.path[i];
		const uint to = rope.path[i + 1];
		int ax, ay, bx, by;

		// It leaves a pulley on the side it is going to.
		ropePixel(rope, i, i ? _parts[from].ropeSide(to) : rope.slots[0], ax, ay);
		ropePixel(rope, i + 1, (i + 2 < rope.path.size()) ? _parts[to].ropeSide(from) : rope.slots[1],
				  bx, by);

		if (MIN(ay, by) > y || MAX(ay, by) < y)
			continue;

		if (ay == by) {
			if (MIN(ax, bx) <= right && MAX(ax, bx) >= left)
				return true;

			continue;
		}

		const int x = ax + (bx - ax) * (y - ay) / (by - ay);

		if (x >= left && x <= right)
			return true;
	}

	return false;
}

/** The box a part occupies on screen. */
Common::Rect Simulation::partBox(const Part &part) const {
	return Common::Rect(part.x + _level->originX(), part.y + _level->originY(),
						part.x + _level->originX() + part.width1,
						part.y + _level->originY() + part.height1);
}

/** Where the wick or the fuse of a part is, if it has one to light. */
static bool fuseOf(const Part &part, int &x, int &y) {
	switch (part.type) {
	case kPartCandle:
		x = 15;
		y = 2;
		break;

	case kPartCannon:
		x = part.flipHoriz() ? 62 : 1;
		y = 3;
		break;

	case kPartDynamite:
		x = part.flipHoriz() ? 1 : 45;
		y = 15;
		break;

	case kPartRocket:
		x = 11;
		y = 60;
		break;

	default:
		return false;
	}

	x += part.x;
	y += part.y;
	return true;
}

/**
 * How far to one side of a glass a part is, below nought to the left of it.
 *
 * @return whether it is level with the glass and near enough to matter
 */
static bool besideGlass(const Part &glass, const Part &part, int &away) {
	if (part.y + part.height1 < glass.y || part.y > glass.y + glass.height1)
		return false;

	const int left = part.x + part.width1 - glass.x;
	const int right = part.x - (glass.x + glass.width1);

	if (left < -kGlassReach || right > kGlassReach)
		return false;

	away = (ABS(right) < ABS(left)) ? MAX(right, 1) : MIN(left, -1);
	return true;
}

void Simulation::updateLight() {
	_beams.clear();
	_aimed.resize(_parts.size(), -1);
	_heated.resize(_parts.size(), 0);

	for (uint i = 0; i < _parts.size(); i++) {
		const Part &glass = _parts[i];

		if (glass.type != kPartMagnifier || glass.placement == kPlacementBin)
			continue;

		const bool turned = glass.flipHoriz();
		const int edge = glass.x + (turned ? 0 : glass.width1);
		const int middle = glass.y + kGlassMiddle;
		bool lit = false, kept = false;
		int target = -1, nearest = 0;

		for (uint k = 0; k < _parts.size(); k++) {
			const Part &part = _parts[k];
			int away, x, y;

			if (k == i || part.placement == kPlacementBin || !besideGlass(glass, part, away))
				continue;

			const int body = bodyForPart(k);

			if (body >= 0 && !_bodies[body].active)
				continue;

			// Ahead is the way the glass throws the light.
			const bool ahead = turned ? (away < 0) : (away > 0);

			if (part.appearance && (part.type == kPartFlashlight || part.type == kPartBulb
									|| part.type == kPartCandle)) {
				if (!ahead && (part.type != kPartFlashlight || part.flipHoriz() == turned))
					lit = true;

				continue;
			}

			if (!ahead || kept || hasFired(k) || !fuseOf(part, x, y))
				continue;

			const int across = ABS(edge - x);

			if (across >= kGlassFocus || ABS(middle - y) > across)
				continue;

			// It stays on what it was already heating.
			kept = _aimed[i] == (int)k;

			if (kept || target < 0 || ABS(away) < nearest) {
				target = (int)k;
				nearest = ABS(away);
			}
		}

		_aimed[i] = lit ? target : -1;

		if (_aimed[i] < 0)
			continue;

		int x, y;

		fuseOf(_parts[target], x, y);
		_heated[target]++;
		_beams.push_back(Beam(x + _level->originX(), y + _level->originY(),
							  edge + _level->originX(), middle + _level->originY(), kLightSpread));
	}

	for (uint i = 0; i < _parts.size(); i++) {
		int x, y;

		if (_parts[i].placement == kPlacementBin || hasFired(i) || !fuseOf(_parts[i], x, y))
			continue;

		// A candle flame lights what is held in it straight away.
		for (uint k = 0; k < _parts.size(); k++) {
			const Part &candle = _parts[k];

			if (k != i && candle.type == kPartCandle && candle.appearance
				&& candle.placement != kPlacementBin
				&& x >= candle.x + 9 && x <= candle.x + 18
				&& y >= candle.y - 10 && y <= candle.y + 5)
				_heated[i] = kCatchesFire + 1;
		}

		if (_parts[i].type == kPartCandle && !_parts[i].appearance && _heated[i] > kCatchesFire) {
			_parts[i].appearance = 1;
			_heated[i] = 0;
			requestSound(kSoundShears);
			debugC(1, kDebugLevel, "Simulation: candle %d lit", i);
		}
	}
}

void Simulation::loseRope(uint index) {
	const uint part = _ropes[index].part;

	if (part < _parts.size()) {
		_parts[part].linkA = -1;
		_parts[part].linkB = -1;
	}

	_ropes.remove_at(index);
}

void Simulation::updateScissors() {
	for (uint i = 0; i < _parts.size(); i++) {
		Part &part = _parts[i];

		if (part.type != kPartScissors || part.placement == kPlacementBin)
			continue;

		if (part.appearance == kScissorsShut)
			continue;

		// Only a knock on the handles works them, which is told by the side
		// it came in on.
		if (_struck[i] <= 0.0f)
			continue;

		const int left = part.x + _level->originX() + (part.flipHoriz() ? 0 : kScissorsCutX);
		const int right = left + (part.flipHoriz() ? kScissorsCutTurned : kScissorsCutWidth);
		const int y = part.y + _level->originY() + kScissorsCutY;

		part.appearance = kScissorsShut;
		_masksDirty = true;
		requestSound(kSoundShears);

		// Whatever was lying between the blades parts company.
		for (uint r = _ropes.size(); r > 0; r--) {
			const Rope &rope = _ropes[r - 1];

			if (!ropeCrosses(rope, left, right, y))
				continue;

			debugC(1, kDebugLevel, "Simulation: scissors %d cut rope %d", i, rope.part);

			loseRope(r - 1);
		}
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
	_spin++;

	// What is turning what only changes when the board does, so it is worked
	// out once here and read by everything that needs it.
	computeDrive(_parts, _drive);

	updateAnimations();
	updateScissors();
	updateBulbs();
	updatePower();
	updateTriggers();
	updateBalloons();

	if (_masksDirty)
		rebuildMasks();

	// The machine is worked out half as often as it is drawn, which is as
	// often as the original game does it.
	if (_spin & 1) {
		moveBodies();
		updateLight();
	}

	for (uint i = 0; i < _bodies.size(); i++) {
		Body &body = _bodies[i];

		if (!body.active)
			continue;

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

	// Crossing the rim on the way down is enough to say it went in.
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
	// A punch or a jack springing up pushes whatever is close in front of it.
	// A jack goes up; a fist is thrown away from its button.
	float away = part.flipHoriz() ? -1.0f : 1.0f;

	if (part.type == kPartBoxingGlove)
		away = -away;

	const bool upwards = (part.type == kPartJackInTheBox);

	Common::Rect reach = partBox(part);

	// A jack only reaches as far as it can stretch, but a fist is thrown out
	// on the end of its arm.
	const int forward = (part.type == kPartBoxingGlove) ? kPunchReach : 0;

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

void Simulation::burst(uint body, uint on) {
	_bodies[body].popped = true;
	_bodies[body].active = false;

	// Nothing is left of it for a rope to be tied to.
	for (uint r = _ropes.size(); r > 0; r--) {
		const Common::Array<uint> &path = _ropes[r - 1].path;

		if (path[0] == _bodies[body].part || path[path.size() - 1] == _bodies[body].part)
			loseRope(r - 1);
	}

	requestSound(kSoundPop);
	debugC(1, kDebugLevel, "Simulation: a balloon burst on part %d", on);
}

void Simulation::updateBalloons() {
	// A balloon bursts on something that has just gone off. One meeting a
	// turning gear or the blades of a pair of scissors is seen to where things
	// run into each other.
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

			bool sharp = isTriggerType(part.type) && part.type != kPartBellows
						 && part.type != kPartPistol && hasFired(i);

			Common::Rect edge = partBox(part);

			if (!sharp)
				continue;

			edge.grow(kSharpTouch);

			// The boxes have to meet before it is worth looking closer.
			if (!edge.intersects(skin))
				continue;

			burst(b, i);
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
		// Bellows go by which of their handles was landed on, however softly.
		if (part.type == kPartBellows)
			set = _struck[i] > 0.0f;

		// These are only ever lit or hauled on, however hard they are hit.
		const bool sturdy = part.type == kPartCannon || part.type == kPartPistol
							|| part.type == kPartRocket || part.type == kPartJackInTheBox;

		for (uint b = 0; b < _bodies.size() && !set && !sturdy && part.type != kPartBellows; b++) {
			const Body &body = _bodies[b];

			if (!body.active || body.part == i)
				continue;

			// Dynamite takes any knock but a bullet.
			if (part.type == kPartDynamite && body.type != kPartBullet)
				continue;

			const int spanX = (body.kind == kBodyBall) ? body.radius : body.halfW;
			const int spanY = (body.kind == kBodyBall) ? body.radius : body.halfH;
			const Common::Rect reach((int)body.x - spanX, (int)body.y - spanY,
									 (int)body.x + spanX, (int)body.y + spanY);

			if (byButton) {
				set = button.intersects(reach);
				continue;
			}

			if (_struck[i] < kTriggerSpeed
				&& body.vx * body.vx + body.vy * body.vy < kTriggerSpeed * kTriggerSpeed) {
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
			set = i < _heated.size() && _heated[i] > kCatchesFire;

		// A rope tied to it and hauled on, which is how a trigger is pulled.
		if (!set)
			set = _tugged[i];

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
			// These shove whatever is in front of them.
			shove(i);
			requestSound(kSoundSwitch);
			break;

		case kPartBellows:
			requestSound(kSoundSwitch);
			break;

		default:
			requestSound(kSoundRocket);
			break;
		}

		// Show it going off, and let the light be worked out again since a
		// flame is something that can set other things alight.
		if (part.type != kPartBellows)
			part.appearance = 1;


		debugC(1, kDebugLevel, "Simulation: part %d (type %d) went off", i, part.type);
	}

	for (uint i = 0; i < _struck.size(); i++)
		_struck[i] = 0.0f;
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
	// A bulb is not wired to anything: it has a pull chain, and is lit by
	// whatever is tied to it hauling on that.
	for (uint i = 0; i < _parts.size(); i++) {
		if (_parts[i].type != kPartBulb || !_tugged[i] || (_parts[i].appearance & 1))
			continue;

		_parts[i].appearance |= 1;
		requestSound(kSoundSwitch);
		debugC(1, kDebugLevel, "Simulation: bulb %d pulled on", i);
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

	if (_goal.kind == kGoalShootout) {
		if (_startled)
			return;

		for (uint i = 0; i < _parts.size(); i++) {
			if (_parts[i].type == kPartPistol && _parts[i].placement != kPlacementBin
				&& _parts[i].appearance < kPistolSpent)
				return;

			if (_parts[i].type == kPartFishbowl && hasFired(i))
				return;
		}

		// Every shot has to have come to nothing first.
		for (uint i = 0; i < _bodies.size(); i++) {
			if (_bodies[i].type == kPartBullet && _bodies[i].active)
				return;
		}

		_won = true;
		requestSound(kSoundWhew);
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

	bool any = false;

	for (uint i = 0; i < _bodies.size(); i++) {
		const Body &body = _bodies[i];

		if (body.type != kPartBucket)
			continue;

		any = true;

		if (!body.active || _movers[i].y != (int)_goal.subject)
			return;
	}

	if (!any)
		return;

	_won = true;
	requestSound(kSoundWhew);
}

} // End of namespace Tim
