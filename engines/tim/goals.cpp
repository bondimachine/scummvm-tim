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

#include "common/rect.h"
#include "common/util.h"

#include "tim/level.h"
#include "tim/sim.h"

namespace Tim {

/**
 * What a puzzle wants of some of the parts on its board.
 *
 * What each puzzle asks for is not written down in the level file: the
 * original keeps it in its own code, and checks it after every step.
 */
enum Want {
	kEvery,    ///< all there are have to fit, even if there are none
	kSome,     ///< at least one has to
	kNone,     ///< not one may
	kFew       ///< fewer than two may
};

/** Which of the parts are looked at, and what is looked at in them. */
enum {
	kOwn = 1,     ///< only what came with the puzzle
	kGone = 2,    ///< it has been used up, burst or eaten
	kRiding = 4,  ///< it is in a bucket
	kHome = 8,    ///< it is Mel and has got home, or something that got what it was after
	kEaten = 16,
	kSucked = 32,
	kPunched = 64
};

static const int kAnything = 0x7fff;

struct Clause {
	byte puzzle;
	Want want;
	byte type;
	byte flags;
	int left, right, top, bottom; ///< where its corner is to be
	int firstPicture, lastPicture;
};

#define ANYWHERE -kAnything, kAnything, -kAnything, kAnything
#define ANY_PICTURE 0, kAnything
#define FROM(place) place, kAnything
#define UP_TO(place) -kAnything, place
#define AT(place) place, place
#define ACROSS -kAnything, kAnything
#define DOWN -kAnything, kAnything

/** A puzzle is solved when everything listed for it holds at once. */
static const Clause kClauses[] = {
	{1, kSome, kPartBasketball, 0, 425, 473, 137, 151, ANY_PICTURE},
	{3, kEvery, kPartBalloon, kOwn | kGone, ANYWHERE, ANY_PICTURE},
	{4, kSome, kPartBowlingBall, 0, ACROSS, FROM(369), ANY_PICTURE},
	{5, kSome, kPartBaseball, 0, 24, 243, AT(249), ANY_PICTURE},
	{7, kEvery, kPartFishbowl, 0, ANYWHERE, FROM(11)},
	{8, kEvery, kPartBalloon, kOwn | kGone, ANYWHERE, ANY_PICTURE},
	{9, kEvery, kPartBucket, 0, ACROSS, AT(248), ANY_PICTURE},
	{12, kSome, kPartTennisBall, 0, FROM(340), AT(313), ANY_PICTURE},
	{14, kEvery, kPartCannon, 0, ANYWHERE, AT(11)},
	{15, kEvery, kPartCannon, 0, ANYWHERE, AT(11)},
	{16, kEvery, kPartCandle, 0, ANYWHERE, FROM(1)},
	{17, kEvery, kPartPlunger, 0, ANYWHERE, AT(2)},
	{17, kEvery, kPartExplosion, kGone, ANYWHERE, ANY_PICTURE},
	{17, kEvery, kPartDynamite, kGone, ANYWHERE, ANY_PICTURE},
	{18, kSome, kPartMouse, 0, FROM(409), AT(269), ANY_PICTURE},
	{22, kFew, kPartBalloon, 0, ANYWHERE, AT(0)},
	{23, kEvery, kPartBaseball, 0, 488, 528, FROM(272), ANY_PICTURE},
	{23, kEvery, kPartTennisBall, 0, UP_TO(487), FROM(272), ANY_PICTURE},
	{27, kEvery, kPartBalloon, kOwn | kGone, ANYWHERE, ANY_PICTURE},
	{28, kSome, kPartBaseball, 0, ACROSS, AT(57), ANY_PICTURE},
	{28, kSome, kPartBaseball, 0, ACROSS, AT(105), ANY_PICTURE},
	{28, kSome, kPartBaseball, 0, ACROSS, AT(153), ANY_PICTURE},
	{28, kSome, kPartBaseball, 0, ACROSS, AT(201), ANY_PICTURE},
	{28, kSome, kPartBaseball, 0, ACROSS, AT(249), ANY_PICTURE},
	{28, kSome, kPartBaseball, 0, ACROSS, AT(297), ANY_PICTURE},
	{29, kEvery, kPartBaseball, 0, ACROSS, FROM(368), ANY_PICTURE},
	{30, kEvery, kPartBalloon, kOwn | kGone, ANYWHERE, ANY_PICTURE},
	{31, kEvery, kPartBasketball, 0, 342, 442, FROM(218), ANY_PICTURE},
	{33, kEvery, kPartBalloon, kOwn | kGone, ANYWHERE, ANY_PICTURE},
	{34, kEvery, kPartJackInTheBox, 0, ANYWHERE, AT(18)},
	{35, kSome, kPartBowlingBall, 0, 470, 508, 198, 208, ANY_PICTURE},
	{37, kSome, kPartMouse, 0, 32, 120, FROM(289), ANY_PICTURE},
	{38, kSome, kPartBowlingBall, 0, 328, 360, AT(232), ANY_PICTURE},
	{39, kEvery, kPartBirdcage, 0, ACROSS, AT(248), ANY_PICTURE},
	{39, kEvery, kPartCat, 0, AT(425), DOWN, ANY_PICTURE},
	{39, kSome, kPartCannonball, 0, ANYWHERE, ANY_PICTURE},
	{39, kEvery, kPartCannonball, kRiding, ANYWHERE, ANY_PICTURE},
	{40, kEvery, kPartBasketball, 0, 246, 332, AT(232), ANY_PICTURE},
	{41, kSome, kPartCat, 0, FROM(442), AT(287), ANY_PICTURE},
	{42, kEvery, kPartDynamite, kGone, ANYWHERE, ANY_PICTURE},
	{42, kEvery, kPartExplosion, kGone, ANYWHERE, ANY_PICTURE},
	{43, kSome, kPartBucket, 0, ACROSS, AT(280), ANY_PICTURE},
	{44, kSome, kPartTennisBall, 0, FROM(280), FROM(91), ANY_PICTURE},
	{45, kEvery, kPartBalloon, kOwn | kGone, ANYWHERE, ANY_PICTURE},
	{46, kEvery, kPartFishbowl, 0, ANYWHERE, UP_TO(10)},
	{46, kEvery, kPartCannonball, 0, ACROSS, FROM(368), ANY_PICTURE},
	{47, kSome, kPartBucket, 0, UP_TO(116), AT(280), ANY_PICTURE},
	{47, kSome, kPartBucket, 0, FROM(408), AT(280), ANY_PICTURE},
	{49, kEvery, kPartBaseball, 0, UP_TO(74), FROM(292), ANY_PICTURE},
	{49, kEvery, kPartTennisBall, 0, FROM(454), FROM(292), ANY_PICTURE},
	{50, kEvery, kPartBalloon, kOwn | kGone, ANYWHERE, ANY_PICTURE},
	{51, kEvery, kPartFishbowl, 0, ANYWHERE, FROM(11)},
	{52, kSome, kPartBirdcage, 0, ACROSS, AT(264), ANY_PICTURE},
	{53, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{54, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{55, kEvery, kPartBoxingGlove, 0, ANYWHERE, AT(9)},
	{56, kEvery, kPartCandle, 0, ANYWHERE, FROM(1)},
	{57, kEvery, kPartMouse, 0, ACROSS, FROM(368), ANY_PICTURE},
	{59, kEvery, kPartBucket, 0, 208, 238, AT(296), ANY_PICTURE},
	{59, kSome, kPartCannonball, kRiding, ANYWHERE, ANY_PICTURE},
	{60, kEvery, kPartCat, 0, ACROSS, FROM(200), ANY_PICTURE},
	{61, kSome, kPartBirdcage, 0, ACROSS, AT(248), ANY_PICTURE},
	{62, kEvery, kPartBalloon, kOwn | kGone, ANYWHERE, ANY_PICTURE},
	{63, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{64, kEvery, kPartCannon, 0, ANYWHERE, AT(11)},
	{65, kEvery, kPartFishbowl, 0, ANYWHERE, FROM(11)},
	{67, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{69, kEvery, kPartBulb, 0, ANYWHERE, FROM(1)},
	{69, kNone, kPartBulb, 0, ANYWHERE, AT(2)},
	{70, kEvery, kPartFishbowl, 0, ANYWHERE, UP_TO(10)},
	{71, kEvery, kPartBaseball, 0, 360, 378, FROM(193), ANY_PICTURE},
	{72, kEvery, kPartBaseball, kRiding, ANYWHERE, ANY_PICTURE},
	{73, kEvery, kPartCannon, 0, ANYWHERE, AT(11)},
	{74, kEvery, kPartMouse, 0, ACROSS, FROM(368), ANY_PICTURE},
	{75, kEvery, kPartDynamite, kGone, ANYWHERE, ANY_PICTURE},
	{75, kEvery, kPartExplosion, kGone, ANYWHERE, ANY_PICTURE},
	{76, kEvery, kPartBalloon, kOwn, ANYWHERE, AT(0)},
	{77, kEvery, kPartBasketball, 0, 24, 148, FROM(256), ANY_PICTURE},
	{77, kEvery, kPartBowlingBall, 0, 24, 148, FROM(256), ANY_PICTURE},
	{77, kEvery, kPartCannonball, 0, 24, 148, FROM(256), ANY_PICTURE},
	{77, kSome, kPartCannonball, 0, ANYWHERE, ANY_PICTURE},
	{78, kEvery, kPartCat, 0, ANYWHERE, AT(0)},
	{78, kEvery, kPartFishbowl, 0, ANYWHERE, UP_TO(10)},
	{79, kEvery, kPartBasketball, 0, 329, 407, FROM(285), ANY_PICTURE},
	{79, kEvery, kPartBowlingBall, 0, 457, 537, FROM(285), ANY_PICTURE},
	{80, kSome, kPartBasketball, 0, 424, 441, 104, 121, ANY_PICTURE},
	{82, kSome, kPartBasketball, 0, 8, 40, AT(40), ANY_PICTURE},
	{83, kEvery, kPartCandle, 0, ANYWHERE, FROM(1)},
	{84, kEvery, kPartCannonball, kRiding, ANYWHERE, ANY_PICTURE},
	{84, kEvery, kPartBucket, 0, ACROSS, FROM(5000), ANY_PICTURE},
	{85, kSome, kPartBirdcage, 0, 438, 448, AT(264), ANY_PICTURE},
	{86, kSome, kPartMouse, 0, 411, 460, AT(301), ANY_PICTURE},
	{87, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{89, kEvery, kPartAlligator, kHome, ANYWHERE, ANY_PICTURE},
	{90, kEvery, kPartBalloon, kOwn | kGone, ANYWHERE, ANY_PICTURE},
	{91, kEvery, kPartTennisBall, kRiding, UP_TO(76), DOWN, ANY_PICTURE},
	{92, kEvery, kPartBaseball, 0, ACROSS, FROM(368), ANY_PICTURE},
	{93, kEvery, kPartCat, kPunched, ANYWHERE, ANY_PICTURE},
	{94, kEvery, kPartMouse, kEaten, ANYWHERE, ANY_PICTURE},
	{96, kSome, kPartCannonball, 0, ACROSS, FROM(369), ANY_PICTURE},
	{98, kEvery, kPartBalloon, kOwn | kGone, ANYWHERE, ANY_PICTURE},
	{99, kSome, kPartCannonball, 0, ANYWHERE, ANY_PICTURE},
	{99, kEvery, kPartCannonball, 0, ACROSS, UP_TO(-8), ANY_PICTURE},
	{100, kEvery, kPartFishbowl, 0, ANYWHERE, FROM(11)},
	{104, kSome, kPartCannonball, 0, ANYWHERE, ANY_PICTURE},
	{104, kEvery, kPartCannonball, kRiding, ANYWHERE, ANY_PICTURE},
	{108, kEvery, kPartFishbowl, 0, ANYWHERE, FROM(11)},
	{109, kEvery, kPartWindmill, 0, ANYWHERE, AT(3)},
	{110, kEvery, kPartMouse, 0, ACROSS, FROM(368), ANY_PICTURE},
	{111, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{111, kEvery, kPartFishbowl, kPunched, ANYWHERE, ANY_PICTURE},
	{114, kEvery, kPartTennisBall, kSucked, ANYWHERE, ANY_PICTURE},
	{116, kSome, kPartBasketball, 0, 422, 462, AT(88), ANY_PICTURE},
	{118, kEvery, kPartBasketball, kRiding, ANYWHERE, ANY_PICTURE},
	{121, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{122, kSome, kPartBowlingBall, 0, ACROSS, FROM(369), ANY_PICTURE},
	{124, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{125, kSome, kPartMouse, 0, 404, 420, FROM(314), ANY_PICTURE},
	{126, kEvery, kPartCannon, 0, ANYWHERE, AT(11)},
	{127, kEvery, kPartMouse, kSucked, ANYWHERE, ANY_PICTURE},
	{128, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{129, kEvery, kPartBalloon, 0, ACROSS, UP_TO(0), AT(0)},
	{130, kEvery, kPartCannon, 0, ANYWHERE, AT(11)},
	{131, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{132, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{133, kSome, kPartBasketball, 0, 470, 492, 212, 226, ANY_PICTURE},
	{134, kSome, kPartBowlingBall, 0, 454, 506, AT(296), ANY_PICTURE},
	{135, kEvery, kPartBaseball, kRiding, ANYWHERE, ANY_PICTURE},
	{139, kEvery, kPartFishbowl, 0, ANYWHERE, FROM(11)},
	{141, kEvery, kPartAlligator, kHome, ANYWHERE, ANY_PICTURE},
	{143, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{148, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{150, kEvery, kPartTeapot, 0, ANYWHERE, FROM(6)},
	{151, kSome, kPartBasketball, 0, 86, 186, 306, 316, ANY_PICTURE},
	{152, kSome, kPartBalloon, 0, 440, 492, 242, 288, ANY_PICTURE},
	{155, kEvery, kPartMouse, 0, 10, 140, 246, 320, ANY_PICTURE},
	{156, kEvery, kPartMelHouse, 0, ANYWHERE, FROM(6)},
	{157, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{158, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE},
	{159, kEvery, kPartRocket, 0, ACROSS, UP_TO(-48), ANY_PICTURE}
};

static bool fits(const Clause &clause, const Piece &piece) {
	if (((clause.flags & kGone) && !piece.gone) || ((clause.flags & kRiding) && !piece.riding))
		return false;

	if (((clause.flags & kHome) && !piece.home) || ((clause.flags & kEaten) && !piece.eaten)
		|| ((clause.flags & kSucked) && !piece.sucked) || ((clause.flags & kPunched) && !piece.punched))
		return false;

	return piece.x >= clause.left && piece.x <= clause.right && piece.y >= clause.top
		&& piece.y <= clause.bottom && piece.picture >= clause.firstPicture
		&& piece.picture <= clause.lastPicture;
}

/** Whether a machine that has to be left running a while has been. */
static const uint32 kSettledDown = 20;
static const uint32 kStaysWhole = 130;
static const uint32 kLongEnough = 307;

/** How many steps gears, monkeys and mice have to keep going for. */
static const int kKeepsGoing = 12;
static const int kMiceKeepGoing = 4;

/** And how long some of the later puzzles want things to go on. */
static const int kMelIsHome = 8;
static const int kStaysInside = 90;
static const int kBouncesOff = 4;
static const uint32 kMiceRunAbout = 120;

bool Simulation::lasts(bool holds, int steps) {
	_goalCount = holds ? _goalCount + 1 : 0;
	return _goalCount > steps;
}

bool Simulation::allInside(uint16 type, const Common::Rect &room) const {
	for (const Piece *piece = _loose; piece; piece = piece->next) {
		if (piece->type == type && !room.contains(piece->x, piece->y))
			return false;
	}

	return true;
}

int Simulation::wallLeft(int &whole) const {
	int left = 0;

	whole = 0;

	for (const Piece *piece = _fixed; piece; piece = piece->next) {
		if (piece->type != kPartBrickWall)
			continue;

		whole += MAX(piece->fullWidth, piece->fullHeight);

		if (!piece->gone && piece->width && piece->height)
			left += MAX(piece->width, piece->height);
	}

	return left;
}

bool Simulation::solved() {
	bool holds = true;
	bool listed = false;

	for (uint i = 0; i < ARRAYSIZE(kClauses) && holds; i++) {
		const Clause &clause = kClauses[i];
		uint count = 0, fitting = 0;

		if (clause.puzzle != _puzzle)
			continue;

		listed = true;

		for (const Piece *piece = first(kWhichBoth); piece; piece = after(piece, kWhichBoth)) {
			if (piece->type != clause.type || ((clause.flags & kOwn) && !piece->own))
				continue;

			count++;
			fitting += fits(clause, *piece) ? 1 : 0;
		}

		switch (clause.want) {
		case kEvery:
			holds = fitting == count;
			break;
		case kSome:
			holds = fitting > 0;
			break;
		case kNone:
			holds = fitting == 0;
			break;
		default:
			holds = fitting < 2;
			break;
		}
	}

	if (listed && !holds && _puzzle != 78)
		return false;

	return solvedSpecially(holds, listed);
}

/** What some puzzles ask for besides, or in place of, the above. */
bool Simulation::solvedSpecially(bool holds, bool listed) {
	uint count = 0;

	switch (_puzzle) {
	case 2:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			// Reaching the floor of a basket is enough, even in passing.
			if (piece->type == kPartBowlingBall && piece->y != 264)
				return false;
		}
		return true;

	case 6:
	case 58:
		for (const Piece *piece = _fixed; piece; piece = piece->next) {
			if (piece->type == kPartMouseCage && !piece->run) {
				_goalCount = 0;
				return false;
			}
		}
		return ++_goalCount > kMiceKeepGoing;

	case 10:
	case 32:
	case 36:
		for (const Piece *piece = first(kWhichBoth); piece; piece = after(piece, kWhichBoth)) {
			if (_puzzle == 36 && piece->type == kPartCat && piece->picture)
				_goalCount = 1; // it was not to be bothered

			if (piece->type == kPartPistol && piece->picture < 6)
				holds = false;

			if (_puzzle == 36 && ((piece->type == kPartFishbowl && piece->picture >= 11)
								  || (piece->type == kPartBullet && !piece->gone)))
				holds = false;
		}

		// Every one there is has to have been put to use.
		return holds && !_goalCount && (_puzzle == 36 || !_leftOver);

	case 11:
		for (const Piece *piece = _fixed; piece; piece = piece->next) {
			if (piece->type != kPartFan)
				continue;

			count++;

			if (!piece->run)
				return false;
		}
		return count == 3;

	case 13:
		for (const Piece *piece = _fixed; piece; piece = piece->next) {
			if (piece->type == kPartGear && piece->picture == piece->earlierPicture)
				return false;
		}
		return ++_goalCount > kKeepsGoing;

	case 19:
	case 48:
		for (const Piece *piece = _fixed; piece; piece = piece->next) {
			if (piece->type == kPartMonkey && (piece->picture < 1 || piece->picture > 4))
				return _goalCount != 0;
		}
		return ++_goalCount > kKeepsGoing;

	case 20:
		return _loose && _loose->x > 480 && _loose->y == 200;

	case 21:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (piece->type == kPartCat)
				return piece->y > 300;
		}
		return false;

	case 24:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (piece->type == kPartBalloon && (piece->picture || piece->x != piece->earlierX
												|| piece->y != piece->earlierY))
				return false;
		}
		return _steps >= kSettledDown;

	case 25:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (piece->type == kPartBalloon && piece->own && piece->startX > 300 && !piece->gone)
				return false;
		}
		return true;

	case 26:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (piece->type == kPartBowlingBall && piece->startY > 100 && piece->y - piece->startY == 64)
				return true;
		}
		return false;

	case 66:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (piece->type == kPartBaseball && piece->startX == 537 && piece->y >= 64)
				return true;
		}
		return false;

	case 68:
		for (const Piece *cage = _loose; cage; cage = cage->next) {
			if (cage->type != kPartBirdcage)
				continue;

			if (cage->y != 264)
				return false;

			for (const Piece *mouse = _loose; mouse; mouse = mouse->next) {
				if (mouse->type == kPartMouse && (mouse->x <= cage->x || mouse->x >= cage->x + 50))
					return false;
			}
		}
		return true;

	case 70:
		return _steps >= kLongEnough;

	case 76:
		return _steps >= kStaysWhole;

	case 78:
		// Each of the mice has to have had its run at some time.
		for (const Piece *piece = first(kWhichBoth); piece; piece = after(piece, kWhichBoth)) {
			if (piece->type == kPartMouseCage && piece->own) {
				if (count >= _hasRun.size())
					_hasRun.push_back(false);

				if (piece->run)
					_hasRun[count] = true;

				if (!_hasRun[count])
					holds = false;

				count++;
			} else if (piece->type == kPartCat && piece->x <= piece->startX) {
				holds = false;
			} else if (piece->type == kPartBirdcage && piece->y + 8 >= piece->startY) {
				holds = false;
			}
		}
		return holds;

	case 81:
		for (const Piece *ball = _loose; ball; ball = ball->next) {
			if (ball->type != kPartCannonball)
				continue;

			count++;

			if (ball->riding)
				continue;

			// Being at the bottom of the bucket will do as well.
			bool inside = false;

			for (const Piece *bucket = _loose; bucket; bucket = bucket->next) {
				const int middle = ball->middleX() - bucket->x;
				const int bottom = ball->y + ball->height - bucket->y;

				if (bucket->type == kPartBucket && middle > -5 && middle < bucket->width + 5
					&& bottom > 22 && bottom < bucket->height)
					inside = true;
			}

			if (!inside)
				return false;
		}
		return count > 0;

	case 84:
		for (const Piece *piece = _loose; piece; piece = piece->next)
			count += (piece->type == kPartCannonball) ? 1 : 0;
		return count == 2;

	case 88:
		// One of them getting home will do.
		for (const Piece *piece = _loose; piece; piece = piece->next)
			count += (piece->type == kPartMel && piece->home) ? 1 : 0;
		return lasts(count > 0, kMelIsHome);

	case 95:
	case 102:
	case 120:
	case 144:
	case 146:
	case 149:
	case 154:
	case 160:
		for (const Piece *piece = _loose; piece; piece = piece->next)
			count += (piece->type == kPartMel && !piece->home) ? 1 : 0;
		return lasts(!count, kMelIsHome);

	case 97:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (piece->type == kPartMouse && (piece->x == piece->earlierX || piece->y == piece->earlierY
											  || piece->y > 358))
				return false;
		}
		return _steps >= kMiceRunAbout;

	case 101: {
		int whole;
		const int left = wallLeft(whole);

		return !left || whole / left >= 3;
	}

	case 103:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (piece->type == kPartMouse && piece->x >= 30 && piece->x <= 102 && piece->y >= 216
				&& piece->y <= 290)
				count++;
		}
		return count >= 6;

	case 105:
		for (const Piece *piece = _fixed; piece; piece = piece->next) {
			if ((piece->type == kPartMouseCage && !piece->run)
				|| (piece->type == kPartFishbowl && piece->picture >= 11))
				count++;
		}
		return lasts(!count, kMiceKeepGoing);

	case 106:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (piece->type == kPartBucket && piece->y - 32 > piece->startY)
				return true;
		}
		return false;

	case 107:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (piece->type == kPartBirdcage && piece->y + 16 >= piece->startY)
				return false;
		}
		return true;

	case 112:
		return lasts(allInside(kPartEightBall, Common::Rect(6, 20, 83, 69)), kStaysInside);

	case 113:
		for (const Piece *piece = first(kWhichBoth); piece; piece = after(piece, kWhichBoth)) {
			if (piece->type == kPartBowlingBall && piece->metFixed && piece->hit && piece->hit->type == kPartMonkey)
				_goalCount = 1; // one of them has been set off by a ball
			else if (piece->type == kPartMonkey && piece->picture < 5)
				holds = false;
		}
		return holds && _goalCount;

	case 115:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (piece->type == kPartBaseball && (piece->x < -8 || piece->x > 560 || piece->y >= 358))
				return true;
		}
		return false;

	case 117:
		for (const Piece *piece = _fixed; piece; piece = piece->next) {
			if ((piece->type == kPartGear && piece->picture == piece->earlierPicture)
				|| (piece->type == kPartFlashlight && !piece->picture))
				count++;
		}

		_goalCount += count ? 0 : 1;
		return _goalCount > kKeepsGoing;

	case 119:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (piece->type == kPartBalloon && !piece->gone && piece->y > 176)
				return false;
		}
		return true;

	case 123:
		for (const Piece *piece = _fixed; piece; piece = piece->next) {
			if (piece->type == kPartMonkey && (piece->picture < 1 || piece->picture > 4))
				return _goalCount != 0;
		}
		return ++_goalCount > kKeepsGoing;

	case 136: {
		int whole;

		return !wallLeft(whole);
	}

	case 137:
		return lasts(allInside(kPartSuperBall, Common::Rect(6, 50, 193, 167)), kStaysInside);

	case 138: {
		const Piece *bumper = _fixed;

		while (bumper && bumper->type != kPartBumper)
			bumper = bumper->next;

		_hasRun.resize(2);

		if (!_steps)
			_hasRun[0] = _hasRun[1] = false;

		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (piece->type == kPartCannonball && piece->metFixed && piece->hit && piece->hit->type == kPartBumper)
				_hasRun[piece->hit == bumper ? 0 : 1] = true;
		}
		return lasts(_hasRun[0] && _hasRun[1], kBouncesOff);
	}

	case 140: {
		// A ball on every floor there is, all of them at once.
		static const int floors[] = {24, 120, 200, 232, 312};
		uint found = 0;

		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (!isBallType(piece->type) || piece->type == kPartSuperBall || piece->type == kPartEightBall)
				continue;

			for (uint i = 0; i < ARRAYSIZE(floors); i++)
				found |= (piece->y + piece->height == floors[i]) ? 1 << i : 0;
		}
		return found == 31;
	}

	case 142:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			const bool moved = piece->x != piece->earlierX || piece->y != piece->earlierY;

			if (piece->type == kPartBalloon && (piece->picture || (moved && piece->y > -24 && piece->y < 358)))
				return false;
		}
		return true;

	case 145:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (piece->type == kPartBalloon && !piece->picture
				&& ((piece->x > 0 && piece->x < 560) || piece->y > -44))
				return false;
		}
		return true;

	case 147:
		for (const Piece *piece = _fixed; piece; piece = piece->next) {
			if (piece->type == kPartWoodWall && piece->x >= 456 && !piece->gone && piece->width && piece->height)
				return false;
		}
		return true;

	case 153:
		for (const Piece *piece = _loose; piece; piece = piece->next) {
			if (piece->type == kPartBasketball && (piece->x < -32 || piece->x > 558 || piece->y < -32
												   || piece->y > 358))
				return true;
		}
		return false;

	default:
		return listed;
	}
}

} // End of namespace Tim
