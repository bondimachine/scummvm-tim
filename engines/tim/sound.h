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

#ifndef TIM_SOUND_H
#define TIM_SOUND_H

#include "common/array.h"
#include "common/hash-str.h"
#include "common/hashmap.h"
#include "common/scummsys.h"
#include "common/str.h"

namespace Common {
class SeekableReadStream;
}

namespace Tim {

class TimArchive;

/**
 * The sounds and music the game ships, held in one ".SX" file.
 *
 * The file is a "SND:" container holding an "INF:" index, one "DAT:" chunk
 * per sound, and a "TAG:" table naming them. Sounds numbered below a hundred
 * are effects and the rest are music; a puzzle names the track it wants by
 * the same number, so the index is what ties the two together.
 *
 * Each "DAT:" chunk holds the sound compressed with Dynamix's method three,
 * which is LZSS paired with an adaptive Huffman coder.
 */
class SoundBank {
public:
	SoundBank();
	~SoundBank();

	/** Read the index and the names out of the given ".SX" file. */
	bool open(TimArchive &archive, const Common::String &fileName);

	/** The numbers of every sound in the file, in the order it lists them. */
	const Common::Array<uint16> &ids() const { return _ids; }

	/** The name the file gives a sound, or an empty string. */
	Common::String nameFor(uint16 id) const;

	/** Whether a number belongs to a music track rather than an effect. */
	static bool isMusic(uint16 id) { return id >= kFirstMusicId; }

	/**
	 * Decompress one sound.
	 *
	 * The caller owns the returned block and should free() it. Returns
	 * nullptr if the sound is missing or will not decompress.
	 */
	byte *loadSound(uint16 id, uint32 &size);

private:
	/** Music tracks are numbered from here up; effects are below it. */
	static const uint16 kFirstMusicId = 1000;

	struct Entry {
		uint32 offset;
		Common::String name;

		Entry() : offset(0) {}
	};

	Common::HashMap<uint16, Entry> _entries;
	Common::Array<uint16> _ids;
	byte *_file;
	uint32 _fileSize;
};

} // End of namespace Tim

#endif
