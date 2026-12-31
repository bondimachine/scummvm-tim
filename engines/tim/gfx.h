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
#include "common/hash-str.h"
#include "common/scummsys.h"
#include "common/str.h"

namespace Graphics {
class Palette;
struct Surface;
}

namespace Tim {

class Animation;
class Bitmap;
class Level;
struct Part;
struct LightRun;
struct RopeRun;
class TimArchive;

/**
 * Draws parts onto a surface, which has 8 bits a pixel but for Contraptions,
 * whose pictures are in true colour.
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

	/** The colours that what is not a picture goes by, where the surface has more than those. */
	void setPalette(const Graphics::Palette *palette) { _palette = palette; }

	/** Whether the parts have the pictures of Contraptions, which are not quite as large. */
	bool isDrawnAnew() const;

	/** What one of the colours of the palette is on a surface. */
	uint32 color(const Graphics::Surface &dest, byte index) const;

	/** Whether the board is drawn small, as it is on the control panel. */
	void setShrunk(bool shrunk) { _shrunk = shrunk; }

	/**
	 * Draw the parts that show in some layers of the board, the back first.
	 *
	 * The surface is not cleared first, so the caller can put a background
	 * down before calling this.
	 */
	void drawParts(Graphics::Surface &dest, const Common::Array<Part> &parts, int from, int to);

	/**
	 * Draw all the parts on a board of The Incredible Machine 2, with the
	 * belts and ropes between them, and the light that shines while it runs.
	 */
	void drawAnimatedParts(Graphics::Surface &dest, const Common::Array<Part> &parts,
						   const Common::Array<LightRun> *lights = nullptr);

	/** Draw one part, wherever it happens to be, or what a layer has of it. */
	void drawPart(Graphics::Surface &dest, const Part &part, int layer = -1);

	/**
	 * Draw the belts and ropes that join parts together, which have no
	 * artwork of their own but for the knots a rope is tied with.
	 *
	 * @param ropes  where the ropes run, if not as the parts have it
	 */
	void drawLinks(Graphics::Surface &dest, const Common::Array<Part> &parts, const Graphics::Surface *knot,
				   const Common::Array<RopeRun> *ropes = nullptr);

	/** Centre of a part's pulley in screen coordinates. */
	void beltAnchor(const Part &part, int &x, int &y);
	void ropeAnchor(const Part &part, int &x, int &y, uint slot = 0);

	/** Copy @p src onto @p dest at (x, y), skipping transparent pixels. */
	void blit(Graphics::Surface &dest, const Graphics::Surface &src, int x, int y,
			  bool flipHoriz = false, bool flipVert = false) const;

	/** The decoded artwork for a part type, or nullptr if it has none. */
	const Bitmap *bitmapForPart(uint16 type);

	/** What a part of The Incredible Machine 2 is drawn from, or nullptr. */
	const Animation *animationForPart(uint16 type);

	/** The sprite a part shows, or nullptr if it has no artwork. */
	const Graphics::Surface *spriteForPart(const Part &part);

	/** What Contraptions calls a file, if it has one like it. */
	Common::String fileNamed(const Common::String &name) const;

	/** One of the pictures in a file, or nullptr. */
	const Graphics::Surface *picture(const Common::String &fileName, uint frame);

	/** Draw a frame of an animation, with its top left at a place. */
	void drawAnimation(Graphics::Surface &dest, const Animation &animation, uint frame, int x, int y);

	int originX() const { return _originX; }
	int originY() const { return _originY; }

private:
	/** Where something on the board shows, across or down. */
	int shownAt(int position) const;
	void blitBlended(Graphics::Surface &dest, const Graphics::Surface &src, int x, int y,
					 bool flipHoriz, bool flipVert) const;
	void blitShrunk(Graphics::Surface &dest, const Graphics::Surface &src, int x, int y,
					bool flipHoriz, bool flipVert) const;

	/** The top left of a part's pulley, likewise. */
	void beltCorner(const Part &part, int &x, int &y);
	/** Draw a stretch of belt or rope, which is thicker in the later game. */
	void drawStretch(Graphics::Surface &dest, int x1, int y1, int x2, int y2, const byte *colors) const;

	/** Draw a belt around two wheels, each with its middle and its radius. */
	void drawThickBelt(Graphics::Surface &dest, const Part &from, const Part &to) const;
	void drawRope(Graphics::Surface &dest, const RopeRun &run, const Graphics::Surface *knot) const;
	void drawPicture(Graphics::Surface &dest, const Part &part, const Graphics::Surface &picture, int x, int y) const;
	void drawWall(Graphics::Surface &dest, const Part &part);

	const Bitmap *bitmapNamed(const Common::String &name);

	/** What a file of a part is called, which Contraptions has other endings for. */
	Common::String partFile(uint16 type, bool animation) const;

	/**
	 * Draw a frame of an animation, turned about within some size.
	 *
	 * @param only  the one of the things it has to draw, or -1 for them all
	 */
	void drawFrame(Graphics::Surface &dest, const Animation &animation, uint index, int x, int y,
				   int width, int height, bool flipHoriz, bool flipVert, int only = -1);
	void drawAnimatedPart(Graphics::Surface &dest, const Part &part, int only = -1);
	void drawBoxSide(Graphics::Surface &dest, const Part &part, bool near);
	void drawTiles(Graphics::Surface &dest, const Part &part, const Animation &animation);

	/** Draw what shows where a wall comes up against others. */
	void drawJoints(Graphics::Surface &dest, const Common::Array<Part> &parts, const Part &part);

	TimArchive &_archive;
	byte _transparentColor;
	const Graphics::Palette *_palette;
	int _originX;
	int _originY;
	bool _shrunk;

	/** Whether it is showing The Incredible Machine 2. */
	bool _animated;

	Common::HashMap<uint16, Bitmap *> _bitmaps;
	Common::HashMap<uint16, Animation *> _animations;
	Common::HashMap<Common::String, Bitmap *> _namedBitmaps;
};

} // End of namespace Tim

#endif
