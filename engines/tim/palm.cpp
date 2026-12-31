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

#include "common/config-manager.h"
#include "common/fs.h"
#include "common/stream.h"
#include "common/system.h"

#include "engines/util.h"

#include "tim/palm.h"

namespace Tim {

enum PalmForms {
	kFormList = 1000,
	kListPuzzles = 1001,
	kListPlay = 1002,
	kListName = 1003,

	kFormPuzzle = 1100,

	kFormPuzzleName = 1200,
	kFormPuzzleGoal = 1300,
	kFormAuthor = 1400,

	kFormOpen = 1500,
	kOpenSets = 1501,
	kOpenOk = 1502,

	kFormNewSet = 1600,
	kFormRenameSet = 1700,

	kFormSetInfo = 1900,
	kSetInfoFree = 1902,
	kSetInfoOk = 1904,
	kSetInfoLocked = 1907,
	kSetInfoFreeLabel = 1908,
	kSetInfoSequential = 1910
};

enum PalmMenus {
	kMenuList = 1000,
	kMenuEditor = 1100,
	kMenuPlayer = 1200,
	kMenuIntro = 1300,

	kMenuNewSet = 1300,
	kMenuRenameSet = 1301,
	kMenuReplicateSet = 1302,
	kMenuDeleteSet = 1303,
	kMenuForgetSolved = 1304,
	kMenuAboutSet = 1306,
	kMenuEditPuzzle = 1400,
	kMenuNewPuzzle = 1401,
	kMenuCutPuzzle = 1402,
	kMenuCopyPuzzle = 1403,
	kMenuPastePuzzle = 1404,
	kMenuDeletePuzzle = 1405,
	kMenuReplicatePuzzle = 1406,
	kMenuAbout = 1500,
	kMenuListHelp = 1501,

	kMenuPuzzleName = 1000,
	kMenuPuzzleGoal = 1001,
	kMenuShowGoals = 1002,
	kMenuClear = 1003,
	kMenuRevert = 1004,
	kMenuEmptyToolbar = 1005,
	kMenuPlayGoal = 1100,
	kMenuPlayShowGoals = 1101,
	kMenuPlayReset = 1102,
	kMenuSetInfo = 1600,
	kMenuSetAuthor = 1601,
	kMenuEditorHelp = 1603,
	kMenuPlayerHelp = 1700
};

enum PalmAlerts {
	kAlertGoal = 1000,
	kAlertForgetSolved = 1100,
	kAlertSolved = 1101,
	kAlertAllSolved = 1200,
	kAlertTooLarge = 1201,
	kAlertAboutSet = 1300,
	kAlertNothingCopied = 1301,
	kAlertDeleteSet = 1400,
	kAlertNoPuzzle = 1401,
	kAlertRevert = 1500,
	kAlertAbout = 1501,
	kAlertReset = 1600,
	kAlertNotYet = 1601,
	kAlertPlayerHelp = 1700,
	kAlertTooMany = 1701,
	kAlertEditorHelp = 1800,
	kAlertNameTaken = 1801,
	kAlertListHelp = 1900,
	kAlertDeletePuzzle = 2000,
	kAlertOverlaps = 2100,
	kAlertSetVersion = 2201,
	kAlertNotEditable = 2300,
	kAlertPuzzleVersion = 2301,
	kAlertEmptyToolbar = 2400,
	kAlertReplicateSet = 2500,
	kAlertLocked = 2801,
	kAlertNotReplicated = 3001,
	kAlertReplicated = 3101,
	kAlertNoGoals = 3201
};

enum PalmPictures {
	kPictureFirstBackdrop = 5020,
	kPictureBackdrop = 5030,
	kPictureTrash = 5060,
	kPictureTurn = 5070,
	kPictureGoal = 5080,
	kPictureNoGoal = 5090,
	kPictureArrows = 5100,
	kPictureMore = 5120,
	kPictureLess = 5130,
	kPictureDigits = 5140,
	kPictureLight = 5370,
	kPicturePlug = 5540,
	kPictureBulbLight = 5750
};

/** All of the pictures of a thing are this far apart. */
static const int kNextPicture = 10;

static const uint kStepDelay = 30;

/** How long it goes on once it is solved. */
static const uint kSolvedSteps = 30;

static const uint kArmedTime = 1800;
static const uint kBlinkTime = 400;

/** As far as the corner of a part may go. */
static const int kLastX = 152;

/** How many pixels of a part have to stay over the toolbar for it not to go back. */
static const int kKept = 4;

/** How far off a finger may press, and how far over it what it takes out goes. */
static const int kFingerSlack = 4;
static const int kFingerLift = 14;

/** The color of the light that goes through a magnifying glass. */
static const byte kRays = 120;

static const char *const kProgram = "TIMCOLOR.PRC";

/** How deep that may be in the folder of the game. */
static const int kFolderDepth = 4;

/** What runs while nobody has done anything yet. The program makes it by itself. */
static const byte kIntroPuzzle[] = {
	'V', 1, 'B', 0,
	'G', 0, 0x04, 0x08, 8, 8, 'F',
	'G', 3, 0x00, 0x10, 16, 8, 'F', 'f', 0x0d, 0x13, 0x0d, 0x3b, 0x09, 0x13, 0x09, 0x3b,
	'G', 2, 0x00, 0x38, 32, 8, 'F',
	'G', 0, 0x14, 0x25, 8, 8, 'F',
	'G', 4, 0x43, 0x76, 16, 8, 'F',
	'G', 5, 0x58, 0x76, 4, 16, 'F',
	'G', 7, 0x6b, 0x28, 8, 16, 'F',
	'G', 0, 0x84, 0x27, 8, 8, 'F',
	'G', 1, 0x60, 0x78, 32, 8, 'F',
	'G', 8, 0x87, 0x64, 18, 12, 'F',
	'G', 11, 0x78, 0x6d, 12, 12, 'O', 1, 'F',
	'G', 1, 0x00, 0x78, 32, 8, 'F',
	'G', 4, 0x2c, 0x65, 16, 8, 'O', 1, 'F',
	'G', 5, 0x22, 0x64, 4, 16, 'F',
	'G', 6, 0x11, 0x6c, 12, 12, 'F',
	'G', 1, 0x80, 0x78, 32, 8, 'F',
	'o', 0x00, 0x10, 0x00, 0x38,
	'o', 0x43, 0x76, 0x58, 0x76,
	'o', 0x87, 0x64, 0x78, 0x6d,
	'o', 0x2c, 0x65, 0x22, 0x64,
	0
};

PalmEngine::PalmEngine(OSystem *syst) : Engine(syst),
	_memory(_targetName + ".sav"), _ui(nullptr), _firstList(false), _firstPuzzle(false), _selected(nullptr),
	_edit(false), _intro(false), _goalsShown(false), _solvedSteps(0), _steps(0), _nextStep(0), _offset(0),
	_armed(-1), _armedUntil(0) {
}

PalmEngine::~PalmEngine() {
	delete _ui;
}

bool PalmEngine::hasFeature(EngineFeature f) const {
	return f == kSupportsReturnToLauncher;
}

Common::Error PalmEngine::run() {
	const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatCLUT8();
	const Common::FSNode folder(ConfMan.getPath("path"));

	initGraphics(PalmUi::kSize, PalmUi::kSize + PalmUi::kStripHeight, &format);

	// It is next to the puzzles, or in a folder of its own.
	const Common::FSDirectory directory(folder, kFolderDepth, true, true, true);
	Common::ScopedPtr<Common::SeekableReadStream> file(directory.createReadStreamForMember(kProgram));

	if (!file || !_program.loadStream(*file))
		return Common::Error(Common::kReadingFailed, "Could not read the game's files");

	_ui = new PalmUi(_program);
	_ui->open();

	const PalmForm form = _ui->loadForm(kFormPuzzle);
	auto box = [&](uint16 id) {
		for (const auto &item : form.items) {
			if (item.id == id)
				return item.box;
		}
		return Common::Rect();
	};

	_board = box(1101);
	_toolbar = box(1102);
	_arrows[0] = box(1103);
	_arrows[1] = box(1108);
	_goButton = box(1109);
	_doneButton = box(1110);

	static const uint16 kLess[] = {1107, 1112, 1114}, kMore[] = {1111, 1113, 1115};

	for (uint i = 0; i < kSlots; i++) {
		_slots[i] = box(1104 + i);
		_less[i] = box(kLess[i]);
		_more[i] = box(kMore[i]);
	}

	_memory.load(folder);
	_firstList = _firstPuzzle = _memory.isNew();

	if (_memory._unfinished.empty())
		runIntro();
	else
		resumePuzzle();

	runList();
	_memory.save();

	return Common::kNoError;
}

void PalmEngine::runIntro() {
	_machine.load(Common::Array<byte>(kIntroPuzzle, sizeof(kIntroPuzzle)));
	_intro = true;
	openPuzzle();
	startMachine();

	while (_ui->pump()) {
		const PalmInput &input = _ui->input();

		if (input.pressed || !input.keys.empty())
			break;
		if (input.menu && _ui->runMenu(kMenuIntro))
			break;
		step();
	}

	_intro = false;
	stopMachine();
}

// The list

void PalmEngine::fillList(PalmForm &form) {
	const PalmPuzzles &set = _memory.current();
	PalmItem &list = form.item(kListPuzzles);

	form.item(kListName).text = set.name();
	list.rows.clear();

	for (uint i = 1; i <= set.size(); i++) {
		const char *const mark = set._sequential && i < set._unlocked ? "*" : " ";

		list.rows.push_back(Common::String::format("%u.%s%s", i, mark, set.puzzleName(i).c_str()));
	}

	list.selected = (int)CLIP<uint>(set._selected, 1, set.size()) - 1;
}

void PalmEngine::runList() {
	PalmForm form = _ui->loadForm(kFormList);

	form.menu = kMenuList;

	while (!shouldQuit()) {
		fillList(form);

		if (_firstList) {
			_ui->drawForm(form);
			_firstList = false;
			_ui->alert(kAlertListHelp);
		}

		const uint16 id = _ui->runForm(form);

		_memory.current()._selected = form.item(kListPuzzles).selected + 1;

		if (id == kListPlay) {
			if (checkValid() && loadPuzzle())
				runPuzzle(false);
		} else if (id == kListName) {
			chooseSet();
		} else if (id) {
			handleListMenu(id);
		}

		if (id)
			_memory.save();
	}
}

bool PalmEngine::checkValid() {
	const PalmPuzzles &set = _memory.current();

	if (!set.isValid())
		_ui->alert(kAlertSetVersion, set.name(), Common::String::format("%u", set.version()));

	return set.isValid();
}

bool PalmEngine::checkEditable() {
	const PalmPuzzles &set = _memory.current();

	if (set.isLocked())
		_ui->alert(kAlertNotEditable, set.name());

	return !set.isLocked();
}

void PalmEngine::handleListMenu(uint16 id) {
	PalmPuzzles &set = _memory.current();

	switch (id) {
	case kMenuNewSet:
		newSet();
		return;
	case kMenuRenameSet:
		if (checkEditable())
			renameSet();
		return;
	case kMenuReplicateSet:
		if (checkEditable())
			replicateSet();
		return;
	case kMenuDeleteSet:
		if (!_ui->alert(kAlertDeleteSet, set.name()))
			_memory.removeCurrent();
		return;
	case kMenuForgetSolved:
		if (!_ui->alert(kAlertForgetSolved))
			set._unlocked = set._selected = 1;
		return;
	case kMenuAboutSet:
		if (checkValid())
			_ui->alert(kAlertAboutSet, set._author);
		return;
	case kMenuAbout:
		_ui->alert(kAlertAbout);
		return;
	case kMenuListHelp:
		_ui->alert(kAlertListHelp);
		return;
	default:
		break;
	}

	// The rest changes the puzzles.
	if (!checkValid() || !checkEditable())
		return;

	switch (id) {
	case kMenuNewPuzzle:
		set.insert(set.size() + 1);
		set._selected = set.size();
		// fall through
	case kMenuEditPuzzle:
		if (_machine.load(set.puzzle(set._selected)))
			runPuzzle(true);
		else
			_ui->alert(kAlertPuzzleVersion);
		break;
	case kMenuCopyPuzzle:
		copyPuzzle();
		break;
	case kMenuCutPuzzle:
		if (copyPuzzle())
			deletePuzzle();
		break;
	case kMenuPastePuzzle:
		if (_copied.empty())
			_ui->alert(kAlertNothingCopied);
		else
			set.insert(set._selected, &_copied);
		break;
	case kMenuDeletePuzzle:
		if (!_ui->alert(kAlertDeletePuzzle))
			deletePuzzle();
		break;
	case kMenuReplicatePuzzle:
		if (copyPuzzle()) {
			set.insert(set._selected, &_copied);
			set._selected++;
		}
		break;
	default:
		break;
	}
}

bool PalmEngine::copyPuzzle() {
	const PalmPuzzles &set = _memory.current();

	if (!set._selected || set._selected > set.size()) {
		_ui->alert(kAlertNoPuzzle);
		return false;
	}

	_copied = set.puzzle(set._selected);

	return true;
}

void PalmEngine::deletePuzzle() {
	PalmPuzzles &set = _memory.current();

	if (set._selected && set._selected <= set.size())
		set.remove(set._selected);
}

void PalmEngine::chooseSet() {
	PalmForm form = _ui->loadForm(kFormOpen);
	PalmItem &list = form.item(kOpenSets);

	for (uint i = 0; i < _memory.size(); i++)
		list.rows.push_back(_memory.set(i).name());

	list.selected = _memory.currentIndex();

	if (_ui->runForm(form) != kOpenOk || list.selected < 0)
		return;

	_memory.choose(list.selected);

	if (checkValid())
		_ui->alert(kAlertAboutSet, _memory.current()._author);
}

void PalmEngine::newSet() {
	Common::String name = _memory.current().name();

	if (!_ui->askText(kFormNewSet, kFormNewSet + 2, kFormNewSet + 4, name) || name.empty())
		return;

	if (_memory.find(name) >= 0)
		_ui->alert(kAlertNameTaken);
	else
		_memory.create(name);
}

void PalmEngine::renameSet() {
	Common::String name = _memory.current().name();

	if (!_ui->askText(kFormRenameSet, kFormRenameSet + 2, kFormRenameSet + 4, name) || name.empty() || name == _memory.current().name())
		return;

	if (_memory.find(name) >= 0)
		_ui->alert(kAlertNameTaken);
	else
		_memory.renameCurrent(name);
}

void PalmEngine::replicateSet() {
	static const uint kMostCopies = 50;
	const Common::String name = _memory.current().name();
	Common::String copy = name + " 2";

	if (_ui->alert(kAlertReplicateSet, name, copy))
		return;

	for (uint i = 3; _memory.find(copy) >= 0 && i <= kMostCopies; i++)
		copy = Common::String::format("%s %u", name.c_str(), i);

	if (_memory.find(copy) >= 0 || copy.size() > PalmPuzzles::kMaxName) {
		_ui->alert(kAlertNotReplicated);
		return;
	}

	PalmPuzzles puzzles = _memory.current();

	puzzles.rename(copy);
	_memory.add(puzzles);
	_ui->alert(kAlertReplicated, name, copy);
}

// A puzzle

bool PalmEngine::loadPuzzle() {
	const PalmPuzzles &set = _memory.current();

	if (!set._selected || set._selected > set.size()) {
		_ui->alert(kAlertNoPuzzle);
		return false;
	}

	if (set._sequential && set._selected > set._unlocked) {
		_ui->alert(kAlertNotYet);
		return false;
	}

	if (!set.isPlayable(set._selected)) {
		_ui->alert(kAlertLocked, set.name());
		return false;
	}

	if (!_machine.load(set.puzzle(set._selected))) {
		_ui->alert(kAlertPuzzleVersion);
		return false;
	}

	return true;
}

/** This one is solved. Returns false if there isn't another one to go on with. */
bool PalmEngine::loadNextPuzzle() {
	PalmPuzzles &set = _memory.current();

	set._unlocked = MAX(set._unlocked, set._selected + 1);

	if (set._selected >= set.size()) {
		_memory.save();
		_ui->alert(kAlertAllSolved);
		return false;
	}

	if (!set.isPlayable(set._selected + 1)) {
		_ui->alert(kAlertLocked, set.name());
		return false;
	}

	set._selected++;
	_memory.save();

	return loadPuzzle();
}

void PalmEngine::openPuzzle() {
	_selected = nullptr;
	_goalsShown = false;
	_solvedSteps = 0;
	_armed = -1;
	_offset = 0;
	_nextStep = g_system->getMillis();

	if (!_edit && !_machine._counts[kPalmToolbar[0]])
		scrollToolbar(1);

	redraw();

	if (_edit || _intro)
		return;

	_ui->alert(kAlertGoal, _machine._name, _machine._goal);
	showGoals();
}

void PalmEngine::runPuzzle(bool edit) {
	_edit = edit;
	openPuzzle();

	if (_firstPuzzle && !_edit) {
		_firstPuzzle = false;
		redraw();
		_ui->alert(kAlertPlayerHelp);
	}

	bool over = false;

	while (!over) {
		redraw();

		if (!_ui->pump()) {
			// It is still there the next time.
			stopMachine();
			_machine.connectParts();
			_memory._unfinished = _machine.save();
			_memory._wasEditing = _edit;
			break;
		}

		const PalmInput &input = _ui->input();
		uint16 chosen = 0;
		bool done = false;

		if (input.menu) {
			stopMachine();
			redraw();
			chosen = _ui->runMenu(_edit ? kMenuEditor : kMenuPlayer);
		}

		for (const auto &key : input.keys) {
			if (!chosen)
				chosen = _ui->shortcut(_edit ? kMenuEditor : kMenuPlayer, key);

			switch (key.keycode) {
			case Common::KEYCODE_LEFT:
				nudge(-1, 0);
				break;
			case Common::KEYCODE_RIGHT:
				nudge(1, 0);
				break;
			case Common::KEYCODE_UP:
				nudge(0, -1);
				break;
			case Common::KEYCODE_DOWN:
				nudge(0, 1);
				break;
			case Common::KEYCODE_RETURN:
			case Common::KEYCODE_KP_ENTER:
				if (_machine.isRunning())
					stopMachine();
				else
					startMachine();
				break;
			default:
				break;
			}
		}

		if (chosen) {
			stopMachine();
			if (!handlePuzzleMenu(chosen))
				break;
			continue;
		}

		if (input.pressed) {
			Nearest nearest(input.pen.x, input.pen.y, _ui->touch().slack(kFingerSlack));

			nearest.add(0, _doneButton);
			nearest.add(1, _goButton);

			if (input.pen.y >= _board.bottom && nearest.found()) {
				const Common::Rect &button = nearest.id() ? _goButton : _doneButton;

				_ui->drawButton(button, nearest.id() ? (_machine.isRunning() ? "Stop" : "Go!") : "Done", true);

				if (!_ui->tap(button))
					continue;

				if (!nearest.id())
					done = true;
				else if (_machine.isRunning())
					stopMachine();
				else
					startMachine();
			} else if (_machine.isRunning()) {
				stopMachine();
			} else {
				pressPuzzle();
			}
		}

		if (done) {
			stopMachine();
			over = !_edit || savePuzzle();
			continue;
		}

		if (step())
			over = !finishPuzzle();
	}

	_selected = nullptr;
	_machine.clear();
}

/** Go on with what there was when the game was left. */
void PalmEngine::resumePuzzle() {
	const Common::Array<byte> puzzle = _memory._unfinished;

	_memory._unfinished.clear();

	if (_machine.load(puzzle))
		runPuzzle(_memory._wasEditing);
}

/** It has been solved for a while. Returns false if that is all. */
bool PalmEngine::finishPuzzle() {
	const int answer = _ui->alert(kAlertSolved);

	stopMachine();

	if (shouldQuit())
		return false;

	if (!answer) {
		startMachine();
		return true;
	}

	if (_edit)
		return true;

	if (!loadNextPuzzle())
		return false;

	openPuzzle();

	return true;
}

/** Returns whether it has been solved for long enough. */
bool PalmEngine::step() {
	const uint32 now = g_system->getMillis();

	if (_armed >= 0 && now >= _armedUntil)
		_armed = -1;

	if (!_machine.isRunning() || now < _nextStep)
		return false;

	_nextStep = MAX(_nextStep + kStepDelay, now);
	_steps++;

	if (_machine.step())
		_solvedSteps++;

	redraw();

	return _solvedSteps >= kSolvedSteps;
}

bool PalmEngine::startMachine() {
	_solvedSteps = 0;
	_armed = -1;
	_goalsShown = false;
	_nextStep = g_system->getMillis();
	_machine.connectParts();

	if (_machine.start())
		return true;

	redraw();
	_ui->alert(kAlertOverlaps);

	return false;
}

void PalmEngine::stopMachine() {
	if (_machine.isRunning())
		_machine.stop();
}

void PalmEngine::showGoals() {
	stopMachine();
	_selected = nullptr;
	_goalsShown = true;
}

/** Returns false if there is nothing left to go on with. */
bool PalmEngine::handlePuzzleMenu(uint16 id) {
	switch (id) {
	case kMenuPuzzleName:
		_ui->askText(kFormPuzzleName, kFormPuzzleName + 2, kFormPuzzleName + 4, _machine._name);
		break;
	case kMenuPuzzleGoal:
		_ui->askText(kFormPuzzleGoal, kFormPuzzleGoal + 2, kFormPuzzleGoal + 4, _machine._goal);
		break;
	case kMenuPlayGoal:
		_ui->alert(kAlertGoal, _machine._name, _machine._goal);
		showGoals();
		break;
	case kMenuShowGoals:
	case kMenuPlayShowGoals:
		showGoals();
		break;
	case kMenuClear:
	case kMenuPlayReset:
		if (_ui->alert(kAlertReset))
			break;
		for (uint i = _machine._parts.size(); i--; ) {
			if (_edit || !_machine._parts[i]->fixed)
				returnPart(_machine._parts[i]);
		}
		break;
	case kMenuRevert:
		if (_ui->alert(kAlertRevert))
			break;
		_selected = nullptr;
		if (!_machine.load(_memory.current().puzzle(_memory.current()._selected)))
			return false;
		openPuzzle();
		break;
	case kMenuEmptyToolbar:
		if (!_ui->alert(kAlertEmptyToolbar))
			Common::fill(_machine._counts, _machine._counts + kPalmKindCount, 0);
		break;
	case kMenuSetInfo:
		editSetInfo();
		break;
	case kMenuSetAuthor:
		editAuthor();
		break;
	case kMenuEditorHelp:
		_ui->alert(kAlertEditorHelp);
		break;
	case kMenuPlayerHelp:
		_ui->alert(kAlertPlayerHelp);
		break;
	default:
		break;
	}

	return true;
}

void PalmEngine::editSetInfo() {
	PalmPuzzles &set = _memory.current();
	PalmForm form = _ui->loadForm(kFormSetInfo);

	// What was to get paid for them needs the author to be around.
	form.remove(kSetInfoFree);
	form.remove(kSetInfoFreeLabel);
	form.remove(kSetInfoLocked);

	form.item(kSetInfoSequential).on = set._sequential;

	if (_ui->runForm(form) == kSetInfoOk) {
		set._sequential = form.item(kSetInfoSequential).on;
		_memory.save();
	}
}

void PalmEngine::editAuthor() {
	if (_ui->askText(kFormAuthor, kFormAuthor + 2, kFormAuthor + 4, _memory.current()._author))
		_memory.save();
}

/** Returns false if the player goes on with it. */
bool PalmEngine::savePuzzle() {
	bool hasGoal = false;

	for (const auto &part : _machine._parts)
		hasGoal |= part->goal;

	if (!hasGoal && _ui->alert(kAlertNoGoals))
		return false;

	_machine.connectParts();

	const Common::Array<byte> data = _machine.save();

	if (data.size() > PalmMachine::kMaxSize) {
		_ui->alert(kAlertTooLarge);
		return false;
	}

	_memory.current().setPuzzle(_memory.current()._selected, data);

	return true;
}

// What there is on the screen

void PalmEngine::redraw() {
	Graphics::Surface &screen = _ui->screen();

	drawBoard();
	screen.fillRect(Common::Rect(0, _board.bottom, PalmUi::kSize, PalmUi::kSize), _intro ? PalmUi::kSky : PalmUi::kWhite);

	if (_intro) {
		_ui->drawCentered("(c) 2001, Sierra On-Line, Inc.", 147);
		return;
	}

	drawToolbar();
	_ui->drawButton(_doneButton, "Done");
	_ui->drawButton(_goButton, _machine.isRunning() ? "Stop" : "Go!");
}

void PalmEngine::drawBoard() {
	static const int kLayers = 4;

	_ui->screen().fillRect(_board, PalmUi::kSky);
	_ui->drawPicture(_machine._backdrop ? kPictureBackdrop : kPictureFirstBackdrop, _board.left, _board.top);

	if (!_machine.isRunning())
		_machine.connectParts();

	for (int layer = 1; layer < 1 << kLayers; layer <<= 1) {
		for (const auto &part : _machine._parts) {
			if (part->traits().layers & layer)
				drawPart(*part, layer);
		}
	}

	if (_machine.isRunning())
		return;

	Common::Array<const PalmPart *> overlaps;
	_machine.findOverlaps(&overlaps);

	for (const auto &part : overlaps) {
		const Common::Rect box = part->box();

		_ui->screen().drawLine(box.left, box.top, box.right - 1, box.bottom - 1, PalmUi::kBlack);
		_ui->screen().drawLine(box.left, box.bottom - 1, box.right - 1, box.top, PalmUi::kBlack);
	}

	if (_selected)
		drawSelection(*_selected, true);

	// They blink.
	if (_goalsShown && g_system->getMillis() / kBlinkTime % 2 == 0) {
		for (const auto &part : _machine._parts) {
			if (part->goal)
				drawSelection(*part, false);
		}
	}
}

void PalmEngine::drawPart(const PalmPart &part, int layer) {
	const int x = part.pos.x, y = part.pos.y, first = part.traits().picture;
	const bool running = _machine.isRunning(), selected = &part == _selected;

	// What is reached by something is only seen of the part that is chosen.
	auto drawSource = [&]() {
		if (selected && part.source)
			drawConnection(*part.source);
	};

	switch (part.kind) {
	case kPalmBulb:
		if (layer == 1)
			_ui->drawPicture(first, x, y);
		else if (running ? part.level != 0 : selected && (part.out[0] || part.out[1]))
			drawConnection(part);
		break;

	case kPalmFlashlight:
		if (layer == 1)
			_ui->drawPicture(first + (part.facing ? kNextPicture : 0), x, y);
		else if (running ? part.level != 0 : selected && part.out[0])
			drawConnection(part);
		break;

	case kPalmMagnifier:
		if (layer == 1) {
			_ui->drawPicture(first, x, y);
		} else if (running) {
			if (part.level && part.out[0] && part.out[0]->level)
				drawConnection(part);
		} else if (selected) {
			drawSource();
			drawConnection(part);
		}
		break;

	case kPalmSolarCell:
		_ui->drawPicture(first + (part.facing ? kNextPicture : 0), x, y);
		if (part.out[0])
			drawConnection(part);
		drawSource();
		break;

	case kPalmOutlet:
		if (layer == 1) {
			_ui->drawPicture(first, x, y);
		} else {
			_ui->drawPicture(first + (part.level == part.facing ? 1 : 2) * kNextPicture, x + 2, y + 2);
			if (part.out[0])
				drawConnection(part);
		}
		break;

	case kPalmMotor:
	case kPalmPulley:
		if (layer == 2)
			_ui->drawPicture(first + (part.phase >> 2) * kNextPicture, x, y);
		else if (part.out[0])
			drawBelt(part);
		break;

	case kPalmGenerator:
		_ui->drawPicture(first + (part.phase >> 2) * kNextPicture, x, y);
		if (part.out[0])
			drawConnection(part);
		break;

	case kPalmConveyor:
		_ui->drawPicture(first + (part.phase >> 2) * kNextPicture, x, y);
		break;

	case kPalmFan:
		_ui->drawPicture(first + ((part.facing ? 2 : 0) + (part.phase >> 2)) * kNextPicture, x, y);
		break;

	case kPalmCandle:
	case kPalmRocket: {
		const int flame = part.lit ? 2 + (_steps >> 2) % 2 : 1;

		_ui->drawPicture(first, x, y);
		_ui->drawPicture(first + flame * kNextPicture, x, y + (part.kind == kPalmCandle ? -4 : 16));
		if (!part.lit)
			drawSource();
		break;
	}

	default:
		_ui->drawPicture(first, x, y);
		break;
	}
}

/** What goes from a part to what it is connected to. */
void PalmEngine::drawConnection(const PalmPart &part) {
	const int x = part.pos.x, y = part.pos.y;

	switch (part.kind) {
	case kPalmBulb:
		_ui->drawPicture(kPictureBulbLight, x - 7, y);
		break;
	case kPalmFlashlight:
		_ui->drawPicture(kPictureLight, part.facing ? x - 8 : x + part.width + 1, y);
		break;
	case kPalmSolarCell:
		_ui->drawPicture(kPicturePlug, part.facing ? x + 4 : x + 15, y + 4);
		break;
	case kPalmGenerator:
		_ui->drawPicture(kPicturePlug, x + 9, y + 2);
		break;
	case kPalmOutlet:
		_ui->drawPicture(kPicturePlug, x + 9, y + 4);
		break;
	case kPalmMagnifier:
		if (part.out[0]) {
			const PalmPart &to = *part.out[0];
			const int toX = (to.x >> 4) + to.traits().fuseX, toY = (to.y >> 4) + to.traits().fuseY;

			_ui->screen().drawLine(x + part.width / 2, y, toX, toY, kRays);
			_ui->screen().drawLine(x + part.width / 2, y + 7, toX, toY, kRays);
		}
		break;
	default:
		break;
	}
}

void PalmEngine::drawBelt(const PalmPart &part) {
	// It shakes where it starts, as that turns.
	static const Common::Point kShakes[] = {Common::Point(0, 0), Common::Point(1, 0), Common::Point(1, 1), Common::Point(0, 1)};
	const Common::Point &shake = kShakes[part.phase >> 2 & 3];

	for (int i = 0; i < 8; i += 4)
		_ui->screen().drawLine(part.belt[i] + shake.x, part.belt[i + 1] + shake.y, part.belt[i + 2], part.belt[i + 3], PalmUi::kBlack);
}

/** The frame around a part that is chosen. */
static Common::Rect frameOf(const PalmPart &part) {
	return Common::Rect(part.pos.x - 2, part.pos.y - 2, part.pos.x + part.width + 1, part.pos.y + part.height + 1);
}

Common::Rect PalmEngine::trashBox(const PalmPart &part) {
	const Common::Rect frame = frameOf(part);
	const Common::Point size = _ui->pictureSize(kPictureTrash);

	return Common::Rect(frame.right, frame.bottom, frame.right + size.x, frame.bottom + size.y);
}

Common::Rect PalmEngine::turnBox(const PalmPart &part) {
	const Common::Rect frame = frameOf(part);
	const Common::Point size = _ui->pictureSize(kPictureTurn);

	return part.has(kPalmFlips) ? Common::Rect(frame.left - size.x, frame.bottom, frame.left, frame.bottom + size.y) : Common::Rect();
}

Common::Rect PalmEngine::goalBox(const PalmPart &part) {
	const Common::Rect frame = frameOf(part);
	const Common::Point size = _ui->pictureSize(kPictureGoal);

	return _edit && part.has(kPalmGoals) ? Common::Rect(frame.right, frame.top - size.y, frame.right + size.x, frame.top) : Common::Rect();
}

void PalmEngine::drawSelection(const PalmPart &part, bool handles) {
	const Common::Rect frame = frameOf(part);

	_ui->screen().drawLine(frame.left, frame.top, frame.right, frame.top, PalmUi::kBlack);
	_ui->screen().drawLine(frame.right, frame.top, frame.right, frame.bottom, PalmUi::kBlack);
	_ui->screen().drawLine(frame.left, frame.bottom, frame.right, frame.bottom, PalmUi::kBlack);
	_ui->screen().drawLine(frame.left, frame.top, frame.left, frame.bottom, PalmUi::kBlack);

	if (!handles)
		return;

	const Common::Rect trash = trashBox(part), turn = turnBox(part), goal = goalBox(part);

	_ui->drawPicture(kPictureTrash, trash.left, trash.top);
	if (!turn.isEmpty())
		_ui->drawPicture(kPictureTurn, turn.left, turn.top);
	if (!goal.isEmpty())
		_ui->drawPicture(part.goal ? kPictureGoal : kPictureNoGoal, goal.left, goal.top);
}

/** The kind of part that there is in a slot of the toolbar, or -1. */
int PalmEngine::slotKind(uint slot) const {
	for (uint i = 0; i < kPalmKindCount; i++) {
		const PalmKind kind = kPalmToolbar[(_offset + i) % kPalmKindCount];

		if ((_edit || _machine._counts[kind]) && !slot--)
			return kind;
	}

	return -1;
}

void PalmEngine::drawToolbar() {
	for (uint i = 0; i < 2; i++)
		_ui->drawPicture(kPictureArrows + i * kNextPicture, _arrows[i].left, _arrows[i].top);

	for (uint i = 0; i < kSlots; i++) {
		const int kind = slotKind(i);

		if (kind < 0)
			break;

		const PalmPart part((PalmKind)kind);
		const int bottom = _slots[i].bottom;

		_ui->drawPicture(part.traits().toolbarPicture, _slots[i].left, _slots[i].top);

		if (_edit) {
			_ui->drawPicture(kPictureLess, _less[i].left, bottom);
			_ui->drawPicture(kPictureMore, _more[i].left, bottom);
		}

		_ui->drawPicture(kPictureDigits + MIN<uint>(_machine._counts[kind], PalmMachine::kMaxCount) * kNextPicture, _more[i].left - 5, bottom);

		if ((int)i == _armed)
			_ui->screen().frameRect(_slots[i], PalmUi::kBlack);
	}
}

// What the player does with it

void PalmEngine::scrollToolbar(int by) {
	for (uint i = 0; i < kPalmKindCount; i++) {
		_offset = (_offset + kPalmKindCount + by) % kPalmKindCount;

		if (_edit || _machine._counts[kPalmToolbar[_offset]])
			return;
	}
}

void PalmEngine::scrollToolbarTo(PalmKind kind) {
	for (uint i = 0; i < kPalmKindCount; i++) {
		if (kPalmToolbar[i] == kind)
			_offset = i;
	}
}

PalmPart *PalmEngine::createPart(PalmKind kind) {
	PalmPart *part = _machine.add(kind);

	if (!part) {
		redraw();
		_ui->alert(kAlertTooMany, Common::String::format("%u", PalmMachine::kMaxParts));
		return nullptr;
	}

	part->fixed = _edit;
	if (!_edit && _machine._counts[kind])
		_machine._counts[kind]--;
	_selected = part;

	return part;
}

void PalmEngine::returnPart(PalmPart *part) {
	const PalmKind kind = part->kind;

	if (_selected == part)
		_selected = nullptr;
	_machine.remove(part);

	if (!_edit && _machine._counts[kind] < PalmMachine::kMaxCount)
		_machine._counts[kind]++;
	scrollToolbarTo(kind);
}

void PalmEngine::movePart(PalmPart &part, int x, int y) {
	part.place(CLIP(x, 0, kLastX), MAX(y, 0));
}

void PalmEngine::nudge(int dx, int dy) {
	if (!_selected || _machine.isRunning())
		return;

	// Those on a grid go to the next place on it.
	if (_selected->has(kPalmSnaps)) {
		dx *= 16;
		dy *= 8;
	}

	movePart(*_selected, _selected->pos.x + dx, MIN(_selected->pos.y + dy, _board.bottom - kKept - 5));
}

void PalmEngine::pressPuzzle() {
	const Common::Point pen = _ui->input().pen;
	const int armed = _armed;

	_armed = -1;
	_goalsShown = false;

	if (pen.y >= _board.bottom) {
		Nearest nearest(pen.x, pen.y, _ui->touch().slack(kFingerSlack));

		nearest.add(0, _arrows[0]);
		nearest.add(1, _arrows[1]);

		for (uint i = 0; i < kSlots && slotKind(i) >= 0; i++) {
			nearest.add(2 + i, _slots[i]);
			if (_edit) {
				nearest.add(2 + kSlots + i, _less[i]);
				nearest.add(2 + kSlots * 2 + i, _more[i]);
			}
		}

		if (!nearest.found())
			return;

		if (nearest.id() < 2) {
			if (_ui->tap(_arrows[nearest.id()]))
				scrollToolbar(nearest.id() ? 1 : -1);
			return;
		}

		const uint slot = (nearest.id() - 2) % kSlots, what = (nearest.id() - 2) / kSlots;
		uint16 &count = _machine._counts[slotKind(slot)];

		if (!what)
			pressSlot(slot);
		else if (what == 1 && _ui->tap(_less[slot]) && count)
			count--;
		else if (what == 2 && _ui->tap(_more[slot]) && count < PalmMachine::kMaxCount)
			count++;
		return;
	}

	if (armed >= 0 && slotKind(armed) >= 0) {
		PalmPart *const part = createPart((PalmKind)slotKind(armed));

		if (part)
			movePart(*part, pen.x - 8, pen.y - 8);
		return;
	}

	pressBoard();
}

void PalmEngine::pressBoard() {
	const Common::Point pen = _ui->input().pen;
	const int slack = _ui->touch().slack(kFingerSlack);

	if (_selected) {
		const Common::Rect boxes[] = {trashBox(*_selected), turnBox(*_selected), goalBox(*_selected)};
		Nearest nearest(pen.x, pen.y, slack);

		for (uint i = 0; i < ARRAYSIZE(boxes); i++)
			nearest.add(i, boxes[i]);

		// A finger that is on the part itself isn't after what is around it.
		if (nearest.found() && (boxes[nearest.id()].contains(pen) || !_selected->box().contains(pen))) {
			if (!_ui->tap(boxes[nearest.id()]))
				return;

			if (nearest.id() == 0)
				returnPart(_selected);
			else if (nearest.id() == 1)
				_selected->turn();
			else
				_selected->goal = !_selected->goal;
			return;
		}
	}

	Nearest nearest(pen.x, pen.y, slack);

	for (uint i = 0; i < _machine._parts.size(); i++) {
		if (_edit || !_machine._parts[i]->fixed)
			nearest.add(i, _machine._parts[i]->box());
	}

	_selected = nearest.found() ? _machine._parts[nearest.id()] : nullptr;

	if (_selected)
		dragPart(_selected);
}

void PalmEngine::dragPart(PalmPart *part) {
	const PalmInput &input = _ui->input();
	const Common::Point start = input.pen, from = part->pos;
	bool moved = false;

	while (input.down) {
		redraw();

		if (!_ui->pump())
			return;

		moved = moved || _ui->touch().hasMoved(start, input.pen, 0);
		if (!moved)
			continue;

		const Common::Point to = from + input.pen - start;

		movePart(*part, to.x, to.y);

		if (to.y + kKept >= _board.bottom) {
			returnPart(part);
			redraw();
			_ui->tap(_toolbar);
			return;
		}
	}
}

/** Take a part out of the toolbar, or if it is just pressed, get it ready to be put somewhere. */
void PalmEngine::pressSlot(uint slot) {
	const PalmInput &input = _ui->input();
	const PalmKind kind = (PalmKind)slotKind(slot);
	const int lift = _ui->touch() ? kFingerLift : 0;
	PalmPart *part = nullptr;
	bool inside = true;

	while (input.down) {
		const bool now = _slots[slot].contains(input.pen);

		if (now != inside) {
			inside = now;
			if (inside && part) {
				_selected = nullptr;
				_machine.remove(part);
				part = nullptr;
				if (!_edit)
					_machine._counts[kind]++;
			} else if (!inside && !part) {
				const uint offset = _offset;

				part = createPart(kind);
				if (!part)
					return;
				_offset = offset;
			}
		}

		if (part)
			movePart(*part, input.pen.x - part->width / 2, input.pen.y - lift - part->height / 2);

		redraw();

		if (!_ui->pump())
			return;
	}

	if (part && input.pen.y - lift >= _board.bottom) {
		returnPart(part);
	} else if (!part && inside) {
		_armed = slot;
		_armedUntil = g_system->getMillis() + kArmedTime;
	}
}

} // End of namespace Tim
