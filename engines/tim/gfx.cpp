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

#include "tim/detection.h"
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

	if (!bitmap)
		return nullptr;

	const uint16 phases = animationPhases(part.type);

	// A part that goes round and round has its pictures in a set, and the one
	// it is resting on may be any of them: Mort stands on the second of his
	// two. So the cycle is counted from the start of the set it belongs to,
	// or it would run off the end of the artwork after one step.
	if (phases > 1) {
		const uint base = part.appearance - (part.appearance % phases);

		return bitmap->frame(base + (part.animation % phases));
	}

	// One that runs through its pictures once goes on from where it rests.
	const uint frame = MIN<uint>(part.appearance + part.animation,
								 bitmap->frameCount() ? bitmap->frameCount() - 1 : 0);

	return bitmap->frame(frame);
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
		// A few parts ask for an appearance their artwork does not hold,
		// because the number is a state rather than a frame. Showing the
		// first frame beats showing nothing.
		const Bitmap *bitmap = bitmapForPart(part.type);

		sprite = bitmap ? bitmap->frame(0) : nullptr;

		debugC(1, kDebugGraphics, "Renderer: part type %d has no appearance %d, using the first",
			   part.type, part.appearance);

		if (!sprite)
			return;
	}

	int drawX = part.x + _originX;
	int drawY = part.y + _originY;

	// A part in the middle of reaching out is drawn wider than it rests. The
	// end it reaches from stays where it is, so the extra hangs off the way
	// it is pointing: a fist goes out to the left of its button.
	if (oneShotFrames(part.type) > 1 && sprite->w > part.width1 && !part.flipHoriz())
		drawX -= sprite->w - part.width1;

	// A bellows shuts on to its nozzle, which stays where it is.
	if (part.type == kPartBellows && part.appearance) {
		if (!part.flipHoriz())
			drawX -= (part.appearance == 1) ? 8 : 11;

		drawY += (part.appearance == 1) ? 8 : 12;
	}

	// The light of a flashlight stands taller than the flashlight.
	if (part.type == kPartFlashlight && part.appearance) {
		if (part.flipHoriz())
			drawX += (int)part.width1 - sprite->w;

		drawY -= 10;
	}

	// A pistol going off kicks, and its smoke spreads ahead of it.
	if (part.type == kPartPistol && part.appearance && part.appearance < 6) {
		static const int kick[5][2] = {{-1, -5}, {-2, -3}, {-15, -6}, {-11, -3}, {-2, -12}};
		const int aside = kick[part.appearance - 1][0];

		drawX += part.flipHoriz() ? (int)part.width1 - sprite->w - aside : aside;
		drawY += kick[part.appearance - 1][1];
	}

	// A pair of scissors is longer and lower shut than it is open.
	if (part.type == kPartScissors && part.appearance == kScissorsShut) {
		if (part.flipHoriz())
			drawX -= 6;

		drawY += 4;
	}

	blit(dest, *sprite, drawX, drawY, part.flipHoriz(), part.flipVert());

	// Open scissors are two pieces of artwork: the pair of handles with one
	// blade on them, and the second blade on its own. Drawn by itself the
	// first is a pair of scissors with a leg missing.
	if (part.type == kPartScissors && part.appearance == kScissorsOpen) {
		const Bitmap *bitmap = bitmapForPart(part.type);
		const Graphics::Surface *blade = bitmap ? bitmap->frame(kScissorsSecondBlade) : nullptr;

		if (blade) {
			// Where the second blade sits on the pair, measured from the top
			// left of the artwork so that turning the scissors over carries
			// it along.
			int ox = kScissorsBladeX;

			if (part.flipHoriz())
				ox = sprite->w - kScissorsBladeX - blade->w;

			int oy = kScissorsBladeY;

			if (part.flipVert())
				oy = sprite->h - kScissorsBladeY - blade->h;

			blit(dest, *blade, part.x + _originX + ox, part.y + _originY + oy,
				 part.flipHoriz(), part.flipVert());
		}
	}
}

void Renderer::partSpan(const Part &part, int &w, int &h) {
	const Graphics::Surface *sprite = spriteForPart(part);

	w = sprite ? sprite->w : MAX<int>(part.width1, 1);
	h = sprite ? sprite->h : MAX<int>(part.height1, 1);
}

/**
 * Where on a part a belt or a rope is fastened.
 *
 * Turning a part about or over mirrors its picture, so the pulley on it and
 * the point a rope is tied to travel with the picture rather than staying
 * where they were drawn. The picture is mirrored within its own width and
 * height, so that is what the offset is measured against.
 */
void Renderer::beltAnchor(const Part &part, int &x, int &y) {
	int w, h;

	partSpan(part, w, h);

	int ox = part.beltCentreX();
	int oy = part.beltCentreY();

	if (part.flipHoriz())
		ox = w - 1 - ox;

	if (part.flipVert())
		oy = h - 1 - oy;

	x = part.x + _originX + ox;
	y = part.y + _originY + oy;
}

void Renderer::ropeAnchorOffset(const Part &part, int &ox, int &oy, uint slot) {
	// The ends of a see-saw go up and down with its plank.
	if (part.type == kPartTeeter) {
		static const byte ends[2][3][2] = {{{5, 27}, {4, 2}, {6, 3}}, {{73, 3}, {75, 2}, {74, 27}}};
		const uint side = MIN<uint>(teeterSide(part, part.appearance), kTeeterRightDown);

		ox = ends[slot & 1][side][0];
		oy = ends[slot & 1][side][1];
		return;
	}

	int w, h;

	const bool farSide = part.isPulley() && slot;

	partSpan(part, w, h);

	ox = farSide ? part.ropeAnchorX2 : part.ropeAnchorX;
	oy = farSide ? part.ropeAnchorY2 : part.ropeAnchorY;

	if (part.flipHoriz())
		ox = w - 1 - ox;

	if (part.flipVert())
		oy = h - 1 - oy;
}

void Renderer::ropeAnchor(const Part &part, int &x, int &y, uint slot) {
	int ox, oy;

	ropeAnchorOffset(part, ox, oy, slot);

	x = part.x + _originX + ox;
	y = part.y + _originY + oy;
}

void Renderer::drawLinks(Graphics::Surface &dest, const Common::Array<Part> &parts, byte color,
						 int skip) {
	for (uint i = 0; i < parts.size(); i++) {
		const Part &link = parts[i];

		if (!link.isLink() || link.linkA < 0 || link.linkB < 0)
			continue;

		// One being moved trails from the pointer instead.
		if ((int)i == skip)
			continue;

		if ((uint)link.linkA >= parts.size() || (uint)link.linkB >= parts.size()) {
			warning("Renderer: link %d joins parts %d and %d, which are out of range",
					i, link.linkA, link.linkB);
			continue;
		}

		const Part &from = parts[link.linkA];
		const Part &to = parts[link.linkB];

		if (!link.drivesLink()) {
			// A rope is drawn along its path, which runs over any pulleys
			// between the two things it is tied to.
			Common::Array<uint> path;

			followRope(parts, link, path);

			for (uint k = 0; k + 1 < path.size(); k++) {
				const Part &a = parts[path[k]];
				const Part &b = parts[path[k + 1]];

				int ax, ay, bx, by;

				ropeAnchor(a, ax, ay, k ? a.ropeSide(path[k + 1]) : link.ropeSlotA);
				ropeAnchor(b, bx, by, (k + 2 < path.size()) ? b.ropeSide(path[k]) : link.ropeSlotB);

				dest.drawLine(ax, ay, bx, by, color);
			}

			continue;
		}

		int x1, y1, x2, y2;

		beltAnchor(from, x1, y1);
		beltAnchor(to, x2, y2);

		const int r1 = MAX(from.beltRadius(), 1);
		const int r2 = MAX(to.beltRadius(), 1);

		// The two runs of the belt are the outer tangents of the pulleys,
		// which for wheels of a similar size are the centre line shifted out
		// by each radius in turn.
		const float dx = (float)(x2 - x1);
		const float dy = (float)(y2 - y1);
		const float length = sqrt(dx * dx + dy * dy);

		if (length < 1.0f)
			continue;

		const float px = -dy / length;
		const float py = dx / length;

		for (int side = -1; side <= 1; side += 2) {
			dest.drawThickLine((int)(x1 + px * r1 * side), (int)(y1 + py * r1 * side),
							   (int)(x2 + px * r2 * side), (int)(y2 + py * r2 * side),
							   kBeltWidth, kBeltWidth, color);
		}

		// Close the loop around each pulley.
		dest.drawEllipse(x1 - r1, y1 - r1, x1 + r1, y1 + r1, color, false);
		dest.drawEllipse(x2 - r2, y2 - r2, x2 + r2, y2 + r2, color, false);
	}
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
			if (part.isMovable())
				continue;
			break;

		case kDrawConveyors:
			if (part.type != kPartConveyor)
				continue;
			break;

		case kDrawMovable:
			if (!part.isMovable())
				continue;
			break;

		default:
			break;
		}

		// One in the middle of reaching out grows past the place it rests in,
		// so it is left for a second pass and drawn over everything else. A
		// fist that has punched through a wall belongs in front of it.
		if (oneShotFrames(part.type) > 1 && part.animation)
			continue;

		drawPart(dest, part);
	}

	for (uint i = 0; i < parts.size(); i++) {
		const Part &part = parts[i];

		if (part.isLink() || part.placement == kPlacementBin)
			continue;

		if (oneShotFrames(part.type) < 2 || !part.animation)
			continue;

		if (filter == kDrawConveyors || filter == kDrawMovable)
			continue;

		drawPart(dest, part);
	}
}

} // End of namespace Tim
