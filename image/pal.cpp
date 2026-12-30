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

#include "image/pal.h"

#include "common/endian.h"
#include "common/stream.h"
#include "graphics/palette.h"

namespace Image {

bool loadRiffPalette(Common::SeekableReadStream &stream, Graphics::Palette &palette) {
	if (stream.readUint32BE() != MKTAG('R', 'I', 'F', 'F'))
		return false;

	stream.readUint32LE(); // size

	if (stream.readUint32BE() != MKTAG('P', 'A', 'L', ' '))
		return false;

	while (stream.pos() + 8 <= stream.size()) {
		const uint32 tag = stream.readUint32BE();
		const uint32 size = stream.readUint32LE();

		if (tag != MKTAG('d', 'a', 't', 'a')) {
			// Chunks begin on even bytes.
			if (!stream.skip(size + (size & 1)))
				return false;

			continue;
		}

		stream.readUint16LE(); // version

		const uint count = stream.readUint16LE();

		if (count > Graphics::PALETTE_COUNT || stream.pos() + count * 4 > stream.size())
			return false;

		palette.resize(count, false);

		for (uint i = 0; i < count; i++) {
			const byte r = stream.readByte();
			const byte g = stream.readByte();
			const byte b = stream.readByte();

			stream.readByte(); // flags
			palette.set(i, r, g, b);
		}

		return !stream.err();
	}

	return false;
}

} // End of namespace Image
