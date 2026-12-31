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

/**
 * @file
 * Palm OS database files.
 *
 * Used in engines:
 *  - tim
 */

#ifndef COMMON_FORMATS_PALMOS_H
#define COMMON_FORMATS_PALMOS_H

#include "common/array.h"
#include "common/str.h"

namespace Common {

class SeekableReadStream;
class WriteStream;

/**
 * @defgroup common_palmos Palm OS databases
 * @ingroup common
 *
 * @brief Reads and writes the files that Palm OS keeps everything in.
 *
 * There are two kinds of them, which only differ in what their entries go by:
 * the applications (PRC), whose resources have a type and a number, and the
 * databases of what they work with (PDB), which are lists of records.
 * @{
 */

class PalmDatabase {
public:
	enum Attributes {
		kAttrResources = 0x0001, ///< it has resources rather than records
		kAttrReadOnly  = 0x0002,
		kAttrBackup    = 0x0008
	};

	struct Entry {
		uint32 type;       ///< of a resource
		uint16 id;         ///< of a resource
		byte attributes;   ///< of a record
		uint32 uniqueId;   ///< of a record
		Array<byte> data;

		Entry() : type(0), id(0), attributes(0), uniqueId(0) {}
	};

	PalmDatabase();

	/** Read a file, which replaces what there was. */
	bool loadStream(SeekableReadStream &stream);

	/** Write it as a file. The blocks of its own that an application may have are left out. */
	bool saveStream(WriteStream &stream) const;

	/** Look for a resource, or return nullptr. */
	const Entry *findResource(uint32 type, uint16 id) const;

	/** Read a resource, or return nullptr if it isn't there. */
	SeekableReadStream *getResource(uint32 type, uint16 id) const;

	bool hasResources() const { return _attributes & kAttrResources; }

	String _name;           ///< of up to 31 characters
	uint16 _attributes;
	uint16 _version;
	uint32 _created;        ///< in seconds since 1904, as the other two are
	uint32 _modified;
	uint32 _backedUp;
	uint32 _modification;   ///< how many times it was changed
	uint32 _type;
	uint32 _creator;
	uint32 _uniqueIdSeed;
	Array<Entry> _entries;
};

/** @} */

} // End of namespace Common

#endif
