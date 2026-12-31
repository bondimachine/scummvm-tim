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
#include "common/endian.h"
#include "common/memstream.h"
#include "common/formats/winexe.h"
#include "common/ptr.h"
#include "common/stream.h"
#include "common/substream.h"
#include "common/textconsole.h"
#include "graphics/palette.h"
#include "graphics/wincursor.h"
#include "image/pal.h"

#include "tim/decompress.h"
#include "tim/image.h"

namespace Tim {

bool decodeScn(Graphics::Surface &surface, Common::SeekableReadStream &stream) {
	const int32 w = surface.w;
	const int32 h = surface.h;

	if (w <= 0 || h <= 0 || stream.size() < 1)
		return false;

	byte *pixels = (byte *)surface.getPixels();

	// Every colour in the stream is stored relative to this base index.
	const byte addVal = stream.readByte();

	// 0xff marks a sub-image with no pixels at all.
	if (addVal == 0xff)
		return true;

	int32 x = 0;
	int32 y = 0;
	byte lastCmd = 0xff;

	while (y < h && !stream.eos()) {
		const byte val = stream.readByte();
		const byte cmd = val & 0xc0;
		const byte arg = val & 0x3f;

		switch (cmd) {
		case 0x00:
			// Start a new line, moving the write head back by arg pixels. Two
			// of these in a row encode a single move of more than 63 pixels.
			if (lastCmd == 0x00 && arg) {
				x -= arg << 6;
			} else {
				y++;
				x -= arg;
			}

			if (x < 0) {
				warning("decodeScn: moved back past the start of line %d", y);
				return false;
			}
			break;

		case 0x40:
			// Leave arg pixels untouched, or end the image if there are none.
			if (!arg)
				y = h;
			else
				x += arg;
			break;

		case 0x80: {
			// Repeat one colour arg times.
			const byte color = stream.readByte() + addVal;

			for (int32 i = 0; i < arg && x + i < w; i++)
				pixels[y * w + x + i] = color;

			x += arg;
			break;
		}

		case 0xc0:
			// arg colours packed two to a byte, high nibble first.
			for (int32 i = 0; i < arg; i += 2) {
				const byte packed = stream.readByte();

				if (x + i < w)
					pixels[y * w + x + i] = (packed >> 4) + addVal;

				if (i + 1 < arg && x + i + 1 < w)
					pixels[y * w + x + i + 1] = (packed & 0x0f) + addVal;
			}

			x += arg;
			break;

		default:
			break;
		}

		lastCmd = cmd;

		if (x > w) {
			warning("decodeScn: ran %d pixels past the end of line %d", x - w, y);
			return false;
		}
	}

	return !stream.err();
}

Bitmap::Bitmap() {
}

Bitmap::~Bitmap() {
	clear();
}

void Bitmap::clear() {
	for (uint i = 0; i < _frames.size(); i++) {
		if (_frames[i]) {
			_frames[i]->free();
			delete _frames[i];
		}
	}

	_frames.clear();
}

const Graphics::Surface *Bitmap::frame(uint frame) const {
	return (frame < _frames.size()) ? _frames[frame] : nullptr;
}

/** Read a four character chunk tag and its size, checking the tag matches. */
static bool readChunkHeader(Common::SeekableReadStream &stream, const char *expected, uint32 &size) {
	char tag[5];

	stream.read(tag, 4);
	tag[4] = 0;

	if (scumm_stricmp(tag, expected)) {
		warning("Bitmap::load: expected chunk '%s' but found '%s'", expected, tag);
		return false;
	}

	size = stream.readUint32LE();

	return !stream.eos();
}

/**
 * Read the dimensions out of an "INF:" chunk: a count, then every width,
 * then every height.
 */
static void readDimensions(Common::SeekableReadStream &stream, Common::Array<uint16> &widths,
						   Common::Array<uint16> &heights) {
	const uint count = stream.readUint16LE();

	widths.resize(count);
	heights.resize(count);

	for (uint i = 0; i < count; i++)
		widths[i] = stream.readUint16LE();

	for (uint i = 0; i < count; i++)
		heights[i] = stream.readUint16LE();
}

/** Unpack a chunk that names how it is packed and how big it unpacks to. */
static bool unpackChunk(Common::SeekableReadStream &stream, uint32 size, Common::Array<byte> &pixels) {
	if (size < 5)
		return false;

	const byte method = stream.readByte();
	const uint32 unpackedSize = stream.readUint32LE();
	Common::Array<byte> packed;

	if (method != 0 && method != 2) {
		warning("Bitmap::load: chunk packed by method %d, which is not supported", method);
		return false;
	}

	if (size - 5 > (uint32)stream.size())
		return false;

	packed.resize(size - 5);

	if (stream.read(packed.data(), packed.size()) != packed.size())
		return false;

	if (!method) {
		pixels = packed;
		return pixels.size() == unpackedSize;
	}

	pixels.resize(unpackedSize);

	const uint32 produced = decompressLzw(pixels.data(), unpackedSize, packed.data(), packed.size());

	if (produced != unpackedSize) {
		warning("Bitmap::load: chunk unpacked to %d bytes of the %d it claims", produced, unpackedSize);
		return false;
	}

	return true;
}

bool Bitmap::loadBinChunk(Common::SeekableReadStream &stream, uint32 size,
						  const Common::Array<uint16> &widths,
						  const Common::Array<uint16> &heights, byte transparentColor) {
	// It comes out as four bits a pixel with each row padded to whole bytes.
	// Pictures of 256 colours have the other four in a "VGA:" chunk alike.
	Common::Array<byte> pixels, high;

	if (!unpackChunk(stream, size, pixels))
		return false;

	if (stream.pos() + 8 <= stream.size()) {
		char tag[5];

		stream.read(tag, 4);
		tag[4] = 0;

		const uint32 highSize = stream.readUint32LE();

		if (!scumm_stricmp(tag, "VGA:") && !unpackChunk(stream, highSize, high))
			return false;
	}

	uint32 at = 0;

	_frames.resize(widths.size());

	for (uint i = 0; i < widths.size(); i++) {
		Graphics::Surface *surface = new Graphics::Surface();

		_frames[i] = surface;

		if (!widths[i] || !heights[i])
			continue;

		surface->create(widths[i], heights[i], Graphics::PixelFormat::createFormatCLUT8());

		const uint pitch = (widths[i] + 1) / 2;

		for (uint16 y = 0; y < heights[i]; y++) {
			byte *line = (byte *)surface->getBasePtr(0, y);

			for (uint16 x = 0; x < widths[i]; x++) {
				const uint32 from = at + x / 2;
				const uint shift = (x & 1) ? 0 : 4;

				line[x] = from < pixels.size() ? (pixels[from] >> shift) & 0x0f : 0;

				if (from < high.size())
					line[x] |= ((high[from] >> shift) & 0x0f) << 4;
			}

			at += pitch;
		}
	}

	return true;
}

bool loadScreen(Common::SeekableReadStream &stream, Graphics::Surface &surface) {
	uint32 size;

	if (!readChunkHeader(stream, "SCR:", size) || !readChunkHeader(stream, "DIM:", size))
		return false;

	const uint width = stream.readUint16LE();
	const uint height = stream.readUint16LE();

	if (!readChunkHeader(stream, "BIN:", size) || size < 5)
		return false;

	const byte method = stream.readByte();
	const uint32 unpackedSize = stream.readUint32LE();

	if (method != 2 || unpackedSize != width * height / 2) {
		warning("loadScreen: a picture of %dx%d packed by method %d is not supported", width, height, method);
		return false;
	}

	Common::Array<byte> packed, pixels;

	packed.resize(size - 5);
	pixels.resize(unpackedSize);
	stream.read(packed.data(), packed.size());

	if (decompressLzw(pixels.data(), unpackedSize, packed.data(), packed.size()) != unpackedSize) {
		warning("loadScreen: the picture ends early");
		return false;
	}

	surface.create(width, height, Graphics::PixelFormat::createFormatCLUT8());

	// Two pixels to a byte.
	for (uint y = 0; y < height; y++) {
		byte *const line = (byte *)surface.getBasePtr(0, y);
		const byte *const from = &pixels[y * width / 2];

		for (uint x = 0; x < width; x++)
			line[x] = (x & 1) ? (from[x / 2] & 0x0f) : (from[x / 2] >> 4);
	}

	return true;
}

bool Bitmap::loadPlain(Common::SeekableReadStream &stream) {
	// Where each picture starts is counted from the start of the file, which
	// is a chunk header and a mark back.
	const int64 start = stream.pos() - 10;
	Common::Array<uint32> offsets;

	offsets.resize(stream.readUint16LE());

	for (uint i = 0; i < offsets.size(); i++)
		offsets[i] = stream.readUint32LE();

	for (uint i = 0; i < offsets.size(); i++) {
		stream.seek(start + offsets[i]);

		const uint width = stream.readUint16LE();
		const uint height = stream.readUint16LE();
		const byte method = stream.readByte();
		const uint32 size = stream.readUint32LE();
		Graphics::Surface *const surface = new Graphics::Surface();

		_frames.push_back(surface);

		if (stream.err() || stream.eos() || method || size != width * height) {
			warning("Bitmap::load: picture %d of %d is not supported", i, offsets.size());
			return false;
		}

		if (!size)
			continue;

		surface->create(width, height, Graphics::PixelFormat::createFormatCLUT8());

		for (uint y = 0; y < height; y++)
			stream.read(surface->getBasePtr(0, y), width);
	}

	return !stream.err();
}

/** The tags of the pictures of Contraptions. */
static const uint32 kStretchesTag = MKTAG('C', 'P', 'L', ':');
static const uint32 kBlocksTag = MKTAG('I', 'N', 'F', ':');
static const uint32 kPaletteTag = MKTAG('P', 'A', 'L', ':');
static const uint32 kMostUnpacked = 0x1000000;

static const Graphics::PixelFormat trueColorFormat() {
	return Graphics::PixelFormat::createFormatARGB32();
}

/** Turn one of five bits a colour into one of eight. */
static uint32 fromHighColor(uint16 color, byte alpha) {
	const byte r = (color >> 10) & 0x1f, g = (color >> 5) & 0x1f, b = color & 0x1f;

	return trueColorFormat().ARGBToColor(alpha, r << 3 | r >> 2, g << 3 | g >> 2, b << 3 | b >> 2);
}

/** Read a block that says how it is packed, how much of it there is, and what it unpacks to. */
static bool unpackBlock(Common::SeekableReadStream &stream, Common::Array<byte> &block) {
	const byte method = stream.readByte() & 0x7f;
	const uint32 size = stream.readUint32LE() - 4;
	const uint32 unpackedSize = stream.readUint32LE();

	if (stream.err() || stream.eos() || size > (uint32)(stream.size() - stream.pos()) || unpackedSize > kMostUnpacked)
		return false;

	block.resize(unpackedSize);

	if (!method)
		return size == unpackedSize && stream.read(block.data(), size) == size;

	Common::Array<byte> packed;

	packed.resize(size);

	return method == 3 && stream.read(packed.data(), size) == size
		&& decompressLzss(block.data(), unpackedSize, packed.data(), size) == unpackedSize;
}

/** Go to a chunk of a file of them, or say that there is none. */
static bool findChunk(Common::SeekableReadStream &stream, uint32 tag) {
	stream.seek(0);

	while (stream.pos() + 8 <= stream.size()) {
		const uint32 found = stream.readUint32BE();
		const uint32 size = stream.readUint32LE();

		if (found == tag)
			return true;

		if (size > (uint32)(stream.size() - stream.pos()))
			break;

		stream.skip(size);
	}

	return false;
}

/** Draw some of the stretches of a picture: those that are solid, or else those that are not. */
static bool drawStretches(Graphics::Surface &surface, Common::SeekableReadStream &stream, bool solid) {
	const uint32 count = stream.readUint32LE();

	for (uint32 i = 0; i < count; i++) {
		const uint y = stream.readUint16LE();
		const uint from = stream.readUint16LE();
		const uint to = stream.readUint16LE();

		if (stream.err() || stream.eos() || from > to)
			return false;

		for (uint x = from; x <= to; x++) {
			const uint16 color = stream.readUint16LE();
			const byte alpha = solid ? 0xff : stream.readByte();

			// The edge of a few of them goes past the side or the bottom.
			if (x < (uint)surface.w && y < (uint)surface.h)
				*(uint32 *)surface.getBasePtr(x, y) = fromHighColor(color, alpha);
		}
	}

	return !stream.err() && !stream.eos();
}

bool Bitmap::loadStretches(Common::SeekableReadStream &stream) {
	static const uint kSolidAt = 0x24;

	Common::Array<uint32> offsets;

	stream.readUint16LE(); // version
	offsets.resize(stream.readUint16LE());
	stream.readUint16LE(); // bits a pixel

	for (uint i = 0; i < offsets.size(); i++)
		offsets[i] = stream.readUint32LE();

	for (uint i = 0; i < offsets.size(); i++) {
		Common::Array<byte> block;

		stream.seek(offsets[i]);
		stream.readUint32LE(); // what it unpacks to, which is said again

		if (!unpackBlock(stream, block) || block.size() < kSolidAt) {
			warning("Bitmap::load: picture %d of %d does not unpack", i, offsets.size());
			return false;
		}

		const uint32 width = READ_LE_UINT32(&block[12]);
		const uint32 height = READ_LE_UINT32(&block[16]);
		const uint32 edge = READ_LE_UINT32(&block[32]);

		if (width > 4096 || height > 4096 || edge > block.size()) {
			warning("Bitmap::load: picture %d of %d is not supported", i, offsets.size());
			return false;
		}

		Graphics::Surface *const surface = new Graphics::Surface();
		Common::MemoryReadStream pixels(block.data(), block.size());

		_frames.push_back(surface);

		if (!width || !height)
			continue;

		surface->create(width, height, trueColorFormat());
		pixels.seek(kSolidAt);

		bool ok = drawStretches(*surface, pixels, true);

		if (ok && edge) {
			pixels.seek(edge);
			ok = drawStretches(*surface, pixels, false);
		}

		if (!ok) {
			warning("Bitmap::load: picture %d of %d ends early", i, offsets.size());
			return false;
		}
	}

	return true;
}

bool Bitmap::loadBlocks(Common::SeekableReadStream &stream) {
	Common::Array<uint32> offsets;
	uint32 colors[256];

	stream.readUint16LE(); // version
	offsets.resize(stream.readUint16LE());

	const uint bytes = stream.readUint16LE() / 8;

	for (uint i = 0; i < offsets.size(); i++)
		offsets[i] = stream.readUint32LE();

	if (bytes != 1 && bytes != 2) {
		warning("Bitmap::load: pictures of %d bytes a pixel are not supported", bytes);
		return false;
	}

	if (bytes == 1) {
		if (!findChunk(stream, kPaletteTag))
			return false;

		for (uint i = 0; i < ARRAYSIZE(colors); i++) {
			const byte r = stream.readByte();
			const byte g = stream.readByte();
			const byte b = stream.readByte();

			stream.readByte();
			colors[i] = trueColorFormat().ARGBToColor(0xff, r, g, b);
		}
	}

	for (uint i = 0; i < offsets.size(); i++) {
		Common::Array<byte> block;

		stream.seek(offsets[i]);

		const uint width = stream.readUint16LE();
		const uint height = stream.readUint16LE();

		if (width > 4096 || height > 4096 || !unpackBlock(stream, block) || block.size() < width * height * bytes) {
			warning("Bitmap::load: picture %d of %d does not unpack", i, offsets.size());
			return false;
		}

		Graphics::Surface *const surface = new Graphics::Surface();

		_frames.push_back(surface);

		if (!width || !height)
			continue;

		surface->create(width, height, trueColorFormat());

		// Rows are padded to four bytes, unless the block is too small for it.
		const uint padded = (width * bytes + 3) & ~3;
		const uint pitch = block.size() >= padded * height ? padded : width * bytes;

		for (uint y = 0; y < height; y++) {
			const byte *const from = &block[y * pitch];
			uint32 *const line = (uint32 *)surface->getBasePtr(0, y);

			for (uint x = 0; x < width; x++) {
				if (bytes == 1) {
					line[x] = colors[from[x]];
				} else {
					const uint16 color = READ_LE_UINT16(from + x * 2);

					// Nothing is quite black but for what is not there.
					line[x] = fromHighColor(color, color ? 0xff : 0);
				}
			}
		}
	}

	return true;
}

/** What bitmaps of Windows start with, up to their palette. */
static const uint kDibHeaderSize = 54;

/** The colour of theirs that is not to be seen. */
static const uint kSheetTransparent = 5;

/** The colours that Windows keeps to itself come before those of the game. */
static const uint kSystemColors = 10;

static bool readDibPalette(Common::SeekableReadStream &stream, byte *colors) {
	static const uint kColors = 256;

	for (uint i = 0; i < kColors; i++) {
		colors[i * 3 + 2] = stream.readByte();
		colors[i * 3 + 1] = stream.readByte();
		colors[i * 3] = stream.readByte();
		stream.readByte();
	}

	return !stream.err() && !stream.eos();
}

/** The nearest there is to a colour, other than the one that is not to be seen. */
static byte visibleColor(const Graphics::Palette &palette, byte transparentColor, byte r, byte g, byte b) {
	int best = -1;
	uint32 bestDistance = 0;

	for (uint i = 0; i < palette.size(); i++) {
		byte r2, g2, b2;

		if (i == transparentColor)
			continue;

		palette.get(i, r2, g2, b2);

		const uint32 distance = (r - r2) * (r - r2) + (g - g2) * (g - g2) + (b - b2) * (b - b2);

		if (best < 0 || distance < bestDistance) {
			best = i;
			bestDistance = distance;
		}
	}

	return MAX(best, 0);
}

bool Bitmap::loadSheet(Common::SeekableReadStream &stream, byte transparentColor, const Graphics::Palette &palette) {
	byte colors[256 * 3], here[256];

	stream.seek(18);

	const uint32 width = stream.readUint32LE();
	const uint32 height = stream.readUint32LE();

	stream.readUint16LE(); // planes

	const uint bits = stream.readUint16LE();

	stream.seek(kDibHeaderSize);

	if (bits != 8 || width > 4096 || height > 4096 || !readDibPalette(stream, colors)) {
		warning("Bitmap::load: the sheet is not supported");
		return false;
	}

	for (uint i = 0; i < ARRAYSIZE(here); i++)
		here[i] = i == kSheetTransparent ? transparentColor : visibleColor(palette, transparentColor, colors[i * 3], colors[i * 3 + 1], colors[i * 3 + 2]);

	const uint pitch = (width + 3) & ~3;
	Common::Array<byte> pixels;

	pixels.resize(pitch * height);
	stream.read(pixels.data(), pixels.size());

	Common::Array<Common::Rect> places;

	stream.readUint16LE();
	places.resize(stream.readUint16LE());
	stream.readUint16LE();

	for (Common::Rect &place : places) {
		stream.readUint32LE();

		const uint across = stream.readUint16BE();
		const uint down = stream.readUint16BE();
		const uint x = stream.readUint16LE();
		const uint y = stream.readUint16LE();

		stream.readUint32LE();

		if (stream.err() || stream.eos() || across > 4096 || down > 4096 || x > 4096 || y > 4096) {
			warning("Bitmap::load: the table of a sheet ends early");
			return false;
		}

		place = Common::Rect(x, y, x + across, y + down);
	}

	for (const Common::Rect &place : places) {
		Graphics::Surface *const surface = new Graphics::Surface();

		_frames.push_back(surface);

		if (place.isEmpty())
			continue;

		surface->create(place.width(), place.height(), Graphics::PixelFormat::createFormatCLUT8());
		surface->fillRect(Common::Rect(surface->w, surface->h), transparentColor);

		// The last row comes first. A few pictures go past the end of theirs.
		for (int y = place.top; y < MIN<int>(place.bottom, height); y++) {
			for (int x = place.left; x < MIN<int>(place.right, width); x++)
				surface->setPixel(x - place.left, y - place.top, here[pixels[(height - 1 - y) * pitch + x]]);
		}
	}

	return true;
}

bool Bitmap::addPointers(const Common::Path &program, byte transparentColor, const Graphics::Palette &palette) {
	static const uint kFirstTool = 28;
	static const uint kLastTool = 34;
	static const uint kPlainPointer = 100; // which goes before the rest
	static const uint kMostPointers = 41;

	Common::ScopedPtr<Common::WinResources> exe(Common::WinResources::createFromEXE(program));

	if (!exe)
		return false;

	Common::Array<Graphics::Surface *> tools = _frames;

	_frames.clear();
	_frames.resize(kMostPointers);

	for (uint i = 0; i < _frames.size(); i++) {
		if (i >= kFirstTool && i <= kLastTool && i - kFirstTool < tools.size()) {
			SWAP(_frames[i], tools[i - kFirstTool]);
			continue;
		}

		_frames[i] = new Graphics::Surface();

		Common::ScopedPtr<Graphics::WinCursorGroup> group(Graphics::WinCursorGroup::createCursorGroup(exe.get(), Common::WinResourceID(i ? i : kPlainPointer)));

		if (!group || group->cursors.empty())
			continue;

		const Graphics::Cursor &cursor = *group->cursors[0].cursor;
		const byte *from = cursor.getSurface();
		const byte *const colors = cursor.getPalette();
		const byte *mask = cursor.getMask(); // only where the system has use for one

		_frames[i]->create(cursor.getWidth(), cursor.getHeight(), Graphics::PixelFormat::createFormatCLUT8());

		for (int y = 0; y < _frames[i]->h; y++) {
			for (int x = 0; x < _frames[i]->w; x++, from++) {
				const byte *const color = colors + (*from - cursor.getPaletteStartIndex()) * 3;

				const bool clear = mask ? *mask++ == kCursorMaskTransparent : *from == cursor.getKeyColor();

				_frames[i]->setPixel(x, y, clear ? transparentColor : visibleColor(palette, transparentColor, color[0], color[1], color[2]));
			}
		}
	}

	for (Graphics::Surface *left : tools) {
		if (left)
			left->free();

		delete left;
	}

	return _frames[0]->getPixels() != nullptr;
}

bool Bitmap::load(Common::SeekableReadStream &stream, byte transparentColor, const Graphics::Palette *palette) {
	// What pictures of 256 colours have in place of their first chunk.
	static const uint16 kPlain = 1000;

	clear();

	const uint32 tag = stream.readUint32BE();

	if (tag == kStretchesTag || tag == kBlocksTag) {
		stream.readUint32LE();
		return tag == kStretchesTag ? loadStretches(stream) : loadBlocks(stream);
	}

	if (palette && tag >> 16 == MKTAG16('B', 'M') && tag != MKTAG('B', 'M', 'P', ':'))
		return loadSheet(stream, transparentColor, *palette);

	stream.seek(-4, SEEK_CUR);

	uint32 bmpSize, infSize, scnSize, offSize;

	if (!readChunkHeader(stream, "BMP:", bmpSize))
		return false;

	if (stream.readUint16LE() == kPlain)
		return loadPlain(stream);

	stream.seek(-2, SEEK_CUR);

	if (!readChunkHeader(stream, "INF:", infSize))
		return false;

	const int64 infStart = stream.pos();

	Common::Array<uint16> binWidths, binHeights;

	readDimensions(stream, binWidths, binHeights);
	stream.seek(infStart + infSize);

	// Some of the interface artwork is stored packed rather than as the
	// run length encoded shapes the parts use.
	{
		char tag[5];

		stream.read(tag, 4);
		tag[4] = 0;

		const uint32 chunkSize = stream.readUint32LE();

		if (!scumm_stricmp(tag, "BIN:"))
			return loadBinChunk(stream, chunkSize, binWidths, binHeights, transparentColor);

		stream.seek(infStart + infSize);
	}

	if (!readChunkHeader(stream, "SCN:", scnSize))
		return false;

	const int64 scnStart = stream.pos();
	stream.seek(scnStart + scnSize);

	if (!readChunkHeader(stream, "OFF:", offSize))
		return false;

	const int64 offStart = stream.pos();

	// The INF chunk holds the dimensions: a count, then every width, then
	// every height.
	stream.seek(infStart);
	const uint count = stream.readUint16LE();

	Common::Array<uint16> widths, heights;

	widths.resize(count);
	heights.resize(count);

	for (uint i = 0; i < count; i++)
		widths[i] = stream.readUint16LE();

	for (uint i = 0; i < count; i++)
		heights[i] = stream.readUint16LE();

	// The OFF chunk holds where each sub-image starts inside the SCN chunk.
	// Appending the SCN size gives every sub-image an end offset as well.
	stream.seek(offStart);

	Common::Array<uint32> offsets;

	offsets.resize(count + 1);

	for (uint i = 0; i < count; i++)
		offsets[i] = stream.readUint32LE();

	offsets[count] = scnSize;

	if (stream.eos()) {
		warning("Bitmap::load: file ended while reading the %d sub-image headers", count);
		return false;
	}

	_frames.resize(count);

	for (uint i = 0; i < count; i++) {
		Graphics::Surface *surface = new Graphics::Surface();

		_frames[i] = surface;

		if (!widths[i] || !heights[i])
			continue;

		surface->create(widths[i], heights[i], Graphics::PixelFormat::createFormatCLUT8());
		surface->fillRect(Common::Rect(widths[i], heights[i]), transparentColor);

		const int32 size = (int32)offsets[i + 1] - (int32)offsets[i];

		if (size <= 0)
			continue;

		Common::SeekableSubReadStream scn(&stream, scnStart + offsets[i], scnStart + offsets[i + 1]);

		if (!decodeScn(*surface, scn))
			warning("Bitmap::load: sub-image %d of %d decoded with errors", i, count);
	}

	return true;
}

/** Widen a 6 bit VGA DAC value to the full 8 bit range. */
static inline byte expand6To8(byte value) {
	return (value << 2) | (value >> 4);
}

/** TIM1 and TIM2: a "PAL:" chunk wrapping a "VGA:" chunk of 6 bit triplets. */
static bool loadVgaPalette(Common::SeekableReadStream &stream, Graphics::Palette &palette,
						   int &transparentColor) {
	uint32 palSize, vgaSize;

	if (!readChunkHeader(stream, "PAL:", palSize))
		return false;

	if (!readChunkHeader(stream, "VGA:", vgaSize))
		return false;

	if (vgaSize % 3) {
		warning("loadPalette: VGA chunk of %u bytes is not a whole number of colours", vgaSize);
		return false;
	}

	const uint count = vgaSize / 3;

	palette.resize(count, false);

	for (uint i = 0; i < count; i++) {
		const byte r = expand6To8(stream.readByte());
		const byte g = expand6To8(stream.readByte());
		const byte b = expand6To8(stream.readByte());

		palette.set(i, r, g, b);
	}

	// The game only treats index 0 as transparent when it is black and some
	// other entry in the first bank is black too, so that shape outlines
	// drawn in black still show up.
	transparentColor = -1;

	byte r, g, b;

	if (count) {
		palette.get(0, r, g, b);

		if (!r && !g && !b) {
			for (uint i = 1; i < 16 && i < count; i++) {
				palette.get(i, r, g, b);

				if (!r && !g && !b) {
					transparentColor = 0;
					break;
				}
			}
		}
	}

	return !stream.err();
}

static bool loadDibPalette(Common::SeekableReadStream &stream, Graphics::Palette &palette, int &transparentColor) {
	static const uint kColors = 256;
	static const byte kBlack = 5, kWhite = 15;

	byte colors[kColors * 3];

	stream.seek(kDibHeaderSize);

	if (!readDibPalette(stream, colors))
		return false;

	palette.resize(kColors, false);

	for (uint i = 0; i < kColors; i++) {
		const byte *const color = colors + (i + kSystemColors) % kColors * 3;

		palette.set(i, color[0], color[1], color[2]);
	}

	// Black and white are among those of Windows.
	palette.set(0, 0, 0, 0);
	palette.set(kBlack, 0, 0, 0);
	palette.set(kWhite, 0xff, 0xff, 0xff);
	transparentColor = 0;

	return true;
}

bool loadPalette(Common::SeekableReadStream &stream, Graphics::Palette &palette, int &transparentColor) {
	char magic[5];

	stream.read(magic, 4);
	magic[4] = 0;
	stream.seek(0);

	if (!scumm_stricmp(magic, "RIFF")) {
		transparentColor = -1;

		return Image::loadRiffPalette(stream, palette);
	}

	if (magic[0] == 'B' && magic[1] == 'M')
		return loadDibPalette(stream, palette, transparentColor);

	if (!scumm_stricmp(magic, "PAL:"))
		return loadVgaPalette(stream, palette, transparentColor);

	warning("loadPalette: unrecognised palette signature '%s'", magic);

	return false;
}

} // End of namespace Tim
