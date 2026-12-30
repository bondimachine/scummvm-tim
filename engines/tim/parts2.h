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

#ifndef TIM_PARTS2_H
#define TIM_PARTS2_H

#include "common/scummsys.h"
#include "common/util.h"

namespace Tim {

/** What a part of The Incredible Machine 2 is told by. */
enum {
	kTypeBalloon = 0x04,
	kTypeConveyor = 0x05,
	kTypeMouseCage = 0x06,
	kTypePulley = 0x07,
	kTypeCage = 0x0b,
	kTypeCat = 0x0c,
	kTypeBowl = 0x0f,
	kTypeDynamite = 0x13,
	kTypeBullet = 0x14,
	kTypeOutlet = 0x15,
	kTypeFlashlight = 0x19,
	kTypeBulb = 0x1d,
	kTypeFlyer = 0x21,
	kTypeLamp = 0x22,
	kTypeRocket = 0x24,
	kTypeScissors = 0x25,
	kTypeWindmill = 0x28,
	kTypeExplosion = 0x29,
	kTypeMouse = 0x2a,
	kTypeCannonball = 0x2b,
	kTypeCandle = 0x2d,
	kTypeLooseEnd = 0x31,
	kTypeCheese = 0x34,
	kTypeMel = 0x36,
	kTypeBlimp = 0x37,
	kTypeSuperBall = 0x3b,
	kTypeTeapot = 0x3e,
	kTypeCurtain = 0x43,
	kTypeBigRocket = 0x46,
	kTypeMatchEnd = 0x48,
	kTypeBomb = 0x4a,
	kTypeMatch = 0x4b,
	kTypeCable = 0x4c,
	kTypeSnips = 0x4d,
	kTypeFlint = 0x4e,
	kTypeAirship = 0x4f,
	kTypeFirework = 0x50,
	kTypeAnimal = 0x6d,
	kTypeTorch = 0x8a,
	kTypeRope = 0x0a
};

/** How long something is in front of a flame before it catches. */
static const int kSinged = 0x14;

/** How wide the inside of a pipe is. */
static const int kPipeWidth = 0x25;

/** Below here nobody sees what is left of something. */
static const int kOutOfSight = 400;

static const uint16 kSoundSwitch = 0xbcd;
static const uint16 kSoundSeeSaw = 0xc43;

/** Whether a place is between two others, whichever of them comes first. */
inline bool within(int value, int a, int b) {
	return value >= MIN(a, b) && value <= MAX(a, b);
}

} // End of namespace Tim

#endif
