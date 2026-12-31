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

#include "common/util.h"

#include "tim/anm.h"
#include "tim/gfx.h"
#include "tim/sim2.h"

namespace Tim {

static const uint16 kBelt = 8;
static const uint16 kRope = 0xa;
static const uint16 kCable = 0x4c;
static const uint16 kPulley = 7;
static const uint16 kCage = 0xb;
static const uint16 kLooseEnd = 0x31;
static const uint16 kProgrammable = 0x57;
static const uint16 kGear = 0xe;
static const uint16 kSmallGear = 0x56;

/** A ball that can be set up rolls in these of its pictures only. */
static const int kFirstRolling = 5;
static const int kLastRolling = 0x14;

/** How far something is off the board. */
static const int kBoardWidth = 640;
static const int kBoardHeight = 400;

/**
 * Where some sequences of the animations began when the puzzles were made.
 *
 * Goals go by the number of a picture. Contraptions has the puzzles of the
 * games before it, but not as many pictures of these parts.
 */
static const struct {
	uint16 type;
	uint16 sequence;
	uint16 start;
} kFormerStarts[] = {
	{0x0c, 10, 324}, {0x0c, 14, 314}, {0x0c, 13, 262}, {0x0c, 12, 245}, {0x0c, 11, 171},
	{0x0c, 9, 170}, {0x0c, 5, 160}, {0x0c, 4, 149}, {0x0c, 6, 97}, {0x0c, 7, 75},
	{0x0d, 13, 29},
	{0x0f, 14, 299}, {0x0f, 9, 255}
};

/** What the picture that a goal has is by now. */
static int pictureNow(const Animation *animation, uint16 type, int picture) {
	for (uint i = 0; animation && i < ARRAYSIZE(kFormerStarts); i++) {
		if (kFormerStarts[i].type == type && picture >= kFormerStarts[i].start)
			return picture - kFormerStarts[i].start + animation->startOf(kFormerStarts[i].sequence);
	}

	return picture;
}

void LaterSimulation::renewGoals(Renderer &renderer, Level &level) {
	if (!renderer.isDrawnAnew() || !level.hasFormerPictures())
		return;

	for (uint i = 0; i < level.goals().size(); i++) {
		LevelGoal &goal = level.goals()[i];

		if (goal.part < 0 || goal.part >= (int)level.parts().size())
			continue;

		const uint16 type = level.parts()[goal.part].type;
		const Animation *const animation = renderer.animationForPart(type);

		goal.from = pictureNow(animation, type, goal.from);
		goal.to = pictureNow(animation, type, goal.to);
	}

	level.setFormerPictures(false);
}

LaterSimulation::LaterSimulation() :
		Physics(kRulesLater), _renderer(nullptr), _airPressure(0), _gravity(0), _goalSteps(0),
		_goalHold(0), _random("tim2") {
	for (uint i = 0; i < kKindCount; i++)
		_idle[i] = i == 0x2a ? 0x8c : 0x78;
}

void LaterSimulation::clear() {
	Physics::clear();
	_goals.clear();
	_goalSteps = 0;
}

static bool isRope(const Body *body) {
	return body->type == kLooseEnd || body->type == kRope || body->type == kCable;
}

void LaterSimulation::add(Body *body, bool loose) {
	Body **at = loose ? &_loose : &_fixed;
	const int mass = (*_kinds)[body->type].mass;

	// The lightest go first, and among those as heavy the lowest and the
	// furthest right. Only cages go from the top down, and ropes used to go
	// before all of them.
	for (; *at; at = &(*at)->next) {
		const Body *const other = *at;
		const int otherMass = (*_kinds)[other->type].mass;

		if (body->more & kBodyScenery) {
			// It goes behind all that is not.
		} else if (_rules >= kRulesNewest && (other->more & kBodyScenery)) {
			break;
		} else if (mass != otherMass) {
			if (mass < otherMass)
				break;
		} else {
			if (isRope(body) && _rules < kRulesNewest)
				break;

			const bool cages = body->type == kCage && other->type == kCage;

			if (cages ? other->startY > body->startY : other->startY < body->startY)
				break;

			if (other->startY == body->startY && other->startX < body->startX)
				break;
		}
	}

	body->next = *at;
	*at = body;
	body->state = (body->state & ~(kBodyLoose | kBodyFixed)) | (loose ? kBodyLoose : kBodyFixed);
}

void LaterSimulation::initBody(Body *body, uint16 type) const {
	const Kind &kind = (*_kinds)[type];

	body->type = type;
	body->state = kind.flags1;
	body->looks = body->startLooks = kind.flags2;
	body->more = kind.flags3;
	body->mass = kind.mass;
	body->solidWidth = kind.solidWidth;
	body->solidHeight = kind.solidHeight;
}

Body *LaterSimulation::newBody(uint16 type) {
	Body *const body = new Body();

	initBody(body, type);
	_bodies.push_back(body);
	return body;
}

/** Whether the size of a part is up to whoever put it there. */
static bool hasOwnSize(uint16 type) {
	switch (type) {
	case 0x01: case 0x02: case 0x05: case 0x2e: case 0x30: case 0x38: case 0x3c:
	case 0x52: case 0x53: case 0x54: case 0x55: case 0x61: case 0x63: case 0x64:
	case 0x65: case 0x66: case 0x76: case 0x79: case 0x7a: case 0x7b: case 0x7c:
	case 0x7d: case 0x7e: case 0x7f:
		return true;

	default:
		return false;
	}
}

/** Whether it is just as big as its picture. */
static bool isPictureSized(uint16 type) {
	return type == 4 || type == kPulley || type == 0x39 || type == 0x3a || type == 0x47 || type == 0x58;
}

/**
 * How large Mel is, for so many pictures at a time.
 *
 * It is what they were before Contraptions drew them smaller: that would
 * have Mel fall off things or not reach them.
 */
static const struct {
	byte count;
	byte width;
	byte height;
} kMelSizes[] = {
	{1, 24, 26}, {23, 16, 28}, {23, 17, 27}, {48, 16, 28}, {14, 16, 29}, {3, 17, 28}, {6, 19, 29},
	{10, 17, 28}, {6, 16, 29}, {1, 24, 26}, {2, 24, 27}, {2, 32, 26}, {6, 24, 27}, {2, 32, 26},
	{4, 24, 27}, {2, 24, 26}, {1, 32, 24}, {2, 24, 26}, {1, 32, 26}, {1, 32, 23}, {2, 24, 26},
	{1, 24, 30}, {1, 16, 34}, {2, 24, 32}, {1, 16, 34}, {1, 24, 34}, {2, 24, 32}, {1, 48, 24},
	{1, 56, 13}, {1, 24, 33}, {1, 16, 42}, {1, 24, 33}, {3, 24, 27}, {2, 24, 26}, {2, 32, 27},
	{2, 24, 26}, {2, 24, 27}, {2, 24, 26}, {2, 32, 27}, {2, 24, 26}, {2, 24, 27}, {2, 24, 26},
	{2, 32, 27}, {2, 24, 26}, {13, 16, 29}, {2, 32, 26}, {3, 32, 21}, {13, 24, 25}, {3, 32, 23},
	{1, 40, 20}, {1, 40, 15}, {1, 40, 11}, {4, 40, 20}, {3, 40, 30}, {12, 40, 43}, {22, 40, 11}
};

void LaterSimulation::place(Body *body) const {
	const Kind &kind = (*_kinds)[body->type];
	const Animation *const animation = _renderer->animationForPart(body->type);
	const AnimationFrame *const frame = animation ? animation->frame(animation->frameFor(body->picture)) : nullptr;
	const AnimationFrame *const other = animation && body->type == kPartBox ? animation->frame(body->picture + kBoxKinds) : nullptr;

	if (body->type == kBelt || body->type == kRope || body->type == kCable) {
		body->width = body->height = body->turnWidth = body->turnHeight = 0;
	} else if (hasOwnSize(body->type)) {
		body->width = body->turnWidth = body->solidWidth;
		body->height = body->turnHeight = body->solidHeight;
	} else {
		// Past the end of what there is to see of it, it stays as large as it was.
		if (frame || !animation) {
			body->width = frame ? frame->width : 0;
			body->height = frame ? frame->height : 0;
		}

		if (body->type == kPartMel && _rules >= kRulesNewest) {
			int picture = body->picture;

			for (uint i = 0; i < ARRAYSIZE(kMelSizes); i++) {
				body->width = kMelSizes[i].width;
				body->height = kMelSizes[i].height;
				picture -= kMelSizes[i].count;

				if (picture < 0)
					break;
			}
		}

		// A box is as large as its two sides together.
		if (frame && other) {
			body->width = MAX(frame->x + frame->width, other->x + other->width) - MIN(frame->x, other->x);
			body->height = MAX(frame->y + frame->height, other->y + other->height) - MIN(frame->y, other->y);
		}

		body->turnWidth = body->width;
		body->turnHeight = body->height;

		if (!isPictureSized(body->type) && !(body->more & kBodyScenery) && animation) {
			body->turnWidth = kind.width;
			body->turnHeight = kind.height;
		}

		if (!isPictureSized(body->type) && (kind.solidWidth || kind.solidHeight)) {
			body->solidWidth = kind.solidWidth;
			body->solidHeight = kind.solidHeight;
		} else {
			body->solidWidth = body->turnWidth;
			body->solidHeight = body->turnHeight;
		}
	}

	body->drawX = body->x;
	body->drawY = body->y;

	if (frame) {
		body->drawX += body->is(kBodyTurned) ? body->turnWidth - frame->x - body->width : frame->x;
		body->drawY += body->is(kBodyUpsideDown) ? body->turnHeight - frame->y - body->height : frame->y;
	}
}

void LaterSimulation::setOutline(Body *body, uint shape) const {
	const Kind &kind = (*_kinds)[body->type];

	if (shape >= kind.shapes.size() || kind.shapes[shape].corners.size() < 2) {
		body->outline = nullptr;
		body->corners = 0;
		return;
	}

	body->outline = &kind.shapes[shape].corners[0];
	body->corners = kind.shapes[shape].corners.size();
}

bool LaterSimulation::rollsAfterwards(const Body *body) const {
	switch (body->type) {
	case 0x00: case 0x09: case 0x1c: case 0x2c: case 0x44:
		return true;

	case kProgrammable:
		return body->picture >= kFirstRolling && body->picture <= kLastRolling;

	default:
		return false;
	}
}

void LaterSimulation::build(Renderer &renderer, Kinds &kinds, const Level &level,
							const Common::Array<Part> &parts) {
	Common::Array<Body *> bodies;

	clear();
	_renderer = &renderer;
	_rules = renderer.isDrawnAnew() ? kRulesNewest : kRulesLater;
	_kinds = &kinds;
	_parts = parts;
	_gravity = level.gravity();
	_airPressure = level.airPressure();
	kinds.setGravity(_gravity, _airPressure);
	bodies.resize(parts.size());

	for (uint i = 0; i < parts.size(); i++) {
		const Part &part = parts[i];

		bodies[i] = nullptr;

		if (part.placement == kPlacementBin || part.type >= kinds.count())
			continue;

		Body *const body = newBody(part.type);

		body->part = i;
		body->state |= part.flags1 & 0x8000;
		body->looks |= part.flags2 & 0x32;
		body->more |= part.flags3 & 0x140;
		body->startLooks = body->looks;
		body->startPicture = part.appearance;
		body->startRun = (int16)part.unknownA;
		body->solidWidth = part.width2;
		body->solidHeight = part.height2;
		body->startX = part.x;
		body->startY = part.y;
		body->count = (int16)part.behavior;
		body->beltX = part.beltAnchorX;
		body->beltY = part.beltAnchorY;
		body->beltSize = part.beltAnchorSize;

		if (part.type == kProgrammable) {
			body->ownDensity = part.ball[0];
			body->ownBounce = part.ball[1];
			body->ownFriction = part.ball[2];
			body->ownPull = part.ball[3];
			body->mass = part.ball[4];
			body->startPicture = part.ball[5];
		}

		if (!part.isLink()) {
			body->tieX[0] = part.ropeAnchorX;
			body->tieY[0] = part.ropeAnchorY;
			body->tieX[1] = part.ropeAnchorX2;
			body->tieY[1] = part.ropeAnchorY2;
		}

		bodies[i] = body;
		add(body, !(kinds[part.type].flags1 & kBodyFirmKind));
	}

	joinParts(bodies);

	for (uint i = 0; i < level.goals().size(); i++) {
		const LevelGoal &from = level.goals()[i];
		Goal goal;

		if (from.part < 0 || from.part >= (int)bodies.size())
			continue;

		goal.body = bodies[from.part];
		goal.from = from.from;
		goal.to = from.to;


		// Those made since then have the right ones already.
		if (goal.body && level.hasFormerPictures()) {
			const Animation *const animation = renderer.animationForPart(goal.body->type);

			goal.from = pictureNow(animation, goal.body->type, from.from);
			goal.to = pictureNow(animation, goal.body->type, from.to);
		}

		goal.count = from.count;
		goal.x = from.x;
		goal.y = from.y;
		goal.width = from.width;
		goal.height = from.height;
		_goals.push_back(goal);
	}

	_goalHold = level.goalHold();
	reset();
	syncParts();
}

void LaterSimulation::joinParts(const Common::Array<Body *> &bodies) {
	const int count = bodies.size();

	for (int i = 0; i < count; i++) {
		Body *const body = bodies[i];
		const Part &part = _parts[i];

		if (!body || part.isLink())
			continue;

		const int links[2] = {part.isPulley() ? part.ropeNeighbourA : part.connected1,
							  part.isPulley() ? part.ropeNeighbourB : part.connected2};
		const int plugs[2] = {part.plugA, part.plugB};

		for (int k = 0; k < 2; k++) {
			if (links[k] >= 0 && links[k] < count)
				body->startLink[k] = bodies[links[k]];

			if (plugs[k] >= 0 && plugs[k] < count)
				body->plug[k] = bodies[plugs[k]];
		}
	}

	for (int i = 0; i < count; i++) {
		Body *const body = bodies[i];
		const Part &part = _parts[i];

		if (!body || !part.isLink() || part.linkA < 0 || part.linkB < 0 || part.linkA >= count || part.linkB >= count)
			continue;

		Body *const a = bodies[part.linkA];
		Body *const b = bodies[part.linkB];

		if (!a || !b)
			continue;

		if (part.drivesLink()) {
			a->belt = b;
			b->belt = a;
			continue;
		}

		Rope *const rope = new Rope();

		rope->owner = body;
		rope->startEnd[0] = a;
		rope->startEnd[1] = b;
		rope->startSlot[0] = part.ropeSlotA & 1;
		rope->startSlot[1] = part.ropeSlotB & 1;
		body->rope[0] = rope;
		_ropes.push_back(rope);
	}
}

void LaterSimulation::reset() {
	for (Body *body = first(kAllOnes); body; body = after(body, kAllOnes)) {
		body->state &= ~0xf;
		body->looks = body->startLooks;
		body->more &= ~(kBodyFrozen | kBodyRiding);
		body->picture = body->picture1 = body->picture2 = body->startPicture;
		setPlace(body, body->startX, body->startY);
		body->x1 = body->x2 = body->x;
		body->y1 = body->y2 = body->y;

		if (body->type != kProgrammable)
			body->mass = (*_kinds)[body->type].mass;

		body->hit = nullptr;
		body->run = body->startRun;
		body->vx = body->vy = 0;

		if (body->type != 0x1b && body->type != 0x88 && body->type != 0x7f)
			body->count = 0;

		body->count1 = body->count2 = body->count;
		body->extra = body->extra1 = body->extra2 = 0;

		if (!body->isGear()) {
			body->link[0] = body->startLink[0];
			body->link[1] = body->startLink[1];
		}

		setUp(body);
		body->startPicture = body->picture;
	}

	// Where the light goes hangs on how all the mirrors are.
	for (Body *body = _fixed; body; body = body->next) {
		if (!body->beam.empty())
			setUp(body);
	}

	for (uint i = 0; i < _ropes.size(); i++) {
		Rope *const rope = _ropes[i];

		for (int end = 0; end < 2; end++) {
			rope->end[end] = rope->startEnd[end];
			rope->slot[end] = rope->startSlot[end];
			rope->end[end]->rope[rope->slot[end]] = rope;
		}

		Body *body = rope->end[0]->link[rope->slot[0]];

		for (uint guard = 0; body && body != rope->end[1] && guard < _bodies.size(); guard++) {
			if (body->type == kPulley)
				body->rope[1] = rope;

			body = body->link[0];
		}

		tieLengths(rope);
		rope->slack[0] = rope->slack[1] = rope->slack[2] = 0;
	}

	keepHistory();
	keepHistory();
}

void LaterSimulation::work(Body *body) {
	(this->*routinesOf(body->type).work)(body);
}

void LaterSimulation::endStep() {
	for (Body *body = _fixed; body; body = body->next) {
		if (body->type >= 0x5b && body->type <= 0x5f && body->type != 0x5e)
			shine(body);
	}

	for (uint i = 0; i < _ropes.size(); i++)
		noteEnds(_ropes[i]);

	keepHistory();
	_steps++;
	checkGoals();
	syncParts();
}

/** How far things may stray. */
static const int kFarBefore = -1000;
static const int kFarBeyond = 2000;

void LaterSimulation::stray(Body *body) const {
	if (body->x < kFarBefore || body->x > kFarBeyond || body->y < kFarBefore || body->y > kFarBeyond)
		body->looks |= kBodyGone;
}

bool LaterSimulation::passesThrough(uint16 type, uint16 other) const {
	const uint16 low = MIN(type, other);
	const uint16 high = MAX(type, other);

	return (low == 0xc && (high == 0x2a || high == 0x34))
		|| (low == 0x2a && (high == 0x34 || high == 0x2a))
		|| (low == 0x36 && (high == 0x36 || high == 0x3a));
}

void LaterSimulation::standsAt(const Body *body, int &middle, int &foot) const {
	if (body->type == kPartRocket) {
		middle = 0x2a;
		foot = 0x3d;
	} else if (body->type == 0x46) {
		middle = 0x2f;
		foot = 0x4a;
	} else {
		Physics::standsAt(body, middle, foot);
	}
}

bool LaterSimulation::pulled(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	return (this->*routinesOf(body->type).pulled)(from, body, slot, effect, mass, force);
}

/** How much two things that knock into each other get back, in 256ths. */
static const int kKnockBack = 0xc0;

/** Where the middle of something is taken to be when it is knocked. */
static int middleDown(const Body *body) {
	if (body->type == 0x4f)
		return body->y + 0x13;

	if (body->type == kPartBirdcage)
		return body->y + 0x10;

	return body->y + (body->solidHeight >> 1);
}

int LaterSimulation::angleBetween(const Body *a, const Body *b) {
	return angleOf(a->x + (a->solidWidth >> 1) - (b->x + (b->solidWidth >> 1)), middleDown(b) - middleDown(a));
}

static const uint16 kSoundClick = 0xbf7;

void LaterSimulation::knock(Body *body) {
	Body *const other = body->hit;
	Body *holder = nullptr;
	Body *held = nullptr;

	if (body->type == kPartEightBall && other->type == kPartEightBall)
		requestSound(kSoundClick);

	if (body->isBucket() || body->type == kPartBirdcage) {
		holder = body;
		held = other;
	} else if (other->isBucket() || other->type == kPartBirdcage) {
		holder = other;
		held = body;
	}

	// Whatever is above a bucket or a cage slides off it to one side.
	bool above = false;

	if (holder && holder->type == kPartBirdcage)
		above = held->y + held->solidHeight < holder->y + 0x1e;
	else if (holder)
		above = holder->y + holder->solidHeight - 14 < held->y;

	const int angle = wrap(angleBetween(body, other) - 0x4000);
	int ax = body->vx, ay = body->vy;
	int bx = other->vx, by = other->vy;

	turn(ax, ay, angle);
	turn(bx, by, angle);

	const bool away = ax <= 0;

	if (away)
		ax = -ax;

	const int64 massA = body->mass;
	const int64 massB = other->mass;
	const int64 backA = (massA * kKnockBack) >> 8;
	const int64 backB = (massB * kKnockBack) >> 8;
	const int64 both = massA + massB;
	const int newA = wrap((int)((massA * ax + massB * bx + backB * bx - backB * ax) / both));
	const int newB = wrap((int)((massA * ax + backA * ax + massB * bx - backA * bx) / both));

	ax = newA;
	bx = newB;
	turn(ax, ay, -angle);
	turn(bx, by, -angle);

	if (!away || holder) {
		body->vx = (int16)ax;
		body->vy = (int16)ay;
	}

	other->vx = (int16)bx;
	other->vy = (int16)by;

	if (holder) {
		const int left = holder->x + 5;
		const int right = holder->x + holder->solidWidth - 6;
		const int middle = holder->x + (holder->solidWidth >> 1);
		const int at = held->x + (held->solidWidth >> 1);
		const int speed = ABS<int>(held->vx);

		if (above) {
			held->vx = (int16)(at < middle ? -speed : speed);
		} else if (at <= left || (at >= middle && at < right)) {
			held->vx = (int16)-speed;
			holder->vx = (int16)(at > left ? 0 : ABS<int>(holder->vx));
		} else {
			held->vx = (int16)speed;
			holder->vx = (int16)(at >= right ? -ABS<int>(holder->vx) : 0);
		}
	}

	limitSpeed(body);
	limitSpeed(other);
	settle(body);
	settle(other);
}

void LaterSimulation::react(Body *body) {
	body->state |= kBodyDone;

	if ((body->state & kBodyMetLoose) && !(body->hit->state & kBodyDone))
		react(body->hit);

	if (body->more & kBodyFrozen) {
		if (!--body->extra)
			body->more &= ~kBodyFrozen;

		return;
	}

	if (!body->gone()) {
		const uint16 type = body->type;

		if ((body->state & kBodyMet) && (type == 0x36 || type == 0x6d || type == kPartSuperBall || type == 0x21))
			(this->*routinesOf(type).hit)(body);

		if ((body->state & kBodyMetFixed) && (this->*routinesOf(body->hit->type).hit)(body)) {
			if (body->state & kBodyResting)
				rest(body);
			else
				bounce(body);
		} else if (!(body->state & kBodyMetFixed) && (body->state & kBodyMetLoose)
				   && (this->*routinesOf(body->hit->type).hit)(body)) {
			knock(body);
		}
	}

	if (!(body->more & kBodyFrozen) && rollsAfterwards(body))
		work(body);
}

int LaterSimulation::goalOf(const Body *body) const {
	for (uint i = 0; i < _goals.size(); i++) {
		if (_goals[i].body == body)
			return i;
	}

	return -1;
}

bool LaterSimulation::goalsHold(const Body *first, bool loose) const {
	const Body *back = nullptr; // where to go on from after some have been counted
	int counting = -1;
	int found = 0;

	for (const Body *body = first; body;) {
		const int index = counting >= 0 ? counting : goalOf(body);

		if (index < 0 || _goals[index].body->type != body->type) {
			body = body->next;

			if (!body && back)
				return false;

			continue;
		}

		const Goal &goal = _goals[index];

		// All the ones like it are looked at, and not just the one.
		if (goal.count && counting < 0) {
			counting = index;
			back = body->next;
			found = 0;
			body = first;
			continue;
		}

		bool holds;

		if (goal.width && loose) {
			const int x = body->x + (body->solidWidth >> 1);
			const int y = body->y + (body->solidHeight >> 1);

			if (goal.width == -1)
				holds = x < 0 || x > kBoardWidth || y < 0 || y > kBoardHeight;
			else
				holds = x > goal.x && x < goal.x + goal.width && y > goal.y && y < goal.y + goal.height;
		} else {
			holds = body->picture >= goal.from && body->picture <= goal.to;
		}

		if (!goal.count) {
			if (!holds)
				return false;
		} else if (holds && ++found == goal.count) {
			counting = -1;
			body = back;
			back = nullptr;
			continue;
		}

		body = body->next;

		if (!body && counting >= 0)
			return false;
	}

	return true;
}

void LaterSimulation::checkGoals() {
	if (_won || _goals.empty())
		return;

	_goalSteps++;

	for (uint i = 0; i < _goals.size(); i++) {
		if (!_goals[i].body)
			return; // still in the parts bin
	}

	_won = goalsHold(_loose, true) && goalsHold(_fixed, false) && _goalSteps >= _goalHold;
}

void LaterSimulation::syncParts() {
	for (uint i = 0; i < _bodies.size(); i++) {
		Body &body = *_bodies[i];

		if (body.part < 0) {
			Part part;

			part.type = body.type;
			body.part = _parts.size();
			_parts.push_back(part);
		}

		Part &part = _parts[body.part];

		part.x = body.x;
		part.y = body.y;
		part.appearance = body.picture;
		part.flags2 = body.looks;
		part.flags3 = body.more;
		part.placement = body.absent() ? kPlacementBin
			: (body.state & kBodyLoose) ? kPlacementMoving : kPlacementFixed;

		if (part.isLink())
			continue;

		part.width1 = body.width;
		part.height1 = body.height;
		part.width2 = hasOwnSize(body.type) ? body.solidWidth : body.turnWidth;
		part.height2 = hasOwnSize(body.type) ? body.solidHeight : body.turnHeight;
		part.beltAnchorX = body.beltX;
		part.beltAnchorY = body.beltY;
		part.beltAnchorSize = body.beltSize;
		part.ropeAnchorX = body.tieX[0];
		part.ropeAnchorY = body.tieY[0];
		part.ropeAnchorX2 = body.tieX[1];
		part.ropeAnchorY2 = body.tieY[1];
	}
}

void LaterSimulation::setUpBall(Body *body) {
	setOutline(body, 0);
	body->count = 0;
	body->extra = 0;
}

void LaterSimulation::workBall(Body *body) {
	const bool large = body->type != 0x1c && body->type != 0x2c;

	// It turns by as much as it has gone along what it is on.
	if (body->state & kBodyResting) {
		const int gone = body->x - body->x1;

		body->extra = large ? gone : gone * 2;
		body->count += gone;
	} else if (body->state & kBodyMetFixed) {
		const int gone = body->vx >> kFractionBits;

		body->extra = large ? gone / 2 : gone;
		body->count += gone;
	} else {
		body->count += body->extra;
	}

	body->picture = (body->count / 6) & (body->type == 9 ? 0xf : 7);
}

void LaterSimulation::setUpProgrammable(Body *body) {
	setOutline(body, 0);
	body->ownPull = Kinds::pullFor((uint16)body->ownDensity, _gravity, _airPressure);
	place(body);
	body->count = 0;
	body->extra = 0;
}

void LaterSimulation::workProgrammable(Body *body) {
	if (body->picture < kFirstRolling || body->picture > kLastRolling)
		return;

	if (body->state & kBodyResting) {
		body->extra = (body->x - body->x1) * 2;
		body->count += body->x - body->x1;
	} else if (body->state & kBodyMetFixed) {
		body->extra = body->vx >> kFractionBits;
		body->count += body->extra;
	} else {
		body->count += body->extra;
	}

	body->picture = body->startPicture + ((body->count / 6) & 7);
}

void LaterSimulation::joinGears(Body *gear) {
	const bool large = gear->type == kGear;

	for (int i = 0; i < 4; i++)
		gear->link[i] = nullptr;

	// They mesh when they stand just far enough apart.
	for (Body *other = _fixed; other; other = other->next) {
		if (other == gear || !other->isGear())
			continue;

		const int dx = gear->startX - other->startX;
		const int dy = gear->startY - other->startY;
		const bool alike = other->type == gear->type;
		const int before = large ? -32 : -16;
		const int beyond = (large == alike) ? 32 : 16;
		const int aside = alike ? 0 : (large ? -8 : 8);

		if (dx == before && dy == aside)
			gear->link[1] = other;
		else if (dx == beyond && dy == aside)
			gear->link[0] = other;
		else if (dx == aside && dy == beyond)
			gear->link[2] = other;
		else if (dx == aside && dy == before)
			gear->link[3] = other;
	}
}

void LaterSimulation::setUpGear(Body *body) {
	const bool large = body->type == kGear;

	body->beltX = body->beltY = large ? 0x11 : 8;
	body->beltSize = large ? 5 : 3;
	setOutline(body, 0);
	joinGears(body);
}

bool LaterSimulation::turnGear(Body *gear, Body *other, bool meshed, bool stuck) {
	int run = meshed ? -gear->run : gear->run;

	if (meshed && other->isGear() && other->type != gear->type) {
		if (gear->type == kSmallGear && ABS(run) != 1)
			run >>= 1;
		else if (gear->type == kGear && ABS(run) != 4)
			run *= 2;
	}

	if (!other->run)
		other->run = run;
	else if (other->isGear() && other->run != run)
		stuck = true;

	if (!other->isGear() || other->is(kBodyWorked))
		return stuck;

	other->looks |= kBodyWorked;

	for (int i = 0; i < 5; i++) {
		Body *const next = i == 4 ? other->belt : other->link[i];

		if (next && !next->is(kBodyWorked) && !next->is(kBodyDrives))
			stuck = turnGear(other, next, i != 4, stuck);
	}

	return stuck;
}

void LaterSimulation::showGear(Body *gear, bool stuck) {
	const int last = _rules >= kRulesNewest ? 3 : 4;

	if (gear->run > 0) {
		gear->picture = gear->picture ? gear->picture + 1 : 2;

		if (gear->picture > last)
			gear->picture = 1;
	} else if (gear->run < 0) {
		if (--gear->picture <= 0)
			gear->picture = last;
	}

	gear->extra = gear->run;
	gear->run = 0;

	for (int i = 0; i < 5; i++) {
		Body *const next = i == 4 ? gear->belt : gear->link[i];

		if (!next || !next->run || next->is(kBodyDrives))
			continue;

		if (stuck)
			next->run = 0;

		if (next->isGear())
			showGear(next, stuck);
	}
}

void LaterSimulation::workGear(Body *body) {
	if (!body->run)
		return;

	bool stuck = false;

	body->looks |= kBodyWorked;

	for (int i = 0; i < 4; i++) {
		if (body->link[i])
			stuck = turnGear(body, body->link[i], true, stuck);
	}

	if (stuck)
		body->run = 0;

	showGear(body, stuck);
}

} // End of namespace Tim
