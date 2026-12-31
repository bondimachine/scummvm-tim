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

#ifndef TIM_RESOURCE_H
#define TIM_RESOURCE_H

#include "common/archive.h"
#include "common/array.h"
#include "common/hash-str.h"
#include "common/hashmap.h"
#include "common/path.h"
#include "common/ptr.h"
#include "common/str.h"

namespace Common {
class SeekableReadStream;
}

namespace Tim {

/**
 * The Dynamix resource archive used by The Incredible Machine.
 *
 * The archive is split over an index file (RESOURCE.MAP) and one or more
 * data files (RESOURCE.001, RESOURCE.002, ...).
 *
 * RESOURCE.MAP:
 *   uint32  number of bytes reserved at the head of each data file
 *   uint16  number of data files
 *   for each data file:
 *     char[13] data file name, NUL padded
 *     uint16   number of entries
 *     for each entry:
 *       uint32 name hash
 *       uint32 offset of the entry header inside the data file
 *
 * RESOURCE.00n, at each of the offsets listed above:
 *   char[13] entry name, NUL padded
 *   uint32   size of the entry payload
 *   the payload follows immediately.
 *
 * Contraptions has volumes instead, which hold their own index:
 *   char[9]  "TBVolume"
 *   uint16   version
 *   uint16   number of entries
 *   uint32   not known
 *   char[24] who made it, NUL padded
 *   for each entry:
 *     uint32 name hash
 *     uint32 offset of the entry header
 * The entries are the same but for the name, which is 24 long.
 *
 * The first game for Windows has a few files with one record after another:
 *   char[48] what it is
 *   for each record:
 *     char[4]  type, NUL padded
 *     uint16   number
 *     char[18] name, NUL padded
 *     uint32   size, with all of this
 * These get the names that the other releases have for the same things. Its
 * pictures are in sheets, with a record apart that says where in the sheet each
 * one is, and that comes here after the sheet as if they were a single file.
 */
class TimArchive : public Common::Archive {
public:
	TimArchive();
	~TimArchive() override;

	/** Read RESOURCE.MAP and index the data files it references. */
	bool open(const Common::Path &mapName);

	/**
	 * Add all that is in a volume. What there already is by the same name stays.
	 * One that is slow to read, such as from an installer, is better kept in memory.
	 */
	bool addVolume(const Common::Path &volumeName, bool inMemory = false);

	/** Add all that is in a file of records. */
	bool addRecords(const Common::Path &fileName);

	// Common::Archive
	bool hasFile(const Common::Path &path) const override;
	int listMembers(Common::ArchiveMemberList &list) const override;
	const Common::ArchiveMemberPtr getMember(const Common::Path &path) const override;
	Common::SeekableReadStream *createReadStreamForMember(const Common::Path &path) const override;

private:
	/** Index what is at an offset of the data file that was added last. */
	bool addEntry(Common::SeekableReadStream &data, uint32 headerOffset, uint nameSize);

	struct DataFile {
		Common::Path name;
		Common::SharedPtr<byte> contents; ///< only of those that are kept in memory
		uint32 size;

		DataFile() : size(0) {}
		explicit DataFile(const Common::Path &path) : name(path), size(0) {}
	};

	struct Entry {
		Common::String name;
		uint dataFile;
		uint32 offset;
		uint32 size;
		uint32 tableOffset; ///< what goes after it, if anything
		uint32 tableSize;

		Entry() : dataFile(0), offset(0), size(0), tableOffset(0), tableSize(0) {}
	};

	typedef Common::HashMap<Common::String, Entry, Common::IgnoreCase_Hash, Common::IgnoreCase_EqualTo> EntryMap;

	/** Look an entry up by its bare file name, ignoring case. */
	const Entry *findEntry(const Common::Path &path) const;

	EntryMap _entries;
	Common::Array<DataFile> _dataFiles;
};

} // End of namespace Tim

#endif
