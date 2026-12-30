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

#include "tim/maths.h"
#include "tim/sim2.h"

/**
 * How things move, meet and hold each other up in The Incredible Machine 2.
 */

namespace Tim {

/** What a part lying on nothing at one end takes the floor to slope by. */
static const int kCornerSlope = 0x1000;
static const int kFlatCeiling = 0x8000;

/** What something lying on a surface leans on it with. */
static const int kSettle = 0x400;

/** Speeds a bounce does not get back from. */
static const int kDeadBounce = 0x40;

/** What is lost each step lying on something, for what rolls and what drags. */
static const int kRollingLoss = 2;
static const int kDraggingLoss = 0x20;

/** Faster than this along a surface, its corners are not felt. */
static const int kOverCorners = 0x400;

/** How much two things that knock into each other get back, in 256ths. */
static const int kKnockBack = 0xc0;

/** How far things may stray. */
static const int kFarBefore = -1000;
static const int kFarBeyond = 2000;

/** The heaviest a bucket gets by what is in it. */
static const int kHeaviest = 0x7d00;

/** Where the mouth of a bucket is, and how deep something in it lies. */
static const int kBucketWall = 4;
static const int kBucketMouth = 0x1c;
static const int kBucketDepth = 0x14;

static const uint16 kSoundClick = 0xbf7;

/** The kinds that the rules themselves know about. */
enum {
	kSuperBall = 0x3b,
	kEightBall = 0x3f,
	kCage = 0xb,
	kConveyor = 5,
	kLooseEnd = 0x31,
	kPulley = 7,
	kTeeter = 3,
	kLargeTeeter = 0x8b,
	kProgrammable = 0x57,
	kSlopingTop = 0x88
};

/** The corner an outline is measured from, pushed out one pixel, by side. */
static const int kOutwardX[4] = {0, -1, 0, 1};
static const int kOutwardY[4] = {-1, 0, 1, 0};

static bool between(int a, int b, int value) {
	return (a <= b) ? (value >= a && value <= b) : (value >= b && value <= a);
}

static int sideOf(int angle) {
	const uint16 around = (uint16)angle;

	if (around == 0x2000)
		return 0;

	if (around == 0xa000)
		return 2;

	return ((uint16)(around + 0x2000) >> 14) & 3;
}

/** Whether a surface goes on from another, for something that lies on both. */
static bool carriesOn(int angle, int from) {
	const uint16 around = (uint16)angle;

	if ((around > 0x2000 && around < 0x6000) || (around > 0xa000 && around < 0xe000))
		return false;

	if (wrap(angle) == wrap(from))
		return true;

	if (sideOf(angle) != sideOf(from))
		return false;

	int a = wrap(angle + 0x2000);
	int b = wrap(from + 0x2000);

	if (!between(0, 0x4000, a) || !between(0, 0x4000, b)) {
		a = wrap(angle + 0xa000);
		b = wrap(from + 0xa000);

		if (!between(0, 0x4000, a) || !between(0, 0x4000, b))
			return false;
	}

	return a == 0x2000 || b == 0x2000 || (a < 0x2000) == (b < 0x2000);
}

static int16 clampSpeed(int speed, int top) {
	return (int16)CLIP(speed, -top, top);
}

static void turn(int &x, int &y, int angle) {
	const int64 c = cosine(angle);
	const int64 s = sine(angle);
	const int64 across = x * c - y * s;
	const int64 down = x * s + y * c;

	x = (int)(across >> 14);
	y = (int)(down >> 14);
}

static int32 fineEdge(int place, bool far) {
	return far ? (place + 1) * kFraction - 1 : place * kFraction;
}

int LaterSimulation::pullOn(const Body *body) const {
	return body->type == kProgrammable ? body->ownPull : (*_kinds)[body->type].pull;
}

int LaterSimulation::bounceOf(const Body *body) const {
	return body->type == kProgrammable ? body->ownBounce : (*_kinds)[body->type].bounce;
}

int LaterSimulation::frictionOf(const Body *body) const {
	return body->type == kProgrammable ? body->ownFriction : (*_kinds)[body->type].friction;
}

void LaterSimulation::limitSpeed(Body *body) const {
	const int top = (*_kinds)[body->type].top;

	body->vx = clampSpeed(body->vx, top);
	body->vy = clampSpeed(body->vy, top);
}

void LaterSimulation::fall(Body *body) const {
	const int pull = pullOn(body);

	body->vy += (body->more & kBodyFallsUp) ? -pull : pull;
	limitSpeed(body);
	body->force = (ABS<int>(body->vx) + ABS<int>(body->vy)) * body->mass;
}

void LaterSimulation::advance(Body *body) const {
	body->fineX += body->vx;
	body->fineY += body->vy;

	if ((body->state & kBodyResting) && !body->is(kBodyTiesRope)) {
		const int pull = (body->more & kBodyFallsUp) ? -pullOn(body) : pullOn(body);

		body->fineY += pull > 0 ? kSettle : -kSettle;
	}

	body->more &= ~kBodyFallsUp;
	body->x = body->fineX >> kFractionBits;
	body->y = body->fineY >> kFractionBits;

	if (!between(kFarBefore, kFarBeyond, body->x) || !between(kFarBefore, kFarBeyond, body->y))
		body->looks |= kBodyGone;

	place(body);
}

/** What is needed to tell whether something runs into something else. */
struct LaterSimulation::Meeting {
	Body *body;
	Body *other;
	int move;      ///< which way it is going
	bool had;      ///< whether it was already up against something
	int hadAngle;  ///< and which way that faced

	bool goesOn(int angle) const { return had && carriesOn(angle, hadAngle); }
	int dx() const { return body->x - body->x1; }
	int dy() const { return body->y - body->y1; }
	int middle() const { return body->x + (body->solidWidth >> 1); }
	void aim() { move = angleOf(body->x1 - body->x, body->y - body->y1); }

	/** Whether the two are anywhere near each other. */
	bool near() const {
		return other->x < body->x + body->solidWidth + ABS(dx())
			&& other->x + other->solidWidth > MIN(body->x, body->x1)
			&& other->y < body->y + body->solidHeight + ABS(dy())
			&& other->y + other->solidHeight > MIN(body->y, body->y1);
	}

	void note(int angle, int side) {
		const bool firm = ((body->looks | other->looks) & kBodyFirm) || (other->state & kBodyFirmKind);

		body->state = (body->state & ~kBodyMet) | (firm ? kBodyMetFixed : kBodyMetLoose);
		body->hit = other;
		body->hitAngle = wrap(angle);
		body->hitSide = side;
	}
};

/** Whether a surface stops a move, going by which way each of them faces. */
static bool facesMove(int move, int surface) {
	return wrap(move - surface + 0x4000) > 0;
}

/** Whether it is this corner of an outline that meets a surface. */
static bool cornerMeets(int before, int after, int surface) {
	const int a = wrap(before - surface + 0x8000);
	const int b = wrap(after - surface + 0x8000);

	return (a >= 0 || a == wrap(0x8000)) && b <= 0;
}

/** How high a line stands at a given x, or false for one straight up. */
static bool heightAt(const Line &line, int x, int &y, bool wide) {
	const int dx = line.x2 - line.x1;
	const int dy = line.y2 - line.y1;

	if (!dx)
		return false;

	if (wide)
		y = (dy * line.x1 - dx * line.y1 - dy * x) / -dx;
	else
		y = wrap(wrap(dy * line.x1 - dx * line.y1) - dy * x) / -dx;

	return true;
}

bool LaterSimulation::meetSides(Meeting &meeting) {
	// The corners of what is moving, against the sides of what is not.
	Body *const body = meeting.body;
	const Body *const other = meeting.other;
	const int otherX = other->x;
	const int otherY = other->y;
	bool met = false;

	for (uint i = 0; i < other->corners; i++) {
		const Corner &from = other->outline[i];
		const Corner &to = other->cornerAfter(i);

		if (!facesMove(meeting.move, from.angle))
			continue;

		for (uint j = 0; j < body->corners; j++) {
			const Corner &corner = body->cornerAfter(j);
			const int dx = meeting.dx();
			const int dy = meeting.dy();

			if (!cornerMeets(body->outline[j].angle, corner.angle, from.angle) || (!dx && !dy))
				continue;

			Line path;

			path.x1 = body->x1 + corner.x - (otherX + from.x);
			path.y1 = body->y1 + corner.y - (otherY + from.y);
			path.x2 = path.x1 + dx;
			path.y2 = path.y1 + dy;

			Line side = {0, 0, to.x - from.x, to.y - from.y};
			int x, y;

			lengthen(side);

			if (!cross(path, side, x, y, true) || (x == side.x2 && y == side.y2))
				continue;

			// It comes to rest a pixel clear of the side.
			const int facing = sideOf(from.angle);

			side.x1 += kOutwardX[facing];
			side.y1 += kOutwardY[facing];
			side.x2 += kOutwardX[facing];
			side.y2 += kOutwardY[facing];

			const bool goesOn = meeting.goesOn(from.angle);

			if (goesOn ? heightAt(side, path.x2, y, _kinds->wide()) : cross(path, side, x, y, true)) {
				if (!goesOn)
					body->x += x - path.x2;

				body->y += y - path.y2;
			} else {
				body->x = body->x1;
				body->y = body->y1;
			}

			place(body);
			body->looks &= ~kBodyByCorners;
			meeting.note(from.angle, i);

			const int middle = meeting.middle() - (otherX + from.x);

			if (alongLine(side.x1, side.x2, middle))
				body->heldLeft = body->heldRight = true;
			else if (side.x1 < side.x2 ? side.x1 <= middle : side.x2 > middle)
				body->heldLeft = true;
			else
				body->heldRight = true;

			met = true;
		}
	}

	return met;
}

bool LaterSimulation::meetCorners(Meeting &meeting) {
	// And the other way about: its sides against the corners of the other.
	Body *const body = meeting.body;
	const Body *const other = meeting.other;
	const int startX = body->x + body->outline[0].x;
	const int startY = body->y + body->outline[0].y;
	Line now = {startX, startY, body->x + body->outline[1].x, body->y + body->outline[1].y};
	bool met = false;

	for (uint i = 0; i < body->corners; i++) {
		// A corner stays where it was when the side before it was looked at,
		// whatever that side has run into since.
		if (i) {
			const uint next = (i + 1) % body->corners;

			now.x1 = now.x2;
			now.y1 = now.y2;
			now.x2 = next ? body->x + body->outline[next].x : startX;
			now.y2 = next ? body->y + body->outline[next].y : startY;
		}

		const int angle = body->outline[i].angle;
		const int surface = wrap(angle + 0x8000);

		if (!facesMove(meeting.move, surface))
			continue;

		for (uint j = 0; j < other->corners; j++) {
			const Corner &corner = other->cornerAfter(j);
			const int dx = meeting.dx();
			const int dy = meeting.dy();

			if (!cornerMeets(other->outline[j].angle, corner.angle, angle) || (!dx && !dy))
				continue;

			Line path;

			path.x2 = other->x + corner.x - now.x1;
			path.y2 = other->y + corner.y - now.y1;
			path.x1 = path.x2 + dx;
			path.y1 = path.y2 + dy;

			Line side = {0, 0, now.x2 - now.x1, now.y2 - now.y1};
			int x, y;

			lengthen(side);

			if (!cross(path, side, x, y, true) || (x == side.x2 && y == side.y2))
				continue;

			const int facing = sideOf(surface);

			side.x1 -= kOutwardX[facing];
			side.y1 -= kOutwardY[facing];
			side.x2 -= kOutwardX[facing];
			side.y2 -= kOutwardY[facing];

			const bool goesOn = meeting.goesOn(surface);
			const int middle = meeting.middle() - now.x1;

			if (goesOn ? heightAt(side, path.x2, y, _kinds->wide()) : cross(path, side, x, y, true)) {
				if (!goesOn)
					body->x -= x - path.x2;

				body->y -= y - path.y2;
			} else {
				body->x = body->x1;
				body->y = body->y1;
			}

			place(body);
			body->looks |= kBodyByCorners;
			meeting.note(surface, j);

			if ((now.x1 <= now.x2) == (middle <= x))
				body->heldLeft = true;
			else
				body->heldRight = true;

			met = true;
		}
	}

	return met;
}

bool LaterSimulation::passesThrough(uint16 type, uint16 other) {
	const uint16 low = MIN(type, other);
	const uint16 high = MAX(type, other);

	return (low == 0xc && (high == 0x2a || high == 0x34))
		|| (low == 0x2a && (high == 0x34 || high == 0x2a))
		|| (low == 0x36 && (high == 0x36 || high == 0x3a));
}

bool LaterSimulation::findContact(Body *body) {
	if (!body->outline)
		return false;

	Meeting meeting;
	Body *const had = body->hit;
	bool met = false;

	meeting.body = body;
	meeting.had = had != nullptr;
	meeting.hadAngle = body->hitAngle;
	body->heldLeft = body->heldRight = false;
	meeting.aim();

	if (!meeting.dx() && !meeting.dy())
		return false;

	// What it was lying against is seen to first, and then everything else.
	for (int pass = had ? 0 : 1; pass < 2; pass++) {
		for (Body *other = pass ? first(kAllOnes) : had; other; other = pass ? after(other, kAllOnes) : nullptr) {
			if (rides(body, other) || !other->outline || other->absent())
				continue;

			if (pass && (other == body || other == had || passesThrough(body->type, other->type)))
				continue;

			meeting.other = other;

			if (meeting.near() && meetSides(meeting)) {
				meeting.aim();
				met = true;
			}

			if (meeting.near() && meetCorners(meeting)) {
				meeting.aim();
				met = true;
			}
		}
	}

	if (!met)
		body->hit = nullptr;
	else if (meeting.goesOn(body->hitAngle))
		body->state |= kBodyResting;

	return met;
}

int LaterSimulation::contactSlope(const Body *body) const {
	int angle = wrap(body->hitAngle);

	if (!angle && body->hit->type == kSlopingTop)
		angle = wrap(0xf000);

	// On the flat with nothing under one end, it is slipping off the corner.
	if (!angle || angle == wrap(kFlatCeiling)) {
		if (!body->heldLeft)
			angle += kCornerSlope;
		else if (!body->heldRight)
			angle -= kCornerSlope;
	}

	return wrap(angle);
}

void LaterSimulation::rest(Body *body) const {
	const Body *const other = body->hit;
	int slope = wrap(body->hitAngle);

	if (!slope && other->type == kSlopingTop)
		slope = wrap(0xf000);

	if (ABS<int>(body->vx) < kOverCorners)
		slope = contactSlope(body);

	int friction = frictionOf(body);

	if (other->type == kConveyor && other->run)
		friction = 256;
	else if (body->type != kProgrammable)
		friction = MAX(friction, frictionOf(other));

	const int pull = pullOn(body);
	const int64 across = cosine(-slope);
	const int64 along = sine(-slope);
	const int64 weight = ABS(pull);
	const int64 press = (weight * across) >> 14;
	int speed = body->vx;
	const bool uphill = (speed > 0 && slope > 0) || (speed < 0 && slope < 0);
	const int64 climb = uphill ? ((speed * along) >> 14) : 0;
	const int64 grip = ((ABS(press) + ABS(climb)) * friction) >> 8;
	int drag = (int)((grip * across) >> 14);

	if (friction)
		drag = ABS(drag) + ((body->state & kBodyDrags) ? kDraggingLoss : kRollingLoss);

	speed = wrap(speed + (int)((ABS(across) * ((along * weight) >> 14)) >> 14));
	speed = speed >= 0 ? MAX(speed - drag, 0) : MIN(speed + drag, 0);
	body->vx = (int16)speed;
	body->vy = (int16)(((int64)(wrap(slope + 0x4000) < 0 ? -speed : speed) * along) >> 14);
	limitSpeed(body);

	if (body->fineX != body->x * kFraction)
		body->fineX = fineEdge(body->x, speed >= 0);

	body->fineY = fineEdge(body->y, pull >= 0);
}

void LaterSimulation::bounce(Body *body) const {
	const int slope = contactSlope(body);
	int spring = MIN(bounceOf(body), bounceOf(body->hit));
	int vx = body->vx;
	int vy = body->vy;

	// A super ball comes off anything that is not soft faster than it went in.
	if (body->type == kSuperBall && spring >= 0x80)
		spring = bounceOf(body);

	turn(vx, vy, slope);

	if (frictionOf(body)) {
		vy = -wrap((int)(((int64)vy * spring) >> 8));
		vy = vy < 0 ? MIN(vy + kDeadBounce, 0) : MAX(vy - kDeadBounce, 0);
	} else {
		vy = -vy;
	}

	turn(vx, vy, -slope);
	body->vx = (int16)vx;
	body->vy = (int16)vy;
	limitSpeed(body);
	body->fineX = fineEdge(body->x, vx >= 0);
	body->fineY = fineEdge(body->y, pullOn(body) >= 0);
}

/** Where the middle of something is taken to be when it is knocked. */
static int middleOf(const Body *body) {
	if (body->type == 0x4f)
		return body->y + 0x13;

	if (body->type == kCage)
		return body->y + 0x10;

	return body->y + (body->solidHeight >> 1);
}

int LaterSimulation::angleBetween(const Body *a, const Body *b) {
	return angleOf(a->x + (a->solidWidth >> 1) - (b->x + (b->solidWidth >> 1)), middleOf(b) - middleOf(a));
}

void LaterSimulation::knock(Body *body) {
	Body *const other = body->hit;
	Body *holder = nullptr;
	Body *held = nullptr;

	if (body->type == kEightBall && other->type == kEightBall)
		requestSound(kSoundClick);

	if (body->isBucket() || body->type == kCage) {
		holder = body;
		held = other;
	} else if (other->isBucket() || other->type == kCage) {
		holder = other;
		held = body;
	}

	// Whatever is above a bucket or a cage slides off it to one side.
	bool above = false;

	if (holder && holder->type == kCage)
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
	body->fineX = fineEdge(body->x, body->vx >= 0);
	body->fineY = fineEdge(body->y, pullOn(body) >= 0);
	other->fineX = fineEdge(other->x, other->vx >= 0);
	other->fineY = fineEdge(other->y, pullOn(other) >= 0);
}

void LaterSimulation::move(Body *body) {
	body->state |= kBodyMoved;

	if (body->absent())
		return;

	// The balls work out how they roll once they have, and a fan of its own
	// has had its go already.
	if (body->type != 0x3e && !rollsAfterwards(body))
		work(body);

	const int32 fineX = body->fineX;
	const int32 fineY = body->fineY;
	const uint16 state = body->state;
	const uint16 more = body->more;
	Body *const hit = body->hit;
	const int hitAngle = body->hitAngle;
	const int hitSide = body->hitSide;
	const bool left = body->heldLeft;
	const bool right = body->heldRight;

	advance(body);
	body->state &= ~0xf;

	if (findContact(body) && body->hit) {
		Body *const other = body->hit;

		// Something that has yet to move may get out of the way.
		if ((other->state & kBodyLoose) && !(other->state & kBodyMoved) && !other->isBucket()) {
			body->fineX = fineX;
			body->fineY = fineY;
			body->state = state;
			body->more = more;
			body->hit = hit;
			body->hitAngle = hitAngle;
			body->hitSide = hitSide;
			body->heldLeft = left;
			body->heldRight = right;
			body->x = body->x1;
			body->y = body->y1;
			place(body);
			move(other);
			advance(body);
			body->state &= ~0xf;
			findContact(body);
		}
	}

	if (!body->rope[0])
		return;

	// Its rope may bring it somewhere else, and there is that to look at too.
	Body *const now = body->hit;
	const bool nowLeft = body->heldLeft;
	const bool nowRight = body->heldRight;
	const bool pulled = pullRope(body);

	if (pulled)
		body->state &= ~0xf;
	else
		body->hit = nullptr;

	findContact(body);

	if (!pulled && now && !body->hit) {
		body->hit = now;
		body->heldLeft = nowLeft;
		body->heldRight = nowRight;
	}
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

		if ((body->state & kBodyMet) && (type == 0x36 || type == 0x6d || type == kSuperBall || type == 0x21))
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

void LaterSimulation::findRiders(Body *bucket) const {
	const int left = bucket->x1 + kBucketWall;
	const int right = left + kBucketMouth;
	const int bottom = bucket->y1 + bucket->height;

	bucket->near = nullptr;

	for (Body *body = _loose; body; body = body->next) {
		if (body == bucket || body->absent() || body->type == kCage)
			continue;

		int middle = body->x1 + (body->width >> 1);
		int foot = body->y1 + body->height;

		if (body->type == 0x24) {
			middle = body->x1 + 0x2a;
			foot = body->y1 + 0x3d;
		} else if (body->type == 0x46) {
			middle = body->x1 + 0x2f;
			foot = body->y1 + 0x4a;
		}

		if (middle <= left || middle >= right)
			continue;

		if ((body->hit != bucket || body->vy <= 0)
			&& (bucket->y1 + kBucketDepth >= foot || foot - 4 >= bottom))
			continue;

		body->near = bucket->near;
		bucket->near = body;
		body->more |= kBodyRiding;
		body->vx = bucket->vx;
		body->vy = bucket->vy;
		body->count = bucket->y + kBucketDepth;
	}
}

void LaterSimulation::loadBucket(Body *bucket) const {
	for (const Body *body = bucket->near; body; body = body->near)
		bucket->mass = MIN(bucket->mass + body->mass, kHeaviest);

	if (bucket->type == 0x6c)
		bucket->mass = MIN(bucket->mass + (bucket->extra >> 1), kHeaviest);
}

void LaterSimulation::carryRiders(Body *bucket) const {
	const int dx = bucket->x - bucket->x1;
	const int dy = bucket->y - bucket->y1;

	if (!dx && !dy)
		return;

	for (Body *body = bucket->near; body; body = body->near)
		setPlace(body, body->x + dx, body->y + dy);
}

} // End of namespace Tim
