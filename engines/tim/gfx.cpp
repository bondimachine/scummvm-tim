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
#include "graphics/palette.h"
#include "graphics/surface.h"

#include "tim/anm.h"
#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/level.h"
#include "tim/resource.h"
#include "tim/shapes.h"
#include "tim/sim.h"

namespace Tim {

/** Walls are built out of 16x16 tiles and are one tile thick. */
static const int kWallTileSize = 16;

/** Belts and ropes are lines, in these colours of the game's. */
static const byte kBeltColor = 0;
static const byte kRopeColor = 6;

/** In the later game they are three wide, in these. */
static const byte kThickBeltColors[] = {7, 8, 0};
static const byte kThickRopeColors[] = {6, 14, 13};
static const byte kThickCableColors[] = {8, 7, 0};

/** From a knot's top left to the point the rope is tied to. */
static const int kKnotX = 5;
static const int kKnotY = 2;
static const int kBigKnotX = 8;
static const int kBigKnotY = 7;

/** Rope is drawn straight if it has no more than this to spare. */
static const int kTightRope = 4;
static const int kRopePieces = 16;

/** How wide the control panel makes the board, and what it takes that to be. */
static const int kShrunkWidth = 256;
static const int kShrunkFrom = 560;

Renderer::Renderer(TimArchive &archive, byte transparentColor) :
		_archive(archive), _transparentColor(transparentColor), _palette(nullptr), _originX(8), _originY(8), _shrunk(false), _animated(false) {
}

Renderer::~Renderer() {
	for (Common::HashMap<uint16, Bitmap *>::iterator it = _bitmaps.begin(); it != _bitmaps.end(); ++it)
		delete it->_value;

	for (Common::HashMap<uint16, Animation *>::iterator it = _animations.begin(); it != _animations.end(); ++it)
		delete it->_value;

	for (Common::HashMap<Common::String, Bitmap *>::iterator it = _namedBitmaps.begin(); it != _namedBitmaps.end(); ++it)
		delete it->_value;
}

void Renderer::setOrigin(int x, int y) {
	_originX = x;
	_originY = y;
}

uint32 Renderer::color(const Graphics::Surface &dest, byte index) const {
	if (dest.format.bytesPerPixel == 1 || !_palette)
		return index;

	byte r = 0, g = 0, b = 0;

	if (index < _palette->size())
		_palette->get(index, r, g, b);

	return dest.format.RGBToColor(r, g, b);
}

Common::String Renderer::partFile(uint16 type, bool animation) const {
	const Common::String name = Common::String::format("PART%d.%s", type, animation ? "TBA" : "TBB");

	if (_archive.hasFile(Common::Path(name)))
		return name;

	return Common::String::format("PART%d.%s", type, animation ? "ANM" : "BMP");
}

bool Renderer::isDrawnAnew() const {
	return partFile(kPartBowlingBall, true).hasSuffix(".TBA");
}

const Bitmap *Renderer::bitmapForPart(uint16 type) {
	Common::HashMap<uint16, Bitmap *>::iterator it = _bitmaps.find(type);

	if (it != _bitmaps.end())
		return it->_value;

	// Cache the failure as well, so a missing file is only reported once.
	Bitmap *bitmap = nullptr;
	const Common::String name = partFile(type, false);
	Common::SeekableReadStream *stream = _archive.createReadStreamForMember(Common::Path(name));

	if (!stream) {
		warning("Renderer: no artwork file %s for part type %d", name.c_str(), type);
	} else {
		bitmap = new Bitmap();

		if (!bitmap->load(*stream, _transparentColor, _palette)) {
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

	const uint count = bitmap->frameCount();

	return bitmap->frame(MIN<uint>(part.appearance, count ? count - 1 : 0));
}

int Renderer::shownAt(int position) const {
	if (!_shrunk)
		return position;

	// The parts are half their size there, which is a bit more than this.
	return (position * ((kShrunkWidth << 10) / (kShrunkFrom - MIN(_originX, _originY)))) >> 10;
}

/** Which of the pixels of a picture is one of those it has when it is smaller. */
static int pixelFrom(int position, int size, int smaller, bool flipped) {
	const int step = smaller > 1 ? ((size - 1) << 16) / (smaller - 1) : 0;
	const int from = (position * step) >> 16;

	return flipped ? size - 1 - from : from;
}

void Renderer::blitShrunk(Graphics::Surface &dest, const Graphics::Surface &src, int x, int y,
						  bool flipHoriz, bool flipVert) const {
	const int width = src.w / 2;
	const int height = src.h / 2;

	x = shownAt(x);
	y = shownAt(y);

	for (int row = 0; row < height; row++) {
		for (int column = 0; column < width; column++) {
			if (x + column < 0 || x + column >= dest.w || y + row < 0 || y + row >= dest.h)
				continue;

			const int fromX = pixelFrom(column, src.w, width, flipHoriz);
			const int fromY = pixelFrom(row, src.h, height, flipVert);
			const byte color = *(const byte *)src.getBasePtr(fromX, fromY);

			if (color != _transparentColor)
				*(byte *)dest.getBasePtr(x + column, y + row) = color;
		}
	}
}

void Renderer::blitBlended(Graphics::Surface &dest, const Graphics::Surface &src, int x, int y,
						   bool flipHoriz, bool flipVert) const {
	const int fromX = MAX(0, -x), toX = MIN<int>(src.w, dest.w - x);
	const int fromY = MAX(0, -y), toY = MIN<int>(src.h, dest.h - y);

	for (int row = fromY; row < toY; row++) {
		const uint32 *const srcLine = (const uint32 *)src.getBasePtr(0, flipVert ? src.h - 1 - row : row);
		uint32 *const destLine = (uint32 *)dest.getBasePtr(0, y + row);

		for (int column = fromX; column < toX; column++) {
			byte a, r, g, b;

			src.format.colorToARGB(srcLine[flipHoriz ? src.w - 1 - column : column], a, r, g, b);

			if (!a)
				continue;

			uint32 &pixel = destLine[x + column];

			if (a != 0xff) {
				byte behindR, behindG, behindB;

				dest.format.colorToRGB(pixel, behindR, behindG, behindB);
				r = (r * a + behindR * (0xff - a)) / 0xff;
				g = (g * a + behindG * (0xff - a)) / 0xff;
				b = (b * a + behindB * (0xff - a)) / 0xff;
			}

			pixel = dest.format.RGBToColor(r, g, b);
		}
	}
}

void Renderer::blit(Graphics::Surface &dest, const Graphics::Surface &src, int x, int y,
					bool flipHoriz, bool flipVert) const {
	if (src.format.bytesPerPixel == 4 && dest.format.bytesPerPixel == 4) {
		blitBlended(dest, src, x, y, flipHoriz, flipVert);
		return;
	}

	if (_shrunk) {
		blitShrunk(dest, src, x, y, flipHoriz, flipVert);
		return;
	}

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
	// A few of the puzzles have walls that are shorter than nothing, and those
	// do not show.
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

void Renderer::drawPicture(Graphics::Surface &dest, const Part &part, const Graphics::Surface &picture,
						   int x, int y) const {
	// Turning a part about mirrors where its pictures go, and not only them.
	if (part.flipHoriz())
		x = part.width1 - x - picture.w;

	if (part.flipVert())
		y = part.height1 - y - picture.h;

	blit(dest, picture, part.x + _originX + x, part.y + _originY + y, part.flipHoriz(), part.flipVert());
}

void Renderer::drawPart(Graphics::Surface &dest, const Part &part, int layer) {
	if (layer >= 0 && !drawnInLayer(part.type, layer))
		return;

	// What is left of a rope that was cut is only there to hold its end.
	if (part.type == kPartLooseEnd)
		return;

	if (part.isWall()) {
		drawWall(dest, part);
		return;
	}

	const Bitmap *bitmap = bitmapForPart(part.type);

	if (!bitmap)
		return;

	uint count = 0;
	const PictureStack *stacks = (part.flags2 & kPartStacked)
		? pictureStacks(part.type, part.appearance, count) : nullptr;

	if (stacks) {
		for (uint i = 0; i < count; i++) {
			if (layer >= 0 && stacks[i].layer != layer)
				continue;

			for (uint k = 0; k < stacks[i].count; k++) {
				const Picture &picture = stacks[i].pictures[k];

				if (const Graphics::Surface *sprite = bitmap->frame(picture.frame))
					drawPicture(dest, part, *sprite, picture.x, picture.y);
			}
		}

		return;
	}

	// Not all the pictures of a part are the same size, and some go to one
	// side of where it stands: a fist reaches out to the left of its button.
	const Graphics::Surface *sprite = spriteForPart(part);
	int x, y;

	pictureOffset(part.type, part.appearance, x, y);

	if (sprite)
		drawPicture(dest, part, *sprite, x, y);
}

void Renderer::beltCorner(const Part &part, int &x, int &y) {
	static const byte conveyors[] = {9, 23, 38, 44, 59};

	x = part.beltAnchorX;
	y = part.beltAnchorY;

	// These have it to one side, so it moves when they are turned about, and
	// a conveyor can be stretched.
	if (part.type == kPartMouseCage)
		x = part.flipHoriz() ? 3 : 30;
	else if (part.type == kPartMotor)
		x = part.flipHoriz() ? 37 : 0;
	else if (part.type == kPartMonkey)
		x = part.flipHoriz() ? 36 : 47;
	else if (part.type == kPartConveyor)
		x = conveyors[MIN<uint>(part.appearance / 7, ARRAYSIZE(conveyors) - 1)];

	x += part.x + _originX;
	y += part.y + _originY;
}

void Renderer::beltAnchor(const Part &part, int &x, int &y) {
	beltCorner(part, x, y);
	x += part.beltAnchorSize / 2;
	y += part.beltAnchorSize / 2;
}

/** Where the ropes go on a see-saw of the later game that is not level. */
static bool ropeOnTeeter(const Part &part, uint slot, int &x, int &y) {
	static const byte down[2][2][2] = {{{5, 26}, {72, 2}}, {{10, 2}, {78, 26}}};

	if ((part.type != kPartTeeter && part.type != kPartLaterTeeter) || (part.appearance & ~2))
		return false;

	x = down[part.appearance / 2][slot][0];
	y = down[part.appearance / 2][slot][1];

	return true;
}

void Renderer::ropeAnchor(const Part &part, int &x, int &y, uint slot) {
	const bool known = _animated ? ropeOnTeeter(part, slot & 1, x, y)
		: ropePoint(part.type, part.appearance, part.flipHoriz(), part.flipVert(), slot, x, y);

	if (!known) {
		const bool farSide = slot && (part.isPulley() || _animated);

		x = farSide ? part.ropeAnchorX2 : part.ropeAnchorX;
		y = farSide ? part.ropeAnchorY2 : part.ropeAnchorY;
	}

	x += part.x + _originX;
	y += part.y + _originY;
}

/**
 * Draw a line the way the game does.
 *
 * It is made of stretches across, or down if it is steep, that each begin
 * where the one before ended, so that it never goes from corner to corner.
 */
static void drawLine(Graphics::Surface &dest, int x1, int y1, int x2, int y2, uint32 color) {
	if (x1 > x2) {
		SWAP(x1, x2);
		SWAP(y1, y2);
	}

	const int across = x2 - x1;
	const int down = ABS(y2 - y1);

	if (!across || !down) {
		dest.drawLine(x1, y1, x2, y2, color);
		return;
	}

	const bool steep = down > across;
	const int length = steep ? down : across;
	const int count = (steep ? across : down) + 1;
	const int way = y2 > y1 ? 1 : -1;

	// How long each stretch is, in fixed point as the game has it: how it
	// rounds shows. The first is a pixel longer.
	const int step = across == down ? 1 << 16 : (length << 16) / count;
	const int first = across == down ? 1 : length / count + 1;
	int from = 0;

	for (int i = 0; i < count; i++) {
		const int to = i == count - 1 ? length : MIN(length, first + ((i * step) >> 16));

		if (steep)
			dest.drawLine(x1 + i, y1 + from * way, x1 + i, y1 + to * way, color);
		else
			dest.drawLine(x1 + from, y1 + i * way, x1 + to, y1 + i * way, color);

		from = to;
	}
}

void Renderer::drawStretch(Graphics::Surface &dest, int x1, int y1, int x2, int y2, const byte *colors) const {
	if (!_animated) {
		drawLine(dest, x1, y1, x2, y2, color(dest, kRopeColor));
		return;
	}

	// These are lit from one side, with the middle drawn last.
	const bool steep = ABS(x2 - x1) < ABS(y2 - y1);
	const int aside = steep ? 1 : 0;
	const int down = steep ? 0 : 1;

	drawLine(dest, x1 - aside, y1 - down, x2 - aside, y2 - down, color(dest, colors[0]));
	drawLine(dest, x1 + aside, y1 + down, x2 + aside, y2 + down, color(dest, colors[2]));
	drawLine(dest, x1, y1, x2, y2, color(dest, colors[1]));
}

void Renderer::drawRope(Graphics::Surface &dest, const RopeRun &run, const Graphics::Surface *knot) const {
	const int x1 = shownAt(run.x1), y1 = shownAt(run.y1);
	const int x2 = shownAt(run.x2), y2 = shownAt(run.y2);
	const byte *const colors = run.isCable ? kThickCableColors : kThickRopeColors;
	int x = x1;
	int y = y1;

	if (run.sag > kTightRope) {
		// It hangs in a curve, drawn towards a point below the middle.
		const int middleX = (x1 + x2) >> 1;
		const int middleY = ((y1 + y2) >> 1) + run.sag;

		for (int i = 1; i < kRopePieces; i++) {
			const int left = kRopePieces - i;
			const int all = kRopePieces * kRopePieces;
			const int nextX = (x1 * left * left + 2 * middleX * left * i + x2 * i * i) / all;
			const int nextY = (y1 * left * left + 2 * middleY * left * i + y2 * i * i) / all;

			drawStretch(dest, x, y, nextX, nextY, colors);
			x = nextX;
			y = nextY;
		}
	}

	drawStretch(dest, x, y, x2, y2, colors);

	// The knots are too small to show.
	if (_shrunk)
		return;

	const int knotX = _animated ? kBigKnotX : kKnotX;
	const int knotY = _animated ? kBigKnotY : kKnotY;

	if (knot && run.knot1)
		blit(dest, *knot, run.x1 - knotX, run.y1 - knotY);

	if (knot && run.knot2)
		blit(dest, *knot, run.x2 - knotX, run.y2 - knotY);
}

void Renderer::drawThickBelt(Graphics::Surface &dest, const Part &from, const Part &to) const {
	const int x1 = from.x + _originX + from.beltAnchorX;
	const int y1 = from.y + _originY + from.beltAnchorY;
	const int x2 = to.x + _originX + to.beltAnchorX;
	const int y2 = to.y + _originY + to.beltAnchorY;
	const int size1 = from.beltAnchorSize + 1;
	const int size2 = to.beltAnchorSize + 1;

	if (ABS(x1 - x2) < ABS(y1 - y2)) {
		drawStretch(dest, x1 - size1, y1, x2 - size2, y2, kThickBeltColors);
		drawStretch(dest, x1 + size1, y1, x2 + size2, y2, kThickBeltColors);
	} else {
		drawStretch(dest, x1, y1 - size1, x2, y2 - size2, kThickBeltColors);
		drawStretch(dest, x1, y1 + size1, x2, y2 + size2, kThickBeltColors);
	}
}

void Renderer::drawLinks(Graphics::Surface &dest, const Common::Array<Part> &parts,
						 const Graphics::Surface *knot, const Common::Array<RopeRun> *ropes) {
	const auto belt = [&](int fromX, int fromY, int toX, int toY) {
		drawLine(dest, shownAt(fromX), shownAt(fromY), shownAt(toX), shownAt(toY), color(dest, kBeltColor));
	};

	const Bitmap *const cableEnds = _animated ? bitmapNamed(partFile(kPartSteelCable, false)) : nullptr;
	const Graphics::Surface *const cableKnot = cableEnds ? cableEnds->frame(0) : nullptr;

	for (uint i = 0; i < parts.size(); i++) {
		const Part &link = parts[i];

		if (!link.isLink() || link.linkA < 0 || link.linkB < 0)
			continue;

		if ((uint)link.linkA >= parts.size() || (uint)link.linkB >= parts.size()) {
			warning("Renderer: link %d joins parts %d and %d, which are out of range",
					i, link.linkA, link.linkB);
			continue;
		}

		if (link.placement == kPlacementBin || parts[link.linkA].placement == kPlacementBin
			|| parts[link.linkB].placement == kPlacementBin)
			continue;

		if (!link.drivesLink()) {
			if (ropes)
				continue;

			// A rope is drawn along its path, which runs over any pulleys
			// between the two things it is tied to.
			Common::Array<uint> path;

			followRope(parts, link, path);

			bool whole = true;

			for (uint k = 0; k < path.size(); k++)
				whole = whole && parts[path[k]].placement != kPlacementBin;

			if (!whole)
				continue;

			for (uint k = 0; k + 1 < path.size(); k++) {
				const Part &a = parts[path[k]];
				const Part &b = parts[path[k + 1]];
				RopeRun run;

				run.knot1 = k == 0;
				run.knot2 = k + 2 == path.size();
				ropeAnchor(a, run.x1, run.y1, k ? a.ropeSide(path[k + 1]) : link.ropeSlotA);
				ropeAnchor(b, run.x2, run.y2, run.knot2 ? link.ropeSlotB : b.ropeSide(path[k]));
				run.isCable = link.type == kPartSteelCable;
				drawRope(dest, run, run.isCable ? cableKnot : knot);
			}

			continue;
		}

		const Part &from = parts[link.linkA];
		const Part &to = parts[link.linkB];
		int x1, y1, x2, y2;

		if (_animated) {
			drawThickBelt(dest, from, to);
			continue;
		}

		beltCorner(from, x1, y1);
		beltCorner(to, x2, y2);

		const int size1 = from.beltAnchorSize;
		const int size2 = to.beltAnchorSize;

		// Either run goes from one side of a wheel to the same side of the
		// other: the left and right ones if the belt goes mostly up, or else
		// the top and bottom ones.
		if (ABS(x1 - x2) < ABS(y1 - y2)) {
			belt(x1, y1 + size1 / 2, x2, y2 + size2 / 2);
			belt(x1 + size1, y1 + size1 / 2, x2 + size2, y2 + size2 / 2);
		} else {
			belt(x1 + size1 / 2, y1, x2 + size2 / 2, y2);
			belt(x1 + size1 / 2, y1 + size1, x2 + size2 / 2, y2 + size2);
		}
	}

	for (uint i = 0; ropes && i < ropes->size(); i++)
		drawRope(dest, (*ropes)[i], knot);
}

void Renderer::drawParts(Graphics::Surface &dest, const Common::Array<Part> &parts, int from, int to) {
	// What moves is behind what does not, and the lightest of it in front.
	Common::Array<uint> loose;

	for (uint i = 0; i < parts.size(); i++) {
		if (!parts[i].isMovable() || parts[i].placement == kPlacementBin)
			continue;

		uint at = 0;

		while (at < loose.size() && materialOf(parts[loose[at]].type).mass > materialOf(parts[i].type).mass)
			at++;

		loose.insert_at(at, i);
	}

	for (int layer = from; layer >= to; layer--) {
		for (uint i = 0; i < loose.size(); i++)
			drawPart(dest, parts[loose[i]], layer);

		for (uint i = 0; i < parts.size(); i++) {
			if (!parts[i].isMovable() && !parts[i].isLink() && parts[i].placement != kPlacementBin)
				drawPart(dest, parts[i], layer);
		}
	}
}

} // End of namespace Tim
