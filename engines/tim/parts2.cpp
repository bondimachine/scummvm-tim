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
#include "tim/parts2.h"
#include "tim/sim2.h"

namespace Tim {

const LaterSimulation::Routines &LaterSimulation::routinesOf(uint16 type) const {
	static const struct {
		uint16 type;
		Routines routines;
	} kRoutines[] = {
	{0x00, {&LaterSimulation::alwaysHit, &LaterSimulation::workBall, &LaterSimulation::setUpBall, &LaterSimulation::gives}},
	{0x01, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpWall, &LaterSimulation::gives}},
	{0x02, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpRamp, &LaterSimulation::gives}},
	{0x03, {&LaterSimulation::hitTeeter, &LaterSimulation::workTeeter, &LaterSimulation::setUpTeeter, &LaterSimulation::pulledTeeter}},
	{0x04, {&LaterSimulation::hitBalloon, &LaterSimulation::workBalloon, &LaterSimulation::setUpBalloon, &LaterSimulation::heldByWeight}},
	{0x05, {&LaterSimulation::hitConveyor, &LaterSimulation::workConveyor, &LaterSimulation::setUpConveyor, &LaterSimulation::gives}},
	{0x06, {&LaterSimulation::hitMouseCage, &LaterSimulation::workMouseCage, &LaterSimulation::setUpMouseCage, &LaterSimulation::gives}},
	{0x09, {&LaterSimulation::alwaysHit, &LaterSimulation::workBall, &LaterSimulation::setUpBall, &LaterSimulation::gives}},
	{0x0b, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpCage, &LaterSimulation::pulledCage}},
	{0x0c, {&LaterSimulation::hitCat, &LaterSimulation::workCat, &LaterSimulation::setUpTurned, &LaterSimulation::gives}},
	{0x0d, {&LaterSimulation::alwaysHit, &LaterSimulation::workJack, &LaterSimulation::setUpJack, &LaterSimulation::gives}},
	{0x0e, {&LaterSimulation::hitGear, &LaterSimulation::workGear, &LaterSimulation::setUpGear, &LaterSimulation::gives}},
	{0x0f, {&LaterSimulation::hitBowl, &LaterSimulation::workBowl, &LaterSimulation::setUpPlain, &LaterSimulation::gives}},
	{0x10, {&LaterSimulation::hitBellows, &LaterSimulation::workBellows, &LaterSimulation::setUpBellows, &LaterSimulation::gives}},
	{0x11, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpBucket, &LaterSimulation::heldByWeight}},
	{0x12, {&LaterSimulation::alwaysHit, &LaterSimulation::workCannon, &LaterSimulation::setUpCannon, &LaterSimulation::gives}},
	{0x13, {&LaterSimulation::hitDynamite, &LaterSimulation::workDynamite, &LaterSimulation::setUpDynamite, &LaterSimulation::gives}},
	{0x14, {&LaterSimulation::hitBullet, &LaterSimulation::workBullet, &LaterSimulation::setUpTurned, &LaterSimulation::gives}},
	{0x15, {&LaterSimulation::hitOutlet, &LaterSimulation::workOutlet, &LaterSimulation::setUpOutlet, &LaterSimulation::gives}},
	{0x16, {&LaterSimulation::hitDetonator, &LaterSimulation::workDetonator, &LaterSimulation::setUpDetonator, &LaterSimulation::pulledDetonator}},
	{0x17, {&LaterSimulation::alwaysHit, &LaterSimulation::workHook, &LaterSimulation::setUpHook, &LaterSimulation::gives}},
	{0x18, {&LaterSimulation::alwaysHit, &LaterSimulation::workFan, &LaterSimulation::setUpTurned, &LaterSimulation::gives}},
	{0x19, {&LaterSimulation::hitFlashlight, &LaterSimulation::workFlashlight, &LaterSimulation::setUpTurned, &LaterSimulation::gives}},
	{0x1a, {&LaterSimulation::alwaysHit, &LaterSimulation::workGenerator, &LaterSimulation::setUpGenerator, &LaterSimulation::gives}},
	{0x1b, {&LaterSimulation::alwaysHit, &LaterSimulation::workPistol, &LaterSimulation::setUpPistol, &LaterSimulation::pulledPistol}},
	{0x1c, {&LaterSimulation::alwaysHit, &LaterSimulation::workBall, &LaterSimulation::setUpBall, &LaterSimulation::gives}},
	{0x1d, {&LaterSimulation::alwaysHit, &LaterSimulation::workBulb, &LaterSimulation::setUpBulb, &LaterSimulation::pulledBulb}},
	{0x1e, {&LaterSimulation::alwaysHit, &LaterSimulation::workMagnifier, &LaterSimulation::setUpPlain, &LaterSimulation::gives}},
	{0x1f, {&LaterSimulation::hitMonkey, &LaterSimulation::workMonkey, &LaterSimulation::setUpMonkey, &LaterSimulation::pulledMonkey}},
	{0x20, {&LaterSimulation::setsOff, &LaterSimulation::workWanderer, &LaterSimulation::setUpWanderer, &LaterSimulation::gives}},
	{0x21, {&LaterSimulation::hitFlyer, &LaterSimulation::workFlyer, &LaterSimulation::setUpTurned, &LaterSimulation::gives}},
	{0x22, {&LaterSimulation::alwaysHit, &LaterSimulation::workLamp, &LaterSimulation::setUpPlain, &LaterSimulation::gives}},
	{0x23, {&LaterSimulation::hitGlove, &LaterSimulation::workGlove, &LaterSimulation::setUpGlove, &LaterSimulation::gives}},
	{0x24, {&LaterSimulation::alwaysHit, &LaterSimulation::workRocket, &LaterSimulation::setUpRocket, &LaterSimulation::gives}},
	{0x25, {&LaterSimulation::hitScissors, &LaterSimulation::workScissors, &LaterSimulation::setUpScissors, &LaterSimulation::gives}},
	{0x26, {&LaterSimulation::alwaysHit, &LaterSimulation::workSolarPanel, &LaterSimulation::setUpSolarPanel, &LaterSimulation::gives}},
	{0x27, {&LaterSimulation::hitTrampoline, &LaterSimulation::workTrampoline, &LaterSimulation::setUpPlain, &LaterSimulation::gives}},
	{0x28, {&LaterSimulation::alwaysHit, &LaterSimulation::workWindmill, &LaterSimulation::setUpWindmill, &LaterSimulation::gives}},
	{0x29, {&LaterSimulation::alwaysHit, &LaterSimulation::workExplosion, &LaterSimulation::setUpBare, &LaterSimulation::gives}},
	{0x2a, {&LaterSimulation::alwaysHit, &LaterSimulation::workMouse, &LaterSimulation::setUpTurned, &LaterSimulation::gives}},
	{0x2b, {&LaterSimulation::alwaysHit, &LaterSimulation::workCannonball, &LaterSimulation::setUpBall, &LaterSimulation::gives}},
	{0x2c, {&LaterSimulation::alwaysHit, &LaterSimulation::workBall, &LaterSimulation::setUpBall, &LaterSimulation::gives}},
	{0x2d, {&LaterSimulation::alwaysHit, &LaterSimulation::workCandle, &LaterSimulation::setUpCandle, &LaterSimulation::gives}},
	{0x2e, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpWall, &LaterSimulation::gives}},
	{0x2f, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpAsPictured, &LaterSimulation::gives}},
	{0x30, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpWall, &LaterSimulation::gives}},
	{0x32, {&LaterSimulation::alwaysHit, &LaterSimulation::workMotor, &LaterSimulation::setUpMotor, &LaterSimulation::gives}},
	{0x33, {&LaterSimulation::hitVacuum, &LaterSimulation::workVacuum, &LaterSimulation::setUpTurned, &LaterSimulation::gives}},
	{0x35, {&LaterSimulation::hitNail, &LaterSimulation::doNothing, &LaterSimulation::setUpNail, &LaterSimulation::gives}},
	{0x36, {&LaterSimulation::hitMel, &LaterSimulation::workMel, &LaterSimulation::setUpMel, &LaterSimulation::gives}},
	{0x37, {&LaterSimulation::hitBlimp, &LaterSimulation::workBlimp, &LaterSimulation::setUpPlain, &LaterSimulation::gives}},
	{0x38, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpWall, &LaterSimulation::gives}},
	{0x39, {&LaterSimulation::hitPipe, &LaterSimulation::doNothing, &LaterSimulation::setUpAsPictured, &LaterSimulation::gives}},
	{0x3a, {&LaterSimulation::alwaysHit, &LaterSimulation::workMelHouse, &LaterSimulation::setUpPlain, &LaterSimulation::gives}},
	{0x3b, {&LaterSimulation::hitSuperBall, &LaterSimulation::workSuperBall, &LaterSimulation::setUpPlain, &LaterSimulation::gives}},
	{0x3c, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpWall, &LaterSimulation::gives}},
	{0x3d, {&LaterSimulation::hitAlligator, &LaterSimulation::workAlligator, &LaterSimulation::setUpTurned, &LaterSimulation::gives}},
	{0x3e, {&LaterSimulation::alwaysHit, &LaterSimulation::workTeapot, &LaterSimulation::setUpTurned, &LaterSimulation::gives}},
	{0x3f, {&LaterSimulation::alwaysHit, &LaterSimulation::workEightBall, &LaterSimulation::setUpBall, &LaterSimulation::gives}},
	{0x40, {&LaterSimulation::hitBumper, &LaterSimulation::workBumper, &LaterSimulation::setUpPlain, &LaterSimulation::gives}},
	{0x41, {&LaterSimulation::hitTitleBall, &LaterSimulation::workTitleBall, &LaterSimulation::setUpAsPictured, &LaterSimulation::gives}},
	{0x42, {&LaterSimulation::alwaysHit, &LaterSimulation::workMouseHole, &LaterSimulation::setUpStopped, &LaterSimulation::gives}},
	{0x43, {&LaterSimulation::alwaysHit, &LaterSimulation::workCurtain, &LaterSimulation::setUpPlain, &LaterSimulation::gives}},
	{0x44, {&LaterSimulation::alwaysHit, &LaterSimulation::workBall, &LaterSimulation::setUpBall, &LaterSimulation::gives}},
	{0x45, {&LaterSimulation::alwaysHit, &LaterSimulation::workLifter, &LaterSimulation::setUpPlain, &LaterSimulation::gives}},
	{0x46, {&LaterSimulation::hitBigRocket, &LaterSimulation::workBigRocket, &LaterSimulation::setUpBigRocket, &LaterSimulation::gives}},
	{0x47, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpAsPictured, &LaterSimulation::gives}},
	{0x48, {&LaterSimulation::alwaysHit, &LaterSimulation::workMatchEnd, &LaterSimulation::setUpMatchEnd, &LaterSimulation::heldByWeight}},
	{0x49, {&LaterSimulation::hitWeightSwitch, &LaterSimulation::workWeightSwitch, &LaterSimulation::setUpWeightSwitch, &LaterSimulation::gives}},
	{0x4a, {&LaterSimulation::hitBomb, &LaterSimulation::workBomb, &LaterSimulation::setUpPlain, &LaterSimulation::gives}},
	{0x4b, {&LaterSimulation::alwaysHit, &LaterSimulation::workMatch, &LaterSimulation::setUpMatch, &LaterSimulation::pulledPistol}},
	{0x4d, {&LaterSimulation::hitScissors, &LaterSimulation::workScissors, &LaterSimulation::setUpScissors, &LaterSimulation::gives}},
	{0x4e, {&LaterSimulation::hitFlint, &LaterSimulation::workFlint, &LaterSimulation::setUpFlint, &LaterSimulation::gives}},
	{0x4f, {&LaterSimulation::hitAirship, &LaterSimulation::workAirship, &LaterSimulation::setUpAirship, &LaterSimulation::pulledAirship}},
	{0x50, {&LaterSimulation::alwaysHit, &LaterSimulation::workFirework, &LaterSimulation::setUpFirework, &LaterSimulation::gives}},
	{0x51, {&LaterSimulation::hitGeyser, &LaterSimulation::workGeyser, &LaterSimulation::setUpTurned, &LaterSimulation::gives}},
	{0x52, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpWall, &LaterSimulation::gives}},
	{0x53, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpWall, &LaterSimulation::gives}},
	{0x54, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpWall, &LaterSimulation::gives}},
	{0x55, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpWall, &LaterSimulation::gives}},
	{0x56, {&LaterSimulation::hitGear, &LaterSimulation::workGear, &LaterSimulation::setUpGear, &LaterSimulation::gives}},
	{0x57, {&LaterSimulation::alwaysHit, &LaterSimulation::workProgrammable, &LaterSimulation::setUpProgrammable, &LaterSimulation::gives}},
	{0x58, {&LaterSimulation::hitFunnel, &LaterSimulation::workFunnel, &LaterSimulation::setUpFunnel, &LaterSimulation::gives}},
	{0x59, {&LaterSimulation::hitBoot, &LaterSimulation::workBoot, &LaterSimulation::setUpBoot, &LaterSimulation::pulledBoot}},
	{0x5a, {&LaterSimulation::alwaysHit, &LaterSimulation::workLift, &LaterSimulation::setUpLift, &LaterSimulation::pulledLift}},
	{0x5b, {&LaterSimulation::alwaysHit, &LaterSimulation::workLaser, &LaterSimulation::setUpLaser, &LaterSimulation::gives}},
	{0x5c, {&LaterSimulation::alwaysHit, &LaterSimulation::workLaser, &LaterSimulation::setUpLaser, &LaterSimulation::gives}},
	{0x5d, {&LaterSimulation::alwaysHit, &LaterSimulation::workLaser, &LaterSimulation::setUpLaser, &LaterSimulation::gives}},
	{0x5e, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpAsPictured, &LaterSimulation::gives}},
	{0x5f, {&LaterSimulation::alwaysHit, &LaterSimulation::workMixer, &LaterSimulation::setUpMixer, &LaterSimulation::gives}},
	{0x60, {&LaterSimulation::alwaysHit, &LaterSimulation::workLaserPlug, &LaterSimulation::setUpLaserPlug, &LaterSimulation::gives}},
	{0x61, {&LaterSimulation::hitStraightPipe, &LaterSimulation::doNothing, &LaterSimulation::setUpStraightPipe, &LaterSimulation::gives}},
	{0x62, {&LaterSimulation::hitCrossPipe, &LaterSimulation::doNothing, &LaterSimulation::setUpPlain, &LaterSimulation::gives}},
	{0x63, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpRamp, &LaterSimulation::gives}},
	{0x64, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpRamp, &LaterSimulation::gives}},
	{0x65, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpRamp, &LaterSimulation::gives}},
	{0x66, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpRamp, &LaterSimulation::gives}},
	{0x6b, {&LaterSimulation::alwaysHit, &LaterSimulation::workWhirl, &LaterSimulation::setUpPlain, &LaterSimulation::gives}},
	{0x6c, {&LaterSimulation::alwaysHit, &LaterSimulation::workScale, &LaterSimulation::setUpScale, &LaterSimulation::heldByWeight}},
	{0x6d, {&LaterSimulation::hitBlimpAnimal, &LaterSimulation::workBlimpAnimal, &LaterSimulation::setUpTurned, &LaterSimulation::gives}},
	{0x74, {&LaterSimulation::hitCatapult, &LaterSimulation::workBumper, &LaterSimulation::setUpTurned, &LaterSimulation::gives}},
	{0x75, {&LaterSimulation::hitCue, &LaterSimulation::workCue, &LaterSimulation::setUpCue, &LaterSimulation::gives}},
	{0x76, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpRoundWall, &LaterSimulation::gives}},
	{0x77, {&LaterSimulation::hitHole, &LaterSimulation::doNothing, &LaterSimulation::setUpHole, &LaterSimulation::gives}},
	{0x78, {&LaterSimulation::alwaysHit, &LaterSimulation::workPlug, &LaterSimulation::setUpPlug, &LaterSimulation::gives}},
	{0x7d, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpWall, &LaterSimulation::gives}},
	{0x7e, {&LaterSimulation::alwaysHit, &LaterSimulation::doNothing, &LaterSimulation::setUpRamp, &LaterSimulation::gives}},
	{0x88, {&LaterSimulation::hitTimer, &LaterSimulation::doNothing, &LaterSimulation::setUpPlain, &LaterSimulation::gives}},
	{0x89, {&LaterSimulation::hitSpring, &LaterSimulation::workSpring, &LaterSimulation::setUpSpring, &LaterSimulation::gives}},
	{0x8a, {&LaterSimulation::alwaysHit, &LaterSimulation::workTorch, &LaterSimulation::setUpTorch, &LaterSimulation::gives}},
	{0x8b, {&LaterSimulation::hitTeeter, &LaterSimulation::workTeeter, &LaterSimulation::setUpTeeter, &LaterSimulation::pulledTeeter}},
	{0x94, {&LaterSimulation::alwaysHit, &LaterSimulation::workDetector, &LaterSimulation::setUpDetector, &LaterSimulation::gives}},
	};
	static const Routines kPlain = {
		&LaterSimulation::alwaysHit, &LaterSimulation::doNothing,
		&LaterSimulation::setUpPlain, &LaterSimulation::gives
	};

	for (uint i = 0; i < ARRAYSIZE(kRoutines); i++) {
		if (kRoutines[i].type == type)
			return kRoutines[i].routines;
	}

	return kPlain;
}

int LaterSimulation::startOf(const Body *body, int sequence) const {
	const Animation *const animation = _renderer->animationForPart(body->type);

	return animation ? animation->startOf(sequence) : 0;
}

int LaterSimulation::sequenceAt(const Body *body) const {
	const Animation *const animation = _renderer->animationForPart(body->type);

	return animation ? animation->sequenceAt(body->picture) : -1;
}

/** Where a belt goes around the parts that Contraptions has drawn anew. */
static const struct {
	uint16 type;
	byte x;
	byte turnedX;
	byte y;
	byte size;
} kNewWheels[] = {
	{0x0d, 0x10, 0x0f, 0x14, 7}, {0x0e, 0x0f, 0x0f, 0x10, 3}, {0x1a, 0x4a, 0x4a, 0x12, 7},
	{0x1f, 0x29, 0x3c, 0x42, 7}, {0x28, 0x17, 0x1a, 0x1d, 3}, {0x32, 0x09, 0x38, 0x1d, 7},
	{0x56, 0x06, 0x06, 0x07, 1}, {0x59, 0x2e, 0x23, 0x1e, 6}
};

void LaterSimulation::setUp(Body *body) {
	(this->*routinesOf(body->type).setUp)(body);

	for (uint i = 0; _renderer->isDrawnAnew() && i < ARRAYSIZE(kNewWheels); i++) {
		if (kNewWheels[i].type == body->type) {
			body->beltX = body->is(kBodyTurned) ? kNewWheels[i].turnedX : kNewWheels[i].x;
			body->beltY = kNewWheels[i].y;
			body->beltSize = kNewWheels[i].size;
		}
	}
}

int LaterSimulation::nthStart(const Body *body, int count, int from) const {
	const Animation *const animation = _renderer->animationForPart(body->type);
	int frame = from;

	for (int i = 0; animation && i < count; i++) {
		do {
			frame++;
		} while (!animation->sequenceAt(frame));
	}

	return frame;
}

bool LaterSimulation::idles(const Body *body, int most, int least) {
	if (--_idle[body->type] > 0)
		return true;

	_idle[body->type] = below(most) + least;
	return false;
}

/** Which side of a part was hit, counted the other way round if it is turned about. */
uint LaterSimulation::side(const Body *part, const Body *other) const {
	const Kind &kind = (*_kinds)[part->type];

	if (!part->is(kBodyTurned) || kind.shapes.empty())
		return other->hitSide;

	const int sides = kind.shapes[0].corners.size();
	const int side = sides - other->hitSide - 2;

	return side < 0 ? side + sides : side;
}

/** Which of three ways something points, going by how it looked to start with. */
uint LaterSimulation::group(const Body *body, int second, int third) const {
	return (body->startPicture >= startOf(body, second) ? 1 : 0) + (body->startPicture >= startOf(body, third) ? 1 : 0);
}

/** One that came about like this before and is gone, for another to take its place. */
Body *LaterSimulation::spentBody(uint16 type) {
	for (Body **link = &_loose; *link; link = &(*link)->next) {
		Body *const body = *link;

		if (body->type == type && body->gone() && (body->state & kBodyTemporary)) {
			const int part = body->part;

			*link = body->next;
			*body = Body();
			body->part = part;
			initBody(body, type);
			return body;
		}
	}

	return nullptr;
}

Body *LaterSimulation::create(uint16 type, int x, int y, bool loose) {
	Body *body = spentBody(type);

	if (!body)
		body = newBody(type);

	add(body, loose);
	body->state |= kBodyTemporary;
	setUp(body);
	setPlace(body, x, y);
	return body;
}

/** Those that move about in their pictures are where they show. */
bool LaterSimulation::isWhereItShows(const Body *body) const {
	switch (body->type) {
	case kTypeMouseCage:
		return body->picture && body->picture < startOf(body, 6);

	case kTypeCat: {
		const bool turned = body->picture >= startOf(body, 9);
		return body->picture >= startOf(body, turned ? 0xb : 8) && body->picture < startOf(body, turned ? 0xa : 5);
	}

	case kTypeMouse:
		return body->picture >= startOf(body, body->picture >= startOf(body, 0xa) ? 0xe : 9);

	default:
		return false;
	}
}

void LaterSimulation::findNear(Body *body, int which, int left, int right, int up, int down) const {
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

void LaterSimulation::findIn(Body *body, int which, int left, int right, int top, int bottom) const {
	left += body->x;
	right += body->x;
	top += body->y;
	bottom += body->y;
	body->near = nullptr;

	for (Body *other = first(which); other; other = after(other, which)) {
		if (other == body || other->absent() || other->x >= right || other->x + other->solidWidth <= left
				|| other->y >= bottom || other->y + other->solidHeight <= top)
			continue;

		other->near = body->near;
		body->near = other;
	}
}

/** Set alight what there is in front of a flame. */
void LaterSimulation::burnIn(Body *body, int left, int right, int top, int bottom) {
	for (Body *other = first(kAllOnes); other; other = after(other, kAllOnes)) {
		const int x = other->x + other->fuseX - body->x;
		const int y = other->y + other->fuseY - body->y;

		if (other != body && !other->absent() && (other->more & kBodyBurns) && !other->run
				&& x >= left && x <= right && y >= top && y <= bottom)
			other->run = 1;
	}

	findIn(body, kLooseOnes, left, right, top, bottom);

	for (Body *other = body->near; other; other = other->near) {
		switch (other->type) {
		case kTypeBalloon:
		case kTypeTeapot:
			other->run = 1;
			break;

		case kTypeCat: {
			const int startled = startOf(other, other->picture >= startOf(other, 9) ? 0xe : 4);

			if (other->picture < startled) {
				other->picture = startled;
				other->count = 0;
				place(other);
			}
			break;
		}

		case kTypeBomb:
			blowBomb(other);
			break;

		case kTypeAnimal:
			other->run = 2;
			break;

		default:
			break;
		}
	}
}

/** Work whatever has a switch in the way of something that shoots up or down. */
void LaterSimulation::tripIn(Body *body, bool rising, int left, int right, int top, int bottom) {
	const Common::Rect box(body->x + left, body->y + top, body->x + right, body->y + bottom);

	for (Body *other = body->near; other; other = other->near)
		trip(other, rising, box);
}

void LaterSimulation::trip(Body *body, bool rising, const Common::Rect &box) {
	const bool turned = body->is(kBodyTurned);
	auto across = [&](int a, int b) {
		return within(body->x + a, box.left, box.right) || within(body->x + b, box.left, box.right);
	};
	auto down = [&](int a, int b) {
		return within(body->y + a, box.top, box.bottom) || within(body->y + b, box.top, box.bottom);
	};
	bool sets = false;

	switch (body->type) {
	case 0x03:
	case 0x8b:
		if (body->picture == 1) {
			if (down(0x10, 0x17)) {
				if (across(0x34, 0x4f))
					body->run = rising ? 1 : -1;
				if (across(0, 0x16))
					body->run = rising ? -1 : 1;
			}
		} else if (rising && body->picture == 0) {
			if (across(0x34, 0x4f) && down(0, 0xe))
				body->run = 1;
		} else if (rising && body->picture == 2) {
			if (across(0, 0x16) && down(0, 0xe))
				body->run = -1;
		} else if (body->picture == 0) {
			if (across(0, 0x16) && down(0x1b, 0x26))
				body->run = 1;
		} else if (body->picture == 2) {
			if (across(0x34, 0x4f) && down(0x1b, 0x26))
				body->run = -1;
		}
		return;

	case kTypeMouseCage:
		startMouse(body);
		return;

	case kTypeBowl:
		breakBowl(body);
		return;

	case kTypeOutlet:
		if (across(4, 0xc) && ((body->picture < 4 && rising && within(body->y + 7, box.top, box.bottom))
				|| (body->picture >= 4 && !rising && within(body->y + 0x19, box.top, box.bottom)))) {
			body->picture ^= 4;
			setUpOutlet(body);
			requestSound(kSoundSwitch);
			body->run = body->picture != body->startPicture;
		}
		return;

	case 0x10:
		sets = turned ? across(0x19, 0x2d) : across(0, 0x14);
		break;

	case kTypeScissors:
	case kTypeSnips:
		sets = turned ? across(0x20, 0x36) : across(0, 0x16);
		break;

	case kTypeFlashlight:
		sets = rising && (turned ? across(0x19, 0x23) : across(0xa, 0x14));
		break;

	case 0x16:
		sets = rising && across(0xb, 0x1b);
		break;

	case kTypeFlint:
		sets = down(8, 0x18) && (across(0, 0xa) || across(0x20, 0x2e));
		break;

	case 0x89:
		sets = down(0, 0xa) && (turned ? across(0x1a, 0x25) : across(0xb, 0x16));
		break;

	default:
		break;
	}

	if (sets && !body->run)
		body->run = 1;
}

/** Whether two outlines cross, or one of the parts has the middle of the other in it. */
bool LaterSimulation::outlinesCross(const Body *a, const Body *b) {
	for (uint i = 0; i < a->corners; i++) {
		const Corner &from = a->outline[i];
		const Corner &to = a->cornerAfter(i);
		const Line one = {0, 0, to.x - from.x, to.y - from.y};

		for (uint j = 0; j < b->corners; j++) {
			const Corner &start = b->outline[j];
			const Corner &end = b->cornerAfter(j);
			const int dx = b->x - a->x - from.x;
			const int dy = b->y - a->y - from.y;
			const Line other = {start.x + dx, start.y + dy, end.x + dx, end.y + dy};
			int x, y;

			if (cross(one, other, x, y, true) && (x != one.x2 || y != one.y2))
				return true;
		}
	}

	return false;
}

bool LaterSimulation::holds(const Body *a, const Body *b) {
	if (!a->corners || !b->corners)
		return false;

	const int px = a->x + a->turnWidth / 2 - b->x;
	const int py = a->y + a->turnHeight / 2 - b->y;
	bool left = false, right = false, above = false, below = false;

	for (uint i = 0; i < b->corners; i++) {
		const Corner &from = b->outline[(i + b->corners - 1) % b->corners];
		const Corner &to = b->outline[i];
		const bool acrossX = within(px, from.x, to.x);
		const bool acrossY = within(py, from.y, to.y);

		if (acrossX && !acrossY)
			(py < from.y ? below : above) = true;

		if (acrossY && !acrossX)
			(px < from.x ? right : left) = true;

		if (!acrossX || !acrossY)
			continue;

		const int dx = from.x - to.x;
		const int dy = from.y - to.y;

		if (dx)
			(dy * px / dx - dy * from.x / dx + from.y < py ? above : below) = true;

		if (dy)
			(dx * py / dy - dx * from.y / dy + from.x < px ? left : right) = true;

		if (left && right && above && below)
			return true;
	}

	return left && right && above && below;
}

bool LaterSimulation::blocked(const Body *body) const {
	if (body->more & kBodyScenery)
		return false;

	for (const Body *other = first(kAllOnes); other; other = after(other, kAllOnes)) {
		if (other == body || other->absent() || (other->more & kBodyScenery) || passesThrough(body->type, other->type))
			continue;

		if (other->x >= body->x + body->solidWidth || other->x + other->solidWidth <= body->x
				|| other->y >= body->y + body->solidHeight || other->y + other->solidHeight <= body->y)
			continue;

		if (outlinesCross(body, other) || holds(body, other) || holds(other, body))
			return true;
	}

	return false;
}

/** Whether something holds against a pull, which goes twice as far from anything but a see-saw. */
bool LaterSimulation::heavier(const Body *from, const Body *body, int32 force) {
	const bool teeter = from && (from->type == 0x03 || from->type == 0x8b);

	return (teeter ? (int64)body->force : (int64)body->force * 2) > force;
}

/** A rope that is let go of hangs loose, and does nothing else. */
bool LaterSimulation::easesOff(Body *body, int effect) {
	if (effect != kSlack)
		return false;

	if (body->rope[0])
		body->rope[0]->slack[0]++;

	return true;
}

bool LaterSimulation::heldByWeight(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	return !easesOff(body, effect) && heavier(from, body, force);
}

/** How fast something is sent off: the heavier it is, the less. */
int LaterSimulation::pushOn(const Body *body, int most, int least) {
	static const int kWeights[] = {2, 6, 0xa, 0x15, 0x79, 0x97, 0xc9, 0x709};
	int push = most;

	for (uint i = 0; i < ARRAYSIZE(kWeights) && body->mass >= kWeights[i]; i++)
		push -= 0x200;

	return MAX(push, least);
}

void LaterSimulation::launch(Body *body, int angle, int speed) {
	body->vx = (int16)((sine(angle) * speed) >> 14);
	body->vy = (int16)((cosine(angle) * speed) >> 14);
}

/** Mel loses his footing when he is thrown about. */
void LaterSimulation::stun(Body *body) const {
	if (body->type == kTypeMel && body->picture < startOf(body, 8))
		body->picture = startOf(body, 8);
}

void LaterSimulation::blowOut(Body *body) {
	if (body->type != kTypeCandle && body->type != kTypeFlint && body->type != kTypeTorch)
		return;

	body->extra = 0;
	body->run = 0;
	body->picture = 0;
}

void LaterSimulation::passPower(Body *body) const {
	for (int i = 0; i < 2; i++) {
		if (body->plug[i])
			body->plug[i]->run = body->run;
	}
}

int LaterSimulation::plugsIn(const Body *body) {
	return (body->plug[0] ? 1 : 0) | (body->plug[1] ? 2 : 0);
}

/** Whether what a belt goes on to is a gear that cannot turn. */
bool LaterSimulation::jammed(const Body *body) {
	return body->belt && body->belt->isGear() && body->belt->picture1 == body->belt->picture2;
}

/** Tie a rope that was tied to something to something else instead. */
void LaterSimulation::handRope(Body *from, Body *to) const {
	Rope *const rope = from->rope[0];
	Body *const next = from->link[0];

	to->rope[0] = rope;
	to->link[0] = next;

	if (next) {
		for (int i = 0; i < 2; i++) {
			if (next->link[i] == from) {
				next->link[i] = to;
				break;
			}
		}
	}

	rope->end[rope->end[0] == from ? 0 : 1] = to;
	from->rope[0] = nullptr;
	from->link[0] = nullptr;
}

/** Leave the rope tied to something with its end hanging. */
void LaterSimulation::letGo(Body *body) {
	const Rope *const rope = body->rope[0];

	if (!rope)
		return;

	const int end = rope->end[0] == body ? 0 : 1;

	handRope(body, create(kTypeLooseEnd, rope->x[0][end], rope->y[0][end], true));
}

void LaterSimulation::setSized(Body *body, uint shape) const {
	setOutline(body, shape);
	place(body);
}

/** Work out which way each side of an outline of its own faces. */
void LaterSimulation::findAngles(Body *body) const {
	for (uint i = 0; i < body->corners; i++) {
		const Corner &to = body->ownOutline[(i + 1) % body->corners];
		Corner &from = body->ownOutline[i];
		Line line = {from.x, from.y, to.x, to.y};

		lengthen(line);
		from.angle = wrap(0xc000 - angleOf(line.x2 - line.x1, line.y2 - line.y1));
	}

	body->outline = body->ownOutline;
}

void LaterSimulation::setBox(Body *body, int left, int top, int right, int bottom) const {
	const int kX[] = {left, right, right, left};
	const int kY[] = {top, top, bottom, bottom};

	for (uint i = 0; i < 4; i++) {
		body->ownOutline[i].x = kX[i];
		body->ownOutline[i].y = kY[i];
	}

	body->corners = 4;
	findAngles(body);
}

void LaterSimulation::setUpWall(Body *body) {
	setBox(body, 0, 0, body->solidWidth - 1, body->solidHeight - 1);
}

void LaterSimulation::setUpRoundWall(Body *body) {
	const bool over = body->is(kBodyUpsideDown);
	const int width = body->solidWidth;
	const int height = body->solidHeight;

	if (height > width)
		setBox(body, over ? 3 : 0, 0, width - (over ? 1 : 4), height - 1);
	else
		setBox(body, 0, over ? 3 : 0, width - 1, height - (over ? 1 : 4));
}

void LaterSimulation::setUpRamp(Body *body) {
	setOutline(body, body->picture + (body->is(kBodyTurned) ? 4 : 0));
}

void LaterSimulation::setUpTurned(Body *body) {
	setOutline(body, body->is(kBodyTurned) ? 1 : 0);
}

void LaterSimulation::setUpAsPictured(Body *body) {
	setOutline(body, body->picture);
}

void LaterSimulation::setUpBare(Body *body) {
	body->outline = nullptr;
	body->corners = 0;
}

// The see-saw.

static const int kTeeterTies[2][3][2] = {
	{{0x05, 0x1a}, {0x06, 0x0e}, {0x0a, 0x02}},
	{{0x48, 0x02}, {0x4c, 0x0e}, {0x4e, 0x1a}}
};

void LaterSimulation::setUpTeeter(Body *body) {
	const int tilt = CLIP(body->picture, 0, 2);

	for (int i = 0; i < 2; i++) {
		body->tieX[i] = kTeeterTies[i][tilt][0];
		body->tieY[i] = kTeeterTies[i][tilt][1];
	}

	setOutline(body, tilt);
}

bool LaterSimulation::hitTeeter(Body *other) {
	Body *const teeter = other->hit;
	bool rests = true;
	int run = 0;

	if (teeter->is(kBodyHeld))
		return true;

	switch (other->hitSide) {
	case 0: {
		const int at = other->x + (other->width >> 1) - teeter->x;

		if (at >= 0x2c) {
			rests = teeter->picture == 2;
			run = 1;
		} else if (at <= 0x24) {
			rests = teeter->picture == 0;
			run = -1;
		}
		break;
	}

	case 2:
		rests = teeter->picture == 0;
		run = -1;
		break;

	case 6:
		rests = teeter->picture == 2;
		run = 1;
		break;

	default:
		break;
	}

	if (rests || !queueTipping(teeter, other))
		return true;

	teeter->run = run;
	teeter->force = other->force;
	other->hit = nullptr;
	return false;
}

/** Whether what a see-saw is tied to keeps it from tipping. */
bool LaterSimulation::pulledThrough(const Body *from, Body *body, bool trying, int mass, int32 force) {
	if (body->is(kBodyHeld))
		return true;

	for (int i = 0; i < 2; i++) {
		const Rope *const rope = body->rope[i];

		if (!rope)
			continue;

		const int end = rope->end[0] == body ? 0 : 1;
		Body *const other = rope->end[1 - end];

		if (other == from)
			continue;

		const bool down = body->run > 0 ? rope->slot[end] != 0 : rope->slot[end] == 0;
		const int effect = ropeEffect(rope, end, down) | (trying ? kTrying : 0);

		if ((this->*routinesOf(other->type).pulled)(body, other, rope->slot[1 - end], effect, mass, force))
			return true;
	}

	return false;
}

bool LaterSimulation::pulledTeeter(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	Rope *const rope = body->rope[slot];
	const bool trying = (effect & kTrying) != 0;
	const int way = effect & (kSlack | kUp | kDown);
	const int before = body->run;
	int run = before;
	bool held = false;

	// Whatever hangs loose of the rope goes first.
	if (way != kSlack && rope && rope->slack[0]) {
		if (!trying)
			rope->slack[0]--;

		return false;
	}

	if (way == kDown || way == kUp) {
		const bool leftDown = (way == kDown) == (slot == 0);

		held = body->picture == (leftDown ? 0 : 2);
		run = held ? run : (leftDown ? -1 : 1);
	}

	if (!held && way != kSlack) {
		body->run = run;
		held = pulledThrough(from, body, trying, mass, force);

		if (trying)
			body->run = before;
		else if (!held)
			body->looks |= kBodyFreed;
	}

	if (held)
		body->looks |= kBodyHeld;

	if (body->is(kBodyHeld))
		return true;

	if (way == kSlack && !trying && rope)
		rope->slack[0]++;

	return false;
}

/** Throw something up or down that is on a see-saw. */
void LaterSimulation::throwOff(Body *thrower, Body *body) {
	const int push = pushOn(body, 0x1c00, 0x1000);
	const bool right = body->x + (body->width >> 1) >= thrower->x + (thrower->width >> 1);

	if (thrower->run == -1 || thrower->run == 1) {
		const int way = right ? 1 : -1;

		body->vy = way * thrower->run * push;
		body->vx = way * (push >> 2);
	}

	// Past the plank, and then back against whatever is there.
	const bool up = body->vy < 0;

	body->y1 = body->y + (up ? -16 : 16);
	findContact(body);
	body->y1 = body->y + (up ? 16 : -16);
	thrower->looks |= kBodyGone;
	findContact(body);
	thrower->looks &= ~kBodyGone;
	body->y1 = body->y;
	body->fineY = body->y * kFraction + (up ? 0 : kFraction - 1);
	stun(body);
}

void LaterSimulation::workTeeter(Body *body) {
	static const Line kPlank[] = {{0, 0x20, 0x4f, 3}, {0, 0x11, 0x4f, 0x11}, {0, 3, 0x4f, 0x20}};

	if (body->run) {
		body->looks |= kBodyWorked;

		if (!body->is(kBodyFreed)) {
			if (pulledThrough(nullptr, body, true, 0x3e8, body->force))
				body->looks |= kBodyHeld;
			else
				pulledThrough(nullptr, body, false, 0x3e8, body->force);
		}

		if (!body->is(kBodyHeld))
			body->picture += body->run;

		if (body->picture != body->picture1) {
			body->picture = CLIP(body->picture, 0, 2);
			setUpTeeter(body);

			if (body->picture1 == 0 || body->picture1 == 2)
				requestSound(kSoundSeeSaw);

			place(body);

			// All that the plank goes through now is thrown off it.
			const Line &plank = kPlank[body->picture];

			body->near = nullptr;

			for (Body *other = _loose; other; other = other->next) {
				for (uint i = 0; i < other->corners; i++) {
					const Corner &from = other->outline[i];
					const Corner &to = other->cornerAfter(i);
					const int dx = other->x - body->x;
					const int dy = other->y - body->y;
					const Line edge = {from.x + dx, from.y + dy, to.x + dx, to.y + dy};
					int x, y;

					if (cross(plank, edge, x, y, true)) {
						other->near = body->near;
						body->near = other;
						break;
					}
				}
			}

			for (Body *other = body->near; other; other = other->near)
				throwOff(body, other);
		}

		body->run = 0;
		body->force = 0;
	}

	auto swing = [&](bool rising, int left, int right, int top, int bottom) {
		findIn(body, kFixedOnes, left, right, top, bottom);
		tripIn(body, rising, left, right, top, bottom);
	};

	if (body->picture == 1 && body->picture1 == 0) {
		swing(false, 0, 0x20, 0x10, 0x1f);
		swing(true, 0x34, 0x4f, 0xc, 0x18);
	} else if (body->picture == 2 && body->picture1 == 1) {
		swing(false, 0, 0x20, 0, 0x10);
		swing(true, 0x34, 0x4f, 0x18, 0x26);
	} else if (body->picture == 1 && body->picture1 == 2) {
		swing(true, 0, 0x16, 0xa, 0x10);
		swing(false, 0x34, 0x4f, 0x10, 0x20);
	} else if (body->picture == 0 && body->picture1 == 1) {
		swing(true, 0, 0x16, 0x15, 0x26);
		swing(false, 0x34, 0x4f, 0, 0x10);
	}
}

// The balloon.

void LaterSimulation::setUpBalloon(Body *body) {
	static const int kTies[][2] = {{0x10, 0x2d}, {0x15, 0x2e}, {0x16, 0x2e}, {0x11, 0x23}};
	uint look = 3;

	if (!body->picture)
		look = 0;
	else if (body->picture == startOf(body, 2))
		look = 1;
	else if (body->picture == startOf(body, 4))
		look = 2;

	body->tieX[0] = kTies[look][0];
	body->tieY[0] = kTies[look][1];
	setOutline(body, look);
}

bool LaterSimulation::hitBalloon(Body *other) {
	if (other->type == kTypeBullet)
		other->hit->run = 1;

	return true;
}

void LaterSimulation::workBalloon(Body *body) {
	if (!body->run)
		return;

	body->looks |= kBodyWorked;

	if (body->picture++ != body->startPicture && sequenceAt(body)) {
		body->picture--;
		remove(body);
		return;
	}

	if (body->run == 1)
		letGo(body);

	place(body);
}

// The conveyor belt.

void LaterSimulation::setUpConveyor(Body *body) {
	static const int kWheels[][3] = {{0x10, 8, 7}, {0x17, 9, 6}, {0x20, 9, 6}, {0x29, 8, 7}, {0x2f, 9, 6}};
	const int size = CLIP((body->solidWidth - 32) / 16, 0, 4);

	body->picture = body->startPicture = nthStart(body, size * 2);
	body->run = body->startRun = 0;
	body->beltX = kWheels[size][0];
	body->beltY = kWheels[size][1];
	body->beltSize = kWheels[size][2];
	setOutline(body, size);
}

bool LaterSimulation::hitConveyor(Body *other) {
	const Body *const belt = other->hit;
	const bool corner = other->is(kBodyByCorners);
	int run = belt->run;

	if ((other->hitSide == 0 && !corner) || ABS(other->hitAngle) <= 0x800)
		;
	else if (other->hitSide == 2 && !corner)
		run = -run;
	else
		return true;

	const int speed = ABS(run) << 11;

	if (run > 0)
		other->vx = MIN<int>(other->vx + speed, speed);
	else if (run < 0)
		// The game does not go about this way as it does about the other.
		other->vx = other->vx - speed >= speed ? other->vx - speed : -speed;

	return true;
}

void LaterSimulation::workConveyor(Body *body) {
	if (body->run && jammed(body))
		body->run = 0;

	if (!body->run)
		return;

	const int size = CLIP((body->solidWidth - 32) / 16, 0, 4);
	const int start = nthStart(body, size * 2);
	const int second = nthStart(body, size * 2 + 1);
	const int end = nthStart(body, size * 2 + 2);

	if (body->run > 0) {
		if (++body->picture == end)
			body->picture = second;
	} else if (body->picture == second || body->picture == start) {
		body->picture = end - 1;
	} else {
		body->picture--;
	}
}

// The mouse that turns a wheel.

void LaterSimulation::setUpMouseCage(Body *body) {
	body->beltX = body->is(kBodyTurned) ? 0xb : 0x25;
	body->beltY = 0xb;
	body->beltSize = 6;
	setOutline(body, 0);
}

void LaterSimulation::startMouse(Body *cage) const {
	cage->run = cage->is(kBodyTurned) ? -1 : 1;
	cage->count = 100;
}

bool LaterSimulation::hitMouseCage(Body *other) {
	startMouse(other->hit);
	return true;
}

void LaterSimulation::workMouseCage(Body *body) {
	const int runs = startOf(body, 6);

	if (!body->run) {
		findNear(body, kLooseOnes, -16, 16, 0, 0);

		for (const Body *other = body->near; other; other = other->near) {
			if (other->type == kTypeCat) {
				startMouse(body);
				break;
			}
		}
	}

	if (body->belt && !body->belt->is(kBodyDrives))
		body->belt->run = body->run * 2;

	if (body->run) {
		if (body->picture < runs)
			body->picture = runs;
		else if (++body->picture == startOf(body, -1))
			body->picture = runs;

		if (!--body->count) {
			body->run = 0;
			body->picture = 0;
		}
	} else {
		if (body->picture) {
			if (++body->picture == runs)
				body->picture = 0;
		} else if (!idles(body)) {
			body->picture++;
		}
	}

	if (body->picture != body->picture1)
		place(body);
}

// The birdcage, and the bucket.

void LaterSimulation::setUpCage(Body *body) {
	body->tieX[0] = 0x1f;
	body->tieY[0] = 2;
	setOutline(body, 0);
}

bool LaterSimulation::pulledCage(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	if (easesOff(body, effect))
		return false;

	if (heavier(from, body, force))
		return true;

	if (effect == kUp) {
		body->y -= 0x14;
		body->run++;
		place(body);
	}

	return false;
}

void LaterSimulation::setUpBucket(Body *body) {
	body->tieX[0] = 0x12;
	body->tieY[0] = 1;
	setOutline(body, 0);
}

// The cat.

namespace {

/** The sequences of a cat, before and after it has eaten. */
struct CatLooks {
	int sits, blinks, licks, nods, leaps, startled, end;
};

} // End of anonymous namespace

static const CatLooks kCatLooks[] = {{1, 8, 7, 6, 5, 4, 9}, {9, 0xb, 0xc, 0xd, 0xa, 0xe, -1}};

bool LaterSimulation::hitCat(Body *other) {
	Body *const cat = other->hit;
	const int startled = startOf(cat, kCatLooks[cat->picture >= startOf(cat, 9) ? 1 : 0].startled);

	if (other->type != kTypeCage && cat->picture < startled) {
		cat->picture = startled;
		cat->count = 0;
		place(cat);
	}

	return true;
}

void LaterSimulation::workCat(Body *body) {
	static const int kLeap = 0x2c;
	const bool still = ABS(body->y - body->y2) <= 1;
	bool fed = body->picture >= startOf(body, 9);
	const CatLooks &looks = kCatLooks[fed ? 1 : 0];
	const int sits = startOf(body, looks.sits);
	const int startled = startOf(body, looks.startled);
	const int leaps = startOf(body, looks.leaps);
	int end = startOf(body, looks.end);
	const int way = body->is(kBodyTurned) ? -kLeap : kLeap;
	bool leaping = false;

	auto done = [&]() {
		if (body->picture != body->picture1)
			place(body);
	};

	if (body->is(kBodyUpsideDown)) {
		// It is on its way down with its legs out.
		if (body->state & kBodyMetFixed) {
			body->looks &= ~kBodyUpsideDown;
			body->picture = 0;
		} else if (body->picture == startled) {
			body->picture++;
		}

		return done();
	}

	if (body->picture == sits) {
		if (!idles(body, 0x8c, 0x50)) {
			const int kOthers[] = {looks.blinks, looks.licks, looks.nods};

			body->picture = startOf(body, kOthers[below(3)]);
		}
	} else if (body->picture && body->picture < startled) {
		body->picture++;

		if (sequenceAt(body))
			body->picture = sits;
	}

	if (!still && body->picture < leaps) {
		if (body->count > 4) {
			body->looks |= kBodyUpsideDown;
			body->picture = startled;
			body->count = 0;
		} else {
			body->count++;
		}

		return done();
	}

	auto leap = [&](int by) {
		body->x += by;
		place(body);
		return !blocked(body);
	};

	if (body->picture >= startled && body->picture < leaps) {
		if (++body->picture == leaps)
			body->picture = startled + 1;

		if (++body->count > 0xc) {
			body->count = 0;

			if (leap(way)) {
				body->picture = leaps;
			} else if (leap(-way * 2)) {
				body->picture = leaps;
				body->looks ^= kBodyTurned;
			} else {
				leap(way);
				body->picture = 0;
			}

			body->fineX = body->x * kFraction;
		}

		return done();
	}

	if (body->picture >= leaps) {
		leaping = true;

		if (++body->picture == end)
			body->picture = sits;
	}

	if (!(body->state & kBodyResting) || (body->picture >= startled && body->picture < leaps))
		return done();

	if (body->is(kBodyTurned))
		findNear(body, kAllOnes, -400, 0, 0, 0);
	else
		findNear(body, kAllOnes, 0, 400, 0, 0);

	for (Body *other = body->near; other; other = other->near) {
		int reach = -1;

		if (other->type == kTypeBowl) {
			reach = other->picture < nthStart(other, 1) ? 0x60 : 0x124;
		} else if (other->type == kTypeMouse) {
			const int dx = other->x - body->x + 0x10;
			const int dy = other->y - body->y;
			const bool landing = body->picture >= end - 1;
			const int left = body->is(kBodyTurned) ? (landing ? -30 : -4) : 0x22;
			const int right = !body->is(kBodyTurned) && landing ? 0x56 : 0x36;

			if (dx > left && dx < right && dy > 0xa && dy < 0x28) {
				remove(other);

				if (!fed) {
					fed = true;
					body->picture += startOf(body, 9) - sits;
					end = startOf(body, -1);

					if (body->picture >= end)
						body->picture = startOf(body, 9);
				}
			} else if (dy > 0xa) {
				reach = leaping ? 0x190 : 0x154;
			}
		} else if (other->type == kTypeCurtain) {
			if (other->picture == startOf(other, -1) - 1)
				reach = 0xe0;
		}

		if (ABS(other->nearX) >= reach || body->picture >= startOf(body, kCatLooks[fed ? 1 : 0].startled))
			continue;

		body->count = 0;

		if (leap(way)) {
			body->picture = startOf(body, kCatLooks[fed ? 1 : 0].leaps);
		} else {
			leap(-way);
			body->picture = 0;
		}

		body->fineX = body->x * kFraction;
		break;
	}

	done();
}

// The jack-in-the-box.

void LaterSimulation::setUpJack(Body *body) {
	body->beltX = body->is(kBodyTurned) ? 0x12 : 0xc;
	body->beltY = 0x12;
	body->beltSize = 8;
	setOutline(body, 0);
}

/** Send something flying from the side of what it was at. */
void LaterSimulation::swat(Body *body, int push) {
	body->vx = push;
	stun(body);
}

void LaterSimulation::workJack(Body *body) {
	static const int kHeights[] = {-21, -34, -59};
	const int springs = startOf(body, 5);

	if (body->picture >= springs) {
		if (body->picture != startOf(body, 0xd))
			body->picture++;
	} else {
		if (body->run && jammed(body))
			body->run = 0;

		if (body->run) {
			body->picture += (body->run < 0) == body->is(kBodyTurned) ? 1 : -1;

			if (body->picture == springs) {
				body->picture = startOf(body, 4);
				body->count++;
			} else if (body->picture <= 0) {
				body->picture = springs - 1;
				body->count++;
			}

			if ((8 >> (ABS(body->run) >> 1)) <= body->count)
				body->picture = springs;
		}
	}

	if (body->picture >= springs && body->picture <= springs + 2) {
		const int top = kHeights[body->picture - springs];

		findIn(body, kAllOnes, 0, 0x1f, top, 0);
		tripIn(body, false, 0, 0x1f, top, 0);

		for (Body *other = body->near; other; other = other->near) {
			if (!(other->state & kBodyLoose))
				continue;

			const int push = pushOn(other, 0x1800, 0x800);

			swat(other, body->is(kBodyTurned) ? push : -push);
			other->vy = -push;
		}
	}

	if (body->picture != body->picture1)
		place(body);
}

// The fishbowl.

void LaterSimulation::breakBowl(Body *bowl) const {
	const int breaks = nthStart(bowl, 1);

	if (bowl->picture >= breaks)
		return;

	bowl->picture = breaks;
	bowl->outline = nullptr;
	bowl->corners = 0;
	place(bowl);
}

bool LaterSimulation::hitBowl(Body *other) {
	if (other->hit->picture >= nthStart(other->hit, 1))
		return true;

	breakBowl(other->hit);
	return false;
}

void LaterSimulation::workBowl(Body *body) {
	const int breaks = nthStart(body, 1);

	if (body->picture >= breaks) {
		if (body->picture != nthStart(body, 2)) {
			if (body->extra)
				body->picture++;

			body->extra = 1;
		}
	} else {
		if (++body->picture == breaks)
			body->picture = 0;
	}

	if (body->picture != body->picture1)
		place(body);
}

// The bellows.

void LaterSimulation::setUpBellows(Body *body) {
	setOutline(body, body->picture + (body->is(kBodyTurned) ? 3 : 0));
}

bool LaterSimulation::hitBellows(Body *other) {
	const uint at = side(other->hit, other);

	if (at == 0 || at == 2)
		other->hit->run = 1;

	return true;
}

void LaterSimulation::workBellows(Body *body) {
	body->looks |= kBodyWorked;

	if (body->run == 1 && body->picture != 2) {
		const int middle = body->height >> 1;
		const int left = body->is(kBodyTurned) ? -0x80 : body->width;
		const int push = body->is(kBodyTurned) ? -0x1400 : 0x1400;

		body->picture++;
		findIn(body, kAllOnes, left, left + 0x80, middle - 6, middle + 10);

		for (Body *other = body->near; other; other = other->near) {
			if (other->state & kBodyLoose) {
				const int blown = (push * (0x100 - ABS(other->nearX))) >> 7;

				other->vx += other->mass ? blown / other->mass : 0;
				limitSpeed(other);
				blowOut(other);
			} else if (other->type == kTypeWindmill) {
				other->run = 1;
				other->extra = 0x14;
			}
		}
	}

	if (body->picture != body->picture1) {
		setUpBellows(body);
		place(body);
	}
}

// The cannon, and the ball it shoots.

static const int kCannonLooks[6][3] = {
	{0x01, 0x1d, 0x03}, {0x04, 0x1e, 0x06}, {0x07, 0x1f, 0x09},
	{0x22, 0x27, 0x28}, {0x29, 0x2c, 0x2e}, {0x2f, 0x33, 0x34}
};

void LaterSimulation::setUpCannon(Body *body) {
	static const int kFuses[][2] = {{0x24, 0x12}, {0x2b, 0x0e}, {0x0c, 0x2f}, {0x40, 0x12}, {0x3a, 0x0e}, {0x53, 0x30}};
	uint way = 0;

	for (uint i = 0; i < ARRAYSIZE(kCannonLooks); i++) {
		if (body->picture == startOf(body, kCannonLooks[i][0]))
			way = i;
	}

	body->fuseX = kFuses[way][0];
	body->fuseY = kFuses[way][1];
	setOutline(body, way);
}

void LaterSimulation::workCannon(Body *body) {
	static const int kMouths[][2] = {{98, 8}, {114, 34}, {81, -25}, {-18, 8}, {-26, 34}, {6, -25}};
	static const int kSpeeds[][2] = {
		{0x2400, 0x1000}, {0x3000, 0x400}, {0xc00, 0x2000}, {-0x2400, 0x1000}, {-0x3000, 0x400}, {-0xc00, 0x2000}
	};
	static const int kBacks[][2] = {{18, 8}, {24, 2}, {6, 16}, {-18, 8}, {-24, 2}, {-6, 16}};
	uint way = 0;

	if (!body->run && body->extra > kSinged)
		body->run = 1;

	if (!body->run)
		return;

	for (uint i = 0; i < ARRAYSIZE(kCannonLooks); i++) {
		if (body->startPicture == startOf(body, kCannonLooks[i][0]))
			way = i;
	}

	if (body->picture == startOf(body, kCannonLooks[way][2]))
		return;

	body->picture++;
	place(body);

	if (body->picture != startOf(body, kCannonLooks[way][1]))
		return;

	Body *const ball = create(kTypeCannonball, body->x + kMouths[way][0], body->y + kMouths[way][1], true);

	ball->x1 = ball->x2 = ball->x - kBacks[way][0];
	ball->y1 = ball->y2 = ball->y + kBacks[way][1];
	ball->vx = kSpeeds[way][0];
	ball->vy = -kSpeeds[way][1];
	limitSpeed(ball);
}

void LaterSimulation::workCannonball(Body *body) {
	// It just catches the light now and then.
	if (body->picture) {
		body->picture++;

		if (sequenceAt(body) == -1)
			body->picture = 0;
	} else if (!idles(body)) {
		body->picture++;
	}
}

// The dynamite.

void LaterSimulation::setUpDynamite(Body *body) {
	body->fuseX = body->is(kBodyTurned) ? 0x34 : 1;
	body->fuseY = 5;
	setUpTurned(body);
}

void LaterSimulation::blowDynamite(Body *body) {
	explosionAt(body->x - 15, body->y - 19);
	remove(body);
	body->picture = startOf(body, -1) - 1;
}

bool LaterSimulation::hitDynamite(Body *other) {
	if (other->type == kTypeBullet)
		blowDynamite(other->hit);

	return true;
}

void LaterSimulation::workDynamite(Body *body) {
	if (!body->run && body->extra > kSinged)
		body->run = 1;

	if (!body->run)
		return;

	if (sequenceAt(body) == -1) {
		blowDynamite(body);
	} else {
		body->picture++;
		place(body);
	}
}

// The bullet.

bool LaterSimulation::hitBullet(Body *other) {
	switch (other->type) {
	case kTypeBalloon:
		other->run = 1;
		break;

	case kTypeAirship:
	case kTypeAnimal:
		other->run = 2;
		break;

	case kTypeDynamite:
		blowDynamite(other);
		break;

	case kTypeBlimp:
		blowBlimp(other);
		break;

	case kTypeOutlet:
		other->hit->vx--;
		break;

	default:
		break;
	}

	return true;
}

void LaterSimulation::workBullet(Body *body) {
	static const int kFlying = 0x3000;

	if (body->picture) {
		if (sequenceAt(body)) {
			body->picture--;
			remove(body);
		} else {
			body->picture++;
			place(body);
		}

		return;
	}

	if (body->vx == kFlying) {
		body->looks &= ~kBodyTurned;
	} else if (body->vx == -kFlying) {
		body->looks |= kBodyTurned;
	} else {
		body->corners = 0;
		body->vx = body->vy = 0;
		body->picture = 1;
		place(body);
	}

	burnIn(body, 0, 0x18, 0, 0xc);
}

// What gives power.

void LaterSimulation::setUpOutlet(Body *body) {
	setOutline(body, body->picture < 4 ? 0 : 1);

	// Only its switch is there to be hit, and that from one side.
	body->corners = MIN<uint>(body->corners, 1);
	body->picture = (body->picture & 4) | plugsIn(body);
}

bool LaterSimulation::hitOutlet(Body *other) {
	Body *const outlet = other->hit;
	const bool above = (wrap(other->hitAngle + 0x4000) & 0x8000) == 0;

	if (above == (outlet->picture < 4)) {
		outlet->picture ^= 4;
		setUpOutlet(outlet);
		requestSound(kSoundSwitch);
	}

	outlet->run = outlet->picture != outlet->startPicture;

	if (other->type == kTypeBullet)
		other->vx--;

	return false;
}

void LaterSimulation::workOutlet(Body *body) {
	body->looks |= kBodyWorked;
	passPower(body);
}

void LaterSimulation::setUpGenerator(Body *body) {
	body->beltX = 0x49;
	body->beltY = 0xe;
	body->beltSize = 8;
	setOutline(body, 0);
	body->picture = plugsIn(body);
}

void LaterSimulation::workGenerator(Body *body) {
	if (body->run && jammed(body))
		body->run = 0;

	if (body->run) {
		const int start = nthStart(body, plugsIn(body) + 1, 3);
		const int end = nthStart(body, plugsIn(body) + 2, 3);

		if (body->picture < 4)
			body->picture = start;

		if (body->run > 0) {
			if (++body->picture == end)
				body->picture = start;
		} else if (body->picture == start) {
			body->picture = end - 1;
		} else {
			body->picture--;
		}

		place(body);
	}

	passPower(body);
}

void LaterSimulation::setUpPlug(Body *body) {
	setOutline(body, 0);
	body->picture = (body->picture & 4) | plugsIn(body);
}

void LaterSimulation::workPlug(Body *body) {
	body->looks |= kBodyWorked;

	for (int i = 0; i < 2; i++) {
		if (body->plug[i])
			body->plug[i]->run = 1;
	}
}

void LaterSimulation::setUpSolarPanel(Body *body) {
	setOutline(body, 0);
	body->picture = plugsIn(body);
}

/** Whether something is shining at the time. */
bool LaterSimulation::givesLight(const Body *body) const {
	switch (body->type) {
	case kTypeRocket: {
		static const int kLit[] = {9, 0xe, 0x17};
		return body->picture >= startOf(body, kLit[group(body, 0xc, 0x19)]);
	}

	case kTypeBigRocket: {
		static const int kLit[] = {4, 0xf, 0x14};
		return body->picture >= startOf(body, kLit[group(body, 0xd, 0x12)]);
	}

	case kTypeFirework: {
		static const int kLit[] = {0xa, 0xe, 0x11};
		const uint kind = body->picture < startOf(body, 0xc) ? 0 : body->picture < startOf(body, 0x10) ? 1 : 2;
		return body->picture >= startOf(body, kLit[kind]);
	}

	case kTypeMatch:
		return body->picture >= startOf(body, 2);

	case kTypeFlint:
		return body->picture >= startOf(body, 7);

	case kTypeAirship:
		return body->run == 1;

	case kTypeAnimal:
		return body->picture > startOf(body, 5);

	case kTypeFlashlight:
		return (body->nearX >= 0) == body->is(kBodyTurned);

	case kTypeBulb:
	case kTypeLamp:
	case kTypeExplosion:
	case kTypeCandle:
	case kTypeTorch:
		return true;

	default:
		return false;
	}
}

void LaterSimulation::workSolarPanel(Body *body) {
	static const int kStillPanels = 8;

	body->looks |= kBodyWorked;

	if ((_steps & 7) == 4) {
		body->run = 0;
		findNear(body, kAllOnes, -26, 0x1a, -26, 0x1a);

		for (const Body *other = body->near; other; other = other->near) {
			if (other->run && givesLight(other))
				body->run = 1;
		}

		body->picture = (body->picture & ~4) | (body->run ? 4 : 0);
	}

	// Some of them shine as well.
	if (startOf(body, -1) > kStillPanels) {
		const int start = nthStart(body, plugsIn(body) + 1);
		const int end = nthStart(body, plugsIn(body) + 2);

		if (!body->run)
			body->picture = plugsIn(body);
		else if (body->picture1 < start || body->picture1 + 1 >= end)
			body->picture = start;
		else
			body->picture = body->picture1 + 1;

		place(body);
	}

	passPower(body);
}

// The remote control, and what it sets off.

void LaterSimulation::setUpDetonator(Body *body) {
	static const int kHandle[] = {5, 5, 7, 0xa, 0xe};

	body->tieX[0] = 0x12;
	body->tieY[0] = kHandle[CLIP(body->picture, 0, 4)];
	setOutline(body, body->picture ? 1 : 0);
}

bool LaterSimulation::hitDetonator(Body *other) {
	if (!other->hit->run && !other->hitAngle)
		other->hit->run = 1;

	return true;
}

void LaterSimulation::workDetonator(Body *body) {
	if (!body->run)
		return;

	body->picture++;

	if (sequenceAt(body) == -1) {
		body->picture--;

		if (body->run != 2) {
			body->run = 2;

			if (body->link[1])
				body->link[1]->run = 1;
		}
	} else {
		setUpDetonator(body);
		place(body);
	}
}

bool LaterSimulation::pulledDetonator(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	if (easesOff(body, effect))
		return false;

	const int way = effect & (kUp | kDown);

	if (way == kUp || (way == kDown && body->picture))
		return true;

	if (way == kDown && !(effect & kTrying) && !body->run)
		body->run = 1;

	return false;
}

void LaterSimulation::setUpHook(Body *body) {
	body->tieX[0] = 0xe;
	body->tieY[0] = body->is(kBodyUpsideDown) ? 8 : 7;
	setOutline(body, 0);
}

void LaterSimulation::workHook(Body *body) {
	if (!body->picture) {
		if (--_idle[body->type] >= 0)
			return;

		_idle[body->type] = below(100) + 0x14;
		body->picture = 1;
	} else {
		body->picture++;

		if (sequenceAt(body) == -1)
			body->picture = 0;
	}

	place(body);
}

// The electric fan.

void LaterSimulation::workFan(Body *body) {
	if (body->run) {
		if (!body->picture) {
			body->picture = 2;
		} else {
			body->picture++;

			if (sequenceAt(body))
				body->picture = 1;
		}

		const bool turned = body->is(kBodyTurned);
		const int left = turned ? body->width : -0x100;

		findIn(body, kAllOnes, left, left + 0x100, 0, body->height);

		for (Body *other = body->near; other; other = other->near) {
			if (other->state & kBodyLoose) {
				const int blown = ((turned ? 0x1000 : -0x1000) * (0x100 - ABS(other->nearX))) >> 8;

				other->vx += other->mass ? blown / other->mass : 0;
				limitSpeed(other);
				blowOut(other);
			} else if (other->type == kTypeWindmill && ABS(other->nearX) < 200) {
				other->run = 1;
				other->extra = 0x14;
			}
		}
	} else {
		body->picture = 0;
	}

	place(body);
}

// What gives light.

bool LaterSimulation::hitFlashlight(Body *other) {
	if (side(other->hit, other) == 0)
		other->hit->run = 1;

	return true;
}

void LaterSimulation::workFlashlight(Body *body) {
	if (body->run && body->picture != 2) {
		body->picture++;
		place(body);
	}
}

void LaterSimulation::setUpBulb(Body *body) {
	const bool tugged = body->picture > 0 && body->picture < startOf(body, 3);

	body->tieX[0] = tugged ? 0x14 : 0x15;
	body->tieY[0] = tugged ? 0x4d : 0x3f;
	setOutline(body, 0);
}

void LaterSimulation::workBulb(Body *body) {
	if (!body->run)
		return;

	body->picture++;

	if (sequenceAt(body) == -1)
		body->picture = startOf(body, 3);

	setUpBulb(body);
	place(body);
}

bool LaterSimulation::pulledBulb(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	if (easesOff(body, effect))
		return false;

	const int way = effect & (kUp | kDown);

	if (way == kUp || (way == kDown && body->run))
		return true;

	if (way == kDown && !(effect & kTrying) && !body->run)
		body->run = 1;

	return false;
}

void LaterSimulation::workLamp(Body *body) {
	if (body->run) {
		body->picture++;

		if (sequenceAt(body) == -1)
			body->picture = 1;
	} else {
		body->picture = 0;
	}
}

void LaterSimulation::workMagnifier(Body *body) {
	const bool turned = body->is(kBodyTurned);
	bool lit = false;
	bool settled = false;
	Body *target = nullptr;
	int nearest = 400;

	findNear(body, kAllOnes, -32, 0x20, 0, 0);

	for (Body *other = body->near; other && !(lit && settled); other = other->near) {
		switch (other->type) {
		case kTypeFlashlight:
		case kTypeBulb:
		case kTypeLamp:
		case kTypeCandle:
		case kTypeMatch:
		case kTypeFlint:
		case kTypeAirship:
		case kTypeTorch:
			// Those that are out can be lit.
			if (!other->picture)
				break;

			if (lit)
				continue;

			lit = turned ? other->nearX > 0 : other->nearX < 0;

			if ((other->type == kTypeFlashlight && other->is(kBodyTurned) != turned)
					|| ((other->type == kTypeMatch || other->type == kTypeFlint || other->type == kTypeAirship)
						&& !givesLight(other)))
				lit = false;

			continue;

		default:
			break;
		}

		if (!(other->more & kBodyBurns) || other->run || settled)
			continue;

		const int fuse = other->x + other->fuseX;
		const int away = turned ? body->x - fuse : fuse - (body->x + body->solidWidth);
		const int off = ABS(body->y + 0xb - (other->y + other->fuseY));

		if (!(turned ? other->nearX < 0 : other->nearX > 0) || away >= 0x30 || off > away)
			continue;

		if (body->plug[0] == other) {
			target = other;
			settled = true;
		} else if (ABS(other->nearX) < ABS(nearest)) {
			nearest = other->nearX;
			target = other;
		}
	}

	body->plug[0] = lit ? target : nullptr;

	if (body->plug[0])
		body->plug[0]->extra++;
}

// The pistol.

void LaterSimulation::setUpPistol(Body *body) {
	const bool cocked = body->picture == 1;

	body->extra = body->count;
	body->tieX[0] = body->is(kBodyTurned) ? (cocked ? 0x2b : 0x28) : (cocked ? 0x18 : 0x1b);
	body->tieY[0] = 0x20;
	setUpTurned(body);
}

void LaterSimulation::workPistol(Body *body) {
	if (!body->run || !body->extra)
		return;

	if (body->picture == startOf(body, 4)) {
		body->extra--;
		body->picture = 0;
		body->run = 0;
		return;
	}

	const int left = body->extra;

	body->picture++;
	place(body);
	setUpPistol(body);
	body->extra = left;

	if (body->picture != startOf(body, 5))
		return;

	const bool turned = body->is(kBodyTurned);
	Body *const bullet = create(kTypeBullet, body->x + (turned ? -26 : 0x42), body->y + 0xd, true);

	if (turned)
		bullet->looks |= kBodyTurned;

	setUpTurned(bullet);
	bullet->x1 = bullet->x2 = bullet->x + (turned ? 0x18 : -0x18);
	bullet->y1 = bullet->y2 = bullet->y;
	bullet->vx = turned ? -0x3000 : 0x3000;
	limitSpeed(bullet);
	place(bullet);
}

bool LaterSimulation::pulledPistol(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	if (easesOff(body, effect))
		return false;

	const int way = effect & (kSidewaysLeft | kSidewaysRight);
	const int trigger = body->is(kBodyTurned) ? kSidewaysRight : kSidewaysLeft;
	const int wrong = body->is(kBodyTurned) ? kSidewaysLeft : kSidewaysRight;

	// A match is pulled at from its other side.
	const bool match = body->type == kTypeMatch;
	const int pulls = match ? (body->is(kBodyTurned) ? kSidewaysLeft : kSidewaysRight) : trigger;
	const int holds = match ? (body->is(kBodyTurned) ? kSidewaysRight : kSidewaysLeft) : wrong;

	if (way == holds || (way == pulls && body->run))
		return true;

	if (way == pulls && !(effect & kTrying))
		body->run = 1;

	return false;
}

// The monkey on a bicycle.

void LaterSimulation::setUpMonkey(Body *body) {
	const bool turned = body->is(kBodyTurned);
	const bool raised = body->picture < startOf(body, 4) || body->picture == startOf(body, 8);

	body->tieX[0] = raised ? (turned ? 3 : 0x62) : (turned ? 9 : 0x5c);
	body->tieY[0] = raised ? 0x42 : 0x47;
	body->beltX = turned ? 0x47 : 0x22;
	body->beltY = 0x42;
	body->beltSize = 7;
	setUpTurned(body);
}

bool LaterSimulation::hitMonkey(Body *other) {
	Body *const monkey = other->hit;
	const uint at = side(monkey, other);

	if (monkey->count)
		return true;

	if (at < 5) {
		monkey->count = 0x30;
		monkey->run = 0;
		monkey->picture = startOf(monkey, monkey->picture < startOf(monkey, 4) ? 8 : 7);
	} else if (at == 5 && monkey->picture >= startOf(monkey, 9) && monkey->picture < startOf(monkey, 7)) {
		other->vx += monkey->is(kBodyTurned) ? 0x800 : -0x800;
	}

	return true;
}

void LaterSimulation::workMonkey(Body *body) {
	const int sits = startOf(body, 4);
	const int rides = startOf(body, 5);
	const int stunned = startOf(body, 7);
	const int stunnedUp = startOf(body, 8);

	if (body->belt && !body->belt->is(kBodyDrives)) {
		const bool riding = body->picture >= startOf(body, 9) && body->picture < stunned;

		body->belt->run = riding ? body->run * 2 : 0;
	}

	if (body->count) {
		if (!--body->count) {
			if (body->picture >= stunnedUp) {
				body->picture = 0;
			} else {
				body->run = body->is(kBodyTurned) ? 1 : -1;
				body->picture = rides;
			}
		} else if (++body->picture == stunnedUp) {
			body->picture = stunned;
		} else if (body->picture == startOf(body, -1)) {
			body->picture = stunnedUp;
		}
	} else if (body->run) {
		if (body->picture < sits)
			body->picture = sits - 1;

		if (++body->picture == stunned)
			body->picture = rides;
	} else {
		if (body->picture) {
			if (body->picture < sits && ++body->picture == sits)
				body->picture = 0;
		} else if (--_idle[body->type] < 0) {
			body->picture++;
			_idle[body->type] = below(200) + 0x28;
		}
	}

	if (body->picture != body->picture1) {
		setUpMonkey(body);
		place(body);
	}
}

bool LaterSimulation::pulledMonkey(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	if (easesOff(body, effect))
		return false;

	const int way = effect & (kUp | kDown);

	if (way == kUp)
		return true;

	if (way == kDown) {
		if (body->picture == startOf(body, 8))
			body->picture = startOf(body, 7);
		else if (body->run || body->picture >= startOf(body, 4))
			return true;

		if (!(effect & kTrying) && !body->run)
			body->run = body->is(kBodyTurned) ? 1 : -1;
	}

	return false;
}

// What flies about on its own.

bool LaterSimulation::setsOff(Body *other) {
	other->hit->run = 1;
	return true;
}

void LaterSimulation::setUpWanderer(Body *body) {
	if (body->picture)
		setUpBare(body);
	else
		setOutline(body, 0);
}

void LaterSimulation::workWanderer(Body *body) {
	if (!body->run)
		return;

	body->picture++;

	if (sequenceAt(body) == -1)
		body->picture = 1;

	if (--body->count <= 0) {
		body->count = below(200) + 0x14;
		body->vx = below(0x400) - 0x200;
		body->vy = below(0x400) - 0x200;
	}

	setUpWanderer(body);
}

bool LaterSimulation::hitFlyer(Body *other) {
	Body *flyer = other->hit;
	Body *victim = other;
	int angle = other->hitAngle;

	if (other->type == kTypeFlyer) {
		other->looks ^= kBodyTurned;
		setUpTurned(other);
		flyer = other;
		victim = other->hit;
		angle += 0x8000;
	}

	if (victim->type != kTypeBalloon && victim->type != kTypeAirship && victim->type != kTypeAnimal)
		return true;

	// It pops them with its beak.
	if (((wrap(angle) & 0x8000) != 0) != flyer->is(kBodyTurned))
		victim->run = victim->type == kTypeAirship ? 2 : 1;

	return true;
}

void LaterSimulation::workFlyer(Body *body) {
	body->vx = body->is(kBodyTurned) ? 0x200 : -0x200;
	body->picture++;

	if (sequenceAt(body) == -1)
		body->picture = 0;
}

// The boxing glove.

void LaterSimulation::setUpGlove(Body *body) {
	const bool out = body->picture == nthStart(body, 1, 2);

	setOutline(body, (body->is(kBodyTurned) ? 2 : 0) + (out ? 1 : 0));
}

bool LaterSimulation::hitGlove(Body *other) {
	if (other->hitAngle == (other->hit->is(kBodyTurned) ? 0x4000 : -0x4000))
		other->hit->run = 1;

	return true;
}

/** Break or set off what gets a blow from the side. */
void LaterSimulation::strikeFace(Body *body) {
	if (body->type == kTypeMouseCage)
		startMouse(body);
	else if (body->type == kTypeBowl)
		breakBowl(body);
	else if (body->type == kTypeFlint)
		body->run = 1;
}

void LaterSimulation::workGlove(Body *body) {
	if (body->run && body->picture != nthStart(body, 1, 2)) {
		body->picture++;
		setUpGlove(body);
		place(body);
	}

	if (body->picture != 4 && body->picture != 5)
		return;

	const bool turned = body->is(kBodyTurned);

	if (turned)
		findIn(body, kAllOnes, 0x30, body->picture == 4 ? 0x50 : 0x82, 0, 0x1f);
	else
		findIn(body, kAllOnes, body->picture == 4 ? -32 : -82, 0, 0, 0x1f);

	for (Body *other = body->near; other; other = other->near) {
		if (other->state & kBodyLoose) {
			const int push = MIN(pushOn(other, 0x1c00, 0xc00), 0x1a00);

			swat(other, turned ? push : -push);
		} else {
			strikeFace(other);
		}
	}
}

// The rocket.

void LaterSimulation::setUpRocket(Body *body) {
	static const int kFuses[][2] = {{0x2a, 0x50}, {0x04, 0x2a}, {0x50, 0x2a}};
	const uint way = group(body, 0xc, 0x19);

	body->fuseX = kFuses[way][0];
	body->fuseY = kFuses[way][1];
	setOutline(body, way);
}

void LaterSimulation::workRocket(Body *body) {
	static const int kRests[] = {2, 0xc, 0x19};
	static const int kCatches[] = {0x11, 0x12, 0x15};
	static const int kLifts[] = {9, 0xe, 0x17};
	static const int kBlazes[] = {8, 0xf, 0x18};
	static const int kEnds[] = {0xc, 0x19, -1};
	const uint way = group(body, 0xc, 0x19);
	const int catches = startOf(body, kCatches[way]);

	if (!body->run && body->extra > kSinged)
		body->run = 1;

	if (!body->run) {
		if (body->picture != startOf(body, kRests[way]) && ++body->picture == catches)
			body->picture = startOf(body, kRests[way]);

		if (!idles(body))
			body->picture++;

		return;
	}

	const int lifts = startOf(body, kLifts[way]);

	body->picture = body->picture < catches ? catches : body->picture + 1;

	if (body->picture == startOf(body, kEnds[way]))
		body->picture = startOf(body, kBlazes[way]);

	if (body->picture >= lifts) {
		if (way == 0) {
			body->hit = nullptr;
			body->vy -= 0x400;
		} else {
			body->vx += way == 1 ? 0x400 : -0x400;
		}

		limitSpeed(body);
	}

	place(body);

	if (body->picture < lifts)
		return;

	if (way == 0)
		burnIn(body, 0x22, 0x31, 0x3c, 0x60);
	else if (way == 1)
		burnIn(body, -10, 0x17, 0x23, 0x32);
	else
		burnIn(body, 0x3c, 0x60, 0x22, 0x31);
}

// The scissors, and the snips for steel cable.

void LaterSimulation::setUpScissors(Body *body) {
	const bool shut = body->type == kTypeScissors ? body->picture > startOf(body, 0xb) : body->picture != 0;

	setOutline(body, (body->is(kBodyTurned) ? 2 : 0) + (shut ? 1 : 0));
}

bool LaterSimulation::hitScissors(Body *other) {
	Body *const scissors = other->hit;

	if (scissors->picture && (scissors->type != kTypeScissors || scissors->picture >= startOf(scissors, 0xb)))
		return true;

	switch (side(scissors, other)) {
	case 0:
	case 1:
	case 5:
	case 6:
		scissors->run = 1;
		break;

	case 3:
		if (other->type == kTypeBalloon || other->type == kTypeAnimal)
			other->run = 1;
		else if (other->type == kTypeAirship)
			other->run = 2;
		break;

	default:
		break;
	}

	return true;
}

void LaterSimulation::cutRopes(Body *scissors, const Line &blades) {
	Common::Array<Rope *> ropes = _ropes;

	for (uint i = 0; i < ropes.size(); i++) {
		Rope *const rope = ropes[i];

		if (!rope->owner || !rope->end[0] || !rope->end[1])
			continue;

		if (rope->owner->type != kTypeRope && !(scissors->type == kTypeSnips && rope->owner->type == kTypeCable))
			continue;

		Body *before = rope->end[0];
		Body *next = before->link[rope->slot[0]];
		int out = rope->slot[0];

		while (before && next) {
			// A rope goes on from the other side of a pulley.
			const bool last = next == rope->end[1];
			const int from = before == rope->end[0] ? out : 1;
			const int in = last ? rope->slot[1] : 0;
			const Line run = {
				before->drawX + before->tieX[from] - scissors->x, before->drawY + before->tieY[from] - scissors->y,
				next->drawX + next->tieX[in] - scissors->x, next->drawY + next->tieY[in] - scissors->y
			};
			int x, y;

			if (cross(blades, run, x, y, true)) {
				Body *const one = create(kTypeLooseEnd, scissors->x + x, scissors->y + y, true);
				Body *const two = create(kTypeLooseEnd, scissors->x + x, scissors->y + y, true);
				Body *const owner = create(rope->owner->type, 0, 0, false);
				Rope *const rest = new Rope();

				_ropes.push_back(rest);
				rest->owner = owner;
				owner->rope[0] = rest;
				rest->end[0] = two;
				rest->end[1] = rope->end[1];
				rest->slot[0] = 0;
				rest->slot[1] = rope->slot[1];
				two->link[0] = next;
				two->rope[0] = rest;

				if (next->type == kTypePulley) {
					next->link[1] = two;
					next->rope[1] = rest;
				} else {
					next->link[in] = two;
				}

				rest->end[1]->rope[rest->slot[1]] = rest;
				rope->end[1] = one;
				rope->slot[1] = 0;
				one->link[0] = before;
				one->rope[0] = rope;
				before->link[before->type == kTypePulley ? 0 : out] = one;

				Body *const ends[] = {one, two};

				for (uint k = 0; k < 2; k++) {
					ends[k]->x1 = ends[k]->x2 = ends[k]->x;
					ends[k]->y1 = ends[k]->y2 = ends[k]->y;
				}

				Rope *const both[] = {rope, rest};

				for (uint k = 0; k < 2; k++) {
					tieLengths(both[k]);

					for (int end = 0; end < 2; end++) {
						both[k]->x[1][end] = both[k]->x[2][end] = both[k]->x[0][end];
						both[k]->y[1][end] = both[k]->y[2][end] = both[k]->y[0][end];
					}
				}

				break;
			}

			if (last)
				break;

			before = next;
			next = next->link[0];
		}
	}
}

void LaterSimulation::workScissors(Body *body) {
	static const Line kBlades[2][2] = {
		{{0x20, 0x11, 0x39, 0x11}, {-2, 0x11, 0x17, 0x11}},
		{{0x31, 0xf, 0x39, 0xf}, {-2, 0xf, 6, 0xf}}
	};
	const bool snips = body->type == kTypeSnips;
	const int cuts = startOf(body, snips ? 6 : 3);

	if (body->run) {
		if (body->picture < cuts) {
			cutRopes(body, kBlades[snips ? 1 : 0][body->is(kBodyTurned) ? 1 : 0]);
			body->picture = cuts;
			setUpScissors(body);
		} else if (body->picture != startOf(body, snips ? 3 : 4)) {
			body->picture++;
		} else {
			return;
		}

		place(body);
	} else if (!snips) {
		if (body->picture) {
			if (++body->picture == startOf(body, 0xb))
				body->picture = 0;
		} else if (!idles(body)) {
			body->picture++;
		}
	}
}

// The trampoline.

bool LaterSimulation::hitTrampoline(Body *other) {
	if (other->hitSide != 0 || other->is(kBodyByCorners))
		return true;

	other->hit->run = 1;
	other->hit->picture = 0;
	other->hit = nullptr;
	other->state &= ~kBodyResting;
	other->fineY = other->y * kFraction;
	other->vy = -ABS<int>(other->vy) - 0x800;
	limitSpeed(other);
	return false;
}

void LaterSimulation::workTrampoline(Body *body) {
	const int end = startOf(body, 4);

	if (!body->run || body->picture == end)
		return;

	if (++body->picture == end)
		body->run = 0;

	place(body);
}

// The windmill, and the motor.

void LaterSimulation::setUpWindmill(Body *body) {
	body->beltX = body->beltY = 0x1a;
	body->beltSize = 3;
	setOutline(body, 0);
}

void LaterSimulation::workWindmill(Body *body) {
	body->run = body->extra && --body->extra ? 1 : 0;

	if (body->belt && !body->belt->is(kBodyDrives))
		body->belt->run = body->run ? (body->is(kBodyTurned) ? -2 : 2) : 0;

	if (body->run) {
		body->picture++;

		if (sequenceAt(body) == -1)
			body->picture = 1;
	} else {
		body->picture = 0;
	}

	if (body->picture != body->picture1)
		place(body);
}

void LaterSimulation::setUpMotor(Body *body) {
	body->beltX = body->is(kBodyTurned) ? 0x38 : 9;
	body->beltY = 0x1d;
	body->beltSize = 8;
	setUpTurned(body);
}

void LaterSimulation::workMotor(Body *body) {
	if (body->belt && !body->belt->is(kBodyDrives))
		body->belt->run = body->run ? (body->is(kBodyTurned) ? -2 : 2) : 0;

	if (body->run) {
		body->picture++;

		if (sequenceAt(body) == -1)
			body->picture = nthStart(body, 1, 2);
	} else {
		body->picture = 0;
	}

	if (body->picture != body->picture1)
		place(body);
}

// The explosion.

void LaterSimulation::workExplosion(Body *body) {
	body->run = 1;
	body->picture++;

	if (sequenceAt(body) == -1) {
		body->picture--;
		remove(body);
	} else {
		place(body);
	}

	if (body->picture != 1 || body->gone())
		return;

	// It reaches as far whatever size it is drawn.
	const auto setReach = [&](int picture, int width, int height) {
		body->picture = picture;
		place(body);
		body->width = width;
		body->height = height;
	};

	setReach(0, 0x48, 0x42);
	findNear(body, kAllOnes, -40, 0x14, -24, 8);
	setReach(1, 0x85, 0x79);

	for (Body *other = body->near, *next; other; other = next) {
		next = other->near;

		if (other->state & kBodyLoose) {
			switch (other->type) {
			case kTypeBalloon:
				other->run = 1;
				break;

			case kTypeAirship:
			case kTypeAnimal:
				other->run = 2;
				break;

			case kTypeDynamite:
				blowDynamite(other);
				break;

			case kTypeBomb:
				blowBomb(other);
				break;

			default:
				launch(other, angleBetween(body, other), pushOn(other, 0x1800, 0x800));
				stun(other);
				break;
			}
		} else {
			switch (other->type) {
			case 0x01:
			case 0x30:
			case 0x3c:
			case 0x53:
			case 0x55:
			case 0x7d:
				splitWall(other, body);
				break;

			case kTypeMouseCage:
				startMouse(other);
				break;

			case kTypeBowl:
				breakBowl(other);
				break;

			case kTypeBlimp:
				blowBlimp(other);
				break;

			default:
				break;
			}
		}
	}

	place(body);
}

/** Take out the bit of a wall that something blew up at. */
void LaterSimulation::splitWall(Body *wall, const Body *blast) {
	const bool lies = wall->solidWidth > wall->solidHeight;
	const int middle = lies ? blast->x + (blast->width >> 1) : blast->y + (blast->height >> 1);
	const int from = ((middle - 64) & ~15) + 8;
	const int to = ((middle + (lies ? 0x18 : 8)) & ~15) + 8;
	const int start = lies ? wall->x : wall->y;
	const int end = start + (lies ? wall->solidWidth : wall->solidHeight);

	auto resize = [&](Body *body, int first, int last) {
		(lies ? body->solidWidth : body->solidHeight) = last - first;
		setPlace(body, lies ? first : body->x, lies ? body->y : first);
		setUpWall(body);
	};

	if (end <= from || start >= to)
		return;

	if (start >= from && end <= to) {
		remove(wall);
	} else if (start < from && end > to) {
		Body *const rest = create(wall->type, wall->x, wall->y, false);

		rest->looks = wall->looks;
		rest->picture = wall->picture;
		rest->solidWidth = wall->solidWidth;
		rest->solidHeight = wall->solidHeight;
		resize(rest, to, end);
		resize(wall, start, from);
	} else if (start < from) {
		resize(wall, start, from);
	} else {
		resize(wall, to, end);
	}
}

// The mouse that runs about.

void LaterSimulation::workMouse(Body *body) {
	static const int kRuns[2][5] = {{1, 7, 8, 0xa, 9}, {0xb, 0xc, 0xd, -1, 0xe}};
	static const int kStrides[] = {0, 5, 26, 17, -4, 26, 14, -4};
	const int climbs = startOf(body, 0xa);
	const int stands = startOf(body, 0xb);
	const int start = body->x;
	const uint kind = body->picture < climbs ? 0 : 1;
	const int sits = startOf(body, kRuns[kind][0]);
	const int runs = startOf(body, kRuns[kind][1]);
	const int stops = startOf(body, kRuns[kind][3]);
	bool running = false;

	if (body->picture == startOf(body, 1) || body->picture == stands) {
		// It sits there.
	} else if (body->picture >= runs && body->picture < stops) {
		running = true;
		body->picture++;

		const int stride = kStrides[CLIP(body->picture - runs, 0, (int)ARRAYSIZE(kStrides) - 1)];

		body->x += body->is(kBodyTurned) ? -stride : stride;

		if (body->picture == stops)
			body->picture = sits;
	} else {
		body->picture++;

		if (sequenceAt(body)) {
			body->picture = sits;
			place(body);
		}
	}

	if ((body->picture < runs || body->picture >= stops) && (body->state & kBodyResting)) {
		static const int kNone = 400;
		const int fears = running ? 0xa0 : 0x40;
		int cat = kNone;
		int cheese = kNone;
		int at = 0;

		auto turn = [&](bool turned) {
			const uint16 before = body->looks;

			body->looks = (before & ~kBodyTurned) | (turned ? kBodyTurned : 0);

			if (body->looks == before)
				return true;

			setUpTurned(body);

			if (!blocked(body))
				return true;

			body->looks = before;
			setUpTurned(body);
			return false;
		};

		findNear(body, kLooseOnes, -0x100, 0x100, -8, 8);

		for (const Body *other = body->near; other; other = other->near) {
			if (other->type == kTypeCat && ABS(other->nearX) <= fears && ABS(other->nearX) < ABS(cat))
				cat = other->nearX;

			if ((body->picture < climbs || body->picture >= stands) && other->type == kTypeCheese
					&& ABS(other->nearX) < ABS(cheese)) {
				if (body->x + 0x10 < other->x || other->x + other->width + 2 < body->x) {
					cheese = other->nearX;
				} else {
					at = body->x > other->x + 8 ? 2 : 1;
					cheese = 0;
				}
			}
		}

		if (cat == kNone && cheese != kNone) {
			if ((body->picture < climbs || body->picture >= stands) && at) {
				body->picture = climbs;
				turn(at == 2);
			} else {
				cat = -cheese;
			}
		}

		if (cat != kNone) {
			const int before = body->picture;

			body->picture = startOf(body, running ? kRuns[kind][2] : kRuns[kind][1]);

			if (!turn(cat >= 0)) {
				body->picture = before;
				cat = kNone;
			}
		}

		// It looks about when nothing is after it.
		if (cat == kNone && --_idle[body->type] <= 0) {
			body->picture = startOf(body, kRuns[kind][4]);
			_idle[body->type] = 0x78;
		}
	}

	if (body->picture == body->picture1)
		return;

	if (body->x != start)
		body->fineX = body->x * kFraction;

	place(body);
}

// The candle.

void LaterSimulation::setUpCandle(Body *body) {
	body->fuseX = body->is(kBodyTurned) ? 4 : 0x30;
	body->fuseY = 3;
	setUpTurned(body);
}

void LaterSimulation::workCandle(Body *body) {
	const int lit = startOf(body, 2);

	if (!body->run && body->extra > kSinged)
		body->run = 1;

	if (body->run) {
		if (body->picture < lit) {
			body->picture = lit;
		} else {
			body->picture++;

			if (sequenceAt(body) == -1)
				body->picture = lit;
		}

		place(body);

		if (body->is(kBodyTurned))
			burnIn(body, -5, 0xa, -24, 5);
		else
			burnIn(body, 0x28, 0x37, -24, 5);
	} else {
		if (body->picture) {
			if (++body->picture == lit)
				body->picture = 0;
		} else if (!idles(body)) {
			body->picture++;
		} else {
			return;
		}

		place(body);
	}
}

// The vacuum cleaner.

bool LaterSimulation::hitVacuum(Body *other) {
	if (!other->hit->run || (side(other->hit, other) != 5 && other->hitAngle != -0x8000))
		return true;

	if (other->type == kTypeBalloon)
		other->run = 1;
	else
		remove(other);

	return false;
}

void LaterSimulation::workVacuum(Body *body) {
	static const int kTop = 0x400;

	if (body->run) {
		body->picture++;

		if (sequenceAt(body) == -1)
			body->picture = 1;

		findNear(body, kLooseOnes, 0, 0, 0, 0x40);

		const int mouth = body->x + (body->is(kBodyTurned) ? 0x2c : 0x10);
		int pull = 0;

		for (Body *other = body->near, *next; other; other = next) {
			const int middle = other->x + (other->width >> 1);

			next = other->near;

			if (other->y > body->y + 0x1f) {
				other->state &= ~kBodyResting;

				if (mouth - 16 <= middle && mouth + 16 >= middle && other->y < body->y + 0x21) {
					if (other->type == kTypeBalloon)
						other->run = 1;
					else
						remove(other);
				}

				if (other->vy > -kTop) {
					const int strength = other->mass >= 0xc9 ? 0x80 : other->mass >= 0x97 ? 0x100 : pushOn(other, 0xc00, 0x200);

					pull = (strength * (0x50 - ABS(other->nearY))) >> 6;
					other->vy -= pull;
					limitSpeed(other);

					if (other->vy < -kTop)
						other->vy = -kTop;
				}

				if (other->y != other->y2) {
					const int half = pull >> 1;

					if (other->type == kTypeMel && other->picture < 6) {
						other->picture = 6;
						place(other);
					}

					if (mouth - 4 > middle) {
						if (other->vx < 0x200)
							other->vx = MIN(other->vx + half, 0x200);
					} else if (mouth + 4 < middle) {
						if (other->vx > -0x200)
							other->vx = MAX(other->vx - half, -0x200);
					} else if (other->vx > 0) {
						other->vx = MAX(other->vx - half, 0);
					} else {
						other->vx = MIN(other->vx + half, 0);
					}
				}
			}

			if (other->type == kTypeCandle)
				blowOut(other);
		}
	} else {
		body->picture = 0;
	}

	if (body->picture != body->picture1)
		place(body);
}

// The nail.

uint LaterSimulation::nailFacing(const Body *nail) const {
	if (nail->picture < startOf(nail, 8))
		return 0;

	if (nail->picture < startOf(nail, 0xb))
		return 1;

	return nail->picture < startOf(nail, 0xd) ? 2 : 3;
}

void LaterSimulation::setUpNail(Body *body) {
	setOutline(body, nailFacing(body));
}

bool LaterSimulation::hitNail(Body *other) {
	static const int kPoints[] = {0x4000, 0xc000, 0, 0x8000};

	if (other->type != kTypeBalloon && other->type != kTypeAirship && other->type != kTypeAnimal)
		return true;

	if (!(wrap(kPoints[nailFacing(other->hit)] + other->hitAngle) & 0x8000)
			&& other->hitSide == 2 && other->is(kBodyByCorners))
		other->run = other->type == kTypeAirship ? 2 : 1;

	return true;
}

} // End of namespace Tim
