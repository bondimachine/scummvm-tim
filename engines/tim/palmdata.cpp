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

#include "common/algorithm.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/memstream.h"
#include "common/savefile.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "tim/palmdata.h"

namespace Tim {

static const uint32 kPalmCreator = MKTAG('P', 'I', 'M', '0');
static const uint32 kPalmData = MKTAG('D', 'a', 't', 'a');

/** The version of the files that there is. */
static const byte kDataVersion = 1;

/** From where on the header is added up. */
static const uint kSummed = 4;

static const uint32 kSaveTag = MKTAG('T', 'I', 'M', 'P');
static const byte kSaveVersion = 1;

/** How deep the puzzles may be in the folder of the game, which has them in several. */
static const int kFolderDepth = 4;

static const char *const kFirstSet = "Puzzles";

/** Until 1970, from when Palm OS counts. */
static const uint32 kPalmEpoch = 2082844800;

static uint32 palmTime() {
	TimeDate now;

	g_system->getTimeAndDate(now);

	// Nothing looks at it but the device, which wants there to be one.
	const int year = now.tm_year + 1900, month = now.tm_mon + 1;
	const int shifted = month > 2 ? year : year - 1;
	const int days = 365 * shifted + shifted / 4 - shifted / 100 + shifted / 400 +
		(153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + now.tm_mday - 1 - 719468;

	return kPalmEpoch + (uint32)days * 86400 + now.tm_hour * 3600 + now.tm_min * 60 + now.tm_sec;
}

PalmPuzzles::PalmPuzzles() : _selected(1), _unlocked(1), _sequential(false), _author("<Author info>"),
	_valid(true), _version(kDataVersion), _locked(false), _free(0) {
	_codes[0] = _codes[1] = 0;
}

void PalmPuzzles::create(const Common::String &name) {
	*this = PalmPuzzles();
	_file._name = name;
	_file._type = kPalmData;
	_file._creator = kPalmCreator;
	_file._attributes = Common::PalmDatabase::kAttrBackup;
	_file._created = _file._modified = palmTime();
	_file._entries.resize(1);
	insert(1);
}

bool PalmPuzzles::load(Common::SeekableReadStream &stream) {
	*this = PalmPuzzles();

	if (!_file.loadStream(stream) || _file.hasResources() || _file._type != kPalmData ||
		_file._creator != kPalmCreator || _file._entries.empty())
		return false;

	readHeader();

	return true;
}

bool PalmPuzzles::save(Common::WriteStream &stream) {
	writeHeader();

	return _file.saveStream(stream);
}

static byte sum(const Common::Array<byte> &data) {
	uint16 total = 0;

	for (uint i = kSummed; i < data.size(); i++)
		total += data[i];

	return total & 0xff;
}

static byte mixedSum(const Common::Array<byte> &data) {
	uint32 total = 0;

	for (uint i = kSummed; i < data.size(); i++)
		total += (uint32)data[i] * ((data[i] * 0x4c + 0x52) & 0xffff) + (i - kSummed);

	return total & 0xff;
}

void PalmPuzzles::readHeader() {
	const Common::Array<byte> &data = _file._entries[0].data;
	uint at = 0;

	while (at < data.size() && data[at]) {
		const byte tag = data[at++];
		uint length = 0;

		switch (tag) {
		case 'A':
			while (at + length < data.size() && data[at + length])
				length++;
			_author = Common::String((const char *)&data[at], length);
			at += length + 1;
			continue;
		case 'V':
		case '#':
		case '$':
		case 'F':
		case 'R':
		case 'D':
			length = 1;
			break;
		case 'L':
		case 'S':
			length = 2;
			break;
		case '&':
		case '*':
			length = 4;
			break;
		default:
			break;
		}

		if (!length || at + length > data.size()) {
			_valid = false;
			return;
		}

		uint32 value = 0;

		for (uint i = 0; i < length; i++)
			value = value << 8 | data[at++];

		switch (tag) {
		case 'V':
			_version = value;
			_valid = value == kDataVersion;
			break;
		case '#':
			_valid = value == sum(data);
			break;
		case '$':
			_valid = value == mixedSum(data);
			break;
		case 'F':
			_sequential = value;
			break;
		case 'R':
			_locked = value;
			break;
		case 'D':
			_free = value;
			break;
		case 'L':
			_unlocked = value;
			break;
		case 'S':
			_selected = value;
			break;
		case '&':
			_codes[0] = value;
			break;
		default:
			_codes[1] = value;
			break;
		}

		if (!_valid)
			return;
	}
}

void PalmPuzzles::writeHeader() {
	if (!_valid)
		return;

	Common::Array<byte> data;
	auto put = [&](byte tag, uint32 value, uint length) {
		data.push_back(tag);
		while (length--)
			data.push_back(value >> (8 * length));
	};

	put('V', kDataVersion, 1);
	put('$', 0, 1);
	put('L', _unlocked, 2);
	put('S', _selected, 2);
	data.push_back('A');
	for (uint i = 0; i < _author.size(); i++)
		data.push_back(_author[i]);
	data.push_back(0);
	put('F', _sequential, 1);
	put('R', _locked, 1);
	put('D', _free, 1);
	put('&', _codes[0], 4);
	put('*', _codes[1], 4);
	data.push_back(0);
	data[kSummed - 1] = mixedSum(data);

	if (_file._entries[0].data == data)
		return;

	_file._entries[0].data = data;
	_file._modified = palmTime();
	_file._modification++;
}

Common::String PalmPuzzles::puzzleName(uint puzzle) const {
	Common::String name;

	if (puzzle && puzzle < _file._entries.size()) {
		const Common::Array<byte> &data = _file._entries[puzzle].data;

		// It comes right after the version.
		if (data.size() > 2 && data[2] == 'N') {
			for (uint i = 3; i < data.size() && data[i]; i++)
				name += (char)data[i];
		}
	}

	return name;
}

void PalmPuzzles::insert(uint puzzle, const Common::Array<byte> *data) {
	static const char kEmptyPuzzle[] = "V\1N<new puzzle>";
	Common::PalmDatabase::Entry entry;

	if (data)
		entry.data = *data;
	else
		entry.data = Common::Array<byte>((const byte *)kEmptyPuzzle, sizeof(kEmptyPuzzle));

	// The number that the device knows it by.
	for (const auto &other : _file._entries)
		entry.uniqueId = MAX(entry.uniqueId, other.uniqueId);
	entry.uniqueId = (MAX(entry.uniqueId, _file._uniqueIdSeed) + 1) & 0xffffff;
	_file._uniqueIdSeed = entry.uniqueId;

	_file._entries.insert_at(CLIP<uint>(puzzle, 1, _file._entries.size()), entry);
}

void PalmPuzzles::remove(uint puzzle) {
	_file._entries.remove_at(puzzle);

	if (!size())
		insert(1);

	_selected = CLIP<uint>(_selected, 1, size());
}

// The memory

PalmMemory::PalmMemory(const Common::String &saveName) : _wasEditing(false), _saveName(saveName), _current(0), _new(true) {
}

int PalmMemory::find(const Common::String &name) const {
	for (uint i = 0; i < _sets.size(); i++) {
		if (_sets[i].name() == name)
			return i;
	}

	return -1;
}

static Common::String readName(Common::SeekableReadStream &stream) {
	Common::String name;
	uint length = stream.readByte();

	while (length-- && !stream.eos())
		name += (char)stream.readByte();

	return name;
}

static void writeName(Common::WriteStream &stream, const Common::String &name) {
	stream.writeByte(name.size());
	stream.write(name.c_str(), name.size());
}

bool PalmMemory::read() {
	Common::ScopedPtr<Common::InSaveFile> file(g_system->getSavefileManager()->openForLoading(_saveName));

	if (!file || file->readUint32BE() != kSaveTag || file->readByte() != kSaveVersion)
		return false;

	const Common::String chosen = readName(*file);

	_wasEditing = file->readByte();
	_unfinished.resize(file->readUint16BE());
	if (!_unfinished.empty())
		file->read(_unfinished.data(), _unfinished.size());

	for (uint count = file->readUint16BE(); count && !file->eos(); count--)
		_known.push_back(readName(*file));

	for (uint count = file->readUint16BE(); count && !file->eos(); count--) {
		const uint32 size = file->readUint32BE();

		if (file->eos() || size > file->size() - file->pos())
			break;

		Common::Array<byte> data(size);
		PalmPuzzles puzzles;

		file->read(data.data(), size);
		Common::MemoryReadStream stream(data.data(), size);

		if (puzzles.load(stream))
			_sets.push_back(puzzles);
	}

	if (file->err())
		warning("Could not read all of the puzzles from %s", _saveName.c_str());

	_new = false;
	sort(chosen);

	return true;
}

void PalmMemory::load(const Common::FSNode &folder) {
	const char *const kTutorial = "Tutorial Puzzles";
	Common::String chosen;

	_sets.clear();
	_known.clear();
	_unfinished.clear();
	_current = 0;

	if (read() && !_sets.empty())
		chosen = current().name();

	Common::SearchSet places;
	Common::ArchiveMemberList files;

	places.addDirectory("game", folder, 0, kFolderDepth, false);

	// If that is only the folder of the program, they are in one next to it.
	static const char *const kPlaces[] = {"Puzzles", "PuzzlePack"};
	Common::FSNode parent = folder;

	for (int level = 0; level < 2; level++) {
		parent = parent.getParent();
		for (uint i = 0; i < ARRAYSIZE(kPlaces); i++) {
			const Common::FSNode place = parent.getChild(kPlaces[i]);

			if (place.isDirectory())
				places.addDirectory(Common::String::format("%s%d", kPlaces[i], level), place, 0, 1, false);
		}
	}

	places.listMatchingMembers(files, "*.pdb", true);

	for (const auto &file : files) {
		Common::ScopedPtr<Common::SeekableReadStream> stream(file->createReadStream());
		PalmPuzzles puzzles;

		if (!stream || !puzzles.load(*stream))
			continue;

		if (Common::find(_known.begin(), _known.end(), puzzles.name()) != _known.end())
			continue;

		_known.push_back(puzzles.name());

		if (find(puzzles.name()) < 0)
			_sets.push_back(puzzles);
	}

	if (_sets.empty())
		create(kFirstSet);

	sort(chosen.empty() ? kTutorial : chosen);
}

/** They go by their names. */
void PalmMemory::sort(const Common::String &chosen) {
	Common::sort(_sets.begin(), _sets.end(), [](const PalmPuzzles &a, const PalmPuzzles &b) {
		return a.name().compareToIgnoreCase(b.name()) < 0;
	});

	_current = MAX(find(chosen), 0);
}

bool PalmMemory::save() {
	Common::ScopedPtr<Common::OutSaveFile> file(g_system->getSavefileManager()->openForSaving(_saveName));

	if (!file) {
		warning("Could not write %s", _saveName.c_str());
		return false;
	}

	file->writeUint32BE(kSaveTag);
	file->writeByte(kSaveVersion);
	writeName(*file, current().name());

	file->writeByte(_wasEditing);
	file->writeUint16BE(_unfinished.size());
	if (!_unfinished.empty())
		file->write(_unfinished.data(), _unfinished.size());

	file->writeUint16BE(_known.size());
	for (const auto &name : _known)
		writeName(*file, name);

	file->writeUint16BE(_sets.size());
	for (auto &puzzles : _sets) {
		Common::MemoryWriteStreamDynamic stream(DisposeAfterUse::YES);

		puzzles.save(stream);
		file->writeUint32BE(stream.size());
		file->write(stream.getData(), stream.size());
	}

	file->finalize();
	_new = false;

	return !file->err();
}

void PalmMemory::create(const Common::String &name) {
	PalmPuzzles puzzles;

	puzzles.create(name);
	_sets.push_back(puzzles);
	sort(name);
}

void PalmMemory::add(const PalmPuzzles &puzzles) {
	const Common::String chosen = current().name();

	_sets.push_back(puzzles);
	sort(chosen);
}

void PalmMemory::renameCurrent(const Common::String &name) {
	current().rename(name);
	sort(name);
}

void PalmMemory::removeCurrent() {
	_sets.remove_at(_current);

	if (_sets.empty())
		create(kFirstSet);

	_current = 0;
}

} // End of namespace Tim
