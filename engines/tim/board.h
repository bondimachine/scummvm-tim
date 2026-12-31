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

#ifndef TIM_BOARD_H
#define TIM_BOARD_H

#include "common/str.h"

#include "tim/hands.h"
#include "tim/interface.h"
#include "tim/later.h"
#include "tim/sim2.h"
#include "tim/workbench2.h"

namespace Tim {

/** What there is on the screen with the board, and what the player does there. */
class BoardScreen {
public:
	BoardScreen(LaterEngine &engine, BoardMode mode);
	~BoardScreen();

	/** Go on until the player has had enough. */
	void run();

private:
	/** How a run came to an end. */
	enum Outcome {
		kStopped,
		kWon,
		kQuit
	};

	bool isWorkshop() const { return _mode == kModeWorkshop && !_testing; }
	bool isBuilding() const { return isWorkshop() || (_mode == kModeBuilder && !_testing); }

	// Getting a puzzle on the board.
	void open(const Level &level, bool workshop);
	void openPuzzle(uint puzzle);
	void openMachine(const Level &level);
	void restart();
	void keepMachine();
	void showCard();
	void changed();
	Common::String goalText() const;
	Common::String titleText() const;

	/** The files where the professor of Contraptions reads things out, if there are any. */
	Common::String goalVoice() const;
	Common::String hintVoice(uint hint) const;

	// Drawing it.
	void draw(bool withParts = true);
	void drawBoard(const Common::Array<Part> &parts, const Common::Array<LightRun> *lights);
	Graphics::Surface boardOnScreen();

	/** Where the pointer is on the board. */
	Common::Point mouse() const;
	void drawTools();
	void drawDashes(const Common::Rect &box, uint color);
	void drawLinking();
	void drawBin(bool running = false);
	void drawGoal();
	void scrollGoal(int by);
	void drawRolls();
	void sayGoal();

	/** Put it all one below the other, for a screen that is held upright. */
	void layOutTall(bool running = false);
	int addTallSorts(int y);
	int addTallGoal(const Common::String &text, bool cursor, int y, int left = 0);
	void drawHints();
	void drawIcon(uint16 type, int x, int y);

	// The bin.
	const Graphics::Surface *icon(uint16 type) const;
	void layOutBin();
	void layOutRows();
	void layOutTallRows(const Common::Rect &list);
	void layOutLatestTall(bool running);
	int binEntryAt(int x, int y) const;
	void turnPage(int by);
	void drawRows();
	uint32 backColor(const Graphics::Surface &board) const;

	// What the player does.
	void update();
	void updateButtons();
	void updatePointer();
	void press(uint16 id);
	void pressPanel(uint16 id);
	void pickFromBin(uint entry);
	void takeAnother(uint16 type, int like = -1);
	void pickUp(uint part, const Common::Point &from);
	void takeOff(uint link, uint end, const Common::Point &from);
	void drawTaken();

	/** Let the player know what became of what was in their hands. */
	void seeTo(Hands::Outcome outcome);
	void putBack(uint part);
	void useTool(const BoardTool &tool);
	void explain();
	void choose(int part);
	void key(const Common::KeyState &key);
	bool isOverBin() const;
	bool isAtGoal() const;
	bool isAtPanel() const;
	bool mayMove(uint part);

	// Running it.
	Outcome runMachine(bool untilPressed = false);
	void play();
	void solved();
	void playNext();
	void startTest();
	void endTest();

	// The panel.
	void openPanel(bool shown);
	void setUpPanel();
	void setUpBin();
	void load();
	void lockOrHint();
	void showSolution();
	void placeSolution();
	void showHintsNow(bool shown);

	// Two players.
	void startMatch(bool again);
	void newRound(bool another);
	void startTurn();
	void endTurn();
	void showClock();
	void solvedRound();
	void updateClock();

	// What there is to edit.
	void writeGoal();
	void editHints(int hint = -1);
	int hintAt(int x, int y) const;
	void useHintTool(const BoardTool &tool);
	void drawTool(const BoardTool &tool, bool over);
	void editGoals(uint part);
	Common::Rect drawBox();
	bool save();
	void guide();
	bool isStepDone(uint step) const;

	LaterEngine &_engine;
	Toolkit &_toolkit;
	Renderer &_renderer;
	BoardMode _mode;
	LaterWorkbench _bench;
	Hands _hands;
	LaterSimulation _machine;
	bool _leaving;

	/** Contraptions has all there is around the board in one, and the board in the middle of it. */
	const bool _together;
	Common::Rect _area;

	Interface _binUi;
	Interface _panelUi;
	Interface _goalUi;
	bool _tallBin; ///< the parts are for a screen that is held upright
	Graphics::Surface _tallSorts[kSortCount]; ///< what the parts are sorted by, each with its name
	Graphics::Surface _tallGoal; ///< what the puzzle is about, in lines that are not as wide
	bool _panelOpen;
	uint _goalLine; ///< the first one that shows, where they do not all fit

	/** What was opened, to begin again from. */
	Level _level;
	uint _puzzle;
	bool _homeMade;
	bool _changed;

	/** In the workshop, the machine as it is, while it is being tried. */
	bool _testing;
	Level _tested;

	// The bin.
	struct Cell {
		BinEntry entry;
		Common::Rect box;
	};

	Common::Array<BinEntry> _entries;
	Common::Array<Cell> _cells;
	Common::Array<uint> _pages; ///< which entry each of those there are starts with
	uint _page;
	bool _sceneryPage;
	BinSort _sort; ///< in Contraptions, where _page is how far down it is
	int _binMost;
	int _goalRight; ///< as far as what the goal is may go there

	// What is being done.
	Common::Point _grab;
	Common::Point _pressedAt;
	int _pressedPart; ///< what a finger is on, and takes along if it goes anywhere, or -1
	int _pressedEnd;  ///< likewise, which end of a belt or rope, or -1
	int _turnBefore;  ///< what _turnPart was before the last one was taken
	uint _ticks;
	uint16 _button;
	bool _buttonHeld;
	Repeater _repeater;

	// The hints.
	bool _hintsShown;
	int _heldHint;
	int _chosenHint;
	Common::Array<BoardTool> _hintTools;

	// A match between two.
	uint _turn;
	bool _turnStarted;
	uint _wins[2];
	uint _games;
	int _times[2];
	int _clock;
	int _turnPart;
	Common::String _names[2];

	/** How far the professor has got, and whether what they said has been tried. */
	uint _step;
	bool _tried;
	bool _saved;
	bool _advanced;
	uint _steps; ///< that the machine ran for
	bool _asking; ///< whatever is pressed is explained
};

/** How a match is to be played. */
struct MatchRules {
	uint games;
	int times[2];
	Common::String names[2];
};

bool chooseMatch(LaterEngine &engine, MatchRules &rules);

/** What locks the parts, and shows the hints. */
enum LockChoice {
	kLockAll = 0x791c,
	kUnlockAll,
	kShowHints,
	kLockNothing
};

LockChoice showLock(LaterEngine &engine);

/** Load or save, or 0. */
enum DiskChoice {
	kDiskSave = 0x36b5,
	kDiskLoad = 0x36b7
};

uint showDisk(LaterEngine &engine);

void showHint(LaterEngine &engine, const Common::String &text, const Common::String &voice = "");

/** What to do about the hints there are. */
enum HintChoice {
	kHintNew,
	kHintShow,
	kHintHide
};

/** Write a hint, or without one say how to begin with them. */
HintChoice writeHint(LaterEngine &engine, Common::String *text, bool any, bool visible = false);

/** What a part that can be set up is like. Whether that was changed. */
bool showSettings(LaterEngine &engine, LaterWorkbench &bench, uint part);

/** What has to be done on the board before going on with the goals. */
enum GoalsChoice {
	kGoalsDone,
	kGoalsRun,   ///< run the machine, to see how long it takes
	kGoalsPlace  ///< draw where the part has to be
};

/** What has to become of a part for the puzzle to be solved. */
GoalsChoice showGoals(LaterEngine &engine, LaterWorkbench &bench, uint part, bool &advanced, bool &changed);
bool placeGoal(LaterWorkbench &bench, uint part, const Common::Rect &box);

/** What the player makes of what the professor says. */
enum GuideChoice {
	kGuideGoOn,
	kGuideGoBack,
	kGuideBye
};

GuideChoice showGuide(LaterEngine &engine, uint line, bool mayGoBack, bool last);
Common::String askForName(LaterEngine &engine, const Common::String &name);

} // End of namespace Tim

#endif
