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

namespace Tim {

int16 wrap(int angle) {
	return (int16)(angle & 0xffff);
}

int cosine(int angle) {
	return (int)floor(16384.0 * cos(((angle >> 4) & 0xfff) * M_PI / 2048.0) + 1e-6);
}

int sine(int angle) {
	return cosine(angle - 0x4000);
}

/** The angle of a slope given in 1/512, in 1/4096 of a turn. */
static int slopeAngle(int slope) {
	return (int)floor(atan(slope / 512.0) * 2048.0 / M_PI + 1e-6);
}

/** The angle of a line, going anticlockwise from straight down the screen. */
int angleOf(int dx, int dy) {
	const int wide = ABS(dx);
	const int high = ABS(dy);
	int around;

	// Down to the 1/512 of the slope, and always rounded down, as speeds are
	// turned by it and the rounding shows.
	if (!wide && !high)
		around = 0x400;
	else if (wide == high)
		around = 0x200;
	else if (wide < high)
		around = 0x400 - slopeAngle(wide * 512 / high);
	else
		around = slopeAngle(high * 512 / wide);

	if (dx < 0)
		around = 0x800 - around;

	if (dy < 0)
		around = 0x1000 - around;

	return wrap((around - 0x400) * 16);
}

static bool between(int a, int b, int value) {
	return value >= MIN(a, b) && value <= MAX(a, b);
}

/** What the sums are cut down to, in the first games and in the later ones. */
static int64 narrow(int64 value, bool wide) {
	return wide ? (int32)value : (int16)value;
}

bool alongLine(int a, int b, int value) {
	return (uint16)(value - MIN(a, b)) <= (uint16)ABS(a - b);
}

/** Where two lines cross, if they do. */
bool cross(const Line &a, const Line &b, int &x, int &y, bool wide) {
	const int64 ay = a.y1 - a.y2, ax = a.x1 - a.x2;
	const int64 by = b.y2 - b.y1, bx = b.x2 - b.x1;
	const int64 ac = narrow(a.x2 * ay - a.y2 * ax, wide);
	const int64 bc = narrow(b.x1 * by - b.y1 * bx, wide);
	const int64 steepness = narrow(by * ax - ay * bx, wide);

	if (steepness) {
		const int64 across = bc * ax - ac * bx;
		const int64 down = bc * ay - ac * by;

		x = (int)((wide ? (int32)across : across) / steepness);
		y = (int)((wide ? (int32)down : down) / steepness);
	} else if (a.x1 * by + a.y1 * bx) {
		x = y = 0;
	} else {
		x = a.x2;
		y = a.y2;
	}

	if (wide)
		return alongLine(a.x1, a.x2, x) && alongLine(b.x1, b.x2, x) && alongLine(a.y1, a.y2, y) && alongLine(b.y1, b.y2, y);

	return between(a.x1, a.x2, x) && between(b.x1, b.x2, x)
		&& between(a.y1, a.y2, y) && between(b.y1, b.y2, y);
}

/** Draw a line out by a pixel, so that it takes in the corner it ends on. */
void lengthen(Line &line) {
	line.x2 += (line.x2 > line.x1) - (line.x2 < line.x1);
	line.y2 += (line.y2 > line.y1) - (line.y2 < line.y1);
}

} // End of namespace Tim
