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

#include "tim/kinds.h"
#include "tim/maths.h"
#include "tim/physics.h"

namespace Tim {

/** What a part lying on nothing at one end takes the floor to slope by. */
static const int kCornerSlope = 0x1000;
static const int kFlatCeiling = 0x8000;

/** The slope of the few parts that have one but a flat outline. */
static const int kSlopingTop = 0xf000;

/** What something lying on a surface leans on it with. */
static const int kSettle = 0x400;

/** Speeds a bounce does not get back from. */
static const int kDeadBounce = 0x40;

/** What is lost each step lying on something, for what rolls and what drags. */
static const int kRollingLoss = 2;
static const int kDraggingLoss = 0x20;

/** Faster than this along a surface, its corners are not felt. */
static const int kOverCorners = 0x400;

/** The heaviest a bucket gets by what is in it. */
static const int kHeaviest = 0x7d00;

/** Where the mouth of a bucket is, and how deep something in it lies. */
static const int kBucketWall = 4;
static const int kBucketMouth = 0x1c;
static const int kBucketDepth = 0x14;
static const int kBucketBelow = 4;

/** Everything there is to know of what something has met. */
static const uint16 kBodyContact = kBodyResting | kBodyMet | kBodyDone;

/** The corner an outline is measured from, pushed out one pixel, by side. */
static const int kOutwardX[4] = {0, -1, 0, 1};
static const int kOutwardY[4] = {-1, 0, 1, 0};

static bool between(int a, int b, int value) {
	return value >= MIN(a, b) && value <= MAX(a, b);
}

/** Which of the four sides of a part a surface at this angle is. */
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

static int32 fineEdge(int place, bool far) {
	return far ? (place + 1) * kFraction - 1 : place * kFraction;
}

static int towardsZero(int value, int by) {
	return (value < 0) ? MIN(value + by, 0) : MAX(value - by, 0);
}

Body::Body() :
		type(0), state(0), looks(0), more(0), next(nullptr), part(-1), picture(0), picture1(0),
		picture2(0), startPicture(0), run(0), startRun(0), startLooks(0), fineX(0), fineY(0), x(0),
		y(0), x1(0), y1(0), x2(0), y2(0), startX(0), startY(0), drawX(0), drawY(0), vx(0), vy(0),
		mass(0), force(0), width(0), height(0), turnWidth(0), turnHeight(0), solidWidth(0),
		solidHeight(0), belt(nullptr), beltX(0), beltY(0), beltSize(0), fuseX(0), fuseY(0),
		near(nullptr), nearX(0), nearY(0), outline(nullptr), corners(0), hit(nullptr), hitAngle(0),
		hitSide(0), heldLeft(false), heldRight(false), count(0), count1(0), count2(0), extra(0),
		extra1(0), extra2(0), asked(false), own(false), home(false), eaten(false), sucked(false),
		punched(false), target(nullptr), ownDensity(0), ownBounce(0), ownFriction(0), ownPull(0) {
	for (uint i = 0; i < ARRAYSIZE(link); i++)
		link[i] = nullptr;

	for (int i = 0; i < 2; i++) {
		startLink[i] = plug[i] = nullptr;
		rope[i] = nullptr;
		tieX[i] = tieY[i] = 0;
	}
}

Physics::Physics(Rules rules) :
		_rules(rules), _kinds(nullptr), _fixed(nullptr), _loose(nullptr), _originX(0), _originY(0),
		_steps(0), _won(false) {}

Physics::~Physics() {
	clear();
}

void Physics::clear() {
	for (uint i = 0; i < _bodies.size(); i++)
		delete _bodies[i];

	for (uint i = 0; i < _ropes.size(); i++)
		delete _ropes[i];

	_bodies.clear();
	_ropes.clear();
	_tipping.clear();
	_pendingSounds.clear();
	_fixed = _loose = nullptr;
	_steps = 0;
	_won = false;
}

void Physics::requestSound(uint16 id) {
	for (uint i = 0; i < _pendingSounds.size(); i++) {
		if (_pendingSounds[i] == id)
			return;
	}

	_pendingSounds.push_back(id);
}

Body *Physics::first(int which) const {
	if ((which & kFixedOnes) && _fixed)
		return _fixed;

	return (which & kLooseOnes) ? _loose : nullptr;
}

Body *Physics::after(const Body *body, int which) const {
	if (body->next || !(body->state & kBodyFixed))
		return body->next;

	return (which & kLooseOnes) ? _loose : nullptr;
}

void Physics::setPlace(Body *body, int x, int y) const {
	body->x = x;
	body->y = y;
	body->fineX = x * kFraction;
	body->fineY = y * kFraction;
	place(body);
}

void Physics::findNear(Body *body, int which, int left, int right, int up, int down) const {
	const bool here = isWhereItShows(body);
	const int x1 = here ? body->x : body->drawX;
	const int x2 = x1 + (here ? body->solidWidth : body->width);
	const int y1 = here ? body->y : body->drawY;
	const int y2 = y1 + (here ? body->solidHeight : body->height);

	body->near = nullptr;

	for (Body *other = first(which); other; other = after(other, which)) {
		if (other == body || other->absent())
			continue;

		const bool shown = isWhereItShows(other);
		const int ox = shown ? other->x : other->drawX;
		const int oy = shown ? other->y : other->drawY;
		const int farX = ox + (shown ? other->solidWidth : other->width) - x1;
		const int farY = oy + (shown ? other->solidHeight : other->height) - y1;
		const int nearX = ox - x2;
		const int nearY = oy - y2;

		if (farX < left || nearX > right || farY < up || nearY > down)
			continue;

		const int toLeft = farX < 0 ? farX : -1, toRight = nearX > 0 ? nearX : 1;
		const int above = farY < 0 ? farY : -1, below = nearY > 0 ? nearY : 1;

		other->near = body->near;
		body->near = other;
		other->nearX = ABS(nearX) >= ABS(farX) ? toLeft : toRight;
		other->nearY = ABS(nearY) >= ABS(farY) ? above : below;
	}
}

void Physics::findIn(Body *body, int which, int left, int right, int top, int bottom) const {
	left += body->x;
	right += body->x;
	top += body->y;
	bottom += body->y;
	body->near = nullptr;

	for (Body *other = first(which); other; other = after(other, which)) {
		if (other == body || other->absent() || other->x >= right || other->x + roomAcross(other) <= left
				|| other->y >= bottom || other->y + other->solidHeight <= top)
			continue;

		other->near = body->near;
		body->near = other;

		// It tells how far away something is only since Contraptions, and then
		// all that is within reach is as good as touching.
		if (_rules >= kRulesNewest) {
			other->nearX = right - other->x <= other->x + roomAcross(other) - left ? -1 : 1;
			other->nearY = bottom - other->y <= other->y + other->solidHeight - top ? -1 : 1;
		}
	}
}

int Physics::pullOn(const Body *body) const {
	return body->type == kPartProgrammableBall ? body->ownPull : (*_kinds)[body->type].pull;
}

int Physics::bounceOf(const Body *body) const {
	return body->type == kPartProgrammableBall ? body->ownBounce : (*_kinds)[body->type].bounce;
}

int Physics::frictionOf(const Body *body) const {
	return body->type == kPartProgrammableBall ? body->ownFriction : (*_kinds)[body->type].friction;
}

void Physics::limitSpeed(Body *body) const {
	const int top = (*_kinds)[body->type].top;

	body->vx = CLIP<int>(body->vx, -top, top);
	body->vy = CLIP<int>(body->vy, -top, top);
}

void Physics::launch(Body *body, int angle, int speed) {
	body->vx = (int16)((sine(angle) * speed) >> 14);
	body->vy = (int16)((cosine(angle) * speed) >> 14);
}

void Physics::turn(int &x, int &y, int angle) {
	const int64 c = cosine(angle);
	const int64 s = sine(angle);
	const int64 across = x * c - y * s;
	const int64 down = x * s + y * c;

	x = (int)(across >> 14);
	y = (int)(down >> 14);
}

void Physics::step() {
	beginStep();

	for (Body *body = _fixed; body; body = body->next)
		body->looks &= ~(kBodyWorked | kBodyHeld | kBodyFreed);

	// The see-saws that something fell on go first, the hardest hit before.
	for (uint i = 0; i < _tipping.size(); i++) {
		if (!_tipping[i].body->is(kBodyWorked))
			work(_tipping[i].body);
	}

	_tipping.clear();

	// Then what turns by itself, the gears, and everything else.
	for (int turn = 0; turn < 3; turn++) {
		for (Body *body = _fixed; body; body = body->next) {
			if (body->is(kBodyGone | kBodyWorked))
				continue;

			if (turn == 0 ? body->is(kBodyDrives) : turn == 1 ? body->isGear() : !body->is(kBodyDrives))
				work(body);
		}
	}

	for (Body *body = _loose; body; body = body->next) {
		if (body->type == kPartTeapot)
			work(body);
	}

	for (Body *body = _loose; body; body = body->next) {
		if (!body->absent())
			fall(body);

		// Until all else has moved, a bucket weighs what it does empty, or
		// later on what it did the last time.
		if (_rules < kRulesLater && body->isBucket())
			body->mass = (*_kinds)[body->type].mass;

		body->state &= ~(kBodyDone | kBodyMoved);
		body->more &= ~kBodyRiding;
	}

	for (Body *body = _loose; body; body = body->next) {
		if (!body->isBucket() && !body->absent())
			move(body);
	}

	// A bucket is as heavy as what is in it, and takes it along.
	for (Body *body = _loose; body; body = body->next) {
		if (body->isBucket() && !body->absent()) {
			body->mass = (*_kinds)[body->type].mass;
			findRiders(body);
			loadBucket(body);
		}
	}

	for (Body *body = _loose; body; body = body->next) {
		if (body->isBucket() && !body->absent()) {
			findRiders(body);
			move(body);
		}
	}

	for (Body *body = _loose; body; body = body->next) {
		if (body->isBucket() && !body->absent()) {
			findRiders(body);
			carryRiders(body);
		}
	}

	// Now that everything is where it is going, see what it ran into there.
	for (Body *body = _loose; body; body = body->next) {
		if (!(body->state & kBodyDone))
			react(body);
	}

	endStep();
}

void Physics::fall(Body *body) const {
	const int pull = pullOn(body);

	body->vy += (body->more & kBodyFallsUp) ? -pull : pull;
	limitSpeed(body);
	body->force = (ABS<int>(body->vx) + ABS<int>(body->vy)) * body->mass;
}

void Physics::advance(Body *body) const {
	body->fineX += body->vx;
	body->fineY += body->vy;

	if ((body->state & kBodyResting) && !body->is(kBodyTiesRope)) {
		const int pull = (body->more & kBodyFallsUp) ? -pullOn(body) : pullOn(body);

		body->fineY += pull > 0 ? kSettle : -kSettle;
	}

	body->more &= ~kBodyFallsUp;
	body->x = body->fineX >> kFractionBits;
	body->y = body->fineY >> kFractionBits;
	stray(body);
	place(body);
}

void Physics::move(Body *body) {
	body->state |= kBodyMoved;

	if (body->absent())
		return;

	// The balls work out how they roll once they have, and a teapot has had
	// its go already.
	if (body->type != kPartTeapot && !rollsAfterwards(body))
		work(body);

	const Body before = *body;

	advance(body);
	body->state &= ~kBodyContact;

	if (findContact(body) && body->hit && _rules >= kRulesLater) {
		Body *const other = body->hit;

		// Something that has yet to move may get out of the way.
		if (other->isLoose() && !(other->state & kBodyMoved) && !other->isBucket()) {
			body->fineX = before.fineX;
			body->fineY = before.fineY;
			body->state = before.state;
			body->more = before.more;
			body->hit = before.hit;
			body->hitAngle = before.hitAngle;
			body->hitSide = before.hitSide;
			body->heldLeft = before.heldLeft;
			body->heldRight = before.heldRight;
			body->x = body->x1;
			body->y = body->y1;
			place(body);
			move(other);
			advance(body);
			body->state &= ~kBodyContact;
			findContact(body);
		}
	}

	if (!body->rope[0])
		return;

	// Its rope may bring it somewhere else, and there is that to look at too.
	Body *const hit = body->hit;
	const bool heldLeft = body->heldLeft;
	const bool heldRight = body->heldRight;
	const bool pulled = pullRope(body);

	if (pulled)
		body->state &= ~kBodyContact;
	else
		body->hit = nullptr;

	findContact(body);

	if (!pulled && hit && !body->hit) {
		body->hit = hit;
		body->heldLeft = heldLeft;
		body->heldRight = heldRight;
	}
}

struct Physics::Meeting {
	Body *body;    ///< what is moving
	Body *other;   ///< and what it may be running into
	int move;      ///< which way it is going
	bool had;      ///< whether it was already up against something
	int hadAngle;  ///< and which way that faced
	Rules rules;

	bool goesOn(int angle) const { return had && carriesOn(angle, hadAngle); }
	int dx() const { return body->x - body->x1; }
	int dy() const { return body->y - body->y1; }
	void aim() { move = angleOf(body->x1 - body->x, body->y - body->y1); }

	/** Whether the two are anywhere near each other, or at least touch. */
	bool near(bool touching) const {
		const int edge = touching ? 1 : 0;

		return other->x < body->x + body->solidWidth + ABS(dx()) + edge
			&& other->x + other->solidWidth > MIN(body->x, body->x1) - edge
			&& other->y < body->y + body->solidHeight + ABS(dy()) + edge
			&& other->y + other->solidHeight > MIN(body->y, body->y1) - edge;
	}

	void note(int angle, int side) {
		bool firm = ((body->looks | other->looks) & kBodyFirm) || (other->state & kBodyFirmKind);

		// At first an eight ball is always sent rolling, whatever hits it.
		if (rules < kRulesLater && other->type == kPartEightBall)
			firm = false;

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

uint Physics::sides(const Body *body) const {
	// A bullet that has hit something has none left, but the one it begins
	// with is felt all the same, other than in between.
	return _rules == kRulesLater ? body->corners : MAX<uint>(body->corners, 1);
}

bool Physics::meetSides(Meeting &meeting) const {
	// The corners of what is moving, against the sides of what is not.
	Body *const body = meeting.body;
	const Body *const other = meeting.other;
	const int otherX = other->x;
	const int otherY = other->y;
	const bool wide = _rules >= kRulesLater;
	bool met = false;

	for (uint i = 0; i < sides(other); i++) {
		const Corner &from = other->outline[i];
		const Corner &to = other->cornerAfter(i);

		if (!facesMove(meeting.move, from.angle))
			continue;

		for (uint j = 0; j < sides(body); j++) {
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

			if (!cross(path, side, x, y, wide) || (x == side.x2 && y == side.y2))
				continue;

			// It comes to rest a pixel clear of the side.
			const int facing = sideOf(from.angle);

			side.x1 += kOutwardX[facing];
			side.y1 += kOutwardY[facing];
			side.x2 += kOutwardX[facing];
			side.y2 += kOutwardY[facing];

			const bool goesOn = meeting.goesOn(from.angle);

			if (goesOn ? heightAt(side, path.x2, y, _kinds->wide()) : cross(path, side, x, y, wide)) {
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

			const int middle = middleOf(body) - (otherX + from.x);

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

bool Physics::meetCorners(Meeting &meeting) const {
	// And the other way about: its sides against the corners of the other.
	Body *const body = meeting.body;
	const Body *const other = meeting.other;
	const int startX = body->x + body->outline[0].x;
	const int startY = body->y + body->outline[0].y;
	Line now = {startX, startY, body->x + body->outline[1].x, body->y + body->outline[1].y};
	const bool wide = _rules >= kRulesLater;
	bool met = false;

	for (uint i = 0; i < sides(body); i++) {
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

		for (uint j = 0; j < sides(other); j++) {
			const Corner &corner = other->cornerAfter(j);
			const int dx = meeting.dx();
			const int dy = meeting.dy();

			if (!cornerMeets(other->outline[j].angle, corner.angle, angle) || (!dx && !dy))
				continue;

			const int cornerX = other->x + corner.x - now.x1;
			const int cornerY = other->y + corner.y - now.y1;
			Line path = {cornerX + dx, cornerY + dy, cornerX, cornerY};

			// It was drawn the other way at first, which shows when a sum
			// just does not fit into 16 bits.
			if (!wide)
				path = {cornerX, cornerY, cornerX + dx, cornerY + dy};

			Line side = {0, 0, now.x2 - now.x1, now.y2 - now.y1};
			int x, y;

			lengthen(side);

			if (!cross(path, side, x, y, wide) || (x == side.x2 && y == side.y2))
				continue;

			const int facing = sideOf(surface);

			side.x1 -= kOutwardX[facing];
			side.y1 -= kOutwardY[facing];
			side.x2 -= kOutwardX[facing];
			side.y2 -= kOutwardY[facing];

			const bool goesOn = meeting.goesOn(surface);
			const int middle = middleOf(body) - now.x1;

			if (goesOn ? heightAt(side, cornerX, y, _kinds->wide()) : cross(path, side, x, y, wide)) {
				if (!goesOn)
					body->x -= x - cornerX;

				body->y -= y - cornerY;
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

bool Physics::findContact(Body *body) {
	if (!body->outline)
		return false;

	Meeting meeting;
	Body *const had = body->hit;
	bool met = false;

	meeting.body = body;
	meeting.had = had != nullptr;
	meeting.hadAngle = body->hitAngle;
	meeting.rules = _rules;
	body->heldLeft = body->heldRight = false;
	meeting.aim();

	// Later on, what has not moved stays up against what it was.
	if (_rules >= kRulesLater && !meeting.dx() && !meeting.dy())
		return false;

	// What it was lying against is seen to first, and then everything else.
	for (int pass = had ? 0 : 1; pass < 2; pass++) {
		for (Body *other = pass ? first(kAllOnes) : had; other; other = pass ? after(other, kAllOnes) : nullptr) {
			if (other == body || !other->outline || other->absent() || rides(body, other))
				continue;

			if (pass && (other == had || passesThrough(body->type, other->type)))
				continue;

			meeting.other = other;

			if (meeting.near(false) && meetSides(meeting)) {
				meeting.aim();
				met = true;
			}

			if (meeting.near(pass && _rules < kRulesLater) && meetCorners(meeting)) {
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

/** Which way what something is up against faces. */
static int faceOf(const Body *body) {
	const int angle = wrap(body->hitAngle);

	return !angle && body->hit->type == kPartMessage ? wrap(kSlopingTop) : angle;
}

int Physics::contactSlope(const Body *body) const {
	int angle = faceOf(body);

	// On the flat with nothing under one end, it is slipping off the corner.
	if (!angle || angle == wrap(kFlatCeiling)) {
		if (!body->heldLeft)
			angle += kCornerSlope;
		else if (!body->heldRight)
			angle -= kCornerSlope;
	}

	return wrap(angle);
}

void Physics::rest(Body *body) const {
	const Body *const other = body->hit;
	const bool skims = _rules >= kRulesLater && ABS<int>(body->vx) >= kOverCorners;
	const int slope = skims ? faceOf(body) : contactSlope(body);
	int friction = frictionOf(body);

	if (other->type == kPartConveyor && other->run)
		friction = 256;
	else if (body->type != kPartProgrammableBall)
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
	int drag = ABS((int)((grip * across) >> 14));

	if (friction || _rules < kRulesLater)
		drag += (body->state & kBodyDrags) ? kDraggingLoss : kRollingLoss;

	speed = wrap(speed + (int)((ABS(across) * ((along * weight) >> 14)) >> 14));
	speed = towardsZero(speed, drag);
	body->vx = (int16)speed;
	body->vy = (int16)(((int64)(wrap(slope + 0x4000) < 0 ? -speed : speed) * along) >> 14);
	limitSpeed(body);

	if (_rules >= kRulesLater && body->fineX != body->x * kFraction)
		body->fineX = fineEdge(body->x, speed >= 0);

	body->fineY = fineEdge(body->y, pull >= 0);
}

void Physics::settle(Body *body) const {
	body->fineX = fineEdge(body->x, body->vx >= 0);
	body->fineY = fineEdge(body->y, pullOn(body) >= 0);
}

void Physics::bounce(Body *body) {
	const int slope = contactSlope(body);
	int spring = MIN(bounceOf(body), bounceOf(body->hit));
	int vx = body->vx;
	int vy = body->vy;

	// A super ball comes off anything that is not soft faster than it went in.
	if (body->type == kPartSuperBall && spring >= 0x80)
		spring = bounceOf(body);

	land(body);
	turn(vx, vy, slope);
	vy = isElastic(body) ? -vy : towardsZero(-wrap((int)(((int64)vy * spring) >> 8)), kDeadBounce);
	turn(vx, vy, -slope);
	body->vx = (int16)vx;
	body->vy = (int16)vy;
	settle(body);
	limitSpeed(body);
}

bool Physics::rides(const Body *bucket, const Body *body) {
	if (!bucket->isBucket())
		return false;

	for (const Body *rider = bucket->near; rider; rider = rider->near) {
		if (rider == body)
			return true;
	}

	return false;
}

void Physics::standsAt(const Body *body, int &middle, int &foot) const {
	middle = body->width >> 1;
	foot = body->height;
}

void Physics::findRiders(Body *bucket) const {
	const int left = bucket->x1 + kBucketWall;
	const int right = left + kBucketMouth;
	const int bottom = bucket->y1 + bucket->height + (_rules >= kRulesEvenMore ? kBucketBelow : 0);

	bucket->near = nullptr;

	for (Body *body = _loose; body; body = body->next) {
		if (body == bucket || body->absent() || body->type == kPartBirdcage)
			continue;

		int middle, foot;

		standsAt(body, middle, foot);
		middle += body->x1;
		foot += body->y1;

		if (middle <= left || middle >= right)
			continue;

		if ((body->hit != bucket || body->vy <= 0) && (foot <= bucket->y1 + kBucketDepth || foot >= bottom))
			continue;

		body->near = bucket->near;
		bucket->near = body;
		body->more |= kBodyRiding;
		body->vx = bucket->vx;
		body->vy = bucket->vy;

		// All but the first game write over how long it has been at things.
		if (_rules >= kRulesEvenMore)
			body->count = bucket->y + kBucketDepth;
	}
}

void Physics::loadBucket(Body *bucket) const {
	for (const Body *body = bucket->near; body; body = body->near)
		bucket->mass = MIN(bucket->mass + body->mass, kHeaviest);

	if (bucket->type == kPartScale)
		bucket->mass = MIN(bucket->mass + (bucket->extra >> 1), kHeaviest);
}

void Physics::carryRiders(Body *bucket) const {
	const int dx = bucket->x - bucket->x1;
	const int dy = bucket->y - bucket->y1;

	if (!dx && !dy)
		return;

	for (Body *body = bucket->near; body; body = body->near)
		setPlace(body, body->x + dx, body->y + dy);
}

void Physics::keepHistory() {
	for (Body *body = first(kAllOnes); body; body = after(body, kAllOnes)) {
		body->x2 = body->x1;
		body->y2 = body->y1;
		body->x1 = body->x;
		body->y1 = body->y;

		// The third game draws to one page instead of two in turn, and has no
		// need of where anything was two steps ago.
		if (_kinds->wide()) {
			body->x2 = body->x1;
			body->y2 = body->y1;
		}

		body->picture2 = body->picture1;
		body->picture1 = body->picture;
		body->count2 = body->count1;
		body->count1 = body->count;
		body->extra2 = body->extra1;
		body->extra1 = body->extra;
	}

	for (uint i = 0; i < _ropes.size(); i++)
		_ropes[i]->keepHistory();
}

} // End of namespace Tim
