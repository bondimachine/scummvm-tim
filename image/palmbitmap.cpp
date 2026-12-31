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

#include "common/stream.h"
#include "common/textconsole.h"

#include "image/palmbitmap.h"

namespace Image {

enum {
	kFlagCompressed = 0x8000,
	kFlagColorTable = 0x4000,
	kFlagTransparent = 0x2000
};

PalmBitmapDecoder::PalmBitmapDecoder() : _surface(nullptr), _palette(0), _transparent(false), _transparentColor(0) {
}

PalmBitmapDecoder::~PalmBitmapDecoder() {
	destroy();
}

void PalmBitmapDecoder::destroy() {
	if (_surface) {
		_surface->free();
		delete _surface;
		_surface = nullptr;
	}

	_palette.clear();
	_transparent = false;
	_transparentColor = 0;
}

Graphics::Palette PalmBitmapDecoder::systemPalette() {
	static const byte kLevels[] = {0xff, 0xcc, 0x99, 0x66, 0x33, 0x00};
	static const byte kGrays[] = {0x11, 0x22, 0x44, 0x55, 0x77, 0x88, 0xaa, 0xbb, 0xdd, 0xee, 0xc0};
	static const byte kOthers[][3] = {{0x80, 0, 0}, {0x80, 0, 0x80}, {0, 0x80, 0}, {0, 0x80, 0x80}};

	Graphics::Palette palette(256);
	uint at = 0;

	// All of the mixes of six levels, the ones with more blue first. Black is
	// what is missing at the end of them, and the rest are all black.
	for (uint half = 0; half < 2; half++) {
		for (uint red = 0; red < 6; red++) {
			for (uint blue = 0; blue < 3; blue++) {
				for (uint green = 0; green < 6; green++, at++)
					palette.set(at, kLevels[red], kLevels[green], kLevels[half * 3 + blue]);
			}
		}
	}

	at--;

	for (uint i = 0; i < ARRAYSIZE(kGrays); i++, at++)
		palette.set(at, kGrays[i], kGrays[i], kGrays[i]);

	for (uint i = 0; i < ARRAYSIZE(kOthers); i++, at++)
		palette.set(at, kOthers[i][0], kOthers[i][1], kOthers[i][2]);

	return palette;
}

bool PalmBitmapDecoder::loadStream(Common::SeekableReadStream &stream) {
	uint width = 0, height = 0, pitch = 0, flags = 0, depth = 0, compression = 0;
	int64 pixels = 0, start = 0;

	destroy();

	while (true) {
		stream.seek(start);

		const uint w = stream.readUint16BE(), h = stream.readUint16BE(), rowBytes = stream.readUint16BE();
		const uint f = stream.readUint16BE();
		const uint bits = stream.readByte(), version = stream.readByte();
		const uint next = stream.readUint16BE(); // in units of four bytes
		const uint transparent = stream.readByte(), packing = stream.readByte();

		stream.readUint16BE();

		if (stream.err() || stream.eos())
			break;

		// The first version of them only had black and white.
		const uint bpp = version ? bits : 1;

		if (version <= 2 && bpp <= 8 && bpp >= depth) {
			width = w;
			height = h;
			pitch = rowBytes;
			flags = f;
			depth = bpp;
			compression = packing;
			pixels = start + 16;
			_transparent = f & kFlagTransparent;
			_transparentColor = transparent;
		}

		if (!version || !next)
			break;

		start += next * 4;
	}

	if (!width || !height || pitch * 8 < width * depth || (depth != 1 && depth != 2 && depth != 4 && depth != 8))
		return false;

	if (flags & kFlagCompressed) {
		warning("PalmBitmapDecoder: Compression %d isn't supported", compression);
		return false;
	}

	stream.seek(pixels);

	if (depth == 8) {
		_palette = systemPalette();
	} else {
		const uint colors = 1 << depth;

		_palette.resize(colors, false);
		for (uint i = 0; i < colors; i++) {
			const byte gray = 255 - i * 255 / (colors - 1);
			_palette.set(i, gray, gray, gray);
		}
	}

	if (flags & kFlagColorTable) {
		const uint count = stream.readUint16BE();

		for (uint i = 0; i < count; i++) {
			const byte index = stream.readByte();
			const byte r = stream.readByte(), g = stream.readByte(), b = stream.readByte();

			if (index < _palette.size())
				_palette.set(index, r, g, b);
		}
	}

	if (stream.size() - stream.pos() < (int64)pitch * height)
		return false;

	_surface = new Graphics::Surface();
	_surface->create(width, height, Graphics::PixelFormat::createFormatCLUT8());

	Common::Array<byte> row(pitch);

	for (uint y = 0; y < height; y++) {
		byte *out = (byte *)_surface->getBasePtr(0, y);

		stream.read(row.data(), pitch);

		for (uint x = 0; x < width; x++) {
			const uint bit = x * depth;

			out[x] = row[bit / 8] >> (8 - depth - bit % 8) & ((1 << depth) - 1);
		}
	}

	return !stream.err();
}

} // End of namespace Image
