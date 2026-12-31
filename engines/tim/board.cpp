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

#include "common/memstream.h"
#include "common/system.h"
#include "graphics/paletteman.h"

#include "tim/anm.h"
#include "tim/board.h"
#include "tim/font.h"
#include "tim/gfx.h"

/*
 * The board of The Incredible Machine 2, with the bin next to it.
 */

namespace Tim {

/** Where the board ends, with the bin to its right. */
static const int kBinLeft = 560;
static const int kPanelRight = 48;

/** A machine goes on for this long once it has done what it was to do. */
static const uint kStepsAfterWinning = 30;

/** What is said about the panel. */
static const uint kPanelHelpTopic = 23100;
static const uint kButtonHelpTopic = 22200;

/** What the goal may be described with. */
static const uint kLongestGoal = 400;
static const uint kMostHints = 8;
static const int kHintWidth = 44;
static const int kHintHeight = 43;
static const int kNewHintX = 240;
static const int kNewHintY = 160;

/** Contraptions has this many parts next to each other. */
static const int kRowCells = 8;
static const int kRowHeight = 51;

/** How far apart they are, with some room for the knob next to them. */
static int rowPitch(const Common::Rect &list) {
	static const int kKnobRoom = 40;

	return (list.width() - kKnobRoom) / kRowCells;
}

/** A clock counts 60ths of a second. */
static const int kFrameTicks = 3;

/** The items of the bin. */
enum {
	kBinPrevious = 0x2af9,
	kBinNext,
	kBinPlay,
	kBinPanel,
	kBinPuzzle,
	kBinWorkshop = 0x2aff,
	kBinTwoPlayers,
	kBinShowScenery,
	kBinEndTurn,
	kBinHideScenery,
	kBinBuilder,
	kBinTour,
	kBinWindow,
	kBinList,
	kGoalUp = 0x2b10,
	kGoalDown,
	kGoalSaid,
	kBinKnob,
	kBinTrack,
	kBinShortKnob = 0x2b16,
	kBinShortTrack,
	kGoalKnob,
	kGoalTrack,
	kBinSorts = 0x61bd ///< and those that follow it
};

/** And those of the panel. */
enum {
	kPanelDisk = 0x2712,
	kPanelMusic,
	kPanelGravity,
	kPanelClear,
	kPanelHelp,
	kPanelLock = 0x2718,
	kPanelBuilder,
	kPanelHint,
	kPanelTest,
	kPanelSolution
};

/** Of the goal bar. */
enum {
	kGoalBar = 0x2328,
	kGoalBox = 0x2329,
	kGoalPlayers = 0x232a,
	kGoalTwoBox = 0x232b,
	kGoalFirstScore = 0x232d,
	kGoalSecondScore,
	kGoalTensOfSeconds,
	kGoalSeconds,
	kGoalTenths,
	kGoalFirstName,
	kGoalSecondName,
	kGoalSecondWins,
	kGoalFirstWins
};

/** Lines of the messages. */
enum {
	kTextWins = 102,
	kTextOk = 107,
	kTextNoHints = 112,
	kTextPlayOn = 119,
	kTextTurn = 116,
	kTextNoMoreRounds = 118,
	kTextRoundWon = 117,
	kTextMatchWon = 120,
	kTextRematch = 121,
	kTextShowSolution = 125,
	kTextAllLocked = 132,
	kTextAllUnlocked = 133,
	kTextLoseChanges = 134,
	kTextClear = 135,
	kTextLeaveUnsaved = 136,
	kTextGravityElsewhere = 137,
	kTextTestDrive = 143,
	kTextLeave = 146,
	kTextAlreadyMoved = 152,
	kTextWorkshopSolved = 178,
	kTextNothingToSave = 209,
	kTextNoMoreHints = 265,
	kTextNoPart = 373,         ///< these are only in the demos
	kTextNoDisk = 409,
	kTextNoTestDrive = 410
};

BoardScreen::BoardScreen(LaterEngine &engine, BoardMode mode) : _engine(engine), _toolkit(engine.toolkit()),
	_renderer(engine.renderer()), _mode(mode), _bench(engine.renderer(), engine.kinds()),
	_hands(_bench, engine.toolkit().touch()), _leaving(false),
	_together(engine.toolkit().isLatest()), _area(0, 0, kBinLeft, LaterEngine::kGoalTop),
	_binUi(engine.toolkit(), !_together ? "PARTSBIN" : mode == kModeTwoPlayers ? "PLAYTWO" : mode == kModePlay ? "PLAY" : mode == kModeBuilder ? "BUILDGUIDED" : "BUILD"),
	_panelUi(engine.toolkit(), "CNTRLPNL"), _goalUi(engine.toolkit(), mode == kModeTwoPlayers ? "GOALHBAR" : "GOALBAR"), _tallBin(false), _panelOpen(false), _goalLine(0), _puzzle(0),
	_homeMade(false), _changed(false), _testing(false), _page(0), _sceneryPage(false), _sort(kSortAll), _binMost(0), _goalRight(0),
	_ticks(0), _button(0), _buttonHeld(false), _hintsShown(false),
	_heldHint(-1), _chosenHint(-1), _turn(0), _turnStarted(false), _games(3), _clock(0), _turnPart(-1), _pressedPart(-1), _pressedEnd(-1), _turnBefore(-1),
	_step(0), _tried(false), _saved(false), _advanced(false), _steps(0), _asking(false) {
	_wins[0] = _wins[1] = 0;
	_times[0] = _times[1] = 0;

	// Where what the puzzle is about was on a window of its own, put it where
	// it is for two players.
	if (mode != kModeTwoPlayers && !_goalUi.item(kGoalBar) && _goalUi.item(kGoalBox)) {
		_goalUi.item(kGoalBox)->box = Common::Rect(22, 7, 591, 56);
		_goalUi.add(kGoalBar, InterfaceItem::kPicture, Common::Rect(639, 64), true, 1, true);
	}

	_goalUi.move(0, LaterEngine::kGoalTop);

	if (_together) {
		static const char *const kUnused[] = {"LIGHTBULB", "RUN"};

		if (const InterfaceItem *const area = _binUi.named("PLAYFIELD"))
			_area = area->box;

		for (uint i = 0; i < ARRAYSIZE(kUnused); i++)
			_binUi.showNamed(kUnused[i], false);

		if (InterfaceItem *const goal = _binUi.named("GOAL_TEXT")) {
			goal->textFlags = TextStyle::kLeft;
			_goalRight = goal->box.right;
		}
	}

	openPanel(!_together && isBuilding());
}

BoardScreen::~BoardScreen() {
	_engine.setPlainPointer(kPointerPlain);
	_engine.setMachine(nullptr);
	_engine.setCarrying(false);
	_tallGoal.free();

	for (uint i = 0; i < kSortCount; i++)
		_tallSorts[i].free();
}

void showBoard(LaterEngine &engine, BoardMode mode, uint tour) {
	if (mode == kModeTour) {
		engine.playTour(tour);
		return;
	}

	BoardScreen(engine, mode).run();
}

// Getting a puzzle on the board

void BoardScreen::open(const Level &level, bool workshop) {
	_level = level;
	_engine.kinds().setGravity(level.gravity(), level.airPressure());
	_bench.open(level, workshop);
	_hands.forget();
	_turnPart = _pressedPart = -1;
	_page = 0;
	_goalLine = 0;
	_changed = false;
	_heldHint = _chosenHint = -1;
	setUpBin();
	layOutBin();
}

void BoardScreen::openPuzzle(uint puzzle) {
	Level level;

	if (!_engine.loadPuzzle(puzzle, level)) {
		warning("There is no puzzle %s", _engine.puzzleFile(puzzle).c_str());
		_leaving = true;
		return;
	}

	_puzzle = puzzle;
	_homeMade = false;
	_hintsShown = _together;

	if (_mode == kModePlay)
		_engine.player().puzzle = puzzle;

	open(level, false);
	_engine.playMusic(level.music());
}

void BoardScreen::openMachine(const Level &level) {
	_homeMade = true;
	_hintsShown = false;
	open(level, isBuilding());
	_engine.playMusic(level.music());
}

void BoardScreen::keepMachine() {
	static Common::MemoryWriteStreamDynamic *machine = nullptr;

	delete machine;
	machine = nullptr;

	if (isBuilding() && !_bench.isEmpty()) {
		machine = new Common::MemoryWriteStreamDynamic(DisposeAfterUse::YES);
		_bench.level().saveLater(*machine, _bench.parts(), _engine.kinds());
	}

	_engine.setMachine(machine);
}

void BoardScreen::changed() {
	_changed = true;
	keepMachine();
}

void BoardScreen::restart() {
	const bool hints = _hintsShown;
	const Level level = _level;

	open(level, isBuilding());
	_hintsShown = hints;
}

void BoardScreen::showCard() {
	const uint category = _engine.categoryOf(_puzzle);

	// The first ones of all, and of those that are no lesson, have an introduction.
	if (_together && !_homeMade && category <= kEasyPuzzles && _puzzle == _engine.firstPuzzle(category) && _engine.player().puzzles[_puzzle] == kPuzzleNew) {
		draw(false);
		showIntroduction(_engine, category);
	}

	draw();

	if (_homeMade)
		showPuzzleCard(_engine, kHomeMadePuzzles, 0, _level.title(), goalText());
	else
		showPuzzleCard(_engine, _engine.categoryOf(_puzzle), _puzzle - _engine.firstPuzzle(_engine.categoryOf(_puzzle)) + 1, _level.title(), goalText(), goalVoice());
}

Common::String BoardScreen::goalText() const {
	const Common::String &goal = _bench.level().goal();

	if (goal.empty() && _together) {
		static const uint kSection = 4, kTypeIt = 21;

		return isBuilding() ? _toolkit.message(kSection, kTypeIt) : goal;
	}

	return goal.empty() ? _engine.systemText(2) : goal;
}

/** Contraptions has all of it on a line above the board. */
Common::String BoardScreen::titleText() const {
	static const uint kNames = 6, kFirstName = 3, kBuilding = 4, kTypeIt = 20;
	const Common::String &title = _bench.level().title();

	if (isBuilding())
		return title.empty() ? _toolkit.message(kBuilding, kTypeIt) : title;

	if (_homeMade)
		return _toolkit.message(kNames, kFirstName + kHomeMadePuzzles) + " : " + title;

	const uint category = _engine.categoryOf(_puzzle);

	return _toolkit.message(kNames, kFirstName + category) + Common::String::format(" # %u : ", _puzzle - _engine.firstPuzzle(category) + 1) + title;
}

// Drawing

Graphics::Surface BoardScreen::boardOnScreen() {
	return _engine.screen().getSubArea(_area);
}

Common::Point BoardScreen::mouse() const {
	return _engine.input().mouse - Common::Point(_area.left, _area.top);
}

uint32 BoardScreen::backColor(const Graphics::Surface &board) const {
	// Whose turn it is can be told from afar.
	if (_together && _mode == kModeTwoPlayers)
		return _turn ? board.format.RGBToColor(148, 165, 255) : board.format.RGBToColor(255, 123, 123);

	return _turnStarted ? _renderer.color(board, _turn ? 9 : 12) : _toolkit.boardColor(board, _bench.level().backgroundColor());
}

void BoardScreen::drawBoard(const Common::Array<Part> &parts, const Common::Array<LightRun> *lights) {
	Graphics::Surface board = boardOnScreen();

	board.fillRect(Common::Rect(board.w, board.h), backColor(board));

	if (isBuilding() || _engine.prefers(kPrefersScenery)) {
		_renderer.drawAnimatedParts(board, parts, lights);
		return;
	}

	Common::Array<Part> shown = parts;

	for (uint i = 0; i < shown.size(); i++) {
		if (shown[i].flags3 & kPartScenery)
			shown[i].placement = kPlacementBin;
	}

	_renderer.drawAnimatedParts(board, shown, lights);
}

void BoardScreen::draw(bool withParts) {
	// There are less of them next to each other when it is held upright.
	if (_together && _tallBin != _engine.tall().isTall()) {
		setUpBin();
		layOutBin();
	}

	// Everything else is around the board, and in one piece.
	if (_together)
		drawBin();

	// There is nothing yet while the professor talks about it.
	if (!withParts) {
		boardOnScreen().fillRect(Common::Rect(_area.width(), _area.height()), _engine.screen().format.RGBToColor(0, 223, 255));
		return;
	}

	drawBoard(_bench.shown(), nullptr);
	drawHints();
	drawTools();
	drawLinking();

	if (!_together)
		drawBin();

	if (_panelOpen)
		_panelUi.draw(_engine.screen(), _buttonHeld ? _button : 0);

	drawGoal();

	// What is taken over there goes over everything.
	if (!_hands.isEmpty() && _hands.isOutside()) {
		if (_hands.isWaiting())
			drawTaken();
		else
			drawIcon(_bench.parts()[_hands.held()].type, _engine.input().mouse.x, _engine.input().mouse.y);
	}

	layOutTall();
}

void BoardScreen::layOutTall(bool running) {
	static const int kGap = 6;
	static const int kPartRows = 2;
	static const int kPartHeight = 48;
	static const int kCellPitch = 64;
	static const int kMargin = 3;
	static const uint16 kButtons[] = {kBinPlay, kBinPanel, kBinPuzzle, kBinWorkshop, kBinTwoPlayers, kBinEndTurn, kBinTour,
									  kBinBuilder, kBinShowScenery, kBinHideScenery};
	static const int kButtonsHeight = 39;
	static const byte kTrayColor = 11, kTrayLight = 14, kTrayDark = 0;
	static const byte kPanelColor = 6;
	static const int kBinEdge = 2;

	_engine.setCarrying(!running && (!_hands.isEmpty() || _heldHint >= 0 || _pressedPart >= 0 || _button || isAtPanel()));

	if (!_engine.tall().isTall()) {
		// All of it is there, but the board may be looked at from nearer.
		if (_together)
			_engine.tall().showBoard(_area);
		else
			_engine.tall().showBoard(Common::Rect(kBinLeft, LaterEngine::kGoalTop), _panelOpen && !running ? kPanelRight : 0);

		return;
	}

	if (_together) {
		layOutLatestTall(running);
		return;
	}

	TallScreen &tall = _engine.tall();
	const uint perRow = TallScreen::kWidth / kCellPitch;

	tall.showBoard(Common::Rect(kBinLeft, LaterEngine::kGoalTop), _panelOpen && !running ? kPanelRight : 0);

	// The parts, as many next to each other as there is room for.
	const int parts = tall.below();
	int y = parts;

	for (uint i = 0; i < _cells.size(); i += perRow) {
		int highest = 0;

		for (uint k = i; k < MIN<uint>(i + perRow, _cells.size()); k++) {
			Common::Rect box = _cells[k].box;

			// Without the edge of the bin, which is at the right of each
			box.right -= kBinEdge;
			tall.add(box, (k - i) * kCellPitch + (kCellPitch - box.width()) / 2, y);
			highest = MAX<int>(highest, box.height());
		}

		y += highest;
	}

	// What comes after them stays where it is when there are less of them.
	y = MAX(y, parts + kPartRows * kPartHeight) + kGap;
	tall.addTray(Common::Rect(2, parts - 4, TallScreen::kWidth - 2, y - 2), kTrayColor, kTrayLight, kTrayDark);
	y += kGap;

	if (_mode == kModeTwoPlayers) {
		const Common::Rect scores(0, LaterEngine::kGoalTop, TallScreen::kWidth, LaterEngine::kScreenHeight);

		tall.add(scores, 0, y);
		y += scores.height() + kGap;
	}

	y = addTallGoal(goalText(), false, y) + kGap;

	// And the buttons, without the panel that they are on: it goes from orange
	// over yellow to white, in three colours or in many.
	Common::Array<byte> bare;
	byte palette[256 * 3];

	g_system->getPaletteManager()->grabPalette(palette, 0, 256);
	bare.push_back(kPanelColor);

	for (int i = 0; i < 256; i++) {
		const byte *const color = palette + i * 3;

		if (i != kPanelColor && color[0] >= 225 && color[1] >= 160)
			bare.push_back(i);
	}

	int x = TallScreen::kCorner;

	for (uint i = 0; i < ARRAYSIZE(kButtons); i++) {
		const InterfaceItem *const item = _binUi.item(kButtons[i]);

		// While it runs there is a flag in place of the first of them.
		if (!item || (item->hidden && !(running && kButtons[i] == kBinPlay)))
			continue;

		tall.add(item->box, x, y + (kButtonsHeight - item->box.height()) / 2);
		tall.setBare(item->box, bare.begin(), bare.size());
		x += item->box.width() + 2;
	}

	const InterfaceItem *const previous = _binUi.item(kBinPrevious);
	const InterfaceItem *const next = _binUi.item(kBinNext);

	if (previous && next) {
		Common::Rect box = previous->box;

		box.extend(next->box);
		tall.add(box, TallScreen::kWidth - box.width() - kMargin, y + (kButtonsHeight - box.height()) / 2);
		tall.setBare(box, bare.begin(), bare.size());
	}
}

/** Contraptions has the parts in a row of eight, which makes two of them here. */
void BoardScreen::layOutLatestTall(bool running) {
	static const int kGap = 6;
	static const int kPartRows = 2;
	static const int kArrow = 38;
	static const int kScoreWidth = 118;
	static const uint16 kButtons[] = {kPanelHint, kPanelBuilder, kBinEndTurn, kBinPanel};
	static const uint16 kLast[] = {kBinPlay, kBinPuzzle};

	TallScreen &tall = _engine.tall();

	// Some of the buttons are there twice, with only one of them to be seen.
	const auto find = [&](uint16 id, bool hidden = false) -> const InterfaceItem * {
		for (uint i = 0; i < _binUi.items().size(); i++) {
			const InterfaceItem &item = _binUi.items()[i];

			if (item.id == id && (!item.hidden || hidden))
				return &item;
		}

		return nullptr;
	};

	tall.showBoard(_area);

	const int parts = tall.below();

	if (_panelOpen && !running) {
		// Those of the panel take the place of the parts, each with its name.
		static const uint16 kPanel[] = {kPanelClear, kPanelDisk, kPanelLock, kPanelTest, kPanelMusic, kPanelGravity};
		static const int kHalf = 47;
		static const uint kMostInRow = 4;

		Common::Array<Common::Rect> boxes, lamps;

		for (uint i = 0; i < ARRAYSIZE(kPanel); i++) {
			const InterfaceItem *const item = find(kPanel[i]);

			if (!item)
				continue;

			const int middle = (item->box.left + item->box.right) / 2;

			// The last one has the longest name, which is not quite under it.
			const int more = kPanel[i] == kPanelGravity ? 9 : 0;

			lamps.push_back(item->box);
			boxes.push_back(Common::Rect(middle - kHalf, item->box.top - 11, middle + kHalf + more, item->box.bottom + 28));
		}

		const uint inRow = boxes.size() > kMostInRow ? (boxes.size() + 1) / 2 : boxes.size();

		for (uint i = 0; i < boxes.size(); i += inRow) {
			const uint count = MIN<uint>(inRow, boxes.size() - i);
			const int y = parts + (int)(i / inRow) * kRowHeight;

			tall.addRow(Common::Array<Common::Rect>(&boxes[i], count), Common::Array<Common::Rect>(&lamps[i], count),
						Common::Rect(0, y, TallScreen::kWidth, y + kRowHeight));
		}
	} else if (const InterfaceItem *const list = _binUi.named("PARTSBIN")) {
		static const int kTrayEdge = 4;
		const int half = kRowCells / kPartRows * rowPitch(list->box);
		const Graphics::PixelFormat &format = _engine.screen().format;

		tall.addTray(Common::Rect(0, parts - 4, half + 2 * kTrayEdge, parts + kPartRows * kRowHeight + 4), format.RGBToColor(197, 214, 214),
					 format.RGBToColor(255, 214, 0), format.RGBToColor(120, 92, 0));

		for (int i = 0; i < kPartRows; i++) {
			const int x = list->box.left + i * half;

			tall.add(Common::Rect(x, list->box.top, x + half, list->box.top + kRowHeight), kTrayEdge, parts + i * kRowHeight);
		}

		// The buttons for the others are small, so make them larger.
		const uint16 kArrows[] = {kBinPrevious, kBinNext};

		for (uint i = 0; i < ARRAYSIZE(kArrows); i++) {
			const InterfaceItem *const item = find(kArrows[i]);
			const int taken = half + 2 * kTrayEdge;
			const int x = taken + (TallScreen::kWidth - taken - kArrow) / 2;
			const int y = parts + (int)i * kRowHeight + (kRowHeight - kArrow) / 2;

			if (item) {
				tall.add(item->box, Common::Rect(x, y, x + kArrow, y + kArrow), item->box);
				tall.setRound(item->box);
			}
		}
	}

	int y = parts + kPartRows * kRowHeight + kGap;

	if (isBuilding())
		y = addTallSorts(y + kGap / 2) + kGap;

	int below = y;
	int left = 0;

	if (_mode == kModeTwoPlayers) {
		// The clock, and who has won how many.
		const Common::Rect scores(8, 378, 206, 545);
		const int height = scores.height() * kScoreWidth / scores.width();

		tall.add(scores, Common::Rect(kGap, y, kGap + kScoreWidth, y + height), scores);
		left = kGap + kScoreWidth;
		below = y + height;
	}

	y = MAX(below, addTallGoal(goalText(), false, y, left)) + kGap;

	const auto row = [&](const uint16 *ids, uint count, int from, int height) {
		Common::Array<Common::Rect> boxes;

		for (uint i = 0; i < count; i++) {
			// While it runs there is something that turns in place of the button.
			if (const InterfaceItem *const item = find(ids[i], running && ids[i] == kBinPlay))
				boxes.push_back(item->box);
		}

		tall.addRow(boxes, Common::Rect(from, y, TallScreen::kWidth, y + height));
		y += height + kGap;
	};

	row(kButtons, ARRAYSIZE(kButtons), 0, 32);
	row(kLast, ARRAYSIZE(kLast), TallScreen::kCorner, 48);

	if (const InterfaceItem *const start = find(kBinPlay, running))
		tall.setRound(start->box);
}

/**
 * What the parts can be sorted by, for the bin of Contraptions. On the wide
 * screen the names are in the picture behind the lamps, and too close to each
 * other to be cut out. Where the room below it starts.
 */
int BoardScreen::addTallSorts(int y) {
	static const char *const kNames[kSortCount] = {
		"All", "Scenery", "Gear", "Rope", "Balls", "Walls", "Electric", "Fire", "Laser", "Critter", "Program", "Misc."
	};
	static const int kInRow = 6;
	static const int kPitch = TallScreen::kWidth / kInRow;
	static const int kHeight = 34;
	static const int kLamp = 20;
	static const int kBetween = 2;
	static const uint kFont = 2;

	const Graphics::Surface &screen = _engine.screen();

	for (int i = 0; i < kSortCount; i++) {
		const InterfaceItem *const item = _binUi.item(kBinSorts + i);

		if (!item || item->hidden)
			return y;

		Graphics::Surface &cell = _tallSorts[i];
		const Common::Rect all(kPitch - kBetween, kHeight);

		if (!cell.getPixels())
			cell.create(all.width(), all.height(), screen.format);

		cell.fillRect(all, _sort == (BinSort)i ? cell.format.RGBToColor(0, 228, 255) : cell.format.RGBToColor(197, 214, 214));
		cell.frameRect(all, cell.format.RGBToColor(110, 110, 110));

		// Only what is round of the lamp, without the wire to the next one
		Graphics::Surface *const lamp = screen.getSubArea(item->box).scale(kLamp, kLamp, true);
		const int left = (all.width() - kLamp) / 2;

		for (int down = 0; down < kLamp; down++) {
			for (int across = 0; across < kLamp; across++) {
				if (Common::Point(across * 2 + 1, down * 2 + 1).sqrDist(Common::Point(kLamp, kLamp)) <= kLamp * kLamp)
					memcpy(cell.getBasePtr(left + across, 2 + down), lamp->getBasePtr(across, down), cell.format.bytesPerPixel);
			}
		}

		lamp->free();
		delete lamp;

		TextStyle style;

		style.font = kFont;
		_toolkit.drawText(cell, kNames[i], Common::Rect(0, kLamp - 2, all.width(), kHeight - 3), style);
		_engine.tall().add(cell, item->box, i % kInRow * kPitch + kBetween, y + i / kInRow * (kHeight + kBetween));
	}

	return y + kSortCount / kInRow * (kHeight + kBetween);
}

/** What the puzzle is about, in lines that are not as wide. Where the room below it starts. */
int BoardScreen::addTallGoal(const Common::String &text, bool cursor, int y, int left) {
	static const int kMargin = 6;
	static const int kLeast = 3;

	// It stands for the one below the board.
	static const int kLeft = 22;
	static const int kTop = LaterEngine::kGoalTop + 7;

	const int width = TallScreen::kWidth - left - 2 * kMargin;
	const InterfaceItem *const goal = _together ? _binUi.named("GOAL_TEXT") : nullptr;
	Common::Rect target(kLeft, kTop, kLeft + width, kTop + 1);
	TextStyle style;
	Common::StringArray lines;

	style.edges = 3;

	if (goal) {
		target = goal->box;
		style.edges = 0;
		style.font = goal->font;
	}

	style.writing = cursor;
	_toolkit.breakText(Toolkit::plainText(text, style), width - 2 * kMargin, style.font, lines);

	const int height = MAX<int>(lines.size(), kLeast) * _toolkit.font(style.font).getFontHeight() + 8;

	if (_tallGoal.w != width || _tallGoal.h != height) {
		_tallGoal.free();
		_tallGoal.create(width, height, _engine.screen().format);
	}

	if (goal) {
		// The same as behind it on the wide screen.
		_tallGoal.fillRect(Common::Rect(width, height), _tallGoal.format.RGBToColor(0, 228, 255));
		_tallGoal.frameRect(Common::Rect(width, height), _tallGoal.format.RGBToColor(110, 110, 110));
	} else {
		target.bottom = kTop + height;
		_tallGoal.fillRect(Common::Rect(width, height), 15);
		_tallGoal.frameRect(Common::Rect(width, height), 0);
		_tallGoal.frameRect(Common::Rect(1, 1, width - 1, height - 1), 14);
	}

	_toolkit.drawText(_tallGoal, text, Common::Rect(kMargin, 0, width - kMargin, height), style);
	_engine.tall().add(_tallGoal, target, left + kMargin, y);
	return y + height;
}

/** Have what shows of the goal begin some lines further on. */
void BoardScreen::scrollGoal(int by) {
	InterfaceItem *const goal = _binUi.named("GOAL_TEXT");
	Common::StringArray lines;
	Common::String text;

	if (!goal)
		return;

	const uint count = goal->box.height() / _toolkit.font(goal->font).getFontHeight();
	const InterfaceItem *const bar = _binUi.named("GOAL_SCROLL");

	goal->box.right = _goalRight;
	_toolkit.breakText(goalText(), goal->box.width(), goal->font, lines);

	// The bar only takes room when it is needed.
	if (lines.size() > count && bar) {
		goal->box.right = MIN<int>(_goalRight, bar->box.left - 1);
		_toolkit.breakText(goalText(), goal->box.width(), goal->font, lines);
	}

	_goalLine = CLIP<int>((int)_goalLine + by, 0, MAX<int>(0, (int)lines.size() - (int)count));

	for (uint i = _goalLine; i < lines.size() && i < _goalLine + count; i++)
		text += lines[i] + "\n";

	goal->setText(text);
	_binUi.showNamed("GOAL_SCROLL", lines.size() > count);
	_binUi.setKnob(kGoalKnob, kGoalTrack, _goalLine, (int)lines.size() - (int)count);
}

/** Only the puzzles that come with it are read out. */
Common::String BoardScreen::goalVoice() const {
	const uint category = _engine.categoryOf(_puzzle);

	if (!_together || isBuilding() || _homeMade)
		return "";

	return Common::String::format("GOAL%02u%02u.WAV", category, _engine.numberOf(_puzzle));
}

Common::String BoardScreen::hintVoice(uint hint) const {
	const uint category = _engine.categoryOf(_puzzle);

	if (!_together || isBuilding() || _homeMade)
		return "";

	return Common::String::format("HINT%u%u%02u.WAV", hint + 1, category, _engine.numberOf(_puzzle));
}

void BoardScreen::sayGoal() {
	const Common::String voice = goalVoice();

	_engine.hush();

	if (!voice.empty())
		_engine.say(voice);
}

void BoardScreen::drawGoal() {
	if (_together)
		return;

	static const uint kLightEdges = 3;

	TextStyle style;

	style.edges = kLightEdges;
	style.align = TextStyle::kBlock;

	_goalUi.draw(_engine.screen());

	const InterfaceItem *const box = _goalUi.item(_mode == kModeTwoPlayers ? kGoalTwoBox : kGoalBox);

	if (box)
		_toolkit.drawText(_engine.screen(), goalText(), box->box, style);
}

/** Dashes go round a box, and move on. */
void BoardScreen::drawDashes(const Common::Rect &box, uint color) {
	static const int kUp = 3;
	static const int kStep = 4;

	const Graphics::Surface *const across = _renderer.picture("HANDLES.BMP", color);
	const Graphics::Surface *const down = _renderer.picture("HANDLES.BMP", kUp + color);
	Graphics::Surface board = boardOnScreen();

	if (!across || !down)
		return;

	const auto part = [&](const Graphics::Surface &picture, int x, int y, int width, int height, int from) {
		const Common::Rect all(x, y, x + width, y + height);
		const Common::Rect shown = all.findIntersectingRect(Common::Rect(board.w, board.h));

		if (shown.isEmpty())
			return;

		Graphics::Surface area = board.getSubArea(shown);
		const bool flat = &picture == across;
		const int length = flat ? picture.w - kStep : picture.h - kStep;

		for (int at = 0; at < (flat ? width : height); at += length)
			_renderer.blit(area, picture, x - shown.left + (flat ? at - from : 0), y - shown.top + (flat ? 0 : at - from));
	};

	const int step = _ticks % kStep;

	part(*across, box.left, box.top - 1, box.width(), across->h, kStep - 1 - step);
	part(*across, box.left, box.bottom - 1, box.width(), across->h, step);
	part(*down, box.left - 1, box.top, down->w, box.height(), step);
	part(*down, box.right - 1, box.top, down->w, box.height(), kStep - 1 - step);
}

void BoardScreen::drawTool(const BoardTool &tool, bool over) {
	static const byte kSequences[][2] = {
		// How it is, and what it goes through while it is pointed at.
		{25, 25}, {24, 24}, {23, 23}, {22, 22}, {8, 20}, {14, 14}, {13, 13}, {2, 2}, {16, 16}, {18, 18}, {21, 21}, {26, 26}, {27, 27}
	};

	const Animation *const art = _toolkit.animation("HANDLES.ANM");
	Graphics::Surface board = boardOnScreen();

	if (!art)
		return;

	int start = art->startOf(kSequences[tool.kind][over]);

	// Contraptions leaves out one of how they are.
	if (art->sequenceAt(start) != kSequences[tool.kind][over])
		start = art->startOf(kSequences[tool.kind][1]);

	uint length = 1;

	while (start + length < art->length() && !art->sequenceAt(start + length))
		length++;

	const uint frame = start + (over ? _ticks / 2 % length : 0);

	_renderer.drawAnimation(board, *art, art->frameFor(frame), tool.box.left, tool.box.top);
}

void BoardScreen::drawTools() {
	static const uint kFits = 1;
	static const uint kBlocked = 2;

	for (uint i = 0; _chosenHint >= 0 && isBuilding() && i < _hintTools.size(); i++)
		drawTool(_hintTools[i], _hintTools[i].box.contains(mouse()));

	if (_hands.chosen() < 0 || _hands.isOutside() || _hands.holding() == Hands::kLink)
		return;

	const Common::Rect box = _bench.boxOf(_hands.chosen());

	if (_hands.holding() == Hands::kPart || _hands.holding() == Hands::kSide) {
		drawDashes(box, _hands.fits() ? kFits : kBlocked);

		if (!_hands.fits()) {
			Graphics::Surface board = boardOnScreen();

			board.drawLine(box.left + 1, box.top, box.right, box.bottom - 1, _renderer.color(board, 0));
			board.drawLine(box.right, box.top, box.left + 1, box.bottom - 1, _renderer.color(board, 0));
			board.drawLine(box.left, box.top, box.right - 1, box.bottom - 1, _renderer.color(board, 12));
			board.drawLine(box.right - 1, box.top, box.left, box.bottom - 1, _renderer.color(board, 12));
		}

		return;
	}

	drawDashes(box, 0);

	const BoardTool *const over = _hands.toolAt(mouse().x, mouse().y);

	for (uint i = 0; i < _hands.tools().size(); i++)
		drawTool(_hands.tools()[i], &_hands.tools()[i] == over);
}

void BoardScreen::drawLinking() {
	static const byte kCanColor = 0x88;
	static const byte kFromColor = 0x87;

	if (_hands.holding() != Hands::kLink || _hands.isOutside())
		return;

	const Part &link = _bench.parts()[_hands.held()];
	const Common::Point mouse = this->mouse();
	Graphics::Surface board = boardOnScreen();
	uint slot;
	const int over = _bench.linkable(link, mouse.x, mouse.y, slot);

	const auto mark = [&](uint part, uint at, byte color) {
		static const int kAround = 8;
		const Common::Point point = _bench.anchorOf(link, part, at);
		Common::Rect box(point.x - kAround, point.y - kAround, point.x + kAround, point.y + kAround);

		if (Common::Rect(board.w, board.h).contains(box))
			board.frameRect(box, _renderer.color(board, color));
	};

	if (over >= 0 && over != _hands.linkFrom())
		mark(over, slot, kCanColor);

	if (_hands.linkFrom() < 0)
		return;

	mark(_hands.linkFrom(), _hands.linkSlot(), kFromColor);

	Common::Point from = _bench.anchorOf(link, _hands.linkFrom(), _hands.linkSlot());

	const auto stretch = [&](const Common::Point &to) {
		static const byte kDark = 0;
		static const byte kRope = 6;

		board.drawLine(from.x, from.y - 1, to.x, to.y - 1, _renderer.color(board, kDark));
		board.drawLine(from.x, from.y + 1, to.x, to.y + 1, _renderer.color(board, kDark));
		board.drawLine(from.x, from.y, to.x, to.y, _renderer.color(board, link.drivesLink() ? kDark : kRope));
		from = to;
	};

	for (uint i = 0; i < _hands.linkPulleys().size(); i++)
		stretch(_bench.anchorOf(link, _hands.linkPulleys()[i], 0));

	stretch(Common::Point(CLIP<int>(mouse.x, 1, board.w - 2), CLIP<int>(mouse.y, 1, board.h - 2)));
}

void BoardScreen::drawHints() {
	if (!_hintsShown)
		return;

	// A hand that points down or up, and to either side.
	const uint kHandDown = _together ? 45 : 41, kHandUp = kHandDown + 1;
	static const int kFlippedShift = 4;
	const Common::Array<Hint> &hints = _bench.level().hints();
	Graphics::Surface board = boardOnScreen();

	for (uint i = 0; i < hints.size(); i++) {
		const bool flipped = (hints[i].iconFlip & 1) != 0;
		const Graphics::Surface *const picture = _renderer.picture("HANDLES.BMP", hints[i].iconFlip > 1 ? kHandUp : kHandDown);

		if (picture && !hints[i].text.empty())
			_renderer.blit(board, *picture, hints[i].x - (flipped ? kFlippedShift : 0), hints[i].y, flipped, false);
	}
}

// The bin

const Graphics::Surface *BoardScreen::icon(uint16 type) const {
	static const byte kPerFile[] = {28, 27, 28, 27, 22, 32, 25, 29, 36, 27};
	uint number = type;

	if (_together)
		return _renderer.picture("PARTICONS.TBB", type);

	for (uint i = 0; i < ARRAYSIZE(kPerFile); i++) {
		if (number < kPerFile[i])
			return _renderer.picture(Common::String::format("ICONS%u.BMP", i + 1), number);

		number -= kPerFile[i];
	}

	return nullptr;
}

void BoardScreen::drawIcon(uint16 type, int x, int y) {
	const Graphics::Surface *const picture = icon(type);

	if (picture)
		_renderer.blit(_engine.screen(), *picture, x - picture->w / 2, y - picture->h / 2);
}

/** With a finger there is no pointer to say what was taken out of the bin, so it is marked there. */
void BoardScreen::drawTaken() {
	static const int kRoom = 3;

	const uint16 type = _bench.parts()[_hands.held()].type;
	const Graphics::Surface *const picture = icon(type);

	if (!picture)
		return;

	Graphics::Surface &screen = _engine.screen();
	Common::Point at = _engine.input().mouse;
	Common::Rect box(picture->w, picture->h);
	Common::Rect room(screen.w, screen.h);

	// The last one is not there any more, so it stays where it was pressed.
	for (uint i = 0; i < _cells.size(); i++) {
		if (_cells[i].entry.type == type) {
			at = Common::Point((_cells[i].box.left + _cells[i].box.right) / 2, _cells[i].box.top + picture->h / 2);

			// What is above it may be somewhere else on an upright screen.
			room.top = MAX<int>(_cells[i].box.top, 0);
		}
	}

	box.translate(at.x - picture->w / 2, at.y - picture->h / 2);
	box.grow(kRoom);
	box.clip(room);

	if (box.isEmpty())
		return;

	screen.fillRect(box, screen.format.bytesPerPixel == 1 ? _renderer.color(screen, 14) : screen.format.RGBToColor(255, 255, 0));
	screen.frameRect(box, _renderer.color(screen, 0));
	drawIcon(type, at.x, at.y);
}

void BoardScreen::setUpBin() {
	static const uint16 kModes[] = {kBinPuzzle, kBinWorkshop, kBinTwoPlayers, kBinEndTurn, kBinTour, kBinBuilder};
	static const int kTurnHeight = 30;

	if (_together) {
		// Its other buttons take the place of the lower half of the bin.
		static const char *const kOthers[] = {
			"HIDE_OPTIONS", "OPTIONS_BAR", "PARTSBIN_SCROLL2", "ENVIRONMENT", "PREFERENCES", "LOAD", "SAVELOAD", "CLEAR",
			"TESTRUN", "LOCK"
		};

		for (uint i = 0; i < ARRAYSIZE(kOthers); i++)
			_binUi.showNamed(kOthers[i], _panelOpen);

		for (uint i = 0; i < kSortCount; i++) {
			if (InterfaceItem *const button = _binUi.item(kBinSorts + i)) {
				// Held upright there is room for them next to the parts.
				button->hidden = !_panelOpen && !(isBuilding() && _engine.tall().isTall());
				button->on = _sort == (BinSort)i;
			}
		}

		_binUi.showNamed("OPTION_LIGHTS", _panelOpen);
		_binUi.showNamed("GOAL", !isBuilding());

		const bool solved = _mode == kModePlay && !_homeMade && _puzzle < _engine.puzzleCount() && _engine.player().puzzles[_puzzle] == kPuzzleSolved;

		_binUi.showNamed("LIGHTBULB", solved);
		_binUi.showNamed("OPTIONS", !_panelOpen);
		_binUi.showNamed("PARTSBIN_SCROLL", !_panelOpen);

		scrollGoal(0);

		if (InterfaceItem *const title = _binUi.named("TITLE"))
			title->setText(titleText());

		return;
	}

	for (uint i = 0; i < ARRAYSIZE(kModes); i++)
		_binUi.show(kModes[i], false);

	switch (_mode) {
	case kModePlay:
		_binUi.show(kBinPuzzle);
		break;
	case kModeWorkshop:
		_binUi.show(kBinWorkshop);
		break;
	case kModeTwoPlayers:
		_binUi.show(kBinTwoPlayers);
		_binUi.show(kBinEndTurn);
		break;
	default:
		_binUi.show(kBinBuilder);
		break;
	}

	InterfaceItem *const window = _binUi.item(kBinWindow);
	InterfaceItem *const list = _binUi.item(kBinList);

	if (_mode == kModeTwoPlayers && list && list->box.bottom > 81 + 247 - kTurnHeight) {
		list->box.bottom -= kTurnHeight;

		if (window)
			window->box.bottom -= kTurnHeight;
	}

	// It says where the parts go, and is not to be seen.
	_binUi.show(kBinList, false);

	const bool pressed = isBuilding() ? _sceneryPage : !_engine.prefers(kPrefersScenery);

	const bool scenery = !isBuilding() || !_engine.isDemo() || !_engine.isForWindows();

	_binUi.show(kBinShowScenery, scenery && !pressed);
	_binUi.show(kBinHideScenery, scenery && pressed);
}

void BoardScreen::layOutBin() {
	static const uint kMostCells = 10;
	static const int kBelow = 15;

	if (_together) {
		layOutRows();
		return;
	}

	const InterfaceItem *const list = _binUi.item(kBinList);

	if (!list)
		return;

	const auto heightOf = [&](uint entry) {
		const Graphics::Surface *const picture = icon(_entries[entry].type);

		return (picture ? picture->h : 0) + kBelow;
	};

	_bench.listBin(isBuilding() && _sceneryPage, _engine.isDemo(), _entries);

	_pages.clear();
	_cells.clear();

	for (uint at = 0; at < _entries.size();) {
		int height = 0;
		uint count = 0;

		_pages.push_back(at);

		while (at < _entries.size() && count < kMostCells && height + heightOf(at) <= list->box.height()) {
			height += heightOf(at++);
			count++;
		}

		if (!count)
			at++;
	}

	if (_pages.empty())
		return;

	_page = MIN<uint>(_page, _pages.size() - 1);

	const uint end = _page + 1 < _pages.size() ? _pages[_page + 1] : _entries.size();
	int y = list->box.top;

	for (uint i = _pages[_page]; i < end; i++) {
		const int height = heightOf(i);
		Cell cell;

		cell.entry = _entries[i];
		cell.box = Common::Rect(list->box.left, y, list->box.right, y + height);
		_cells.push_back(cell);
		y += height;
	}
}

/** On a screen that is held upright, half of a row makes one of its own. */
void BoardScreen::layOutTallRows(const Common::Rect &list) {
	static const uint kStep = kRowCells / 2;
	static const int kNumberHeight = 11;
	const int wide = rowPitch(list);

	_pages.clear();
	_cells.clear();

	for (uint at = 0; !at || at + kRowCells < _entries.size() + kStep; at += kStep)
		_pages.push_back(at);

	_binMost = (int)_pages.size() - 1;
	_page = MIN<uint>(_page, _binMost);
	_binUi.showNamed("PARTSBIN_SCROLL2", _panelOpen && _binMost);
	_binUi.showNamed("PARTSBIN_SCROLL", !_panelOpen && _binMost);

	for (uint i = 0; i < (uint)kRowCells && _pages[_page] + i < _entries.size(); i++) {
		Cell cell;

		cell.entry = _entries[_pages[_page] + i];

		const Graphics::Surface *const picture = icon(cell.entry.type);

		if (!picture)
			continue;

		const int x = list.left + (int)i * wide + (wide - picture->w) / 2;

		cell.box = Common::Rect(x, list.top, x + picture->w, list.top + MIN<int>(picture->h, kRowHeight - kNumberHeight));
		_cells.push_back(cell);
	}
}

/** Contraptions has as many next to each other as there is room for. */
void BoardScreen::layOutRows() {
	static const int kEdge = 8;
	static const int kGap = 4, kCountedGap = 16;
	static const int kKnobRoom = 25;

	const InterfaceItem *const list = _binUi.named(_panelOpen ? "PARTSBIN2" : "PARTSBIN");

	if (!list)
		return;

	const int gap = isBuilding() ? kGap : kCountedGap;
	int most = 0;

	if (isBuilding())
		_bench.listSorted(_sort, _entries);
	else
		_bench.listBin(false, false, _entries);

	// What counts is rows in one, and how far down it is in the other.
	if (_tallBin != _engine.tall().isTall()) {
		_tallBin = !_tallBin;
		_page = 0;
	}

	if (_tallBin) {
		layOutTallRows(list->box);
		return;
	}

	// There is less room if there are more of them than what is seen.
	for (uint withKnob = 0; withKnob < 2 && (!withKnob || most > 0); withKnob++) {
		const int across = list->box.width() - (withKnob ? kKnobRoom : 0);
		int x = kEdge, y = kEdge, high = 0;
		uint first = 0;

		_cells.clear();

		for (uint i = 0; i <= _entries.size(); i++) {
			const Graphics::Surface *const picture = i < _entries.size() ? icon(_entries[i].type) : nullptr;

			// Those of a row have their middles next to each other.
			if (i == _entries.size() || (picture && x + picture->w + kEdge >= across)) {
				for (; first < _cells.size(); first++)
					_cells[first].box.translate(0, (high - _cells[first].box.height()) / 2);

				y += high;
				x = kEdge;
				high = 0;
			}

			if (!picture)
				continue;

			Cell cell;

			cell.entry = _entries[i];
			cell.box = Common::Rect(x, y, x + picture->w, y + picture->h);
			_cells.push_back(cell);
			x += picture->w + gap;
			high = MAX<int>(high, picture->h + gap);
		}

		most = y - list->box.height();
	}

	_binMost = MAX(0, most);
	_page = MIN<uint>(_page, _binMost);

	for (uint i = 0; i < _cells.size(); i++)
		_cells[i].box.translate(list->box.left, list->box.top - (int)_page);

	_binUi.setKnob(kBinKnob, kBinTrack, _page, _binMost);
	_binUi.setKnob(kBinShortKnob, kBinShortTrack, _page, _binMost);
	_binUi.showNamed("PARTSBIN_SCROLL2", _panelOpen && _binMost);
	_binUi.showNamed("PARTSBIN_SCROLL", !_panelOpen && _binMost);
}

/** The bin of Contraptions, some of which may be cut off. */
void BoardScreen::drawRows() {
	static const uint kNumberFont = 2;

	const InterfaceItem *const list = _binUi.named(_panelOpen ? "PARTSBIN2" : "PARTSBIN");

	if (!list)
		return;

	Graphics::Surface bin = _engine.screen().getSubArea(list->box.findIntersectingRect(Common::Rect(_engine.screen().w, _engine.screen().h)));

	// What is around it leaves its place open.
	const InterfaceItem *const scroll = _binUi.named(_panelOpen ? "PARTSBIN_SCROLL2" : "PARTSBIN_SCROLL");
	const int across = _binMost && scroll ? CLIP<int>(scroll->box.left - list->box.left, 0, bin.w) : bin.w;

	bin.fillRect(Common::Rect(across, bin.h), bin.format.RGBToColor(197, 214, 214));

	for (uint i = 0; i < _cells.size(); i++) {
		const Graphics::Surface *const picture = icon(_cells[i].entry.type);
		Common::Rect box = _cells[i].box;

		box.translate(-list->box.left, -list->box.top);

		if (!picture || box.bottom <= 0 || box.top >= bin.h)
			continue;

		_renderer.blit(bin, *picture, box.left, box.top);

		// The row may be only half in.
		if (_cells[i].entry.count && box.bottom - 3 < bin.h) {
			TextStyle style;

			style.middle = false;
			style.font = kNumberFont;
			_toolkit.drawText(bin, Common::String::format("%u", _cells[i].entry.count), Common::Rect(box.left - 20, box.bottom - 3, box.right + 14, bin.h), style);
		}
	}
}

void BoardScreen::drawBin(bool running) {
	Graphics::Surface &screen = _engine.screen();

	if (_together) {
		InterfaceItem *const light = _binUi.named("RUN");

		if (light) {
			light->hidden = !running;
			light->picture = running ? _steps / 2 % _binUi.pictureCount(*light) : 0;
		}

		if (InterfaceItem *const hints = _mode == kModePlay ? _binUi.named("HINTS") : nullptr) {
			static const int kShowThem = 5, kHideThem = 15;

			hints->look = _hintsShown ? kHideThem : kShowThem;
		}
	}

	const Common::Point at = _engine.input().mouse;
	const bool pointed = _together && !running && !_toolkit.touch() && _hands.isEmpty();

	if (InterfaceItem *const edges = _together && _mode == kModeTwoPlayers ? _binUi.named("TRAY") : nullptr) {
		// They are of the color of whose turn it is. Of each there is one for
		// everything that may be next to them: how far it goes on, and the options.
		enum { kAlone, kWithScroll, kWithOptions, kWithBoth = 4 };

		edges->hidden = false;
		edges->picture = (_turn ? _binUi.pictureCount(*edges) / 2 : 0) +
						 (_panelOpen ? (_binMost ? kWithBoth : kWithOptions) : (_binMost ? kWithScroll : kAlone));
	}

	_binUi.show(kBinPlay, !running);
	_binUi.draw(screen, _buttonHeld ? _button : 0, pointed ? _binUi.buttonAt(at.x, at.y) : 0);

	if (_together && _mode == kModeTwoPlayers)
		drawRolls();

	const Animation *const art = _together ? nullptr : _toolkit.animation("PARTSBIN.ANM");

	// Another flag waves while it runs.
	if (running && art) {
		static const uint kFlag = 34;
		static const uint kLooks = 4;

		_renderer.drawAnimation(screen, *art, kFlag + _steps % kLooks, 0, 0);
	}

	if (_together) {
		drawRows();
		_binUi.drawNamed(screen, _panelOpen ? "PARTSBIN_SCROLL2" : "PARTSBIN_SCROLL", _buttonHeld ? _button : 0, pointed ? _binUi.buttonAt(at.x, at.y) : 0);
		return;
	}

	for (uint i = 0; i < _cells.size(); i++) {
		const Cell &cell = _cells[i];
		const Graphics::Surface *const picture = icon(cell.entry.type);

		if (!picture)
			continue;

		_renderer.blit(screen, *picture, cell.box.left + (cell.box.width() - picture->w) / 2, cell.box.top);

		if (cell.entry.count) {
			TextStyle style;

			style.middle = false;
			style.font = 2;

			_toolkit.drawText(screen, Common::String::format("%u", cell.entry.count), Common::Rect(cell.box.left, cell.box.top + picture->h, cell.box.right, cell.box.bottom), style);
		}
	}
}

int BoardScreen::binEntryAt(int x, int y) const {
	const InterfaceItem *const list = _together ? const_cast<BoardScreen *>(this)->_binUi.named(_panelOpen ? "PARTSBIN2" : "PARTSBIN") : nullptr;

	if (list && !list->box.contains(x, y))
		return -1;

	for (uint i = 0; i < _cells.size(); i++) {
		const Graphics::Surface *const picture = icon(_cells[i].entry.type);
		const Common::Rect &box = _cells[i].box;

		// Between one and the next there is nothing to take.
		if (picture && y >= box.top && y < box.top + picture->h && ABS(2 * x - box.left - box.right) <= picture->w)
			return i;
	}

	return -1;
}

void BoardScreen::turnPage(int by) {
	const int roll = _tallBin ? 1 : 48;

	if (_together)
		_page = CLIP<int>((int)_page + by * roll, 0, _binMost);
	else if (!_pages.empty())
		_page = (_page + _pages.size() + by) % _pages.size();

	layOutBin();
}

// What the player does

bool BoardScreen::isOverBin() const {
	const Common::Point at = _engine.input().mouse;

	return _together ? at.x < _area.left || at.x >= _area.right || at.y >= _area.bottom : at.x >= kBinLeft;
}

bool BoardScreen::isAtGoal() const {
	const Common::Point at = _engine.input().mouse;
	const InterfaceItem *const goal = _together ? const_cast<BoardScreen *>(this)->_binUi.named("GOAL_TEXT") : nullptr;

	return _together ? goal && goal->box.contains(at) : at.y >= LaterEngine::kGoalTop;
}

bool BoardScreen::isAtPanel() const {
	return !_together && _panelOpen && _engine.input().mouse.x < kPanelRight;
}

void BoardScreen::choose(int part) {
	_hands.setWithInfo(!_engine.prefers(kPrefersNoInfo));
	_hands.choose(part);
}

bool BoardScreen::mayMove(uint part) {
	if (_mode != kModeTwoPlayers || _turnPart < 0 || _turnPart == (int)part)
		return true;

	_engine.playSound(kSoundWrong);
	ask(_engine, kTextAlreadyMoved, kTextOk);

	return false;
}

void BoardScreen::pickFromBin(uint entry) {
	takeAnother(_cells[entry].entry.type);
}

void BoardScreen::takeAnother(uint16 type, int like) {
	if (_mode == kModeTwoPlayers && _turnPart >= 0) {
		_engine.playSound(kSoundWrong);
		ask(_engine, 153, kTextOk);
		return;
	}

	if (_engine.isDemo() && !_engine.isForWindows() && (!_engine.kinds()[type].isThere || !_renderer.animationForPart(type))) {
		ask(_engine, kTextNoPart, kTextNoPart + 1);
		return;
	}

	_hands.setDragging(!_engine.isTouring());

	const int part = _hands.take(type, like, mouse(), isOverBin());

	if (part < 0)
		return;

	_turnPart = part;
	_engine.playSound(kSoundPick);
	layOutBin();
}

void BoardScreen::pickUp(uint part, const Common::Point &from) {
	if (!mayMove(part))
		return;

	_engine.playSound(kSoundDrop);
	_turnBefore = _turnPart;
	_turnPart = part;
	_hands.setDragging(!_engine.isTouring());
	_hands.pickUp(part, from, isOverBin());
}

void BoardScreen::takeOff(uint link, uint end, const Common::Point &from) {
	if (_bench.isLocked(link) || !mayMove(link))
		return;

	_turnBefore = _turnPart;
	_turnPart = link;
	_hands.setDragging(!_engine.isTouring());
	_hands.takeOff(link, end, from, isOverBin());
}

void BoardScreen::putBack(uint part) {
	_hands.putBack(part);
	seeTo(Hands::kGone);
}

void BoardScreen::seeTo(Hands::Outcome outcome) {
	switch (outcome) {
	case Hands::kDropped:
		_engine.playSound(kSoundDrop);

		// There may be something that goes along with it.
		if (!_hands.isEmpty())
			_turnPart = _hands.held();

		break;

	case Hands::kGone:
		_engine.playSound(kSoundTrash);
		_turnPart = -1;
		break;

	case Hands::kReturned:
		_engine.playSound(kSoundDrop);
		_turnPart = _turnBefore;
		break;

	case Hands::kHooked:
		_engine.playSound(kSoundDrop);
		return;

	case Hands::kBlocked:
		_engine.playSound(kSoundWrong);
		return;

	default:
		return;
	}

	layOutBin();
	changed();
}

void BoardScreen::useTool(const BoardTool &tool) {
	const uint part = _hands.chosen();

	switch (tool.kind) {
	case kToolLeft:
	case kToolRight:
	case kToolTop:
	case kToolBottom:
		if (!mayMove(part))
			return;

		_engine.playSound(kSoundTurn);
		_turnPart = part;
		_hands.setDragging(!_engine.isTouring());
		_hands.stretch(part, tool.kind, mouse());
		return;

	case kToolTurn:
		if (!mayMove(part))
			return;

		_turnPart = part;
		_engine.playSound(_bench.turn(part) ? kSoundTurn : kSoundWrong);
		_bench.settle(part);
		changed();
		break;

	case kToolLock:
	case kToolUnlock:
		_engine.playSound(kSoundDrop);
		_bench.setLocked(part, tool.kind == kToolLock);
		changed();
		break;

	case kToolTrash:
		if (!mayMove(part))
			return;

		putBack(part);
		return;

	case kToolSettings:
		_engine.playSound(kSoundSettings);

		if (showSettings(_engine, _bench, part))
			changed();

		break;

	case kToolInfo:
		_engine.playSound(kSoundDrop);
		showInfo(_engine, _bench.parts()[part].type);
		break;

	case kToolGoal:
		_engine.playSound(kSoundGoal);

		editGoals(part);

		break;

	case kToolFront:
	case kToolBack:
		choose(_bench.reorder(part, tool.kind == kToolFront));
		changed();
		return;

	default:
		break;
	}

	choose(part);
}

void BoardScreen::key(const Common::KeyState &key) {
	const auto held = [&]() { return _hands.holding() == Hands::kPart && !_hands.isOutside(); };

	switch (key.keycode) {
	case Common::KEYCODE_ESCAPE:
		if (_hands.isEmpty())
			press(kBinPuzzle);
		else if (_hands.holding() != Hands::kSide)
			putBack(_hands.held());
		break;

	case Common::KEYCODE_SPACE:
	case Common::KEYCODE_TAB:
	case Common::KEYCODE_f:
		if (held() && _bench.turn(_hands.held(), true)) {
			_engine.playSound(kSoundTurn);
			_hands.move(mouse(), isOverBin());
		}
		break;

	case Common::KEYCODE_PLUS:
	case Common::KEYCODE_KP_PLUS:
	case Common::KEYCODE_EQUALS:
	case Common::KEYCODE_MINUS:
	case Common::KEYCODE_KP_MINUS:
		if (held()) {
			const bool less = key.keycode == Common::KEYCODE_MINUS || key.keycode == Common::KEYCODE_KP_MINUS;

			_bench.resize(_hands.held(), less ? -16 : 16);
			_hands.move(mouse(), isOverBin());
		}
		break;

	case Common::KEYCODE_RETURN:
	case Common::KEYCODE_KP_ENTER:
		if (_hands.isEmpty())
			play();
		break;

	case Common::KEYCODE_PAGEUP:
		turnPage(-1);
		break;

	case Common::KEYCODE_PAGEDOWN:
		turnPage(1);
		break;

	default:
		break;
	}
}

void BoardScreen::updatePointer() {
	static const byte kToolPointers[] = {
		kPointerSize, kPointerSize, kPointerSize, kPointerSize, kPointerFlip, kPointerLock, kPointerUnlock,
		kPointerRemove, kPointerProgram, kPointerInfo, kPointerGoal, kPointerFront, kPointerBack
	};
	const Common::Point mouse = this->mouse();
	const Common::Point at = _engine.input().mouse;
	const auto linkPointer = [&](const Part &link) {
		return link.drivesLink() ? kPointerBelt : link.type == kPartSteelCable ? kPointerCable : kPointerRope;
	};
	uint pointer = _mode == kModeTwoPlayers ? kPointerPlayer + _turn : kPointerPlain;

	if (_asking) {
		pointer = kPointerWhat;
	} else if (_hands.holding() == Hands::kLink) {
		pointer = linkPointer(_bench.parts()[_hands.held()]);
	} else if (_hands.holding() == Hands::kPart) {
		pointer = _hands.isOutside() ? (uint)kPointerPlain : kPointerHand;
	} else if (_hands.holding() == Hands::kSide) {
		pointer = kPointerSize;
	} else {
		const InterfaceItem *item = _panelOpen ? _panelUi.tipAt(at.x, at.y) : nullptr;

		if (!item && isOverBin() && (_together || !isAtGoal()))
			item = _binUi.tipAt(at.x, at.y);

		uint end;

		if (item) {
			// The numbers of one are pointers, and those of the other what is said.
			if (_together)
				_engine.setTip(_engine.description("DESCRIPT.RES", (uint16)item->tip));
			else if (item->tip > 0)
				pointer = item->tip;
		} else if (const BoardTool *const tool = _hands.toolAt(mouse.x, mouse.y)) {
			pointer = kToolPointers[tool->kind];
		} else if (_area.contains(at)) {
			const int link = _bench.linkAt(mouse.x, mouse.y, end);

			if (link >= 0 && !_bench.isLocked(link))
				pointer = linkPointer(_bench.parts()[link]);
			else if (_hands.chosen() >= 0 && !_bench.isLocked(_hands.chosen()) && _bench.boxOf(_hands.chosen()).contains(mouse))
				pointer = kPointerHand;
		}
	}

	_engine.setPointer(pointer);
}

void BoardScreen::updateButtons() {
	const Input &input = _engine.input();
	uint16 over = _panelOpen ? _panelUi.buttonAt(input.mouse.x, input.mouse.y, input.mouse.x < kPanelRight) : 0;

	if (!over && isOverBin())
		over = _binUi.buttonAt(input.mouse.x, input.mouse.y);

	if (input.pressed && over && !_button) {
		_button = over;
		_buttonHeld = true;
		_repeater.start();
		_engine.playSound(kSoundDrop);
	} else if (_button == kBinPrevious || _button == kBinNext || _button == kGoalUp || _button == kGoalDown) {
		const uint16 id = _button;
		bool last;
		const bool acts = _repeater.step(input, last);

		if (last) {
			_button = 0;
			_buttonHeld = false;
		}

		if (acts)
			press(id);
	} else if (_button && input.down) {
		_buttonHeld = over == _button;
	} else if (_button) {
		const uint16 id = _button;

		_button = 0;
		_buttonHeld = false;

		if (over == id)
			press(id);
	}
}

void BoardScreen::update() {
	const Input &input = _engine.input();
	const Common::Point at = input.mouse;
	Common::Point mouse = this->mouse();

	_ticks++;

	if (_mode == kModeTwoPlayers)
		updateClock();

	if (_asking) {
		explain();
		return;
	}

	for (uint i = 0; i < input.keys.size() && !_leaving; i++)
		key(input.keys[i]);

	if (_leaving)
		return;

	if (_heldHint >= 0) {
		Hint &hint = _bench.level().hints()[_heldHint];

		hint.x = CLIP<int>(mouse.x - _grab.x, 0, _area.width() - kHintWidth);
		hint.y = CLIP<int>(mouse.y - _grab.y, 0, _area.height() - kHintHeight);

		if (!input.down) {
			const bool moved = _toolkit.touch().hasMoved(_pressedAt, mouse, kDragDistance);
			const int which = _heldHint;

			_heldHint = -1;

			if (moved)
				changed();
			else
				editHints(which);
		}

		return;
	}

	// What a finger is on goes along with it once it goes anywhere, and is
	// only picked out if it does not.
	if (_pressedPart >= 0) {
		const uint part = _pressedPart;

		if (_toolkit.touch().hasMoved(_pressedAt, mouse, kDragDistance)) {
			_pressedPart = -1;

			if (_pressedEnd >= 0)
				takeOff(part, _pressedEnd, _pressedAt);
			else
				pickUp(part, _pressedAt);
		} else if (!input.down) {
			_pressedPart = -1;
		}

		if (_hands.isEmpty())
			return;
	}

	bool again = false;

	if (!_hands.isEmpty() && input.pressed) {
		const uint16 type = _bench.parts()[_hands.held()].type;
		const Hands::Outcome outcome = _hands.touchAgain(mouse, isOverBin());

		if (outcome != Hands::kDidNothing) {
			// Another one in the bin may be taken in its place, and buttons are
			// for something else, but the same one is only put back.
			const int entry = isOverBin() ? binEntryAt(at.x, at.y) : -1;
			const uint16 other = entry >= 0 ? _cells[entry].entry.type : type;

			seeTo(outcome);

			if (other != type)
				takeAnother(other);

			if (entry >= 0 || !isOverBin())
				return;
		}

		again = _toolkit.touch() && !_engine.isTouring() && _hands.holding() == Hands::kPart;
	}

	if (!_hands.isEmpty()) {
		_hands.move(mouse, isOverBin());

		// A finger lets go of it where it is lifted, and not where it comes down.
		if (again)
			return;

		// It may be dragged, or else taken with a click and let go of with another.
		if (input.released ? _hands.release(mouse) : input.pressed)
			seeTo(_hands.press(mouse));

		return;
	}

	// What is behind the buttons is not to be had.
	const bool atButtons = isOverBin() || !_area.contains(at) || isAtPanel();

	if (atButtons || _button) {
		if (_button || !input.pressed || _binUi.buttonAt(at.x, at.y) || isAtPanel()) {
			updateButtons();
			return;
		}

		if (isAtGoal()) {
			if (isBuilding())
				writeGoal();
			else if (_together && _toolkit.touch())
				sayGoal();

			return;
		}

		const int entry = binEntryAt(at.x, at.y);

		if (entry >= 0)
			pickFromBin(entry);

		return;
	}

	// What is picked out is what the pointer is at by now.
	if (_engine.isTouring())
		mouse = input.after;

	// Hints have some things to do to them as well.
	for (uint i = 0; _chosenHint >= 0 && isBuilding() && i < _hintTools.size(); i++) {
		if (_hintTools[i].box.contains(mouse)) {
			if (input.pressed)
				useHintTool(BoardTool(_hintTools[i]));

			return;
		}
	}

	_chosenHint = hintAt(mouse.x, mouse.y);

	if (_chosenHint >= 0) {
		const Hint &hint = _bench.level().hints()[_chosenHint];

		choose(-1);
		_hintTools.clear();
		_hintTools.push_back(BoardTool(kToolTrash, hint.x - BoardTool::kSize, hint.y - BoardTool::kSize));
		_hintTools.push_back(BoardTool(kToolTurn, hint.x - BoardTool::kSize, hint.y + kHintHeight));
		_hintTools.push_back(BoardTool(kToolInfo, hint.x + kHintWidth, hint.y + kHintHeight));

		if (!input.pressed)
			return;

		if (isBuilding()) {
			_heldHint = _chosenHint;
			_grab = Common::Point(mouse.x - hint.x, mouse.y - hint.y);
			_pressedAt = mouse;
			_chosenHint = -1;
		} else {
			draw();
			showHint(_engine, hint.text, hintVoice(_chosenHint));
		}

		return;
	}

	const BoardTool *const tool = _hands.toolAt(mouse.x, mouse.y);

	if (tool) {
		if (input.pressed)
			useTool(BoardTool(*tool));

		return;
	}

	const bool scenery = isBuilding() || _engine.prefers(kPrefersScenery);
	bool near = false;
	uint end;
	const int link = _bench.linkAt(mouse.x, mouse.y, end);

	if (_hands.chosen() >= 0 && link < 0) {
		// The one that is picked out stays so while the pointer is about it,
		// or there would be no getting to its tools.
		static const int kAbout = 35;
		Common::Rect about = _bench.boxOf(_hands.chosen());
		const int other = _bench.partAt(mouse.x, mouse.y, -1, scenery);
		const Part &chosen = _bench.parts()[_hands.chosen()];
		const bool tied = chosen.isLink() && (other == chosen.linkA || other == chosen.linkB);
		const bool covered = other >= 0 && other != _hands.chosen() && !tied && _bench.isOn(other, mouse.x, mouse.y);

		if (!about.contains(mouse) || (covered && (chosen.isLink() || !_bench.isOn(_hands.chosen(), mouse.x, mouse.y)))) {
			about.grow(kAbout);
			near = about.contains(mouse);
		}
	}

	// A finger is not anywhere unless it is down.
	if (_toolkit.touch() && !_engine.isTouring() && !input.pressed && !input.copied)
		return;

	if (link >= 0) {
		_bench.pickEnd(end);
		choose(link);
	} else if (!near)
		choose(_bench.partAt(mouse.x, mouse.y, _hands.chosen(), scenery));

	if (input.copied && _hands.chosen() >= 0) {
		takeAnother(_bench.parts()[_hands.chosen()].type, _hands.chosen());
		return;
	}

	if (!input.pressed)
		return;

	if (_toolkit.touch() && !_engine.isTouring()) {
		if (link < 0 && near)
			choose(-1);

		if (_hands.chosen() >= 0 && !_bench.isLocked(_hands.chosen())) {
			_pressedPart = _hands.chosen();
			_pressedEnd = link >= 0 ? (int)end : -1;
			_pressedAt = mouse;
		}

		return;
	}

	if (link >= 0) {
		takeOff(link, end, mouse);
		return;
	}

	if (near)
		choose(-1);
	else if (_hands.chosen() >= 0 && !_bench.isLocked(_hands.chosen()))
		pickUp(_hands.chosen(), mouse);
}

void BoardScreen::explain() {
	const Input &input = _engine.input();
	const Common::Point mouse = input.mouse;

	if (!input.keys.empty())
		_asking = false;

	if (!input.pressed)
		return;

	if (_together) {
		static const uint kModes[] = {1, 2, 3, 7};

		_asking = showButtonHelp(_engine, buttonHelpAt(_engine, _binUi, kModes[_mode], mouse.x, mouse.y));
		return;
	}

	uint topic = _panelOpen ? helpAt(_engine, _panelUi, mouse.x, mouse.y) : 0;

	if (!topic)
		topic = helpAt(_engine, _binUi, mouse.x, mouse.y);

	if (!topic)
		topic = helpAt(_engine, _goalUi, mouse.x, mouse.y);

	const int entry = isOverBin() ? binEntryAt(mouse.x, mouse.y) : -1;
	const Common::Point there = this->mouse();
	const int part = _bench.partAt(there.x, there.y, -1, true);

	if (entry >= 0) {
		showInfo(_engine, _cells[entry].entry.type);
	} else if (topic) {
		_asking = showHelp(_engine, topic);
	} else if (part >= 0) {
		showInfo(_engine, _bench.parts()[part].type);
	} else {
		_asking = false;
	}
}

void BoardScreen::press(uint16 id) {
	switch (id) {
	case kBinPrevious:
		turnPage(-1);
		break;

	case kBinNext:
		turnPage(1);
		break;

	case kGoalUp:
		scrollGoal(-1);
		break;

	case kGoalDown:
		scrollGoal(1);
		break;

	case kGoalSaid:
		sayGoal();
		break;

	case kBinPlay:
		play();
		break;

	case kBinPanel:
		openPanel(!_panelOpen);
		break;

	case kBinSorts:
	case kBinSorts + 1:
	case kBinSorts + 2:
	case kBinSorts + 3:
	case kBinSorts + 4:
	case kBinSorts + 5:
	case kBinSorts + 6:
	case kBinSorts + 7:
	case kBinSorts + 8:
	case kBinSorts + 9:
	case kBinSorts + 10:
	case kBinSorts + 11:
		_sort = (BinSort)(id - kBinSorts);
		_page = 0;

		// Held upright, the panel is where the parts are to be seen.
		if (_panelOpen && _engine.tall().isTall())
			openPanel(false);

		setUpBin();
		layOutBin();
		break;

	case kBinShowScenery:
	case kBinHideScenery:
		if (isBuilding())
			_sceneryPage = !_sceneryPage;
		else
			_engine.player().preferences ^= kPrefersScenery;

		_page = 0;
		setUpBin();
		layOutBin();
		break;

	case kBinEndTurn:
		endTurn();
		break;

	case kBinPuzzle:
	case kBinWorkshop:
	case kBinTwoPlayers:
	case kBinBuilder:
	case kBinTour:
		// Contraptions does not ask when there is nothing to lose.
		if (_together) {
			choose(-1);
			draw();
			_leaving = !_changed || ask(_engine, kTextLoseChanges, kMessageYes, kMessageNo);
			break;
		}

		draw();
		_leaving = ask(_engine, _changed && !_engine.isTouring() && !_bench.parts().empty() && (_testing || isBuilding()) ? kTextLeaveUnsaved : kTextLeave, kMessageYes, kMessageNo);
		break;

	default:
		pressPanel(id);
		break;
	}
}

// The panel

void BoardScreen::openPanel(bool shown) {
	_panelOpen = shown;

	if (shown || _together)
		setUpPanel();
}

void BoardScreen::setUpPanel() {
	static const uint kTipHide = 33, kTipShow = 26, kTipStart = 36, kTipEnd = 37, kTipDisk = 13, kTipLoad = 39;
	static const uint kTipClear = 24, kTipRestart = 16;

	if (_together) {
		setUpBin();
		layOutBin();
		return;
	}

	const bool workshop = _mode == kModeWorkshop;
	const bool builder = _mode == kModeBuilder;

	_panelUi.show(kPanelBuilder, builder);
	_panelUi.show(kPanelLock, workshop);
	_panelUi.show(kPanelTest, workshop);
	_panelUi.show(kPanelHint, !workshop && !builder);
	_panelUi.show(kPanelDisk, !builder);
	_panelUi.show(kPanelSolution, _mode == kModePlay && !_homeMade && _engine.player().puzzles[_puzzle] == kPuzzleSolved);

	const auto tip = [&](uint16 id, uint is) {
		if (InterfaceItem *const item = _panelUi.item(id))
			item->tip = is;
	};

	tip(kPanelHint, _hintsShown ? kTipHide : kTipShow);
	tip(kPanelTest, _testing ? kTipEnd : kTipStart);
	tip(kPanelDisk, workshop ? kTipDisk : kTipLoad);
	tip(kPanelClear, isBuilding() ? kTipClear : kTipRestart);

	if (InterfaceItem *const item = _panelUi.item(kPanelTest))
		item->on = _testing;

	if (InterfaceItem *const item = _panelUi.item(kPanelSolution))
		item->on = false;
}

void BoardScreen::pressPanel(uint16 id) {
	if (_together)
		choose(-1);

	draw();

	switch (id) {
	case kPanelDisk:
		if (_testing)
			endTest();

		load();
		break;

	case kPanelMusic: {
		bool other = false;

		if (_testing)
			endTest();

		if (_together) {
			// The music is one of the preferences there, and stays with what is being built.
			showPreferences(_engine);
			other = isBuilding() && _engine.music() != _bench.level().music();

			if (other)
				_bench.level().setMusic(_engine.music());
		} else {
			showMusic(_engine, &_bench.level(), other);
		}

		if (other && isBuilding())
			changed();

		break;
	}

	case kPanelGravity: {
		bool other = false;

		if (_testing)
			endTest();

		if (!isBuilding()) {
			ask(_engine, kTextGravityElsewhere, kTextOk);
			break;
		}

		showGravity(_engine, _bench.level(), other);

		if (other) {
			_bench.refresh();
			changed();
		}

		break;
	}

	case kPanelClear:
		if (_testing)
			endTest();

		if (!isBuilding()) {
			restart();
		} else if (!_changed || ask(_engine, kTextLoseChanges, kMessageYes, kMessageNo, kTextClear)) {
			Level level;

			level.startLater();
			openMachine(level);
			keepMachine();
		}

		break;

	case kPanelHelp:
		_asking = _together ? showButtonHelp(_engine, kButtonHelpTopic) : showHelp(_engine, kPanelHelpTopic);
		break;

	case kPanelLock:
		if (_testing)
			endTest();

		lockOrHint();
		break;

	case kPanelBuilder:
		guide();
		break;

	case kPanelHint:
		if (_together && isBuilding())
			editHints();
		else
			showHintsNow(!_hintsShown);
		break;

	case kPanelTest:
		if (_testing)
			endTest();
		else
			startTest();

		break;

	case kPanelSolution:
		showSolution();
		break;

	default:
		break;
	}

	if (_panelOpen)
		setUpPanel();
}

void BoardScreen::load() {
	if (_engine.isDemo() && !_together) {
		tellNotInDemo(_engine, kTextNoDisk);
		return;
	}

	if (_mode == kModeWorkshop) {
		const uint choice = showDisk(_engine);

		if (choice == kDiskSave) {
			save();
			return;
		}

		if (choice != kDiskLoad || (_changed && !ask(_engine, kTextLoseChanges, kMessageYes, kMessageNo)))
			return;
	}

	PuzzleChoice choice;

	if (!choosePuzzle(_engine, choice, _mode == kModeWorkshop ? (uint)kHomeMadePuzzles : _mode == kModeTwoPlayers ? (uint)kTwoPlayerPuzzles : _homeMade ? (uint)kHomeMadePuzzles : _engine.categoryOf(_puzzle)))
		return;

	if (choice.category == kHomeMadePuzzles) {
		Level level;

		if (!_engine.loadMachine(choice.puzzle, level))
			return;

		openMachine(level);
	} else {
		// One of the professor's can be looked into once it is solved.
		static const uint kSolveItFirst = 210;

		if (_mode == kModeWorkshop && _engine.player().puzzles[choice.puzzle] != kPuzzleSolved) {
			ask(_engine, kSolveItFirst, kTextOk);
			return;
		}

		if (_mode == kModePlay && !_homeMade && _engine.player().puzzles[_puzzle] == kPuzzleNew && choice.puzzle != (int)_puzzle)
			_engine.player().puzzles[_puzzle] = kPuzzleSkipped;

		openPuzzle(choice.puzzle);

		if (_mode == kModeWorkshop)
			openMachine(_level);

		_engine.savePlayers();
	}

	showCard();
}

void BoardScreen::lockOrHint() {
	const LockChoice choice = showLock(_engine);

	if (choice == kLockAll || choice == kUnlockAll) {
		if (_bench.lockAll(choice == kLockAll))
			changed();

		draw();
		ask(_engine, choice == kLockAll ? kTextAllLocked : kTextAllUnlocked, kTextOk);
	} else if (choice == kShowHints) {
		editHints();
	}
}

bool BoardScreen::save() {
	if (_bench.isEmpty()) {
		ask(_engine, kTextNothingToSave, kTextOk);
		return false;
	}

	keepMachine();

	if (!(_engine.isTouring() ? showSave(_engine) : _engine.saveGameDialog()))
		return false;

	_changed = false;
	_saved = true;

	return true;
}

void BoardScreen::showHintsNow(bool shown) {
	bool any = isBuilding();

	for (uint i = 0; i < _bench.level().hints().size(); i++)
		any = any || !_bench.level().hints()[i].text.empty();

	_hintsShown = shown && any;

	if (shown && !any)
		ask(_engine, kTextNoHints, kTextOk);
}

void BoardScreen::editHints(int which) {
	Common::Array<Hint> &hints = _bench.level().hints();
	bool asked = false;

	for (;;) {
		draw();

		// There is nothing to choose in Contraptions as long as there are none.
		const HintChoice choice = _together && which < 0 && hints.empty() && !asked ? kHintNew : writeHint(_engine, which >= 0 ? &hints[which].text : nullptr, !hints.empty(), _hintsShown);

		asked = true;

		if (which >= 0) {
			if (hints[which].text.empty())
				hints.remove_at(which);

			changed();
		}

		which = -1;
		_hintsShown = choice != kHintHide;

		if (choice != kHintNew || _engine.isOver())
			return;

		if (hints.size() >= kMostHints) {
			ask(_engine, kTextNoMoreHints, kTextOk);
			continue;
		}

		Hint hint;

		hint.x = kNewHintX;
		hint.y = kNewHintY;
		hints.push_back(hint);
		which = hints.size() - 1;
	}
}

int BoardScreen::hintAt(int x, int y) const {
	const Common::Array<Hint> &hints = _bench.level().hints();

	for (uint i = 0; _hintsShown && i < hints.size(); i++) {
		if (!hints[i].text.empty() && Common::Rect(hints[i].x, hints[i].y, hints[i].x + kHintWidth, hints[i].y + kHintHeight).contains(x, y))
			return i;
	}

	return -1;
}

void BoardScreen::useHintTool(const BoardTool &tool) {
	Common::Array<Hint> &hints = _bench.level().hints();

	switch (tool.kind) {
	case kToolTrash:
		_engine.playSound(kSoundTrash);
		hints.remove_at(_chosenHint);
		changed();
		_chosenHint = -1;
		break;
	case kToolTurn:
		_engine.playSound(kSoundTurn);
		hints[_chosenHint].iconFlip = (hints[_chosenHint].iconFlip + 1) % 4;
		changed();
		break;
	default:
		editHints(_chosenHint);
		_chosenHint = -1;
		break;
	}
}

/** Have the player draw a box, from one corner to the other. */
Common::Rect BoardScreen::drawBox() {
	Common::Point from;
	bool begun = false;

	choose(-1);

	for (;;) {
		const Common::Point mouse(CLIP<int>(this->mouse().x, 1, _area.width() - 2), CLIP<int>(this->mouse().y, 1, _area.height() - 2));

		draw();

		const Common::Rect box(MIN(from.x, mouse.x), MIN(from.y, mouse.y), MAX(from.x, mouse.x), MAX(from.y, mouse.y));

		if (begun)
			drawDashes(box, 0);

		if (!_engine.frame())
			return Common::Rect();

		_ticks++;

		if (_engine.input().pressed) {
			from = mouse;
			begun = true;
		} else if (begun && _engine.input().released) {
			return box;
		}
	}
}

void BoardScreen::editGoals(uint part) {
	bool other = false;

	for (;;) {
		draw();

		const GoalsChoice choice = showGoals(_engine, _bench, part, _advanced, other);

		if (choice == kGoalsRun) {
			runMachine(true);
			_bench.level().setGoalHold(MIN<uint>(_steps, 0x7fff));
			other = true;
		} else if (choice == kGoalsPlace) {
			other = placeGoal(_bench, part, drawBox()) || other;
		} else {
			break;
		}
	}

	if (other)
		changed();
}

// The professor

/** What there is to do to a puzzle, one after the other. */
enum GuideStep {
	kGuideHello,
	kGuideParts,
	kGuideMusic,
	kGuideGoal,
	kGuideTitle,
	kGuideSolution,
	kGuideHints,
	kGuideLock,
	kGuideUnlock,
	kGuideSave,
	kGuideOver
};

bool BoardScreen::isStepDone(uint step) const {
	static const uint kEnoughParts = 5;

	uint count = 0;

	switch (step) {
	case kGuideParts:
		for (uint i = 0; i < _bench.parts().size(); i++)
			count += _bench.parts()[i].placement != kPlacementBin;

		return count >= kEnoughParts;
	case kGuideHello:
		return !_together || !_bench.level().title().empty() || !_bench.parts().empty();
	case kGuideGoal:
		return !_bench.level().goal().empty();
	case kGuideTitle:
		return !_bench.level().title().empty();
	case kGuideSolution:
		return !_bench.level().goals().empty();
	case kGuideHints:
		return !_bench.level().hints().empty();
	case kGuideSave:
		return _saved;
	default:
		return true;
	}
}

void BoardScreen::guide() {
	/** What is said first, also if there is something already, and once it has been tried without and with success. */
	static const byte kLines[][4] = {
		{1, 2, 2, 2},
		{3, 4, 5, 6},
		{7, 7, 9, 9},
		{10, 11, 12, 13},
		{14, 15, 16, 17},
		{22, 23, 24, 25},
		{18, 19, 20, 21},
		{26, 26, 26, 26},
		{28, 28, 29, 29},
		{30, 30, 31, 32},
		{33, 33, 33, 33}
	};

	if (!_together)
		openPanel(true);

	while (!_leaving && !_engine.isOver()) {
		const bool done = isStepDone(_step);
		const bool optional = _step == kGuideSolution || _step == kGuideHints;

		draw();

		const GuideChoice choice = showGuide(_engine, kLines[_step][(_tried ? 2 : 0) + done], _tried && (done || optional) && _step != kGuideSave, _step == kGuideOver);

		if (choice == kGuideBye) {
			press(kBinBuilder);
			return;
		}

		const bool over = _tried && (done || optional) && choice == kGuideGoOn;

		if (over || _step == kGuideHello || _step == kGuideLock || _step == kGuideOver) {
			if (_step == kGuideOver) {
				_step = kGuideHello;
				return;
			}

			if (_step == kGuideLock) {
				_bench.lockAll(true);
				changed();
			}

			_step++;
			_tried = false;
			continue;
		}

		_tried = true;

		switch (_step) {
		case kGuideMusic: {
			bool other = false;

			showMusic(_engine, &_bench.level(), other);
			break;
		}
		case kGuideGoal:
			writeGoal();
			break;
		case kGuideTitle:
			_bench.level().setTitle(askForName(_engine, _bench.level().title()));
			changed();
			break;
		case kGuideHints:
			editHints();
			break;
		case kGuideSave:
			save();
			break;
		default:
			// That is done on the board, and then they are asked for again.
			return;
		}
	}
}

void BoardScreen::writeGoal() {
	static const int kTallTop = 60;

	Common::String text = _bench.level().goal();
	const InterfaceItem *const box = _together ? _binUi.named("GOAL_TEXT") : _goalUi.item(kGoalBox);
	bool writing = true;

	_toolkit.touch().showKeyboard(true);

	while (box && writing) {
		draw();

		TextStyle style;
		Graphics::Surface &screen = _engine.screen();

		style.writing = _ticks / 8 % 2;
		screen.fillRect(box->box, _renderer.color(screen, 15));
		_toolkit.drawText(screen, text, box->box, style);
		_engine.setPointer(kPointerPlain);

		if (_engine.tall().isTall()) {
			// The keyboard leaves little room for anything else.
			_engine.tall().showPieces();
			addTallGoal(text, style.writing, kTallTop);
		}

		if (!_engine.frame())
			break;

		_ticks++;

		const Input &input = _engine.input();

		if (input.pressed)
			writing = box->box.contains(input.mouse);

		for (uint i = 0; i < input.keys.size(); i++) {
			const Common::KeyState &key = input.keys[i];

			if (key.keycode == Common::KEYCODE_RETURN || key.keycode == Common::KEYCODE_KP_ENTER || key.keycode == Common::KEYCODE_ESCAPE)
				writing = false;
			else if (key.keycode == Common::KEYCODE_BACKSPACE && !text.empty())
				text.deleteLastChar();
			else if (key.ascii >= 32 && key.ascii < 127 && text.size() < kLongestGoal)
				text += (char)key.ascii;
		}
	}

	_toolkit.touch().showKeyboard(false);

	if (text != _bench.level().goal()) {
		_bench.level().setGoal(text);
		changed();
	}
}

// Running it

BoardScreen::Outcome BoardScreen::runMachine(bool untilPressed) {
	static const uint kStepTicks = 2;

	uint after = 0;
	Outcome outcome = kStopped;
	Common::Array<LightRun> lights;
	bool looking = false;
	Common::Point from;

	_bench.start(_machine);
	_steps = 0;
	_engine.setPointer(_mode == kModeTwoPlayers ? kPointerPlayer + _turn : (uint)kPointerPlain);

	for (;;) {
		_machine.lightRuns(lights);
		if (_together)
			drawBin(true);

		drawBoard(_machine.parts(), &lights);

		if (!_together)
			drawBin(true);

		drawGoal();
		layOutTall(true);

		if (!_engine.frame(kStepTicks))
			return kQuit;

		_machine.step();
		_steps++;

		for (uint i = 0; i < _machine.pendingSounds().size(); i++)
			_engine.playSound(_machine.pendingSounds()[i]);

		_machine.clearPendingSounds();

		if (!untilPressed && outcome != kWon && _machine.won() && !_bench.level().goals().empty()) {
			outcome = kWon;
			_engine.playSound(kSoundWon);
		}

		if (outcome == kWon && ++after > kStepsAfterWinning) {
			drawBin();

			if (_together)
				drawBoard(_machine.parts(), &lights);

			return outcome;
		}

		// A finger may look at another part of the board meanwhile.
		const Input &input = _engine.input();
		bool pressed = input.pressed;

		if (_toolkit.touch() && !_engine.isTouring()) {
			if (input.pressed && _area.contains(input.mouse)) {
				looking = true;
				from = input.mouse;
				pressed = false;
			} else if (input.released && looking) {
				looking = false;
				pressed = !_engine.tall().wasMoved() && !_toolkit.touch().hasMoved(from, input.mouse, kDragDistance);
			}
		}

		if (outcome != kWon && (pressed || !input.keys.empty()))
			return outcome;
	}
}

void BoardScreen::play() {
	const bool panel = _panelOpen;

	openPanel(false);
	choose(-1);

	const Outcome outcome = runMachine();

	if (outcome == kQuit)
		return;

	if (outcome == kWon) {
		if (_mode == kModeTwoPlayers) {
			_wins[_turn]++;
			showClock();
			drawGoal();
			solvedRound();
		} else if (_mode != kModePlay) {
			ask(_engine, kTextWorkshopSolved, kTextOk);
		} else {
			solved();
		}
	}

	openPanel(panel);
}

void BoardScreen::solved() {
	const uint category = _engine.categoryOf(_puzzle);
	Common::Array<byte> &states = _engine.player().puzzles;
	const bool first = !_homeMade && states[_puzzle] != kPuzzleSolved;

	if (first) {
		states[_puzzle] = kPuzzleSolved;
		_engine.savePlayers();
	}

	bool all = first;
	bool everything = first;

	for (uint i = 0; i < _engine.firstPuzzle(kTwoPlayerPuzzles); i++) {
		const bool done = states[i] == kPuzzleSolved;

		everything = everything && done;
		all = all && (done || _engine.categoryOf(i) != category);
	}

	if (everything && _engine.hasDiploma()) {
		showDiploma(_engine, true);
		_leaving = true;
		return;
	}

	for (;;) {
		const SolvedChoice choice = showSolved(_engine);

		if (_engine.isOver() || choice == kPlaySame)
			return;

		if (choice == kPlayNext)
			break;

		if (choice == kSeeSolution) {
			placeSolution();
			return;
		}

		runMachine();
	}

	if (all && category < kTwoPlayerPuzzles)
		showCategorySolved(_engine, everything ? 5 : category);

	playNext();
}

void BoardScreen::playNext() {
	const uint category = _engine.categoryOf(_puzzle);

	openPuzzle(_engine.nextPuzzle(category, _puzzle));
	_engine.savePlayers();
	showCard();
}

void BoardScreen::showSolution() {
	if (ask(_engine, kTextShowSolution, kMessageYes, kMessageNo))
		placeSolution();
}

void BoardScreen::placeSolution() {
	// The answer is how the parts are on file.
	Level level = _level;

	for (uint i = 0; i < level.parts().size(); i++) {
		Part &part = level.parts()[i];

		if (part.placement == kPlacementBin && !(part.flags3 & 0x100))
			part.placement = kPlacementFixed;
	}

	const Level puzzle = _level;

	_bench.open(level, false);
	layOutBin();
	_level = puzzle;
}

void BoardScreen::startTest() {
	static bool told = false;

	if (_engine.isDemo() && _engine.isForWindows() && !_together) {
		tellNotInDemo(_engine, kTextNoTestDrive);
		return;
	}

	Common::MemoryWriteStreamDynamic machine(DisposeAfterUse::YES);

	_bench.level().saveLater(machine, _bench.parts(), _engine.kinds());

	Common::MemoryReadStream first(machine.getData(), machine.size());
	Common::MemoryReadStream second(machine.getData(), machine.size());
	Level level;

	if (!_tested.load(first) || !level.load(second))
		return;

	if (!told)
		ask(_engine, kTextTestDrive, kTextOk);

	told = true;
	const bool was = _changed;

	_testing = true;
	open(level, false);
	_changed = was;
}

void BoardScreen::endTest() {
	const bool was = _changed;

	_testing = false;
	open(_tested, true);
	_changed = was;
	keepMachine();
	draw();
}

// Two players

void BoardScreen::startMatch(bool again) {
	const int usualTime = (_together ? 10 : 45) * 60;

	MatchRules rules;
	TextStyle style;

	// Whoever has won goes on first. To begin with it is the second, but for Contraptions.
	_turn = again ? _wins[1] > _wins[0] : !_together;
	_engine.setPlainPointer(kPointerPlain);
	rules.games = _together ? 1 : 3;

	for (uint i = 0; i < 2; i++) {
		rules.times[i] = usualTime;
		rules.names[i] = again ? _names[i] : Toolkit::plainText(_toolkit.message(100 + i), style);
	}

	// The menu is still there for the first one in Contraptions.
	if (!_together || again)
		draw();

	if (!chooseMatch(_engine, rules)) {
		_leaving = true;
		return;
	}

	_games = rules.games;

	for (uint i = 0; i < 2; i++) {
		_times[i] = rules.times[i];
		_names[i] = rules.names[i];
		_wins[i] = 0;
		_goalUi.setText(kGoalFirstName + i, rules.names[i]);
	}

	newRound(again);
}

void BoardScreen::newRound(bool another) {
	const uint first = _engine.firstPuzzle(kTwoPlayerPuzzles);
	const uint count = _engine.firstPuzzle(kTwoPlayerPuzzles + 1) - first;
	uint puzzle = _puzzle;

	while (another && puzzle == _puzzle)
		puzzle = first + _engine.dice().getRandomNumber(count - 1);

	_turnStarted = false;
	_engine.setPlainPointer(kPointerPlain);
	openPuzzle(puzzle);
	_clock = _together ? 0 : _times[_turn];
	showClock();
	showCard();
	startTurn();
}

void BoardScreen::endTurn() {
	// What fits where it is held stays there.
	if (_hands.holding() == Hands::kPart && _hands.fits() && !_hands.isOutside())
		seeTo(_hands.press(mouse()));

	if (_hands.holding() == Hands::kPart || _hands.holding() == Hands::kLink)
		putBack(_hands.held());

	_hands.forget();
	_turn = !_turn;
	startTurn();
}

void BoardScreen::startTurn() {
	_turnStarted = true;
	_turnPart = -1;
	_clock = _times[_turn];
	choose(-1);
	showClock();
	_engine.setPlainPointer(kPointerPlayer + _turn);
	_engine.playSound(kSoundTurnStarts);
	draw();
	ask(_engine, _names[_turn] + _toolkit.message(kTextTurn).substr(2), kTextOk);
}

void BoardScreen::updateClock() {
	_clock -= kFrameTicks;

	if (_clock <= 0)
		endTurn();

	showClock();
}

/** Contraptions has all the numbers on rolls, with a shadow over each that is painted last. */
void BoardScreen::drawRolls() {
	static const uint kNumbers = 11; // the first one is there again at the end

	const struct {
		const char *name;
		const char *numbers;
		int value;
	} rolls[] = {
		{"TIME1", "PLAYFIELD2LRGNUM.TBB", _clock / 600}, {"TIME2", "PLAYFIELD2LRGNUM.TBB", _clock / 60},
		{"TIME3", "PLAYFIELD2LRGNUM.TBB", _clock / 6}, {"SCORE1", "PLAYFIELD2SMLNUM.TBB", (int)_wins[0]},
		{"SCORE2", "PLAYFIELD2SMLNUM.TBB", (int)_wins[1]}
	};

	for (uint i = 0; i < ARRAYSIZE(rolls); i++) {
		const InterfaceItem *const item = _binUi.named(rolls[i].name);
		const Graphics::Surface *const all = _renderer.picture(rolls[i].numbers, 0);

		if (!item || !all)
			continue;

		Graphics::Surface window = _engine.screen().getSubArea(item->box);
		const int high = (all->h + kNumbers - 1) / (int)kNumbers;
		int at = MAX(0, rolls[i].value) % 10;

		// The last one shows over the first.
		if (!at)
			at = kNumbers - 1;

		window.fillRect(Common::Rect(window.w, window.h), window.format.RGBToColor(0, 0, 0));
		_renderer.blit(window, *all, (window.w - all->w) / 2, window.h - high - 1 - at * high);
		_binUi.drawItem(_engine.screen(), *item, false);
	}
}

void BoardScreen::showClock() {
	if (_together) {
		// Whose turn it is stands out.
		for (uint i = 0; i < 2; i++) {
			if (InterfaceItem *const item = _binUi.named(i ? "PLAYER2" : "PLAYER1"))
				item->on = i == (uint)_turn;
		}

		return;
	}

	const auto digit = [&](uint16 id, int value) {
		if (InterfaceItem *const item = _goalUi.item(id))
			item->picture = value % 10;
	};

	digit(kGoalTensOfSeconds, _clock / 600);
	digit(kGoalSeconds, _clock / 60);
	digit(kGoalTenths, _clock / 6);
	digit(kGoalFirstScore, _wins[0]);
	digit(kGoalSecondScore, _wins[1]);

	if (InterfaceItem *const item = _goalUi.item(kGoalPlayers))
		item->look = 3 + _turn;

	// Whose turn it is stands out.
	for (uint i = 0; i < 2; i++) {
		_goalUi.setText(i ? kGoalSecondWins : kGoalFirstWins, Common::String(i == _turn ? "~C14" : "~C07") + _toolkit.message(kTextWins));
		_goalUi.setText(kGoalFirstName + i, Common::String(i == _turn ? "~C15" : "~C07") + _names[i]);
	}
}

void BoardScreen::solvedRound() {
	const uint enough = _games / 2 + 1;
	const Common::String &winner = _names[_turn];

	if (_wins[_turn] < enough && _wins[0] + _wins[1] < _games) {
		Common::String text = winner + _toolkit.message(kTextRoundWon).substr(2);

		if (_wins[_turn] + 1 == enough)
			text += "\\n\\n" + winner + " " + _toolkit.message(154);

		while (ask(_engine, text, kTextPlayOn, kTextNoMoreRounds) && !_engine.isOver())
			runMachine();

		newRound(true);
		return;
	}

	const Common::String text = winner + _toolkit.message(kTextMatchWon).substr(2);

	while (ask(_engine, text, kTextPlayOn, kTextRematch) && !_engine.isOver())
		runMachine();

	startMatch(true);
}

void BoardScreen::run() {
	Level loaded;

	if (_engine.takeLoaded(loaded)) {
		openMachine(loaded);
		keepMachine();
	} else if (isBuilding()) {
		loaded.startLater();
		openMachine(loaded);
	} else if (_mode == kModeTwoPlayers) {
		openPuzzle(_engine.firstPuzzle(kTwoPlayerPuzzles));
		startMatch(false);
	} else {
		const uint last = _engine.player().puzzle;

		openPuzzle(_engine.player().puzzles[last] == kPuzzleNew ? last : _engine.nextPuzzle(_engine.categoryOf(last), last));
		showCard();
	}

	if (_mode == kModeBuilder)
		guide();

	while (!_leaving) {
		updatePointer();
		draw();

		if (!_engine.frame(kFrameTicks))
			break;

		update();
	}

	_engine.savePlayers();
}

} // End of namespace Tim
