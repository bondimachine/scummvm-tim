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
 * The ropes of The Incredible Machine 2, and what they do to what is on them.
 */

namespace Tim {

static const uint16 kPulley = 7;
static const uint16 kTeeter = 3;
static const uint16 kLargeTeeter = 0x8b;
static const uint16 kLooseEnd = 0x31;

/** The pictures of a see-saw with either end down. */
static const int kLeftDown = 0;
static const int kRightDown = 2;

static int lengthOf(int dx, int dy) {
	const int longer = MAX(ABS(dx), ABS(dy));
	const int shorter = MIN(ABS(dx), ABS(dy));

	return longer + (shorter >> 2) + (shorter >> 3);
}

/** Which of the ropes on a part goes to another first, or -1. */
static int linkTo(const Body *body, const Body *to) {
	return (body->link[0] == to) ? 0 : (body->link[1] == to) ? 1 : -1;
}

/** Where the rope that goes on from a part is noted down: with the pulley, if it is one. */
static const Rope *notedAt(const Body *body) {
	return body ? body->rope[0] : nullptr;
}

void LaterSimulation::noteEnds(Rope *rope) const {
	for (int end = 0; end < 2; end++) {
		const Body *const body = rope->end[end];

		if (!body)
			return;

		rope->x[0][end] = body->x + body->tieX[rope->slot[end]];
		rope->y[0][end] = body->y + body->tieY[rope->slot[end]];
	}

	// And where it passes over each of the pulleys.
	Body *body = rope->end[0]->link[rope->slot[0]];

	for (uint guard = 0; body && body->type == kPulley && guard < _bodies.size(); guard++) {
		for (int side = 0; side < 2 && body->rope[0]; side++) {
			body->rope[0]->x[0][side] = body->x + body->tieX[side];
			body->rope[0]->y[0][side] = body->y + body->tieY[side];
		}

		body = body->link[0];
	}
}

int LaterSimulation::notedRun(const Rope *rope, int end, int ago) const {
	const Body *const next = rope->end[end] ? rope->end[end]->link[rope->slot[end]] : nullptr;
	const Rope *const to = (next && next == rope->end[1 - end]) ? rope : notedAt(next);

	if (!to)
		return 0;

	// A pulley is come to on the same side as the end it leads to.
	const int side = to == rope ? 1 - end : end;

	return lengthOf(rope->x[ago][end] - to->x[ago][side], rope->y[ago][end] - to->y[ago][side]);
}

void LaterSimulation::tieLengths(Rope *rope) const {
	noteEnds(rope);
	rope->owner->count = notedRun(rope, 0);
	rope->owner->extra = notedRun(rope, 1);
}

int LaterSimulation::ropeRun(const Rope *rope, int end, int &dx, int &dy) const {
	const Body *const body = rope->end[end];
	const int slot = rope->slot[end];
	const Body *const next = body->link[slot];
	const int side = MAX(linkTo(next, body), 0);

	dx = body->x + body->tieX[slot];
	dy = body->y + body->tieY[slot];

	if (next->type == kPulley && next->rope[0]) {
		dx -= next->rope[0]->x[0][1 - side];
		dy -= next->rope[0]->y[0][1 - side];
	} else {
		dx -= next->x + next->tieX[side];
		dy -= next->y + next->tieY[side];
	}

	return lengthOf(dx, dy);
}

int LaterSimulation::ropeEffect(const Rope *rope, int end, bool down) const {
	const int other = 1 - end;
	const Body *const next = rope->end[end]->link[rope->slot[end]];
	const Body *const last = rope->end[other]->link[rope->slot[other]];
	const Rope *ahead = rope;
	const Rope *behind = rope;

	if (next != rope->end[other]) {
		ahead = notedAt(next);
		behind = notedAt(last);
	}

	if (!ahead || !behind)
		return kSlack;

	const int sideways = rope->x[0][other] <= behind->x[0][end] ? kSidewaysRight : kSidewaysLeft;

	if (down) {
		if (rope->y[0][end] < ahead->y[0][other])
			return kSlack;

		return sideways | (rope->y[0][other] > behind->y[0][end] ? kUp : kDown);
	}

	if (rope->y[0][end] > ahead->y[0][other])
		return kSlack;

	return sideways | (rope->y[0][other] < behind->y[0][end] ? kDown : kUp);
}

void LaterSimulation::slipOffPulley(Rope *rope, int end, int &missing) const {
	// A loose end being drawn in goes over the pulley it hung from.
	Body *const loose = rope->end[end];
	int &mine = end ? rope->owner->extra : rope->owner->count;
	int &theirs = end ? rope->owner->count : rope->owner->extra;

	mine -= missing;

	if (mine < 0) {
		Body *const pulley = loose->link[rope->slot[end]];

		missing += mine;

		if (pulley && pulley->type == kPulley) {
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

bool LaterSimulation::pullRope(Body *body) {
	Rope *const rope = body->rope[0];
	const int end = rope->end[0] == body ? 0 : 1;
	Body *const other = rope->end[1 - end];

	if (!other || !body->link[0] || !other->link[rope->slot[1 - end]])
		return false;

	const int went = (body->y > body->y1) - (body->y < body->y1);
	const bool overPulley = body->link[0]->type == kPulley;
	const bool ofRope = body->type == kLooseEnd;
	int &mine = end ? rope->owner->extra : rope->owner->count;
	int &theirs = end ? rope->owner->count : rope->owner->extra;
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
	if (missing > 0 && (other->state & kBodyLoose) && other->type != kLooseEnd && !ofRope && body->mass > other->mass) {
		const int64 pull = (int64)missing * (body->mass - other->mass) + body->mass;
		int drawn = MIN(MAX((int)(pull / body->mass), 1), ABS(theirs));

		if (drawn) {
			theirs -= drawn;
			pullRope(other);
			other->state &= ~0xf;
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

	if (other->type == kLooseEnd && !ofRope) {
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

	if (other->type != kTeeter && other->type != kLargeTeeter) {
		(this->*routinesOf(other->type).pulled)(body, other, 0, effect, body->mass, body->force);
		return true;
	}

	const bool leftGoesDown = ((effect & kDown) != 0) == (rope->slot[1 - end] == 0);
	const int tips = leftGoesDown ? -1 : 1;

	if (queueTipping(other, body)) {
		other->run = other->picture == (leftGoesDown ? kLeftDown : kRightDown) ? 0 : tips;
		other->force = body->force;
	}

	return true;
}

bool LaterSimulation::queueTipping(Body *teeter, Body *by) {
	uint at = 0;

	for (uint i = 0; i < _tipping.size(); i++) {
		if (_tipping[i].body == teeter && _tipping[i].force >= by->force)
			return false;
	}

	// The one in front stays there when another is hit just as hard, but the
	// rest let the newcomer by.
	if (!_tipping.empty() && _tipping[0].force >= by->force) {
		for (at = 1; at < _tipping.size() && _tipping[at].force > by->force; at++)
			;
	}

	Tipping tipping;

	tipping.body = teeter;
	tipping.force = by->force;
	_tipping.insert_at(at, tipping);
	return true;
}

void LaterSimulation::ropeRuns(Common::Array<RopeRun> &runs) const {
	runs.clear();

	for (uint i = 0; i < _ropes.size(); i++) {
		const Rope &rope = *_ropes[i];

		if (!rope.owner || !rope.end[0] || !rope.end[1] || rope.end[0]->type == kPulley)
			continue;

		const Body *body = rope.end[0]->link[rope.slot[0]];
		int x = rope.x[0][0];
		int y = rope.y[0][0];
		const uint first = runs.size();

		// Over one pulley after another, from the one end to the other.
		for (uint guard = 0; body && body != rope.end[1] && guard < _bodies.size(); guard++) {
			runs.push_back(RopeRun(x, y, body->x + body->tieX[0], body->y + body->tieY[0]));
			x = body->x + body->tieX[1];
			y = body->y + body->tieY[1];
			body = body->link[0];
		}

		if (body)
			runs.push_back(RopeRun(x, y, rope.x[0][1], rope.y[0][1]));

		if (runs.size() == first)
			continue;

		runs[first].knot1 = rope.end[0]->type != kLooseEnd;
		runs.back().knot2 = rope.end[1]->type != kLooseEnd;
		runs.back().sag = rope.owner->extra - notedRun(&rope, 1);
		runs[first].sag = rope.owner->count - notedRun(&rope, 0);

		for (uint k = first; k < runs.size(); k++)
			runs[k].isCable = rope.owner->type == 0x4c;
	}
}

} // End of namespace Tim
