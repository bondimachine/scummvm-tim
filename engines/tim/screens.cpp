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
#include "common/util.h"

#include "tim/font.h"
#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/panels.h"
#include "tim/password.h"
#include "tim/tim.h"

/*
 * What is round the board, and the screens that come up instead of it.
 */

namespace Tim {

/** Pictures of CP.BMP. The buttons have another, pressed, right after them. */
enum ControlPicture {
	kControlTitle = 3,
	kControlAirTitle = 4,
	kControlGravityTitle = 5,
	kControlHandle = 6,
	kControlGravity = 7,
	kControlAir = 8,
	kControlRail = 9,
	kControlPlay = 16,
	kControlQuit = 18,
	kControlSpeaker = 20,
	kControlFreeform = 27,
	kControlDisk = 29,
	kControlRestart = 31,
	kControlLoad = 33,
	kControlSave = 35,
	kControlUp = 37,
	kControlDown = 39,
	kControlSelect = 41,
	kControlPaper = 43
};

/** What there is to put in the bin of a machine of one's own, as the game has it. */
static const uint16 kAdjustParts[] = {
	kPartBowlingBall, kPartBasketball, kPartCannonball, kPartBaseball, kPartTennisBall, kPartBalloon, kPartTeeter,
	kPartBellows, kPartBoxingGlove, kPartTrampoline, kPartRope, kPartHook, kPartPulley, kPartPistol,
	kPartScissors, kPartOutlet, kPartGenerator, kPartSolarPanel, kPartFan, kPartMotor, kPartBrickWall,
	kPartPipeWall, 47, kPartWoodWall, kPartHoop, kPartBelt, kPartGear, kPartConveyor,
	kPartJackInTheBox, kPartWindmill, kPartMagnifier, kPartFlashlight, kPartBulb, kPartCannon, kPartDynamite,
	kPartRocket, kPartCandle, kPartPlunger, kPartBucket, kPartBirdcage, kPartCat, kPartMouse,
	kPartMouseCage, kPartFishbowl, kPartMonkey, kPartVacuum, kPartCheese, kPartNail, kPartMel,
	kPartMelHouse, kPartSuperBall, kPartDirtWall, kPartAlligator, kPartTeapot, kPartEightBall, kPartBumper
};

/** They go in rows, each in a place of its own. */
static const uint kAdjustColumns = 7;
static const uint kAdjustRows = 4;
static const uint kAdjustCells = kAdjustColumns * kAdjustRows;
static const int kAdjustLeft = 64;
static const int kAdjustTop = 64;
static const int kAdjustWidth = 64;
static const int kAdjustHeight = 50;
static const int kAdjustPicture = 48;

/**
 * The other button of the mouse is not easy to come by with a finger, so there
 * is something to press for the panel. This is how large it is.
 */
static const int kPanelButton = 40;

/** The column down the side of the board. */
static const int kColumnX = 568;
static const int kBinX = 576;
static const int kBinWidth = 56;
static const int kBinTop = 100;
static const int kBinRowHeight = 52;
static const int kBinIconHeight = 42;

/** How far below the pointer the picture of what is in hand is carried. */
static const int kHeldLinkOffset = 6;
static const int kLowestCount = 353;

/** The wheels that show the points, which are as wide as the pictures. */
static const int kWheelPitch = 32;
static const int kWheelTop = 27;
static const int kWheelBottom = 70;

/** The sliders, and what the ends of them stand for. */
static const int kSliderX = 61;
static const int kSliderGrip = 6;
static const int kSliderLength = 160;
static const int kMostGravity = 512;
static const int kMostAir = 128;

static const int kMostVolume = 6;

/** A held button goes again once every so many steps. */
static const uint kRepeatAfter = 8;
static const uint kPageEvery = 4;
static const uint kBlinkEvery = 8;

/** The sound of a puzzle solved. */
static const uint16 kSoundSolved = 19;

/** The longest password, and name of a machine. */
static const uint kMostPassword = 25;
static const uint kMostFileName = 13;

static const char *const kFreeformTitle = "FREEFORM MODE";

void Bonus::step() {
	if (!points)
		return;

	turn += points > 4000 ? 4 : points > 3000 ? 3 : points > 1800 ? 2 : 1;

	if (turn > kDigitHeight) {
		turn = 0;
		points--;
	}
}

// --- going from one to another ----------------------------------------------

void TimEngine::setView(View view) {
	finishGoal();
	_view = view;
	_heldButton = kButtonNone;
	_dialog = Dialog();
	hover();
}

void TimEngine::emptyHands() {
	_hands->giveUp();
}

void TimEngine::finishGoal() {
	_typingGoal = false;
	_touch.showKeyboard(false);
}

void TimEngine::openPanel() {
	if (_mode != kModeBuild)
		stopMachine();

	emptyHands();
	setView(kViewPanel);
}

void TimEngine::openSelect() {
	_listPick = _levelIndex;
	_listTop = _listPick / kPuzzleRows * kPuzzleRows;
	_typed.clear();
	setView(kViewSelect);
}

void TimEngine::openFiles(bool saving) {
	_saving = saving;
	_listTop = 0;
	_typed.clear();
	listMachines();
	setView(kViewFiles);
}

void TimEngine::choosePuzzle(uint index) {
	// Going back to an easier one costs what there is.
	if (index < _levelIndex)
		_score = 0;

	if (index != _levelIndex || _freeform)
		showLevel(index);

	openPanel();
}

uint TimEngine::puzzle() const {
	// They go by number, as in L12.LEV.
	return _freeform || _levelNames.empty() ? 0 : atoi(_levelNames[_levelIndex].c_str() + 1);
}

/** The puzzles of the whole game that want the same as each of the demos. */
static const uint16 kPuzzlesOfDemo[] = {2, 20, 21, 22, 1, kMiceOfDemo, 30, 79};
static const uint16 kPuzzlesOfLaterDemo[] = {88, 17, 53, 19, 7, 57, 88, 150, 53, kMelAndBobOfDemo};

uint TimEngine::goalPuzzle() const {
	const uint number = puzzle();

	if (!_demo || !number)
		return number;

	const uint16 *const wants = _evenMore ? kPuzzlesOfLaterDemo : kPuzzlesOfDemo;
	const uint count = _evenMore ? ARRAYSIZE(kPuzzlesOfLaterDemo) : ARRAYSIZE(kPuzzlesOfDemo);

	return number <= count ? wants[number - 1] : number;
}

void TimEngine::unlock(uint puzzle) {
	if (puzzle <= _unlocked)
		return;

	_unlocked = puzzle;
	ConfMan.setInt("unlocked_puzzle", _unlocked);
	ConfMan.flushToDisk();
}

void TimEngine::tryPassword() {
	Common::String password = _typed;
	uint score;
	const bool right = takeScore(password, score);

	_typed.clear();

	for (uint i = 0; i < _passwords.size() && i < _levelNames.size(); i++) {
		if (!_passwords[i].equalsIgnoreCase(password))
			continue;

		const uint next = MIN<uint>(i + 1, _levelNames.size() - 1);

		unlock(next);
		choosePuzzle(next);
		_score = score;

		if (!right)
			tell("SCORE CODE INVALID", "That score code is invalid.  Your score will be set to zero.");

		return;
	}

	tell("BAD PASSWORD", "That is not a valid password.");
}

// --- what is asked and told -------------------------------------------------

void TimEngine::tell(const char *title, const char *text) {
	ask(kAskNothing, title, text, "CONTINUE", "");
	_dialog.kind = kDialogMessage;
}

void TimEngine::ask(Question about, const char *title, const char *text, const char *first,
					const char *second) {
	_dialog.kind = kDialogQuestion;
	_dialog.about = about;
	_dialog.title = title;
	_dialog.text = text;
	_dialog.first = first;
	_dialog.second = second;
	_heldButton = kButtonNone;
}

void TimEngine::askToReplay() {
	if (_levelIndex + 1 < _levelNames.size()) {
		ask(kAskReplay, "REPLAY SOLUTION", "Do you want to advance to the next puzzle or replay your "
			"solution to this puzzle?", "REPLAY", "ADVANCE");
	} else if (_demo) {
		ask(kAskReplay, "SOLVED ALL PUZZLES", "You have completed all puzzles in this demo.", "REPLAY", "ADVANCE");
	} else {
		ask(kAskReplay, "SOLVED ALL PUZZLES", "Wow!!  INCREDIBLE Job!!!  You have solved all of the "
			"puzzles!!  Advance will take you to freeform mode.", "REPLAY", "ADVANCE");
	}
}

void TimEngine::solved() {
	_mode = kModeSolved;

	if (_replaying) {
		askToReplay();
		return;
	}

	const uint points = _bonus[0].points + _bonus[1].points;

	_score += points;
	_bonus[0] = _bonus[1] = Bonus();
	playSound(kSoundSolved);

	_dialog = Dialog();
	_dialog.kind = kDialogCompleted;
	_dialog.title = Common::String::format("PUZZLE %u COMPLETED!", puzzle());
	_dialog.text = Common::String::format("Total bonus points: %u", points);
	_heldButton = kButtonNone;

	if (_levelIndex + 1 < _levelNames.size()) {
		unlock(_levelIndex + 1);

		if (_levelIndex < _passwords.size())
			_dialog.first = addScore(_passwords[_levelIndex], _score);
	}
}

void TimEngine::answer(bool first) {
	const DialogKind kind = _dialog.kind;
	const Question about = _dialog.about;

	_dialog = Dialog();
	_heldButton = kButtonNone;

	if (kind == kDialogCompleted) {
		askToReplay();
		return;
	}

	if (about == kAskReplay) {
		if (first) {
			startMachine();
			_replaying = true;
		} else if (_levelIndex + 1 < _levelNames.size()) {
			showLevel(_levelIndex + 1);
			openPanel();
		} else if (isFirstDemo()) {
			showLevel(_levelIndex);
			openSelect();
		} else {
			enterFreeform();
		}

		return;
	}

	if (!first)
		return;

	switch (about) {
	case kAskFreeform:
		enterFreeform();
		break;

	case kAskLeaveFreeform:
		showLevel(_levelIndex);
		openSelect();
		break;

	case kAskRestart:
		if (_freeform)
			_level->setGoal("");

		layOutLevel();
		setView(kViewBoard);
		break;

	case kAskQuit:
		_quit = true;
		break;

	case kAskOverwrite:
		saveMachineFile(_typed);
		break;

	case kAskClearBin:
		clearBin();
		break;

	default:
		break;
	}
}

// --- the controls -----------------------------------------------------------

Common::Rect TimEngine::buttonRect(Button button) const {
	switch (button) {
	case kButtonRun:
		return Common::Rect(576, 0, 633, 64);
	case kButtonBinBack:
		return Common::Rect(576, 67, 604, 91);
	case kButtonBinForward:
		return Common::Rect(608, 67, 640, 91);

	case kButtonPlay:
		return _view == kViewSelect ? Common::Rect(496, 300, 536, 340)
			: _view == kViewAdjust ? Common::Rect(400, 292, 424, 328) : Common::Rect(58, 91, 80, 127);
	case kButtonVolumeUp:
		return Common::Rect(88, 93, 110, 110);
	case kButtonVolumeDown:
		return Common::Rect(88, 111, 110, 127);
	case kButtonRestart:
		return Common::Rect(188, 92, 207, 124);
	case kButtonQuit:
		return Common::Rect(216, 96, 241, 120);
	case kButtonSelect:
		return Common::Rect(109, 133, 141, 164);
	case kButtonFreeform:
		return Common::Rect(57, 134, 96, 172);
	case kButtonLoad:
		return Common::Rect(150, 140, 192, 165);
	case kButtonSave:
		return Common::Rect(200, 140, 242, 165);
	case kButtonGravity:
		return Common::Rect(65, 200, 226, 249);
	case kButtonAir:
		return Common::Rect(65, 276, 226, 325);

	case kButtonListUp:
		return _view == kViewSelect ? Common::Rect(460, 66, 492, 98) : Common::Rect(188, 116, 220, 148);
	case kButtonListDown:
		return _view == kViewSelect ? Common::Rect(460, 264, 492, 296) : Common::Rect(188, 224, 220, 256);
	case kButtonAccept:
		return Common::Rect(54, 297, 118, 329);
	case kButtonCancel:
		return Common::Rect(182, 297, 262, 329);

	case kButtonGoal:
		return Common::Rect(272, 255, 528, 331);
	case kButtonAdjust:
		return Common::Rect(kBinX, 93, kBinX + kBinWidth, 360);
	case kButtonMore:
		return Common::Rect(436, 300, 460, 320);
	case kButtonClear:
		return Common::Rect(476, 292, 500, 324);

	case kButtonFirst:
		return _panels->buttonRect(_dialog.first, 200, 212);
	case kButtonSecond:
		return _panels->buttonRect(_dialog.second, 360 - Panels::roundUp(_font->getStringWidth(_dialog.second)), 212);

	default:
		return Common::Rect();
	}
}

bool TimEngine::buttonShows(Button button) const {
	if (_dialog.kind != kDialogNone) {
		return (button == kButtonFirst && _dialog.kind != kDialogCompleted)
			|| (button == kButtonSecond && _dialog.kind == kDialogQuestion);
	}

	switch (_view) {
	case kViewBoard:
		return button >= kButtonRun && button <= kButtonBinForward;

	case kViewPanel:
		if (button == kButtonFreeform)
			return !_freeform;
		if (button == kButtonLoad || button == kButtonSave)
			return _freeform;
		if (button == kButtonGoal || button == kButtonAdjust)
			return _freeform && _evenMore;

		return button >= kButtonPlay && button <= kButtonAir;

	case kViewSelect:
		return button == kButtonPlay || button == kButtonListUp || button == kButtonListDown;

	case kViewFiles:
		return button >= kButtonListUp && button <= kButtonCancel;

	case kViewAdjust:
		return button == kButtonPlay || button == kButtonMore || button == kButtonClear
			|| button == kButtonBinBack || button == kButtonBinForward;

	default:
		return false;
	}
}

/** How far from a button a finger may be. */
static const int kButtonSlack = 6;

Button TimEngine::buttonAt(int x, int y) const {
	for (int i = kButtonNone + 1; i < kButtonCount; i++) {
		if (buttonShows((Button)i) && buttonRect((Button)i).contains(x, y))
			return (Button)i;
	}

	// A finger does not have to be right on one of them.
	if (_touch && (_view != kViewBoard || _dialog.kind != kDialogNone) && x < kPlayfieldWidth) {
		Nearest nearest(x, y, kButtonSlack);

		for (int i = kButtonNone + 1; i < kButtonCount; i++) {
			if (buttonShows((Button)i))
				nearest.add(i, buttonRect((Button)i));
		}

		if (nearest.found())
			return (Button)nearest.id();
	}

	// The machine on the control panel is as good as the button.
	if (_view == kViewPanel && _dialog.kind == kDialogNone && Common::Rect(272, 72, 529, 233).contains(x, y))
		return kButtonPlay;

	return kButtonNone;
}

bool TimEngine::isDown(Button button) const {
	return _heldButton == button && buttonAt(_mouse.x, _mouse.y) == button;
}

void TimEngine::pressButton(Button button) {
	switch (button) {
	case kButtonFirst:
	case kButtonSecond:
		answer(button == kButtonFirst);
		break;

	case kButtonRun:
		startMachine();
		break;

	case kButtonPlay:
		if (_view != kViewSelect)
			setView(kViewBoard);
		else if (!_typed.empty())
			tryPassword();
		else
			choosePuzzle(_listPick);
		break;

	case kButtonRestart:
		ask(kAskRestart, "RESTART LEVEL", "Are you sure you want to clear all parts and restart this level?");
		break;

	case kButtonQuit:
		ask(kAskQuit, "QUIT GAME", "Are you sure you want to quit the game?");
		break;

	case kButtonSelect:
		if (_freeform)
			ask(kAskLeaveFreeform, "LEAVE FREEFORM MODE", "Are you sure you want to leave freeform mode?");
		else
			openSelect();
		break;

	case kButtonFreeform:
		if (_demo) {
			tell("FREEFORM NOT ACTIVE", "Freeform mode is only available in the full game version of "
				 "'The Incredible Machine'.");
			break;
		}

		ask(kAskFreeform, kFreeformTitle, "Are you sure you want to enter freeform mode?");
		break;

	case kButtonLoad:
	case kButtonSave:
		if (_demo) {
			if (button == kButtonSave)
				tell("SAVE MACHINE NOT ACTIVE", "Saving of machines is only available in the full game.");
			else
				tell("LOAD MACHINE NOT ACTIVE", "Loading of machines is only available in the full game.");

			break;
		}

		openFiles(button == kButtonSave);
		break;

	case kButtonAccept:
		acceptFile();
		break;

	case kButtonCancel:
		setView(kViewPanel);
		break;

	case kButtonGoal:
		_typingGoal = true;
		_touch.showKeyboard(true);
		break;

	case kButtonAdjust:
		_adjustTop = 0;
		setView(kViewAdjust);
		break;

	case kButtonMore:
		_adjustTop = _adjustTop + kAdjustCells < ARRAYSIZE(kAdjustParts) ? _adjustTop + kAdjustCells : 0;
		break;

	case kButtonClear:
		ask(kAskClearBin, "CLEAR PARTS BIN", "Are you sure you want to clear the parts bin?");
		break;

	default:
		// The rest go as soon as they are pressed.
		break;
	}
}

void TimEngine::repeatButton() {
	if (!isDown(_heldButton))
		return;

	const uint rows = _view == kViewSelect ? kPuzzleRows : kFileRows;
	const uint count = _view == kViewSelect ? _levelNames.size() : _machines.size();

	switch (_heldButton) {
	case kButtonBinBack:
	case kButtonBinForward:
		turnBinPage(_heldButton == kButtonBinForward);
		break;

	case kButtonVolumeUp:
		setVolume(volume() + 1);
		break;

	case kButtonVolumeDown:
		setVolume(volume() - 1);
		break;

	case kButtonListUp:
		_listTop -= MIN(_listTop, rows);
		break;

	case kButtonListDown:
		if (_listTop + rows < count)
			_listTop += rows;
		break;

	default:
		break;
	}
}

void TimEngine::moveSlider(Button slider) {
	if (!_freeform) {
		if (slider == kButtonGravity) {
			tell("CAN'T CHANGE GRAVITY",
				 "You are only allowed to change the gravitational force in freeform mode.");
		} else {
			tell("CAN'T CHANGE AIR PRESSURE",
				 "You are only allowed to change the air pressure in freeform mode.");
		}

		return;
	}

	const int most = slider == kButtonGravity ? kMostGravity : kMostAir;
	const int value = CLIP((_mouse.x - kSliderX - kSliderGrip) * most / kSliderLength, 0, most);

	if (slider == kButtonGravity)
		_level->setGravity(value);
	else
		_level->setAirPressure(value);
}

int TimEngine::volume() const {
	const int loudest = MAX(ConfMan.getInt("music_volume"), ConfMan.getInt("sfx_volume"));

	return CLIP((loudest * kMostVolume + 128) / 256, 0, kMostVolume);
}

void TimEngine::setVolume(int volume) {
	const int level = MIN(CLIP(volume, 0, kMostVolume) * 256 / kMostVolume, 255);

	ConfMan.setInt("music_volume", level);
	ConfMan.setInt("sfx_volume", level);
	syncSoundSettings();
}

void TimEngine::handlePanelClick() {
	// Anywhere else is as good as saying that is all.
	finishGoal();

	// Where what is typed goes is where to ask for a keyboard.
	const int typedTop = _view == kViewSelect ? 310 : 262;

	if ((_view == kViewSelect || _view == kViewFiles) && Common::Rect(140, typedTop, 264, typedTop + 30).contains(_mouse))
		_touch.showKeyboard(true);

	if (_view == kViewAdjust) {
		handleAdjustClick();
	} else if (_view == kViewSelect) {
		const int row = (_mouse.y - 76) / 10;
		const uint index = _listTop + row;

		if (!Common::Rect(48, 76, 448, 76 + kPuzzleRows * 10).contains(_mouse) || index >= _levelNames.size())
			return;

		if (index > _unlocked)
			tell("NEED PASSWORD", "You need to enter the correct password in order to try this puzzle.");
		else
			_listPick = index;
	} else if (_view == kViewFiles) {
		const uint index = _listTop + (_mouse.y - 124) / 10;

		if (Common::Rect(64, 124, 176, 124 + kFileRows * 10).contains(_mouse) && index < _machines.size())
			_typed = _machines[index];
	}
}

void TimEngine::typeKey(const Common::KeyState &key, Common::String &typed, uint most) {
	if (key.keycode == Common::KEYCODE_BACKSPACE) {
		if (!typed.empty())
			typed.deleteLastChar();
	} else if (key.ascii >= 32 && key.ascii < 127 && typed.size() < most) {
		typed += (char)toupper(key.ascii);
	}
}

/** The most there is room for of what a machine is to do. */
static const uint kLongestGoal = 392;

static void typeGoal(const Common::KeyState &key, Common::String &goal) {
	if (key.keycode == Common::KEYCODE_BACKSPACE) {
		if (!goal.empty())
			goal.deleteLastChar();
	} else if (key.ascii >= 32 && key.ascii < 127 && goal.size() < kLongestGoal) {
		goal += (char)key.ascii;
	}
}

void TimEngine::handleKey(const Common::KeyState &key) {
	const bool enter = key.keycode == Common::KEYCODE_RETURN || key.keycode == Common::KEYCODE_KP_ENTER;
	const bool escape = key.keycode == Common::KEYCODE_ESCAPE;

	if (_dialog.kind == kDialogCompleted) {
		answer(true);
		return;
	}

	if (_dialog.kind == kDialogMessage) {
		if (enter || escape || toupper(key.ascii) == _dialog.first[0])
			answer(true);
		return;
	}

	if (_dialog.kind == kDialogQuestion) {
		const char letter = (char)toupper(key.ascii);

		if (letter == _dialog.first[0] || letter == _dialog.second[0])
			answer(letter == _dialog.first[0]);
		else if (escape && _dialog.about != kAskReplay)
			answer(false);
		return;
	}

	switch (_view) {
	case kViewPanel:
		if (_typingGoal) {
			if (enter || escape) {
				finishGoal();
			} else {
				Common::String goal = _level->goal();

				typeGoal(key, goal);
				_level->setGoal(goal);
			}
		} else if (enter || escape || key.keycode == Common::KEYCODE_SPACE) {
			setView(kViewBoard);
		} else if (_freeform && key.ascii) {
			// The tunes go by these, in the order the game has them.
			const char *const tunes = _evenMore ? "123456789abcdefghijkl" : "123456789abcdefg";
			const char *const tune = strchr(tunes, tolower(key.ascii));

			if (tune) {
				_level->setMusic(1001 + (tune - tunes));
				playLevelMusic();
			}
		}
		break;

	case kViewAdjust:
		if (escape)
			setView(kViewPanel);
		else if (enter)
			setView(kViewBoard);
		break;

	case kViewSelect:
		if (escape)
			setView(kViewPanel);
		else if (enter)
			pressButton(kButtonPlay);
		else
			typeKey(key, _typed, kMostPassword);
		break;

	case kViewFiles:
		if (escape)
			setView(kViewPanel);
		else if (enter)
			acceptFile();
		else
			typeKey(key, _typed, kMostFileName);
		break;

	default:
		break;
	}
}

// --- round the board --------------------------------------------------------

void TimEngine::turnBinPage(bool forward) {
	Common::Array<BinEntry> kinds;

	_bench->listBin(kinds);

	if (kinds.empty())
		_binTop = 0;
	else if (forward)
		_binTop = _binTop + kBinRows < kinds.size() ? _binTop + kBinRows : 0;
	else if (_binTop)
		_binTop -= MIN(_binTop, kBinRows);
	else
		_binTop = (kinds.size() - 1) / kBinRows * kBinRows;
}

int TimEngine::slotAtBinPosition(int y) const {
	if (y < kBinTop || y >= kBinTop + (int)kBinRows * kBinRowHeight)
		return -1;

	Common::Array<BinEntry> kinds;
	const uint row = _binTop + MIN<uint>(y >= kBinTop + 45 ? (y - kBinTop - 45) / kBinRowHeight + 1 : 0, kBinRows - 1);

	_bench->listBin(kinds);

	return row < kinds.size() ? (int)kinds[row].type : -1;
}

void TimEngine::drawRunPicture() {
	// The artwork has someone running past as well, but the game never gets
	// beyond the first of those pictures.
	const Common::Rect box(kBinX, 10, kBinX + kBinWidth, 60);
	Graphics::Surface area = _screen.getSubArea(box);
	const auto put = [&](uint frame, int x, int y) {
		if (const Graphics::Surface *picture = _menuArt->frame(frame))
			_renderer->blit(area, *picture, x, y);
	};

	_screen.fillRect(box, kColorBin);
	put(0, 0, 0);

	// The later release has it all in one picture.
	if (_evenMore)
		return;

	put(1, -kBinWidth, 16);
	put(2, -kBinWidth, 22);
	put(3, 24, 9);
	put(7, 10, 32);
}

void TimEngine::drawPartsBin() {
	const auto put = [&](uint frame, int x, int y) {
		if (const Graphics::Surface *picture = _boardArt->frame(frame))
			_renderer->blit(_screen, *picture, x, y);
	};

	_screen.fillRect(Common::Rect(kColumnX, 0, kScreenWidth, kScoreTop), kColorBin);
	drawRunPicture();

	for (int y = 0; y < kScoreTop; y += 8) {
		put(5, kColumnX, y);
		put(8, kScreenWidth - 8, y);
	}

	_screen.hLine(kColumnX, 0, kScreenWidth - 1, kColorBlack);
	put(10, kColumnX, 0);
	put(10, kColumnX, 59);
	put(11, kBinX - 1, 66);
	put(10, kColumnX, 89);
	put(9, kBinX, 360);
	put(3, kColumnX - 8, 352); // the last corner of the board goes over this

	if (isDown(kButtonBinBack))
		put(40, 584, 69);

	if (isDown(kButtonBinForward))
		put(41, 605, 69);

	Common::Array<BinEntry> kinds;

	_bench->listBin(kinds);

	// Using the last of something shortens the list.
	if (_binTop >= kinds.size())
		_binTop = kinds.empty() ? 0 : (kinds.size() - 1) / kBinRows * kBinRows;

	for (uint row = 0; row < kBinRows && _binTop + row < kinds.size(); row++) {
		const BinEntry &entry = kinds[_binTop + row];
		const int top = kBinTop + row * kBinRowHeight;
		const Graphics::Surface *const image = _icons->frame(_bench->bin()[entry.type].part.type);
		const Common::String count = Common::String::format("%u", MAX<uint>(entry.count, 1));
		const int x = kBinX + (kBinWidth - _font->getStringWidth(count)) / 2;
		int y = top + kBinIconHeight + 1;

		if (image) {
			const int over = (kBinIconHeight - image->h) / 2;

			_renderer->blit(_screen, *image, kBinX + (kBinWidth - image->w) / 2, top + over);
			y = top + over + image->h + 1;
		}

		y = MIN(y, kLowestCount);

		if (_windows) {
			_panels->text(count, x, y - 1, _panels->ink());
			continue;
		}

		_panels->text(count, x - 2, y + 1, kColorBlack);
		_panels->text(count, x - 1, y, kColorYellow);
	}
}

void TimEngine::drawHeldIcon() {
	static const int kRoom = 2;

	const Graphics::Surface *const icon = _icons->frame(_bench->parts()[_hands->held()].type);

	if (icon && _touch && _hands->isOutside()) {
		// There is no pointer to say what was taken out of the bin, so it is
		// marked there until a finger says where it goes.
		Common::Rect box(icon->w, icon->h);
		Common::Array<BinEntry> kinds;
		int x = _mouse.x;
		int y = _mouse.y;

		if (_hands->isWaiting())
			_bench->listBin(kinds);

		// The last one is not there any more, so it stays where it was pressed.
		for (uint row = 0; row < kBinRows && _binTop + row < kinds.size(); row++) {
			if ((int)kinds[_binTop + row].type == _takenSlot) {
				x = kBinX + kBinWidth / 2;
				y = kBinTop + row * kBinRowHeight + kBinIconHeight / 2;
			}
		}

		box.translate(x - icon->w / 2, y - icon->h / 2);

		const Common::Point at(box.left, box.top);

		box.grow(kRoom);
		box.clip(Common::Rect(_screen.w, _screen.h));

		if (_hands->isWaiting() && !box.isEmpty()) {
			_screen.fillRect(box, kColorYellow);
			_screen.frameRect(box, kColorBlack);
		}

		_renderer->blit(_screen, *icon, at.x, at.y);
	} else if (icon)
		_renderer->blit(_screen, *icon, _mouse.x + kHeldLinkOffset, _mouse.y + kHeldLinkOffset);
}

void TimEngine::drawNumber(uint value, int turn, int digits, int x) {
	Graphics::Surface area = _screen.getSubArea(Common::Rect(0, kScoreTop + kWheelTop, kScreenWidth,
															 kScoreTop + kWheelBottom));
	bool turning = true;

	for (int i = 0; i < digits; i++) {
		const uint digit = value % 10;
		const Graphics::Surface *const wheel = _scoreDigits->frame(digit < 5 ? 0 : 1);
		const int y = 6 - kDigitHeight * (int)(digit % 5) + (turning ? MAX(turn, 0) : 0);

		if (wheel)
			_renderer->blit(area, *wheel, x - i * kWheelPitch, y - kWheelTop);

		// One that goes past nought takes the one before it along.
		turning = turning && !digit;
		value /= 10;
	}
}

void TimEngine::drawPanelButton(Graphics::Surface &dest) {
	const Common::Rect box(kPanelButton, kPanelButton);

	dest.fillRect(box, kColorBin);
	dest.frameRect(box, kColorBrown);
	dest.frameRect(Common::Rect(1, 1, kPanelButton - 1, kPanelButton - 1), kColorYellow);
	dest.frameRect(Common::Rect(2, 2, kPanelButton - 2, kPanelButton - 2), kColorYellow);

	if (const Graphics::Surface *picture = _controlPanel->frame(kControlFreeform))
		_renderer->blit(dest, *picture, (kPanelButton - picture->w) / 2, (kPanelButton - picture->h) / 2);
}

Common::Rect TimEngine::panelButton() const {
	if (_tall.isTall())
		return Common::Rect(kScreenWidth, 0, kScreenWidth + kPanelButton, kPanelButton);

	if (!_touch)
		return Common::Rect();

	return Common::Rect(kScreenWidth - kPanelButton, kScreenHeight - kPanelButton - 4, kScreenWidth, kScreenHeight - 4);
}

void TimEngine::drawScores() {
	static const int panelX[] = {3, 263, 443};
	static const int numberX[] = {208, 388, 568};

	// With a finger they move over, to make room for the button of the panel.
	static const int kMoved[] = {8, 14, 21};
	const bool moved = _touch && !_tall.isTall();
	int x[ARRAYSIZE(numberX)];

	_screen.fillRect(Common::Rect(0, kScoreTop, kScreenWidth, kScreenHeight), kColorBlack);

	for (uint i = 0; i < ARRAYSIZE(panelX); i++) {
		if (const Graphics::Surface *art = _scorePanels->frame(i))
			_renderer->blit(_screen, *art, panelX[i] - (moved ? kMoved[i] : 0), kScoreTop);

		x[i] = numberX[i] - (moved ? kMoved[i] : 0);
	}

	if (moved) {
		// What hangs from the corners of the frame stays below them.
		static const int kKnobHeight = 24;
		static const int kLeftKnob = 13;
		static const int kRightKnob = 625;
		static const int kRightEnd = 604;
		const int last = ARRAYSIZE(panelX) - 1;
		Graphics::Surface left = _screen.getSubArea(Common::Rect(0, kScoreTop, kLeftKnob, kScoreTop + kKnobHeight));
		Graphics::Surface right = _screen.getSubArea(Common::Rect(kRightKnob, kScoreTop, kScreenWidth, kScoreTop + kKnobHeight));

		_screen.fillRect(Common::Rect(0, kScoreTop, kLeftKnob, kScoreTop + kKnobHeight), kColorBlack);
		_screen.fillRect(Common::Rect(kRightEnd, kScoreTop, kScreenWidth, kScoreTop + kKnobHeight), kColorBlack);

		if (const Graphics::Surface *art = _scorePanels->frame(0))
			_renderer->blit(left, *art, panelX[0], 0);

		if (const Graphics::Surface *art = _scorePanels->frame(last))
			_renderer->blit(right, *art, panelX[last] - kRightKnob, 0);
	}

	drawNumber(_score, 0, 6, x[0]);
	drawNumber(_bonus[0].points, _bonus[0].turn, 4, x[1]);
	drawNumber(_bonus[1].points, _bonus[1].turn, 4, x[2]);

	if (moved) {
		Graphics::Surface button = _screen.getSubArea(panelButton());

		drawPanelButton(button);
	}
}

void TimEngine::layOutTall() {
	if (!_tall.isTall()) {
		// All of it is there, but the board may be looked at from nearer.
		if (_view == kViewBoard && _dialog.kind == kDialogNone)
			_tall.showBoard(Common::Rect(kColumnX, kScoreTop));

		return;
	}

	if (_view != kViewIntro)
		_tall.setBackdrop(_panels->wood());

	if (_dialog.kind != kDialogNone) {
		_tall.showArea(Common::Rect(160, 104, 408, 260));
	} else if (_view == kViewPanel) {
		// One half of it below the other, so that they are not that small.
		static const int kGap = 8;
		const Common::Rect right(263, 63, 537, 341);
		const Common::Rect left(36, 60, 262, 341);
		const int width = TallScreen::kWidth - 2 * kGap;
		const Common::String title = _freeform ? Common::String(kFreeformTitle)
			: Common::String::format("PUZZLE %u: %s", puzzle(), _level->title().c_str());
		Common::Array<Common::String> lines;

		_font->wordWrapText(title, width - 2 * kGap, lines);

		const int height = lines.size() * _font->getFontHeight() + kGap;

		if (_tallTitle.w != width || _tallTitle.h != height) {
			_tallTitle.free();
			_tallTitle.create(width, height, _screen.format);
		}

		_tallTitle.fillRect(Common::Rect(width, height), kColorYellow);

		for (uint i = 0; i < lines.size(); i++)
			_font->drawString(&_tallTitle, lines[i], 0, kGap / 2 + i * _font->getFontHeight(), width, kColorInk, Graphics::kTextAlignCenter);

		_tall.showPieces();
		_tall.add(_tallTitle, Common::Rect(60, 39, 60 + width, 39 + height), kGap, 0);
		_tall.add(right, (TallScreen::kWidth - right.width()) / 2, _tall.below() + kGap);
		_tall.add(left, (TallScreen::kWidth - left.width()) / 2, _tall.below() + kGap);
	} else if (_view == kViewSelect) {
		_tall.showArea(Common::Rect(20, 24, 552, 360));
	} else if (_view == kViewAdjust) {
		_tall.showArea(Common::Rect(26, 0, kScreenWidth, kScoreTop));
	} else if (_view == kViewFiles) {
		_tall.showArea(Common::Rect(33, 41, 280, 344));
	} else if (_view == kViewBoard) {
		// The bin goes below the board, on its side, and the points are not shown.
		static const int kPitch = 64;
		static const int kGap = 8;

		_tall.showBoard(Common::Rect(kColumnX, kScoreTop));

		int y = _tall.below();

		_tall.addTray(Common::Rect(2, y - 4, TallScreen::kWidth - 2, y + kBinRowHeight + 4), kColorBin, kColorYellow, kColorBrown);

		for (uint row = 0; row < kBinRows; row++) {
			const int top = kBinTop + row * kBinRowHeight;

			_tall.add(Common::Rect(kBinX, top, kBinX + kBinWidth, top + kBinRowHeight), row * kPitch + (kPitch - kBinWidth) / 2, y);
		}

		y += kBinRowHeight + kGap;
		_tall.add(Common::Rect(kColumnX, 59, kScreenWidth, 97), TallScreen::kCorner + 8, y + 14);

		// There is a button for the panel here too. It stands for a place that
		// is not on the wide screen.
		if (!_tallPanel.getPixels())
			_tallPanel.create(kPanelButton, kPanelButton, _screen.format);

		drawPanelButton(_tallPanel);

		_tall.add(_tallPanel, panelButton(), TallScreen::kWidth - 134, y + 13);
		_tall.add(Common::Rect(kColumnX, 0, kScreenWidth, 66), TallScreen::kWidth - (kScreenWidth - kColumnX) - kGap, y);
	}
}

// --- the screens ------------------------------------------------------------

void TimEngine::drawPreview() {
	Graphics::Surface area = _screen.getSubArea(Common::Rect(272, 72, 528, 232));

	area.fillRect(Common::Rect(area.w, area.h), _backgroundColor);
	_renderer->setShrunk(true);
	drawBoard(area, _bench->parts(), true);
	_renderer->setShrunk(false);
}

void TimEngine::drawPanel() {
	const auto button = [&](uint frame, Button which, int x, int y) {
		_panels->control(frame + (isDown(which) ? 1 : 0), x, y);
	};

	_panels->window(32, 32, 544, 344, true);
	drawPreview();
	_panels->boxEdge(272, 72, 256, 160);

	_panels->plate(_freeform ? Common::String(kFreeformTitle)
				   : Common::String::format("PUZZLE %u: %s", puzzle(), _level->title().c_str()), 60, 39, 444);
	_panels->paper(272, 255, 256, 76);

	Common::String goal = _level->goal();

	if (_freeform && !_evenMore)
		goal = "You can create any type of machine that you wish to in freeform mode.";
	else if (_typingGoal)
		goal += _frame / kBlinkEvery % 2 ? "_" : " ";
	else if (_freeform && goal.empty())
		goal = "(Click here to enter description)";

	_panels->textBlock(goal, 276, 260, 248, 68, !_windows);

	_panels->paper(44, 66, 208, 265);
	button(kControlPlay, kButtonPlay, 58, 91);
	button(kControlRestart, kButtonRestart, 188, 92);
	button(kControlQuit, kButtonQuit, 216, 96);
	button(kControlSelect, kButtonSelect, 109, 133);

	if (_freeform) {
		button(kControlLoad, kButtonLoad, 150, 140);
		button(kControlDisk, kButtonLoad, 166, 139);
		button(kControlSave, kButtonSave, 200, 140);
		button(kControlDisk, kButtonSave, 216, 139);
	} else {
		button(kControlFreeform, kButtonFreeform, 57, 134);
	}

	static const int waveX[] = {133, 136, 142, 148, 155, 163};

	button(kControlUp, kButtonVolumeUp, 88, 93);
	button(kControlDown, kButtonVolumeDown, 88, 111);
	_panels->control(kControlSpeaker, 110, 96);

	for (int i = 0; i < volume(); i++)
		_panels->control(kControlSpeaker + 1 + i, waveX[i], 105 - 2 * i);

	_panels->control(kControlGravity, 65, 200);
	_panels->control(kControlRail, kSliderX, 229);
	_panels->control(kControlHandle, _level->gravity() * kSliderLength / kMostGravity + kSliderX, 224);
	_panels->control(kControlAir, 65, 276);
	_panels->control(kControlRail, kSliderX, 305);
	_panels->control(kControlHandle, _level->airPressure() * kSliderLength / kMostAir + kSliderX, 300);

	_panels->control(kControlTitle, 83, 66);
	_panels->control(kControlGravityTitle, 100, 178);
	_panels->control(kControlAirTitle, 91, 254);
}

void TimEngine::drawSelect() {
	_panels->window(32, 32, 544, 344, true);
	_panels->plate("SELECT PUZZLE", 168, 39, 192);
	_panels->plate("PASSWORD", 32, 316, 96);
	_panels->keyPlate(460, 66, 32, 32);
	_panels->control(kControlUp + (isDown(kButtonListUp) ? 1 : 0), 468, 70);
	_panels->keyPlate(460, 264, 32, 32);
	_panels->control(kControlDown + (isDown(kButtonListDown) ? 1 : 0), 468, 272);
	_panels->keyPlate(496, 300, 40, 40);
	_panels->control(kControlPlay + (isDown(kButtonPlay) ? 1 : 0), 512, 302);
	_panels->box(48, 72, 400, 216, kColorBlack);
	_panels->box(144, 316, 304, 16, kColorBlack);

	for (uint row = 0; row < kPuzzleRows && _listTop + row < _titles.size(); row++) {
		const uint index = _listTop + row;

		_panels->text(_titles[index], 52, 76 + 10 * row,
					  index == _listPick ? kColorWhite : index <= _unlocked ? kColorGreen : kColorRed);
	}

	_panels->text(_typed + (_frame / kBlinkEvery % 2 ? "_" : ""), 148, 320, kColorWhite);
}

void TimEngine::clearBin() {
	_bench->clearBin();
	_binTop = 0;
}

void TimEngine::handleAdjustClick() {
	// Out of the bin, or into it.
	if (_mouse.x >= kPlayfieldWidth) {
		const int slot = slotAtBinPosition(_mouse.y);

		if (slot >= 0) {
			_bench->setOwnBin(true);
			_bench->setCount(slot, _bench->bin()[slot].count - 1);
		}

		return;
	}

	if (!Common::Rect(kAdjustLeft, kAdjustTop, kAdjustLeft + kAdjustColumns * kAdjustWidth,
					  kAdjustTop + kAdjustRows * kAdjustHeight).contains(_mouse))
		return;

	const uint wanted = _adjustTop + (_mouse.y - kAdjustTop) / kAdjustHeight * kAdjustColumns
		+ (_mouse.x - kAdjustLeft) / kAdjustWidth;

	for (uint i = 0; wanted < ARRAYSIZE(kAdjustParts) && i < _kinds.size(); i++) {
		if (_kinds[i].type == kAdjustParts[wanted]) {
			const uint slot = _bench->slotFor(_kinds[i]);

			_bench->setOwnBin(true);
			_bench->setCount(slot, _bench->bin()[slot].count + 1);
			return;
		}
	}
}

void TimEngine::drawAdjust() {
	_panels->window(32, 32, 544, 344, true);
	_panels->plate("ADJUST PARTS BIN", 100, 39, 364);
	_panels->paper(56, 64, 460, 200);
	_panels->paper(384, 284, 128, 48);
	_panels->control(kControlPlay + (isDown(kButtonPlay) ? 1 : 0), 400, 292);
	_panels->control(kControlDown + (isDown(kButtonMore) ? 1 : 0), 436, 304);
	_panels->control(kControlRestart + (isDown(kButtonClear) ? 1 : 0), 476, 292);

	for (uint i = 0; i < kAdjustCells && _adjustTop + i < ARRAYSIZE(kAdjustParts); i++) {
		if (const Graphics::Surface *image = _icons->frame(kAdjustParts[_adjustTop + i])) {
			_renderer->blit(_screen, *image,
							kAdjustLeft + i % kAdjustColumns * kAdjustWidth + (kAdjustWidth - image->w) / 2,
							kAdjustTop + i / kAdjustColumns * kAdjustHeight + (kAdjustPicture - image->h) / 2);
		}
	}
}

void TimEngine::drawFiles() {
	drawPanel();

	_panels->window(48, 49, 272, 329, true);
	_panels->plate(_saving ? "SAVE MACHINE" : "LOAD MACHINE", 80, 52, 160);
	_panels->box(64, 86, 184, 16, kColorBlack);
	_panels->text(_saving ? "YOUR MACHINES" : "ALL MACHINES", 68, 90, kColorWhite);
	_panels->box(64, 120, 112, 128, kColorBlack);
	_panels->keyPlate(188, 116, 32, 32);
	_panels->control(kControlUp + (isDown(kButtonListUp) ? 1 : 0), 196, 120);
	_panels->keyPlate(188, 224, 32, 32);
	_panels->control(kControlDown + (isDown(kButtonListDown) ? 1 : 0), 196, 232);
	_panels->plate("File Name:", 48, 268, 84);
	_panels->box(144, 268, 112, 16, kColorBlack);
	_panels->keyPlate(54, 297, 64, 32);
	_panels->button(_saving ? "SAVE" : "LOAD", 64, 304, isDown(kButtonAccept));
	_panels->keyPlate(182, 297, 80, 32);
	_panels->button("CANCEL", 192, 304, isDown(kButtonCancel));

	for (uint row = 0; row < kFileRows && _listTop + row < _machines.size(); row++)
		_panels->text(_machines[_listTop + row], 68, 124 + 10 * row, kColorWhite);

	_panels->text(_typed + (_frame / kBlinkEvery % 2 ? "_" : ""), 148, 272, kColorWhite);
}

void TimEngine::drawDialog() {
	if (_dialog.kind == kDialogNone)
		return;

	_panels->window(176, 112, 400, 248, true);

	if (_dialog.kind == kDialogCompleted) {
		_panels->plate(_dialog.title, 184, 128, 208);
		_panels->plate(_dialog.text, 184, 156, 208);

		if (!_dialog.first.empty()) {
			_panels->plate("New Password", 184, 196, 208);
			_panels->plate(_dialog.first, 184, 216, 208);
		}

		_panels->text("(click button to continue)", 211, 238, kColorBlack);
		_panels->text("(click button to continue)", 212, 237, kColorWhite);
		return;
	}

	_panels->plate(_dialog.title, 184, 116, 208);
	_panels->paper(184, 144, 208, 90);
	_panels->textBlock(_dialog.text, 188, 148, 200, 48);

	const Common::Rect first = buttonRect(kButtonFirst);

	_panels->button(_dialog.first, first.left, first.top, isDown(kButtonFirst));

	if (_dialog.kind == kDialogQuestion) {
		const Common::Rect second = buttonRect(kButtonSecond);

		_panels->button(_dialog.second, second.left, second.top, isDown(kButtonSecond));
	}
}

void TimEngine::step() {
	_frame++;

	if (_view == kViewIntro) {
		stepIntro();
		return;
	}

	if (_heldButton == kButtonNone)
		_heldSteps = 0;
	else if (++_heldSteps > kRepeatAfter && _heldSteps % kPageEvery == 0)
		repeatButton();

	// The second bonus stays what it is, however long the machine takes.
	if (_dialog.kind == kDialogNone && _view == kViewBoard && _mode == kModeBuild)
		_bonus[0].step();

}

} // End of namespace Tim
