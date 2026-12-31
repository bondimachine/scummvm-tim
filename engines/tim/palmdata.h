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

#ifndef TIM_PALMDATA_H
#define TIM_PALMDATA_H

#include "common/array.h"
#include "common/formats/palmos.h"
#include "common/str-array.h"

namespace Common {
class FSNode;
}

namespace Tim {

/** A set of puzzles for Palm OS, and how far the player got with it. */
class PalmPuzzles {
public:
	static const uint kMaxName = 31;

	PalmPuzzles();

	/** Make a new one, with an empty puzzle in it. */
	void create(const Common::String &name);
	bool load(Common::SeekableReadStream &stream);
	bool save(Common::WriteStream &stream);

	const Common::String &name() const { return _file._name; }
	void rename(const Common::String &name) { _file._name = name; }

	/** Whether this knows how to read it. */
	bool isValid() const { return _valid; }
	uint version() const { return _version; }

	/** Its author wants to be paid first, and only lets try some of it out. */
	bool isLocked() const { return _locked; }
	bool isPlayable(uint puzzle) const { return !_locked || puzzle <= _free; }

	/** Puzzles go from 1 on. */
	uint size() const { return _file._entries.empty() ? 0 : _file._entries.size() - 1; }
	Common::String puzzleName(uint puzzle) const;
	const Common::Array<byte> &puzzle(uint puzzle) const { return _file._entries[puzzle].data; }
	void setPuzzle(uint puzzle, const Common::Array<byte> &data) { _file._entries[puzzle].data = data; }

	/** Put another one in, or an empty one without @p data, so that it has the number @p puzzle. */
	void insert(uint puzzle, const Common::Array<byte> *data = nullptr);
	void remove(uint puzzle);

	uint _selected;
	uint _unlocked;           ///< the first one that is still to be solved
	bool _sequential;         ///< they have to be solved one after the other
	Common::String _author;

private:
	void readHeader();
	void writeHeader();

	Common::PalmDatabase _file;
	bool _valid;
	uint _version;
	bool _locked;
	uint _free;
	uint32 _codes[2];
};

/** All of the puzzles there are, as the device of the player would have them. */
class PalmMemory {
public:
	explicit PalmMemory(const Common::String &saveName);

	/** Read what the player has, and add what is new in the folder of the game. */
	void load(const Common::FSNode &folder);
	bool save();

	/** Whether nothing had been saved yet. */
	bool isNew() const { return _new; }

	uint size() const { return _sets.size(); }
	PalmPuzzles &set(uint i) { return _sets[i]; }
	int find(const Common::String &name) const;

	PalmPuzzles &current() { return _sets[_current]; }
	uint currentIndex() const { return _current; }
	void choose(uint i) { _current = i; }

	/** Make another one, and choose it. */
	void create(const Common::String &name);
	void add(const PalmPuzzles &puzzles);
	void renameCurrent(const Common::String &name);
	void removeCurrent();

	/** The puzzle that the player was in the middle of, if there is anything in it. */
	Common::Array<byte> _unfinished;
	bool _wasEditing;

private:
	bool read();
	void sort(const Common::String &chosen);

	Common::String _saveName;
	Common::Array<PalmPuzzles> _sets;
	Common::StringArray _known; ///< the ones that came with the game, which the player may have deleted
	uint _current;
	bool _new;
};

} // End of namespace Tim

#endif
