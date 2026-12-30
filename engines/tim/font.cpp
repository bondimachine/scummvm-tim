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
#include "graphics/surface.h"

#include "tim/decompress.h"
#include "tim/font.h"

namespace Tim {

GameFont::GameFont() : _maxWidth(0), _height(0), _first(0) {
}

bool GameFont::load(Common::SeekableReadStream &stream) {
	if (stream.readUint32BE() != MKTAG('F', 'N', 'T', ':')) {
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
	return has(chr) ? _widths[chr - _first] : 0;
}

void GameFont::drawChar(Graphics::Surface *dst, uint32 chr, int x, int y, uint32 color) const {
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

} // End of namespace Tim
