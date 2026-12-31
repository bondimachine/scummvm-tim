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

#ifndef TIM_LATER_H
#define TIM_LATER_H

#include "audio/mixer.h"

#include "common/array.h"
#include "common/keyboard.h"
#include "common/random.h"
#include "common/str-array.h"

#include "engines/engine.h"

#include "graphics/surface.h"
#include "graphics/palette.h"

#include "tim/interface.h"
#include "tim/kinds.h"
#include "tim/level.h"
#include "tim/sound.h"
#include "tim/tall.h"
#include "tim/touch.h"

namespace Common {
class MemoryWriteStreamDynamic;
}

namespace Tim {

class Renderer;
class TimArchive;
struct TimGameDescription;

/** What the player did since the last time the screen was drawn. */
struct Input {
	Common::Point mouse;
	Common::Point after; ///< where it went once the button was let go of, all in the same step
	bool down;     ///< the button is held
	bool pressed;  ///< and it has just been pressed
	bool held;     ///< for longer than a click, so that what repeats does
	bool released;
	bool copied;   ///< the other button, which takes another one of what is there
	Common::Array<Common::KeyState> keys;

	Input() : down(false), pressed(false), held(false), released(false), copied(false) {}
};

/** The pace of a button that goes on while it is held. A click counts once it is let go of. */
class Repeater {
public:
	Repeater() : _steps(0) {}

	void start() { _steps = 1; }

	/** One more frame: whether it acts now, and whether that was the last time. */
	bool step(const Input &input, bool &over);

private:
	uint _steps;
};

/** The puzzles come by how hard they are, and those for two at the end. */
enum PuzzleCategory {
	kTutorialPuzzles = 0,
	kEasyPuzzles,
	kMediumPuzzles,
	kHardPuzzles,
	kHardestPuzzles,
	kTwoPlayerPuzzles,
	kPuzzleCategories,
	kHomeMadePuzzles = kPuzzleCategories
};

/** How far the player has got with a puzzle. */
enum PuzzleState {
	kPuzzleNew = 0,
	kPuzzleSolved = 1,
	kPuzzleSkipped = 2
};

/** What each player may choose. */
enum Preference {
	kPrefersAmbient = 1,      ///< parts make noises of their own
	kPrefersScenery = 2,
	kPrefersBackground = 8,
	kPrefersNoTips = 0x20,    ///< nothing is said about what is pointed at
	kPrefersNoInfo = 0x10     ///< there is no magnifying glass next to the parts
};

/** How loud the professor is, which Even More Contraptions asks about. */
enum VoiceLoudness {
	kVoiceOn,
	kVoiceMuffled,
	kVoiceOff
};

/** Somebody who has signed in. */
struct Player {
	Common::String name;
	uint16 preferences;
	bool music;
	bool effects;
	VoiceLoudness voice = kVoiceOn;
	uint16 puzzle; ///< the last one that was played

	/** What the diploma says, once there is one. */
	Common::String diplomaName;
	Common::String diplomaDate;
	Common::Array<byte> puzzles;

	explicit Player(uint puzzleCount = 0);
};

/** The numbers of the noises that the screens make. */
enum LaterSound {
	kSoundPick = 0xc80,
	kSoundSettings = 0xc40,
	kSoundGoal = 0xc8c,
	kSoundTurnStarts = 0xbf8,
	kSoundTurn = 0xe18,
	kSoundDrop = 0xe1b,
	kSoundTrash = 0xe1a,
	kSoundWon = 0xe21,
	kSoundWrong = 0xe24
};

/** What somebody says something about the first time. */
enum LaterFirst {
	kFirstHints,
	kFirstNormal,
	kFirstAdvanced
};

/** And how long after that shows. */
static const uint kFirstWait = 1000;

/** What the game shows the pointer as. */
enum LaterPointer {
	kPointerPlain = 0,
	kPointerClock = 1,
	kPointerHand = 4,
	kPointerBelt = 5,
	kPointerRope = 6,
	kPointerRemove = 7,
	kPointerFlip = 8,
	kPointerSize = 9,
	kPointerLock = 10,
	kPointerProgram = 11,
	kPointerInfo = 12,
	kPointerGoal = 28,
	kPointerUnlock = 29,
	kPointerWhat = 32,
	kPointerPlayer = 34,
	kPointerCable = 38,
	kPointerBack = 44,
	kPointerFront = 45
};

/** The Incredible Machine 2. */
class LaterEngine : public Engine {
public:
	static const int kScreenWidth = 640;
	static const int kScreenHeight = 441;

	/** Below this there is what the puzzle is about. */
	static const int kGoalTop = 377;

	/** The screen of Contraptions, which has that somewhere else. */
	static const int kLatestWidth = 800;
	static const int kLatestHeight = 600;

	/** Whether it is Contraptions, which has its own kind of screens. */
	bool isLatest() const;
	int goalTop() const { return isLatest() ? kLatestHeight : (int)kGoalTop; }

	LaterEngine(OSystem *syst, const TimGameDescription *desc);
	~LaterEngine() override;

	Common::Error run() override;
	bool hasFeature(EngineFeature f) const override;
	bool canLoadGameStateCurrently(Common::U32String *msg = nullptr) override;
	bool canSaveGameStateCurrently(Common::U32String *msg = nullptr) override;
	Common::Error loadGameStream(Common::SeekableReadStream *stream) override;
	Common::Error saveGameStream(Common::WriteStream *stream, bool isAutosave) override;
	void syncSoundSettings() override;

	/**
	 * Put the screen up, wait for it to be time for the next one, and see
	 * what the player does in the meantime.
	 *
	 * @param ticks  how long it stays, in 60ths of a second
	 * @return whether to go on
	 */
	bool frame(uint ticks = 3);

	const Input &input() const { return _input; }
	Graphics::Surface &screen() { return _screen; }
	Toolkit &toolkit() { return *_toolkit; }

	/** What the next picture is like, if it is shown on a screen that is held upright. */
	TallScreen &tall() { return *_tall; }

	/** Whether the player has something in hand, which goes along with the finger. */
	void setCarrying(bool carrying) { _carrying = carrying; }

	Renderer &renderer() { return *_renderer; }
	Kinds &kinds() { return _kinds; }
	Common::RandomSource &dice() { return _random; }

	void setPointer(uint pointer);

	/** The one there is when no other is called for: each of two players has their own. */
	void setPlainPointer(uint pointer) { _plainPointer = pointer; }

	/** What is said next to the pointer, once it has not moved for a while. */
	void setTip(const Common::String &tip);

	/** One of the descriptions that go by the number of what they are about. */
	Common::String description(const char *file, uint number);

	void playSound(uint id);

	/**
	 * Have the professor say something, which there is a file for in
	 * Contraptions, after what is being said and then some milliseconds more.
	 */
	void say(const Common::String &file, uint wait = 0);
	void hush();
	bool isSpeaking() const;

	/** What the professor greets with has two parts, and is told whole only at first. */
	uint nextGreeting() { return _greeting++; }

	/** Whether something is said for the first time since this was started. */
	bool isFirst(uint what);
	void playMusic(uint id, bool again = false);
	uint music() const { return _music; }

	Player &player() { return _players[_player]; }
	Common::Array<Player> &players() { return _players; }
	uint playerIndex() const { return _player; }
	void signIn(const Common::String &name);
	void removePlayer(uint player);
	void savePlayers();
	bool prefers(Preference what) { return (player().preferences & what) != 0; }

	// The puzzles.
	uint firstPuzzle(uint category) const;

	/** The number that its files have, counted from the first one of its category. */
	uint numberOf(uint puzzle) const { return puzzle < _puzzleNumbers.size() ? _puzzleNumbers[puzzle] : 0; }
	uint puzzleCount() const { return firstPuzzle(kPuzzleCategories); }
	uint categoryOf(uint puzzle) const;
	Common::String puzzleFile(uint puzzle) const;

	/** Whether the release has a diploma for who solves them all. */
	bool hasDiploma() const;
	bool loadPuzzle(uint puzzle, Level &level);

	/** The next one to play after one that is solved or skipped, in some category or in any. */
	uint nextPuzzle(uint category, uint from);

	/** A machine that somebody built, in one of the places for saved games. */
	bool loadMachine(int slot, Level &level);

	/** What a saved game would hold, which only the workshop has. */
	void setMachine(Common::MemoryWriteStreamDynamic *machine) { _machine = machine; }

	/** Take the machine that a saved game that was loaded has. */
	bool takeLoaded(Level &level);
	bool hasLoaded() const { return _hasLoaded; }

	/** Show one of the tours, for which somebody once played as it was taken down. */
	void playTour(uint tour);

	/** Whether there is a guided tour to go on. */
	bool hasTours() const;

	/** Whether it is one of those for Windows, which have a file for each noise and all the colours. */
	bool isForWindows() const;

	/** The demo has a few puzzles, and only some of what is in the menu. */
	bool isDemo() const;
	void showDemoPictures(const char *const *names, uint count);
	void showDemoScreens();
	const Common::String &systemText(uint line) const;
	void showOrderPictures();

	bool isTouring() const { return _tour != nullptr; }
	/** Whether everything that is up has to come to an end. */
	bool isOver() const { return shouldQuit() || _hasLoaded || _tourOver; }

private:
	/** The main menu, and wherever it leads. */
	void runMenu(bool signIn = true);
	bool open();
	bool openArchive();
	void countPuzzles();
	Common::String puzzleFile(uint category, uint number) const;

	bool loadPalette();
	void loadPlayers();
	void drawTip();
	void drawLatestTip();
	void keepTalking();
	uint tuneFor(uint id);
	bool readMachine(Common::SeekableReadStream &stream, Level &level);

	const TimGameDescription *_gameDescription;
	TouchDefaults _touchDefaults;
	TimArchive *_archive;
	Renderer *_renderer;
	Toolkit *_toolkit;
	TallScreen *_tall;
	Graphics::Surface _tallPanel; ///< what goes behind it all when it is upright
	bool _carrying;
	Kinds _kinds;
	Graphics::Palette _palette;
	byte _transparentColor;
	Graphics::Surface _screen;
	Graphics::Surface _shown;
	SoundBank _sounds;
	SoundPlayer _sound;
	Audio::SoundHandle _noise;
	Audio::SoundHandle _voice;

	struct Speech {
		Common::String file;
		uint wait;
	};

	Common::Array<Speech> _speeches; ///< those still to come
	uint32 _quietSince = 0;
	uint _greeting = 0;
	uint _said = 0;
	Audio::SoundHandle _tune; ///< where the music is a recording
	uint _noiseRank; ///< how much the last one matters
	Common::RandomSource _random;

	Input _input;
	uint32 _nextFrame;
	int _pointer;
	uint _plainPointer;
	Common::String _tip;
	uint32 _tipSince;
	uint _music;

	/** The first puzzle of each category, and how many there are. */
	uint _firstPuzzles[kPuzzleCategories + 1] = {};
	Common::Array<uint> _puzzleNumbers;

	Common::Array<Player> _players;
	uint _player;

	Common::MemoryWriteStreamDynamic *_machine;
	Level _loaded;
	bool _hasLoaded;
	bool _signedIn = false;

	/** What the player does in a tour, while there is one. */
	Common::SeekableReadStream *_tour;
	bool _tourOver;
	Common::Point _tourMouse;
	Common::Point _tourClick;
	byte _tourFlags;
	bool _tourHeld;
	uint _framesDown; ///< since the button was pressed
	void readTour();
};

/** One of the screens, or something that comes up in front of them. */
class LaterDialog {
public:
	LaterDialog(LaterEngine &engine, const char *name, bool wholeScreen = false);
	virtual ~LaterDialog() {}

	/** Have it up until something puts an end to it, and get what did, or 0. */
	/** Say something out loud, from the start and whenever it is asked for again. */
	void speak(const Common::String &file, uint wait = 0);

	uint16 run();

protected:
	/** Say what this is about, and then go on to what the player asks about. */
	void help(uint topic);

	/** A button was pressed and let go of. */
	virtual void press(uint16 id) { finish(id); }

	/** Something that is no button was pressed. */
	virtual void click(int x, int y) {}
	virtual bool key(const Common::KeyState &key) { return false; }
	virtual void tick() {}
	virtual void draw(Graphics::Surface &dest) {}

	void finish(uint16 id) {
		_result = id;
		_finished = true;
	}

	/** Write in one of the fields from now on. */
	void edit(uint16 id, uint most);
	void centre();

	/** Draw what goes in a list, one line after another, with one of them picked out. */
	void drawList(Graphics::Surface &dest, uint16 id, const Common::StringArray &lines, uint first, int chosen,
				  int indent = 14);
	uint linesIn(uint16 id) const;
	int lineHeight(const InterfaceItem &item) const;

	/** Those of Contraptions, going up where it is said. Whether there are any left. */
	bool drawCredits(Graphics::Surface &dest, const char *where, uint32 since);
	int lineAt(uint16 id, int x, int y, uint first) const;

	/** Play one of the sequences of an animation in the box of an item. */
	void drawInBox(Graphics::Surface &dest, uint16 id, const Animation &animation, uint picture);

	LaterEngine &_engine;
	Toolkit &_toolkit;
	Interface _ui;

	/** Say what goes where on a screen that is held upright. */
	virtual void layOutTall();

	/**
	 * What there is to do goes below the middle of the screen, which takes up all the width.
	 *
	 * @param above  how much there is over the buttons that says what they are
	 */
	void showTall(const Common::Rect &middle, const uint16 *buttons, uint count, int above = 0, const uint16 *others = nullptr, uint otherCount = 0);

	bool _staysUp; ///< behind what comes after it

	/** What the keys for yes and no stand for. */
	uint16 _yes;
	uint16 _no;
	uint16 _field;
	uint _most;
	uint _ticks;

	virtual void sayAgain();

	bool _overGoal; ///< what the puzzle is about is dimmed too

private:
	void type(const Common::KeyState &key);

	/** Where all of it is, for when there is no room for the whole screen. */
	Common::Rect shownArea() const;

	/** Have what moves by itself go on. */
	void animate();

	Common::StringArray _voices;
	uint _voiceWait = 0;
	Graphics::Surface _behind;
	bool _wholeScreen;
	bool _finished;
	uint16 _result;
	uint16 _pressed;
	bool _held;
	Repeater _repeater;
	bool _asking; ///< whatever is pressed is explained
};

/** One in which the professor of Contraptions says something, which there may not be room for at once. */
class SpokenDialog : public LaterDialog {
public:
	SpokenDialog(LaterEngine &engine, const char *name, const Common::String &text = "") : LaterDialog(engine, name) { setText(text); }

protected:
	void setText(const Common::String &text);
	void press(uint16 id) override;
	void tick() override;

private:
	enum {
		kDown = 0x55fc,
		kUp,
		kKnob = 0x5601,
		kTrack
	};

	void turnTo(int line);
	int most() const { return (int)_lines.size() - (int)_shown; }

	Common::StringArray _lines;
	uint _first = 0;
	uint _shown = 1;
};

/** Say or ask something. The texts are numbers of messages. */
bool ask(LaterEngine &engine, uint text, uint yes, uint no = 0, uint title = 0);
bool ask(LaterEngine &engine, const Common::String &text, uint yes, uint no = 0, uint title = 0);

/** A question of Contraptions, in the middle of a frame made of pipes, maybe with something to write in. */
class LatestQuestionDialog : public LaterDialog {
public:
	LatestQuestionDialog(LaterEngine &engine, const Common::String &text, uint yes, uint no, uint16 field = 0);

	enum {
		kAgree = 3,
		kRefuse
	};
};

/** What Even More Contraptions had on the web cannot be done any more. */
void tellWebIsGone(LaterEngine &engine);

/** The demo has a message of its own for some of what it leaves out. */
void tellNotInDemo(LaterEngine &engine, uint text = 0);

enum {
	kMessageOk = 107,
	kMessageYes = 114,    ///< for ask()
	kMessageNo = 115
};

// The screens. Each goes on until it is over.

/** Whether the player wants to know about something else. */
bool showHelp(LaterEngine &engine, uint topic);

/** Something on a screen at a point that there is something to say about, or 0. */
uint helpAt(LaterEngine &engine, const Interface &ui, int x, int y);
void showInfo(LaterEngine &engine, uint16 type);
void showMusic(LaterEngine &engine, Level *level, bool &changed);
void showGravity(LaterEngine &engine, Level &level, bool &changed);

/** Whether anybody did. */
bool showSignIn(LaterEngine &engine);

/** What the professor of Contraptions tells before the first puzzle of a kind. */
void showIntroduction(LaterEngine &engine, uint category);

/** What there is to say about something on the board of Contraptions, and whether the player wants to know more. */
bool showButtonHelp(LaterEngine &engine, uint topic);
uint buttonHelpAt(LaterEngine &engine, const Interface &ui, uint mode, int x, int y);
void showPreferences(LaterEngine &engine);
void showCategorySolved(LaterEngine &engine, uint category);

/** What there is for who solved them all in Even More Contraptions, from the start or only the diploma. */
void showDiploma(LaterEngine &engine, bool fromStart);

/** The next, the same again, or nothing: what to do after a puzzle. */
enum SolvedChoice {
	kPlaySame = 0x426a,
	kPlayNext = 0x426b,
	kRunAgain = 0x426c,
	kSeeSolution = 0x426d
};

SolvedChoice showSolved(LaterEngine &engine);
void showPuzzleCard(LaterEngine &engine, uint category, uint number, const Common::String &title, const Common::String &goal, const Common::String &voice = "");

/** Which puzzle to play, if any. */
struct PuzzleChoice {
	uint category;
	int puzzle; ///< or the saved game that has it, if it is home-made

	PuzzleChoice() : category(0), puzzle(-1) {}
};

bool choosePuzzle(LaterEngine &engine, PuzzleChoice &choice, uint category);

/** The window that machines used to be saved with, which the tours go through. */
bool showSave(LaterEngine &engine);

/** The board, in any of the ways to use it. */
enum BoardMode {
	kModePlay,
	kModeWorkshop,
	kModeTwoPlayers,
	kModeBuilder,  ///< the workshop with someone to say what to do
	kModeTour
};

void showBoard(LaterEngine &engine, BoardMode mode, uint tour = 0);
uint showTour(LaterEngine &engine);

} // End of namespace Tim

#endif
