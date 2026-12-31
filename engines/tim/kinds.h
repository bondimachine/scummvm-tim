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

#ifndef TIM_KINDS_H
#define TIM_KINDS_H

#include "common/array.h"
#include "common/scummsys.h"

namespace Common {
class SeekableReadStream;
}

namespace Tim {

class Level;
class TimArchive;

/** How many kinds of part there are at most: those of Contraptions. */
static const uint kKindCount = 281;

/** And how many the games before that have. The rest is all scenery. */
static const uint kLaterKindCount = 149;

/** A corner of an outline, and which way the side that starts there faces. */
struct Corner {
	int32 x;
	int32 y;
	int16 angle;

	Corner() : x(0), y(0), angle(0) {}
};

/** One of the outlines of a part, clockwise. */
struct Shape {
	int16 width;
	int16 height;
	Common::Array<Corner> corners;

	Shape() : width(0), height(0) {}
};

/** What the parts of a kind have in common, in The Incredible Machine 2. */
struct Kind {
	uint16 density;  ///< against that of the air
	int16 mass;
	int16 bounce;    ///< in 256ths
	int16 friction;  ///< in 256ths
	int16 width;
	int16 height;

	/** The sizes that one that can be stretched may have. */
	int16 leastWidth;
	int16 leastHeight;
	int16 mostWidth;
	int16 mostHeight;

	/** The size others take it to have, if not that of its picture. */
	int16 solidWidth;
	int16 solidHeight;

	uint16 flags1;
	uint16 flags2;
	uint16 flags3;

	/** How it falls on the board there is, and how fast it may go. */
	int16 pull;
	int16 top;

	/** Its outlines, and then those turned about, upside down, and both. */
	Common::Array<Shape> shapes;
	uint shapesEachWay;

	/** The demo of the last one does not have them all. */
	bool isThere;

	Kind();
	bool load(Common::SeekableReadStream &stream, bool wide);

private:
	void addMirrored(uint16 type, bool horiz, bool vert);
};

/** All the kinds there are, read from the game's own files. */
class Kinds {
public:
	Kinds() : _wide(false), _count(kLaterKindCount) {}

	/**
	 * @param wide  whether the game is one of 32 bits. The third is, and has it
	 *              that no corner of an outline is above or to the left of its
	 *              part. The few that are end up far off the other way, and
	 *              what goes by a glove or scissors runs into the side that is
	 *              drawn out to there.
	 */
	bool load(TimArchive &archive, bool wide);

	/** Or have those of the first games, which are in the games themselves. */
	void loadFirst();

	/** Whether sums are done in 32 bits rather than cut down to 16. */
	bool wide() const { return _wide; }

	void setGravity(int gravity, int airPressure);

	/** How something as dense as that falls, or rises. */
	static int pullFor(int density, int gravity, int airPressure);

	const Kind &operator[](uint16 type) const { return _kinds[type < _count ? type : 0]; }

	uint count() const { return _count; }

private:
	bool loadScenery(TimArchive &archive, uint16 type);

	Kind _kinds[kKindCount];
	uint _count;
	bool _wide;
};

} // End of namespace Tim

#endif
