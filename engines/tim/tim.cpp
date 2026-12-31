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
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/events.h"
#include "common/file.h"
#include "common/ptr.h"
#include "common/stream.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "engines/util.h"

#include "graphics/cursorman.h"
#include "graphics/fonts/ttf.h"
#include "graphics/paletteman.h"

#include "audio/audiostream.h"
#include "audio/decoders/raw.h"

#include "tim/console.h"
#include "tim/font.h"
#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/panels.h"
#include "tim/resource.h"
#include "tim/shapes.h"
#include "tim/tim.h"

namespace Tim {

/** The teal the original game paints its playfield with. */
/** The demo has this for its freeform mode, which it does not let anyone use. */
static const char *const kEmptyBoard = "FF.LEV";

static const byte kBackgroundR = 0x00;
static const byte kBackgroundG = 0xa0;
static const byte kBackgroundB = 0xa0;

/**
 * Frames of MOUSE.BMP. It holds the pointer itself and, after the pointers
 * the game uses over its menus, the little tools that hover over a part.
 */
static const uint kFramePointer = 0;
static const uint kFrameRun = 26;
static const uint kFrameHand = 2;        ///< carrying a part about
static const uint kFrameStretchWide = 6; ///< stretching one sideways
static const uint kFrameStretchTall = 7; ///< stretching one up and down
static const uint kFrameTrash = 27;
static const uint kFrameStretch = 28;
static const uint kFrameStretchDown = 29;
static const uint kFrameTurnAbout = 30;
static const uint kFrameTurnOver = 31;

/** In NEWMOUSE.BMP, where these are, besides the ones for the new controls. */
static const uint kFrameLockPointer = 8;
static const uint kFrameLockShut = 33;
static const uint kFrameLockOpen = 34;
static const uint kFramePaused = 35;
static const uint kFrameGoal = 36;
static const uint kFrameAdjust = 37;
static const uint kFrameMore = 38;
static const uint kFrameClear = 39;
static const uint kFrameRunning = 40;    ///< only the release for Windows has this one

/** The later release has one more frame ahead of this one, and more after the last. */
static const uint kFirstMovedFrame = 8;
static const uint kFirstNewFrame = 33;

/** In GP_BORD.BMP, among the pieces of the frame round the board. */
static const uint kFrameKnot = 36;

TimEngine::TimEngine(OSystem *syst, const TimGameDescription *gameDesc) :
		Engine(syst), _gameDescription(gameDesc), _archive(nullptr), _evenMore(false), _windows(false), _demo(false), _renderer(nullptr),
		_level(nullptr), _playingMusic(0), _icons(nullptr), _scorePanels(nullptr), _scoreDigits(nullptr),
		_controlPanel(nullptr), _pointerArt(nullptr), _boardArt(nullptr), _menuArt(nullptr),
		_font(nullptr), _panels(nullptr), _transparentColor(0), _backgroundColor(0),
		_levelIndex(0), _unlocked(0), _view(kViewBoard), _freeform(false), _typingGoal(false),
		_tall(_touch, kScreenWidth, kScreenHeight), _adjustTop(0), _replaying(false),
		_score(0), _heldSteps(0), _frame(0), _nextTick(0), _listTop(0), _listPick(0), _saving(false),
		_scene(kSceneMaker), _sceneStep(0), _creditsMusic(0), _sceneLevel(nullptr), _makerArt(nullptr), _corners(nullptr),
		_bench(nullptr), _hands(nullptr), _binTop(0),
		_pointer(kFramePointer), _mode(kModeBuild), _heldButton(kButtonNone), _pressedPart(-1), _takenSlot(-1), _stopsOnUp(false), _quit(false) {
}

TimEngine::~TimEngine() {
	_screen.free();
	_playfield.free();
	_makerPicture.free();
	_tallTitle.free();
	_tallPanel.free();

	delete _panels;
	delete _font;
	delete _makerArt;
	delete _corners;
	delete _sceneLevel;
	delete _menuArt;
	delete _icons;
	delete _scorePanels;
	delete _scoreDigits;
	delete _controlPanel;
	delete _pointerArt;
	delete _boardArt;
	delete _hands;
	delete _bench;
	delete _level;
	delete _renderer;

	if (_archive) {
		SearchMan.remove("tim-archive");
		delete _archive;
	}
}

bool TimEngine::loadArchive() {
	_archive = new TimArchive();

	// The one for Windows has all in files of another kind.
	_windows = !SearchMan.hasFile("RESOURCE.MAP") && SearchMan.hasFile("TIMWIN.PRS");

	if (_windows ? !_archive->addRecords("TIMWIN.PRS") || !_archive->addRecords("TIM256.PRS") : !_archive->open("RESOURCE.MAP")) {
		delete _archive;
		_archive = nullptr;
		return false;
	}

	// Make the archive visible to Common::File so the debugger and any future
	// sound code can reach its members by name.
	SearchMan.add("tim-archive", _archive, 0, false);

	// The Even More Incredible Machine has a control panel of its own.
	_evenMore = _archive->hasFile("NEWCP.BMP");

	// Only the demo of the first one comes with an empty board, and that of
	// the second one has few puzzles.
	_demo = _archive->hasFile(kEmptyBoard) || (_evenMore && !_archive->hasFile("L160.LEV"));

	return true;
}

bool TimEngine::loadGamePalette() {
	// The Incredible Machine 2 has the first game's palette as well as its own.
	static const char *const paletteNames[] = {"TIM2.PAL", "TIM.PAL"};
	Common::SeekableReadStream *stream = nullptr;

	for (uint i = 0; i < ARRAYSIZE(paletteNames) && !stream; i++)
		stream = _archive->createReadStreamForMember(Common::Path(paletteNames[i]));

	if (!stream) {
		warning("TimEngine: the archive holds no palette");
		return false;
	}

	int transparentColor = -1;
	const bool ok = Tim::loadPalette(*stream, _palette, transparentColor);

	delete stream;

	if (!ok)
		return false;

	// When the palette declares no transparent entry, index 0 still acts as
	// the background everywhere the artwork leaves a gap.
	_transparentColor = (transparentColor >= 0) ? (byte)transparentColor : 0;
	_backgroundColor = _palette.findBestColor(kBackgroundR, kBackgroundG, kBackgroundB);

	debugC(1, kDebugResource, "Loaded a %d colour palette, transparent index %d",
		   (int)_palette.size(), _transparentColor);

	return true;
}

bool TimEngine::loadInterfaceArt() {
	// The later release keeps the first one's artwork next to its own.
	const char *const names[] = {"ICONS.BMP", "SCORE1.BMP", "SCORE2.BMP",
								 _evenMore ? "NEWCP.BMP" : "CP.BMP", _evenMore ? "NEWMOUSE.BMP" : "MOUSE.BMP",
								 _evenMore ? "NEWGPBOR.BMP" : "GP_BORD.BMP",
								 _evenMore ? "GP_GO.BMP" : "GP_MENU.BMP"};
	Bitmap **targets[] = {&_icons, &_scorePanels, &_scoreDigits, &_controlPanel, &_pointerArt,
						  &_boardArt, &_menuArt};

	for (uint i = 0; i < ARRAYSIZE(names); i++) {
		Common::SeekableReadStream *stream =
			_archive->createReadStreamForMember(Common::Path(names[i]));

		if (!stream) {
			warning("TimEngine: the archive is missing %s", names[i]);
			return false;
		}

		Bitmap *bitmap = new Bitmap();
		const bool ok = bitmap->load(*stream, _transparentColor, &_palette);

		delete stream;

		if (!ok) {
			warning("TimEngine: could not decode %s", names[i]);
			delete bitmap;
			return false;
		}

		*targets[i] = bitmap;
	}

	return !_windows || _pointerArt->addPointers("TEMIM.EXE", _transparentColor, _palette);
}

bool TimEngine::loadFont() {
#ifdef USE_FREETYPE2
	static const int kWindowsLetters = 12;
#endif

	if (_windows) {
		// It writes with what Windows has.
#ifdef USE_FREETYPE2
		_font = Graphics::loadTTFFontFromArchive("LiberationSans-Regular.ttf", kWindowsLetters, Graphics::kTTFSizeModeCell, 0, 0, Graphics::kTTFRenderModeMonochrome);
#endif

		if (!_font)
			_font = new NarrowFont();

		return true;
	}

	Common::SeekableReadStream *const stream = _archive->createReadStreamForMember("MEMOFNT8.FNT");

	if (!stream)
		return false;

	GameFont *const font = new GameFont();
	const bool ok = font->load(*stream);

	_font = font;

	delete stream;

	return ok;
}

/**
 * The puzzles are named L1 to L87, so ordering them by name would put L10
 * straight after L1. Order by the number instead.
 */
static uint puzzleNumber(const Common::String &name) {
	uint number = 0;

	for (uint i = 0; i < name.size(); i++) {
		if (Common::isDigit(name[i]))
			number = number * 10 + (name[i] - '0');
		else if (number)
			break;
	}

	return number;
}

struct PuzzleOrder {
	bool operator()(const Common::String &a, const Common::String &b) const {
		const uint left = puzzleNumber(a);
		const uint right = puzzleNumber(b);

		return (left != right) ? (left < right) : (a < b);
	}
};

void TimEngine::findLevels() {
	Common::ArchiveMemberList members;

	_archive->listMembers(members);

	for (Common::ArchiveMemberList::const_iterator it = members.begin(); it != members.end(); ++it) {
		const Common::String name = (*it)->getFileName();

		// Puzzles use .LEV; saved machines use .TIM and, in TIM2, .GKC.
		// One of them has a second version that no release ever shows.
		if (name.hasSuffixIgnoreCase(".LEV") && !name.equalsIgnoreCase("NL17.LEV") && !name.equalsIgnoreCase(kEmptyBoard))
			_levelNames.push_back(name);
	}

	Common::sort(_levelNames.begin(), _levelNames.end(), PuzzleOrder());

	debugC(1, kDebugLevel, "Found %d puzzles in the archive", (int)_levelNames.size());

	for (uint i = 0; i < _levelNames.size(); i++) {
		Common::SeekableReadStream *const stream =
			_archive->createReadStreamForMember(Common::Path(_levelNames[i]));
		Level level;

		if (stream)
			level.load(*stream);

		_titles.push_back(Common::String::format("PUZZLE %u: %s", puzzleNumber(_levelNames[i]), level.title().c_str()));
		delete stream;
	}
}

void TimEngine::loadPasswords() {
	Common::SeekableReadStream *const stream = _archive->createReadStreamForMember("PASSWORD.TXT");

	// One to a line, in the order of the puzzles that give them.
	while (stream && !stream->eos()) {
		Common::String line = stream->readLine();

		line.trim();

		if (!line.empty())
			_passwords.push_back(line);
	}

	delete stream;
}

void TimEngine::playRecording(byte *samples, uint32 length, uint16 rate) {
	Audio::SeekableAudioStream *const stream = Audio::makeRawStream(samples, length, rate, Audio::FLAG_UNSIGNED);

	_mixer->stopHandle(_sampleHandle);
	_mixer->playStream(Audio::Mixer::kSFXSoundType, &_sampleHandle, stream);
}

void TimEngine::playSound(uint16 id) {
	if (_windows) {
		static const int64 kHeaderSize = 6;

		Common::ScopedPtr<Common::SeekableReadStream> file(_archive->createReadStreamForMember(Common::Path(Common::String::format("SND_%u", id))));

		if (!file || file->size() < kHeaderSize) {
			warning("TimEngine: there is no sound %d", id);
			return;
		}

		file->readUint16LE();
		file->readUint16LE(); // the length, which does not fit here for the longest

		const uint16 rate = file->readUint16LE();
		const uint32 length = file->size() - file->pos();
		byte *const samples = (byte *)malloc(length);

		file->read(samples, length);
		playRecording(samples, length, rate);
		return;
	}

	uint32 size = 0;
	byte *data = _sounds.loadSound(id, size);

	if (!data) {
		warning("TimEngine: the bank holds no sound %d", id);
		return;
	}

	uint16 rate = 0;
	const byte *samples = nullptr;
	uint32 length = 0;

	if (getSampledSound(data, size, rate, samples, length)) {
		// A recording goes straight to the mixer. The stream is given its
		// own copy so the sound can be let go of here.
		byte *copy = (byte *)malloc(length);

		if (copy) {
			memcpy(copy, samples, length);
			playRecording(copy, length, rate);
		}
	} else if (SoundBank::isMusic(id)) {
		_sound.playMusic(data, size);
	} else {
		_sound.playEffect(data, size);
	}

	free(data);
}

/** Each tune has a file to itself in the one for Windows. */
static byte *loadTune(uint16 track, uint32 &size) {
	static const uint16 kFirstTune = 1001;
	static const char *const kTunes[] = {
		"TIM", "TIM_EURO", "TIM_FUNK", "TIM_REGG", "TIM_ZYDI", "TIM_ROCK", "TIM_WEST", "TIM_BLUZ", "TIM_CLAS", "TIM_SLSA", "TIM_PLKA",
		"TIM_CRUZ", "TIM_ROK2", "TIM_RMNT", "TIM_FUSN", "TIM_METL", "TIM_CRBN", "TIM_SPLN", "TIM_MILR", "TIM_JNGL", "TIM_EAST"
	};

	Common::File file;

	if (track < kFirstTune || track - kFirstTune >= ARRAYSIZE(kTunes)
		|| !file.open(Common::Path(Common::String(kTunes[track - kFirstTune]) + ".MID")))
		return nullptr;

	size = file.size();

	byte *const data = (byte *)malloc(size);

	file.read(data, size);

	return data;
}

void TimEngine::startMusic(uint16 track) {
	if (!track || track == _playingMusic)
		return;

	uint32 size = 0;
	byte *data = _windows ? loadTune(track, size) : _sounds.loadSound(track, size);

	if (!data) {
		warning("TimEngine: the bank holds no track %d", track);
		return;
	}

	_sound.playMusic(data, size);
	_playingMusic = track;

	debugC(1, kDebugResource, "Playing track %d, \"%s\"", track,
		   _sounds.nameFor(track).c_str());

	// The player keeps its own copy of what it needs.
	free(data);
}

void TimEngine::playLevelMusic() {
	if (_level)
		startMusic(_level->music());
}

void TimEngine::playMachineSounds() {
	// Only a couple a frame, so a noisy machine does not drown itself.
	const Common::Array<uint16> &wanted = _simulation.pendingSounds();

	for (uint i = 0; i < wanted.size() && i < 2; i++)
		playSound(wanted[i]);

	_simulation.clearPendingSounds();
}

void TimEngine::syncSoundSettings() {
	Engine::syncSoundSettings();
	_sound.syncVolume();
}

void TimEngine::layOutLevel() {
	_binTop = 0;
	_heldButton = kButtonNone;
	_mode = kModeBuild;
	_replaying = false;
	_bench->open(*_level, _freeform ? &_kinds : nullptr);
	_hands->forget();
}

bool TimEngine::showLevel(uint index) {
	if (_levelNames.empty())
		return false;

	_levelIndex = MIN<uint>(index, _levelNames.size() - 1);

	Common::SeekableReadStream *stream =
		_archive->createReadStreamForMember(Common::Path(_levelNames[_levelIndex]));

	if (!stream) {
		warning("TimEngine: could not read puzzle %s", _levelNames[_levelIndex].c_str());
		return false;
	}

	Level *const level = new Level();
	const bool ok = level->load(*stream);

	delete stream;

	if (!ok) {
		delete level;
		warning("TimEngine: could not parse puzzle %s", _levelNames[_levelIndex].c_str());
		return false;
	}

	// The board goes by the level, so it gets the new one at once.
	delete _level;
	_level = level;
	_renderer->setOrigin(_level->originX(), _level->originY());

	_freeform = false;
	layOutLevel();
	setView(kViewBoard);

	// The wheel of the first is a little short of its place to begin with.
	_bonus[0].points = _level->bonus1();
	_bonus[0].turn = -4;
	_bonus[1].points = _level->bonus2();
	_bonus[1].turn = 0;

	playLevelMusic();

	debugC(1, kDebugLevel, "Loaded %s: \"%s\", %d part(s) on the board, %d bin slot(s)",
		   _levelNames[_levelIndex].c_str(), _level->title().c_str(),
		   (int)_bench->parts().size(), (int)_bench->bin().size());

	redraw();

	return true;
}

void TimEngine::enterFreeform() {
	_freeform = true;
	_score = 0;
	_bonus[0] = _bonus[1] = Bonus();

	_level->startFreeform(_kinds, _evenMore);
	_renderer->setOrigin(_level->originX(), _level->originY());
	layOutLevel();
	playLevelMusic();
	openPanel();
}

/** The picture the game uses for each of the tools. */
static uint toolFrame(ToolKind tool) {
	switch (tool) {
	case kToolTrash:
		return kFrameTrash;
	case kToolTurn:
		return kFrameTurnAbout;
	case kToolTurnOver:
		return kFrameTurnOver;
	case kToolTop:
	case kToolBottom:
		return kFrameStretchDown;
	case kToolLock:
		return kFrameLockOpen;
	case kToolUnlock:
		return kFrameLockShut;
	default:
		return kFrameStretch;
	}
}

/** The pointer for something being stretched, one way or the other. */
static uint stretchFrame(ToolKind tool) {
	return tool == kToolTop || tool == kToolBottom ? kFrameStretchTall : kFrameStretchWide;
}

static bool stretches(ToolKind tool) {
	return tool >= kToolLeft && tool <= kToolBottom;
}

bool TimEngine::isOverBin() const {
	return _mouse.x >= kPlayfieldWidth;
}

void TimEngine::hover() {
	if (!_hands->isEmpty())
		return;

	// A finger is not anywhere unless it is down.
	if (_touch && _mode == kModeBuild && _view == kViewBoard && _dialog.kind == kDialogNone)
		return;

	pick();
}

void TimEngine::pick() {
	// Only what the player put down can be fiddled with.
	if (_mode != kModeBuild || _view != kViewBoard || _dialog.kind != kDialogNone || isOverBin() || _mouse.y >= kPlayfieldHeight) {
		_hands->choose(-1);
		return;
	}

	// An end hooked to a part is the nearer thing to be working on, so it
	// takes the pointer and the tools stay down.
	uint end;
	const int link = _bench->linkAt(_mouse.x, _mouse.y, end);

	if (link >= 0) {
		_bench->pickEnd(end);
		_hands->choose(link);
		return;
	}

	int part = _bench->partAt(_mouse.x, _mouse.y);

	// Keep the tools up while the pointer is on one of them.
	if (part < 0 && _hands->chosen() >= 0 && _hands->toolAt(_mouse.x, _mouse.y))
		return;

	_hands->choose(part < 0 && !_touch ? _bench->partWithToolAt(_mouse.x, _mouse.y) : part);
}

void TimEngine::turnChosen(bool over) {
	const int part = _hands->isEmpty() ? _hands->chosen() : _hands->holding() == Hands::kPart ? _hands->held() : -1;

	if (part < 0 || _bench->isLocked(part) || _bench->parts()[part].isLink())
		return;

	if (over ? _bench->parts()[part].mayFlipVert() : _bench->parts()[part].mayFlipHoriz())
		_bench->turn(part, over);

	_hands->move(_mouse, isOverBin());
}

void TimEngine::useTool(ToolKind tool) {
	const uint part = _hands->chosen();

	if (stretches(tool))
		_hands->stretch(part, tool, _mouse);
	else if (tool == kToolTrash)
		_hands->putBack(part);
	else if (tool == kToolTurn || tool == kToolTurnOver)
		turnChosen(tool == kToolTurnOver);
	else
		_bench->setLocked(part, tool == kToolLock);
}

void TimEngine::dragPressed() {
	if (_pressedPart < 0 || !_touch.hasMoved(_pressedAt, _mouse, 0))
		return;

	const uint part = _pressedPart;

	_pressedPart = -1;

	if (_bench->parts()[part].isLink())
		_hands->takeOff(part, _bench->pickedEnd(), _pressedAt, false);
	else
		_hands->pickUp(part, _pressedAt, false);
}

/** A finger is down with something in hand from before. Whether that is all it is for. */
bool TimEngine::handleTouchAgain() {
	const int slot = isOverBin() && _mouse.y < kBoardHeight ? slotAtBinPosition(_mouse.y) : -1;

	if (_hands->touchAgain(_mouse, isOverBin()) == Hands::kDidNothing) {
		// It lets go of a part where it is lifted, and not where it comes down.
		if (_hands->holding() != Hands::kPart)
			return false;

		_hands->move(_mouse, isOverBin());
		return true;
	}

	if (slot >= 0 && slot != _takenSlot) {
		_takenSlot = slot;
		_hands->take(slot, -1, _mouse, true);
	}

	return slot >= 0 || !isOverBin();
}

void TimEngine::handleBoardClick() {
	// A click anywhere while the machine runs stops it, the way the game does it.
	if (_mode == kModePaused) {
		_mode = kModeRun;
		return;
	}

	if (_mode != kModeBuild) {
		// A finger may look at another part of the board meanwhile.
		_stopsOnUp = _touch && !isOverBin();
		_pressedAt = _mouse;

		if (!_stopsOnUp)
			stopMachine();

		return;
	}

	if (!_hands->isEmpty()) {
		_hands->press(_mouse);
		return;
	}

	if (isOverBin()) {
		const int slot = _mouse.y < kBoardHeight ? slotAtBinPosition(_mouse.y) : -1;

		if (slot >= 0) {
			_takenSlot = slot;
			_hands->take(slot, -1, _mouse, true);
		} else if (_touch) {
			_hands->choose(-1);
		}

		return;
	}

	// With a finger only the tools that can be seen are there to be used, but
	// it need not be right on them.
	if (_touch) {
		if (const BoardTool *const tool = _hands->toolAt(_mouse.x, _mouse.y)) {
			useTool(tool->kind);
			return;
		}

		pick();

		// It is only picked out, unless the finger goes somewhere with it.
		if (_hands->chosen() >= 0 && !_bench->isLocked(_hands->chosen())) {
			_pressedPart = _hands->chosen();
			_pressedAt = _mouse;
		}

		return;
	}

	hover();

	const BoardTool *const tool = _hands->toolAt(_mouse.x, _mouse.y);
	const int chosen = _hands->chosen();

	if (tool)
		useTool(tool->kind);
	else if (chosen < 0 || _bench->isLocked(chosen))
		return;
	else if (_bench->parts()[chosen].isLink())
		_hands->takeOff(chosen, _bench->pickedEnd(), _mouse, false);
	else if (_bench->boxOf(chosen).contains(_mouse))
		_hands->pickUp(chosen, _mouse, false);
}

uint TimEngine::pointerFrame() const {
	// Over a control, the pointer says what it is for.
	if (_dialog.kind == kDialogNone && _mode == kModePaused)
		return kFramePaused;

	if (_windows && _dialog.kind == kDialogNone && _view == kViewBoard && _mode == kModeRun)
		return kFrameRunning;

	if (_dialog.kind == kDialogNone && (_view == kViewPanel || _view == kViewBoard || _view == kViewAdjust)) {
		switch (buttonAt(_mouse.x, _mouse.y)) {
		case kButtonRun:
			return kFrameRun;
		case kButtonPlay:
			return 16;
		case kButtonVolumeUp:
		case kButtonVolumeDown:
			return 17;
		case kButtonRestart:
			return 18;
		case kButtonSelect:
			return 19;
		case kButtonFreeform:
			return 20;
		case kButtonQuit:
			return 21;
		case kButtonSave:
			return 22;
		case kButtonLoad:
			return 23;
		case kButtonGravity:
			return 24;
		case kButtonAir:
			return 25;
		case kButtonGoal:
			return kFrameGoal;
		case kButtonAdjust:
			return kFrameAdjust;
		case kButtonMore:
			return kFrameMore;
		case kButtonClear:
			return kFrameClear;
		default:
			break;
		}
	}

	if (_view != kViewBoard || _dialog.kind != kDialogNone || _mode != kModeBuild)
		return kFramePointer;

	if (_hands->holding() == Hands::kSide)
		return stretchFrame(_hands->side());

	if (!_hands->isEmpty())
		return _hands->holding() == Hands::kPart && !_hands->isNew() ? kFrameHand : kFramePointer;

	const int chosen = _hands->chosen();

	if (chosen < 0 || _bench->parts()[chosen].isLink())
		return kFramePointer;

	if (const BoardTool *const tool = _hands->toolAt(_mouse.x, _mouse.y)) {
		if (stretches(tool->kind))
			return stretchFrame(tool->kind);

		return tool->kind == kToolLock || tool->kind == kToolUnlock ? kFrameLockPointer : kFramePointer;
	}

	// Over the part itself, so it can be picked up and carried.
	if (!_bench->isLocked(chosen) && _bench->boxOf(chosen).contains(_mouse))
		return kFrameHand;

	return kFramePointer;
}

const Graphics::Surface *TimEngine::pointerArt(uint frame) const {
	if (!_pointerArt)
		return nullptr;

	// The later release has one more among them, after the first few.
	return _pointerArt->frame(_evenMore && frame >= kFirstMovedFrame && frame < kFirstNewFrame
							  && frame != kFrameLockPointer ? frame + 1 : frame);
}

void TimEngine::refreshPointer() {
	const uint wanted = pointerFrame();

	if (wanted == _pointer || !_pointerArt)
		return;

	const Graphics::Surface *art = pointerArt(wanted);

	if (!art)
		return;

	CursorMan.replaceCursor(*art, 0, 0, _transparentColor);
	_pointer = wanted;
}

void TimEngine::drawPartTools() {
	const int index = _hands->chosen();

	if (index < 0 || _mode != kModeBuild || _hands->isNew())
		return;

	const Common::Rect box = _bench->boxOf(index);

	if (_bench->parts()[index].isLink()) {
		// A ring round the end to show it can be taken off here.
		const Part &link = _bench->parts()[index];
		const uint end = _bench->pickedEnd();
		const Common::Point at = _bench->anchorOf(link, end ? link.linkB : link.linkA, end ? link.ropeSlotB : link.ropeSlotA);
		const int radius = MAX(_bench->parts()[end ? link.linkB : link.linkA].beltRadius(), 4) + 2;
		const byte marker = _palette.findBestColor(255, 255, 255);

		_screen.drawEllipse(at.x - radius, at.y - radius, at.x + radius, at.y + radius, marker, false);
		_screen.drawEllipse(at.x - radius + 1, at.y - radius + 1, at.x + radius - 1, at.y + radius - 1, marker, false);
	} else {
		drawDashes(box.left, box.top, box.right - 1, box.bottom - 1);
	}

	for (uint i = 0; i < _hands->tools().size(); i++) {
		const BoardTool &tool = _hands->tools()[i];

		if (const Graphics::Surface *const art = pointerArt(toolFrame(tool.kind)))
			_renderer->blit(_screen, *art, tool.box.left, tool.box.top);
	}
}

void TimEngine::drawDashes(int left, int top, int right, int bottom) {
	// A dashed box round what is being worked on, the way the game marks it.
	const Common::Rect screen(_screen.w, _screen.h);

	const auto dash = [&](int x, int y, byte color) {
		if (screen.contains(x, y))
			*(byte *)_screen.getBasePtr(x, y) = color;
	};

	for (int y = top; y <= bottom; y++) {
		dash(left, y, (y - top + 1) % 4 < 2 ? kColorWhite : kColorBlack);
		dash(right, y, (y - top + 3) % 4 < 2 ? kColorWhite : kColorBlack);
	}

	// Between these it is what is under it that shows.
	for (int x = left; x <= right; x++) {
		if ((x - left + 1) % 4 < 2) {
			dash(x, top, kColorWhite);
			dash(x, bottom, kColorWhite);
		}
	}
}

void TimEngine::drawHeld() {
	if (_mode != kModeBuild || _hands->isEmpty() || _hands->holding() == Hands::kSide)
		return;

	const Part &part = _bench->parts()[_hands->held()];

	// A belt is strung between two parts rather than dropped somewhere, so
	// what follows the pointer is the little picture off the drawer.
	if (part.isLink() && _hands->isNew() && !_hands->isOutside() && _mouse.y < kPlayfieldHeight)
		drawHeldIcon();

	if (_hands->holding() == Hands::kLink) {
		drawPendingLink(part);
	} else if (!_hands->isOutside()) {
		// What is not on the board yet goes over all there is.
		if (_hands->isNew())
			_renderer->drawPart(_screen, part);

		// Round whatever is being carried, whether it came out of the bin or
		// off the board: green where it will go, red where it will not.
		Common::Rect box = _bench->boxOf(_hands->held());

		box.grow(2);
		_screen.frameRect(box, _hands->fits() ? _palette.findBestColor(0, 255, 0) : _palette.findBestColor(255, 0, 0));
	}
}

void TimEngine::drawPendingLink(const Part &link) {
	// Either a new one whose first end is somewhere already, or one that has
	// been taken off at one end. It trails from what it is still hooked on.
	const int from = _hands->linkFrom();

	if (from < 0)
		return;

	const bool inside = !isOverBin() && _mouse.y < kPlayfieldHeight;
	uint slot;
	const int over = inside ? _bench->linkable(link, _mouse.x, _mouse.y, slot) : -1;

	// Red while it has nowhere to go, green over something it can be hooked
	// to, so the player can see the click will take.
	const byte color = over >= 0 && over != from && (!link.drivesLink() || _bench->beltReaches(from, over))
					   ? _palette.findBestColor(0, 255, 0) : _palette.findBestColor(255, 0, 0);
	const int radius = MAX(_bench->parts()[from].beltRadius(), 3) + 2;
	Common::Point at = _bench->anchorOf(link, from, _hands->linkSlot());

	_screen.drawEllipse(at.x - radius, at.y - radius, at.x + radius, at.y + radius, color, false);

	for (uint i = 0; i < _hands->linkPulleys().size(); i++) {
		const Common::Rect box = _bench->boxOf(_hands->linkPulleys()[i]);
		const Common::Point next(box.left + box.width() / 2, box.top + box.height() / 2);

		_screen.drawLine(at.x, at.y, next.x, next.y, color);
		at = next;
	}

	if (inside)
		_screen.drawLine(at.x, at.y, _mouse.x, _mouse.y, color);
}

int TimEngine::layOutShippedAnswer() {
	if (!_level || _mode != kModeBuild || _freeform)
		return 0;

	emptyHands();

	return _bench->layOutAnswer();
}

void TimEngine::startMachine() {
	bool leftOver = false;

	emptyHands();

	for (uint i = 0; i < _bench->bin().size(); i++) {
		if (_bench->bin()[i].part.type == kPartPistol && _bench->bin()[i].count)
			leftOver = true;
	}

	_simulation.build(*_renderer, *_level, _bench->parts(), goalPuzzle(), leftOver, _evenMore);
	_mode = kModeRun;
	_heldButton = kButtonNone;
}

void TimEngine::stopMachine() {
	_mode = kModeBuild;
	_heldButton = kButtonNone;
	_replaying = false;
	hover();
}

void TimEngine::drawLight(Graphics::Surface &dest) {
	// Light is drawn the way the game draws it, as a wedge closing in from
	// the glass, which stands upright, to the fuse it falls on.
	const byte color = _palette.findBestColor(243, 243, 0);
	const Common::Array<Beam> &beams = _simulation.beams();

	for (uint i = 0; i < beams.size(); i++) {
		const Beam &beam = beams[i];
		const int length = ABS(beam.glassX - beam.x);
		const int way = beam.glassX < beam.x ? -1 : 1;

		for (int step = 0; step <= length; step++) {
			const float along = length ? (float)step / length : 1.0f;
			const int top = (int)floor(beam.y + (beam.glassTop - beam.y) * along + .5f);
			const int bottom = (int)floor(beam.y + (beam.glassBottom - beam.y) * along + .5f);

			dest.vLine(beam.x + way * step, top, bottom, color);
		}
	}
}

void TimEngine::drawBoard(Graphics::Surface &dest, const Common::Array<Part> &parts, bool building) {
	const Bitmap *const ropeArt = _evenMore ? _renderer->bitmapForPart(kPartRope) : nullptr;
	const Graphics::Surface *const knot = ropeArt ? ropeArt->frame(0) : _boardArt->frame(kFrameKnot);

	_renderer->drawParts(dest, parts, kBackLayer, kLightLayer);

	if (!building)
		drawLight(dest);

	_renderer->drawParts(dest, parts, kLightLayer - 1, kLinkLayer);

	if (building) {
		_renderer->drawLinks(dest, parts, knot);
	} else {
		Common::Array<RopeRun> ropes;

		_simulation.ropeRuns(ropes);
		_renderer->drawLinks(dest, parts, knot, &ropes);
	}

	_renderer->drawParts(dest, parts, kLinkLayer - 1, 0);
}

void TimEngine::drawPlayfield() {
	_playfield.fillRect(Common::Rect(kBoardWidth, kBoardHeight), _backgroundColor);

	// While the machine runs, draw the board the simulation is working on,
	// which is the one whose teeter-totters have tipped.
	if (_level)
		drawBoard(_playfield, _mode == kModeBuild ? _bench->parts() : _simulation.parts(), _mode == kModeBuild);
}

void TimEngine::redraw() {
	if (_view == kViewIntro) {
		drawIntro();
	} else {
		if (_view == kViewBoard) {
			drawPlayfield();
			_screen.copyRectToSurface(_playfield, 0, 0, Common::Rect(kBoardWidth, kBoardHeight));

			drawHeld();
			drawPartTools();
		} else {
			_screen.fillRect(Common::Rect(kBoardWidth, kBoardHeight), _backgroundColor);
		}

		_panels->boardFrame();

		if (_tall.isTall())
			_panels->woodenCorners();

		drawPartsBin();
		drawScores();

		// Likewise what is on its way back to the drawer.
		if (_view == kViewBoard && !_hands->isEmpty() && _hands->isOutside() && (!_hands->isNew() || _touch))
			drawHeldIcon();

		if (_view == kViewPanel)
			drawPanel();
		else if (_view == kViewSelect)
			drawSelect();
		else if (_view == kViewFiles)
			drawFiles();
		else if (_view == kViewAdjust)
			drawAdjust();

		drawDialog();
	}

	layOutTall();

	_tall.show(_screen, kColorBoard, kColorYellow);
}

void TimEngine::handleEvent(const Common::Event &event) {
	switch (event.type) {
	case Common::EVENT_QUIT:
	case Common::EVENT_RETURN_TO_LAUNCHER:
		_quit = true;
		break;

	case Common::EVENT_MOUSEMOVE:
		_mouse = event.mouse;

		if ((_heldButton == kButtonGravity || _heldButton == kButtonAir) && _freeform)
			moveSlider(_heldButton);
		else if (_view == kViewBoard && _dialog.kind == kDialogNone) {
			dragPressed();
			_hands->move(_mouse, isOverBin());
		}

		break;

	case Common::EVENT_LBUTTONDOWN: {
		// There is one more button for a finger. On a wide screen it is still
		// there with the panel, and then it closes it.
		if (panelButton().contains(event.mouse) && (_view == kViewBoard || _view == kViewPanel) && _dialog.kind == kDialogNone) {
			_mouse = event.mouse;
			_heldButton = kButtonNone;
			_pressedPart = -1;
			_stopsOnUp = false;

			if (_view == kViewBoard)
				openPanel();
			else
				setView(kViewBoard);
			break;
		}

		// A finger may be somewhere else at once, and what is in hand has to
		// go there before it is let go of. Only a tap where it was leaves it.
		const bool moved = !_touch || _touch.hasMoved(_mouse, event.mouse, 0);

		_mouse = event.mouse;
		_hands->setDragging((bool)_touch);
		_pressedPart = -1;
		_stopsOnUp = false;

		if (_touch && !_hands->isEmpty() && _view == kViewBoard && _dialog.kind == kDialogNone && handleTouchAgain())
			break;

		if (moved && _view == kViewBoard && _dialog.kind == kDialogNone)
			_hands->move(_mouse, isOverBin());

		if (_view == kViewIntro) {
			endIntro();
			break;
		}

		if (_dialog.kind == kDialogCompleted) {
			answer(true);
			break;
		}

		// The controls round the board are for when there is nothing in hand,
		// and the machine is not running.
		_heldButton = kButtonNone;

		if (_view != kViewBoard || _dialog.kind != kDialogNone
			|| (_mode == kModeBuild && (_hands->isEmpty() || _hands->isNew())))
			_heldButton = buttonAt(_mouse.x, _mouse.y);

		if (_heldButton == kButtonRun && !_hands->isEmpty())
			_heldButton = kButtonNone;

		if (_heldButton == kButtonGravity || _heldButton == kButtonAir)
			moveSlider(_heldButton);
		else if (_heldButton != kButtonNone)
			repeatButton();
		else if (_dialog.kind != kDialogNone)
			break;
		else if (_view == kViewBoard)
			handleBoardClick();
		else
			handlePanelClick();
		break;
	}

	case Common::EVENT_LBUTTONUP:
		if (!_touch && _mouse != event.mouse && _view == kViewBoard && _dialog.kind == kDialogNone)
			_hands->move(event.mouse, event.mouse.x >= kPlayfieldWidth);

		_mouse = event.mouse;

		// A button only fires if the pointer is still on it.
		if (_heldButton != kButtonNone) {
			const Button button = isDown(_heldButton) ? _heldButton : kButtonNone;

			_heldButton = kButtonNone;
			pressButton(button);
		} else if (_stopsOnUp) {
			_stopsOnUp = false;

			if (_mode == kModeRun && !_tall.wasMoved() && !_touch.hasMoved(_pressedAt, _mouse, 0))
				stopMachine();
		} else {
			dragPressed();
			_pressedPart = -1;

			if (_hands->release(_mouse)) {
				// Dragged there in one go, instead of the two clicks of the original.
				_hands->move(_mouse, isOverBin());
				_hands->press(_mouse);
			}
		}

		break;

	case Common::EVENT_WHEELUP:
	case Common::EVENT_WHEELDOWN:
		if ((_view == kViewBoard || _view == kViewAdjust) && _dialog.kind == kDialogNone)
			turnBinPage(event.type == Common::EVENT_WHEELDOWN);
		break;

	case Common::EVENT_RBUTTONDOWN:
		_mouse = event.mouse;

		if (_view == kViewIntro)
			endIntro();
		else if (_dialog.kind == kDialogCompleted)
			answer(true);
		else if ((_view == kViewBoard || _view == kViewAdjust) && _dialog.kind == kDialogNone)
			openPanel();
		break;

	case Common::EVENT_KEYDOWN:
		if (_view == kViewIntro) {
			if (!event.kbdRepeat && !event.kbd.hasFlags(Common::KBD_NON_STICKY))
				endIntro();
			break;
		}

		if (_view != kViewBoard || _dialog.kind != kDialogNone) {
			handleKey(event.kbd);
			break;
		}

		switch (event.kbd.keycode) {
		case Common::KEYCODE_ESCAPE:
			openPanel();
			break;

		case Common::KEYCODE_SPACE:
			if (_mode != kModeBuild)
				stopMachine();
			else
				startMachine();
			break;

		case Common::KEYCODE_f:
			if (_mode == kModeBuild)
				turnChosen(false);
			break;

		case Common::KEYCODE_p:
			if (_mode == kModeRun && _evenMore)
				_mode = kModePaused;
			else if (_mode == kModePaused)
				_mode = kModeRun;
			break;

		default:
			break;
		}
		break;

	default:
		break;
	}

	hover();
	refreshPointer();
}

Common::Error TimEngine::run() {
	initGraphics(kScreenWidth, kScreenHeight);

	setDebugger(new Console(this));

	if (!loadArchive())
		return Common::Error(Common::kReadingFailed, "Could not read the files of the game");

	if (!loadGamePalette())
		return Common::Error(Common::kReadingFailed, "Could not read the game palette");

	g_system->getPaletteManager()->setPalette(_palette);

	// Neither the sound bank nor a MIDI device is needed to play, so
	// missing either one is not fatal.
	if (!_windows)
		_sounds.open(*_archive, "TIM.SX");

	_sound.open(_windows ? kSongsForWindows : kSongsInBank);
	syncSoundSettings();

	findLevels();
	loadPasswords();

	if (_levelNames.empty())
		return Common::Error(Common::kNoGameDataFoundError, "The archive holds no puzzles");

	// All of the later demo can be tried from the start.
	if (_demo && _evenMore)
		_unlocked = _levelNames.size() - 1;
	else if (ConfMan.hasKey("unlocked_puzzle"))
		_unlocked = CLIP<int>(ConfMan.getInt("unlocked_puzzle"), 0, _levelNames.size() - 1);

	_screen.create(kScreenWidth, kScreenHeight, Graphics::PixelFormat::createFormatCLUT8());
	_playfield.create(kBoardWidth, kBoardHeight, Graphics::PixelFormat::createFormatCLUT8());
	_renderer = new Renderer(*_archive, _transparentColor);
	_renderer->setPalette(&_palette);
	_bench = new FirstWorkbench(*_renderer, _evenMore);
	_hands = new Hands(*_bench, _touch);

	if (!loadInterfaceArt() || !loadFont())
		return Common::Error(Common::kReadingFailed, "Could not read the interface artwork");

	_panels = new Panels(_screen, *_renderer, *_boardArt, *_controlPanel, *_font);

	if (_windows)
		_panels->setInk(_palette.findBestColor(0, 0, 0xff), _palette.findBestColor(0xff, 0, 0xff), 2);

	// The game keeps its pointer with the rest of its artwork.
	if (const Graphics::Surface *pointer = _pointerArt->frame(kFramePointer))
		CursorMan.replaceCursor(*pointer, 0, 0, _transparentColor);

	CursorMan.showMouse(true);
	_pointer = kFramePointer;

	startIntro();

	const int slot = ConfMan.hasKey("save_slot") ? ConfMan.getInt("save_slot") : -1;

	if (slot >= 0)
		loadGameState(slot);

	_nextTick = g_system->getMillis();

	for (uint tick = 0; !shouldQuit() && !_quit; tick++) {
		Common::Event event;

		while (g_system->getEventManager()->pollEvent(event)) {
			if (_tall.translate(event, !_hands->isEmpty() || _pressedPart >= 0))
				handleEvent(event);
		}

		if (_view == kViewBoard && _dialog.kind == kDialogNone && !_hands->isEmpty() && _tall.carry(_mouse))
			_hands->move(_mouse, isOverBin());

		if (_view == kViewBoard && _mode == kModeRun) {
			_simulation.tick();
			playMachineSounds();

			if (_simulation.won())
				solved();
		}

		// The rest of it goes once for every two of these.
		if (tick % 2)
			step();

		refreshPointer();
		redraw();
		g_system->updateScreen();

		// Keep to the pace, but do not try to make up for a long stop.
		const uint32 now = g_system->getMillis();

		_nextTick += kTickLength;

		if (_nextTick > now)
			g_system->delayMillis(_nextTick - now);
		else if (now - _nextTick > 10 * kTickLength)
			_nextTick = now;
	}

	return Common::kNoError;
}

} // End of namespace Tim
