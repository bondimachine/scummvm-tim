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
#include "common/file.h"
#include "common/memstream.h"
#include "common/stream.h"
#include "common/substream.h"

#include "tim/resource.h"

namespace Tim {

/** Size of the NUL padded file name fields in both the map and the data files. */
static const uint kNameFieldSize = 13;

/** And in the volumes. */
static const uint kLongNameFieldSize = 24;

static const char kVolumeMagic[] = "TBVolume";
static const uint kVolumeUnusedSize = 28;

static const char kRecordsMagic[] = "PRS Format Resource File";
static const uint kRecordsStart = 48;
static const uint kRecordNameSize = 18;
static const uint kRecordHeaderSize = 28;

/**
 * Read a NUL padded, fixed width name field and return it without the padding.
 */
static Common::String readNameField(Common::SeekableReadStream &stream, uint size = kNameFieldSize) {
	char buf[kLongNameFieldSize + 1];

	stream.read(buf, size);
	buf[size] = 0;

	return Common::String(buf);
}

TimArchive::TimArchive() {
}

TimArchive::~TimArchive() {
}

bool TimArchive::open(const Common::Path &mapName) {
	Common::File map;

	if (!map.open(mapName)) {
		warning("TimArchive::open: could not open %s", mapName.toString().c_str());
		return false;
	}

	map.readUint32LE(); // bytes reserved at the head of each data file
	const uint numDataFiles = map.readUint16LE();

	for (uint i = 0; i < numDataFiles; i++) {
		const Common::String dataFileName = readNameField(map);
		const uint numEntries = map.readUint16LE();

		if (map.eos()) {
			warning("TimArchive::open: %s ended while reading data file %d of %d",
					mapName.toString().c_str(), i + 1, numDataFiles);
			return false;
		}

		Common::File data;
		const Common::Path dataPath(dataFileName);

		if (!data.open(dataPath)) {
			warning("TimArchive::open: could not open data file %s", dataFileName.c_str());
			return false;
		}

		_dataFiles.push_back(DataFile(dataPath));

		for (uint j = 0; j < numEntries; j++) {
			map.readUint32LE(); // name hash, unused - we index by name
			const uint32 headerOffset = map.readUint32LE();

			if (!addEntry(data, headerOffset, kNameFieldSize))
				return false;
		}
	}

	debug(1, "TimArchive::open: indexed %d entries across %d data file(s)", _entries.size(), numDataFiles);

	return !_entries.empty();
}

bool TimArchive::addEntry(Common::SeekableReadStream &data, uint32 headerOffset, uint nameSize) {
	const Common::String fileName = _dataFiles.back().name.toString();

	if (!data.seek(headerOffset)) {
		warning("TimArchive: bad offset %u in %s", headerOffset, fileName.c_str());
		return false;
	}

	Entry entry;

	entry.name = readNameField(data, nameSize);
	entry.size = data.readUint32LE();
	entry.offset = headerOffset + nameSize + 4;
	entry.dataFile = _dataFiles.size() - 1;

	if (data.err() || data.eos() || entry.offset > (uint32)data.size() || entry.size > (uint32)data.size() - entry.offset)
		warning("TimArchive: entry %s runs past the end of %s", entry.name.c_str(), fileName.c_str());
	else if (nameSize == kNameFieldSize || !_entries.contains(entry.name))
		_entries[entry.name] = entry;

	return true;
}

bool TimArchive::addVolume(const Common::Path &volumeName, bool inMemory) {
	Common::File data;
	char magic[sizeof(kVolumeMagic)];

	if (!data.open(volumeName) || data.read(magic, sizeof(magic)) != sizeof(magic)
		|| memcmp(magic, kVolumeMagic, sizeof(magic))) {
		warning("TimArchive::addVolume: no use in %s", volumeName.toString().c_str());
		return false;
	}

	data.readUint16LE(); // version

	const uint numEntries = data.readUint16LE();

	data.skip(kVolumeUnusedSize);

	Common::Array<uint32> offsets;

	for (uint i = 0; i < numEntries; i++) {
		data.readUint32LE(); // name hash
		offsets.push_back(data.readUint32LE());
	}

	if (data.err() || data.eos()) {
		warning("TimArchive::addVolume: the index of %s ends early", volumeName.toString().c_str());
		return false;
	}

	DataFile volume(volumeName);

	if (inMemory) {
		volume.size = data.size();
		volume.contents = Common::SharedPtr<byte>(new byte[volume.size], Common::ArrayDeleter<byte>());

		if (!data.seek(0) || data.read(volume.contents.get(), volume.size) != volume.size)
			return false;
	}

	_dataFiles.push_back(volume);

	for (uint i = 0; i < numEntries; i++) {
		if (!addEntry(data, offsets[i], kLongNameFieldSize))
			return false;
	}

	return true;
}

/** What the other releases call a sheet of pictures. */
static Common::String sheetName(uint number) {
	static const uint kFirstSheet = 1000;
	static const struct {
		uint number;
		const char *name;
	} kSheets[] = {
		{65, "SCORE1.BMP"}, {66, "SCORE2.BMP"}, {69, "NEWCP.BMP"}, {70, "CORNERS.BMP"}, {71, "NEWMOUSE.BMP"},
		{72, "ICONS.BMP"}, {73, "NEWGPBOR.BMP"}, {74, "GP_GO.BMP"}, {75, "JTP.BMP"}, {76, "DYNAMIX.BMP"}
	};

	number -= kFirstSheet;

	for (uint i = 0; i < ARRAYSIZE(kSheets); i++) {
		if (kSheets[i].number == number)
			return kSheets[i].name;
	}

	// The rest are of the parts, a couple of which do not have any.
	return Common::String::format("PART%u.BMP", number + (number >= 8) + (number >= 48));
}

bool TimArchive::addRecords(const Common::Path &fileName) {
	Common::File data;
	char magic[sizeof(kRecordsMagic) - 1];

	if (!data.open(fileName) || data.read(magic, sizeof(magic)) != sizeof(magic)
		|| memcmp(magic, kRecordsMagic, sizeof(magic))) {
		warning("TimArchive::addRecords: no use in %s", fileName.toString().c_str());
		return false;
	}

	_dataFiles.push_back(DataFile(fileName));

	const uint32 end = data.size();

	for (uint32 at = kRecordsStart; at + kRecordHeaderSize <= end;) {
		data.seek(at);

		const Common::String type = readNameField(data, 4);
		const uint number = data.readUint16LE();
		Common::String name = readNameField(data, kRecordNameSize);
		const uint32 size = data.readUint32LE();

		if (data.err() || size < kRecordHeaderSize || size > end - at) {
			warning("TimArchive::addRecords: %s of %s runs past its end", name.c_str(), fileName.toString().c_str());
			return false;
		}

		const bool table = type == "Pak";

		if (table || type == "BMP")
			name = sheetName(number);
		else if (type == "SND")
			name = Common::String::format("SND_%u", number);
		else if (name == "256Palette")
			name = "TIM.PAL";

		Entry &entry = _entries[name];

		entry.name = name;
		entry.dataFile = _dataFiles.size() - 1;
		(table ? entry.tableOffset : entry.offset) = at + kRecordHeaderSize;
		(table ? entry.tableSize : entry.size) = size - kRecordHeaderSize;
		at += size;
	}

	return true;
}

const TimArchive::Entry *TimArchive::findEntry(const Common::Path &path) const {
	// Entries are stored flat under their bare name, so a caller asking for
	// "PART50.BMP" and one asking for "tim/PART50.BMP" both resolve.
	EntryMap::const_iterator it = _entries.find(path.baseName());

	return (it == _entries.end()) ? nullptr : &it->_value;
}

bool TimArchive::hasFile(const Common::Path &path) const {
	return findEntry(path) != nullptr;
}

int TimArchive::listMembers(Common::ArchiveMemberList &list) const {
	int count = 0;

	for (EntryMap::const_iterator it = _entries.begin(); it != _entries.end(); ++it) {
		list.push_back(Common::ArchiveMemberPtr(new Common::GenericArchiveMember(it->_value.name, *this)));
		count++;
	}

	return count;
}

const Common::ArchiveMemberPtr TimArchive::getMember(const Common::Path &path) const {
	if (!hasFile(path))
		return Common::ArchiveMemberPtr();

	return Common::ArchiveMemberPtr(new Common::GenericArchiveMember(path, *this));
}

Common::SeekableReadStream *TimArchive::createReadStreamForMember(const Common::Path &path) const {
	const Entry *entry = findEntry(path);

	if (!entry)
		return nullptr;

	const DataFile &file = _dataFiles[entry->dataFile];

	if (file.contents) {
		return new Common::SeekableSubReadStream(new Common::MemoryReadStream(file.contents, file.size),
												 entry->offset, entry->offset + entry->size, DisposeAfterUse::YES);
	}

	Common::File *data = new Common::File();

	if (!data->open(file.name)) {
		delete data;
		return nullptr;
	}

	if (entry->tableSize) {
		byte *const both = (byte *)malloc(entry->size + entry->tableSize);

		data->seek(entry->offset);
		data->read(both, entry->size);
		data->seek(entry->tableOffset);
		data->read(both + entry->size, entry->tableSize);
		delete data;

		return new Common::MemoryReadStream(both, entry->size + entry->tableSize, DisposeAfterUse::YES);
	}

	return new Common::SeekableSubReadStream(data, entry->offset, entry->offset + entry->size,
											 DisposeAfterUse::YES);
}

} // End of namespace Tim
