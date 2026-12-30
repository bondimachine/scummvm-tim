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

#ifndef TIM_GFX_H
#define TIM_GFX_H

#include "common/array.h"
#include "common/hashmap.h"
#include "common/scummsys.h"

namespace Graphics {
struct Surface;
}

namespace Tim {

class Bitmap;
class Level;
struct Part;
class TimArchive;

/** Which of the parts on the board a drawing pass should touch. */
enum DrawFilter {
	kDrawEverything = 0,
	kDrawScenery,   ///< everything that stays put, so all a ball can hit
	kDrawConveyors, ///< conveyor belts alone, for building the transport mask
	kDrawMovable    ///< the parts the simulation moves, at their resting places
};

/** How wide a drawn belt is. */
static const int kBeltWidth = 2;

/**
 * Draws parts onto an 8bpp surface.
 *
 * Part artwork lives in one "PARTnn.BMP" container per part type, so the
 * containers are decoded on first use and kept for the lifetime of the
 * renderer.
 */
class Renderer {
public:
	Renderer(TimArchive &archive, byte transparentColor);
	~Renderer();

	/** Where the playfield starts on screen. Set from the level being shown. */
	void setOrigin(int x, int y);

	/**
	 * Draw the parts that @p filter selects.
	 *
	 * The surface is not cleared first, so the caller can put a background
	 * down before calling this.
	 */
	void drawParts(Graphics::Surface &dest, const Common::Array<Part> &parts,
				   DrawFilter filter = kDrawEverything);

	/** Draw one part, wherever it happens to be. */
	void drawPart(Graphics::Surface &dest, const Part &part);

	/**
	 * Draw the belts that join parts together.
	 *
	 * A belt has no artwork of its own; it is drawn as a loop around the
	 * pulleys of the two parts it joins.
	 */
	void drawLinks(Graphics::Surface &dest, const Common::Array<Part> &parts, byte color,
				   int skip = -1);

	/** Centre of a part's pulley in screen coordinates. */
	void partSpan(const Part &part, int &w, int &h);
	void beltAnchor(const Part &part, int &x, int &y);
	void ropeAnchor(const Part &part, int &x, int &y, uint slot = 0);
	void ropeAnchorOffset(const Part &part, int &ox, int &oy, uint slot = 0);

	/** Copy @p src onto @p dest at (x, y), skipping transparent pixels. */
	void blit(Graphics::Surface &dest, const Graphics::Surface &src, int x, int y,
			  bool flipHoriz = false, bool flipVert = false) const;

	/** The decoded artwork for a part type, or nullptr if it has none. */
	const Bitmap *bitmapForPart(uint16 type);

	/** The sprite a part shows, or nullptr if it has no artwork. */
	const Graphics::Surface *spriteForPart(const Part &part);

	int originX() const { return _originX; }
	int originY() const { return _originY; }

private:
	void drawWall(Graphics::Surface &dest, const Part &part);

	TimArchive &_archive;
	byte _transparentColor;
	int _originX;
	int _originY;

	Common::HashMap<uint16, Bitmap *> _bitmaps;
};

} // End of namespace Tim

#endif
