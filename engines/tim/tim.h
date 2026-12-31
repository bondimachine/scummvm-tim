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

#ifndef TIM_TIM_H
#define TIM_TIM_H

#include "common/array.h"
#include "common/error.h"
#include "common/events.h"
#include "common/rect.h"
#include "common/str.h"
#include "engines/engine.h"
#include "graphics/palette.h"
#include "graphics/surface.h"

#include "tim/detection.h"
#include "tim/hands.h"
#include "tim/level.h"
#include "tim/sim.h"
#include "audio/mixer.h"

#include "tim/sound.h"
#include "tim/tall.h"
#include "tim/touch.h"
#include "tim/workbench1.h"

namespace Graphics {
class Font;
}

namespace Tim {

class Bitmap;
class Console;
class Panels;
class Renderer;
class TimArchive;

/** The game draws in sixteen colours, on this much of the screen. */
static const int kScreenWidth = 640;
static const int kScreenHeight = 448;

/**
 * Screen furniture, laid out the way the original game does it: the board
 * fills the top left, the parts bin is a column down the right hand side, and
 * the score and bonus panels run along the bottom.
 */
static const int kBoardWidth = 576;      ///< what is drawn, for the frame to go over
static const int kBoardHeight = 368;
static const int kScoreTop = 368;

/** How many kinds of part the bin shows at a time. */
static const uint kBinRows = 5;

/** The puzzles that a page of the list has, and the machines in the other. */
static const uint kPuzzleRows = 21;
static const uint kFileRows = 12;

/** How long each half of a step of the original takes, in milliseconds. */
static const uint kTickLength = 17;

/** How far apart the numbers are on the wheels that show the points. */
static const int kDigitHeight = 21;

/** Which of the game's screens is up. */
enum View {
	kViewIntro = 0, ///< the title and the credits
	kViewBoard,     ///< the machine itself
	kViewPanel,     ///< the control panel, with what the puzzle wants
	kViewSelect,    ///< the list of puzzles
	kViewFiles,     ///< the list of machines the player has kept
	kViewAdjust     ///< all there is to put in the bin of a machine
};

/** What is asked or told in a box over whatever is on the screen. */
enum DialogKind {
	kDialogNone = 0,
	kDialogMessage,
	kDialogQuestion,
	kDialogCompleted
};

/** What a question is about, and so what an answer to it does. */
enum Question {
	kAskNothing = 0,
	kAskFreeform,
	kAskLeaveFreeform,
	kAskRestart,
	kAskQuit,
	kAskReplay,
	kAskOverwrite,
	kAskClearBin
};

struct Dialog {
	DialogKind kind;
	Question about;
	Common::String title;
	Common::String text;
	Common::String first;  ///< what its buttons say
	Common::String second;

	Dialog() : kind(kDialogNone), about(kAskNothing) {}
};

/** Points that go down, on wheels that turn to show it. */
struct Bonus {
	uint points;
	int turn; ///< how far the wheel is on its way to the next one

	Bonus() : points(0), turn(0) {}
	void step();
};

/** What the player is doing right now. */
enum GameMode {
	kModeBuild = 0, ///< placing parts
	kModeRun,       ///< the machine is running
	kModePaused,    ///< it was, and will be
	kModeSolved     ///< the machine ran and the puzzle was solved
};

/** The controls the player can press, on any of the screens. */
enum Button {
	kButtonNone = 0,
	kButtonRun,        ///< the picture over the bin
	kButtonBinBack,
	kButtonBinForward,
	kButtonPlay,
	kButtonVolumeUp,
	kButtonVolumeDown,
	kButtonRestart,
	kButtonQuit,
	kButtonSelect,
	kButtonFreeform,
	kButtonLoad,
	kButtonSave,
	kButtonGravity,
	kButtonAir,
	kButtonListUp,
	kButtonListDown,
	kButtonAccept,
	kButtonCancel,
	kButtonGoal,
	kButtonAdjust,
	kButtonMore,
	kButtonClear,
	kButtonFirst,      ///< of the ones in a dialog
	kButtonSecond,
	kButtonCount
};

class TimEngine : public Engine {
public:
	TimEngine(OSystem *syst, const TimGameDescription *gameDesc);
	~TimEngine() override;

	Common::Error run() override;

	bool hasFeature(EngineFeature f) const override;
	bool canLoadGameStateCurrently(Common::U32String *msg = nullptr) override;
	bool canSaveGameStateCurrently(Common::U32String *msg = nullptr) override;
	Common::Error loadGameStream(Common::SeekableReadStream *stream) override;
	Common::Error saveGameStream(Common::WriteStream *stream, bool isAutosave = false) override;
	void syncSoundSettings() override;

	GameId getGameId() const { return _gameDescription->gameId; }
	const char *getGameStringId() const { return _gameDescription->desc.gameId; }

	TimArchive *archive() const { return _archive; }
	SoundBank &sounds() { return _sounds; }
	SoundPlayer &sound() { return _sound; }
	const Graphics::Palette &palette() const { return _palette; }

	/** The puzzle currently on screen, or nullptr before one is loaded. */
	const Level *level() const { return _level; }

	/** Names of every puzzle found in the archive, in alphabetical order. */
	const Common::StringArray &levelNames() const { return _levelNames; }

	/** Load and show the puzzle at @p index, clamped to the available range. */
	bool showLevel(uint index);

private:
	bool loadArchive();
	bool loadGamePalette();
	bool loadFont();
	void findLevels();
	void loadPasswords();

	/** Start whichever track the puzzle on screen asks for. */
	void playLevelMusic();
	void startMusic(uint16 track);
	void playMachineSounds();

public:
	/** Play one sound from the bank, whether it is notes or a recording. */
	void playSound(uint16 id);
	void playRecording(byte *samples, uint32 length, uint16 rate);

private:

	/** Split a freshly loaded puzzle into the board and the parts bin. */
	void layOutLevel();

	bool loadInterfaceArt();

	// Going from one screen to another
	void setView(View view);
	void openPanel();
	void openSelect();
	void openFiles(bool saving);
	void choosePuzzle(uint index);
	void enterFreeform();

	// Controls
	Common::Rect buttonRect(Button button) const;
	bool buttonShows(Button button) const;
	Button buttonAt(int x, int y) const;
	void pressButton(Button button);
	void repeatButton();
	void moveSlider(Button slider);
	void handlePanelClick();
	void handleKey(const Common::KeyState &key);
	void typeKey(const Common::KeyState &key, Common::String &typed, uint most);

	/** What it takes to get everything the player has in hand back. */
	void emptyHands();

	// What is asked and told
	void tell(const char *title, const char *text);
	void ask(Question about, const char *title, const char *text, const char *first = "YES",
			 const char *second = "NO");
	void answer(bool first);
	void askToReplay();
	void solved();

	// Points and passwords
	uint puzzle() const;
	bool isFirstDemo() const { return _demo && !_evenMore; }
	uint goalPuzzle() const; ///< the one whose rules it goes by
	void unlock(uint puzzle);
	void tryPassword();

	/** What the game's own volume control is at, out of six. */
	int volume() const;
	void setVolume(int volume);

	// Machines the player keeps
	Common::String machineFile(const Common::String &name) const;
	void listMachines();
	void acceptFile();
	void loadMachineFile(const Common::String &name);
	void saveMachineFile(const Common::String &name);

	/** One step of whatever is on the screen, at the pace of the original. */
	void step();

	// The title and the credits
	void startIntro();
	bool loadMakerName(Common::SeekableReadStream &stream);
	bool showTitlePicture();
	void endIntro();
	void nextIntro();
	bool loadScene(const char *name);
	void stepIntro();
	void drawIntro();
	bool isPictureScene() const { return _scene == kSceneMaker || _scene == kScenePicture; }
	void setBrightness(uint brightness);

	// Building
	int slotAtBinPosition(int y) const;
	void turnBinPage(bool forward);

	// Choosing what is in the bin of a machine of one's own
	void clearBin();
	void handleAdjustClick();
	void drawAdjust();

	/** Whether the pointer is over the bin, or what is there beside it. */
	bool isOverBin() const;

	/** Pick out whatever the pointer is at. */
	void hover();
	void useTool(ToolKind tool);
	void turnChosen(bool over);
	uint pointerFrame() const;
	const Graphics::Surface *pointerArt(uint frame) const;
	void refreshPointer();

public:
	/**
	 * Put down every piece out of the drawer where the puzzle's own answer
	 * says it goes, and return how many went down.
	 *
	 * Each puzzle carries the places its pieces belong, which is how the
	 * game shows the player the answer. Laying it out is the only way to see
	 * whether a machine runs the way it was built to.
	 */
	int layOutShippedAnswer();

private:
	// Running
	void startMachine();
	void stopMachine();

	void redraw();
	void layOutTall();
	void drawPlayfield();
	void drawBoard(Graphics::Surface &dest, const Common::Array<Part> &parts, bool building);
	void drawLight(Graphics::Surface &dest);
	void drawPartsBin();
	void drawRunPicture();
	void drawScores();
	void drawPanelButton(Graphics::Surface &dest);

	/** Where on the wide screen to press for the panel, or empty if that takes the other button of the mouse. */
	Common::Rect panelButton() const;
	void drawNumber(uint value, int turn, int digits, int x);
	void drawPanel();
	void drawPreview();
	void drawSelect();
	void drawFiles();
	void drawDialog();
	void finishGoal();
	bool isDown(Button button) const;
	void drawPartTools();
	void drawDashes(int left, int top, int right, int bottom);
	void drawHeld();
	void drawHeldIcon();
	void drawPendingLink(const Part &link);
	void handleEvent(const Common::Event &event);
	void handleBoardClick();
	void pick();
	bool handleTouchAgain();
	void dragPressed();

	const TimGameDescription *_gameDescription;

	TimArchive *_archive;
	bool _evenMore;                 ///< whether it is The Even More Incredible Machine
	bool _windows;                  ///< or that one for Windows
	bool _demo;                     ///< or the demo of either
	Renderer *_renderer;
	Level *_level;
	Simulation _simulation;
	SoundBank _sounds;
	SoundPlayer _sound;

	/** The track that is playing, so changing puzzle does not restart it. */
	uint16 _playingMusic;
	Audio::SoundHandle _sampleHandle;

	Graphics::Surface _screen;
	Graphics::Surface _playfield;

	/** The game's own interface artwork. */
	Bitmap *_icons;
	Bitmap *_scorePanels;
	Bitmap *_scoreDigits;
	Bitmap *_controlPanel;
	Bitmap *_pointerArt;
	Bitmap *_boardArt;
	Bitmap *_menuArt;
	Graphics::Font *_font;
	Panels *_panels;
	Graphics::Palette _palette;
	byte _transparentColor;
	byte _backgroundColor;

	Common::StringArray _levelNames;
	uint _levelIndex;
	Common::StringArray _titles;    ///< of the puzzles, as the list has them
	Common::StringArray _passwords; ///< what solving each puzzle gives
	uint _unlocked;                 ///< the furthest puzzle that can be chosen

	View _view;
	Dialog _dialog;
	bool _freeform;      ///< building something of one's own
	bool _typingGoal;    ///< saying what it is to do
	Touch _touch;        ///< with a finger, and not with a mouse
	TouchDefaults _touchDefaults;
	TallScreen _tall;    ///< for when it is held upright
	Graphics::Surface _tallTitle; ///< what the puzzle is called, for that
	Graphics::Surface _tallPanel; ///< and what to press for the panel
	uint _adjustTop;     ///< the first of the parts to put in the bin that show
	bool _replaying;     ///< the points for it have been given already

	uint _score;
	Bonus _bonus[2];
	uint _heldSteps;     ///< how long the button has been down
	uint _frame;         ///< counts the steps of what is on the screen
	uint32 _nextTick;    ///< when the next half of one is due

	// The lists
	uint _listTop;
	uint _listPick;
	Common::String _typed; ///< a password, or the name of a machine
	bool _saving;
	Common::StringArray _machines;

	// The title and the credits
	enum Scene { kSceneMaker = 0, kScenePicture, kSceneTitle, kSceneCredits };

	Scene _scene;
	uint _sceneStep;
	uint16 _creditsMusic;
	Level *_sceneLevel;
	Graphics::Surface _makerPicture;
	Graphics::Palette _makerPalette;
	Bitmap *_makerArt;
	Bitmap *_corners;

	/** The board, and what the player has in hand of what is on it. */
	FirstWorkbench *_bench;
	Hands *_hands;
	Common::Array<Part> _kinds; ///< all there is, for a machine of one's own
	uint _binTop; ///< the first of the kinds that show

	/** The pointer picture on show, so it is only replaced when it changes. */
	uint _pointer;

	GameMode _mode;
	Common::Point _mouse;

	/** The control the pointer is holding down, so it can be drawn pressed. */
	Button _heldButton;

	// With a finger.
	Common::Point _pressedAt;
	int _pressedPart; ///< what it is on, and takes along if it goes anywhere, or -1
	int _takenSlot;   ///< of the bin, where what is in hand came from
	bool _stopsOnUp;  ///< it is on the board while the machine runs
	bool _quit;
};

} // End of namespace Tim

#endif
