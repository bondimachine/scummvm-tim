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

#ifndef TIM_SHAPES_H
#define TIM_SHAPES_H

#include "common/scummsys.h"

namespace Tim {

/** How a kind of part moves. */
struct Material {
	uint16 density;  ///< against that of the air
	uint16 mass;     ///< for one thing knocking into another
	uint16 bounce;   ///< how much speed it keeps, in 256ths
	uint16 friction; ///< how much it drags, in 256ths
};

const Material &materialOf(uint16 type);

/**
 * How wide the solid part of a loose thing is, for telling which side of an
 * edge it stands on. Only The Even More Incredible Machine makes a difference
 * between that and the width of its picture.
 */
int bodyWidth(uint16 type, int width);

/** The most corners any outline has. */
enum { kMaxCorners = 12 };

/**
 * The outline other things meet a part by, clockwise from its top left.
 *
 * @param points  filled in with the corners, in pixels from the corner of the part
 * @return how many there are, none for a part that is a box or is not solid
 */
uint outlineOf(uint16 type, int picture, bool turned, bool evenMore, byte points[kMaxCorners][2]);

/**
 * How big one of the pictures of a part is, where the game goes by a size of
 * its own rather than that of the artwork.
 */
bool pictureSize(uint16 type, int picture, int &width, int &height);

/** How far from the place of a part one of its pictures is drawn. */
void pictureOffset(uint16 type, int picture, int &x, int &y);

/**
 * Where a rope is tied to a part, from where its picture is drawn.
 *
 * @param slot  which end, for a see-saw
 * @return false if the part itself has to say
 */
bool ropePoint(uint16 type, int picture, bool turned, bool upsideDown, uint slot, int &x, int &y);

/** One of the pictures that a part is put together from. */
struct Picture {
	byte frame;
	int8 x, y;       ///< from where the part stands
};

/**
 * What a part made of several pictures shows in one layer of the board.
 *
 * A generator is a machine with its outlets and what is plugged into them, a
 * bowl has a fish in it, and scissors close over whatever is between them.
 */
struct PictureStack {
	byte type;
	byte appearance;
	byte layer;
	byte count;
	Picture pictures[4];
};

/** The board is drawn from this layer, at the back, to layer 0 in front. */
static const int kBackLayer = 5;
static const int kLinkLayer = 1; ///< where belts and ropes go
static const int kLightLayer = 3; ///< what the light of a glass is drawn over

/** Whether a type of part shows anything in a layer. */
bool drawnInLayer(uint16 type, int layer);

/** The stacks of a part's appearance, or nullptr if it is just one picture. */
const PictureStack *pictureStacks(uint16 type, int appearance, uint &count);

} // End of namespace Tim

#endif
