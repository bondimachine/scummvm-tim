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

#include "common/formats/palmos.h"
#include "common/memstream.h"
#include "common/stream.h"

namespace Common {

static const uint kNameSize = 32;
static const uint kHeaderSize = 78;
static const uint kRecordEntrySize = 8;
static const uint kResourceEntrySize = 10;

/** What most files have between the list of the entries and the first one. */
static const uint kGapSize = 2;

PalmDatabase::PalmDatabase() : _attributes(0), _version(0), _created(0), _modified(0), _backedUp(0),
	_modification(0), _type(0), _creator(0), _uniqueIdSeed(0) {
}

bool PalmDatabase::loadStream(SeekableReadStream &stream) {
	char name[kNameSize + 1];

	_entries.clear();

	if (!stream.seek(0) || stream.size() < (int64)kHeaderSize)
		return false;

	stream.read(name, kNameSize);
	name[kNameSize] = 0;
	_name = name;
	_attributes = stream.readUint16BE();
	_version = stream.readUint16BE();
	_created = stream.readUint32BE();
	_modified = stream.readUint32BE();
	_backedUp = stream.readUint32BE();
	_modification = stream.readUint32BE();
	stream.readUint32BE(); // where the application has something of its own
	stream.readUint32BE(); // and what it sorts by
	_type = stream.readUint32BE();
	_creator = stream.readUint32BE();
	_uniqueIdSeed = stream.readUint32BE();
	stream.readUint32BE(); // the next list, which files don't have

	const uint count = stream.readUint16BE();
	Array<uint32> offsets;

	if (stream.size() < (int64)(kHeaderSize + count * (hasResources() ? kResourceEntrySize : kRecordEntrySize)))
		return false;

	for (uint i = 0; i < count; i++) {
		Entry entry;

		if (hasResources()) {
			entry.type = stream.readUint32BE();
			entry.id = stream.readUint16BE();
			offsets.push_back(stream.readUint32BE());
		} else {
			offsets.push_back(stream.readUint32BE());
			entry.uniqueId = stream.readUint32BE();
			entry.attributes = entry.uniqueId >> 24;
			entry.uniqueId &= 0xffffff;
		}

		_entries.push_back(entry);
	}

	offsets.push_back(stream.size());

	for (uint i = 0; i < count; i++) {
		// They are one after the other, each up to where the next one starts.
		if (offsets[i] > offsets[i + 1] || offsets[i + 1] > (uint32)stream.size()) {
			_entries.clear();
			return false;
		}

		_entries[i].data.resize(offsets[i + 1] - offsets[i]);

		if (_entries[i].data.empty())
			continue;

		stream.seek(offsets[i]);
		stream.read(_entries[i].data.data(), _entries[i].data.size());
	}

	return !stream.err();
}

bool PalmDatabase::saveStream(WriteStream &stream) const {
	char name[kNameSize] = {};

	strncpy(name, _name.c_str(), kNameSize - 1);
	stream.write(name, kNameSize);
	stream.writeUint16BE(_attributes);
	stream.writeUint16BE(_version);
	stream.writeUint32BE(_created);
	stream.writeUint32BE(_modified);
	stream.writeUint32BE(_backedUp);
	stream.writeUint32BE(_modification);
	stream.writeUint32BE(0);
	stream.writeUint32BE(0);
	stream.writeUint32BE(_type);
	stream.writeUint32BE(_creator);
	stream.writeUint32BE(_uniqueIdSeed);
	stream.writeUint32BE(0);
	stream.writeUint16BE(_entries.size());

	uint32 offset = kHeaderSize + kGapSize + _entries.size() * (hasResources() ? kResourceEntrySize : kRecordEntrySize);

	for (const auto &entry : _entries) {
		if (hasResources()) {
			stream.writeUint32BE(entry.type);
			stream.writeUint16BE(entry.id);
			stream.writeUint32BE(offset);
		} else {
			stream.writeUint32BE(offset);
			stream.writeUint32BE((uint32)entry.attributes << 24 | (entry.uniqueId & 0xffffff));
		}

		offset += entry.data.size();
	}

	stream.writeUint16BE(0);

	for (const auto &entry : _entries) {
		if (!entry.data.empty())
			stream.write(entry.data.data(), entry.data.size());
	}

	return !stream.err();
}

const PalmDatabase::Entry *PalmDatabase::findResource(uint32 type, uint16 id) const {
	for (const auto &entry : _entries) {
		if (entry.type == type && entry.id == id)
			return &entry;
	}

	return nullptr;
}

SeekableReadStream *PalmDatabase::getResource(uint32 type, uint16 id) const {
	const Entry *entry = findResource(type, id);

	return entry ? new MemoryReadStream(entry->data.data(), entry->data.size()) : nullptr;
}

} // End of namespace Common
