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
struct RopeRun;
class TimArchive;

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

	/** Whether the board is drawn small, as it is on the control panel. */
	void setShrunk(bool shrunk) { _shrunk = shrunk; }

	/**
	 * Draw the parts that show in some layers of the board, the back first.
	 *
	 * The surface is not cleared first, so the caller can put a background
	 * down before calling this.
	 */
	void drawParts(Graphics::Surface &dest, const Common::Array<Part> &parts, int from, int to);

	/** Draw one part, wherever it happens to be, or what a layer has of it. */
	void drawPart(Graphics::Surface &dest, const Part &part, int layer = -1);

	/**
	 * Draw the belts and ropes that join parts together, which have no
	 * artwork of their own but for the knots a rope is tied with.
	 *
	 * @param skip   one to leave out, being moved about
	 * @param ropes  where the ropes run, if not as the parts have it
	 */
	void drawLinks(Graphics::Surface &dest, const Common::Array<Part> &parts, const Graphics::Surface *knot,
				   int skip = -1, const Common::Array<RopeRun> *ropes = nullptr);

	/** Centre of a part's pulley in screen coordinates. */
	void beltAnchor(const Part &part, int &x, int &y);
	void ropeAnchor(const Part &part, int &x, int &y, uint slot = 0);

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
	/** Where something on the board shows, across or down. */
	int shownAt(int position) const;
	void blitShrunk(Graphics::Surface &dest, const Graphics::Surface &src, int x, int y,
					bool flipHoriz, bool flipVert) const;

	/** The top left of a part's pulley, likewise. */
	void beltCorner(const Part &part, int &x, int &y);
	void drawRope(Graphics::Surface &dest, const RopeRun &run, const Graphics::Surface *knot) const;
	void drawPicture(Graphics::Surface &dest, const Part &part, const Graphics::Surface &picture, int x, int y) const;
	void drawWall(Graphics::Surface &dest, const Part &part);

	TimArchive &_archive;
	byte _transparentColor;
	int _originX;
	int _originY;
	bool _shrunk;

	Common::HashMap<uint16, Bitmap *> _bitmaps;
};

} // End of namespace Tim

#endif
