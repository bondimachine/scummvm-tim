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
#include "graphics/fontman.h"
#include "graphics/surface.h"

#include "tim/decompress.h"
#include "tim/font.h"

namespace Tim {

/** How wide a space is, when letters are as wide as they are. */
static const int kSpaceWidth = 3;

GameFont::GameFont() : _maxWidth(0), _height(0), _first(0) {
}

bool GameFont::loadSmooth(Common::SeekableReadStream &stream) {
	static const uint kLetters = 256;

	stream.readUint32LE(); // size
	stream.readUint16LE(); // version
	stream.readString();   // what it is called
	stream.readUint32LE();

	int height = 0;

	_letters.resize(kLetters);

	for (uint i = 0; i < kLetters; i++) {
		Letter &letter = _letters[i];

		letter.at = stream.readUint32LE();
		letter.x = stream.readSint16LE();
		letter.y = stream.readSint16LE();
		letter.width = stream.readUint16LE();
		letter.height = stream.readUint16LE();
		letter.advance = stream.readUint16LE();
		height = MAX<int>(height, stream.readUint16LE());
		_maxWidth = MAX<int>(_maxWidth, letter.advance);
	}

	stream.readUint32LE(); // how much there is of all the letters

	if (stream.err() || stream.eos())
		return false;

	_shades.resize(stream.size() - stream.pos());
	stream.read(_shades.data(), _shades.size());

	for (uint i = 0; i < kLetters; i++) {
		if (_letters[i].at + (uint32)_letters[i].width * _letters[i].height > _shades.size())
			_letters[i].width = _letters[i].height = 0;
	}

	_height = height;

	return !stream.err();
}

bool GameFont::load(Common::SeekableReadStream &stream) {
	const uint32 tag = stream.readUint32BE();

	if (tag == MKTAG('T', 'B', 'F', ':'))
		return loadSmooth(stream);

	if (tag != MKTAG('F', 'N', 'T', ':')) {
		warning("GameFont::load: this is not a font");
		return false;
	}

	stream.readUint32LE(); // size
	stream.readByte();     // marks a font whose letters have their own widths

	_maxWidth = stream.readByte();
	_height = stream.readByte();
	stream.readByte();     // how far down the letters stand
	_first = stream.readByte();

	const uint count = stream.readByte();

	stream.readUint16LE(); // size

	const byte method = stream.readByte();
	const uint32 size = stream.readUint32LE();

	if (method != 1 || size < count * 3 || stream.err() || stream.eos()) {
		warning("GameFont::load: packed by method %d, which is not supported", method);
		return false;
	}

	Common::Array<byte> packed, data;

	packed.resize(stream.size() - stream.pos());
	data.resize(size);
	stream.read(packed.data(), packed.size());

	if (decompressRle(data.data(), size, packed.data(), packed.size()) != size) {
		warning("GameFont::load: the font ends early");
		return false;
	}

	_offsets.resize(count);
	_widths.resize(count);
	_rows.resize(size - count * 3);

	for (uint i = 0; i < count; i++) {
		_offsets[i] = READ_LE_UINT16(&data[i * 2]);
		_widths[i] = data[count * 2 + i];
	}

	for (uint i = 0; i < _rows.size(); i++)
		_rows[i] = data[count * 3 + i];

	return true;
}

int GameFont::getCharWidth(uint32 chr) const {
	if (!_letters.empty())
		return chr < _letters.size() ? _letters[chr].advance : 0;

	return has(chr) ? _widths[chr - _first] : 0;
}

void GameFont::drawChar(Graphics::Surface *dst, uint32 chr, int x, int y, uint32 color) const {
	if (!_letters.empty()) {
		if (chr >= _letters.size() || dst->format.bytesPerPixel != 4)
			return;

		const Letter &letter = _letters[chr];
		byte r, g, b;

		dst->format.colorToRGB(color, r, g, b);

		for (int row = 0; row < letter.height; row++) {
			const int toY = y + letter.y + row;

			if (toY < 0 || toY >= dst->h)
				continue;

			const byte *const shades = &_shades[letter.at + row * letter.width];
			uint32 *const line = (uint32 *)dst->getBasePtr(0, toY);

			for (int i = 0; i < letter.width; i++) {
				const int toX = x + letter.x + i;

				if (toX < 0 || toX >= dst->w || !shades[i])
					continue;

				byte behindR, behindG, behindB;

				dst->format.colorToRGB(line[toX], behindR, behindG, behindB);

				const auto mix = [&](int front, int behind) { return (front * shades[i] + behind * (0xff - shades[i])) / 0xff; };

				line[toX] = dst->format.RGBToColor(mix(r, behindR), mix(g, behindG), mix(b, behindB));
			}
		}

		return;
	}

	if (!has(chr))
		return;

	const int width = _widths[chr - _first];
	const uint pitch = (width + 7) / 8;
	uint at = _offsets[chr - _first];

	for (int row = 0; row < _height; row++, at += pitch) {
		if (at + pitch > _rows.size())
			return;

		if (y + row < 0 || y + row >= dst->h)
			continue;

		byte *const line = (byte *)dst->getBasePtr(0, y + row);

		for (int i = 0; i < width; i++) {
			if (x + i >= 0 && x + i < dst->w && (_rows[at + i / 8] & (0x80 >> (i & 7))))
				line[x + i] = (byte)color;
		}
	}
}

NarrowFont::NarrowFont() : _font(FontMan.getFontByUsage(Graphics::FontManager::kGUIFont)) {
	const int w = _font->getMaxCharWidth(), h = _font->getFontHeight();
	Graphics::Surface glyph;

	glyph.create(w, h, Graphics::PixelFormat::createFormatCLUT8());

	for (int i = 0; i < kChars; i++) {
		int left = w, right = -1;

		glyph.fillRect(Common::Rect(w, h), 0);
		_font->drawChar(&glyph, i, 0, 0, 1);

		for (int y = 0; y < h; y++) {
			for (int x = 0; x < w; x++) {
				if (*(const byte *)glyph.getBasePtr(x, y)) {
					left = MIN(left, x);
					right = MAX(right, x);
				}
			}
		}

		_left[i] = right < 0 ? 0 : left;
		_width[i] = right < 0 ? kSpaceWidth : right - left + 2;
	}

	glyph.free();
}

int NarrowFont::getFontHeight() const {
	return _font->getFontHeight();
}

int NarrowFont::getFontAscent() const {
	return _font->getFontAscent();
}

int NarrowFont::getMaxCharWidth() const {
	return _font->getMaxCharWidth() + 1;
}

int NarrowFont::getCharWidth(uint32 chr) const {
	return chr < (uint32)kChars ? _width[chr] : 0;
}

void NarrowFont::drawChar(Graphics::Surface *dst, uint32 chr, int x, int y, uint32 color) const {
	if (chr < (uint32)kChars)
		_font->drawChar(dst, chr, x - _left[chr], y, color);
}

} // End of namespace Tim
