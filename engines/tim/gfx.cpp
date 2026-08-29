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

#include "common/debug.h"
#include "common/stream.h"
#include "common/textconsole.h"
#include "graphics/surface.h"

#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/level.h"
#include "tim/resource.h"

namespace Tim {

/** Walls are built out of 16x16 tiles and are one tile thick. */
static const int kWallTileSize = 16;

Renderer::Renderer(TimArchive &archive, byte transparentColor) :
		_archive(archive), _transparentColor(transparentColor), _originX(8), _originY(8) {
}

Renderer::~Renderer() {
	for (Common::HashMap<uint16, Bitmap *>::iterator it = _bitmaps.begin(); it != _bitmaps.end(); ++it)
		delete it->_value;
}

void Renderer::setOrigin(int x, int y) {
	_originX = x;
	_originY = y;
}

const Bitmap *Renderer::bitmapForPart(uint16 type) {
	Common::HashMap<uint16, Bitmap *>::iterator it = _bitmaps.find(type);

	if (it != _bitmaps.end())
		return it->_value;

	// Cache the failure as well, so a missing file is only reported once.
	Bitmap *bitmap = nullptr;
	const Common::String name = Common::String::format("PART%d.BMP", type);
	Common::SeekableReadStream *stream = _archive.createReadStreamForMember(Common::Path(name));

	if (!stream) {
		warning("Renderer: no artwork file %s for part type %d", name.c_str(), type);
	} else {
		bitmap = new Bitmap();

		if (!bitmap->load(*stream, _transparentColor)) {
			warning("Renderer: could not decode %s", name.c_str());
			delete bitmap;
			bitmap = nullptr;
		}

		delete stream;
	}

	_bitmaps[type] = bitmap;

	return bitmap;
}

const Graphics::Surface *Renderer::spriteForPart(const Part &part) {
	const Bitmap *bitmap = bitmapForPart(part.type);

	return bitmap ? bitmap->frame(part.appearance) : nullptr;
}

void Renderer::blit(Graphics::Surface &dest, const Graphics::Surface &src, int x, int y,
					bool flipHoriz, bool flipVert) const {
	for (int srcY = 0; srcY < src.h; srcY++) {
		const int destY = y + (flipVert ? src.h - 1 - srcY : srcY);

		if (destY < 0 || destY >= dest.h)
			continue;

		const byte *srcLine = (const byte *)src.getBasePtr(0, srcY);
		byte *destLine = (byte *)dest.getBasePtr(0, destY);

		for (int srcX = 0; srcX < src.w; srcX++) {
			const int destX = x + (flipHoriz ? src.w - 1 - srcX : srcX);

			if (destX < 0 || destX >= dest.w)
				continue;

			if (srcLine[srcX] != _transparentColor)
				destLine[destX] = srcLine[srcX];
		}
	}
}

void Renderer::drawWall(Graphics::Surface &dest, const Part &part) {
	const Bitmap *bitmap = bitmapForPart(part.type);

	if (!bitmap)
		return;

	// A wall is a run of tiles: one end cap, a body of alternating tiles, and
	// a second end cap. Horizontal and vertical walls use separate tile sets.
	int length, stepX, stepY, firstFrame, phase;

	if (part.height1 == kWallTileSize) {
		length = part.width1 / kWallTileSize;
		stepX = kWallTileSize;
		stepY = 0;
		firstFrame = 0;
		phase = ((part.x + 8) >> 4) + 1;
	} else if (part.width1 == kWallTileSize) {
		length = part.height1 / kWallTileSize;
		stepX = 0;
		stepY = kWallTileSize;
		firstFrame = 4;
		phase = ((part.y + 8) >> 4) + 1;
	} else {
		warning("Renderer: wall of part type %d is %dx%d, neither run is one tile thick",
				part.type, part.width1, part.height1);
		return;
	}

	if (length < 1)
		return;

	int x = part.x + _originX;
	int y = part.y + _originY;

	if (const Graphics::Surface *tile = bitmap->frame(firstFrame))
		blit(dest, *tile, x, y);

	// The body alternates between two tiles, keyed off the wall's position on
	// the grid so that neighbouring walls line up.
	for (int i = 0; i < length - 2; i++) {
		x += stepX;
		y += stepY;

		const uint frame = firstFrame + 1 + ((i + phase) & 1);

		if (const Graphics::Surface *tile = bitmap->frame(frame))
			blit(dest, *tile, x, y);
	}

	if (length > 1) {
		x += stepX;
		y += stepY;

		if (const Graphics::Surface *tile = bitmap->frame(firstFrame + 3))
			blit(dest, *tile, x, y);
	}
}

void Renderer::drawPart(Graphics::Surface &dest, const Part &part) {
	if (part.isWall()) {
		drawWall(dest, part);
		return;
	}

	const Graphics::Surface *sprite = spriteForPart(part);

	if (!sprite) {
		warning("Renderer: part type %d has no appearance %d", part.type, part.appearance);
		return;
	}

	blit(dest, *sprite, part.x + _originX, part.y + _originY, part.flipHoriz(), part.flipVert());
}

void Renderer::drawParts(Graphics::Surface &dest, const Common::Array<Part> &parts, DrawFilter filter) {
	for (uint i = 0; i < parts.size(); i++) {
		const Part &part = parts[i];

		// Belts, ropes and cables are drawn from the positions of the parts
		// they join rather than from artwork of their own, which is not
		// handled yet.
		if (part.isLink())
			continue;

		switch (filter) {
		case kDrawScenery:
			if (part.isBall())
				continue;
			break;

		case kDrawConveyors:
			if (part.type != kPartConveyor)
				continue;
			break;

		case kDrawBalls:
			if (!part.isBall())
				continue;
			break;

		default:
			break;
		}

		drawPart(dest, part);
	}
}

} // End of namespace Tim
