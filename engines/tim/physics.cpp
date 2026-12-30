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

#include "tim/level.h"
#include "tim/maths.h"
#include "tim/shapes.h"
#include "tim/sim.h"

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

/** Two things slower than this are pushed apart instead of leaning on each other. */
static const int kSluggish = 0x100;
static const int kPushApart = 0x200;
static const int kPushHarder = 0x400; ///< in The Even More Incredible Machine

/** A bowling ball is heard to land when it is going faster than this. */
static const int kLoudLanding = 0x1000;
static const uint16 kSoundThud = 20;

/** How far things may stray. */
static const int kFarBefore = -1000;
static const int kFarBeyond = 6000;

/** The heaviest a bucket gets by what is in it. */
static const int kHeaviest = 0x7d00;

/** Where the mouth of a bucket is, and how deep something in it lies. */
static const int kBucketWall = 4;
static const int kBucketMouth = 0x1c;
static const int kBucketDepth = 0x14;

/** How far a birdcage jumps when its rope is let go. */
static const int kBirdcageJump = 20;

static const uint16 kSoundSwitch = 17;

/** The corner an outline is measured from, pushed out one pixel, by side. */
static const int kOutwardX[4] = {0, -1, 0, 1};
static const int kOutwardY[4] = {-1, 0, 1, 0};

int16 wrap(int angle) {
	return (int16)(angle & 0xffff);
}

int cosine(int angle) {
	return (int)floor(16384.0 * cos(((angle >> 4) & 0xfff) * M_PI / 2048.0) + 1e-6);
}

int sine(int angle) {
	return cosine(angle - 0x4000);
}

/** The angle of a slope given in 1/512, in 1/4096 of a turn. */
static int slopeAngle(int slope) {
	return (int)floor(atan(slope / 512.0) * 2048.0 / M_PI + 1e-6);
}

/** The angle of a line, going anticlockwise from straight down the screen. */
int angleOf(int dx, int dy) {
	const int wide = ABS(dx);
	const int high = ABS(dy);
	int around;

	// Down to the 1/512 of the slope, and always rounded down, as speeds are
	// turned by it and the rounding shows.
	if (!wide && !high)
		around = 0x400;
	else if (wide == high)
		around = 0x200;
	else if (wide < high)
		around = 0x400 - slopeAngle(wide * 512 / high);
	else
		around = slopeAngle(high * 512 / wide);

	if (dx < 0)
		around = 0x800 - around;

	if (dy < 0)
		around = 0x1000 - around;

	return wrap((around - 0x400) * 16);
}

static void rotate(int &x, int &y, int angle) {
	const int64 c = cosine(angle);
	const int64 s = sine(angle);
	const int64 turnedX = (x * c - y * s) >> 14;
	const int64 turnedY = (x * s + y * c) >> 14;

	x = (int)turnedX;
	y = (int)turnedY;
}

static int towardsZero(int value, int by) {
	return (value < 0) ? MIN(value + by, 0) : MAX(value - by, 0);
}

/** Which of the four sides of a part a surface at this angle is. */
static int sideOf(int angle) {
	angle = wrap(angle);

	if (angle == 0x2000)
		return 0;

	if (angle == wrap(0xa000))
		return 2;

	return (wrap(angle + 0x2000) >> 14) & 3;
}

/** Whether lying against one surface goes on to lying against another. */
static bool carriesOn(int angle, int before) {
	if (sideOf(angle) != sideOf(before))
		return false;

	int a = wrap(angle + 0x2000);
	int b = wrap(before + 0x2000);

	if (a < 0 || a > 0x4000 || b < 0 || b > 0x4000) {
		a = wrap(angle + 0xa000);
		b = wrap(before + 0xa000);

		if (a < 0 || a > 0x4000 || b < 0 || b > 0x4000)
			return false;
	}

	if (wrap(angle) == wrap(before) || a == 0x2000 || b == 0x2000)
		return true;

	return (a < 0x2000) == (b < 0x2000);
}

static bool between(int a, int b, int value) {
	return value >= MIN(a, b) && value <= MAX(a, b);
}

/** What the sums are cut down to, in the first games and in the later ones. */
static int64 narrow(int64 value, bool wide) {
	return wide ? (int32)value : (int16)value;
}

bool alongLine(int a, int b, int value) {
	return (uint16)(value - MIN(a, b)) <= (uint16)ABS(a - b);
}

/** Where two lines cross, if they do. */
bool cross(const Line &a, const Line &b, int &x, int &y, bool wide) {
	const int64 ay = a.y1 - a.y2, ax = a.x1 - a.x2;
	const int64 by = b.y2 - b.y1, bx = b.x2 - b.x1;
	const int64 ac = narrow(a.x2 * ay - a.y2 * ax, wide);
	const int64 bc = narrow(b.x1 * by - b.y1 * bx, wide);
	const int64 steepness = narrow(by * ax - ay * bx, wide);

	if (steepness) {
		const int64 across = bc * ax - ac * bx;
		const int64 down = bc * ay - ac * by;

		x = (int)((wide ? (int32)across : across) / steepness);
		y = (int)((wide ? (int32)down : down) / steepness);
	} else if (a.x1 * by + a.y1 * bx) {
		x = y = 0;
	} else {
		x = a.x2;
		y = a.y2;
	}

	if (wide)
		return alongLine(a.x1, a.x2, x) && alongLine(b.x1, b.x2, x) && alongLine(a.y1, a.y2, y) && alongLine(b.y1, b.y2, y);

	return between(a.x1, a.x2, x) && between(b.x1, b.x2, x)
		&& between(a.y1, a.y2, y) && between(b.y1, b.y2, y);
}

/** Draw a line out by a pixel, so that it takes in the corner it ends on. */
void lengthen(Line &line) {
	line.x2 += (line.x2 > line.x1) - (line.x2 < line.x1);
	line.y2 += (line.y2 > line.y1) - (line.y2 < line.y1);
}

/** How high a line stands at a given x, or false for one straight up. */
static bool heightAt(const Line &line, int x, int &y) {
	const int dx = line.x2 - line.x1;
	const int dy = line.y2 - line.y1;

	if (!dx)
		return false;

	y = (int16)(dy * line.x1 - dx * line.y1 - dy * x) / -dx;
	return true;
}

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

void Simulation::setGravity(const Level &level) {
	int gravity = level.gravity();
	int air = level.airPressure();

	if (gravity < 140)
		gravity = (gravity >> 2) + 1;
	else if (gravity > 278)
		gravity *= 2;

	if (air < 70)
		air >>= 1;
	else
		air <<= 4;

	for (uint type = 0; type < kTypeCount; type++) {
		const int density = materialOf(type).density;

		if (density == air)
			_pull[type] = 0;
		else if (density > air)
			_pull[type] = (int16)(gravity - gravity * air / density);
		else
			_pull[type] = (int16)(gravity * density / air - gravity);

		_top[type] = 0x2600 - air;
	}

	_top[kPartBullet] = _top[kPartCannonball] = 0x3000;
	_pull[kPartBullet] = _pull[kPartEightBall] = 0;
}

void Simulation::limitSpeed(Piece *piece) const {
	const int top = _top[piece->type];

	piece->vx = CLIP(piece->vx, -top, top);
	piece->vy = CLIP(piece->vy, -top, top);
}

void Simulation::fall(Piece *piece) {
	piece->vy += pullOn(piece);
	limitSpeed(piece);
	piece->force = piece->mass * (ABS(piece->vx) + ABS(piece->vy));
}

int Simulation::angleBetween(const Piece *a, const Piece *b) {
	return angleOf(a->middleX() - b->middleX(), b->middleY() - a->middleY());
}

void Simulation::throwOff(Piece *piece, int angle, int speed) const {
	piece->vx = (speed * sine(angle)) >> 14;
	piece->vy = (speed * cosine(angle)) >> 14;
}

void Simulation::move(Piece *piece) {
	if (piece->gone)
		return;

	// A teapot has had its go already.
	if (piece->type != kPartTeapot)
		work(piece);

	piece->fineX += piece->vx;
	piece->fineY += piece->vy;

	if (piece->resting)
		piece->fineY += (pullOn(piece) > 0) ? kSettle : -kSettle;

	piece->x = piece->fineX >> kFractionBits;
	piece->y = piece->fineY >> kFractionBits;

	if (piece->x < kFarBefore || piece->x > kFarBeyond)
		setAcross(piece, CLIP(piece->x, kFarBefore, kFarBeyond));

	if (piece->y < kFarBefore || piece->y > kFarBeyond)
		setDown(piece, CLIP(piece->y, kFarBefore, kFarBeyond));

	place(piece);

	piece->resting = piece->metFixed = piece->metLoose = piece->knocked = false;
	findContact(piece);

	if (!piece->rope[0])
		return;

	// Its rope may bring it somewhere else, and there is that to look at too.
	Piece *const hit = piece->hit;
	const bool heldLeft = piece->heldLeft;
	const bool heldRight = piece->heldRight;
	const bool pulled = pullRope(piece);

	if (pulled)
		piece->resting = piece->metFixed = piece->metLoose = piece->knocked = false;
	else
		piece->hit = nullptr;

	findContact(piece);

	if (!piece->hit && !pulled) {
		piece->hit = hit;
		piece->heldLeft = heldLeft;
		piece->heldRight = heldRight;
	}
}

struct Simulation::Meeting {
	Piece *piece;    ///< what is moving
	Piece *other;    ///< and what it may be running into
	int move;        ///< which way it is going
	bool had;        ///< whether it was already up against something
	int hadAngle;    ///< and which way that faced
	bool wholePart;  ///< whether its middle is that of its body, not its picture

	bool goesOn(int angle) const { return had && carriesOn(angle, hadAngle); }
	int middle() const { return piece->x + (wholePart ? bodyWidth(piece->type, piece->fullWidth) : piece->width) / 2; }
	int dx() const { return piece->x - piece->lastX; }
	int dy() const { return piece->y - piece->lastY; }

	void note(int angle, int side) {
		// An eight ball is always sent rolling, whatever hits it.
		piece->metFixed = other->type != kPartEightBall && (piece->firm || other->firm || !other->loose);
		piece->metLoose = !piece->metFixed;
		piece->hit = other;
		piece->hitAngle = wrap(angle);
		piece->hitSide = side;
	}

	/** Whether the two are anywhere near each other. */
	bool near(bool touching) const {
		const int edge = touching ? 1 : 0;

		return other->x < piece->x + piece->width + ABS(dx()) + edge
			&& other->x + other->width > MIN(piece->x, piece->lastX) - edge
			&& other->y < piece->y + piece->height + ABS(dy()) + edge
			&& other->y + other->height > MIN(piece->y, piece->lastY) - edge;
	}
};

/** Which corner comes after one, in an outline that may be only partly used. */
static uint nextCorner(uint corner, uint count) {
	return (corner && corner + 1 == count) ? 0 : corner + 1;
}

bool Simulation::meetSides(Meeting &meeting) {
	// The corners of what is moving, against the sides of what is not.
	Piece *const piece = meeting.piece;
	const Piece *const other = meeting.other;
	bool met = false;

	for (uint i = 0; !i || i < other->corners; i++) {
		const Piece::Corner &from = other->outline[i];
		const Piece::Corner &to = other->outline[nextCorner(i, other->corners)];

		if (!facesMove(meeting.move, from.angle))
			continue;

		for (uint j = 0; !j || j < piece->corners; j++) {
			const Piece::Corner &before = piece->outline[j];
			const Piece::Corner &corner = piece->outline[nextCorner(j, piece->corners)];

			if (!cornerMeets(before.angle, corner.angle, from.angle))
				continue;

			if (!meeting.dx() && !meeting.dy())
				continue;

			Line path;

			path.x1 = piece->lastX + corner.x - (other->x + from.x);
			path.y1 = piece->lastY + corner.y - (other->y + from.y);
			path.x2 = path.x1 + meeting.dx();
			path.y2 = path.y1 + meeting.dy();

			Line side = {0, 0, to.x - from.x, to.y - from.y};
			int x, y;

			lengthen(side);

			if (!cross(path, side, x, y) || (x == side.x2 && y == side.y2))
				continue;

			// It comes to rest a pixel clear of the side.
			const int facing = sideOf(from.angle);

			side.x1 += kOutwardX[facing];
			side.y1 += kOutwardY[facing];
			side.x2 += kOutwardX[facing];
			side.y2 += kOutwardY[facing];

			if (meeting.goesOn(from.angle) ? heightAt(side, path.x2, y) : cross(path, side, x, y)) {
				if (!meeting.goesOn(from.angle))
					piece->x += x - path.x2;

				piece->y += y - path.y2;
			} else {
				piece->x = piece->lastX;
				piece->y = piece->lastY;
			}

			place(piece);
			meeting.note(from.angle, i);

			const int middle = meeting.middle() - (other->x + from.x);

			if (between(side.x1, side.x2, middle))
				piece->heldLeft = piece->heldRight = true;
			else if (side.x1 < side.x2 ? side.x1 > middle : side.x2 <= middle)
				piece->heldRight = true;
			else
				piece->heldLeft = true;

			met = true;
		}
	}

	return met;
}

bool Simulation::meetCorners(Meeting &meeting) {
	// And the other way about: its sides against the corners of the other.
	Piece *const piece = meeting.piece;
	const Piece *const other = meeting.other;
	const Piece::Corner &first = piece->outline[0];
	const Piece::Corner &second = piece->outline[1];
	const int startX = piece->x + first.x;
	const int startY = piece->y + first.y;
	Line now = {startX, startY, piece->x + second.x, piece->y + second.y};
	bool met = false;

	for (uint i = 0; !i || i < piece->corners; i++) {
		const Piece::Corner &from = piece->outline[i];

		// A corner stays where it was when the side before it was looked at,
		// whatever that side has run into since.
		if (i) {
			const uint next = nextCorner(i, piece->corners);

			now.x1 = now.x2;
			now.y1 = now.y2;
			now.x2 = next ? piece->x + piece->outline[next].x : startX;
			now.y2 = next ? piece->y + piece->outline[next].y : startY;
		}

		const int surface = wrap(from.angle + 0x8000);

		if (!facesMove(meeting.move, surface))
			continue;

		const int left = now.x1;
		const int top = now.y1;

		for (uint j = 0; !j || j < other->corners; j++) {
			const Piece::Corner &before = other->outline[j];
			const Piece::Corner &corner = other->outline[nextCorner(j, other->corners)];

			if (!cornerMeets(before.angle, corner.angle, from.angle))
				continue;

			if (!meeting.dx() && !meeting.dy())
				continue;

			const int middle = meeting.middle() - left;
			Line path;

			path.x1 = other->x + corner.x - left;
			path.y1 = other->y + corner.y - top;
			path.x2 = path.x1 + meeting.dx();
			path.y2 = path.y1 + meeting.dy();

			Line side = {0, 0, now.x2 - left, now.y2 - top};
			int x, y;

			lengthen(side);

			if (!cross(path, side, x, y) || (x == side.x2 && y == side.y2))
				continue;

			const int facing = sideOf(surface);

			side.x1 -= kOutwardX[facing];
			side.y1 -= kOutwardY[facing];
			side.x2 -= kOutwardX[facing];
			side.y2 -= kOutwardY[facing];

			if (meeting.goesOn(surface) ? heightAt(side, path.x1, y) : cross(path, side, x, y)) {
				if (!meeting.goesOn(surface))
					piece->x -= x - path.x1;

				piece->y -= y - path.y1;
			} else {
				piece->x = piece->lastX;
				piece->y = piece->lastY;
			}

			place(piece);
			meeting.note(surface, j);

			if ((left > now.x2) == (middle > x))
				piece->heldLeft = true;
			else
				piece->heldRight = true;

			met = true;
		}
	}

	return met;
}

bool Simulation::passesThrough(uint16 type, uint16 other) const {
	if (type == kPartCat && other == kPartMouse)
		return true;

	if (!_evenMore)
		return false;

	const uint16 low = MIN(type, other), high = MAX(type, other);

	return (low == kPartCat && high == kPartMouse) || (low == kPartMouse && high == kPartCheese)
		|| (low == kPartMel && (high == kPartMel || high == kPartMelHouse));
}

bool Simulation::findContact(Piece *piece) {
	if (!piece->solid)
		return false;

	Piece *const had = piece->hit;
	Meeting meeting;
	bool met = false;

	meeting.piece = piece;
	meeting.had = had != nullptr;
	meeting.hadAngle = piece->hitAngle;
	meeting.wholePart = _evenMore;
	meeting.move = angleOf(piece->lastX - piece->x, piece->y - piece->lastY);
	piece->heldLeft = piece->heldRight = false;

	// What it was lying against is seen to first, and then everything else.
	Piece *other = had ? had : first(kWhichBoth);
	bool again = had != nullptr;

	while (other) {
		bool rides = false;

		if (piece->type == kPartBucket) {
			for (const Piece *rider = piece->near; rider && !rides; rider = rider->near)
				rides = rider == other;
		}

		if (!rides && other != piece && (again || other != had) && other->solid && !other->gone
			&& (again || !passesThrough(piece->type, other->type))) {
			meeting.other = other;

			for (int way = 0; way < 2; way++) {
				if (!meeting.near(way && !again))
					continue;

				if (way ? meetCorners(meeting) : meetSides(meeting)) {
					met = true;
					meeting.move = angleOf(piece->lastX - piece->x, piece->y - piece->lastY);
				}
			}
		}

		other = again ? first(kWhichBoth) : after(other, kWhichBoth);
		again = false;
	}

	if (!met)
		piece->hit = nullptr;
	else if (meeting.goesOn(piece->hitAngle))
		piece->resting = true;

	return met;
}

int Simulation::contactSlope(const Piece *piece) const {
	int angle = piece->hitAngle;

	// On the flat with nothing under one end, it is slipping off the corner.
	if (angle == 0 || angle == wrap(kFlatCeiling)) {
		if (!piece->heldLeft)
			angle += kCornerSlope;
		else if (!piece->heldRight)
			angle -= kCornerSlope;
	}

	return wrap(angle);
}

static int fineEdge(int place, bool far) {
	return far ? (place + 1) * kFraction - 1 : place * kFraction;
}

void Simulation::rest(Piece *piece) {
	const Piece *const other = piece->hit;
	const int slope = contactSlope(piece);
	const bool belt = other->type == kPartConveyor && other->run;
	const int64 friction = belt ? 256 : MAX(materialOf(piece->type).friction, materialOf(other->type).friction);
	const int64 across = cosine(-slope);
	const int64 along = sine(-slope);
	const int64 weight = ABS(pullOn(piece));
	const int64 press = (weight * across) >> 14;
	const bool uphill = (piece->vx > 0 && slope > 0) || (piece->vx < 0 && slope < 0);
	const int64 climb = uphill ? ((piece->vx * along) >> 14) : 0;
	const int64 grip = ((ABS(press) + ABS(climb)) * friction) >> 8;
	const int loss = piece->drags ? kDraggingLoss : kRollingLoss;
	const int drag = (int)ABS((grip * across) >> 14) + loss;

	piece->vx += (int)((((weight * along) >> 14) * ABS(across)) >> 14);
	piece->vx = towardsZero(piece->vx, drag);

	const bool under = wrap(slope + 0x4000) < 0;

	piece->vy = (int)(((under ? -piece->vx : piece->vx) * along) >> 14);
	limitSpeed(piece);
	piece->fineY = fineEdge(piece->y, pullOn(piece) >= 0);
}

void Simulation::thud(const Piece *piece) {
	if (piece->type == kPartBowlingBall && ABS(piece->vx) + ABS(piece->vy) > kLoudLanding)
		requestSound(kSoundThud);
}

void Simulation::bounce(Piece *piece) {
	const int slope = contactSlope(piece);
	int spring = MIN(materialOf(piece->type).bounce, materialOf(piece->hit->type).bounce);

	// A super ball comes off anything that is not soft faster than it went in.
	if (piece->type == kPartSuperBall && spring >= 0x80)
		spring = materialOf(piece->type).bounce;

	thud(piece);
	rotate(piece->vx, piece->vy, slope);
	piece->vy = (piece->type == kPartEightBall) ? -piece->vy
		: towardsZero(-((piece->vy * spring) >> 8), kDeadBounce);
	rotate(piece->vx, piece->vy, -slope);

	piece->fineX = fineEdge(piece->x, piece->vx >= 0);
	piece->fineY = fineEdge(piece->y, pullOn(piece) >= 0);
	limitSpeed(piece);
}

void Simulation::knock(Piece *piece) {
	Piece *const other = piece->hit;
	const int angle = wrap(angleBetween(piece, other) - 0x4000);
	const int64 massA = materialOf(piece->type).mass;
	const int64 massB = materialOf(other->type).mass;

	thud(piece);
	piece->knocked = other->knocked = true;

	rotate(piece->vx, piece->vy, angle);
	rotate(other->vx, other->vy, angle);

	const int64 speedA = piece->vx;
	const int64 speedB = other->vx;

	piece->vx = (int)((massA * speedA + 2 * massB * speedB - massB * speedA) / (massA + massB));
	other->vx = (int)((2 * massA * speedA + massB * speedB - massA * speedB) / (massA + massB));

	rotate(piece->vx, piece->vy, -angle);
	rotate(other->vx, other->vy, -angle);

	piece->vx >>= 1;
	piece->vy >>= 1;
	other->vx >>= 1;
	other->vy >>= 1;

	// Two things all but still would lean on each other for ever.
	bool push = piece->resting || (ABS(piece->vx) < kSluggish && ABS(other->vx) < kSluggish);

	if (_evenMore && ABS(piece->vx) > ABS(piece->vy))
		push = false;

	if (push || piece->riding) {
		const int harder = _evenMore ? kPushHarder : kPushApart;
		const int apart = (piece->middleX() < other->middleX()) ? -harder : harder;

		piece->vx = (apart < 0) ? MIN(piece->vx, apart) : MAX(piece->vx, apart);

		if (!piece->riding)
			other->vx = (apart < 0) ? MAX(other->vx, -apart) : MIN(other->vx, -apart);
	}

	limitSpeed(piece);
	limitSpeed(other);

	piece->fineX = fineEdge(piece->x, piece->vx >= 0);
	piece->fineY = fineEdge(piece->y, pullOn(piece) >= 0);
	other->fineX = fineEdge(other->x, other->vx >= 0);
	other->fineY = fineEdge(other->y, pullOn(other) >= 0);
}

void Simulation::findRiders(Piece *bucket) {
	const int left = bucket->lastX + kBucketWall;
	const int right = left + kBucketMouth;

	bucket->near = nullptr;

	for (Piece *piece = _loose; piece; piece = piece->next) {
		if (piece == bucket || piece->gone || piece->type == kPartBirdcage)
			continue;

		const int middle = piece->lastX + piece->width / 2;
		const int bottom = piece->lastY + piece->height - ((_evenMore && piece->type == kPartRocket) ? 12 : 0);
		const int deepest = bucket->lastY + bucket->height + (_evenMore ? 4 : 0);

		if (middle <= left || middle >= right)
			continue;

		if ((piece->hit == bucket && piece->vy > 0)
			|| (bottom > bucket->lastY + kBucketDepth && bottom < deepest)) {
			piece->near = bucket->near;
			bucket->near = piece;
			piece->riding = true;
			piece->vx = bucket->vx;
			piece->vy = bucket->vy;

			// The later game writes over how long it has been at things as well.
			if (_evenMore)
				piece->counter = bucket->y + kBucketDepth;
		}
	}
}

void Simulation::loadBucket(Piece *bucket) const {
	for (const Piece *piece = bucket->near; piece; piece = piece->near)
		bucket->mass = MIN(bucket->mass + piece->mass, kHeaviest);
}

void Simulation::carryRiders(Piece *bucket) {
	const int dx = bucket->x - bucket->lastX;
	const int dy = bucket->y - bucket->lastY;

	if (!dx && !dy)
		return;

	for (Piece *piece = bucket->near; piece; piece = piece->near) {
		setAcross(piece, piece->x + dx);
		setDown(piece, piece->y + dy);
		place(piece);
	}
}

static int runLength(int dx, int dy) {
	const int longer = MAX(ABS(dx), ABS(dy));
	const int shorter = MIN(ABS(dx), ABS(dy));

	return longer + (shorter >> 2) + (shorter >> 3);
}

/** Which of the ropes on a part goes to another first, or -1. */
static int linkTo(const Piece *piece, const Piece *to) {
	return (piece->link[0] == to) ? 0 : (piece->link[1] == to) ? 1 : -1;
}

/** Where a rope passes over a pulley, on one side of it or the other. */
static int pulleyX(const Piece *pulley, int side) {
	return pulley->x + pulley->tieX[side];
}

static int pulleyY(const Piece *pulley, int side) {
	return pulley->y + pulley->tieY[side];
}

void Simulation::noteEnds(RunningRope *rope) const {
	for (int end = 0; end < 2; end++) {
		rope->x[end] = rope->end[end]->drawX + rope->end[end]->tieX[rope->slot[end]];
		rope->y[end] = rope->end[end]->drawY + rope->end[end]->tieY[rope->slot[end]];
	}
}

int Simulation::notedRun(const RunningRope *rope, int end) const {
	const Piece *const next = rope->end[end]->link[rope->slot[end]];

	if (!next)
		return 0;

	if (next == rope->end[1 - end])
		return runLength(rope->x[end] - rope->x[1 - end], rope->y[end] - rope->y[1 - end]);

	return runLength(rope->x[end] - pulleyX(next, end), rope->y[end] - pulleyY(next, end));
}

void Simulation::tieLengths(RunningRope *rope) const {
	noteEnds(rope);
	rope->allowed[0] = notedRun(rope, 0);
	rope->allowed[1] = notedRun(rope, 1);
}

int Simulation::ropeRun(const RunningRope *rope, int end, int &dx, int &dy) const {
	const Piece *const piece = rope->end[end];
	const Piece *const next = piece->link[rope->slot[end]];
	const int side = MAX(linkTo(next, piece), 0);

	dx = piece->drawX + piece->tieX[rope->slot[end]];
	dy = piece->drawY + piece->tieY[rope->slot[end]];

	if (next->type == kPartPulley) {
		dx -= pulleyX(next, 1 - side);
		dy -= pulleyY(next, 1 - side);
	} else {
		dx -= next->drawX + next->tieX[side];
		dy -= next->drawY + next->tieY[side];
	}

	return runLength(dx, dy);
}

int Simulation::ropeEffect(const RunningRope *rope, int end, bool down) const {
	const int other = 1 - end;
	const Piece *const next = rope->end[end]->link[rope->slot[end]];
	const Piece *const last = rope->end[other]->link[rope->slot[other]];
	const bool straight = next == rope->end[other];
	const int nextY = straight ? rope->y[other] : pulleyY(next, other);
	const int lastX = straight ? rope->x[end] : pulleyX(last, end);
	const int lastY = straight ? rope->y[end] : pulleyY(last, end);

	if (down ? (rope->y[end] < nextY) : (rope->y[end] > nextY))
		return kRopeSlack;

	const int sideways = (rope->x[other] > lastX) ? kRopeLeft : kRopeRight;

	if (down)
		return sideways | ((rope->y[other] < lastY) ? kRopeDown : kRopeUp);

	return sideways | ((rope->y[other] > lastY) ? kRopeUp : kRopeDown);
}

bool Simulation::queueTipping(Piece *teeter, int force) {
	uint at = 0;

	for (uint i = 0; i < _tipping.size(); i++) {
		if (_tipping[i].piece == teeter && _tipping[i].force >= force)
			return false;
	}

	// The one in front stays there when another is hit just as hard, but the
	// rest let the newcomer by.
	if (!_tipping.empty() && _tipping[0].force >= force) {
		for (at = 1; at < _tipping.size() && _tipping[at].force > force; at++)
			;
	}

	_tipping.insert_at(at, Tipping(teeter, force));
	return true;
}

/** Which way a pull on one end of a see-saw tips it, or 0 if it is there already. */
static int tippedBy(const Piece *teeter, int slot, bool down) {
	const int way = (down == (slot == 0)) ? -1 : 1;

	return (teeter->picture == ((way < 0) ? kTeeterLeftDown : kTeeterRightDown)) ? 0 : way;
}

bool Simulation::teeterHeld(Piece *from, Piece *teeter, int trying, int mass, int force) {
	if (teeter->held)
		return true;

	bool held = false;

	teeter->asked = true;

	for (int i = 0; i < 2 && !held; i++) {
		RunningRope *const rope = teeter->rope[i];

		if (!rope)
			continue;

		const int end = (rope->end[0] == teeter) ? 0 : 1;
		Piece *const other = rope->end[1 - end];

		if (other == from)
			continue;

		const bool down = (teeter->run > 0) == (rope->slot[end] != 0);

		held = tug(teeter, other, rope->slot[1 - end], ropeEffect(rope, end, down) | trying, mass, force);
	}

	teeter->asked = false;
	return held;
}

bool Simulation::tugTeeter(Piece *from, Piece *teeter, int slot, int effect, int mass, int force) {
	RunningRope *const rope = teeter->rope[slot];
	const bool trying = (effect & kRopeTrying) != 0;
	const int way = effect & (kRopeSlack | kRopeUp | kRopeDown);

	// What was let out has to be taken up again first.
	if (way != kRopeSlack && rope->slack) {
		if (!trying)
			rope->slack--;

		return false;
	}

	if (way != kRopeSlack) {
		const int run = teeter->run;
		const int tips = tippedBy(teeter, slot, way == kRopeDown);
		bool held = !tips;

		if (!held && teeter->asked) {
			// See-saws tied in a ring come back to where the pull began. It
			// goes round if that is the way this one is going already.
			held = tips != run;
		} else if (!held) {
			teeter->run = tips;
			held = teeterHeld(from, teeter, effect & kRopeTrying, mass, force);

			if (trying)
				teeter->run = run;
			else if (!held)
				teeter->freed = true;
		}

		if (held)
			teeter->held = true;
	}

	if (teeter->held)
		return true;

	if (way == kRopeSlack && !trying)
		rope->slack++;

	return false;
}

bool Simulation::tug(Piece *from, Piece *piece, int slot, int effect, int mass, int force) {
	const bool trying = (effect & kRopeTrying) != 0;
	const int way = effect & (kRopeUp | kRopeDown);

	switch (piece->type) {
	case kPartTeeter:
		return tugTeeter(from, piece, slot, effect, mass, force);

	case kPartBalloon:
	case kPartBucket:
	case kPartBirdcage:
	case kPartCredit:
		if (effect == kRopeSlack) {
			piece->rope[0]->slack++;
			return false;
		}

		// A see-saw has only to match what hangs from it; anything else has
		// to be twice as strong.
		if (((from->type == kPartTeeter) ? piece->force : 2 * (int64)piece->force) > force)
			return true;

		if (piece->type == kPartBirdcage && effect == kRopeUp) {
			piece->y -= kBirdcageJump;
			piece->run++;
			place(piece);
		}

		return false;

	case kPartPistol: {
		const int fires = piece->turned ? kRopeRight : kRopeLeft;
		const int sideways = effect & (kRopeLeft | kRopeRight);

		if (effect == kRopeSlack) {
			piece->rope[0]->slack++;
			return false;
		}

		if (sideways && (sideways != fires || piece->run))
			return true;

		if (sideways && !trying)
			piece->run = 1;

		return false;
	}

	case kPartPlunger:
	case kPartBulb:
	case kPartMonkey: {
		if (effect == kRopeSlack) {
			piece->rope[0]->slack++;
			return false;
		}

		const bool spent = (piece->type == kPartPlunger) ? piece->picture == 2
			: piece->run || (piece->type == kPartMonkey && piece->picture >= 9);

		if (way == kRopeUp || (way == kRopeDown && spent))
			return true;

		if (way != kRopeDown || trying || piece->run)
			return false;

		if (piece->type == kPartMonkey) {
			if (piece->picture >= 5 && piece->picture <= 8)
				piece->picture += 4;
			else
				startMonkey(piece);
		} else {
			if (piece->type == kPartBulb)
				requestSound(kSoundSwitch);

			piece->run = 1;
		}

		return false;
	}

	default:
		// A hook, say, has nothing to give and does not mind.
		return false;
	}
}

void Simulation::slipOffPulley(RunningRope *rope, int end, int &missing) {
	// A loose end being drawn in goes over the pulley it hung from.
	Piece *const loose = rope->end[end];
	const int other = 1 - end;

	rope->allowed[end] -= missing;

	if (rope->allowed[end] < 0) {
		Piece *const pulley = loose->link[rope->slot[end]];

		missing += rope->allowed[end];

		if (pulley && pulley->type == kPartPulley) {
			Piece *const next = pulley->link[end];
			const int side = MAX(linkTo(next, pulley), 0);

			loose->link[rope->slot[end]] = next;
			next->link[side] = loose;
			pulley->link[0] = pulley->link[1] = nullptr;
			rope->allowed[end] = notedRun(rope, end);
		}
	}

	rope->allowed[other] += missing;
}

bool Simulation::pullRope(Piece *piece) {
	RunningRope *const rope = piece->rope[0];
	const int end = (rope->end[0] == piece) ? 0 : 1;
	Piece *const other = rope->end[1 - end];
	const int went = (piece->y > piece->lastY) - (piece->y < piece->lastY);
	const bool ofRope = piece->type == kPartLooseEnd;
	int &mine = rope->allowed[end];
	int &theirs = rope->allowed[1 - end];
	int dx, dy, unusedX, unusedY;

	if (!piece->link[0] || !other->link[rope->slot[1 - end]])
		return false;

	const bool overPulley = piece->link[0]->type == kPartPulley;
	int spare = theirs - ropeRun(rope, 1 - end, unusedX, unusedY);
	const int run = ropeRun(rope, end, dx, dy);
	int missing = run - mine;

	// Whatever the other end is not using is there for this one to have.
	if (!ofRope && missing > 0 && spare > 0) {
		const int taken = MIN(missing, spare);

		missing -= taken;
		mine = run - missing;
		theirs -= taken;
	}

	// The heavier of the two draws the lighter one in after it.
	if (missing > 0 && other->loose && other->type != kPartLooseEnd && !ofRope && piece->mass > other->mass) {
		const int64 pull = (int64)missing * (piece->mass - other->mass) + piece->mass;
		int drawn = MIN<int>(MAX<int>((int)(pull / piece->mass), 1), ABS(theirs));

		if (drawn) {
			theirs -= drawn;
			pullRope(other);

			other->resting = other->metFixed = other->metLoose = other->knocked = false;
			findContact(other);

			// It may not have been able to come all that way.
			const int left = ropeRun(rope, 1 - end, unusedX, unusedY) - theirs;

			theirs += left;
			drawn -= left;

			if (drawn) {
				mine += drawn;
				missing = run - mine;
			}
		}
	}

	if (missing <= 0)
		return false;

	if (other->type == kPartLooseEnd && !ofRope) {
		if (overPulley)
			slipOffPulley(rope, 1 - end, missing);

		return false;
	}

	// The rest it cannot have, so it is brought back to where its rope ends.
	setAcross(piece, piece->x + dx * mine / run - dx);
	setDown(piece, piece->y + dy * mine / run - dy);
	place(piece);

	piece->vx = (int16)((piece->x - piece->lastX) * kFraction);
	limitSpeed(piece);

	if (piece->x == piece->lastX)
		piece->vy = 0;

	if (ofRope || !went)
		return true;

	const int effect = ropeEffect(rope, end, went > 0);

	if (other->type == kPartTeeter) {
		const int tips = tippedBy(other, rope->slot[1 - end], (effect & kRopeDown) != 0);

		if (queueTipping(other, piece->force)) {
			other->run = tips;
			other->force = piece->force;
		}
	} else {
		tug(piece, other, 0, effect, materialOf(piece->type).mass, piece->force);
	}

	return true;
}

} // End of namespace Tim
