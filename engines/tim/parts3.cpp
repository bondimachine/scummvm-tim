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

static const uint16 kSoundAlarm = 0xc40;
static const uint16 kSoundSnap = 0xc41;
static const uint16 kSoundWind = 0xca5;

/** The four ways through a pipe, or that a beam of light goes. */
enum {
	kWayRight = 0,
	kWayLeft = 1,
	kWayDown = 2,
	kWayUp = 3,
	kNoWay = 4
};

// Mel.

void LaterSimulation::setUpMel(Body *body) {
	body->count = body->picture;
	body->run = 0;
	setOutline(body, body->picture == startOf(body, -1) ? 1 : 0);
}

bool LaterSimulation::hitMel(Body *other) {
	Body *mel = other->hit;
	Body *victim = other;

	if (other->type == kTypeMel) {
		mel = other;
		victim = other->hit;
	} else {
		mel->count = 1;
	}

	const int angle = other->hitAngle;

	if (mel->picture < startOf(mel, 8) || mel->picture >= startOf(mel, 9)) {
		// He turns round where he cannot go on.
		if (mel->picture == startOf(mel, -1)
				|| (mel->is(kBodyTurned) ? angle >= -0x2000 : angle <= 0x2000))
			return true;

		mel->looks ^= kBodyTurned;
	} else if (victim->type != 0x27 && (wrap(angle - 0x4000) & 0x8000)) {
		if (mel->vy < 0x1000 && ABS<int>(mel->vx) < 0xc00) {
			mel->picture = mel->startPicture ? mel->startPicture + 1 : 0;
		} else {
			mel->picture = startOf(mel, 9);
			mel->extra = mel->vy > 0x1c00 ? 1 : 0;
		}

		if (!angle) {
			mel->vy = 0;

			if (victim->type != kTypeConveyor || !victim->run)
				mel->vx = 0;
		}
	}

	place(mel);
	return true;
}

void LaterSimulation::workMel(Body *body) {
	// How far he gets with each frame, on the flat and on slopes. Up to the
	// third game some slopes have it read on past the end of it.
	static const int kFlat = 17;
	static const int kSteps[] = {
		2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
		5, 2, 11, 5, 4, 4, 8, 10, 3, -20, 10, 0, 3, 2, 1, 3, 1, 0, 2, 5, 4, 8, 13, 4, 14, 1, 6, 8, 10, 4
	};
	auto stepOf = [](int at) { return kSteps[CLIP(at, 0, (int)ARRAYSIZE(kSteps) - 1)]; };
	const int walks = startOf(body, 3);
	const int strides = startOf(body, 0xf);
	const int climbs = startOf(body, 0x10);
	const int looks = startOf(body, 0x14);
	const int stands = startOf(body, 0x19);
	const int falls = startOf(body, 8);
	const int lands = startOf(body, 9);
	const int flat = startOf(body, -1);

	if (body->picture >= lands) {
		if (++body->picture == startOf(body, 0xb)) {
			if (!body->extra) {
				if (body->picture)
					body->picture = body->startPicture + 1;
				else
					body->picture = body->count ? stands : 0;
			}
		} else if (body->picture == flat) {
			body->picture = startOf(body, 0x33);
		}

		place(body);

		if (body->picture == flat)
			setUpMel(body);

		return;
	}

	if (body->picture >= falls) {
		body->count = 1;

		if (++body->picture == lands)
			body->picture = falls + 1;

		place(body);
		return;
	}

	const bool floats = (body->more & kBodyFallsUp) != 0;

	if (floats && !body->run) {
		body->run = 1;
	} else if (floats) {
		body->picture = falls;
		body->vx >>= 2;
		body->run = 0;
	} else if (ABS<int>(body->vy) > 0x600 && !body->hit) {
		if (body->run > 2) {
			body->picture = falls;
			body->run = 0;
		} else {
			body->run++;
		}
	} else {
		body->run = 0;
	}

	if (body->picture == strides || body->picture == stands) {
		body->y += 4;

		if (!blocked(body)) {
			body->picture = falls;
			body->run = 0;
		}

		body->y -= 4;
	}

	if (body->picture == falls) {
		// Down he goes.
	} else if (!body->count) {
		if (++body->picture == looks && below(2))
			body->picture = 0;

		if (body->picture == stands)
			body->picture = below(2) ? looks : 0;
	} else {
		const bool second = body->picture >= strides;

		if (++body->picture <= stands)
			body->picture = stands + 1;

		if (!(body->hit && body->hit->run && body->hit->type == kTypeConveyor)) {
			const int turned = body->is(kBodyTurned);
			const int along = second ? stepOf(kFlat + body->picture - climbs) : 2;
			const bool down = body->hit && !floats
				&& (turned ? (body->hitAngle > 0) : (body->hitAngle < 0));

			body->x += turned ? -along : along;

			// Going downhill he has to keep his feet on the ground.
			if (down) {
				body->y += second && _rules >= kRulesNewest ? along
						: stepOf(body->picture - walks + (second && turned ? kFlat : 0));
				body->fineY = body->y * kFraction;
			}

			body->fineX = body->x * kFraction;
			body->vx = 0;
		}

		if (second) {
			if (body->picture == falls)
				body->picture = climbs;
		} else if (body->picture == strides) {
			body->picture = walks;
		}
	}

	place(body);
}

/** Mel's house, that he goes into. */
void LaterSimulation::workMelHouse(Body *body) {
	const int shut = startOf(body, 4);
	const int second = startOf(body, 0xe);

	if (body->picture == body->startPicture || body->startPicture == shut) {
		findIn(body, kLooseOnes, 0x12, 0x14, 0x28, 0x32);

		for (Body *other = body->near; other; other = other->near) {
			if (other->type != kTypeMel || other->picture >= startOf(other, 8))
				continue;

			body->run = 1;

			if (body->picture > shut && body->picture < second)
				body->picture = second;

			remove(other);
		}
	}

	if (!body->run)
		return;

	if (body->run == 1) {
		body->run = 2;

		if (body->picture > shut && body->picture < second)
			body->picture = second;
		else
			body->picture++;
	} else {
		body->picture++;

		if (body->picture == shut)
			body->picture = startOf(body, 8);
		else if (body->picture == second || body->picture == startOf(body, -1))
			body->picture = startOf(body, 0xd);
	}

	place(body);
}

// The blimp.

void LaterSimulation::blowBlimp(Body *body) {
	explosionAt(body->x, body->y + 20);
	explosionAt(body->x, body->y - 10);
	remove(body);
	body->picture = startOf(body, -1) - 1;
}

bool LaterSimulation::hitBlimp(Body *other) {
	if (other->type == kTypeBullet)
		blowBlimp(other->hit);

	return true;
}

void LaterSimulation::workBlimp(Body *body) {
	if (!body->run)
		return;

	body->picture++;

	if (sequenceAt(body) == -1)
		blowBlimp(body);
	else
		place(body);
}

// Balls.

bool LaterSimulation::hitSuperBall(Body *other) {
	if (other->type != kTypeSuperBall)
		return true;

	if (other->hitAngle == 0 || other->hitAngle == -0x8000)
		other->picture = 2;
	else if (other->hitAngle == 0x4000 || other->hitAngle == -0x4000)
		other->picture = 1;

	place(other);
	return true;
}

void LaterSimulation::workSuperBall(Body *body) {
	if (body->picture) {
		body->picture = 0;
		place(body);
	}
}

void LaterSimulation::workEightBall(Body *body) {
	auto slow = [](int16 speed) {
		const int left = speed - (speed >> 8);

		return left > 8 ? left - 8 : left < -8 ? left + 8 : 0;
	};

	if (!_gravity)
		return;

	body->vx = slow(body->vx);
	body->vy = slow(body->vy);
}

// The alligator.

static const int kAlligatorLooks[2][5] = {{1, 8, 4, 0xc, 5}, {6, 0xa, 0xb, 0xd, -1}};

bool LaterSimulation::hitAlligator(Body *other) {
	Body *const alligator = other->hit;
	const uint at = side(alligator, other);
	const int *const looks = kAlligatorLooks[alligator->picture < startOf(alligator, 5) ? 0 : 1];

	if ((at == 0 || at == 4) && (other->type == kTypeMouse || other->type == kTypeMel)) {
		alligator->picture = startOf(alligator, looks[2]);
		place(alligator);
		remove(other);
		return false;
	}

	if (at == 0 && !other->is(kBodyByCorners)) {
		alligator->picture = startOf(alligator, looks[3]);
		place(alligator);
		other->vx += alligator->is(kBodyTurned) ? -0x600 : 0x600;
		other->vy = -0x1600;
		limitSpeed(other);
		return false;
	}

	if (at == 3 && alligator->picture >= startOf(alligator, looks[0])
			&& alligator->picture < startOf(alligator, looks[2]) && other->vy < -0x400) {
		alligator->picture = startOf(alligator, looks[3]);
		place(alligator);
	}

	return true;
}

void LaterSimulation::workAlligator(Body *body) {
	const int second = startOf(body, 5);
	const int *const looks = kAlligatorLooks[body->picture < second ? 0 : 1];
	const int sits = startOf(body, looks[0]);
	const int tosses = startOf(body, looks[3]);

	body->picture++;

	if (body->picture == startOf(body, looks[1]) || body->picture == startOf(body, looks[4]))
		body->picture = sits;
	else if (body->picture == tosses)
		body->picture = second;

	place(body);

	if (body->picture != startOf(body, looks[2]) + 1 && body->picture != tosses + 1)
		return;

	const int left = body->is(kBodyTurned) ? 0x40 : 0;

	findIn(body, kFixedOnes, left, left + 0x10, -17, 0);
	tripIn(body, false, left, left + 0x10, -17, 0);
}

// The teapot.

void LaterSimulation::workTeapot(Body *body) {
	static const int kBoiling = 0x28;
	const int simmers = startOf(body, 3);
	const int boils = startOf(body, 4);
	const int end = startOf(body, -1);

	if (body->run) {
		if (body->extra < kBoiling && body->picture < boils) {
			body->extra += 2;

			if (++body->picture == boils)
				body->picture = simmers;
		} else {
			body->extra = kBoiling;

			if (body->picture < boils)
				body->picture = boils - 1;
		}

		if (body->extra == kBoiling) {
			if (++body->picture == end)
				body->picture = boils;

			place(body);
		}

		body->run = 0;
	} else {
		if (body->extra)
			body->extra--;

		if (!body->extra)
			body->picture = 0;

		if (body->extra) {
			if (body->picture >= boils) {
				if (++body->picture == end)
					body->picture = boils;
			} else if (++body->picture == boils) {
				body->picture = simmers;
			}
		}

		place(body);
	}

	if (body->picture < boils)
		return;

	const bool turned = body->is(kBodyTurned);

	if (turned && body->vx > -0x100)
		body->vx -= 0x20;
	else if (!turned && body->vx < 0x100)
		body->vx += 0x20;

	// The steam blows things away.
	if (turned)
		findIn(body, kAllOnes, 0x1e, 0x4b, -35, 0);
	else
		findIn(body, kAllOnes, -45, 0, -35, 0);

	for (Body *other = body->near; other; other = other->near) {
		if (other->state & kBodyLoose) {
			const int push = other->mass >= 0x97 ? 0x400 : 0x600;

			if (turned && other->vx < 0x600)
				other->vx += push;
			else if (!turned && other->vx > -0x600)
				other->vx -= push;

			if (other->vy > -0x600)
				other->vy -= push;

			limitSpeed(other);
			blowOut(other);
		} else if (other->type == kTypeWindmill) {
			other->run = 1;
			other->extra = 0x14;
		} else if (other->type == kTypeMouseCage) {
			startMouse(other);
		}
	}
}

// What throws a ball back.

bool LaterSimulation::hitBumper(Body *other) {
	launch(other, angleBetween(other->hit, other), 0x1c00);
	stun(other);
	other->hit->run = 1;
	return false;
}

/** Add to a speed up to what is added. The other way, it hardly matters what it was. */
static void pushAlong(int16 &speed, int push) {
	const int now = speed + push;

	if (push > 0)
		speed = (int16)MIN(now, push);
	else if (push < 0)
		speed = (int16)(now < -push ? push : now);
}

/** Its teeth take along whatever touches one that turns. */
bool LaterSimulation::hitGear(Body *other) {
	static const int kPush = 0x1000;
	// Along each of its sides, one way round.
	static const int kAlongX[] = {2, 1, 0, -1, -2, -1, 0, 1};
	static const int kAlongY[] = {0, 1, 2, 1, 0, -1, -2, -1};
	const int turns = other->hit->extra;

	if (!turns)
		return true;

	if (other->type == kTypeBalloon || other->type == kTypeAnimal) {
		other->run = 1;
		return true;
	}

	if (other->type == kTypeAirship) {
		other->run = 2;
		return true;
	}

	const int side = turns > 0 ? other->hitSide : (other->hitSide + 4) & 7;

	if (side < 0 || side > 7)
		return true;

	pushAlong(other->vx, kAlongX[side] * (kPush / 2));
	pushAlong(other->vy, kAlongY[side] * (kPush / 2));
	return true;
}

void LaterSimulation::workBumper(Body *body) {
	if (body->run && _rules >= kRulesNewest) {
		// It takes its time to go back.
		body->picture = MIN(body->picture + 1, 2);
		body->run = body->run > 2 ? 0 : body->run + 1;

		if (body->picture != 1)
			return;
	} else if (body->run) {
		body->picture = 1;
		body->run = 0;
	} else if (body->picture) {
		body->picture = 0;
	} else {
		return;
	}

	place(body);
}

bool LaterSimulation::hitTitleBall(Body *other) {
	other->hit->run = 1;
	other->hit->extra = 4;
	return true;
}

void LaterSimulation::workTitleBall(Body *body) {
	if (!body->run)
		return;

	body->picture++;

	if (sequenceAt(body) == -1) {
		body->picture = 0;

		if (!--body->extra)
			body->run = 0;
	}

	place(body);
}

// The mouse hole.

void LaterSimulation::setUpStopped(Body *body) {
	body->run = 0;
}

void LaterSimulation::workMouseHole(Body *body) {
	findIn(body, kLooseOnes, 7, 0xa, 6, 0xb);

	for (Body *other = body->near; other; other = other->near) {
		if (other->type != kTypeMouse || ABS(body->x - other->x) >= 0xe)
			continue;

		remove(other);
		body->run = 1;
		body->picture = 0;
	}

	if (!body->run)
		return;

	body->picture++;

	if (sequenceAt(body) == -1) {
		body->picture--;
		body->run = 0;
	}
}

void LaterSimulation::workCurtain(Body *body) {
	const int end = startOf(body, -1) - 1;

	if ((!body->run && body->picture < startOf(body, 2)) || body->picture == end)
		return;

	body->picture++;
	place(body);
}

/** Lifts all that is over it. */
void LaterSimulation::workLifter(Body *body) {
	bool lifts = false;

	findIn(body, kLooseOnes, 0, 0x1f, -400, 1);

	for (Body *other = body->near; other; other = other->near) {
		const int apart = ABS(body->x + (body->solidWidth >> 1) - other->x - (other->solidWidth >> 1));

		if (apart <= body->solidWidth >> 1 || apart <= other->solidWidth >> 1) {
			other->more |= kBodyFallsUp;
			lifts = true;
		}
	}

	if (!lifts) {
		body->picture = 0;
		return;
	}

	body->picture++;

	if (sequenceAt(body) == -1)
		body->picture = 1;
}

// The big rocket.

static const int kBigRocketTurns[2] = {0xd, 0x12};
static const int kBigRocketFlies[] = {3, 0x10, 0x15};
static const int kBigRocketBlown[] = {0xc, 0x11, 0x16};

void LaterSimulation::setUpBigRocket(Body *body) {
	static const int kFuses[][2] = {{0x2f, 0x5c}, {0x02, 0x2f}, {0x5e, 0x2f}};
	const uint way = group(body, kBigRocketTurns[0], kBigRocketTurns[1]);

	body->fuseX = kFuses[way][0];
	body->fuseY = kFuses[way][1];
	setOutline(body, way);
}

void LaterSimulation::blowBigRocket(Body *body) {
	static const int kX[4][3] = {{-15, 60, 10}, {15, 60, 10}, {0, 80, -10}, {0, 40, 20}};
	static const int kY[4][3] = {{-10, -1, -1}, {-10, 39, 39}, {-30, 19, 19}, {10, 19, 19}};
	const uint way = group(body, kBigRocketTurns[0], kBigRocketTurns[1]);

	for (uint i = 0; i < ARRAYSIZE(kX); i++)
		explosionAt(body->x + kX[i][way], body->y + kY[i][way]);

	body->picture = startOf(body, kBigRocketBlown[way]);

	if (_rules >= kRulesNewest)
		remove(body);
}

bool LaterSimulation::hitBigRocket(Body *other) {
	Body *const rocket = other->hit;
	const uint way = group(rocket, kBigRocketTurns[0], kBigRocketTurns[1]);

	if (rocket->picture > startOf(rocket, kBigRocketFlies[way]))
		blowBigRocket(rocket);

	return true;
}

void LaterSimulation::workBigRocket(Body *body) {
	static const int kLifts[] = {4, 0xf, 0x14};
	const uint way = group(body, kBigRocketTurns[0], kBigRocketTurns[1]);
	const int flies = startOf(body, kBigRocketFlies[way]);
	const int blown = startOf(body, kBigRocketBlown[way]);
	const int lifts = startOf(body, kLifts[way]);

	if (!body->run && body->extra > kSinged)
		body->run = 1;

	if (!body->run)
		return;

	if (body->picture == blown) {
		remove(body);
		return;
	}

	if (++body->picture == blown)
		body->picture = flies;

	if (body->run > 1)
		body->run--;
	else if (body->picture >= flies && body->hit && !(body->state & kBodyResting))
		blowBigRocket(body);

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
		burnIn(body, 0x27, 0x36, 0x47, 0x69);
	else if (way == 1)
		burnIn(body, -12, 0x18, 0x28, 0x37);
	else
		burnIn(body, 0x5a, 0x7d, 0x27, 0x36);
}

// The match, and what is left of it on a rope.

void LaterSimulation::setUpMatchEnd(Body *body) {
	static const int kTies[2][5] = {{0xd, 0xd, 0xd, 0xc, 0xb}, {2, 2, 2, 3, 4}};
	static const int kHeights[] = {7, 6, 5, 5, 5};
	const int bent = CLIP(body->picture, 0, 4);

	setUpBare(body);
	setOutline(body, 0);
	body->tieX[0] = kTies[body->is(kBodyTurned) ? 1 : 0][bent];
	body->tieY[0] = kHeights[bent];
}

void LaterSimulation::workMatchEnd(Body *body) {
	if (body->picture == nthStart(body, 1, 1) - 1)
		return;

	body->picture++;
	place(body);
	setUpMatchEnd(body);
}

void LaterSimulation::setUpMatch(Body *body) {
	static const int kTies[2][5] = {{0x22, 0x23, 0x25, 0x27, 0x29}, {2, 1, -1, -3, -5}};

	body->tieX[0] = kTies[body->is(kBodyTurned) ? 1 : 0][CLIP(body->picture >> 1, 0, 4)];
	body->tieY[0] = 7;
	setOutline(body, 0);
}

void LaterSimulation::workMatch(Body *body) {
	if (!body->run)
		return;

	const int breaks = startOf(body, 3);
	const int lit = startOf(body, 2);
	const bool turned = body->is(kBodyTurned);

	body->looks |= kBodyWorked;
	body->picture++;

	if (body->picture < breaks)
		setUpMatch(body);

	if (body->picture == breaks) {
		const bool tied = body->rope[0] != nullptr;
		Body *const end = create(kTypeMatchEnd, body->x + (turned ? -6 : 0x1c), body->y, true);

		if (turned)
			end->looks |= kBodyTurned;

		end->x1 = end->x;
		end->y1 = end->y;

		if (tied)
			handRope(body, end);

		place(end);
		setUpMatchEnd(end);
	}

	if (body->picture == startOf(body, -1))
		body->picture = lit;

	if (body->picture >= lit) {
		if (!turned)
			burnIn(body, -5, 0xa, -32, -2);
		else
			burnIn(body, 0x19, 0x28, -32, -2);
	}

	place(body);
}

// A switch for something heavy.

void LaterSimulation::setUpWeightSwitch(Body *body) {
	setOutline(body, (body->is(kBodyTurned) ? 2 : 0) + (body->picture ? 1 : 0));
}

bool LaterSimulation::hitWeightSwitch(Body *other) {
	if (!other->hit->picture && side(other->hit, other) == 0 && other->mass > 100)
		other->hit->run = 1;

	return true;
}

void LaterSimulation::workWeightSwitch(Body *body) {
	body->looks |= kBodyWorked;

	if (!body->run || body->picture == startOf(body, 4))
		return;

	if (++body->picture == 2) {
		findNear(body, kLooseOnes, 0, 0, 0, 0x30);

		for (Body *other = body->near; other; other = other->near) {
			other->vy += 0x800;
			limitSpeed(other);

			if (other->type == kTypeMel)
				other->count = 1;
		}

		setUpWeightSwitch(body);
	}

	place(body);
}

// The bomb that goes off at the slightest touch.

void LaterSimulation::blowBomb(Body *body) {
	explosionAt(body->x - 36, body->y - 14);
	remove(body);
	body->picture = startOf(body, 3);
}

bool LaterSimulation::hitBomb(Body *other) {
	blowBomb(other->hit);
	return true;
}

void LaterSimulation::workBomb(Body *body) {
	if (body->hit && ABS<int>(body->vx) + ABS<int>(body->vy) > 0x200)
		blowBomb(body);

	if (body->gone())
		return;

	body->picture++;

	if (sequenceAt(body))
		body->picture = 1;
}

// The flint.

void LaterSimulation::setUpFlint(Body *body) {
	setOutline(body, body->picture ? 1 : 0);
}

bool LaterSimulation::hitFlint(Body *other) {
	if (other->hitSide == 0 || other->hitSide == 3)
		other->hit->run = 1;

	return true;
}

void LaterSimulation::workFlint(Body *body) {
	const int lit = startOf(body, 7);

	if (!body->run)
		return;

	body->looks |= kBodyWorked;

	if (!body->picture)
		setOutline(body, 1);

	if (++body->picture == startOf(body, -1))
		body->picture = lit;

	if (body->picture >= lit)
		burnIn(body, 0x10, 0x1e, -12, 0x13);

	place(body);
}

// The hot air balloon.

void LaterSimulation::setUpAirship(Body *body) {
	body->fuseX = 0x11;
	body->fuseY = 0x3b;
	body->tieX[0] = 0x11;
	body->tieY[0] = 0x52;
	setOutline(body, 0);
}

bool LaterSimulation::hitAirship(Body *other) {
	if (other->type == kTypeBullet)
		other->hit->run = 2;

	return true;
}

void LaterSimulation::workAirship(Body *body) {
	const int bursts = startOf(body, 4);

	if (!body->run && body->extra > kSinged)
		body->run = 1;

	if (body->run == 2) {
		body->vy = MIN(body->vy + 0x400, 0x2000);

		if (body->picture < bursts) {
			setUpBare(body);
			body->picture = bursts;
			letGo(body);
		} else {
			body->picture++;
		}

		if (body->picture >= startOf(body, -1)) {
			body->picture = startOf(body, 3);

			if (body->y > kOutOfSight)
				remove(body);
		}

		place(body);
	} else if (body->run == 1) {
		if (++body->picture >= bursts)
			body->picture = 1;

		place(body);

		if (body->vy > -0x800)
			body->vy -= 0x200;

		burnIn(body, 0xd, 0x15, 0x31, 0x3e);
	}
}

bool LaterSimulation::pulledAirship(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	return !easesOff(body, effect) && (body->run || heavier(from, body, force));
}

// The firework.

void LaterSimulation::setUpFirework(Body *body) {
	body->fuseX = 0xd;
	body->fuseY = 0x4b;
	setOutline(body, 0);
}

void LaterSimulation::workFirework(Body *body) {
	static const int kLooks[3][4] = {{0xa, 0xb, 6, 0xc}, {0xe, 0xf, 7, 0x10}, {0x11, 0x12, 8, -1}};
	const uint kind = body->picture < startOf(body, 0xc) ? 0 : body->picture < startOf(body, 0x10) ? 1 : 2;
	const int lifts = startOf(body, kLooks[kind][0]);
	const int bursts = startOf(body, kLooks[kind][2]);

	if (!body->run && body->extra > kSinged)
		body->run = 1;

	if (!body->run)
		return;

	if (++body->picture == bursts)
		body->picture = startOf(body, kLooks[kind][1]);

	if (body->picture >= bursts) {
		place(body);
		findNear(body, kLooseOnes, -10, 0xa, -10, 0xa);

		for (Body *other = body->near; other; other = other->near) {
			if (other->type == kTypeMouseCage)
				startMouse(other);
		}

		body->vx = body->vy = 0;

		if (body->picture == startOf(body, kLooks[kind][3])) {
			body->picture--;
			remove(body);
		}
	} else if (body->picture >= lifts) {
		body->hit = nullptr;
		body->vy = MAX(body->vy - 0x800, -0x2000);

		if (body->y < 0x28) {
			body->y = 0x27;
			body->run = 0x28;
		}

		if (++body->run > 0x14)
			body->picture = bursts;

		burnIn(body, 5, 0x15, 0x38, 0x5e);
	}

	place(body);
}

// What shoots up when it is stepped on.

bool LaterSimulation::hitGeyser(Body *other) {
	static const int kRests[] = {1, 6, 7};
	Body *const geyser = other->hit;
	const uint size = geyser->picture < startOf(geyser, 6) - 1 ? 0 : geyser->picture < startOf(geyser, 7) - 1 ? 1 : 2;

	if (geyser->picture == startOf(geyser, kRests[size]) && side(geyser, other) == 2)
		geyser->picture++;

	return true;
}

void LaterSimulation::workGeyser(Body *body) {
	static const int kRests[] = {1, 6, 7};
	static const int kEnds[] = {6, 7, -1};
	static const int kHeights[] = {-32, -50, -74};
	const uint size = body->picture < startOf(body, 6) - 1 ? 0 : body->picture < startOf(body, 7) - 1 ? 1 : 2;
	const int rest = startOf(body, kRests[size]);

	body->looks |= kBodyWorked;

	if (body->picture > rest + 1 && body->picture != startOf(body, kEnds[size]) - 1) {
		body->picture++;
	} else if (body->run && body->picture == rest + 1) {
		if (++body->count >= (int)size * 0x14 + 0x14)
			body->picture++;
	}

	if (body->picture >= rest + 4 && body->picture <= rest + 6) {
		const int top = kHeights[body->picture - rest - 4];

		findIn(body, kAllOnes, 8, 0x26, top, 0);
		tripIn(body, false, 8, 0x26, top, 0);

		for (Body *other = body->near; other; other = other->near) {
			if (other->state & kBodyLoose) {
				other->vy = -pushOn(other, 0x1400, 0x600);
				stun(other);
			}
		}

		body->count++;
	}

	if (body->picture != body->picture1)
		place(body);
}

// The boot.

void LaterSimulation::setUpBoot(Body *body) {
	static const int kTies[2][9] = {
		{0x50, 0x50, 0x54, 0x58, 0x5c, 0x60, 0x5c, 0x58, 0x54}, {2, 2, -2, -6, -10, -14, -10, -6, -2}
	};
	const int turned = body->is(kBodyTurned) ? 1 : 0;

	setOutline(body, turned * 2 + (body->picture > 3 ? 1 : 0));
	body->tieX[0] = kTies[turned][CLIP(body->picture, 0, 8)];
	body->tieY[0] = 0xc;
	body->beltX = turned ? 0x25 : 0x2d;
	body->beltY = 0x1f;
	body->beltSize = 7;

	// Since Contraptions the rope finds out only when it is next looked at.
	if (_rules < kRulesNewest && body->rope[0] && body->rope[0]->end[0])
		noteEnds(body->rope[0]);

	place(body);
}

bool LaterSimulation::hitBoot(Body *other) {
	if (!other->hit->picture && side(other->hit, other) == 0)
		other->hit->run = 1;

	return true;
}

/** Pull on whatever is at the other end of the rope tied to something. */
void LaterSimulation::tugRope(Body *body, bool down, int32 force) {
	Rope *const rope = body->rope[0];

	if (!rope)
		return;

	const int end = rope->end[0] == body ? 0 : 1;
	Body *const other = rope->end[1 - end];

	(this->*routinesOf(other->type).pulled)(body, other, rope->slot[1 - end], ropeEffect(rope, end, down), 0, force);
}

void LaterSimulation::workBoot(Body *body) {
	static const int kReach[2][3] = {{8, 4, 0}, {0x4b, 0x4f, 0x53}};
	const bool turned = body->is(kBodyTurned);

	if (!body->run && !body->picture)
		return;

	body->picture++;

	if (body->picture > 6) {
		const int reach = kReach[turned ? 1 : 0][CLIP(body->picture - 7, 0, 2)];

		if (turned)
			findIn(body, kLooseOnes, 0x40, reach, 7, 0x12);
		else
			findIn(body, kLooseOnes, reach, 0x14, 7, 0x12);

		for (Body *other = body->near; other; other = other->near) {
			if (other->state & kBodyLoose) {
				other->vx += turned ? 0x1000 : -0x1000;
				limitSpeed(other);

				if (other->type == kTypeMel)
					other->count = 1;
			} else {
				strikeFace(other);
			}
		}
	}

	if (body->picture >= 9) {
		body->count = 0;
		body->run = 0;
		body->picture = 0;
		setUpBoot(body);
		return;
	}

	setUpBoot(body);

	if (body->belt) {
		if (body->picture < 2 || body->picture > 7)
			body->belt->run = 0;
		else if (!body->belt->is(kBodyDrives))
			body->belt->run = turned ? -2 : 2;
	}

	tugRope(body, true, ABS(body->force));
}

bool LaterSimulation::pulledBoot(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	if (!easesOff(body, effect) && (effect & (kSidewaysLeft | kSidewaysRight)) == (body->is(kBodyTurned) ? kSidewaysLeft : kSidewaysRight))
		body->run = 1;

	return false;
}

// What a belt winds a rope up with.

static const int kLiftTies[2][9] = {
	{3, 3, 6, 0xa, 0xb, 0xa, 6, 3, -1}, {0x42, 0x42, 0x3f, 0x38, 0x37, 0x38, 0x3c, 0x3f, 0x43}
};

void LaterSimulation::setUpLift(Body *body) {
	const int over = body->is(kBodyUpsideDown) ? 1 : 0;

	setOutline(body, over);
	body->tieX[0] = 0xb;
	body->tieY[0] = kLiftTies[over][CLIP(body->picture, 0, 8)];
	body->beltX = 0xa;
	body->beltY = over ? 0xc : 0x39;
	body->beltSize = 7;

	// Since Contraptions the rope finds out only when it is next looked at.
	if (_rules < kRulesNewest && body->rope[0] && body->rope[0]->end[0])
		noteEnds(body->rope[0]);

	place(body);
}

void LaterSimulation::workLift(Body *body) {
	if (!body->run)
		return;

	const int over = body->is(kBodyUpsideDown) ? 1 : 0;
	const int before = CLIP(body->picture, 0, 8);

	body->picture += (body->run > 0) == (over == 0) ? 1 : -1;

	if (body->picture == 9 || !body->picture) {
		body->run = 0;
		body->picture = 0;
	} else {
		if (body->picture < 0)
			body->picture += 9;

		tugRope(body, kLiftTies[over][CLIP(body->picture, 0, 8)] > kLiftTies[over][before], 0x88b8000);
	}

	setUpLift(body);
}

bool LaterSimulation::pulledLift(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	easesOff(body, effect);
	return false;
}

// Pipes.

bool LaterSimulation::hitPipe(Body *other) {
	static const int kTop[] = {kWayRight, kWayUp, kWayDown, kWayLeft};
	static const int kBottom[] = {kWayUp, kWayLeft, kWayRight, kWayDown};
	const int look = CLIP(other->hit->picture, 0, 3);

	if ((other->hitSide != 0 && other->hitSide != 7) || other->is(kBodyByCorners))
		return true;

	enterPipe(other, other->hit, other->hitSide ? kBottom[look] : kTop[look]);
	return false;
}

void LaterSimulation::setUpStraightPipe(Body *body) {
	const bool lies = body->solidWidth > body->solidHeight;
	const int length = lies ? body->solidWidth : body->solidHeight;
	const int kAlong[] = {0x20, 0x20, 0, length - 1, length - 33, length - 33, length - 1, 0};
	const int kAcross[] = {0x25, 0, 0, 0, 0, 0x25, 0x25, 0x25};

	for (uint i = 0; i < 8; i++) {
		// One that stands goes round the other way.
		body->ownOutline[i].x = lies ? kAlong[i] : 0x25 - kAcross[i];
		body->ownOutline[i].y = lies ? kAcross[i] : kAlong[i];
	}

	body->corners = 8;
	findAngles(body);
}

bool LaterSimulation::hitStraightPipe(Body *other) {
	const Body *const pipe = other->hit;

	if (other->hitSide != 0 && other->hitSide != 4)
		return true;

	const int way = pipe->width > pipe->height ? kWayRight : kWayDown;

	enterPipe(other, other->hit, way + (other->hitSide ? 1 : 0));
	return false;
}

bool LaterSimulation::hitCrossPipe(Body *other) {
	int way;

	switch (other->hitSide) {
	case 0:
		way = kWayDown;
		break;
	case 5:
		way = kWayLeft;
		break;
	case 0xa:
		way = kWayUp;
		break;
	case 0xe:
		way = kWayRight;
		break;
	default:
		return true;
	}

	enterPipe(other, other->hit, way);
	return false;
}

/** Something that sends what falls into it on its way. */
void LaterSimulation::setUpFunnel(Body *body) {
	setOutline(body, body->picture >= startOf(body, 0x15) ? 1 : 0);
}

bool LaterSimulation::hitFunnel(Body *other) {
	if (other->hitSide != 0 && other->hitSide != 4)
		return true;

	enterPipe(other, other->hit, funnelWay(other->hit));
	return false;
}

void LaterSimulation::workFunnel(Body *body) {
	const int second = startOf(body, 0x15);

	if (++body->picture == second)
		body->picture = 1;
	else if (body->picture == startOf(body, -1))
		body->picture = second + 1;
}

int LaterSimulation::funnelWay(const Body *funnel) const {
	if (funnel->picture < startOf(funnel, 0x15))
		return funnel->is(kBodyUpsideDown) ? kWayUp : kWayDown;

	return funnel->is(kBodyTurned) ? kWayLeft : kWayRight;
}

/** Where a pipe is gone into going one way, and where that comes out and going which. */
int LaterSimulation::pipeEnds(const Body *pipe, int way, Common::Point &in, Common::Point &out) const {
	static const int kNone = -100;
	// What the picture has past the last whole piece of pipe does not count.
	static const int kPiece = 16;
	const int width = pipe->solidWidth / kPiece * kPiece;
	const int height = pipe->solidHeight / kPiece * kPiece;
	int after = way;

	in = Common::Point(kNone, 0);
	out = Common::Point(0, 0);

	if (pipe->type == 0x39) {
		static const struct {
			byte in, out, inX, inY, outX, outY;
		} kBends[4][2] = {
			{{kWayRight, kWayDown, 0, 0, 0x20, 0x40}, {kWayUp, kWayLeft, 0x20, 0x40, 0, 0}},
			{{kWayLeft, kWayDown, 0x40, 0, 0, 0x40}, {kWayUp, kWayRight, 0, 0x40, 0x40, 0}},
			{{kWayRight, kWayUp, 0, 0x20, 0x20, 0}, {kWayDown, kWayLeft, 0x20, 0, 0, 0x20}},
			{{kWayLeft, kWayUp, 0x40, 0x20, 0, 0}, {kWayDown, kWayRight, 0, 0, 0x40, 0x20}}
		};

		for (uint i = 0; i < 2; i++) {
			const auto &bend = kBends[CLIP(pipe->picture, 0, 3)][i];

			if (bend.in != way)
				continue;

			after = bend.out;
			in = Common::Point(bend.inX, bend.inY);
			out = Common::Point(bend.outX, bend.outY);
		}
	} else if (pipe->type == 0x61 || pipe->type == 0x58) {
		if (pipe->solidWidth > pipe->solidHeight) {
			if (way == kWayRight) {
				in.x = 0;
				out.x = width;
			} else if (way == kWayLeft) {
				in.x = width;
			}
		} else {
			in = Common::Point(0, kNone);

			if (way == kWayDown) {
				in.y = 0;
				out.y = height;
			} else if (way == kWayUp) {
				in.y = height;
			}
		}
	} else {
		static const int kLong = 0x50;
		static const int kSide = 0x10;

		switch (way) {
		case kWayRight:
			in = Common::Point(0, kSide);
			out = Common::Point(kLong, kSide);
			break;
		case kWayLeft:
			in = Common::Point(kLong, kSide);
			out = Common::Point(0, kSide);
			break;
		case kWayDown:
			in = Common::Point(kSide, 0);
			out = Common::Point(kSide, kLong);
			break;
		default:
			in = Common::Point(kSide, kLong);
			out = Common::Point(kSide, 0);
			break;
		}
	}

	in += Common::Point(pipe->x, pipe->y);
	out += Common::Point(pipe->x, pipe->y);
	return after;
}

/** The pipe that goes on from where another one ends. */
Body *LaterSimulation::nextPipe(const Body *pipe, int &way, Common::Point &out) const {
	for (Body *other = _fixed; other; other = other->next) {
		Common::Point in, end;

		if (other == pipe || (other->type != 0x39 && other->type != 0x61 && other->type != 0x62 && other->type != 0x58))
			continue;

		const int after = pipeEnds(other, way, in, end);

		if (in == out) {
			way = after;
			return other;
		}
	}

	return nullptr;
}

bool LaterSimulation::enterPipe(Body *body, Body *pipe, int way) {
	static const int kTooFar = 400;
	static const int kNarrow = 0x25;
	Common::Point in, out;
	int length = 0;
	int turned = 0;
	bool shot = false;
	bool bent = false;
	const Body *last = pipe;

	// What has a rope on it does not go in.
	if (body->is(kBodyTiesRope) && body->rope[0])
		return false;

	if (pipe->type == 0x58) {
		shot = true;

		if (funnelWay(pipe) != way) {
			turned = 1;
			way = funnelWay(pipe);
		}
	}

	for (int passed = 0; pipe; passed++) {
		if (passed > kTooFar) {
			remove(body);
			return true;
		}

		last = pipe;
		bent |= pipe->type == 0x39;
		length += (pipe->width + pipe->height) / 16;
		way = pipeEnds(pipe, way, in, out);

		int after = way;

		pipe = nextPipe(pipe, after, out);

		if (pipe && pipe->type == 0x58) {
			shot = true;

			if (funnelWay(pipe) != way) {
				way = funnelWay(pipe);

				if (++turned > 1)
					pipe = nullptr;
			}
		}
	}

	if ((bent && (body->solidWidth > kNarrow || body->solidHeight > kNarrow)) || turned > 1) {
		remove(body);
		return true;
	}

	body->extra = length;
	body->more |= kBodyFrozen;
	comeOut(last, body, way, out, shot, bent);
	return true;
}

void LaterSimulation::comeOut(const Body *pipe, Body *body, int way, const Common::Point &out, bool shot, bool bent) {
	const int speed = body->type == kTypeBullet ? 0x3000 : shot ? 0x2000 : (ABS<int>(body->vx) + ABS<int>(body->vy)) >> 2;
	const int inside = pipe->type == 0x39 ? 0x1e : pipe->type == 0x62 ? 0x10 : 0x20;
	const bool pushed = shot || bent;
	const bool upright = way == kWayDown || way == kWayUp;
	const int back = MIN(inside, upright ? body->solidHeight : body->solidWidth);

	if (pushed) {
		const int going = way == kWayLeft || way == kWayUp ? -speed : speed;

		body->vx = upright ? 0 : going;
		body->vy = upright ? going : 0;

		if (bent && upright)
			body->x = out.x + 1;
		else if (bent)
			body->y = out.y - body->solidHeight + kPipeWidth;
	}

	switch (way) {
	case kWayDown:
		body->y = out.y - back;
		break;
	case kWayUp:
		body->y = out.y - body->solidHeight + back;
		break;
	case kWayRight:
		body->x = out.x - back;
		break;
	default:
		body->x = out.x - body->solidWidth + back;
		break;
	}

	setPlace(body, body->x, body->y);
	body->x1 = body->x2 = body->x;
	body->y1 = body->y2 = body->y;

	switch (body->type) {
	case kTypeMel: {
		if (body->picture == startOf(body, 9))
			body->picture = body->picture1;

		if (upright) {
			if (body->picture < startOf(body, 0xb))
				body->picture = startOf(body, 8) + 1;
		} else if (body->picture >= startOf(body, 0x19) && body->picture < startOf(body, 8)) {
			body->picture = startOf(body, body->picture >= startOf(body, 0xf) ? 0xf : 0x19);
			body->looks = (body->looks & ~kBodyTurned) | (way == kWayLeft ? kBodyTurned : 0);
		}
		break;
	}

	case kTypeAnimal:
		if (body->picture == startOf(body, 4) || body->picture == startOf(body, 3))
			body->picture = body->picture1;

		if (!upright)
			body->looks = (body->looks & ~kBodyTurned) | (way == kWayRight ? kBodyTurned : 0);

		setUpTurned(body);
		break;

	case kTypeBigRocket:
		if (body->run)
			body->run = 4;

		body->hit = nullptr;
		break;

	default:
		break;
	}
}

// Beams of light.

void LaterSimulation::setUpLaser(Body *body) {
	setOutline(body, body->picture);
	planBeam(body, body->picture);
}

void LaterSimulation::workLaser(Body *body) {
	static const int kLooks[] = {9, 4, 3, 2, -1};
	const int look = CLIP(body->startPicture, 0, 3);
	const int start = startOf(body, kLooks[look]);
	const int end = startOf(body, kLooks[look + 1]);

	if (!body->run) {
		if (body->picture1 == body->picture2)
			return;

		body->picture = body->startPicture;
	} else if (body->picture <= 3 || ++body->picture == end) {
		body->picture = start;
	}

	place(body);
}

/** Lasers of any colour come out of this one as one. */
void LaterSimulation::setUpMixer(Body *body) {
	uint way = 3;

	for (uint i = 0; i < 3; i++) {
		if (body->picture == nthStart(body, i * 8)) {
			way = i;
			break;
		}
	}

	body->run = 0;
	body->beltSize = 0;
	setOutline(body, way);
	planBeam(body, way);
}

void LaterSimulation::workMixer(Body *body) {
	// Which of its looks goes with each of the colours.
	static const int kLooks[] = {0, 4, 3, 7, 2, 5, 6, 1};
	uint way = 3;

	body->run = body->beltSize;
	body->beltSize = 0;

	if (!body->run) {
		if (body->picture1 == body->picture2)
			return;

		body->picture = body->startPicture;
		place(body);
		return;
	}

	for (uint i = 0; i < 3; i++) {
		if (body->startPicture == nthStart(body, i * 8)) {
			way = i;
			break;
		}
	}

	const int look = kLooks[body->run & 7];
	const int start = nthStart(body, way * 8 + look);
	const int end = nthStart(body, way * 8 + look + 1);

	if (body->picture < start || body->picture >= end || ++body->picture == end)
		body->picture = start;

	place(body);
}

/**
 * Follow a line to the first side of something, if it gets there.
 *
 * What it meets last on its way round the outline is what counts, with the
 * line cut short each time.
 */
bool LaterSimulation::beamMeets(const Body *body, const Common::Point &from, Common::Point &to, int &side) {
	const int right = body->x + body->solidWidth;
	const int bottom = body->y + body->solidHeight;
	const bool takesLight = body->type == 0x5f || body->type == 0x60 || body->type == 0x94;
	bool met = false;

	if ((from.x < body->x && to.x < body->x) || (from.x > right && to.x > right)
			|| (from.y < body->y && to.y < body->y) || (from.y > bottom && to.y > bottom))
		return false;

	for (uint i = 0; i < body->corners; i++) {
		const Corner &corner = body->outline[i];
		const Corner &after = body->cornerAfter(i);
		const int startX = body->x + corner.x;
		const int startY = body->y + corner.y;
		const Line edge = {0, 0, after.x - corner.x, after.y - corner.y};
		const Line line = {from.x - startX, from.y - startY, to.x - startX, to.y - startY};
		int x, y;

		if (!cross(edge, line, x, y, true))
			continue;

		const Common::Point at(startX + x, startY + y);

		if (at == from || (!takesLight && at == to))
			continue;

		to = at;
		side = i;
		met = true;
	}

	return met;
}

/** Where a beam would go if it was not for what moves about, by way of the mirrors. */
void LaterSimulation::planBeam(Body *body, int way) {
	static const int kReach = 0x250;
	static const uint kMostTurns = 16;
	static const Common::Point kWays[] = {
		Common::Point(kReach, 0), Common::Point(0, kReach), Common::Point(-kReach, 0), Common::Point(0, -kReach)
	};
	static const Common::Point kLaser[] = {
		Common::Point(0x33, 0x1a), Common::Point(0x1a, 0x33), Common::Point(-1, 0x1a), Common::Point(0x1a, -1)
	};
	static const Common::Point kMixer[] = {
		Common::Point(0x27, 0x14), Common::Point(0x13, 0x27), Common::Point(1, 0x14), Common::Point(0x13, -1)
	};
	static const byte kMirrors[4][4] = {{4, 4, 1, 3}, {0, 4, 4, 2}, {3, 1, 4, 4}, {4, 0, 2, 4}};

	if (way < 0 || way > 3)
		return;

	body->beam.clear();
	body->beam.push_back(Common::Point(body->x, body->y) + (body->type == 0x5f ? kMixer[way] : kLaser[way]));
	body->beam.push_back(body->beam[0] + kWays[way]);

	for (;;) {
		const Common::Point from = body->beam[body->beam.size() - 2];
		Common::Point to = body->beam[body->beam.size() - 1];
		const Body *met = nullptr;
		int side = 0;

		for (const Body *other = _fixed; other; other = other->next) {
			switch (other->type) {
			case 0x01: case 0x03: case 0x0f: case 0x10: case 0x25: case 0x30: case 0x37: case 0x3c:
			case 0x49: case 0x4d: case 0x53: case 0x55: case 0x7d: case 0x8b:
				// They may break, or move.
				continue;

			default:
				break;
			}

			if (beamMeets(other, from, to, side))
				met = other;
		}

		if (!met)
			break;

		body->beam.back() = to;

		if (met->type != 0x5e || side)
			break;

		way = kMirrors[way][CLIP(met->picture, 0, 3)];

		if (way == kNoWay)
			break;

		body->beam.push_back(to + kWays[way]);

		if (body->beam.size() > kMostTurns)
			break;
	}

	body->extra = body->beam.size() - 1;
}

/** What a beam does to what it gets to. */
bool LaterSimulation::lightUp(Body *laser, Body *target, int side) {
	static const int kPlugs[] = {7, 3, 2, 6, 1, 4, 5, 0};
	int color = 0;
	int plug = 0;

	switch (laser->type) {
	case 0x5b:
		color = 4;
		plug = 1;
		break;
	case 0x5c:
		color = 2;
		plug = 2;
		break;
	case 0x5d:
		color = 1;
		plug = 3;
		break;
	default:
		color = laser->run;
		plug = kPlugs[laser->run & 7];
		break;
	}

	switch (target->type) {
	case 0x94:
		target->run = 1;
		return false;

	case 0x60:
		if (target->picture % 7 == plug)
			target->run = 1;
		return false;

	case 0x5f:
		if (!side)
			target->beltSize |= color;
		return false;

	case kTypeBalloon:
		target->run = 1;
		break;

	default:
		break;
	}

	return target->x != target->x2 || target->y != target->y2 || target->picture != target->picture2;
}

void LaterSimulation::shine(Body *body) {
	const int parts = body->beam.size() - 1;
	Common::Point end;
	bool stopped = false;

	if (!body->run || parts < 1)
		return;

	body->count = parts;

	for (int i = 0; i < parts && !stopped; i++) {
		Body *met = nullptr;
		int side = 0;

		end = body->beam[i + 1];

		for (Body *other = first(kAllOnes); other; other = after(other, kAllOnes)) {
			if (!other->gone() && beamMeets(other, body->beam[i], end, side))
				met = other;
		}

		if (met) {
			lightUp(body, met, side);
			body->count = i + 1;
			stopped = true;
		}
	}

	body->beamEnd = stopped ? end : body->beam.back();

	// Fuses that it goes by get hot.
	for (int i = 0; i < body->count; i++) {
		static const int kClose = 4;
		const Common::Point from = body->beam[i];
		const Common::Point to = i == body->count - 1 ? body->beamEnd : body->beam[i + 1];

		for (Body *other = first(kAllOnes); other; other = after(other, kAllOnes)) {
			if (!(other->more & kBodyBurns) || other->run)
				continue;

			const int x = other->x + other->fuseX;
			const int y = other->y + other->fuseY;

			if (from.x == to.x ? (within(y, from.y, to.y) && ABS(x - from.x) <= kClose)
					: (within(x, from.x, to.x) && ABS(y - MIN(from.y, to.y)) <= kClose))
				other->extra++;
		}
	}
}

/** Where the light goes that shines now. */
void LaterSimulation::lightRuns(Common::Array<LightRun> &runs) const {
	// The colours of what comes out of a mixer, by what goes into it.
	static const byte kMixed[] = {0, 9, 10, 11, 12, 1, 14, 15};

	runs.clear();

	for (uint i = 0; i < _bodies.size(); i++) {
		const Body *const body = _bodies[i];

		if (!body || !body->run || body->beam.size() < 2 || body->count < 1 || body->gone())
			continue;

		LightRun run;

		run.part = i;

		switch (body->type) {
		case 0x5b:
			run.color = 12;
			break;
		case 0x5c:
			run.color = 10;
			break;
		case 0x5d:
			run.color = 9;
			break;
		case 0x5f:
			run.color = kMixed[body->run & 7];
			break;
		default:
			continue;
		}

		for (int j = 0; j < body->count; j++)
			run.points.push_back(body->beam[j]);

		run.points.push_back(body->beamEnd);
		runs.push_back(run);
	}
}

/** What runs on light of its own colour. */
void LaterSimulation::setUpLaserPlug(Body *body) {
	setOutline(body, 0);
	body->picture = body->picture % kLaserColors + plugsIn(body) * kLaserColors;
}

void LaterSimulation::workLaserPlug(Body *body) {
	body->looks |= kBodyWorked;
	passPower(body);
	body->run = 0;
}

void LaterSimulation::setUpDetector(Body *body) {
	body->run = 0;
	setOutline(body, 0);
}

void LaterSimulation::workDetector(Body *body) {
	const int lights = startOf(body, 3);
	const int dims = startOf(body, 4);
	const int blinks = startOf(body, 5);

	if (body->run) {
		body->picture = body->picture >= dims && body->picture < blinks ? blinks : body->picture + 1;

		if (body->picture == dims)
			body->picture = lights;
		else if (body->picture == startOf(body, -1))
			body->picture = blinks;
	} else if (body->picture) {
		body->picture = body->picture < dims || body->picture >= blinks ? dims : body->picture + 1;

		if (body->picture == blinks)
			body->picture = dims;
	}

	body->run = 0;
}

// What is left.

void LaterSimulation::workWhirl(Body *body) {
	if (!body->run)
		return;

	body->picture++;

	if (sequenceAt(body) == -1)
		body->picture = 0;

	place(body);
}

static const int kScaleLimits[] = {0, 99, 199, 299, 499, 800};

/** A bucket with a hole in it, that gets lighter. */
void LaterSimulation::setUpScale(Body *body) {
	if (!body->picture)
		body->picture = body->startPicture = 1;

	for (uint i = 0; i < ARRAYSIZE(kScaleLimits); i++) {
		if (body->picture == startOf(body, 4 + i))
			body->extra = kScaleLimits[i];
	}

	body->tieX[0] = 0x10;
	body->tieY[0] = 1;
	setOutline(body, 0);
}

void LaterSimulation::workScale(Body *body) {
	static const int kLevels[] = {1, 100, 200, 300, 500};
	uint level = 0;

	if (body->picture == startOf(body, 4))
		return;

	while (level < ARRAYSIZE(kLevels) && body->extra >= kLevels[level])
		level++;

	body->picture++;

	if (sequenceAt(body))
		body->picture = startOf(body, 4 + level);

	body->extra = MAX(body->extra - 1, 0);
	place(body);
}

/** The blimp with somebody inside, that flies to and fro. */
bool LaterSimulation::hitBlimpAnimal(Body *other) {
	if (other->type == kTypeAnimal)
		other->run = other->is(kBodyTurned) ? 3 : 4;
	else if (other->type == kTypeBullet)
		other->hit->run = 2;

	return true;
}

void LaterSimulation::blowAnimal(Body *body) {
	explosionAt(body->x - 10, body->y - 12);
	body->picture = startOf(body, 5);
}

void LaterSimulation::workBlimpAnimal(Body *body) {
	const int turns = startOf(body, 3);
	const int second = startOf(body, 4);
	const int bursts = startOf(body, 2);
	const int blazes = startOf(body, 6);
	const bool turned = body->is(kBodyTurned);

	if (body->picture < bursts) {
		switch (body->run) {
		case 0:
			if (body->picture < turns) {
				if (++body->picture == turns)
					body->picture = 0;

				if (turned && body->vx < 0x200)
					body->vx += 0x40;
				else if (!turned && body->vx > -0x200)
					body->vx -= 0x40;
			} else {
				if (turned ? body->vx > 0 : body->vx < 0)
					body->vx = 0;

				body->picture++;

				if (body->picture == second || body->picture == bursts) {
					body->picture = 0;
					body->looks ^= kBodyTurned;
					setUpTurned(body);
				}
			}
			break;

		case 1:
			body->picture = bursts;
			setUpBare(body);
			break;

		case 2:
			blowAnimal(body);
			setUpBare(body);
			break;

		default:
			body->picture = body->run == 3 ? second : turns;

			if (body->run == 3 ? body->vx > 0 : body->vx < 0)
				body->vx = 0;

			body->run = 0;
			break;
		}
	} else {
		body->vy = MIN(body->vy + 0x200, 0x1000);
		body->picture++;

		if (body->picture == startOf(body, 5))
			body->picture--;
		else if (body->picture == startOf(body, -1))
			body->picture = blazes;

		if (body->picture >= blazes)
			burnIn(body, 0, body->width, 0, body->height);

		if (body->y > kOutOfSight)
			remove(body);
	}

	if (body->picture != body->picture1)
		place(body);
}

/** A slope that throws up whatever lands on it. */
bool LaterSimulation::hitCatapult(Body *other) {
	Body *const thrower = other->hit;
	const bool turned = thrower->is(kBodyTurned);
	const int left = turned ? 0xb : 0;

	auto toss = [&](Body *body) {
		const int middle = body->x + (body->width >> 1);
		const int own = thrower->x + (thrower->width >> 1);
		const int off = CLIP(((turned ? middle - own : own - middle) >> 1) - 3, -7, 8);
		const int speed = (off + 8) << 9;

		body->vy = ABS(speed - 0x1000) - 0x2800;
		body->vx = turned ? speed : -speed;

		if (body->type == kTypeMel) {
			stun(body);
			place(body);
		}
	};

	if (side(thrower, other) != 0)
		return true;

	thrower->run = 1;
	toss(other);
	findIn(thrower, kAllOnes, left, left + 0x21, 0, 0x21);

	const Common::Rect box(thrower->x, thrower->y, thrower->x + 0x21, thrower->y + 0x21);

	for (Body *body = thrower->near; body; body = body->near) {
		const int across = turned ? body->x - thrower->x - 11 : thrower->x - body->x + 0x21;
		const int down = body->y - thrower->y;

		if (down > 0 && (across < 0 || across <= down))
			continue;

		if (!(body->state & kBodyLoose))
			trip(body, false, box);
		else if (body != other)
			toss(body);
	}

	return false;
}

// The pool cue.

void LaterSimulation::setUpCue(Body *body) {
	setOutline(body, beamAngle(body));
}

bool LaterSimulation::hitCue(Body *other) {
	Body *const cue = other->hit;
	const int look = cue->picture % 7;

	if ((look == 0 || look == 6) && !(wrap(other->hitAngle + beamAngle(cue) * 0x2000) & 0x8000)) {
		cue->run = 1;
		cue->picture = cue->startPicture + 1;
	}

	return true;
}

void LaterSimulation::workCue(Body *body) {
	static const Common::Point kButts[] = {
		Common::Point(0x45, 0x26), Common::Point(0x3c, 0x3a), Common::Point(0x27, 0x3c), Common::Point(0x13, 0x3a),
		Common::Point(0xa, 0x26), Common::Point(0x13, 0x12), Common::Point(0x27, 0xa), Common::Point(0x3c, 0x12)
	};
	static const Common::Point kTips[] = {
		Common::Point(0x61, 0x26), Common::Point(0x51, 0x4f), Common::Point(0x27, 0x60), Common::Point(-2, 0x4f),
		Common::Point(-20, 0x26), Common::Point(-2, -3), Common::Point(0x27, -20), Common::Point(0x51, -3)
	};
	const int way = CLIP(beamAngle(body), 0, 7);

	if (!body->run)
		return;

	if (body->picture % 7 == 6) {
		body->run = 0;
		return;
	}

	body->picture++;

	if (body->picture % 7 == 3) {
		const Common::Point butt = Common::Point(body->x, body->y) + kButts[way];

		for (Body *other = _loose; other; other = other->next) {
			Common::Point tip = Common::Point(body->x, body->y) + kTips[way];
			bool met = false;

			if (other->gone())
				continue;

			for (uint i = 0; i < other->corners; i++) {
				const Corner &corner = other->outline[i];
				const Corner &after = other->cornerAfter(i);
				const int startX = other->x + corner.x;
				const int startY = other->y + corner.y;
				const Line edge = {0, 0, after.x - corner.x, after.y - corner.y};
				const Line shaft = {butt.x - startX, butt.y - startY, tip.x - startX, tip.y - startY};
				int x, y;

				if (wrap(corner.angle + 0xc000 + way * 0x2000 + 0x4000) <= 0 || !cross(edge, shaft, x, y, true))
					continue;

				const Common::Point at(startX + x, startY + y);

				if (at == tip || at == butt)
					continue;

				tip = at;
				met = true;
			}

			if (!met)
				continue;

			int middleX = other->x + (other->width >> 1);
			int middleY = other->y + (other->height >> 1);

			// It would not go straight otherwise.
			if (other->type == kPartEightBall && _rules >= kRulesNewest) {
				middleX++;
				middleY--;
			}

			launch(other, angleOf(tip.x - middleX, middleY - tip.y), 0x1c00);
			stun(other);
		}
	}

	place(body);
}

void LaterSimulation::setUpHole(Body *body) {
	setOutline(body, body->picture & 7);
}

bool LaterSimulation::hitHole(Body *other) {
	if (!other->hitSide) {
		remove(other);

		if (other->hit->picture < 8)
			other->hit->picture += 8;
	}

	return true;
}

bool LaterSimulation::hitTimer(Body *other) {
	Body *const timer = other->hit;

	if (!other->hitSide && !timer->run) {
		requestSound(kSoundAlarm);
		timer->run = 1;
		timer->picture = 1;
	}

	return true;
}

// What winds itself up and then snaps.

void LaterSimulation::setUpSpring(Body *body) {
	setOutline(body, (body->is(kBodyTurned) ? 2 : 0) + (body->run ? 1 : 0));
}

bool LaterSimulation::hitSpring(Body *other) {
	Body *const spring = other->hit;
	const uint at = side(spring, other);

	if (!spring->run && (at == 0 || (!other->hitAngle && at == 8))) {
		spring->run = 1;
		setUpSpring(spring);
		requestSound(kSoundWind);
	}

	return true;
}

void LaterSimulation::workSpring(Body *body) {
	static const int kReach[] = {0xd, 0x22, 0x37};
	const bool turned = body->is(kBodyTurned);

	if (!body->run)
		return;

	if (body->run <= 2) {
		body->picture++;
		body->run++;
		body->count = 0x14;
	} else if (body->picture < startOf(body, 0x23)) {
		if (!--body->count) {
			body->count = 0x14;
			body->picture += 3;
			requestSound(kSoundSnap);
		}
	} else if (body->picture != startOf(body, 0x14)) {
		const int out = ++body->picture - startOf(body, 0x13) - 1;

		if (out >= 0 && out < (int)ARRAYSIZE(kReach)) {
			if (turned)
				findIn(body, kAllOnes, -kReach[out], 0, 0x10, 0x24);
			else
				findIn(body, kAllOnes, 0x30, 0x30 + kReach[out], 0x10, 0x24);

			for (Body *other = body->near; other; other = other->near) {
				if (other->state & kBodyLoose) {
					const int push = pushOn(other, 0x1800, 0x800);

					swat(other, turned ? -push : push);
				} else {
					strikeFace(other);
				}
			}
		}
	}

	if (body->picture != body->picture1)
		place(body);
}

void LaterSimulation::setUpTorch(Body *body) {
	body->fuseX = 0xc;
	body->fuseY = 1;
	setOutline(body, 0);
}

void LaterSimulation::workTorch(Body *body) {
	const int lit = startOf(body, 2);

	if (!body->run && body->extra > kSinged)
		body->run = 1;

	if (!body->run)
		return;

	if (body->picture < lit) {
		body->picture = lit;
	} else {
		body->picture++;

		if (sequenceAt(body) == -1)
			body->picture = lit;
	}

	place(body);
	burnIn(body, 6, 0x11, -16, 4);
}

} // End of namespace Tim
