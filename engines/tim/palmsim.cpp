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

#include "common/algorithm.h"
#include "common/endian.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "tim/palmsim.h"

namespace Tim {

const PalmKind kPalmToolbar[kPalmKindCount] = {
	kPalmBall, kPalmBricks, kPalmConveyor, kPalmPulley, kPalmFlashlight, kPalmMagnifier, kPalmCandle,
	kPalmRocket, kPalmSolarCell, kPalmOutlet, kPalmBulb, kPalmMotor, kPalmGenerator, kPalmFan
};

/** The board is this wide and high, in sixteenths of a pixel. */
static const int kBoardLimit = 160 * 16;

/** How fast a sideways push off an edge is. */
static const int kSlide = 8;

static const int kGravity = 4;
static const int kThrust = 8;
static const int kFuseLength = 6;

/** What is lost of the speed when a ball bounces, out of 256. */
static const int kBallLoss = 64;

/** How strong a belt and a fan are. */
static const int kTurning = 16;
static const int kWind = 24;

/** How long a pulley turns after something hits it. */
static const int kPulleySpin = 64;

/** How many steps it takes for what turns to be back where it was. */
static const int kPhases = 16;

/** Connections in a circle would never end. */
static const int kMostConnections = 64;

// What there is to bump into of each part. It is not the same as the pictures
// of them, which have holes. The leftmost pixel is the highest bit.
static const uint16 kBallShape[] = {0x3c00, 0x7e00, 0xff00, 0xff00, 0xff00, 0xff00, 0x7e00, 0x3c00};
static const uint16 kFullShape[] = {
	0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff,
	0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff
};
static const uint16 kFlashlightRight[] = {0x000f, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0x000f};
static const uint16 kFlashlightLeft[] = {0xf000, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xf000};
static const uint16 kMagnifierShape[] = {
	0xf000, 0xf000, 0xf000, 0xf000, 0xf000, 0xf000, 0xf000, 0xf000,
	0x6000, 0x6000, 0x6000, 0x6000, 0x6000, 0x6000, 0x6000, 0x6000
};
static const uint16 kCandleShape[] = {
	0x0e00, 0x0e00, 0x0e00, 0x0e00, 0x0e00, 0x0e00, 0x0e00, 0x0ff0, 0x0ff0, 0x0ff0, 0x7fe0, 0xffc0
};
static const uint16 kRocketShape[] = {
	0x1000, 0x1000, 0x3800, 0x3800, 0x7c00, 0x7c00, 0x7c00, 0x07c0,
	0x07c0, 0x07c0, 0x07c0, 0xfe00, 0xfe00, 0xfe00, 0xfe00, 0xfe00
};
static const uint16 kMotorShape[] = {
	0x3ffe, 0x7fff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0x7fff, 0x7fff
};
static const uint16 kGeneratorShape[] = {
	0x7ffc, 0xfffe, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff
};
static const uint16 kFanRight[] = {
	0x01e0, 0x03f0, 0x7ff0, 0xfff0, 0xfff0, 0xfff0, 0x7ff0, 0x0ff0, 0x0ff0, 0x1f00, 0x7f00, 0x0000
};
static const uint16 kFanLeft[] = {
	0x7800, 0xfc00, 0xffe0, 0xfff0, 0xfff0, 0xfff0, 0xffe0, 0xff00, 0x7f00, 0x0f80, 0x0fe0, 0x0000
};
static const uint16 kBulbShape[] = {
	0x0000, 0x1e00, 0x3f00, 0x7f80, 0x7f80, 0x7f80, 0x7f80, 0x7f80,
	0x3f00, 0x1e00, 0x1e00, 0x1e00, 0x3f00, 0x3f00, 0x7f80, 0xffc0
};

static const PalmTraits kKinds[kPalmKindCount] = {
	{kPalmMoves | kPalmReaches | kPalmLight, 4, 8, 8, 0, 0, 0, 0, {kBallShape, kBallShape}, 8, 5010, 5000},
	{kPalmSnaps, 1, 32, 8, 0, 0, 0, 0, {kFullShape, kFullShape}, 32, 5050, 5040},
	{kPalmTakesBelt | kPalmGoals | kPalmSnaps, 2, 32, 8, 11, 3, 0, 0, {kFullShape, kFullShape}, 32, 5280, 5240},
	{kPalmHasBelt | kPalmFlips | kPalmGoals | kPalmSnaps, 10, 16, 8, 11, 3, 0, 0, {kFullShape, kFullShape}, 16, 5290, 5300},
	{kPalmFlips | kPalmShines | kPalmGoals, 9, 16, 8, 0, 0, 0, 0, {kFlashlightRight, kFlashlightLeft}, 16, 5340, 5350},
	{kPalmTakesLight | kPalmBurns | kPalmReaches, 9, 4, 16, 0, 0, 0, 0, {kMagnifierShape, kMagnifierShape}, 4, 5380, 5390},
	{kPalmMoves | kPalmReaches | kPalmLight | kPalmHasFuse | kPalmBurns | kPalmGoals, 4, 12, 12, 0, 0, 5, -4, {kCandleShape, kCandleShape}, 12, 5400, 5410},
	{kPalmMoves | kPalmReaches | kPalmLight | kPalmHasFuse | kPalmGoals, 4, 8, 16, 0, 0, 3, 24, {kRocketShape, kRocketShape}, 16, 5450, 5460},
	{kPalmFlips | kPalmPowers | kPalmGoals, 3, 18, 12, 0, 0, 0, 0, {kFullShape, kFullShape}, 18, 5500, 5510},
	{kPalmFlips | kPalmHasBelt | kPalmPlugs | kPalmGoals, 10, 16, 10, 4, 4, 0, 0, {kMotorShape, kMotorShape}, 16, 5550, 5560},
	{kPalmTakesBelt | kPalmPowers | kPalmGoals, 2, 16, 12, 3, 8, 0, 0, {kGeneratorShape, kGeneratorShape}, 16, 5600, 5610},
	{kPalmFlips | kPalmPlugs | kPalmBlows | kPalmReaches | kPalmGoals, 2, 12, 12, 0, 0, 0, 0, {kFanRight, kFanLeft}, 12, 5650, 5660},
	{kPalmFlips | kPalmTakesLight | kPalmPowers | kPalmGoals, 1, 24, 12, 0, 0, 0, 0, {kFullShape, kFullShape}, 12, 5700, 5710},
	{kPalmPlugs | kPalmShines | kPalmReaches | kPalmGoals, 3, 10, 16, 0, 0, 0, 0, {kBulbShape, kBulbShape}, 16, 5730, 5740}
};

static int distance(int x1, int y1, int x2, int y2) {
	const int dx = ABS(x2 - x1), dy = ABS(y2 - y1), least = MIN(dx, dy);

	return dx + dy - (least >> 1) - (least >> 2) - (least >> 4);
}

/** Multiply as the original does, which lets it run over. */
static int32 times(int32 a, int32 b) {
	return (int32)((uint32)a * (uint32)b);
}

PalmPart::PalmPart(PalmKind k) : kind(k), facing(0), fixed(false), goal(false), reached(false), lit(false),
								 lastX(0), lastY(0), phase(0), countdown(0), source(nullptr) {
	const PalmTraits &t = traits();

	width = t.width;
	height = t.height;
	colliding = ticking = has(kPalmMoves);
	fuse = has(kPalmHasFuse);
	out[0] = out[1] = nullptr;
	Common::fill(covered, covered + 4, false);
	Common::fill(belt, belt + 8, 0);
	place(0, 0);
	face(0);
}

const PalmTraits &PalmPart::traits() const {
	return kKinds[kind];
}

void PalmPart::place(int newX, int newY) {
	if (has(kPalmSnaps)) {
		newX &= ~15;
		newY &= ~7;
	}

	pos = home = Common::Point(newX, newY);
	x = pos.x * 16;
	y = pos.y * 16;
	speedX = speedY = level = 0;
}

void PalmPart::move(int newX, int newY) {
	x = newX;
	y = newY;
	pos = Common::Point(x >> 4, y >> 4);
}

void PalmPart::face(uint newFacing) {
	switch (kind) {
	case kPalmFan:
	case kPalmSolarCell:
	case kPalmMotor:
	case kPalmPulley:
		facing = newFacing > 1 ? 0 : newFacing;
		break;
	default:
		facing = newFacing;
		break;
	}

	if (kind == kPalmFan)
		phase = 0;
	else if (has(kPalmHasBelt))
		phase = facing ? kPhases / 2 : 0;
}

void PalmPart::turn() {
	if (has(kPalmFlips))
		face(facing ? 0 : 1);
}

void PalmPart::stop() {
	reached = false;

	if (has(kPalmMoves)) {
		colliding = ticking = true;
		fuse = has(kPalmHasFuse);
		lit = false;
		countdown = 0;
	} else {
		ticking = false;
	}

	if (has(kPalmTakesBelt))
		phase = 0;
	else if (has(kPalmHasBelt) || kind == kPalmFan)
		face(facing);

	place(home.x, home.y);
}

void PalmPart::limitSpeed() {
	const int limit = width * 8 - 1;

	speedY = CLIP<int>(speedY, -limit, limit);
	speedX = CLIP<int>(speedX, -limit, limit);
}

void PalmPart::fall(bool rocket) {
	const int w = width * 16, h = (kind == kPalmBall ? width : height) * 16;

	if (x < -w || x > w + kBoardLimit || y > h + kBoardLimit || (rocket && y < -2 * h)) {
		ticking = colliding = false;
		return;
	}

	if (rocket && lit)
		speedY -= kThrust;
	speedY += kGravity;

	limitSpeed();
	lastX = x;
	lastY = y;
	move((int16)(x + speedX), (int16)(y + speedY));

	if (!has(kPalmHasFuse) || !countdown || --countdown)
		return;

	lit = reached = true;
	fuse = false;
	if (source)
		source->disconnect(*this);
	if (kind == kPalmCandle && out[0])
		out[0]->setLevel(1);
}

void PalmPart::tick() {
	switch (kind) {
	case kPalmBall:
	case kPalmCandle:
		fall(false);
		break;
	case kPalmRocket:
		fall(true);
		break;
	case kPalmFan:
		phase = (phase + 1) % 8;
		break;
	case kPalmMotor:
	case kPalmPulley:
		phase = (phase + (facing ? kPhases - 1 : 1)) % kPhases;
		if (kind == kPalmPulley && !--countdown)
			setLevel(0);
		break;
	case kPalmGenerator:
	case kPalmConveyor:
		phase = (phase + (level > 0 ? 1 : kPhases - 1)) % kPhases;
		break;
	default:
		break;
	}
}

void PalmPart::setLevel(int newLevel, int depth) {
	if (depth > kMostConnections)
		return;

	switch (kind) {
	case kPalmCandle:
	case kPalmRocket:
		if (lit)
			return;
		level = newLevel;
		if (!level)
			countdown = 0;
		else if (!countdown)
			countdown = kFuseLength;
		return;

	case kPalmMagnifier:
		level = newLevel;
		if (out[0]) {
			// It only burns on the side away from the light.
			const int at = (out[0]->x >> 4) + out[0]->traits().fuseX;

			if ((level > 0 && at < pos.x) || (level < 0 && at > pos.x))
				newLevel = 0;
			out[0]->setLevel(newLevel, depth + 1);
		}
		return;

	case kPalmFan:
	case kPalmMotor:
	case kPalmPulley:
		countdown = newLevel;
		if (newLevel)
			newLevel = facing ? -kTurning : kTurning;
		break;

	case kPalmFlashlight:
		if (facing)
			newLevel = -newLevel;
		break;

	case kPalmGenerator:
	case kPalmSolarCell:
		newLevel = ABS(newLevel);
		break;

	default:
		break;
	}

	level = newLevel;

	if (has(kPalmTakesBelt) || has(kPalmHasBelt) || kind == kPalmFan)
		ticking = level != 0;
	if (level && (has(kPalmGoals)))
		reached = true;

	if (kind == kPalmBulb) {
		for (int i = 0; i < 2; i++) {
			if (out[i])
				out[i]->setLevel(x > out[i]->x ? -level : level, depth + 1);
		}
	} else if (out[0] && kind != kPalmConveyor) {
		out[0]->setLevel(level, depth + 1);
	}
}

// What bumps into what

bool PalmPart::touches(const PalmPart &other) const {
	if (width / 2 + other.width / 2 <= ABS((pos.x + width / 2) - (other.pos.x + other.width / 2)) ||
		height / 2 + other.height / 2 <= ABS((pos.y + height / 2) - (other.pos.y + other.height / 2)))
		return false;

	const PalmPart &left = pos.x < other.pos.x ? *this : other;
	const PalmPart &right = pos.x < other.pos.x ? other : *this;
	const int across = right.pos.x - left.pos.x;

	if (across >= 32)
		return false;

	const int top = MAX(left.pos.y, right.pos.y);
	const int bottom = MIN(left.pos.y + left.height, right.pos.y + right.height);

	for (int row = top; row < bottom; row++) {
		if (left.row(row - left.pos.y) << across & right.row(row - right.pos.y))
			return true;
	}

	return false;
}

uint32 PalmPart::row(int at) const {
	const PalmTraits &t = traits();

	if (at < 0 || at >= t.height)
		return 0;

	if (kind == kPalmConveyor) {
		// With its corners cut off.
		static const uint32 kConveyorRows[] = {
			0x3ffffffc, 0x7ffffffe, 0xffffffff, 0xffffffff, 0xffffffff, 0xfffffffe, 0x7ffffffe, 0x3ffffffc
		};
		return kConveyorRows[at];
	}

	const uint32 bits = shape()[at];

	return (bits << 16 | (t.shapeWidth > 16 ? bits : 0)) & (0xffffffffU << (32 - t.shapeWidth));
}

void PalmPart::cover(PalmPart &other) {
	if (!has(kPalmSnaps) || !other.has(kPalmSnaps))
		return;

	// Pulleys only go along with the others side by side.
	const bool stacks = (kind == kPalmPulley) == (other.kind == kPalmPulley);
	const Common::Rect a = box(), b = other.box();

	if (stacks && a.left == b.left && b.top == a.bottom)
		covered[kPalmBottom] = other.covered[kPalmTop] = true;
	if (stacks && a.left == b.left && a.top == b.bottom)
		covered[kPalmTop] = other.covered[kPalmBottom] = true;
	if (a.top == b.top && a.left == b.right)
		covered[kPalmLeft] = other.covered[kPalmRight] = true;
	if (a.top == b.top && b.left == a.right)
		covered[kPalmRight] = other.covered[kPalmLeft] = true;
}

/**
 * Where a part is to come from, seen from the other: 0 is over its left
 * corner, and it goes on clockwise from there to its left side, which is 7.
 */
int PalmPart::zoneOf(const PalmPart &other, int halfHeight) const {
	const int half = width * 8;
	const int cx = x + half, cy = y + halfHeight, lastY2 = lastY + halfHeight;
	const int left = other.x, top = other.y;
	const int right = left + other.width * 16, bottom = top + other.height * 16;
	const bool within = cx >= left && cx <= right;

	if (cx < left && cy < top)
		return 0;
	if (within && lastY2 < top)
		return 1;
	if (cx > right && cy < top)
		return 2;
	if (cx > right && cy >= top && cy <= bottom)
		return 3;
	if (cx > right && cy > bottom)
		return 4;
	if (within && lastY2 > bottom)
		return 5;
	if (cx < left && cy > bottom)
		return 6;

	return 7;
}

/** Which sides of the other part meet at each of the zones. */
static const PalmSide kZoneSides[8][2] = {
	{kPalmTop, kPalmLeft}, {kPalmTop, kPalmTop}, {kPalmTop, kPalmRight}, {kPalmRight, kPalmRight},
	{kPalmRight, kPalmBottom}, {kPalmBottom, kPalmBottom}, {kPalmLeft, kPalmBottom}, {kPalmLeft, kPalmLeft}
};

/** Bounce off a slope that goes @p dx and @p dy. */
void PalmPart::reflect(int dx, int dy) {
	const int length = distance(0, 0, -dy, dx);

	if (!length)
		return;

	const int32 nx = -dy * 16 / length, ny = dx * 16 / length;
	const int32 along = times(speedY, ny) + times(speedX, nx);
	const int32 newX = (-times(along, nx) >> 7) + speedX;
	const int32 newY = (-times(along, ny) >> 7) + speedY;

	move((int16)(x + newX), (int16)(y + newY));
	speedX = newX;
	speedY = (newY * 256 - kBallLoss * newY) >> 8;
}

/** What a ball does when it hits something. Returns where it did. */
int PalmPart::bounceOff(const PalmPart &other) {
	const int zone = zoneOf(other, width * 8);
	const int w = other.width * 16, h = other.height * 16;

	if (other.covered[kZoneSides[zone][0]] || other.covered[kZoneSides[zone][1]])
		return zone;

	switch (zone) {
	case 1:
		if (speedY < 0)
			return zone;
		reflect(w, 0);
		if (speedY > -kGravity) {
			move(x, other.y - height * 16);
			speedY = -kGravity;
		}
		break;
	case 3:
		if (speedX > 0)
			return zone;
		reflect(0, h);
		if (x < other.x + w)
			move(other.x + w, y);
		break;
	case 5:
		if (speedY > 0)
			return zone;
		reflect(w, 0);
		break;
	case 7:
		if (speedX < 0)
			return zone;
		reflect(0, h);
		if (x + width * 16 > other.x)
			move(other.x - width * 16, y);
		break;
	default: {
		const int awayX = zone == 2 || zone == 4 ? 1 : -1;
		const int awayY = zone < 4 ? -1 : 1;

		if (ABS(speedX) <= kSlide) {
			speedX += awayX * kSlide;
			speedY = -speedY;
		} else if (speedY) {
			const bool backX = speedX * awayX < 0, backY = speedY * awayY < 0;

			if (backX)
				speedX = -speedX;
			if (backY)
				speedY = -speedY;
		}
		return zone;
	}
	}

	if (speedX)
		speedX += speedX < 0 ? 1 : -1;

	return zone;
}

/** What the other things that fall do, which is not to bounce. */
int PalmPart::landOn(const PalmPart &other) {
	const int zone = zoneOf(other, height * 8);

	if (other.covered[kZoneSides[zone][0]] || other.covered[kZoneSides[zone][1]])
		return zone;

	switch (zone) {
	case 1:
		if (speedY < 0)
			break;
		speedY = 0;
		move(x, other.y - height * 16);
		speedX = ABS(speedX) > 1 ? speedX >> 1 : 0;
		break;
	case 3:
		if (speedX > 0)
			break;
		speedX = 0;
		if (x < other.x + other.width * 16)
			move(other.x + other.width * 16, y);
		break;
	case 5:
		if (speedY > 0)
			break;
		speedY = 0;
		move(x, other.y + other.height * 16);
		break;
	case 7:
		if (speedX < 0)
			break;
		speedX = 0;
		if (x + width * 16 > other.x)
			move(other.x - width * 16, y);
		break;
	default:
		speedY = 0;
		if (ABS(speedX) <= kSlide)
			speedX += zone == 2 || zone == 4 ? kSlide : -kSlide;
		break;
	}

	return zone;
}

/** Two balls, which hand their speed over to each other. */
void PalmPart::bounceTogether(PalmPart &other) {
	const int32 nx = (int16)(other.x - x) * 256 / 100, ny = (int16)(other.y - y) * 256 / 100;
	const int32 across = times(speedY, nx) - times(speedX, ny);
	const int32 along = times(speedY, ny) + times(speedX, nx);
	const int32 otherAcross = times(other.speedY, nx) - times(other.speedX, ny);
	const int32 otherAlong = times(other.speedY, ny) + times(other.speedX, nx);

	if (along <= otherAlong)
		return;

	const int32 newAlong = (int32)((uint32)times(otherAlong, 257) + (uint32)times(along, -255)) / 2 >> 8;
	const int32 newOther = (int32)((uint32)times(along, 257) - (uint32)times(otherAlong, -255)) / 2 >> 8;

	speedX = (times(newAlong, nx) - times(across, ny)) >> 16;
	speedY = (times(newAlong, ny) + times(across, nx)) >> 16;
	other.speedX = (times(newOther, nx) - times(otherAcross, ny)) >> 16;
	other.speedY = (times(newOther, ny) + times(otherAcross, nx)) >> 16;

	x += speedX;
	y += speedY;
	other.move((int16)(other.x + other.speedX), (int16)(other.y + other.speedY));
}

/** Don't stay standing on the tip of something. */
void PalmPart::slideOff(const PalmPart &other) {
	if (!speedX)
		speedX = pos.x > other.pos.x ? kSlide : -kSlide;
}

void PalmPart::collide(PalmPart &other, bool back) {
	const int middle = other.x + other.width * 8;
	const bool over = middle > x && middle < x + width * 16;

	switch (kind) {
	case kPalmBall:
	case kPalmCandle:
	case kPalmRocket: {
		if (other.kind == kPalmSolarCell)
			return;

		if (kind == kPalmBall && other.kind == kPalmBall) {
			bounceTogether(other);
			if (!speedX && speedY > 0)
				speedX = kSlide;
			return;
		}

		const int push = ABS(other.speedX);

		if (!back)
			other.collide(*this, true);
		if (other.kind == kPalmOutlet)
			return;

		const int zone = kind == kPalmBall ? bounceOff(other) : landOn(other);

		if (other.has(kPalmMoves)) {
			if (zone == 1)
				slideOff(other);
			else if (zone != 5)
				speedX += zone >= 2 && zone <= 4 ? push : -push;
		} else if (other.kind == kPalmBulb && zone == 1) {
			slideOff(other);
		}
		return;
	}

	case kPalmOutlet: {
		// Its switch goes to where it is hit.
		if (!other.has(kPalmMoves))
			return;

		const int left = x + 2 * 16, top = y + 2 * 16, center = top + 4 * 16;
		const int bottomOf = other.y + other.height * 16;

		if (other.x + other.width * 16 < left || other.x > left + 4 * 16)
			return;

		if (other.speedY > 0 && bottomOf > top && bottomOf < center)
			setLevel(facing ? 0 : 1);
		else if (other.speedY < 0 && other.y < top + 8 * 16 && other.y > center)
			setLevel(facing ? 1 : 0);
		return;
	}

	case kPalmFlashlight:
	case kPalmPulley:
		if (!other.has(kPalmMoves))
			return;
		if (over)
			setLevel(kind == kPalmPulley ? kPulleySpin : 1);
		break;

	case kPalmConveyor:
		if (!other.has(kPalmMoves))
			return;
		if (over && level)
			other.speedX = other.y < y ? level : -level;
		break;

	default:
		break;
	}

	if (!back)
		other.collide(*this, true);
}

// What is near of what

void PalmPart::disconnect(PalmPart &other) {
	for (int i = 0; i < 2; i++) {
		if (out[i] == &other)
			out[i] = nullptr;
	}
	if (other.source == this)
		other.source = nullptr;
}

void PalmPart::connect(PalmPart &other) {
	out[out[0] ? 1 : 0] = &other;
	other.source = this;
}

/** Where a part takes the light. */
Common::Rect PalmPart::lens() const {
	if (kind == kPalmMagnifier)
		return Common::Rect(pos.x, pos.y, pos.x + width, pos.y + 7);

	const int left = pos.x + (facing ? 12 : 0);

	return Common::Rect(left, pos.y, left + 12, pos.y + 12);
}

/** How far away from the light the other part is, and how far up or down. */
int PalmPart::gapTo(const PalmPart &other, int &off) const {
	const Common::Rect to = other.lens();
	const bool right = kind == kPalmBulb ? pos.x < to.left : !facing;

	off = ABS(to.top - pos.y);

	return right ? to.left - (pos.x + width) : pos.x - to.right;
}

void PalmPart::layBelt(const PalmPart &other) {
	const int x1 = (x >> 4) + traits().beltX, y1 = (y >> 4) + traits().beltY;
	const int x2 = (other.x >> 4) + other.traits().beltX, y2 = (other.y >> 4) + other.traits().beltY;
	const bool flat = ABS(x2 - x1) > ABS(y2 - y1);
	const int dx = flat ? 0 : 2, dy = flat ? 2 : 0;
	const int16 lines[8] = {
		(int16)(x1 + dx), (int16)(y1 + dy), (int16)(x2 + dx), (int16)(y2 + dy),
		(int16)(x1 - dx), (int16)(y1 - dy), (int16)(x2 - dx), (int16)(y2 - dy)
	};

	Common::copy(lines, lines + 8, belt);
}

void PalmPart::approach(PalmPart &other, bool back) {
	const Common::Point center(pos.x + width / 2, pos.y + height / 2);
	const Common::Point otherCenter(other.pos.x + other.width / 2, other.pos.y + other.height / 2);

	// The other one is asked first if it is it that does something.
	static const uint16 kAsked[kPalmKindCount] = {
		0xffff, 0xffff, kPalmHasBelt, 0, 0, kPalmShines, kPalmBurns | kPalmBlows, kPalmBurns | kPalmBlows,
		0, kPalmPowers, kPalmHasBelt, kPalmPowers, kPalmShines, kPalmPowers
	};

	if (!back && (kAsked[kind] == 0xffff || (other.traits().traits & kAsked[kind])))
		other.approach(*this, true);

	const bool connected = out[0] == &other || out[1] == &other;
	uint16 wanted = 0;
	bool stays = false, joins = false;

	switch (kind) {
	case kPalmBulb:
	case kPalmFlashlight: {
		if (!other.has(kPalmTakesLight))
			return;

		int off;
		const int gap = gapTo(other, off);
		const bool level2 = off <= (kind == kPalmBulb ? 4 : 2);

		wanted = kPalmTakesLight;
		stays = level2 && gap >= 0 && gap <= 8;
		joins = stays && gap > 0;
		break;
	}

	case kPalmOutlet:
	case kPalmGenerator:
	case kPalmSolarCell: {
		if (!other.has(kPalmPlugs))
			return;

		Common::Point from(pos.x + 11, center.y);

		if (kind == kPalmGenerator)
			from.y = pos.y + 4;
		else if (kind == kPalmSolarCell)
			from.x = facing ? pos.x + 6 : pos.x + width - 6;

		const int far = distance(from.x, from.y, otherCenter.x, otherCenter.y);

		wanted = kPalmPlugs;
		stays = far <= 32;
		joins = far <= 24;
		break;
	}

	case kPalmMotor:
	case kPalmPulley: {
		if (!other.has(kPalmTakesBelt))
			return;

		const int far = distance(center.x, center.y, otherCenter.x, otherCenter.y);

		wanted = kPalmTakesBelt;
		stays = far <= 48;
		joins = far <= 32;
		break;
	}

	case kPalmCandle:
	case kPalmMagnifier: {
		if (!other.has(kPalmHasFuse))
			return;

		const Common::Point at((other.x >> 4) + other.traits().fuseX, (other.y >> 4) + other.traits().fuseY);

		if (kind == kPalmCandle) {
			const int dx = ABS((x >> 4) + traits().fuseX - at.x), dy = ABS((y >> 4) + traits().fuseY - at.y);

			stays = dx <= 4 && dy <= 8;
			joins = dx <= 4 && dy < 8;
		} else {
			const int dx = ABS(at.x - center.x), dy = ABS(at.y - (pos.y + 4));

			stays = joins = dx >= 8 && dx <= 16 && dy <= 8;
		}
		wanted = kPalmHasFuse;
		break;
	}

	case kPalmFan: {
		if (!level || !other.has(kPalmLight))
			return;

		const int away = facing ? center.x - otherCenter.x : otherCenter.x - center.x;
		const int force = MAX(kWind - away - ABS(otherCenter.y - center.y), 0);

		if (away > 0)
			other.speedX += facing ? -force : force;
		return;
	}

	default:
		return;
	}

	if (connected) {
		if (!stays) {
			if (wanted == kPalmHasFuse)
				other.setLevel(0);
			disconnect(other);
		} else if (wanted == kPalmTakesBelt) {
			layBelt(other);
		}
		return;
	}

	// A bulb shines both ways, and the rest are for one at a time.
	if ((out[0] && (kind != kPalmBulb || out[1])) || other.source || !joins)
		return;
	if (wanted == kPalmHasFuse && !other.fuse)
		return;

	connect(other);

	if (wanted == kPalmTakesBelt)
		layBelt(other);
	else if (kind == kPalmCandle)
		other.setLevel(lit ? 1 : 0);
	else if (kind == kPalmMagnifier)
		setLevel(level);
}

// The machine

PalmMachine::PalmMachine() : _backdrop(1), _running(false) {
	Common::fill(_counts, _counts + kPalmKindCount, 0);
}

void PalmMachine::clear() {
	for (auto &part : _parts)
		delete part;

	_parts.clear();
	_movers.clear();
	_others.clear();
	_reachers.clear();
	_goals.clear();
	_running = false;
	Common::fill(_counts, _counts + kPalmKindCount, 0);
}

PalmPart *PalmMachine::add(PalmKind kind) {
	if (_parts.size() >= kMaxParts)
		return nullptr;

	_parts.push_back(new PalmPart(kind));

	return _parts.back();
}

void PalmMachine::remove(PalmPart *part) {
	for (uint i = 0; i < _parts.size(); i++) {
		if (_parts[i] != part) {
			_parts[i]->disconnect(*part);
			part->disconnect(*_parts[i]);
		}
	}

	for (uint i = 0; i < _parts.size(); i++) {
		if (_parts[i] == part) {
			_parts.remove_at(i);
			delete part;
			return;
		}
	}
}

void PalmMachine::restoreConnection(const byte *where, bool source) {
	for (auto &a : _parts) {
		if (a->pos != Common::Point(where[0], where[1]))
			continue;

		for (auto &b : _parts) {
			if (a == b || b->pos != Common::Point(where[2], where[3]))
				continue;

			if (source)
				b->connect(*a);
			else
				a->connect(*b);
			return;
		}
	}
}

bool PalmMachine::load(const Common::Array<byte> &data) {
	uint at = 0;
	PalmPart *part = nullptr;

	clear();
	_name = "<new puzzle>";
	_goal = "<puzzle goal>";
	_backdrop = 1;

	auto text = [&]() {
		Common::String s;
		while (at < data.size() && data[at])
			s += (char)data[at++];
		at++;
		return s;
	};

	while (at < data.size()) {
		const byte tag = data[at++];

		if (tag == 'N') {
			_name = text();
			continue;
		} else if (tag == 't') {
			_goal = text();
			continue;
		}

		uint length = 0;
		switch (tag) {
		case 'V':
		case 'B':
		case 'O':
			length = 1;
			break;
		case 'T':
			length = 2;
			break;
		case 'i':
		case 'o':
			length = 4;
			break;
		case 'G':
			length = 5;
			break;
		case 'f':
			length = 8;
			break;
		case 'F':
		case 'g':
			break;
		default:
			return true;
		}

		if (at + length > data.size())
			return true;

		const byte *values = length ? &data[at] : nullptr;
		at += length;

		switch (tag) {
		case 'V':
			if (values[0] != 1)
				return false;
			break;
		case 'B':
			_backdrop = values[0];
			break;
		case 'T':
			if (values[0] >= kPalmKindCount)
				return true;
			_counts[values[0]] = values[1];
			break;
		case 'G':
			if (values[0] >= kPalmKindCount)
				return true;
			part = add((PalmKind)values[0]);
			if (part) {
				part->width = values[3];
				part->height = values[4];
				part->place(values[1], values[2]);
			}
			break;
		case 'O':
			if (part)
				part->face(values[0]);
			break;
		case 'F':
			if (part)
				part->fixed = true;
			break;
		case 'g':
			if (part)
				part->goal = true;
			break;
		case 'f':
			for (int i = 0; part && i < 8; i++)
				part->belt[i] = values[i];
			break;
		default:
			restoreConnection(values, tag == 'i');
			break;
		}
	}

	return true;
}

Common::Array<byte> PalmMachine::save() const {
	Common::Array<byte> data;
	auto text = [&](byte tag, const Common::String &s) {
		data.push_back(tag);
		for (uint i = 0; i < s.size(); i++)
			data.push_back(s[i]);
		data.push_back(0);
	};

	data.push_back('V');
	data.push_back(1);
	text('N', _name);
	text('t', _goal);
	data.push_back('B');
	data.push_back(_backdrop);

	for (const auto &kind : kPalmToolbar) {
		if (_counts[kind]) {
			data.push_back('T');
			data.push_back(kind);
			data.push_back(_counts[kind]);
		}
	}

	for (const auto &part : _parts) {
		data.push_back('G');
		data.push_back(part->kind);
		data.push_back(part->pos.x);
		data.push_back(part->pos.y);
		data.push_back(part->width);
		data.push_back(part->height);
		if (part->facing) {
			data.push_back('O');
			data.push_back(part->facing);
		}
		if (part->has(kPalmGoals) && part->goal)
			data.push_back('g');
		if (part->fixed)
			data.push_back('F');
		if (part->has(kPalmHasBelt)) {
			data.push_back('f');
			for (int i = 0; i < 8; i++)
				data.push_back(part->belt[i]);
		}
	}

	// Each connection goes in only once, with whichever part comes first. What
	// may move finds its own again.
	Common::Array<const PalmPart *> done;
	auto known = [&](const PalmPart *part) {
		return Common::find(done.begin(), done.end(), part) != done.end();
	};
	auto connection = [&](byte tag, const PalmPart *a, const PalmPart *b) {
		data.push_back(tag);
		data.push_back(a->pos.x);
		data.push_back(a->pos.y);
		data.push_back(b->pos.x);
		data.push_back(b->pos.y);
	};

	for (const auto &part : _parts) {
		if (part->has(kPalmReaches))
			continue;
		if (part->source && !known(part->source))
			connection('i', part, part->source);
		for (int i = 0; i < 2; i++) {
			if (part->out[i] && !known(part->out[i]))
				connection('o', part, part->out[i]);
		}
		done.push_back(part);
	}

	return data;
}

void PalmMachine::connectParts() {
	for (uint i = 0; i < _parts.size(); i++) {
		for (uint j = i + 1; j < _parts.size(); j++)
			_parts[j]->approach(*_parts[i]);
	}
}

bool PalmMachine::findOverlaps(Common::Array<const PalmPart *> *overlaps) const {
	bool found = false;

	for (uint i = 0; i < _parts.size(); i++) {
		for (uint j = i + 1; j < _parts.size(); j++) {
			if (!_parts[j]->touches(*_parts[i]))
				continue;
			found = true;
			if (overlaps) {
				overlaps->push_back(_parts[i]);
				overlaps->push_back(_parts[j]);
			}
		}
	}

	return found;
}

bool PalmMachine::start() {
	if (findOverlaps())
		return false;

	_movers.clear();
	_others.clear();
	_reachers.clear();
	_goals.clear();

	for (auto &part : _parts) {
		Common::fill(part->covered, part->covered + 4, false);
		(part->colliding ? _movers : _others).push_back(part);
		if (part->has(kPalmReaches))
			_reachers.push_back(part);
		if (part->goal)
			_goals.push_back(part);
	}

	for (uint i = 0; i < _parts.size(); i++) {
		for (uint j = i + 1; j < _parts.size(); j++)
			_parts[i]->cover(*_parts[j]);
	}

	_running = true;

	return true;
}

void PalmMachine::stop() {
	for (auto &part : _parts)
		part->stop();

	_running = false;
}

bool PalmMachine::step() {
	if (!_running)
		return false;

	for (auto &part : _parts) {
		if (part->ticking)
			part->tick();
	}

	for (uint i = 0; i < _movers.size(); i++) {
		PalmPart &mover = *_movers[i];

		if (!mover.colliding)
			continue;

		for (auto &other : _others) {
			if (mover.touches(*other))
				mover.collide(*other);
		}

		for (uint j = i + 1; j < _movers.size(); j++) {
			if (_movers[j]->colliding && mover.touches(*_movers[j]))
				mover.collide(*_movers[j]);
		}
	}

	for (uint i = 0; i < _reachers.size(); i++) {
		for (uint j = i + 1; j < _reachers.size(); j++)
			_reachers[i]->approach(*_reachers[j]);
	}

	for (const auto &part : _goals) {
		if (!part->reached)
			return false;
	}

	return !_goals.empty();
}

} // End of namespace Tim
