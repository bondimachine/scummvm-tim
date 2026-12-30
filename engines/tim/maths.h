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

#ifndef TIM_MATHS_H
#define TIM_MATHS_H

#include "common/scummsys.h"

namespace Tim {

/** Places and speeds are kept in this many parts of a pixel. */
static const int kFraction = 512;
static const int kFractionBits = 9;

struct Line {
	int x1, y1, x2, y2;
};

/** Angles are 16 bits, a full turn of them, and go round. */
int16 wrap(int angle);

/** To 14 bits. */
int cosine(int angle);
int sine(int angle);

/** The angle of a line, going anticlockwise from straight down the screen. */
int angleOf(int dx, int dy);

/** Where two lines cross, if they do. */
bool cross(const Line &a, const Line &b, int &x, int &y, bool wide = false);

/** Whether something is between two places, as far as 16 bits of it tell. */
bool alongLine(int a, int b, int value);

/** Draw a line out by a pixel, so that it takes in the corner it ends on. */
void lengthen(Line &line);

} // End of namespace Tim

#endif
