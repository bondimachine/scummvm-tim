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

/**
 * The ropes there are in all of the games, and what they do to what is on them.
 */

namespace Tim {

/** The pictures of a see-saw with either end down. */
static const int kLeftDown = 0;
static const int kRightDown = 2;

/** How far a cage jumps when its rope is let go. */
static const int kCageJump = 20;

static int lengthOf(int dx, int dy) {
	const int longer = MAX(ABS(dx), ABS(dy));
	const int shorter = MIN(ABS(dx), ABS(dy));

	return longer + (shorter >> 2) + (shorter >> 3);
}

/** Which of the ropes on a part goes to another first, or -1. */
static int linkTo(const Body *body, const Body *to) {
	return (body->link[0] == to) ? 0 : (body->link[1] == to) ? 1 : -1;
}

Rope::Rope() : owner(nullptr), noted(false) {
	for (int i = 0; i < 2; i++) {
		end[i] = startEnd[i] = nullptr;
		slot[i] = startSlot[i] = allowed[i] = 0;
	}

	for (int i = 0; i < 3; i++)
		slack[i] = x[i][0] = x[i][1] = y[i][0] = y[i][1] = 0;
}

void Rope::keepHistory() {
	for (int ago = 2; ago > 0; ago--) {
		slack[ago] = slack[ago - 1];

		for (int i = 0; i < 2; i++) {
			x[ago][i] = x[ago - 1][i];
			y[ago][i] = y[ago - 1][i];
		}
	}
}

void Rope::forgetHistory() {
	keepHistory();
	keepHistory();
}

int Physics::tiedX(const Body *body, int slot) const {
	// To the picture at first, wherever that is, and later on to the part.
	return (_rules < kRulesLater && body->type != kPartPulley ? body->drawX : body->x) + body->tieX[slot];
}

int Physics::tiedY(const Body *body, int slot) const {
	return (_rules < kRulesLater && body->type != kPartPulley ? body->drawY : body->y) + body->tieY[slot];
}

void Physics::noteEnds(Rope *rope) const {
	for (int end = 0; end < 2; end++) {
		if (!rope->end[end])
			return;

		rope->x[0][end] = tiedX(rope->end[end], rope->slot[end]);
		rope->y[0][end] = tiedY(rope->end[end], rope->slot[end]);
	}
}

int Physics::notedRun(const Rope *rope, int end) const {
	const Body *const next = rope->end[end] ? rope->end[end]->link[rope->slot[end]] : nullptr;

	if (!next)
		return 0;

	if (next == rope->end[1 - end])
		return lengthOf(rope->x[0][end] - rope->x[0][1 - end], rope->y[0][end] - rope->y[0][1 - end]);

	// A pulley is come to on the same side as the end it leads to.
	return lengthOf(rope->x[0][end] - tiedX(next, end), rope->y[0][end] - tiedY(next, end));
}

void Physics::tieLengths(Rope *rope) const {
	noteEnds(rope);
	rope->allowed[0] = notedRun(rope, 0);
	rope->allowed[1] = notedRun(rope, 1);
}

int Physics::ropeRun(const Rope *rope, int end, int &dx, int &dy) const {
	const Body *const body = rope->end[end];
	const int slot = rope->slot[end];
	const Body *const next = body->link[slot];
	const int side = MAX(linkTo(next, body), 0);
	const int to = next->type == kPartPulley ? 1 - side : side;

	dx = tiedX(body, slot) - tiedX(next, to);
	dy = tiedY(body, slot) - tiedY(next, to);
	return lengthOf(dx, dy);
}

int Physics::ropeEffect(const Rope *rope, int end, bool down) const {
	const int other = 1 - end;
	const Body *const next = rope->end[end]->link[rope->slot[end]];
	const Body *const last = rope->end[other]->link[rope->slot[other]];

	if (!next || !last)
		return kSlack;

	const bool straight = next == rope->end[other];
	const int nextY = straight ? rope->y[0][other] : tiedY(next, other);
	const int lastX = straight ? rope->x[0][end] : tiedX(last, end);
	const int lastY = straight ? rope->y[0][end] : tiedY(last, end);

	if (down ? (rope->y[0][end] < nextY) : (rope->y[0][end] > nextY))
		return kSlack;

	const int sideways = rope->x[0][other] > lastX ? kSidewaysLeft : kSidewaysRight;
	const int above = rope->y[0][other] - lastY;
	bool up = down ? above > 0 : above >= 0;

	// What is level with it went the other way at first.
	if (!above && _rules < kRulesLater)
		up = down;

	return sideways | (up ? kUp : kDown);
}

void Physics::slipOffPulley(Rope *rope, int end, int &missing) const {
	// A loose end being drawn in goes over the pulley it hung from.
	Body *const loose = rope->end[end];
	int &mine = rope->allowed[end];
	int &theirs = rope->allowed[1 - end];

	mine -= missing;

	if (mine < 0) {
		Body *const pulley = loose->link[rope->slot[end]];

		missing += mine;

		if (pulley && pulley->type == kPartPulley) {
			Body *const next = pulley->link[end];

			loose->link[rope->slot[end]] = next;

			if (next)
				next->link[MAX(linkTo(next, pulley), 0)] = loose;

			pulley->link[0] = pulley->link[1] = nullptr;
			pulley->rope[1] = nullptr;
			mine = notedRun(rope, end);
		}
	}

	theirs += missing;
}

bool Physics::pullRope(Body *body) {
	Rope *const rope = body->rope[0];
	const int end = rope->end[0] == body ? 0 : 1;
	Body *const other = rope->end[1 - end];

	if (!other || !body->link[0] || !other->link[rope->slot[1 - end]])
		return false;

	const int went = (body->y > body->y1) - (body->y < body->y1);
	const bool overPulley = body->link[0]->type == kPartPulley;
	const bool ofRope = body->type == kPartLooseEnd;
	int &mine = rope->allowed[end];
	int &theirs = rope->allowed[1 - end];
	int dx, dy, unusedX, unusedY;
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
	if (missing > 0 && other->isLoose() && other->type != kPartLooseEnd && !ofRope && body->mass > other->mass) {
		const int64 pull = (int64)missing * (body->mass - other->mass) + body->mass;
		int drawn = MIN(MAX((int)(pull / body->mass), 1), ABS(theirs));

		if (drawn) {
			theirs -= drawn;
			pullRope(other);
			other->state &= ~(kBodyResting | kBodyMet | kBodyDone);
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
	setPlace(body, body->x + (int)((int64)dx * mine / run) - dx, body->y + (int)((int64)dy * mine / run) - dy);

	const int speed = (body->x - body->x1) * kFraction;

	body->vx = _kinds->wide() ? CLIP<int>(speed, -32767, 32767) : (int16)speed;
	limitSpeed(body);

	if (body->x == body->x1)
		body->vy = 0;

	if (ofRope || !went)
		return true;

	const int effect = ropeEffect(rope, end, went > 0);

	if (!other->isTeeter()) {
		pulled(body, other, 0, effect, body->mass, body->force);
		return true;
	}

	const bool leftGoesDown = ((effect & kDown) != 0) == (rope->slot[1 - end] == 0);
	const int tips = leftGoesDown ? -1 : 1;

	if (queueTipping(other, body->force)) {
		other->run = other->picture == (leftGoesDown ? kLeftDown : kRightDown) ? 0 : tips;
		other->force = body->force;
	}

	return true;
}

bool Physics::queueTipping(Body *teeter, int32 force) {
	uint at = 0;

	for (uint i = 0; i < _tipping.size(); i++) {
		if (_tipping[i].body == teeter && _tipping[i].force >= force)
			return false;
	}

	// The one in front stays there when another is hit just as hard, but the
	// rest let the newcomer by.
	if (!_tipping.empty() && _tipping[0].force >= force) {
		for (at = 1; at < _tipping.size() && _tipping[at].force > force; at++)
			;
	}

	Tipping tipping;

	tipping.body = teeter;
	tipping.force = force;
	_tipping.insert_at(at, tipping);
	return true;
}

/** Whether something holds against a pull, which goes twice as far from anything but a see-saw. */
bool Physics::heavier(const Body *from, const Body *body, int32 force) {
	const bool teeter = from && from->isTeeter();

	return (teeter ? (int64)body->force : (int64)body->force * 2) > force;
}

/** A rope that is let go of hangs loose, and does nothing else. */
bool Physics::easesOff(Body *body, int effect) {
	if (effect != kSlack)
		return false;

	if (body->rope[0])
		body->rope[0]->slack[0]++;

	return true;
}

bool Physics::heldByWeight(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	return !easesOff(body, effect) && heavier(from, body, force);
}

/** Whether what a see-saw is tied to keeps it from tipping. */
bool Physics::pulledThrough(const Body *from, Body *body, bool trying, int mass, int32 force) {
	if (body->is(kBodyHeld))
		return true;

	bool held = false;

	body->asked = true;

	for (int i = 0; i < 2 && !held; i++) {
		const Rope *const rope = body->rope[i];

		if (!rope)
			continue;

		const int end = rope->end[0] == body ? 0 : 1;
		Body *const other = rope->end[1 - end];

		if (other == from)
			continue;

		const bool down = body->run > 0 ? rope->slot[end] != 0 : rope->slot[end] == 0;
		const int effect = ropeEffect(rope, end, down) | (trying ? kTrying : 0);

		held = pulled(body, other, rope->slot[1 - end], effect, mass, force);
	}

	body->asked = false;
	return held;
}

bool Physics::pulledTeeter(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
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

	if (!held && way != kSlack && body->asked) {
		// See-saws tied in a ring come back to where the pull began. It goes
		// round if that is the way this one is going already.
		held = run != before;
	} else if (!held && way != kSlack) {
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

bool Physics::pulledCage(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	if (easesOff(body, effect))
		return false;

	if (heavier(from, body, force))
		return true;

	if (effect == kUp) {
		body->y -= kCageJump;
		body->run++;
		place(body);
	}

	return false;
}

bool Physics::pulledPistol(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	if (easesOff(body, effect))
		return false;

	const int way = effect & (kSidewaysLeft | kSidewaysRight);

	// A match is pulled at from its other side.
	const bool right = body->isTurned() != (body->type == kPartMatch);
	const int pulls = right ? kSidewaysRight : kSidewaysLeft;
	const int holds = right ? kSidewaysLeft : kSidewaysRight;

	if (way == holds || (way == pulls && body->run))
		return true;

	if (way == pulls && !(effect & kTrying))
		body->run = 1;

	return false;
}

void Physics::ropeRuns(Common::Array<RopeRun> &runs) const {
	runs.clear();

	for (uint i = 0; i < _ropes.size(); i++) {
		const Rope &rope = *_ropes[i];

		if (!rope.end[0] || !rope.end[1])
			continue;

		const Body *body = rope.end[0]->link[rope.slot[0]];
		int x = rope.x[0][0] + _originX;
		int y = rope.y[0][0] + _originY;
		const uint first = runs.size();

		// Over one pulley after another, from the one end to the other.
		for (uint guard = 0; body && body != rope.end[1] && guard < _bodies.size(); guard++) {
			runs.push_back(RopeRun(x, y, _originX + body->x + body->tieX[0], _originY + body->y + body->tieY[0]));
			x = _originX + body->x + body->tieX[1];
			y = _originY + body->y + body->tieY[1];
			body = body->link[0];
		}

		if (body)
			runs.push_back(RopeRun(x, y, _originX + rope.x[0][1], _originY + rope.y[0][1]));

		if (runs.size() == first)
			continue;

		// Rope that has nothing to hold hangs, but only next to where it is
		// tied: what is between pulleys is always tight. An end that was cut
		// off has no knot.
		runs[first].knot1 = rope.end[0]->type != kPartLooseEnd;
		runs.back().knot2 = rope.end[1]->type != kPartLooseEnd;
		runs.back().sag = rope.allowed[1] - notedRun(&rope, 1);
		runs[first].sag = rope.allowed[0] - notedRun(&rope, 0);

		for (uint k = first; k < runs.size(); k++)
			runs[k].isCable = rope.owner && rope.owner->type == kPartSteelCable;
	}
}

} // End of namespace Tim
