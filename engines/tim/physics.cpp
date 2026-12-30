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

#include "common/debug.h"

#include "tim/detection.h"
#include "tim/gfx.h"
#include "tim/level.h"
#include "tim/sim.h"

namespace Tim {

/** Which way round an outline is for. */
enum OutlineFacing {
	kFacingUnturned = 0,
	kFacingTurned = 1,
	kFacingEither = 2
};

/**
 * What a part is made of, as far as anything running into it can tell.
 *
 * Clockwise from the top left, in pixels from the corner of the part. Walls,
 * conveyors and cages are not here, being boxes of whatever size they are.
 */
struct OutlineData {
	byte type;
	byte picture;
	byte facing;
	byte count;
	byte points[12][2];
};

static const OutlineData kOutlines[] = {
	{0, 0, 2, 8, {{8, 0}, {23, 0}, {31, 8}, {31, 23}, {23, 31}, {8, 31}, {0, 23}, {0, 8}}},
	{2, 0, 0, 4, {{0, 0}, {15, 15}, {15, 31}, {0, 16}}},
	{2, 0, 1, 4, {{0, 15}, {15, 0}, {15, 16}, {0, 31}}},
	{2, 1, 0, 4, {{0, 0}, {31, 15}, {31, 31}, {0, 16}}},
	{2, 1, 1, 4, {{0, 15}, {31, 0}, {31, 16}, {0, 31}}},
	{2, 2, 0, 4, {{0, 0}, {47, 15}, {47, 31}, {0, 16}}},
	{2, 2, 1, 4, {{0, 15}, {47, 0}, {47, 16}, {0, 31}}},
	{2, 3, 0, 4, {{0, 0}, {63, 15}, {63, 31}, {0, 16}}},
	{2, 3, 1, 4, {{0, 15}, {63, 0}, {63, 16}, {0, 31}}},
	{3, 0, 2, 8, {{0, 32}, {79, 3}, {79, 8}, {44, 21}, {44, 34}, {36, 34}, {36, 24}, {0, 36}}},
	{3, 1, 2, 8, {{0, 17}, {79, 17}, {79, 21}, {44, 21}, {44, 34}, {36, 34}, {36, 21}, {0, 21}}},
	{3, 2, 2, 8, {{0, 3}, {79, 32}, {79, 36}, {44, 24}, {44, 34}, {36, 34}, {36, 21}, {0, 8}}},
	{4, 0, 2, 8, {{0, 10}, {12, 0}, {22, 0}, {31, 10}, {31, 28}, {19, 43}, {11, 43}, {0, 29}}},
	{9, 0, 2, 8, {{8, 0}, {23, 0}, {31, 8}, {31, 23}, {23, 31}, {8, 31}, {0, 23}, {0, 8}}},
	{11, 0, 2, 12, {{0, 24}, {19, 0}, {25, 0}, {45, 24}, {45, 63}, {43, 63}, {43, 26}, {34, 16}, {11, 16}, {2, 26}, {2, 63}, {0, 63}}},
	{12, 0, 0, 5, {{0, 7}, {10, 0}, {36, 26}, {36, 37}, {10, 40}}},
	{12, 0, 1, 5, {{3, 26}, {29, 0}, {39, 10}, {29, 40}, {3, 37}}},
	{13, 0, 2, 4, {{0, 0}, {31, 0}, {31, 31}, {0, 31}}},
	{14, 0, 2, 8, {{8, 0}, {23, 0}, {31, 8}, {31, 23}, {23, 31}, {8, 31}, {0, 23}, {0, 8}}},
	{15, 0, 2, 8, {{0, 18}, {11, 0}, {37, 0}, {47, 18}, {47, 35}, {39, 47}, {8, 47}, {0, 34}}},
	{15, 1, 2, 3, {{8, 47}, {24, 44}, {39, 47}}},
	{16, 0, 0, 6, {{0, 0}, {44, 18}, {63, 20}, {63, 27}, {44, 29}, {0, 47}}},
	{16, 0, 1, 6, {{0, 20}, {19, 18}, {63, 0}, {63, 47}, {19, 29}, {0, 27}}},
	{16, 1, 0, 6, {{0, 10}, {44, 18}, {63, 20}, {63, 27}, {44, 29}, {0, 37}}},
	{16, 1, 1, 6, {{0, 20}, {19, 18}, {71, 10}, {71, 37}, {19, 29}, {0, 27}}},
	{16, 2, 0, 6, {{0, 15}, {44, 18}, {63, 20}, {63, 27}, {44, 29}, {0, 32}}},
	{16, 2, 1, 6, {{0, 20}, {19, 18}, {71, 15}, {71, 32}, {19, 29}, {0, 27}}},
	{17, 0, 2, 6, {{0, 19}, {10, 40}, {25, 40}, {36, 20}, {27, 47}, {8, 47}}},
	{18, 0, 0, 8, {{9, 37}, {18, 6}, {60, 0}, {63, 20}, {47, 30}, {47, 39}, {34, 51}, {22, 51}}},
	{18, 0, 1, 8, {{0, 20}, {3, 0}, {45, 6}, {54, 37}, {41, 51}, {29, 51}, {16, 39}, {16, 30}}},
	{19, 0, 0, 5, {{0, 14}, {5, 0}, {37, 18}, {27, 27}, {20, 27}}},
	{19, 0, 1, 5, {{10, 18}, {42, 0}, {47, 14}, {27, 27}, {20, 27}}},
	{20, 0, 0, 4, {{28, 0}, {39, 1}, {39, 5}, {28, 6}}},
	{20, 0, 1, 4, {{0, 0}, {11, 1}, {11, 5}, {0, 6}}},
	{22, 0, 0, 4, {{103, 0}, {134, 0}, {127, 47}, {111, 47}}},
	{22, 0, 1, 4, {{0, 0}, {31, 0}, {24, 47}, {8, 47}}},
	{22, 1, 0, 4, {{103, 5}, {134, 5}, {127, 47}, {111, 47}}},
	{22, 1, 1, 4, {{0, 5}, {31, 5}, {24, 47}, {8, 47}}},
	{22, 2, 0, 4, {{103, 10}, {134, 10}, {127, 47}, {111, 47}}},
	{22, 2, 1, 4, {{0, 10}, {31, 10}, {24, 47}, {8, 47}}},
	{24, 0, 0, 5, {{0, 11}, {22, 0}, {31, 14}, {23, 31}, {3, 31}}},
	{24, 0, 1, 5, {{0, 14}, {9, 0}, {31, 11}, {28, 31}, {8, 31}}},
	{25, 0, 0, 6, {{0, 4}, {23, 4}, {31, 0}, {31, 16}, {23, 12}, {0, 12}}},
	{25, 0, 1, 6, {{8, 4}, {31, 4}, {31, 12}, {8, 12}, {0, 16}, {0, 0}}},
	{26, 0, 2, 4, {{21, 0}, {71, 0}, {71, 31}, {21, 31}}},
	{27, 0, 0, 7, {{0, 30}, {7, 10}, {18, 1}, {63, 3}, {63, 9}, {27, 16}, {12, 30}}},
	{27, 0, 1, 7, {{0, 3}, {45, 1}, {56, 10}, {63, 30}, {51, 30}, {36, 16}, {0, 9}}},
	{28, 0, 2, 8, {{3, 0}, {11, 0}, {14, 4}, {14, 10}, {11, 14}, {3, 14}, {0, 10}, {0, 4}}},
	{31, 0, 0, 9, {{17, 42}, {33, 12}, {40, 13}, {42, 37}, {66, 60}, {66, 68}, {56, 78}, {23, 67}, {0, 76}}},
	{31, 0, 1, 9, {{49, 37}, {51, 13}, {58, 12}, {74, 42}, {91, 76}, {68, 67}, {35, 78}, {25, 68}, {25, 60}}},
	{32, 0, 2, 8, {{0, 15}, {9, 9}, {29, 9}, {38, 18}, {38, 22}, {27, 32}, {11, 32}, {0, 22}}},
	{33, 0, 2, 7, {{0, 8}, {6, 0}, {30, 0}, {36, 7}, {36, 16}, {17, 35}, {0, 16}}},
	{34, 0, 2, 7, {{0, 53}, {20, 0}, {39, 55}, {25, 61}, {25, 72}, {16, 72}, {16, 61}}},
	{35, 0, 0, 6, {{0, 12}, {16, 0}, {47, 5}, {47, 20}, {26, 21}, {9, 27}}},
	{35, 0, 1, 6, {{38, 27}, {21, 21}, {0, 20}, {0, 5}, {31, 0}, {47, 12}}},
	{35, 1, 0, 6, {{5, 21}, {17, 10}, {47, 5}, {47, 20}, {26, 21}, {9, 27}}},
	{35, 1, 1, 6, {{38, 27}, {21, 21}, {0, 20}, {0, 5}, {30, 10}, {43, 21}}},
	{36, 0, 2, 4, {{4, 0}, {10, 0}, {14, 51}, {0, 51}}},
	{37, 0, 0, 8, {{0, 4}, {10, 0}, {17, 11}, {39, 7}, {39, 26}, {17, 20}, {11, 33}, {0, 31}}},
	{37, 0, 1, 8, {{0, 7}, {22, 11}, {29, 0}, {39, 4}, {39, 31}, {28, 33}, {22, 20}, {0, 26}}},
	{37, 1, 0, 8, {{0, 8}, {9, 4}, {16, 14}, {39, 16}, {39, 18}, {16, 20}, {9, 27}, {0, 24}}},
	{37, 1, 1, 8, {{0, 16}, {23, 14}, {30, 4}, {39, 8}, {39, 24}, {30, 27}, {23, 30}, {0, 18}}},
	{39, 0, 2, 4, {{0, 11}, {47, 11}, {47, 27}, {0, 27}}},
	{40, 0, 2, 3, {{8, 47}, {18, 17}, {28, 47}}},
	{42, 0, 2, 5, {{0, 6}, {12, 0}, {23, 6}, {23, 10}, {0, 10}}},
	{43, 0, 2, 8, {{7, 0}, {15, 0}, {22, 8}, {22, 15}, {14, 22}, {8, 22}, {0, 15}, {0, 8}}},
	{44, 0, 2, 8, {{3, 0}, {11, 0}, {14, 4}, {14, 10}, {11, 14}, {3, 14}, {0, 10}, {0, 4}}},
	{45, 0, 2, 3, {{8, 31}, {14, 22}, {21, 31}}},
	{47, 0, 2, 8, {{0, 0}, {19, 1}, {30, 12}, {31, 31}, {16, 31}, {16, 20}, {11, 15}, {0, 15}}},
	{47, 1, 2, 8, {{0, 31}, {1, 12}, {12, 1}, {31, 0}, {31, 15}, {20, 15}, {15, 20}, {15, 31}}},
	{47, 2, 2, 8, {{0, 16}, {11, 16}, {16, 11}, {16, 0}, {31, 0}, {30, 19}, {19, 30}, {0, 31}}},
	{47, 3, 2, 8, {{0, 0}, {15, 0}, {15, 11}, {20, 16}, {31, 16}, {31, 31}, {12, 30}, {1, 19}}},
	{50, 0, 0, 5, {{0, 19}, {26, 0}, {53, 24}, {48, 46}, {6, 46}}},
	{50, 0, 1, 5, {{0, 24}, {27, 0}, {53, 19}, {47, 46}, {5, 46}}}
};

/** How a kind of part moves. */
struct Material {
	uint16 density;  ///< against that of the air
	uint16 mass;     ///< for one thing knocking into another
	uint16 bounce;   ///< how much speed it keeps, in 256ths
	uint16 friction; ///< how much it drags, in 256ths
};

static const Material kMaterials[] = {
	{2832, 200, 128, 16},
	{4153, 1000, 256, 24},
	{1510, 1000, 256, 16},
	{1888, 1000, 256, 16},
	{9, 1, 64, 32},
	{3776, 1000, 256, 16},
	{3776, 1000, 256, 16},
	{3776, 1000, 0, 0},
	{3776, 1000, 0, 0},
	{1322, 20, 192, 16},
	{1600, 1000, 0, 0},
	{7552, 150, 32, 64},
	{2000, 120, 0, 64},
	{3776, 1000, 256, 16},
	{7552, 1000, 256, 48},
	{2000, 1000, 128, 16},
	{3776, 1000, 128, 16},
	{7552, 100, 32, 48},
	{14726, 1000, 192, 12},
	{1132, 90, 64, 32},
	{0, 20000, 0, 0},
	{3776, 1000, 128, 16},
	{3776, 1000, 128, 16},
	{7552, 1000, 128, 16},
	{7552, 1000, 256, 16},
	{7552, 1000, 128, 16},
	{3776, 1000, 128, 16},
	{7552, 1000, 192, 16},
	{2000, 9, 64, 24},
	{1300, 1000, 128, 16},
	{3776, 1000, 128, 16},
	{3776, 1000, 128, 16},
	{2400, 100, 64, 32},
	{11, 4, 128, 8},
	{7552, 1000, 128, 16},
	{3776, 1000, 128, 16},
	{18000, 1800, 128, 32},
	{7552, 1000, 128, 16},
	{7552, 1000, 128, 16},
	{7552, 1000, 128, 32},
	{7552, 1000, 128, 16},
	{0, 1, 256, 0},
	{2000, 1, 0, 256},
	{21428, 28000, 32, 16},
	{1322, 5, 192, 16},
	{2000, 12, 128, 32},
	{7552, 1000, 256, 16},
	{7552, 1000, 256, 16},
	{7552, 1000, 256, 12},
	{1600, 1000, 0, 0},
	{7552, 1000, 256, 16},
	{100, 140, 0, 2},
	{100, 140, 0, 2},
	{100, 140, 0, 2},
	{100, 140, 0, 2},
	{100, 140, 64, 32},
	{100, 140, 128, 32},
	{100, 140, 128, 32}
};

/** Places and speeds are kept in this many parts of a pixel. */
static const int kFraction = 512;
static const int kFractionBits = 9;

/**
 * Steps are taken half as often as ticks, thirty or so a second, so a speed
 * in fractions a step is this many times one in pixels a tick.
 */
static const float kStepSpeed = 1024.0f;

/** Angles go round once in 0x10000, a floor being 0 and a ceiling 0x8000. */
static const int kFlatCeiling = 0x8000;

/** How steep the corner of something flat is to what is slipping off it. */
static const int kCornerSlope = 0x1000;

/** How far a thing at rest is let down each step, to see what is under it. */
static const int kSettle = 0x400;

/** What a bounce loses over and above what the materials take. */
static const int kDeadBounce = 0x40;

/** What rolling loses each step over and above what the materials take. */
static const int kRollingLoss = 2;

/** The same for what is not round, which Part::flags1 marks. */
static const int kDraggingLoss = 0x20;
static const uint16 kDragsAlong = 0x20;

/** How fast a conveyor carries things. */
static const int kConveyorSpeed = 0x1000;

/** How hard a gear throws what lands on it along, and how hard outwards. */
static const int kGearSpeed = 0x1000;

/** Two things knocking together slower than this are pushed apart. */
static const int kSluggish = 0x100;
static const int kPushApart = 0x200;

/** How hard a rocket climbs. */
static const int kRocketClimb = 1024;

/** How far either side of the middle a trampoline still throws. */
static const int kTrampolineMiddle = 14;
static const int kTrampolineThrow = 0x400;

/** The picture of a trampoline that throws, and how many it goes through. */
static const int kTrampolineThrows = 3;
static const int kTrampolinePictures = 5;

/** A see-saw is worked by what lands outside this stretch of its plank. */
static const int kTeeterPivotLeft = 0x24;
static const int kTeeterPivotRight = 0x2c;

/** Where the plank of a see-saw runs from and to, each way it can lie. */
static const int kTeeterPlank[3][4] = {{0, 32, 79, 3}, {0, 17, 79, 17}, {0, 3, 79, 32}};

/** How far a plank swinging past something may have to lift it. */
static const int kTeeterLift = 16;

static const uint16 kSoundTeeter = 18;
static const uint16 kSoundBounce[3] = {3, 4, 5};

/** How hard a knock has to be before it is worth hearing. */
static const int kAudibleImpact = 0xa00;

/** The picture of a bellows once shut, and how hard and far it blows. */
static const int kBellowsShut = 2;
static const int kBellowsStrength = 0x800;
static const int kBellowsReach = 128;

/** The same for a fan, which only turns a windmill that is nearer still. */
static const int kFanStrength = 0x1000;
static const int kFanReach = 256;
static const int kFanWindmill = 200;

/** How far above what is blowing something can be and still catch it. */
static const int kBlowAbove = 10;

/** How many steps a windmill turns for once it has been blown on. */
static const int kWindmillSteps = 20;

/** A bucket never counts as heavier than this, whatever is in it. */
static const int kHeaviest = 0x7d00;

/** What hauling on one end of a rope does at the other. */
enum RopeEffect {
	kRopeSlack = 1,   ///< nothing, as it is being let out
	kRopeUp = 2,
	kRopeDown = 4,
	kRopeLeft = 8,    ///< it is to the right of what the rope goes to
	kRopeRight = 0x10
};

/** How far a birdcage jumps when something hauls it up. */
static const int kBirdcageJump = 20;

/** How a bullet leaves a pistol: how fast, from where and at which picture. */
static const int kBulletSpeed = 0x3000;
static const int kBulletAhead = 36;
static const int kBulletAheadTurned = -32;
static const int kBulletDown = 3;
static const uint16 kPistolShoots = 3;
static const uint16 kPistolDone = 6;

/** The last picture of a bullet coming to pieces. */
static const uint16 kBulletGone = 2;

/** The click of a flashlight being switched on. */
static const uint16 kSoundClick = 17;

/** Things in a bucket are carried along by it. */
static const int kBucketWall = 4;
static const int kBucketMouth = 0x1c;
static const int kBucketDepth = 0x14;

/** The corner an outline is measured from, pushed out one pixel, by side. */
static const int kOutwardX[4] = {0, -1, 0, 1};
static const int kOutwardY[4] = {-1, 0, 1, 0};

static int16 wrap(int angle) {
	return (int16)(angle & 0xffff);
}

static int cosine(int angle) {
	return (int)floor(16384.0 * cos(((angle >> 4) & 0xfff) * M_PI / 2048.0) + 1e-6);
}

static int sine(int angle) {
	return cosine(angle - 0x4000);
}

/** The angle of a line, going anticlockwise from straight down the screen. */
static int angleOf(int dx, int dy) {
	const int around = (int)floor(atan2((double)dy, (double)dx) * 2048.0 / M_PI + 0.5);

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

struct Line {
	int x1, y1, x2, y2;
};

static bool between(int a, int b, int value) {
	return value >= MIN(a, b) && value <= MAX(a, b);
}

/** Where two lines cross, if they do. */
static bool cross(const Line &a, const Line &b, int &x, int &y) {
	const int64 ay = a.y1 - a.y2, ax = a.x1 - a.x2;
	const int64 by = b.y2 - b.y1, bx = b.x2 - b.x1;
	const int64 ac = a.x2 * ay - a.y2 * ax;
	const int64 bc = b.x1 * by - b.y1 * bx;
	const int64 steepness = by * ax - ay * bx;

	if (steepness) {
		x = (int)((bc * ax - ac * bx) / steepness);
		y = (int)((bc * ay - ac * by) / steepness);
	} else if (a.x1 * by + a.y1 * bx) {
		x = y = 0;
	} else {
		x = a.x2;
		y = a.y2;
	}

	return between(a.x1, a.x2, x) && between(b.x1, b.x2, x)
		&& between(a.y1, a.y2, y) && between(b.y1, b.y2, y);
}

/** Draw a line out by a pixel, so that it takes in the corner it ends on. */
static void lengthen(Line &line) {
	line.x2 += (line.x2 > line.x1) - (line.x2 < line.x1);
	line.y2 += (line.y2 > line.y1) - (line.y2 < line.y1);
}

/** How high a line stands at a given x, or false for one straight up. */
static bool heightAt(const Line &line, int x, int &y) {
	const int dx = line.x2 - line.x1;
	const int dy = line.y2 - line.y1;

	if (!dx)
		return false;

	y = (dy * line.x1 - dx * line.y1 - dy * x) / -dx;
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

static const Material &materialOf(uint16 type) {
	return kMaterials[type < ARRAYSIZE(kMaterials) ? type : 1];
}

static int throwFor(uint16 type) {
	const int mass = materialOf(type).mass;

	// The heavier a thing, the slower a see-saw sends it up.
	return (mass < 2) ? 0x1c00 : (mass < 6) ? 0x1a00 : (mass < 10) ? 0x1800
		 : (mass < 21) ? 0x1600 : (mass < 121) ? 0x1400 : (mass < 151) ? 0x1200 : 0x1000;
}

void Simulation::setUpPhysics() {
	_outlines.clear();
	_outlines.resize(_parts.size());
	_movers.clear();
	_movers.resize(_bodies.size());
	_bodyOf.resize(_parts.size());
	_struck.resize(_parts.size());
	_tilts.resize(_parts.size());
	_tiltForce.resize(_parts.size());
	_springs.resize(_parts.size());
	_stuck.resize(_parts.size());
	_freed.resize(_parts.size());
	_tugged.resize(_parts.size());
	_blown.resize(_parts.size());

	for (uint i = 0; i < _parts.size(); i++) {
		_bodyOf[i] = bodyForPart(i);
		_struck[i] = 0.0f;
		_tilts[i] = 0;
		_tiltForce[i] = 0;
		_springs[i] = 0;
		_stuck[i] = false;
		_freed[i] = false;
		_tugged[i] = false;
		_blown[i] = 0;
	}
}

void Simulation::buildOutline(uint index) {
	const Part &part = _parts[index];
	Outline &outline = _outlines[index];
	const int picture = (part.type == kPartTeeter)
						? teeterSide(part, part.appearance) : part.appearance;

	if (outline.built && outline.picture == picture && outline.flipped == part.flipHoriz())
		return;

	outline.built = true;
	outline.picture = picture;
	outline.flipped = part.flipHoriz();
	outline.corners.clear();

	int right = part.width1 - 1;
	int bottom = part.height1 - 1;
	bool box = false;

	switch (part.type) {
	case kPartConveyor:
	case kPartMouseCage:
		right++;
		bottom++;
		box = true;
		break;

	case kPartBrickWall:
	case kPartPipeWall:
	case kPartWoodWall:
	case kPartDirtWall:
		box = true;
		break;

	default:
		break;
	}

	const OutlineData *best = nullptr;

	for (uint i = 0; !box && i < ARRAYSIZE(kOutlines); i++) {
		const OutlineData &data = kOutlines[i];

		if (data.type != part.type || data.picture > picture)
			continue;

		if (data.facing != kFacingEither && (data.facing == kFacingTurned) != part.flipHoriz())
			continue;

		best = &data;
	}

	if (box) {
		outline.corners.push_back(Corner(0, 0));
		outline.corners.push_back(Corner(right, 0));
		outline.corners.push_back(Corner(right, bottom));
		outline.corners.push_back(Corner(0, bottom));
	} else if (best) {
		for (uint i = 0; i < best->count; i++)
			outline.corners.push_back(Corner(best->points[i][0], best->points[i][1]));
	}

	outline.width = 0;
	outline.height = 0;

	for (uint i = 0; i < outline.corners.size(); i++) {
		Corner &from = outline.corners[i];
		const Corner &to = outline.corners[(i + 1) % outline.corners.size()];
		Line side = {from.x, from.y, to.x, to.y};

		lengthen(side);
		from.angle = wrap(0xc000 - angleOf(side.x2 - side.x1, side.y2 - side.y1));
		outline.width = MAX(outline.width, from.x + 1);
		outline.height = MAX(outline.height, from.y + 1);
	}
}

void Simulation::partPlace(uint index, int &x, int &y) const {
	const int body = _bodyOf[index];

	if (body >= 0) {
		x = _movers[body].x;
		y = _movers[body].y;
	} else {
		x = _parts[index].x + _level->originX();
		y = _parts[index].y + _level->originY();
	}
}

void Simulation::noteContact(uint index, uint other, int angle, uint side) {
	Body &body = _bodies[index];
	Mover &mover = _movers[index];

	mover.meetsFixed = _bodyOf[other] < 0;
	mover.meetsLoose = !mover.meetsFixed;
	body.contact = (int)other;
	body.contactAngle = wrap(angle);
	body.contactSide = side;
}

bool Simulation::meetSides(uint index, uint other, int move, bool hadContact, int hadAngle) {
	// The corners of what is moving, against the sides of what is not.
	Body &body = _bodies[index];
	Mover &mover = _movers[index];
	const Outline &mine = _outlines[body.part];
	const Outline &theirs = _outlines[other];
	bool met = false;
	int ox, oy;

	partPlace(other, ox, oy);

	for (uint i = 0; i < theirs.corners.size(); i++) {
		const Corner &from = theirs.corners[i];
		const Corner &to = theirs.corners[(i + 1) % theirs.corners.size()];

		if (!facesMove(move, from.angle))
			continue;

		for (uint j = 0; j < mine.corners.size(); j++) {
			const Corner &before = mine.corners[j];
			const Corner &corner = mine.corners[(j + 1) % mine.corners.size()];

			if (!cornerMeets(before.angle, corner.angle, from.angle))
				continue;

			const int dx = mover.x - mover.fromX;
			const int dy = mover.y - mover.fromY;

			if (!dx && !dy)
				continue;

			Line path;

			path.x1 = mover.fromX + corner.x - (ox + from.x);
			path.y1 = mover.fromY + corner.y - (oy + from.y);
			path.x2 = path.x1 + dx;
			path.y2 = path.y1 + dy;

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

			bool placed = false;

			if (hadContact && carriesOn(from.angle, hadAngle)) {
				placed = heightAt(side, path.x2, y);

				if (placed)
					mover.y += y - path.y2;
			} else {
				placed = cross(path, side, x, y);

				if (placed) {
					mover.x += x - path.x2;
					mover.y += y - path.y2;
				}
			}

			if (!placed) {
				mover.x = mover.fromX;
				mover.y = mover.fromY;
			}

			noteContact(index, other, from.angle, i);

			const int middle = mover.x + mine.width / 2 - (ox + from.x);

			if (between(side.x1, side.x2, middle))
				body.heldLeft = body.heldRight = true;
			else if (MIN(side.x1, side.x2) > middle)
				body.heldRight = true;
			else
				body.heldLeft = true;

			met = true;
		}
	}

	return met;
}

bool Simulation::meetCorners(uint index, uint other, int move, bool hadContact, int hadAngle) {
	// And the other way about: its sides against the corners of the other.
	Body &body = _bodies[index];
	Mover &mover = _movers[index];
	const Outline &mine = _outlines[body.part];
	const Outline &theirs = _outlines[other];
	bool met = false;
	int ox, oy;

	partPlace(other, ox, oy);

	for (uint i = 0; i < mine.corners.size(); i++) {
		const Corner &from = mine.corners[i];
		const Corner &to = mine.corners[(i + 1) % mine.corners.size()];
		const int surface = wrap(from.angle + 0x8000);

		if (!facesMove(move, surface))
			continue;

		for (uint j = 0; j < theirs.corners.size(); j++) {
			const Corner &before = theirs.corners[j];
			const uint next = (j + 1) % theirs.corners.size();
			const Corner &corner = theirs.corners[next];

			if (!cornerMeets(before.angle, corner.angle, from.angle))
				continue;

			const int dx = mover.x - mover.fromX;
			const int dy = mover.y - mover.fromY;

			if (!dx && !dy)
				continue;

			const int left = mover.x + from.x;
			const int top = mover.y + from.y;
			const int middle = mover.x + mine.width / 2 - left;
			Line path;

			path.x1 = ox + corner.x - left;
			path.y1 = oy + corner.y - top;
			path.x2 = path.x1 + dx;
			path.y2 = path.y1 + dy;

			Line side = {0, 0, to.x - from.x, to.y - from.y};
			int x, y;

			lengthen(side);

			if (!cross(path, side, x, y) || (x == side.x2 && y == side.y2))
				continue;

			const int facing = sideOf(surface);

			side.x1 -= kOutwardX[facing];
			side.y1 -= kOutwardY[facing];
			side.x2 -= kOutwardX[facing];
			side.y2 -= kOutwardY[facing];

			bool placed = false;

			if (hadContact && carriesOn(surface, hadAngle)) {
				placed = heightAt(side, path.x1, y);

				if (placed)
					mover.y -= y - path.y1;
			} else {
				placed = cross(path, side, x, y);

				if (placed) {
					mover.x -= x - path.x1;
					mover.y -= y - path.y1;
				}
			}

			if (!placed) {
				mover.x = mover.fromX;
				mover.y = mover.fromY;
			}

			noteContact(index, other, surface, j);

			if ((from.x > to.x) == (middle > x))
				body.heldLeft = true;
			else
				body.heldRight = true;

			met = true;
		}
	}

	return met;
}

bool Simulation::meet(uint index, uint other, bool hadContact, int hadAngle) {
	const Mover &mover = _movers[index];
	const Outline &mine = _outlines[_bodies[index].part];
	const Outline &theirs = _outlines[other];
	bool met = false;
	int ox, oy;

	if (theirs.corners.empty())
		return false;

	partPlace(other, ox, oy);

	for (int way = 0; way < 2; way++) {
		if (ox > MAX(mover.x, mover.fromX) + mine.width || oy > MAX(mover.y, mover.fromY) + mine.height
			|| ox + theirs.width < MIN(mover.x, mover.fromX)
			|| oy + theirs.height < MIN(mover.y, mover.fromY))
			return met;

		const int move = angleOf(mover.fromX - mover.x, mover.y - mover.fromY);

		met |= way ? meetCorners(index, other, move, hadContact, hadAngle)
				   : meetSides(index, other, move, hadContact, hadAngle);
	}

	return met;
}

void Simulation::findContact(uint index, int except) {
	Body &body = _bodies[index];
	const int had = body.contact;
	const int hadAngle = body.contactAngle;
	bool met = false;

	if (_outlines[body.part].corners.empty())
		return;

	body.heldLeft = body.heldRight = false;

	// What it was lying against is seen to first.
	for (int pass = 0; pass < 3; pass++) {
		for (uint i = 0; i < _parts.size(); i++) {
			const int other = _bodyOf[i];

			if (pass == 0 ? ((int)i != had) : ((int)i == had || (other >= 0) != (pass == 2)))
				continue;

			if (i == body.part || (int)i == except || _parts[i].placement == kPlacementBin)
				continue;

			if (other >= 0 && (!_bodies[other].active || _movers[other].bucket == (int)index))
				continue;

			if (body.type == kPartCat && _parts[i].type == kPartMouse)
				continue;

			met |= meet(index, i, had >= 0, hadAngle);
		}
	}

	if (!met)
		body.contact = -1;
	else if (had >= 0 && carriesOn(body.contactAngle, hadAngle))
		body.resting = true;
}

void Simulation::settlePlace(Mover &mover, bool across, bool down) {
	if (across)
		mover.fineX = (mover.vx >= 0) ? ((mover.x + 1) * kFraction - 1) : mover.x * kFraction;

	if (down)
		mover.fineY = (mover.pull >= 0) ? ((mover.y + 1) * kFraction - 1) : mover.y * kFraction;
}

void Simulation::limitSpeed(Mover &mover) const {
	mover.vx = CLIP(mover.vx, -mover.top, mover.top);
	mover.vy = CLIP(mover.vy, -mover.top, mover.top);
}

int Simulation::contactSlope(const Body &body) const {
	int angle = body.contactAngle;

	// On the flat with nothing under one end, it is slipping off the corner.
	if (angle == 0 || angle == wrap(kFlatCeiling)) {
		if (!body.heldLeft)
			angle += kCornerSlope;
		else if (!body.heldRight)
			angle -= kCornerSlope;
	}

	return wrap(angle);
}

void Simulation::rest(uint index) {
	const Body &body = _bodies[index];
	Mover &mover = _movers[index];
	const Part &other = _parts[body.contact];
	const int slope = contactSlope(body);
	const bool belt = other.type == kPartConveyor && _drive[body.contact];
	const int64 friction = belt ? 256 : MAX(materialOf(body.type).friction, materialOf(other.type).friction);
	const int64 across = cosine(-slope);
	const int64 along = sine(-slope);
	const int64 weight = ABS(mover.pull);
	const int64 press = (weight * across) >> 14;
	const bool uphill = (mover.vx > 0 && slope > 0) || (mover.vx < 0 && slope < 0);
	const int64 climb = uphill ? ((mover.vx * along) >> 14) : 0;
	const int64 grip = ((ABS(press) + ABS(climb)) * friction) >> 8;
	const int loss = (_parts[body.part].flags1 & kDragsAlong) ? kDraggingLoss : kRollingLoss;
	const int drag = (int)ABS((grip * across) >> 14) + loss;

	mover.vx += (int)((((weight * along) >> 14) * ABS(across)) >> 14);
	mover.vx = towardsZero(mover.vx, drag);

	const bool under = wrap(slope + 0x4000) < 0;

	mover.vy = (int)(((under ? -mover.vx : mover.vx) * along) >> 14);
	limitSpeed(mover);
	settlePlace(mover, false, true);
}

void Simulation::bounce(uint index) {
	const Body &body = _bodies[index];
	Mover &mover = _movers[index];
	const int slope = contactSlope(body);
	const int spring = MIN(materialOf(body.type).bounce, materialOf(_parts[body.contact].type).bounce);

	rotate(mover.vx, mover.vy, slope);

	if (body.kind == kBodyBall && ABS(mover.vy) > kAudibleImpact)
		requestSound(kSoundBounce[body.part % ARRAYSIZE(kSoundBounce)]);

	mover.vy = towardsZero(-((mover.vy * spring) >> 8), kDeadBounce);
	rotate(mover.vx, mover.vy, -slope);

	settlePlace(mover, true, true);
	limitSpeed(mover);
}

void Simulation::knock(uint index) {
	const uint otherIndex = (uint)_bodyOf[_bodies[index].contact];
	Mover &a = _movers[index];
	Mover &b = _movers[otherIndex];
	const Outline &shapeA = _outlines[_bodies[index].part];
	const Outline &shapeB = _outlines[_bodies[otherIndex].part];
	const int middleA = a.x + shapeA.width / 2;
	const int middleB = b.x + shapeB.width / 2;
	const int angle = wrap(angleOf(middleA - middleB,
								   (b.y + shapeB.height / 2) - (a.y + shapeA.height / 2)) - 0x4000);
	const int64 massA = materialOf(_bodies[index].type).mass;
	const int64 massB = materialOf(_bodies[otherIndex].type).mass;

	a.dealt = b.dealt = true;

	rotate(a.vx, a.vy, angle);
	rotate(b.vx, b.vy, angle);

	const int64 speedA = a.vx;
	const int64 speedB = b.vx;

	a.vx = (int)((massA * speedA + 2 * massB * speedB - massB * speedA) / (massA + massB));
	b.vx = (int)((2 * massA * speedA + massB * speedB - massA * speedB) / (massA + massB));

	rotate(a.vx, a.vy, -angle);
	rotate(b.vx, b.vy, -angle);

	a.vx >>= 1;
	a.vy >>= 1;
	b.vx >>= 1;
	b.vy >>= 1;

	// Two things all but still would lean on each other for ever.
	if (_bodies[index].resting || (ABS(a.vx) < kSluggish && ABS(b.vx) < kSluggish)) {
		if (middleA < middleB) {
			a.vx = MIN(a.vx, -kPushApart);
			b.vx = MAX(b.vx, kPushApart);
		} else {
			a.vx = MAX(a.vx, kPushApart);
			b.vx = MIN(b.vx, -kPushApart);
		}
	}

	limitSpeed(a);
	limitSpeed(b);
	settlePlace(a, true, true);
	settlePlace(b, true, true);
}

/** Speed something up towards the way it is being carried, and no further. */
static void carry(int &speed, int by) {
	speed += by;

	if (by > 0)
		speed = MIN(speed, by);
	else
		speed = MAX(speed, by);
}

bool Simulation::answerHit(uint index) {
	// What a part does about being run into. Most just stand there, which is
	// the answer true.
	Body &body = _bodies[index];
	Mover &mover = _movers[index];
	const uint other = (uint)body.contact;
	const Part &part = _parts[other];
	const Outline &shape = _outlines[body.part];
	int ox, oy;

	partPlace(other, ox, oy);

	const float speed = sqrt((float)mover.vx * mover.vx + (float)mover.vy * mover.vy) / kStepSpeed;

	if (part.type == kPartCat)
		_startled = true;

	// A shot comes to pieces on a cat, which stands its ground.
	if (part.type == kPartCat && body.type == kPartBullet) {
		mover.vx = mover.vy = 0;
		return false;
	}

	if (part.type == kPartBullet && body.type == kPartCat) {
		_startled = true;
		_movers[_bodyOf[other]].vx = _movers[_bodyOf[other]].vy = 0;
		return false;
	}

	if (part.type == kPartBullet && body.type == kPartBalloon) {
		burst(index, other);
		return true;
	}

	if (part.type == kPartBalloon && body.type == kPartBullet && _bodies[_bodyOf[other]].active) {
		burst((uint)_bodyOf[other], body.part);
		return true;
	}

	// A bellows is only worked by its handles.
	bool missed = part.type == kPartBellows
						&& (part.flipHoriz() ? (body.contactSide != 1 && body.contactSide != 3)
											 : (body.contactSide != 0 && body.contactSide != 4));

	if (part.type == kPartScissors) {
		const uint side = body.contactSide;
		const bool turned = part.flipHoriz();

		// Nor a pair of scissors by its blades, which a balloon bursts on.
		missed = turned ? (side != 1 && side != 2 && side != 4 && side != 5)
						: (side != 0 && side != 1 && side != 5 && side != 6);

		if (body.type == kPartBalloon && side == (turned ? 7u : 3u)) {
			burst(index, other);
			return true;
		}
	}

	if (!missed)
		_struck[other] = MAX(_struck[other], speed);

	if (_bodyOf[other] >= 0)
		_struck[body.part] = MAX(_struck[body.part], speed);

	switch (part.type) {
	case kPartConveyor: {
		const int turning = part.flipHoriz() ? -_drive[other] : _drive[other];

		// The belt runs back along the underside.
		if (turning && body.contactSide == 0)
			carry(mover.vx, turning * kConveyorSpeed);
		else if (turning && body.contactSide == 2)
			carry(mover.vx, -turning * kConveyorSpeed);

		return true;
	}

	case kPartFlashlight:
		// It is switched on by the button on top, and stays on.
		if (body.contactSide == 0 && !part.appearance) {
			_parts[other].appearance = 1;
			requestSound(kSoundClick);
		}

		return true;

	case kPartFishbowl:
		// It goes to pieces without stopping what broke it.
		return hasFired(other);

	case kPartGear: {
		if (!_drive[other])
			return true;

		if (body.type == kPartBalloon) {
			burst(index, other);
			return true;
		}

		// The teeth take hold of whatever meets them, along the way they go.
		const uint side = (body.contactSide + (_drive[other] > 0 ? 0 : 4)) & 7;
		static const int aside[8] = {2, 1, 0, -1, -2, -1, 0, 1};
		static const int down[8] = {0, 1, 2, 1, 0, -1, -2, -1};

		if (aside[side])
			carry(mover.vx, aside[side] * kGearSpeed / 2);

		if (down[side])
			carry(mover.vy, down[side] * kGearSpeed / 2);

		return true;
	}

	case kPartTeeter: {
		if (_stuck[other])
			return true;

		const uint16 lies = teeterSide(part, part.appearance);
		const int middle = mover.x + shape.width / 2 - ox;
		int tilt = 0;

		if (body.contactSide == 0)
			tilt = (middle >= kTeeterPivotRight) ? 1 : (middle <= kTeeterPivotLeft) ? -1 : 0;
		else if (body.contactSide == 2)
			tilt = -1;
		else if (body.contactSide == 6)
			tilt = 1;

		if (!tilt || lies == (tilt > 0 ? kTeeterRightDown : kTeeterLeftDown))
			return true;

		// With something on both ends, the harder pushed wins.
		if (_tilts[other] && _tiltForce[other] >= mover.force)
			return true;

		_tilts[other] = tilt;
		_tiltForce[other] = mover.force;
		body.contact = -1;
		return false;
	}

	case kPartTrampoline: {
		const int aside = mover.x + shape.width / 2 - (ox + _outlines[other].width / 2);

		if (body.contactSide != 0 || ABS(aside) > kTrampolineMiddle)
			return true;

		// It gives for a moment, then throws back rather more than it got.
		if (!_springs[other])
			_springs[other] = 1;

		if (ABS(mover.vx) >= kTrampolineThrow)
			mover.vx >>= 1;

		body.contact = -1;
		body.resting = false;
		mover.fineY = mover.y * kFraction;

		if (_springs[other] == kTrampolineThrows + 1) {
			mover.vy = -ABS(mover.vy) - kTrampolineThrow;
			limitSpeed(mover);
		}

		return false;
	}

	case kPartBucket: {
		// Something dropping in at the mouth is not dropping on the rim.
		const Mover &bucket = _movers[_bodyOf[other]];
		const int middle = mover.fromX + shape.width / 2 - (bucket.fromX + kBucketWall);

		return !(mover.vy > 0 && middle > 0 && middle < kBucketMouth);
	}

	default:
		return true;
	}
}

void Simulation::blow(uint from, int strength, int reach, int windmillReach) {
	const Part &part = _parts[from];
	int ox, oy;

	partPlace(from, ox, oy);

	for (uint i = 0; i < _parts.size(); i++) {
		Part &blown = _parts[i];
		const int body = _bodyOf[i];

		if (i == from || blown.placement == kPlacementBin || (body >= 0 && !_bodies[body].active))
			continue;

		if (body < 0 && blown.type != kPartWindmill && blown.type != kPartCandle)
			continue;

		int x, y;

		partPlace(i, x, y);

		if (y + blown.height1 < oy - kBlowAbove || y > oy + part.height1)
			continue;

		const int gap = part.flipHoriz() ? (ox - (x + blown.width1)) : (x - (ox + part.width1));
		const bool behind = part.flipHoriz() ? (x > ox + part.width1) : (x + blown.width1 < ox);

		if (behind || gap > reach)
			continue;

		if (blown.type == kPartWindmill) {
			if (gap < windmillReach)
				_blown[i] = kWindmillSteps;

			continue;
		}

		if (blown.type == kPartCandle) {
			if (blown.appearance) {
				blown.appearance = 0;
			}

			continue;
		}

		// The nearer it is and the lighter, the harder it is pushed.
		const int push = (strength * (256 - MAX(gap, 1)) >> 8) / MAX<int>(materialOf(blown.type).mass, 1);

		_movers[body].vx += part.flipHoriz() ? -push : push;
		limitSpeed(_movers[body]);
	}
}

void Simulation::blowWinds() {
	for (uint i = 0; i < _parts.size(); i++) {
		if (_blown[i])
			_blown[i]--;
	}

	for (uint i = 0; i < _parts.size(); i++) {
		Part &part = _parts[i];

		if (part.placement == kPlacementBin)
			continue;

		if (part.type == kPartFan && _powered.size() && _powered[i]) {
			blow(i, kFanStrength, kFanReach, kFanWindmill);
		} else if (part.type == kPartBellows && hasFired(i) && part.appearance < kBellowsShut) {
			// It takes two steps to shut, and blows on both of them.
			part.appearance++;
			buildOutline(i);
			_masksDirty = true;
			blow(i, kBellowsStrength, kBellowsReach, kBellowsReach + 1);
		}
	}
}

void Simulation::swingTeeters() {
	for (uint t = 0; t < _parts.size(); t++) {
		const int tilt = _tilts[t];
		const int64 force = _tiltForce[t];

		_tilts[t] = 0;
		_tiltForce[t] = 0;

		if (!tilt)
			continue;

		// Whatever its ends are tied to has to let it go.
		if (!_freed[t]) {
			_tilts[t] = tilt;
			_tiltForce[t] = force;

			if (teeterHeld(t, -1, true))
				_stuck[t] = true;
			else
				teeterHeld(t, -1, false);

			_tilts[t] = 0;
			_tiltForce[t] = 0;

			if (_stuck[t])
				continue;
		}

		_freed[t] = false;

		Part &part = _parts[t];
		const uint16 lies = (uint16)CLIP<int>(teeterSide(part, part.appearance) + tilt,
											  kTeeterLeftDown, kTeeterRightDown);

		part.appearance = teeterSide(part, lies);
		buildOutline(t);
		_masksDirty = true;

		if (lies != kTeeterLevel)
			requestSound(kSoundTeeter);

		int ox, oy;

		partPlace(t, ox, oy);

		const Line plank = {kTeeterPlank[lies][0], kTeeterPlank[lies][1],
							kTeeterPlank[lies][2], kTeeterPlank[lies][3]};
		const int pivot = _outlines[t].width / 2;

		// Whatever the plank has swung into is sent on its way: up and out
		// on the end that rises, down and out on the end that drops.
		for (uint b = 0; b < _bodies.size(); b++) {
			Mover &mover = _movers[b];
			const Outline &shape = _outlines[_bodies[b].part];
			bool crossed = false;

			if (!_bodies[b].active)
				continue;

			for (uint c = 0; c < shape.corners.size() && !crossed; c++) {
				const Corner &from = shape.corners[c];
				const Corner &to = shape.corners[(c + 1) % shape.corners.size()];
				const Line side = {mover.x + from.x - ox, mover.y + from.y - oy,
								   mover.x + to.x - ox, mover.y + to.y - oy};
				int x, y;

				crossed = cross(side, plank, x, y);
			}

			if (!crossed)
				continue;

			const bool onLeft = mover.x + shape.width / 2 - ox < pivot;
			const int speed = throwFor(_bodies[b].type);

			mover.vx = (onLeft ? -1 : 1) * (speed >> 2);
			mover.vy = (onLeft == (tilt < 0)) ? speed : -speed;

			// Put it back on its own side of the plank.
			const int lift = (mover.vy < 0) ? -kTeeterLift : kTeeterLift;

			mover.fromY = mover.y + lift;
			findContact(b, -1);
			mover.fromY = mover.y - lift;
			findContact(b, (int)t);
			mover.fromY = mover.y;

			// It sets off from the edge of the pixel it is headed for.
			mover.fineY = (mover.vy < 0) ? mover.y * kFraction : (mover.y + 1) * kFraction - 1;
		}
	}
}

void Simulation::moveBody(uint index) {
	Body &body = _bodies[index];
	Mover &mover = _movers[index];

	if (body.resting)
		mover.fineY += (mover.pull > 0) ? kSettle : -kSettle;

	mover.fineX += mover.vx;
	mover.fineY += mover.vy;
	mover.x = mover.fineX >> kFractionBits;
	mover.y = mover.fineY >> kFractionBits;

	body.resting = false;
	findContact(index, -1);

	bool tied = false;

	for (uint r = 0; r < _ropes.size() && !tied; r++) {
		const Common::Array<uint> &path = _ropes[r].path;

		tied = path[0] == body.part || path[path.size() - 1] == body.part;
	}

	if (!tied)
		return;

	// Being pulled about by a rope may bring it up against something else.
	const Body before = body;
	const bool pulled = pullRope(index);

	if (pulled)
		body.resting = mover.meetsFixed = mover.meetsLoose = false;
	else
		body.contact = -1;

	findContact(index, -1);

	if (body.contact < 0 && !pulled) {
		body.contact = before.contact;
		body.heldLeft = before.heldLeft;
		body.heldRight = before.heldRight;
	}
}

void Simulation::ropePixel(const Rope &rope, uint at, uint slot, int &x, int &y) const {
	const Part &part = _parts[rope.path[at]];
	int ox = part.ropeAnchorX;
	int oy = part.ropeAnchorY;

	if (_renderer)
		_renderer->ropeAnchorOffset(part, ox, oy, slot);

	partPlace(rope.path[at], x, y);
	x += ox;
	y += oy;
}

int Simulation::ropeRun(const Rope &rope, uint end, int &dx, int &dy) const {
	const uint last = rope.path.size() - 1;
	int x, y, toX, toY;

	const uint at = end ? last : 0;
	const uint next = end ? last - 1 : 1;

	ropePixel(rope, at, rope.slots[end], x, y);
	ropePixel(rope, next, (last == 1) ? rope.slots[1 - end]
									  : _parts[rope.path[next]].ropeSide(rope.path[at]), toX, toY);
	dx = x - toX;
	dy = y - toY;

	const int longer = MAX(ABS(dx), ABS(dy));
	const int shorter = MIN(ABS(dx), ABS(dy));

	return longer + (shorter >> 2) + (shorter >> 3);
}

int Simulation::ropeEffect(const Rope &rope, uint end, bool down) const {
	int dx, dy, otherX, otherY;

	ropeRun(rope, end, dx, dy);
	ropeRun(rope, 1 - end, otherX, otherY);

	if (down ? (dy < 0) : (dy > 0))
		return kRopeSlack;

	const int sideways = (otherX > 0) ? kRopeLeft : kRopeRight;

	if (down)
		return sideways | ((otherY < 0) ? kRopeDown : kRopeUp);

	return sideways | ((otherY > 0) ? kRopeUp : kRopeDown);
}

bool Simulation::tug(uint from, Rope &rope, uint end, int effect, bool trying, int64 force) {
	const uint index = rope.path[end ? rope.path.size() - 1 : 0];
	Part &part = _parts[index];
	const int body = _bodyOf[index];

	switch (part.type) {
	case kPartTeeter: {
		if (effect != kRopeSlack && rope.slack) {
			// What was let out has to be taken up again first.
			if (!trying)
				rope.slack--;

			return false;
		}

		if (effect != kRopeSlack) {
			const uint16 lies = teeterSide(part, part.appearance);
			const bool down = (effect & kRopeDown) != 0;
			const int tilt = (down == (rope.slots[end] == 0)) ? -1 : 1;

			if (lies == (tilt < 0 ? kTeeterLeftDown : kTeeterRightDown)) {
				_stuck[index] = true;
				return true;
			}

			const int wasTilting = _tilts[index];

			_tilts[index] = tilt;

			const int64 wasForce = _tiltForce[index];

			_tiltForce[index] = force;

			const bool held = teeterHeld(index, (int)from, trying);

			_tiltForce[index] = wasForce;

			if (trying)
				_tilts[index] = wasTilting;
			else if (!held)
				_freed[index] = true;

			if (held)
				_stuck[index] = true;
		}

		if (_stuck[index])
			return true;

		if (effect == kRopeSlack)
			rope.slack++;

		return false;
	}

	case kPartBalloon:
	case kPartBucket:
	case kPartBirdcage: {
		if (effect == kRopeSlack) {
			rope.slack++;
			return false;
		}

		if (body < 0 || !_bodies[body].active)
			return false;

		// A see-saw has only to match what hangs from it; anything else has
		// to be twice as strong.
		const int64 own = _movers[body].force;

		if ((_parts[from].type == kPartTeeter ? own : own * 2) > force)
			return true;

		if (part.type == kPartBirdcage && !trying && (effect & kRopeUp))
			_movers[body].y -= kBirdcageJump;

		return false;
	}

	case kPartPistol: {
		const int fires = part.flipHoriz() ? kRopeRight : kRopeLeft;

		if (effect == kRopeSlack) {
			rope.slack++;
			return false;
		}

		if (!(effect & fires) || hasFired(index))
			return true;

		if (!trying)
			_tugged[index] = true;

		return false;
	}

	case kPartBulb:
	case kPartPlunger:
	case kPartMonkey: {
		if (effect == kRopeSlack) {
			rope.slack++;
			return false;
		}

		const bool done = (part.type == kPartBulb) ? (part.appearance & 1) != 0 : hasFired(index);

		if ((effect & kRopeUp) || done)
			return true;

		if (!trying)
			_tugged[index] = true;

		return false;
	}

	default:
		// A hook, say, has nothing to give and does not mind.
		return false;
	}
}

bool Simulation::teeterHeld(uint teeter, int except, bool trying) {
	if (_stuck[teeter])
		return true;

	for (uint r = 0; r < _ropes.size(); r++) {
		Rope &rope = _ropes[r];

		for (uint end = 0; end < 2; end++) {
			const uint last = rope.path.size() - 1;

			if (rope.path[end ? last : 0] != teeter || (int)rope.path[end ? 0 : last] == except)
				continue;

			const bool down = (_tilts[teeter] > 0) == (rope.slots[end] != 0);
			const int effect = ropeEffect(rope, end, down);

			if (tug(teeter, rope, 1 - end, effect, trying, _tiltForce[teeter]))
				return true;
		}
	}

	return false;
}

bool Simulation::pullRope(uint index) {
	const Body &body = _bodies[index];
	Mover &mover = _movers[index];
	int found = -1;

	for (uint r = 0; r < _ropes.size() && found < 0; r++) {
		if (_ropes[r].path[0] == body.part || _ropes[r].path[_ropes[r].path.size() - 1] == body.part)
			found = (int)r;
	}

	if (found < 0)
		return false;

	Rope &rope = _ropes[found];
	const uint end = (rope.path[0] == body.part) ? 0 : 1;
	const uint otherPart = rope.path[end ? 0 : rope.path.size() - 1];
	const int other = _bodyOf[otherPart];
	const int wentDown = (mover.y > mover.fromY) - (mover.y < mover.fromY);
	int &mine = rope.allowed[end];
	int &theirs = rope.allowed[1 - end];
	int dx, dy, otherX, otherY;
	const int run = ropeRun(rope, end, dx, dy);
	int missing = run - mine;
	const int spare = theirs - ropeRun(rope, 1 - end, otherX, otherY);

	// Whatever the other end is not using is there for this one to have.
	if (missing > 0 && spare > 0) {
		const int taken = MIN(missing, spare);

		mine += taken;
		theirs -= taken;
		missing -= taken;
	}

	// The heavier of the two draws the lighter one in after it.
	if (missing > 0 && other >= 0 && _bodies[other].active && mover.mass > _movers[other].mass) {
		const int64 pull = (int64)missing * (mover.mass - _movers[other].mass);
		int drawn = MIN<int>(MAX<int>((int)((pull + mover.mass) / mover.mass), 1), ABS(theirs));

		if (drawn) {
			theirs -= drawn;
			pullRope((uint)other);

			_bodies[other].resting = false;
			_movers[other].meetsFixed = _movers[other].meetsLoose = false;
			findContact((uint)other, -1);

			// It may not have been able to come all that way.
			const int left = ropeRun(rope, 1 - end, otherX, otherY) - theirs;

			theirs += left;
			drawn -= left;
			mine += drawn;
			missing = run - mine;
		}
	}

	if (missing <= 0)
		return false;

	// The rest it cannot have, so it is brought back to where its rope ends.
	mover.x += dx * mine / run - dx;
	mover.y += dy * mine / run - dy;
	mover.fineX = mover.x * kFraction;
	mover.fineY = mover.y * kFraction;

	if (mover.x == mover.fromX)
		mover.vy = 0;

	if (!wentDown)
		return true;

	const int effect = ropeEffect(rope, end, wentDown > 0);

	if (_parts[otherPart].type == kPartTeeter) {
		const uint16 lies = teeterSide(_parts[otherPart], _parts[otherPart].appearance);
		const bool down = (effect & kRopeDown) != 0;
		const int tilt = (down == (rope.slots[1 - end] == 0)) ? -1 : 1;

		if (!_tilts[otherPart] || _tiltForce[otherPart] < mover.force) {
			_tilts[otherPart] = (lies == (tilt < 0 ? kTeeterLeftDown : kTeeterRightDown)) ? 0 : tilt;
			_tiltForce[otherPart] = mover.force;
		}
	} else {
		tug(body.part, rope, 1 - end, effect, false, mover.force);
	}

	return true;
}

void Simulation::loadBucket(uint index) {
	const Mover &bucket = _movers[index];

	for (uint b = 0; b < _bodies.size(); b++) {
		Mover &mover = _movers[b];

		if (b == index || !_bodies[b].active || _bodies[b].type == kPartBirdcage)
			continue;

		const Outline &shape = _outlines[_bodies[b].part];
		const int middle = mover.fromX + shape.width / 2 - (bucket.fromX + kBucketWall);
		const int bottom = mover.fromY + shape.height - bucket.fromY;

		if (middle <= 0 || middle >= kBucketMouth)
			continue;

		const bool dropping = _bodies[b].contact == (int)_bodies[index].part && mover.vy > 0;

		if (dropping || (bottom > kBucketDepth && bottom < _parts[_bodies[index].part].height1)) {
			if (mover.bucket != (int)index)
				_movers[index].mass = MIN(_movers[index].mass + mover.mass, kHeaviest);

			mover.bucket = (int)index;
			mover.vx = bucket.vx;
			mover.vy = bucket.vy;
		}
	}
}

void Simulation::updateBullets() {
	for (uint i = 0; i < _bodies.size(); i++) {
		Body &body = _bodies[i];
		Part &part = _parts[body.part];

		if (body.type != kPartBullet || !body.active)
			continue;

		// Anything that turns it aside is the end of it.
		if (part.appearance == kBulletGone)
			body.active = false;
		else if (part.appearance || ABS(body.vx) * kStepSpeed != kBulletSpeed)
			part.appearance++;

		body.appearance = part.appearance;
	}

	uint bullet = 0;

	for (uint i = 0; i < _parts.size(); i++) {
		Part &pistol = _parts[i];

		if (pistol.type != kPartPistol || pistol.placement == kPlacementBin)
			continue;

		// Each has the one bullet, kept in the order the pistols are in.
		while (_bodies[bullet].type != kPartBullet)
			bullet++;

		Body &body = _bodies[bullet++];

		if (!hasFired(i) || pistol.appearance >= kPistolDone)
			continue;

		if (++pistol.appearance != kPistolShoots)
			continue;

		Part &part = _parts[body.part];
		const bool turned = pistol.flipHoriz();

		part.placement = kPlacementMoving;
		part.flags2 = pistol.flags2 & kAppearanceFlipHoriz;
		part.x = pistol.x + (turned ? kBulletAheadTurned : kBulletAhead);
		part.y = pistol.y + kBulletDown;

		body.active = true;
		body.x = part.x + _level->originX() + part.width1 / 2.0f;
		body.y = part.y + _level->originY() + part.height1 / 2.0f;
		body.vx = (turned ? -kBulletSpeed : kBulletSpeed) / kStepSpeed;
		body.vy = 0;
	}
}

void Simulation::moveBodies() {
	updateBullets();

	// How each kind of thing falls depends on how it compares with the air:
	// what is heavier drops a little slower for it and what is lighter rises.
	int gravity = _level->gravity();
	int air = _level->airPressure();

	gravity = (gravity < 140) ? gravity / 4 + 1 : (gravity > 278) ? gravity * 2 : gravity;
	air = (air < 70) ? air / 2 : air * 16;

	for (uint i = 0; i < _parts.size(); i++)
		buildOutline(i);

	for (uint i = 0; i < _bodies.size(); i++) {
		const Body &body = _bodies[i];
		const Part &part = _parts[body.part];
		const int density = MAX<int>(materialOf(body.type).density, 1);
		Mover &mover = _movers[i];

		const Mover before = mover;

		mover = Mover();
		mover.force = before.force;
		mover.mass = materialOf(body.type).mass;
		mover.pull = (density == air) ? 0
				   : (density > air) ? gravity - gravity * air / density
				   : gravity * density / air - gravity;
		mover.top = (body.type == 43 || body.type == kPartBullet) ? 0x3000 : 0x2600 - air;

		// A bullet goes straight.
		if (body.type == kPartBullet)
			mover.pull = 0;

		if (body.kind == kBodyRocket)
			mover.pull = hasFired(body.part) ? -kRocketClimb : 0;

		mover.fineX = (int)floor((body.x - part.width1 / 2.0f) * kFraction + 0.5f);
		mover.fineY = (int)floor((body.y - part.height1 / 2.0f) * kFraction + 0.5f);
		mover.x = mover.fromX = mover.fineX >> kFractionBits;
		mover.y = mover.fromY = mover.fineY >> kFractionBits;

		// What was stopped short sets off again from where it was stopped,
		// unless something else, such as a rope, has moved it since.
		if (before.placed && body.x == before.shownX && body.y == before.shownY) {
			mover.fineX = before.fineX;
			mover.fineY = before.fineY;
			mover.x = mover.fromX = before.x;
			mover.y = mover.fromY = before.y;
		}

		mover.vx = (int)floor(body.vx * kStepSpeed + 0.5f);
		mover.vy = (int)floor(body.vy * kStepSpeed + 0.5f);
		mover.still = !body.active || (body.kind == kBodyRocket && !hasFired(body.part));
	}

	for (uint i = 0; i < _ropes.size(); i++) {
		int dx, dy;

		for (uint end = 0; end < 2; end++) {
			if (_ropes[i].allowed[end] < 0)
				_ropes[i].allowed[end] = ropeRun(_ropes[i], end, dx, dy);
		}
	}

	for (uint i = 0; i < _parts.size(); i++)
		_stuck[i] = false;

	blowWinds();
	swingTeeters();

	for (uint i = 0; i < _parts.size(); i++) {
		if (_springs[i] && ++_springs[i] > kTrampolinePictures)
			_springs[i] = 0;
	}

	for (uint i = 0; i < _bodies.size(); i++) {
		Mover &mover = _movers[i];

		if (mover.still)
			continue;

		mover.vy += mover.pull;
		limitSpeed(mover);
		mover.force = (int64)materialOf(_bodies[i].type).mass * (ABS(mover.vx) + ABS(mover.vy));
	}

	for (uint i = 0; i < _bodies.size(); i++) {
		if (!_movers[i].still && _bodies[i].type != kPartBucket)
			moveBody(i);
	}

	// Buckets go last, taking along what is in them.
	for (uint i = 0; i < _bodies.size(); i++) {
		Mover &bucket = _movers[i];

		if (bucket.still || _bodies[i].type != kPartBucket)
			continue;

		loadBucket(i);
		moveBody(i);

		const int dx = bucket.x - bucket.fromX;
		const int dy = bucket.y - bucket.fromY;

		for (uint b = 0; (dx || dy) && b < _bodies.size(); b++) {
			Mover &mover = _movers[b];

			if (mover.bucket != (int)i)
				continue;

			mover.x += dx;
			mover.y += dy;
			mover.fineX = mover.x * kFraction;
			mover.fineY = mover.y * kFraction;
		}
	}

	for (uint i = 0; i < _bodies.size(); i++) {
		const Mover &mover = _movers[i];

		if (mover.still || mover.dealt || !_bodies[i].active || _bodies[i].contact < 0)
			continue;

		if (!mover.meetsFixed && !mover.meetsLoose)
			continue;

		if (!answerHit(i))
			continue;

		if (mover.meetsLoose)
			knock(i);
		else if (_bodies[i].resting)
			rest(i);
		else
			bounce(i);
	}

	for (uint i = 0; i < _bodies.size(); i++) {
		Body &body = _bodies[i];
		Mover &mover = _movers[i];

		if (mover.still || !body.active)
			continue;

		const Part &part = _parts[body.part];
		const float previousY = body.y;

		// It is seen where it was stopped, not where it was headed.
		body.x = mover.shownX = mover.x + part.width1 / 2.0f;
		body.y = mover.shownY = mover.y + part.height1 / 2.0f;
		mover.placed = true;
		body.vx = mover.vx / kStepSpeed;
		body.vy = mover.vy / kStepSpeed;

		checkHoops(body, previousY);
		checkBuckets(body, previousY);
	}
}

} // End of namespace Tim
