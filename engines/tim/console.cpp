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

#include "common/stream.h"
#include "common/str.h"
#include "common/util.h"
#include "graphics/surface.h"

#include "tim/console.h"
#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/level.h"
#include "tim/resource.h"
#include "tim/sound.h"
#include "tim/tim.h"

namespace Tim {

Console::Console(TimEngine *engine) : GUI::Debugger(), _engine(engine) {
	registerCmd("levels", WRAP_METHOD(Console, cmdListLevels));
	registerCmd("level", WRAP_METHOD(Console, cmdLevel));
	registerCmd("parts", WRAP_METHOD(Console, cmdParts));
	registerCmd("solution", WRAP_METHOD(Console, cmdSolution));
	registerCmd("archive", WRAP_METHOD(Console, cmdListArchive));
	registerCmd("bitmap", WRAP_METHOD(Console, cmdBitmap));
	registerCmd("sounds", WRAP_METHOD(Console, cmdSounds));
	registerCmd("playsound", WRAP_METHOD(Console, cmdPlaySound));
}

Console::~Console() {
}

bool Console::cmdListLevels(int argc, const char **argv) {
	const Common::StringArray &names = _engine->levelNames();

	for (uint i = 0; i < names.size(); i++)
		debugPrintf("%3d  %s\n", i, names[i].c_str());

	debugPrintf("%d puzzle(s)\n", (int)names.size());

	return true;
}

bool Console::cmdLevel(int argc, const char **argv) {
	if (argc != 2) {
		debugPrintf("Show a puzzle. Usage: level <index|name>\n");
		return true;
	}

	const Common::StringArray &names = _engine->levelNames();
	Common::String arg(argv[1]);
	uint index = names.size();

	if (Common::isDigit(arg[0])) {
		index = (uint)atoi(argv[1]);
	} else {
		for (uint i = 0; i < names.size(); i++) {
			if (names[i].equalsIgnoreCase(arg)) {
				index = i;
				break;
			}
		}
	}

	if (index >= names.size()) {
		debugPrintf("No such puzzle: %s\n", argv[1]);
		return true;
	}

	if (!_engine->showLevel(index)) {
		debugPrintf("Could not show %s\n", names[index].c_str());
		return true;
	}

	// Leave the debugger so the newly drawn puzzle is visible.
	return false;
}

bool Console::cmdParts(int argc, const char **argv) {
	const Level *level = _engine->level();

	if (!level) {
		debugPrintf("No puzzle is loaded\n");
		return true;
	}

	static const char *const placementNames[] = {"fixed", "loose", "bin"};

	debugPrintf("\"%s\": %s\n", level->title().c_str(), level->goal().c_str());
	debugPrintf("%-4s %-6s %-6s %-6s %-6s %s\n", "type", "look", "x", "y", "where", "size");

	const Common::Array<Part> &parts = level->parts();

	for (uint i = 0; i < parts.size(); i++) {
		const Part &part = parts[i];

		debugPrintf("%-4d %-6d %-6d %-6d %-6s %dx%d\n", part.type, part.appearance,
					part.x, part.y, placementNames[part.placement], part.width1, part.height1);
	}

	debugPrintf("%d part(s)\n", (int)parts.size());

	return true;
}

bool Console::cmdSolution(int argc, const char **argv) {
	const int placed = _engine->layOutShippedAnswer();

	if (!placed) {
		debugPrintf("Nothing was put down. The answer only goes out while the puzzle is "
					"being built, and only once.\n");
		return true;
	}

	debugPrintf("Put down %d of the puzzle's own pieces. Set it going to watch it.\n",
				placed);
	return false;
}

bool Console::cmdListArchive(int argc, const char **argv) {
	Common::ArchiveMemberList members;

	_engine->archive()->listMembers(members);

	for (Common::ArchiveMemberList::const_iterator it = members.begin(); it != members.end(); ++it)
		debugPrintf("%s\n", (*it)->getFileName().c_str());

	debugPrintf("%d entries\n", (int)members.size());

	return true;
}

bool Console::cmdSounds(int argc, const char **argv) {
	SoundBank &bank = _engine->sounds();
	const Common::Array<uint16> &ids = bank.ids();

	if (ids.empty()) {
		debugPrintf("The sound bank is empty\n");
		return true;
	}

	for (uint i = 0; i < ids.size(); i++) {
		const uint16 id = ids[i];
		uint32 size = 0;
		byte *data = bank.loadSound(id, size);

		debugPrintf("%5d  %-10s %-6s %6d bytes%s\n", id, bank.nameFor(id).c_str(),
					SoundBank::isMusic(id) ? "music" : "effect", size,
					data ? "" : "  (WOULD NOT UNPACK)");

		free(data);
	}

	debugPrintf("%d sound(s)\n", (int)ids.size());

	if (_engine->level())
		debugPrintf("this puzzle asks for track %d\n", _engine->level()->music());

	return true;
}

bool Console::cmdPlaySound(int argc, const char **argv) {
	if (argc != 2) {
		debugPrintf("Play a sound from the bank. Usage: playsound <number>\n");
		return true;
	}

	const uint16 id = (uint16)atoi(argv[1]);
	uint32 size = 0;
	byte *data = _engine->sounds().loadSound(id, size);

	if (!data) {
		debugPrintf("No sound numbered %d\n", id);
		return true;
	}

	free(data);

	_engine->playSound(id);

	debugPrintf("Playing %d, \"%s\"\n", id, _engine->sounds().nameFor(id).c_str());

	return false;
}

bool Console::cmdBitmap(int argc, const char **argv) {
	if (argc != 2) {
		debugPrintf("Report the sub-images of an artwork file. Usage: bitmap <name.bmp>\n");
		return true;
	}

	Common::SeekableReadStream *stream =
		_engine->archive()->createReadStreamForMember(Common::Path(argv[1]));

	if (!stream) {
		debugPrintf("No such entry: %s\n", argv[1]);
		return true;
	}

	Bitmap bitmap;
	const bool ok = bitmap.load(*stream, 0, &_engine->palette());

	delete stream;

	if (!ok) {
		debugPrintf("Could not decode %s\n", argv[1]);
		return true;
	}

	for (uint i = 0; i < bitmap.frameCount(); i++) {
		const Graphics::Surface *frame = bitmap.frame(i);

		debugPrintf("%3d  %dx%d\n", i, frame ? frame->w : 0, frame ? frame->h : 0);
	}

	debugPrintf("%d sub-image(s)\n", (int)bitmap.frameCount());

	return true;
}

} // End of namespace Tim
