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
#include "common/stream.h"
#include "common/textconsole.h"

#include "tim/detection.h"
#include "tim/lzhuf.h"
#include "tim/resource.h"
#include "tim/sound.h"

namespace Tim {

// --- the ".SX" sound bank -------------------------------------------------

/** Chunk tags are four characters followed by a size. */
static const uint kChunkHeaderSize = 8;

/** A chunk whose size has this bit set holds other chunks rather than data. */
static const uint32 kContainerFlag = 0x80000000;

SoundBank::SoundBank() : _file(nullptr), _fileSize(0) {
}

SoundBank::~SoundBank() {
	free(_file);
}

Common::String SoundBank::nameFor(uint16 id) const {
	Common::HashMap<uint16, Entry>::const_iterator it = _entries.find(id);

	return (it == _entries.end()) ? Common::String() : it->_value.name;
}

bool SoundBank::open(TimArchive &archive, const Common::String &fileName) {
	Common::SeekableReadStream *stream = archive.createReadStreamForMember(Common::Path(fileName));

	if (!stream) {
		warning("SoundBank: the archive holds no %s", fileName.c_str());
		return false;
	}

	_fileSize = (uint32)stream->size();
	_file = (byte *)malloc(_fileSize);

	if (!_file || stream->read(_file, _fileSize) != _fileSize) {
		warning("SoundBank: could not read %s", fileName.c_str());
		delete stream;
		return false;
	}

	delete stream;

	// Walk the chunks, stepping into containers rather than over them.
	uint32 pos = 0;

	while (pos + kChunkHeaderSize <= _fileSize) {
		const uint32 rawSize = READ_LE_UINT32(_file + pos + 4);
		const uint32 size = rawSize & ~kContainerFlag;
		const bool container = (rawSize & kContainerFlag) != 0;
		const byte *tag = _file + pos;

		if (!memcmp(tag, "INF:", 4)) {
			// A count, then one entry per sound giving its number and where
			// in the file its data chunk starts. The byte between them has
			// not been identified.
			const byte *inf = _file + pos + kChunkHeaderSize;
			const uint16 count = READ_LE_UINT16(inf + 2);
			const byte *entry = inf + 5;

			for (uint16 i = 0; i < count; i++, entry += 6) {
				if ((uint32)(entry + 6 - _file) > _fileSize)
					break;

				const uint16 id = READ_LE_UINT16(entry);

				_entries[id].offset = READ_LE_UINT32(entry + 2);
				_ids.push_back(id);
			}
		} else if (!memcmp(tag, "TAG:", 4)) {
			const byte *table = _file + pos + kChunkHeaderSize;
			const uint16 count = READ_LE_UINT16(table);
			const byte *entry = table + 2;

			for (uint16 i = 0; i < count; i++) {
				if ((uint32)(entry + 2 - _file) > _fileSize)
					break;

				const uint16 id = READ_LE_UINT16(entry);

				entry += 2;

				const char *name = (const char *)entry;

				while ((uint32)(entry - _file) < _fileSize && *entry)
					entry++;

				_entries[id].name = Common::String(name, (const char *)entry);
				entry++;
			}
		}

		pos += kChunkHeaderSize + (container ? 0 : size);
	}

	debugC(1, kDebugResource, "SoundBank: %s holds %d sound(s)", fileName.c_str(), (int)_ids.size());

	return !_ids.empty();
}

byte *SoundBank::loadSound(uint16 id, uint32 &size) {
	size = 0;

	Common::HashMap<uint16, Entry>::const_iterator it = _entries.find(id);

	if (it == _entries.end() || !it->_value.offset)
		return nullptr;

	const uint32 chunk = it->_value.offset;

	if (chunk + kChunkHeaderSize + 9 > _fileSize)
		return nullptr;

	const uint32 chunkSize = READ_LE_UINT32(_file + chunk + 4) & ~kContainerFlag;
	const byte *payload = _file + chunk + kChunkHeaderSize;

	// Each sound repeats its own number, then two bytes not yet identified,
	// then the compression method and the size it unpacks to.
	const byte compression = payload[4];
	const uint32 unpackedSize = READ_LE_UINT32(payload + 5);

	if (compression != 3) {
		warning("SoundBank: sound %d uses compression %d, which is not supported", id, compression);
		return nullptr;
	}

	if (!unpackedSize || chunkSize < 9)
		return nullptr;

	byte *unpacked = (byte *)malloc(unpackedSize);

	if (!unpacked)
		return nullptr;

	const uint32 produced = decompressLzHuf(unpacked, unpackedSize, payload + 9, chunkSize - 9);

	if (produced != unpackedSize) {
		warning("SoundBank: sound %d unpacked to %d bytes of the %d it claims",
				id, produced, unpackedSize);
		free(unpacked);
		return nullptr;
	}

	size = unpackedSize;

	return unpacked;
}

} // End of namespace Tim
