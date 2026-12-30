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
#include "common/archive.h"
#include "common/file.h"
#include "common/savefile.h"
#include "common/serializer.h"
#include "common/system.h"
#include "common/translation.h"

#include "tim/gfx.h"
#include "tim/tim.h"

/*
 * Keeping how far the player has got, and the machines they have built.
 */

namespace Tim {

static const uint kSaveVersion = 2;
static const uint32 kSaveMagic = MKTAG('T', 'I', 'M', 'S');

/** More than any board could hold. */
static const uint kMostParts = 4096;

bool TimEngine::hasFeature(EngineFeature f) const {
	return f == kSupportsReturnToLauncher || f == kSupportsLoadingDuringRuntime
		|| f == kSupportsSavingDuringRuntime;
}

bool TimEngine::canLoadGameStateCurrently(Common::U32String *msg) {
	return true;
}

bool TimEngine::canSaveGameStateCurrently(Common::U32String *msg) {
	return _view != kViewIntro && _level;
}

static void syncPart(Common::Serializer &s, Part &part) {
	s.syncAsUint16LE(part.type);
	s.syncAsUint16LE(part.flags1);
	s.syncAsUint16LE(part.flags2);
	s.syncAsUint16LE(part.flags3);
	s.syncAsUint16LE(part.appearance);
	s.syncAsSint16LE(part.width1);
	s.syncAsSint16LE(part.height1);
	s.syncAsUint16LE(part.unknownA);
	s.syncAsUint16LE(part.unknownB);
	s.syncAsSint16LE(part.width2);
	s.syncAsSint16LE(part.height2);
	s.syncAsSint16LE(part.x);
	s.syncAsSint16LE(part.y);
	s.syncAsUint16LE(part.behavior);
	s.syncAsByte(part.beltAnchorX);
	s.syncAsByte(part.beltAnchorY);
	s.syncAsUint16LE(part.beltAnchorSize);
	s.syncAsSint16LE(part.linkA);
	s.syncAsSint16LE(part.linkB);
	s.syncAsByte(part.ropeAnchorX);
	s.syncAsByte(part.ropeAnchorY);
	s.syncAsByte(part.ropeAnchorX2);
	s.syncAsByte(part.ropeAnchorY2);
	s.syncAsByte(part.ropeSlotA);
	s.syncAsByte(part.ropeSlotB);
	s.syncAsSint16LE(part.plugA);
	s.syncAsSint16LE(part.plugB);
	s.syncAsSint16LE(part.ropeNeighbourA);
	s.syncAsSint16LE(part.ropeNeighbourB);
	s.syncAsSint16LE(part.connected1);
	s.syncAsSint16LE(part.connected2);

	byte placement = part.placement;

	s.syncAsByte(placement);
	part.placement = placement <= kPlacementBin ? (PartPlacement)placement : kPlacementFixed;

	s.syncAsSint16LE(part.binSlot);
}

/** What a saved game has besides the parts. */
struct SavedGame {
	Common::String puzzle; ///< the file of it
	byte freeform;
	int16 airPressure, gravity;
	uint16 music;
	uint32 unlocked, score;
	uint32 points[2];
	int32 turns[2];
	uint32 placedFirst, numParts, numKinds;

	void sync(Common::Serializer &s) {
		s.syncString(puzzle);
		s.syncAsByte(freeform);
		s.syncAsSint16LE(airPressure);
		s.syncAsSint16LE(gravity);
		s.syncAsUint16LE(music);
		s.syncAsUint32LE(unlocked);
		s.syncAsUint32LE(score);

		for (uint i = 0; i < 2; i++) {
			s.syncAsUint32LE(points[i]);
			s.syncAsSint32LE(turns[i]);
		}

		s.syncAsUint32LE(placedFirst);
		s.syncAsUint32LE(numParts);
		s.syncAsUint32LE(numKinds);
	}
};

Common::Error TimEngine::saveGameStream(Common::WriteStream *stream, bool isAutosave) {
	Common::Serializer s(nullptr, stream);
	SavedGame game;

	// What is in hand is as good as back where it was.
	Common::Array<Part> parts = _parts;

	if (_drag == kDragMove && _dragPart >= 0 && _dragPart < (int)parts.size()) {
		parts[_dragPart].x = (int16)_dragFromX;
		parts[_dragPart].y = (int16)_dragFromY;
	}

	game.puzzle = _levelNames[_levelIndex];
	game.freeform = _freeform;
	game.airPressure = _level->airPressure();
	game.gravity = _level->gravity();
	game.music = _level->music();
	game.unlocked = _unlocked;
	game.score = _score;
	game.placedFirst = _placedFirst;
	game.numParts = parts.size();
	game.numKinds = _bin.size();

	for (uint i = 0; i < 2; i++) {
		game.points[i] = _bonus[i].points;
		game.turns[i] = _bonus[i].turn;
	}

	stream->writeUint32BE(kSaveMagic);
	s.syncVersion(kSaveVersion);
	game.sync(s);

	for (uint i = 0; i < parts.size(); i++)
		syncPart(s, parts[i]);

	for (uint i = 0; i < _bin.size(); i++)
		stream->writeUint32LE(_bin[i].count);

	// The bin of a machine of one's own may have anything in it.
	if (_freeform) {
		Common::String goal = _level->goal();
		byte ownBin = _ownBin;

		s.syncString(goal);
		s.syncAsByte(ownBin);

		for (uint i = 0; i < _bin.size(); i++)
			syncPart(s, _bin[i].part);
	}

	return stream->err() ? Common::kWritingFailed : Common::kNoError;
}

Common::Error TimEngine::loadGameStream(Common::SeekableReadStream *stream) {
	Common::Serializer s(stream, nullptr);
	SavedGame game;

	if (stream->readUint32BE() != kSaveMagic || !s.syncVersion(kSaveVersion))
		return Common::Error(Common::kReadingFailed, _s("This game was saved by a newer version"));

	game.sync(s);

	uint index = 0;

	while (index < _levelNames.size() && !_levelNames[index].equalsIgnoreCase(game.puzzle))
		index++;

	if (stream->err() || stream->eos() || index == _levelNames.size() || game.numParts > kMostParts
		|| game.placedFirst > game.numParts)
		return Common::kReadingFailed;

	Common::Array<Part> parts;
	Common::Array<uint32> counts;

	parts.resize(game.numParts);

	for (uint i = 0; i < parts.size(); i++) {
		syncPart(s, parts[i]);

		if (!parts[i].makesSense(parts.size()))
			return Common::kReadingFailed;
	}

	for (uint i = 0; i < game.numKinds && !stream->eos(); i++)
		counts.push_back(stream->readUint32LE());

	Common::Array<Part> kinds;
	Common::String goal;
	byte ownBin = false;

	if (game.freeform && s.getVersion() >= 2) {
		s.syncString(goal);
		s.syncAsByte(ownBin);

		for (uint i = 0; i < counts.size() && !stream->eos(); i++) {
			kinds.push_back(Part());
			syncPart(s, kinds.back());

			if (!kinds.back().makesSense(0))
				return Common::kReadingFailed;
		}
	}

	if (stream->err() || stream->eos())
		return Common::kReadingFailed;

	if (_view == kViewIntro)
		endIntro();

	if (!showLevel(index))
		return Common::kReadingFailed;

	if (game.freeform) {
		enterFreeform();
		_level->setAirPressure(game.airPressure);
		_level->setGravity(game.gravity);
		_level->setMusic(game.music);
		_level->setGoal(goal);
		_ownBin = ownBin != 0;
		playLevelMusic();

		for (uint i = _bin.size(); i < kinds.size(); i++)
			slotFor(kinds[i]);
	}

	if (counts.size() != _bin.size())
		return Common::kReadingFailed;

	for (uint i = 0; i < _bin.size(); i++)
		_bin[i].count = counts[i];

	_parts = parts;
	_placedFirst = game.placedFirst;
	_score = game.score;
	unlock(MIN<uint>(game.unlocked, _levelNames.size() - 1));

	for (uint i = 0; i < 2; i++) {
		_bonus[i].points = game.points[i];
		_bonus[i].turn = CLIP<int32>(game.turns[i], -kDigitHeight, kDigitHeight);
	}

	setView(kViewBoard);

	return Common::kNoError;
}

// --- machines ---------------------------------------------------------------

static const char *const kMachineEnding = ".TIM";

/** Whether a name will do for a file, anywhere. */
static bool isFileName(const Common::String &name) {
	for (uint i = 0; i < name.size(); i++) {
		if (!Common::isAlnum(name[i]) && name[i] != '_' && name[i] != '-' && name[i] != '.')
			return false;
	}

	return !name.empty() && name[0] != '.';
}

Common::String TimEngine::machineFile(const Common::String &name) const {
	// Along with the saved games, so with the name of this one before it.
	Common::String file = _targetName + "-" + name;

	file.toLowercase();
	return file;
}

void TimEngine::listMachines() {
	const Common::String prefix = machineFile("");
	const Common::StringArray own = _saveFileMan->listSavefiles(prefix + "*.tim");

	_machines.clear();

	for (uint i = 0; i < own.size(); i++) {
		Common::String name = own[i].substr(prefix.size());

		name.toUppercase();
		_machines.push_back(name);
	}

	// The game comes with some, and anything saved by the original is there too.
	if (!_saving) {
		Common::ArchiveMemberList members;

		SearchMan.listMatchingMembers(members, "*.TIM");

		for (Common::ArchiveMemberList::const_iterator it = members.begin(); it != members.end(); ++it) {
			Common::String name = (*it)->getFileName();

			name.toUppercase();

			if (Common::find(_machines.begin(), _machines.end(), name) == _machines.end())
				_machines.push_back(name);
		}
	}

	Common::sort(_machines.begin(), _machines.end());
}

void TimEngine::acceptFile() {
	if (_typed.empty())
		return;

	if (!_typed.contains('.'))
		_typed += kMachineEnding;

	if (!_saving) {
		loadMachineFile(_typed);
		return;
	}

	if (!isFileName(_typed) || !_typed.hasSuffixIgnoreCase(kMachineEnding))
		tell("FILE ERROR", "Unable to open that file for saving.");
	else if (Common::find(_machines.begin(), _machines.end(), _typed) != _machines.end())
		ask(kAskOverwrite, "OVERWRITE FILE", "File already exists.  Do you want to overwrite it?");
	else
		saveMachineFile(_typed);
}

void TimEngine::loadMachineFile(const Common::String &name) {
	Common::SeekableReadStream *stream = nullptr;

	if (isFileName(name))
		stream = _saveFileMan->openForLoading(machineFile(name));

	if (!stream && isFileName(name)) {
		Common::File *const file = new Common::File();

		if (file->open(Common::Path(name)))
			stream = file;
		else
			delete file;
	}

	if (!stream) {
		tell("FILE ERROR", "Unable to open that file for loading.");
		return;
	}

	Level *const machine = new Level();
	const bool ok = machine->loadMachine(*stream);

	delete stream;

	if (!ok) {
		delete machine;
		tell("WRONG FORMAT", "That file has not been saved in 'The Incredible Machine' format.");
		return;
	}

	delete _level;
	_level = machine;
	_renderer->setOrigin(_level->originX(), _level->originY());

	// All of it is the player's.
	emptyHands();
	layOutLevel();
	_ownBin = _level->ownBin();

	if (_ownBin)
		clearBin();

	for (uint i = 0; i < _level->parts().size(); i++) {
		const Part &part = _level->parts()[i];

		if (part.placement == kPlacementBin) {
			_bin[slotFor(part)].count++;
		} else {
			_parts.push_back(part);
			_parts.back().binSlot = -1;
		}
	}

	_placedFirst = 0;
	playLevelMusic();
	setView(kViewPanel);
}

void TimEngine::saveMachineFile(const Common::String &name) {
	// As it is, for the original to be able to read it.
	Common::OutSaveFile *const file = _saveFileMan->openForSaving(machineFile(name), false);

	if (!file) {
		tell("FILE ERROR", "Unable to open that file for saving.");
		return;
	}

	Common::Array<Part> bin;

	for (uint i = 0; i < _bin.size(); i++) {
		for (uint k = 0; k < _bin[i].count; k++)
			bin.push_back(_bin[i].part);
	}

	_level->saveMachine(*file, _parts, _evenMore, _ownBin ? &bin : nullptr);
	file->finalize();

	const bool ok = !file->err();

	delete file;

	if (ok)
		setView(kViewPanel);
	else
		tell("FILE ERROR", "Unable to open that file for saving.");
}

} // End of namespace Tim
