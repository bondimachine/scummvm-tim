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

#ifndef TIM_IMAGE_H
#define TIM_IMAGE_H

#include "common/array.h"
#include "common/path.h"
#include "common/scummsys.h"
#include "graphics/surface.h"

namespace Common {
class SeekableReadStream;
}

namespace Graphics {
class Palette;
}

namespace Tim {

/**
 * Decode one run length encoded "SCN" sub-image into an 8bpp surface.
 *
 * The surface must already have been created at the intended size; pixels the
 * stream leaves untouched keep whatever the surface was filled with, which is
 * how transparency is expressed.
 *
 * Ref: https://moddingwiki.shikadi.net/wiki/The_Incredible_Machine_Image_Format
 */
bool decodeScn(Graphics::Surface &surface, Common::SeekableReadStream &stream);

/**
 * A Dynamix ".BMP" file: a container holding any number of SCN encoded
 * sub-images that share a palette.
 *
 * The file is a sequence of tagged chunks:
 *   "BMP:" total size
 *   "INF:" size, then uint16 count, count widths, count heights
 *   "SCN:" size, then the encoded pixels of every sub-image back to back
 *   "OFF:" size, then one uint32 per sub-image, its offset into the SCN chunk
 *
 * Contraptions has its pictures in thousands of colours, and these come out
 * with 32 bits a pixel. Those of the parts are kept as the stretches that they
 * cover, and have an edge that what is behind shows through.
 *
 * The first game for Windows has sheets instead, which are plain bitmaps of
 * Windows with all the pictures next to each other. A table comes after them:
 *   uint16   0x4001
 *   uint16   number of pictures
 *   uint16   3000
 *   for each picture:
 *     uint32 0
 *     uint16 width and height, the high byte first
 *     uint16 x and y in the sheet
 *     uint32 not known
 */
class Bitmap {
public:
	Bitmap();
	~Bitmap();

	/**
	 * Decode every sub-image in the container.
	 *
	 * A sheet has its own palette, and is turned into the one given.
	 */
	bool load(Common::SeekableReadStream &stream, byte transparentColor, const Graphics::Palette *palette = nullptr);

	/**
	 * Have the pointers of a program for Windows by their number, and after them
	 * the tools that hover over a part, which are what was loaded here before.
	 */
	bool addPointers(const Common::Path &program, byte transparentColor, const Graphics::Palette &palette);

	uint frameCount() const { return _frames.size(); }

	/** The decoded sub-image, or nullptr if @p frame is out of range. */
	const Graphics::Surface *frame(uint frame) const;

private:
	void clear();

	/** Read the packed form some of the interface artwork is kept in. */
	bool loadPlain(Common::SeekableReadStream &stream);
	bool loadSheet(Common::SeekableReadStream &stream, byte transparentColor, const Graphics::Palette &palette);
	bool loadStretches(Common::SeekableReadStream &stream);
	bool loadBlocks(Common::SeekableReadStream &stream);
	bool loadBinChunk(Common::SeekableReadStream &stream, uint32 size,
					  const Common::Array<uint16> &widths,
					  const Common::Array<uint16> &heights, byte transparentColor);

	Common::Array<Graphics::Surface *> _frames;
};

/** Load a Dynamix ".SCR" file, which has one picture as big as the screen. */
bool loadScreen(Common::SeekableReadStream &stream, Graphics::Surface &surface);

/**
 * Load a Dynamix ".PAL" file.
 *
 * Two layouts exist. TIM1 and TIM2 use a "PAL:" chunk wrapping a "VGA:" chunk
 * of 6 bit RGB triplets; TIM3 uses a standard RIFF palette. The first game for
 * Windows has a bitmap that is there for its palette alone, and the colours come
 * out in the places that the first ones have in the other releases. @p transparentColor
 * is set to the index the game treats as transparent, or -1 if there is none.
 */
bool loadPalette(Common::SeekableReadStream &stream, Graphics::Palette &palette, int &transparentColor);

} // End of namespace Tim

#endif
