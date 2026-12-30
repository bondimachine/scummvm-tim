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
#include "tim/level.h"
#include "tim/sim.h"
#include "audio/mixer.h"

#include "tim/sound.h"

namespace Tim {

class Bitmap;
class Console;
class GameFont;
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
static const int kPlayfieldWidth = 568;  ///< up to where the column begins
static const int kPlayfieldHeight = 360; ///< up to the frame along the bottom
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

/** One kind of part waiting in the bin, and how many of it are left. */
struct BinSlot {
	Part part;
	uint count;
	const Graphics::Surface *image;

	BinSlot() : count(0), image(nullptr) {}
};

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

/**
 * The little tools that appear over a part the player has put down.
 *
 * Which of them show depends on the part: everything can be taken away and
 * turned about, but only something with more than one length can be
 * stretched, and then from either end.
 */
enum PartTool {
	kToolNone = 0,
	kToolDelete,
	kToolFlipHoriz,
	kToolFlipVert,
	kToolLock,
	kToolSizeLeft,
	kToolSizeRight,
	kToolSizeUp,
	kToolSizeDown
};

/** What the player is dragging, if anything. */
enum DragMode {
	kDragNothing = 0,
	kDragMove,      ///< carrying a part to a new place
	kDragSize       ///< stretching a part by one of its ends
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
	void endIntro();
	void nextIntro();
	bool loadScene(const char *name);
	void stepIntro();
	void drawIntro();
	void setBrightness(uint brightness);

	// Building
	int slotAtBinPosition(int y) const;

	/** The kinds of part that are left in the bin, and how many of one. */
	void binKinds(Common::Array<uint> &kinds) const;
	uint binCount(uint slot) const;
	void turnBinPage(bool forward);

	/** Where in the bin a part goes, which may take a new place in it. */
	uint slotFor(const Part &part);

	// Choosing what is in the bin of a machine of one's own
	void clearBin();
	void handleAdjustClick();
	void drawAdjust();
	void useHeldPart();
	int placedPartAt(int x, int y) const;
	int partAt(int x, int y) const;
	void flipPart();

	// The tools that hover over a part the player has put down
	int hoveredPart() const;
	Common::Rect toolRect(const Part &part, PartTool tool) const;
	PartTool toolAt(int index, int x, int y) const;
	void applyTool(int index, PartTool tool);
	void drawPartTools();

	// Carrying and stretching what has been placed
	void beginDrag(int index, PartTool tool);
	void updateDrag();
	void setLength(Part &part, int wanted, PartTool by);
	uint pointerFrame() const;
	const Graphics::Surface *pointerArt(uint frame) const;
	void refreshPointer();
	bool partHasBelt(int index, int ignoreLink) const;
	int partTakingBeltAt(int x, int y, int ignoreLink) const;

	/** Likewise for a rope, which can go over pulleys on its way. */
	int partTakingRopeAt(int x, int y, int ignoreLink) const;
	int partTakingLinkAt(int x, int y, bool rope, int ignoreLink) const;

	/** Where a part is on the screen. */
	Common::Rect partRect(const Part &part) const;

	/** See to what a part is joined to, once it has been moved or turned. */
	void settlePart(int index);

	// Whether what is being carried will fit where the pointer is
	void keepOnBoard(const Part &part, int &x, int &y) const;
	bool placementFits(const Part &part, int x, int y);
	void dropLongBelts();
	void heldPartPosition(const Part &part, int &x, int &y) const;
	void drawPlacementHint();

	// Taking a belt or a rope off what it is hooked to
	byte ropeSlotAt(int part, int x, int y) const;
	void linkEndAnchor(const Part &link, int end, int &x, int &y) const;
	int linkEndAt(int x, int y, int &end) const;
	int hoveredLinkEnd(int &end) const;
	Common::Rect linkTrashRect(const Part &link, int end) const;
	Common::Rect linkLockRect(const Part &link, int end) const;

	// Playing with a finger, that is not as fine as a mouse and is nowhere
	// until it touches something
	bool linkToolHit(Common::Rect box, int x, int y) const;
	PartTool toolNear(int index, int x, int y) const;
	void showKeyboard(bool show);
	bool handsFull() const { return _heldSlot >= 0 || _linkPart >= 0 || _drag != kDragNothing; }
	bool canLock() const { return _freeform && _evenMore; }
	void drawLinkEnd();

	void placeHeldPart(int x, int y);
	void dropHeldPart();
	void attachBelt(int from, int to);
	void creditToBin(const Part &part);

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
	void returnPartToBin(int index);

	// Running
	void startMachine();
	void stopMachine();

	void redraw();
	void drawPlayfield();
	void drawBoard(Graphics::Surface &dest, const Common::Array<Part> &parts, bool building);
	void drawLight(Graphics::Surface &dest);
	void drawPartsBin();
	void drawRunPicture();
	void drawScores();
	void drawNumber(uint value, int turn, int digits, int x);
	void drawPanel();
	void drawPreview();
	void drawSelect();
	void drawFiles();
	void drawDialog();
	void finishGoal();
	bool isDown(Button button) const;
	void drawHeldPart();
	void drawPendingBelt();
	void handleEvent(const Common::Event &event);
	void handleBoardClick();

	const TimGameDescription *_gameDescription;

	TimArchive *_archive;
	bool _evenMore;                 ///< whether it is The Even More Incredible Machine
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
	GameFont *_font;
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
	bool _ownBin;        ///< with no more parts than there are in the bin
	bool _typingGoal;    ///< saying what it is to do
	bool _touch;         ///< with a finger, and not with a mouse
	bool _keyboard;      ///< the keyboard on the screen was asked for
	bool _taken;         ///< what is in hand was taken by the press still going on
	Common::Point _pressedAt;
	int _toolsShown;     ///< which part had its tools up before a touch
	int _toolsUp;        ///< and which one has them up now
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
	enum Scene { kSceneMaker = 0, kSceneTitle, kSceneCredits };

	Scene _scene;
	uint _sceneStep;
	uint16 _creditsMusic;
	Level *_sceneLevel;
	Graphics::Surface _makerPicture;
	Graphics::Palette _makerPalette;
	Bitmap *_makerArt;
	Bitmap *_corners;

	/** Everything on the board. Entries from _placedFirst on were put there
	 *  by the player and can be picked up again. */
	Common::Array<Part> _parts;
	uint _placedFirst;

	Common::Array<BinSlot> _bin;
	Common::Array<Part> _kinds; ///< all there is, for a machine of one's own
	int _heldSlot;
	uint _binTop; ///< the first of the kinds that show

	/** While stringing a belt, the part its first end is hooked to. */
	int _beltFrom;
	byte _beltFromSlot; ///< which end of a see-saw a rope was started on
	Common::Array<uint> _ropePulleys; ///< what a rope goes over so far
	int _dragFromX;  ///< where a part being carried was picked up from
	int _dragFromY;
	int _linkPart;   ///< the belt or rope whose end is being moved, or -1
	int _linkEnd;    ///< which end of it is loose, 0 for the first

	/** What is being carried or stretched, and where it was taken hold of. */
	DragMode _drag;
	PartTool _dragBy; ///< which end, when it is being stretched
	int _dragPart;
	int _dragOffsetX;
	int _dragOffsetY;

	/** The pointer picture on show, so it is only replaced when it changes. */
	uint _pointer;

	GameMode _mode;
	Common::Point _mouse;

	/** The control the pointer is holding down, so it can be drawn pressed. */
	Button _heldButton;
	bool _quit;
};

} // End of namespace Tim

#endif
