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

#ifndef TIM_BODY_H
#define TIM_BODY_H

#include "common/array.h"
#include "common/rect.h"
#include "common/scummsys.h"

#include "tim/kinds.h"

namespace Tim {

struct Body;

/** A rope of The Incredible Machine 2, or where one passes over a pulley. */
struct Rope {
	Body *owner;       ///< the part that the rope itself is
	Body *end[2];
	int slot[2];
	Body *startEnd[2]; ///< as they were before the machine was started
	int startSlot[2];

	/** How much hangs loose, and where its ends are, now and in the two steps before. */
	int slack[3];
	int x[3][2];
	int y[3][2];

	Rope();
};

/** What a part is up to, in Body::state. */
enum BodyState {
	kBodyResting = 1,
	kBodyMetFixed = 2,
	kBodyMetLoose = 4,
	kBodyMet = 6,
	kBodyDone = 8,
	kBodyTemporary = 0x10, ///< came about while the machine was running
	kBodyDrags = 0x20,
	kBodyMoved = 0x40,
	kBodyLoose = 0x1000,
	kBodyFixed = 0x2000,
	kBodyFirmKind = 0x4000
};

/** And how it is, in Body::looks. */
enum BodyLooks {
	kBodyTiesRope = 4,
	kBodyTurned = 0x10,
	kBodyUpsideDown = 0x20,
	kBodyWorked = 0x40,
	kBodyHeld = 0x200,
	kBodyFreed = 0x400,
	kBodyDrives = 0x800,
	kBodyByCorners = 0x1000, ///< one of its sides met the corner of something
	kBodyGone = 0x2000,
	kBodyFirm = 0x8000
};

/** And the rest of it, in Body::more. */
enum BodyMore {
	kBodyBurns = 4,
	kBodyRiding = 0x10,
	kBodyFallsUp = 0x800,
	kBodyScenery = 0x1000,
	kBodyFrozen = 0x4000 ///< on its way through a pipe
};

/** A part of The Incredible Machine 2 in a running machine. */
struct Body {
	uint16 type;
	uint16 state;
	uint16 looks;
	uint16 more;
	Body *next;

	/** The part of the board that it is, or -1 if it is not there to start with. */
	int part;

	int picture, picture1, picture2, startPicture;
	int run, startRun;
	uint16 startLooks;

	int32 fineX, fineY;
	int x, y, x1, y1, x2, y2, startX, startY;
	int drawX, drawY;
	int16 vx, vy;
	int mass;
	int32 force;

	/** Its picture's size, the size it is turned about in, and that others take it to have. */
	int width, height;
	int turnWidth, turnHeight;
	int solidWidth, solidHeight;

	Body *belt;
	int beltX, beltY, beltSize;

	/** What comes next along a rope, or the gears around one. */
	Body *link[4];
	Body *startLink[2];
	Body *plug[2];
	Rope *rope[2];
	int tieX[2], tieY[2];
	int fuseX, fuseY;

	/** The next of those found to be near something, and how near. */
	Body *near;
	int nearX, nearY;

	const Corner *outline;
	uint corners;

	/** For one that comes in more than one size. */
	Corner ownOutline[8];

	/** What it is up against, and by which side, and whether either end is held up. */
	Body *hit;
	int hitAngle;
	int hitSide;
	bool heldLeft, heldRight;

	/** These mean something else for each kind. For a rope, how long each end is. */
	int count, count1, count2;
	int extra, extra1, extra2;

	/** Which a programmable ball has of its own. */
	int16 ownDensity, ownBounce, ownFriction, ownPull;

	/** The way a beam of light goes. */
	Common::Array<Common::Point> beam;

	/** Where it gets to at the time, after as many of those as it has in count. */
	Common::Point beamEnd;

	Body();

	bool is(uint16 looksFlag) const { return (looks & looksFlag) != 0; }
	bool gone() const { return is(kBodyGone); }
	bool absent() const { return gone() || (more & kBodyFrozen); }

	/** Where the side that starts at a corner ends. An outline can be a single side. */
	const Corner &cornerAfter(uint corner) const {
		return outline[corner && corner + 1 == corners ? 0 : corner + 1];
	}

	int middleX() const { return x + (width >> 1); }
	int middleY() const { return y + (height >> 1); }
	bool isBucket() const { return type == 0x11 || type == 0x6c; }
	bool isGear() const { return type == 0xe || type == 0x56; }
};

} // End of namespace Tim

#endif
