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

#include "audio/audiostream.h"
#include "audio/decoders/raw.h"
#include "audio/decoders/wave.h"

#include "common/config-manager.h"
#include "common/events.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/memstream.h"
#include "common/savefile.h"
#include "common/system.h"

#include "engines/util.h"

#include "graphics/cursorman.h"
#include "graphics/paletteman.h"

#include "tim/detection.h"
#include "tim/font.h"
#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/later.h"
#include "tim/resource.h"

/*
 * The Incredible Machine 2: what all of its screens need.
 */

namespace Tim {

/** The first puzzle of each category, and how many there are. */
static const uint kFirstPuzzles[] = {0, 40, 66, 96, 127, 156, 206};
static const char *const kPuzzleNames[] = {"TLEV", "ELEV", "MLEV", "HLEV", "RLEV", "HH"};

/** How long the pointer has to stay for there to be something said about it. */
static const uint32 kTipDelay = 600;

/** The files that are written. */
static const uint32 kPlayersMagic = MKTAG('T', 'I', 'M', 'P');
static const uint32 kMachineMagic = MKTAG('T', 'I', 'M', 'W');
static const byte kFilesVersion = 1;
/** A button that is held for no longer than this is just clicked. */
static const uint kClickFrames = 2;

/** The colours of the bar that moves the board on a screen that is held upright. */
static const byte kTallDark = 1;
static const byte kTallLight = 14;
static const uint kMostPlayers = 1000;
static const uint kLargestMachine = 0x40000;

Player::Player() : preferences(kPrefersAmbient | kPrefersScenery | kPrefersBackground), music(true), effects(true), puzzle(0) {
	puzzles.resize(kFirstPuzzles[kPuzzleCategories]);

	for (uint i = 0; i < puzzles.size(); i++)
		puzzles[i] = kPuzzleNew;
}

LaterEngine::LaterEngine(OSystem *syst, const TimGameDescription *desc) : Engine(syst), _gameDescription(desc),
	_archive(nullptr), _renderer(nullptr), _toolkit(nullptr), _tall(nullptr), _carrying(false), _transparentColor(0), _random("tim"), _nextFrame(0),
	_pointer(-1), _plainPointer(kPointerPlain), _tipSince(0), _noiseRank(0), _music(0), _player(0), _machine(nullptr), _hasLoaded(false), _tour(nullptr), _tourOver(false), _tourFlags(0), _tourHeld(false), _framesDown(0) {
}

LaterEngine::~LaterEngine() {
	_screen.free();
	_shown.free();
	delete _tall;
	delete _toolkit;
	delete _renderer;

	if (_archive)
		SearchMan.remove("tim-archive");

	delete _archive;
}

bool LaterEngine::hasFeature(EngineFeature f) const {
	return f == kSupportsReturnToLauncher || f == kSupportsLoadingDuringRuntime || f == kSupportsSavingDuringRuntime;
}

bool LaterEngine::loadPalette() {
	const bool full = isForWindows();
	Common::SeekableReadStream *const stream = _archive->createReadStreamForMember(Common::Path(full ? "TIM.PAL" : "TIM2.PAL"));
	int transparent = -1;

	if (!stream)
		return false;

	const bool ok = Tim::loadPalette(*stream, _palette, transparent);

	delete stream;
	_transparentColor = transparent >= 0 ? transparent : 0;

	// With 256 colours, those that there were with sixteen come after the ones
	// of the system. Nothing uses the latter, so have them where they were.
	if (ok && full) {
		_palette.set(0, 0, 0, 0);

		for (uint i = 1; i < 16; i++) {
			byte r, g, b;

			_palette.get(i + 15, r, g, b);
			_palette.set(i, r, g, b);
		}
	}

	return ok;
}

bool LaterEngine::isForWindows() const {
	return _gameDescription->gameId >= GID_TIM3;
}

bool LaterEngine::openArchive() {
	if (_gameDescription->gameId != GID_CONTRAPTIONS)
		return _archive->open(Common::Path("RESOURCE.MAP"));

	static const char *const needed[] = {"System.tbv", "Levels.tbv", "Parts.tbv"};
	static const char *const others[] = {"Interfaces.tbv", "Sounds.tbv", "Music.tbv", "Voice.tbv", "Intro.tbv"};

	SearchMan.addSubDirectoryMatching(Common::FSNode(ConfMan.getPath("path")), "Files");

	for (uint i = 0; i < ARRAYSIZE(needed); i++) {
		if (!_archive->addVolume(Common::Path(needed[i])))
			return false;
	}

	// Not everything has to be installed.
	for (uint i = 0; i < ARRAYSIZE(others); i++) {
		if (Common::File::exists(Common::Path(others[i])))
			_archive->addVolume(Common::Path(others[i]));
	}

	return true;
}

bool LaterEngine::open() {
	_archive = new TimArchive();

	if (!openArchive()) {
		delete _archive;
		_archive = nullptr;
		return false;
	}

	SearchMan.add("tim-archive", _archive, 0, false);

	if (!loadPalette() || !_kinds.load(*_archive, isForWindows()))
		return false;

	_renderer = new Renderer(*_archive, _transparentColor);
	_renderer->setOrigin(0, 0);
	_renderer->setPalette(&_palette);

	// What it has for its screens is nothing like that of the others.
	if (_gameDescription->gameId == GID_CONTRAPTIONS)
		return true;

	_toolkit = new Toolkit(*_archive, *_renderer);
	_tall = new TallScreen(_toolkit->touch(), kScreenWidth, kScreenHeight);

	return _toolkit->load();
}

Common::Error LaterEngine::run() {
	if (_gameDescription->gameId != GID_CONTRAPTIONS)
		initGraphics(kScreenWidth, kScreenHeight);

	if (!open())
		return Common::Error(Common::kReadingFailed, "Could not read the game's files");

	if (_gameDescription->gameId == GID_CONTRAPTIONS)
		return Common::Error(Common::kUnsupportedGameidError, "There are no screens for it yet");

	g_system->getPaletteManager()->setPalette(_palette);
	_screen.create(kScreenWidth, kScreenHeight, Graphics::PixelFormat::createFormatCLUT8());
	_shown.create(kScreenWidth, kScreenHeight, Graphics::PixelFormat::createFormatCLUT8());

	// It can be played without a sound.
	if (!isForWindows())
		_sounds.open(*_archive, "TIM2.SX");

	_sound.open(isForWindows());
	syncSoundSettings();

	loadPlayers();
	setPointer(kPointerPlain);
	CursorMan.showMouse(true);
	_nextFrame = g_system->getMillis();

	const int slot = ConfMan.hasKey("save_slot") ? ConfMan.getInt("save_slot") : -1;

	if (slot >= 0)
		loadGameState(slot);

	runMenu();
	savePlayers();

	return Common::kNoError;
}

void LaterEngine::syncSoundSettings() {
	Engine::syncSoundSettings();
	_sound.syncVolume();
}

// Showing things, and what the player does

bool LaterEngine::frame(uint ticks) {
	_input.pressed = _input.released = _input.copied = false;
	_input.keys.clear();

	const Graphics::Surface *shown = &_screen;

	if (!_tip.empty() && g_system->getMillis() - _tipSince >= kTipDelay && !_input.down && !_toolkit->touch()) {
		_shown.copyRectToSurface(_screen, 0, 0, Common::Rect(kScreenWidth, kScreenHeight));
		drawTip();
		shown = &_shown;
	}

	_tall->show(*shown, kTallDark, kTallLight);
	_tip.clear();

	const uint32 length = ticks * 1000 / 60;
	const uint32 start = g_system->getMillis();

	// Keep to the pace, but do not try to make up for a long stop.
	_nextFrame += length;

	if (_nextFrame < start || _nextFrame > start + length)
		_nextFrame = _nextFrame < start && start - _nextFrame < length ? start : start + length;

	bool waiting = true;

	while (waiting) {
		Common::Event event;

		// A click that is over within a frame takes two, so that it is seen.
		while (!(_input.pressed || _input.released) && g_system->getEventManager()->pollEvent(event)) {
			if (!_tall->translate(event, _carrying || _input.down))
				continue;

			switch (event.type) {
			case Common::EVENT_MOUSEMOVE:
				_input.mouse = event.mouse;
				break;

			case Common::EVENT_LBUTTONDOWN:
				_input.mouse = event.mouse;
				_input.down = _input.pressed = true;
				break;

			case Common::EVENT_LBUTTONUP:
				_input.mouse = event.mouse;
				_input.down = false;
				_input.released = true;
				break;

			case Common::EVENT_RBUTTONDOWN:
				_input.mouse = event.mouse;
				_input.copied = true;
				break;

			case Common::EVENT_KEYDOWN:
				_input.keys.push_back(event.kbd);
				break;

			default:
				break;
			}
		}

		const uint32 now = g_system->getMillis();

		g_system->updateScreen();

		if (now < _nextFrame)
			g_system->delayMillis(MIN<uint32>(_nextFrame - now, 10));
		else
			waiting = false;
	}

	if (_carrying)
		_tall->carry(_input.mouse);

	_framesDown = _input.down ? _framesDown + 1 : 0;
	_input.held = _framesDown > kClickFrames;

	if (_tour)
		readTour();

	return !isOver();
}

bool Repeater::step(const Input &input, bool &over) {
	static const uint kStepsToAct = 3;

	over = false;

	if (++_steps < kStepsToAct)
		return false;

	if (input.held) {
		_steps = 1;
		return true;
	}

	over = !input.down;
	_steps--;
	return over;
}

void LaterEngine::readTour() {
	/** What has changed since the last time, each with its value. */
	enum {
		kTourButton = 1,
		kTourOtherButton = 2,
		kTourX = 4,
		kTourY = 8,
		kTourClickX = 0x10,
		kTourClickY = 0x20,
		kTourKey = 0x40,
		kTourShift = 0x80,
		kTourAtGoal = 0x100 ///< with nothing after it: it is all from the top of the goal
	};

	// Whoever wants to do something themselves can.
	const bool stopped = _input.pressed || !_input.keys.empty();
	const uint16 what = _tour->readUint16LE();

	_input.pressed = _input.released = _input.copied = false;
	_input.held = _tourHeld;
	_input.keys.clear();

	if (stopped || _tour->eos()) {
		_tourOver = true;
		return;
	}

	static const uint16 kDown = 1, kPressed = 2, kPressedAgain = 4, kHeld = 8;

	if (what & kTourButton) {
		const uint16 button = _tour->readUint16LE();
		const bool down = (button & kDown) != 0;

		_input.pressed = (button & (kPressed | kPressedAgain)) != 0;
		_input.held = down && (button & kHeld) != 0;
		_input.released = !down && _input.down;
		_tourHeld = _input.held;
		_input.down = down;
	}

	if (what & kTourOtherButton)
		_input.copied = (_tour->readUint16LE() & kPressed) != 0;

	if (what & kTourX)
		_tourMouse.x = _tour->readSint16LE();

	if (what & kTourY)
		_tourMouse.y = _tour->readSint16LE();

	if (what & kTourClickX)
		_tourClick.x = _tour->readSint16LE();

	if (what & kTourClickY)
		_tourClick.y = _tour->readSint16LE();

	const uint16 key = what & kTourKey ? _tour->readUint16LE() : 0;

	if (what & kTourShift) {
		static const uint16 kControl = 1, kShift = 4;
		const uint16 held = _tour->readUint16LE();

		_tourFlags = (held & kControl ? Common::KBD_CTRL : 0) | (held & kShift ? Common::KBD_SHIFT : 0);
	}

	if (key) {
		// With some others held, the top bit is set.
		const byte ascii = key & 0x7f;

		if (ascii)
			_input.keys.push_back(Common::KeyState((Common::KeyCode)(ascii >= 'A' && ascii <= 'Z' ? ascii + 'a' - 'A' : ascii), ascii, _tourFlags));
	}

	// What was pressed is pressed, even if it was left at once.
	const int top = what & kTourAtGoal ? kGoalTop : 0;

	_input.mouse = _input.pressed || _input.released ? _tourClick : _tourMouse;
	_input.mouse.y += top;
	_input.after = _input.pressed ? _input.mouse : Common::Point(_tourMouse.x, _tourMouse.y + top);

	const Common::Point shown = _tall->follow(Common::Point(_tourMouse.x, _tourMouse.y + top));

	g_system->warpMouse(shown.x, shown.y);
}

void LaterEngine::playTour(uint tour) {
	static const uint32 kHeaderSize = 6;

	if (_tour)
		return;

	_tour = _archive->createReadStreamForMember(Common::Path(Common::String::format("TOUR%u.REC", tour)));

	if (!_tour)
		return;

	const uint before = _player;

	// Whoever shows it is somebody who has not played yet.
	Player guide;

	guide.puzzles.resize(puzzleCount());
	_players.push_back(guide);
	_player = _players.size() - 1;

	_tour->seek(kHeaderSize);
	_tour->skip(4);
	_tourMouse.x = _tour->readSint16LE();
	_tourMouse.y = _tour->readSint16LE();
	_tourClick = _tourMouse;
	_tourFlags = 0;
	_tourHeld = false;
	_input = Input();

	runMenu(false);

	delete _tour;
	_tour = nullptr;
	_tourOver = false;
	_input = Input();
	_players.pop_back();
	_player = before;
}

void LaterEngine::setPointer(uint pointer) {
	if (pointer == kPointerPlain)
		pointer = _plainPointer;

	if (_pointer == (int)pointer)
		return;

	const Graphics::Surface *const picture = _renderer->picture("CURSORS.BMP", pointer);
	int x = 0;
	int y = 0;

	if (!picture)
		return;

	sscanf(_toolkit->text("CURSOR.RES", pointer + 1).c_str(), "%d,%d", &x, &y);
	CursorMan.replaceCursor(*picture, x, y, _transparentColor);
	_pointer = pointer;
}

void LaterEngine::setTip(const Common::String &tip) {
	static Common::Point was;

	if (was != _input.mouse || _input.down)
		_tipSince = g_system->getMillis();

	was = _input.mouse;
	_tip = tip;
}

void LaterEngine::drawTip() {
	static const uint kFont = 2;
	static const int kWidest = 86;
	static const int kTail = 13;
	static const int kEdges = 14;

	const bool atLeft = _input.mouse.x > kScreenWidth - 120;
	const Graphics::Surface *const picture = _renderer->picture("DESCRIPT.BMP", atLeft ? 0 : 1);
	Common::StringArray lines;
	TextStyle style;
	int widest = 0;

	if (!picture)
		return;

	style.font = kFont;
	_toolkit->breakText(_tip, kWidest, kFont, lines);

	for (uint i = 0; i < lines.size(); i++)
		widest = MAX(widest, _toolkit->font(kFont).getStringWidth(lines[i]));

	const int body = MAX(widest + kEdges, 40);
	const int width = body + kTail;
	const int x = atLeft ? _input.mouse.x - 6 - width : _input.mouse.x + 6;
	const int y = CLIP<int>(_input.mouse.y - 7, 0, kScreenHeight - picture->h);

	// The middle of it goes as far as the words do.
	for (int i = 0; i < width; i++) {
		const int middle = picture->w / 2;
		const int from = i < middle && i < width / 2 ? i : width - i <= picture->w - middle ? picture->w - (width - i) : middle;

		for (int k = 0; k < picture->h; k++) {
			const byte color = *(const byte *)picture->getBasePtr(from, k);

			if (color != _transparentColor && x + i >= 0 && x + i < kScreenWidth)
				*(byte *)_shown.getBasePtr(x + i, y + k) = color;
		}
	}

	const int left = atLeft ? x : x + kTail;

	_toolkit->drawText(_shown, _tip, Common::Rect(left, y, left + body, y + picture->h - 1), style);
}

bool LaterEngine::hasTours() const {
	return _gameDescription->gameId != GID_TIM3;
}

Common::String LaterEngine::description(const char *file, uint number) {
	const Common::StringArray &lines = _toolkit->lines(file);

	for (uint i = 0; i < lines.size(); i++) {
		if (lines[i].empty() || !Common::isDigit(lines[i][0]) || atoi(lines[i].c_str()) != (int)number)
			continue;

		const char *text = lines[i].c_str();

		while (Common::isDigit(*text))
			text++;

		while (*text && (*text == ' ' || *text == '\t' || strchr("@!&*%$", *text)))
			text++;

		return text;
	}

	return "";
}

// Sounds

/** The noises there are, those that matter the least first. The rest matter less than any. */
static const uint16 kNoiseRanks[] = {
	0, 3707, 3706, 3006, 3033, 3032, 3029, 3019, 3754, 3654, 3254, 3212, 3206, 3200, 3108, 3090,
	3089, 3117, 3067, 3042, 3031, 3016, 3012, 3454, 3306, 3237, 3231, 3139, 3137, 3088, 3078, 3075,
	3073, 3066, 3063, 3055, 3054, 3037, 3025, 3022, 3021, 3015, 3013, 3003, 3354, 3236, 3312, 3136,
	3116, 3081, 3077, 3070, 3036, 3554, 3337, 3261, 3080, 3061, 3058, 3035, 3004, 3027, 3018, 3211
};

void LaterEngine::playSound(uint id) {
	static const uint kRate = 11025;

	if (!player().effects)
		return;

	uint rank = ARRAYSIZE(kNoiseRanks) - 1;

	while (rank && kNoiseRanks[rank] != id)
		rank--;

	// There is only one at a time, and it is only cut short by one that
	// matters as much.
	if (rank < _noiseRank && _mixer->isSoundHandleActive(_noise))
		return;

	const bool wave = isForWindows();
	Common::SeekableReadStream *const file = _archive->createReadStreamForMember(Common::Path(Common::String::format(wave ? "SX_%04u.WAV" : "SX_%04u.RAW", id)));
	Audio::AudioStream *noise = nullptr;

	if (file && wave)
		noise = Audio::makeWAVStream(file, DisposeAfterUse::YES);
	else if (file)
		noise = Audio::makeRawStream(file, kRate, Audio::FLAG_UNSIGNED);

	if (!noise) {
		warning("LaterEngine: there is no sound %u", id);
		return;
	}

	_mixer->stopHandle(_noise);
	_mixer->playStream(Audio::Mixer::kSFXSoundType, &_noise, noise);
	_noiseRank = rank;
}

void LaterEngine::playMusic(uint id, bool again) {
	if (id == _music && !again && _sound.isMusicPlaying())
		return;

	_music = id;
	_sound.stopMusic();

	if (!player().music)
		return;

	uint32 size = 0;
	byte *data = nullptr;

	if (_gameDescription->gameId == GID_TIM3) {
		// Here each tune has a file to itself.
		Common::SeekableReadStream *const file = _archive->createReadStreamForMember(Common::Path(Common::String::format("SX_%04u.HMI", id)));

		if (file && (data = (byte *)malloc(file->size())))
			size = file->read(data, file->size());

		delete file;
	} else {
		data = _sounds.loadSound(id, size);
	}

	if (data)
		_sound.playMusic(data, size);

	free(data);
}

// The players, and how far they have got

void LaterEngine::loadPlayers() {
	Common::InSaveFile *const file = _saveFileMan->openForLoading(_targetName + ".players");

	_players.clear();
	_player = 0;

	if (file && file->readUint32BE() == kPlayersMagic && file->readByte() == kFilesVersion) {
		const uint last = file->readUint16LE();
		const uint count = file->readUint16LE();

		for (uint i = 0; i < count && i < kMostPlayers && !file->eos(); i++) {
			Player player;

			player.name = file->readString();
			player.preferences = file->readUint16LE();
			player.music = file->readByte() != 0;
			player.effects = file->readByte() != 0;
			player.puzzle = MIN<uint>(file->readUint16LE(), puzzleCount() - 1);

			for (uint k = 0; k < player.puzzles.size(); k++)
				player.puzzles[k] = file->readByte();

			if (!file->err() && !file->eos())
				_players.push_back(player);
		}

		_player = last < _players.size() ? last : 0;
	}

	delete file;

	if (_players.empty()) {
		_players.push_back(Player());
		_players[0].name = _toolkit->text("SYSTEM.RES", 4);
	}
}

void LaterEngine::savePlayers() {
	// Whoever shows a tour is nobody to remember.
	if (_tour)
		return;

	Common::OutSaveFile *const file = _saveFileMan->openForSaving(_targetName + ".players");

	if (!file)
		return;

	file->writeUint32BE(kPlayersMagic);
	file->writeByte(kFilesVersion);
	file->writeUint16LE(_player);
	file->writeUint16LE(_players.size());

	for (uint i = 0; i < _players.size(); i++) {
		const Player &player = _players[i];

		file->writeString(player.name);
		file->writeByte(0);
		file->writeUint16LE(player.preferences);
		file->writeByte(player.music);
		file->writeByte(player.effects);
		file->writeUint16LE(player.puzzle);

		for (uint k = 0; k < player.puzzles.size(); k++)
			file->writeByte(player.puzzles[k]);
	}

	file->finalize();
	delete file;
}

void LaterEngine::signIn(const Common::String &name) {
	for (uint i = 0; i < _players.size(); i++) {
		if (_players[i].name.equalsIgnoreCase(name)) {
			_player = i;
			savePlayers();
			return;
		}
	}

	Player player;

	player.name = name;
	_player = _players.size();
	_players.push_back(player);
	savePlayers();
}

// The puzzles

uint LaterEngine::firstPuzzle(uint category) {
	return kFirstPuzzles[MIN<uint>(category, kPuzzleCategories)];
}

uint LaterEngine::categoryOf(uint puzzle) {
	uint category = 0;

	while (category + 1 < kPuzzleCategories && kFirstPuzzles[category + 1] <= puzzle)
		category++;

	return category;
}

Common::String LaterEngine::puzzleFile(uint puzzle) {
	const uint category = categoryOf(puzzle);

	return Common::String::format("%s%u.LEV", kPuzzleNames[category], puzzle - kFirstPuzzles[category] + 1);
}

bool LaterEngine::loadPuzzle(uint puzzle, Level &level) {
	Common::SeekableReadStream *const stream = _archive->createReadStreamForMember(Common::Path(puzzleFile(puzzle)));
	const bool ok = stream && level.load(*stream);

	delete stream;

	return ok;
}

uint LaterEngine::nextPuzzle(uint category, uint from) {
	const Common::Array<byte> &states = player().puzzles;
	const uint first = firstPuzzle(category);
	const uint end = firstPuzzle(category + 1);

	from = CLIP(from, first, end - 1);

	// On from there first, and then from the start.
	for (uint i = from; i < end; i++) {
		if (states[i] == kPuzzleNew)
			return i;
	}

	for (uint i = first; i < from; i++) {
		if (states[i] == kPuzzleNew)
			return i;
	}

	// Then in all the others, and those that were left for later at last.
	const uint all = firstPuzzle(kTwoPlayerPuzzles);

	for (uint i = 0; i < all; i++) {
		if (states[i] == kPuzzleNew)
			return i;
	}

	for (uint i = 1; i <= all; i++) {
		if (states[(from + i) % all] == kPuzzleSkipped)
			return (from + i) % all;
	}

	return (from + 1) % all;
}

// Machines that somebody built, which are what a saved game has

bool LaterEngine::canLoadGameStateCurrently(Common::U32String *msg) {
	return true;
}

bool LaterEngine::canSaveGameStateCurrently(Common::U32String *msg) {
	return _machine != nullptr;
}

Common::Error LaterEngine::saveGameStream(Common::WriteStream *stream, bool isAutosave) {
	if (!_machine)
		return Common::kWritingFailed;

	stream->writeUint32BE(kMachineMagic);
	stream->writeByte(kFilesVersion);
	stream->writeUint32LE(_machine->size());
	stream->write(_machine->getData(), _machine->size());

	return stream->err() ? Common::kWritingFailed : Common::kNoError;
}

bool LaterEngine::readMachine(Common::SeekableReadStream &stream, Level &level) {
	if (stream.readUint32BE() != kMachineMagic || stream.readByte() != kFilesVersion)
		return false;

	const uint32 size = stream.readUint32LE();

	if (size > kLargestMachine)
		return false;

	Common::SeekableReadStream *const machine = stream.readStream(size);
	const bool ok = machine && level.load(*machine);

	delete machine;

	return ok;
}

Common::Error LaterEngine::loadGameStream(Common::SeekableReadStream *stream) {
	Level level;

	if (!readMachine(*stream, level))
		return Common::kReadingFailed;

	_loaded = level;
	_hasLoaded = true;

	return Common::kNoError;
}

bool LaterEngine::takeLoaded(Level &level) {
	if (!_hasLoaded)
		return false;

	level = _loaded;
	_hasLoaded = false;

	return true;
}

bool LaterEngine::loadMachine(int slot, Level &level) {
	Common::InSaveFile *const file = _saveFileMan->openForLoading(getSaveStateName(slot));
	const bool ok = file && readMachine(*file, level);

	delete file;

	return ok;
}

} // End of namespace Tim
