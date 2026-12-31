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

#include "common/tokenizer.h"

#include "tim/anm.h"
#include "tim/board.h"
#include "tim/font.h"
#include "tim/gfx.h"

/*
 * What there is to set up in The Incredible Machine 2: parts, goals, hints,
 * and a match between two.
 */

namespace Tim {

/** Lines of the messages. */
enum {
	kTextOk = 107,
	kTextAdvanced = 82,
	kTextNormal,
	kTextRunForDelay = 87,
	kTextNoGoalsYet,
	kTextNoMoreGoals,
	kTextNoGoalHere,
	kTextDragBox = 138,
	kTextNewHint = 259,
	kTextShowHints = 264
};

// Locking the parts, and loading and saving

class ChoiceDialog : public LaterDialog {
public:
	ChoiceDialog(LaterEngine &engine, const char *name, uint16 cancel) : LaterDialog(engine, name), _cancel(cancel) {
		_no = cancel;
	}

	/** Have the button for the hints next to those for the locks, if it is on another window. */
	void addHints() {
		static const uint16 kWindow = 0x7918;
		static const uint16 kFrame = 0x791b;
		static const int kWider = 103;

		if (!_ui.loaded() || _ui.item(kShowHints) || _toolkit.isLatest())
			return;

		const Common::Rect lock = _ui.item(kUnlockAll)->box;
		const Common::Rect frame = _ui.item(0x791a)->box;

		_ui.add(kFrame, InterfaceItem::kPicture, Common::Rect(frame.left + kWider, frame.top, frame.right + kWider, frame.bottom), false, 12, false);
		_ui.add(kShowHints, InterfaceItem::kPictureButton, Common::Rect(lock.left + kWider, lock.top, lock.right + kWider, lock.bottom), true, 1, false);
		_ui.item(kShowHints)->artX = -60;
		_ui.item(kShowHints)->artY = -24;
		_ui.item(kWindow)->box.right += kWider;
		_ui.item(_cancel)->box.translate(kWider / 2, 0);
	}

protected:
	void press(uint16 id) override { finish(id == _cancel ? 0 : id); }

private:
	uint16 _cancel;
};

LockChoice showLock(LaterEngine &engine) {
	ChoiceDialog dialog(engine, "HTLOCK", 0x791f);

	dialog.addHints();

	const uint16 id = dialog.run();

	return id ? (LockChoice)id : kLockNothing;
}

uint showDisk(LaterEngine &engine) {
	return ChoiceDialog(engine, "LOADSAVE", 0x36b8).run();
}

// Hints

class HintDialog : public LaterDialog {
public:
	enum {
		kDone = 0x5271,
		kProfessor,
		kText,
		kHide,
		kDelete,
		kUndo,
		kNew = 0x5278,
		kView,
		kHelp
	};

	/** To read one, to write one, or if there is none at hand, to say what to do. */
	HintDialog(LaterEngine &engine, const Common::String &text, bool building, bool writing, bool any, bool shown = false) :
		LaterDialog(engine, !engine.toolkit().isLatest() || !building ? "HINT" : writing ? "HINTMAKE" : "HINTPROMPT"), _before(text) {
		static const uint kLongest = 255;

		if (_toolkit.isLatest()) {
			static const uint kSection = 4, kHideThem = 15, kShowThem = 16;

			_ui.show(kHide, shown);
			_ui.show(kView, writing || !shown);
			_ui.setText(kText, text);

			if (writing) {
				static const uint kMakeTitle = 17, kChangeTitle = 18, kEnterIt = 19;

				if (InterfaceItem *const title = _ui.named("TITLE"))
					title->setText(_toolkit.message(kSection, text.empty() ? kMakeTitle : kChangeTitle));

				_ui.showNamed("DELETE", !text.empty());

				// It says what goes there until there is something.
				_isEmpty = text.empty();

				if (_isEmpty)
					_ui.setText(kText, _toolkit.message(kSection, kEnterIt));
			}

			InterfaceItem *const item = _ui.item(kText);
			const InterfaceItem *const bar = _ui.named("SCROLLBAR");

			// All of the box is for the text if it fits.
			if (item && bar && !writing) {
				Common::StringArray lines;

				_toolkit.breakText(text, item->box.width(), item->font, lines);

				if ((int)lines.size() * _toolkit.font(item->font).getFontHeight() > item->box.height())
					item->box.right = MIN<int>(item->box.right, bar->box.left - 4);
				else
					_ui.showNamed("SCROLLBAR", false);
			}

			if (InterfaceItem *const choice = _ui.named("CHOICE"))
				choice->setText(_toolkit.message(kSection, shown ? kHideThem : kShowThem));

			if (building && !writing && engine.isFirst(kFirstHints))
				speak("HELP4001.WAV", kFirstWait);

			_yes = !building ? kDone : writing ? kView : kNew;
			_no = writing ? kUndo : kDone;

			if (writing)
				edit(kText, kLongest);

			return;
		}

		_ui.show(kNew, building);
		_ui.show(kHide, building);
		_ui.show(kView, building && any);
		_ui.show(kDone, !building);
		_ui.setText(kText, text);
		_yes = building ? (any ? kView : kNew) : kDone;
		_overGoal = !building;
		_no = building ? kHide : kDone;

		if (writing)
			edit(kText, kLongest);
	}

	Common::String text() { return _ui.item(kText) && !_isEmpty ? _ui.item(kText)->text : ""; }

	void read(const Common::String &voice) {
		// Nobody has said those that players make.
		if (_toolkit.isLatest())
			speak(voice.empty() ? "HELP4004.WAV" : voice);
	}

protected:
	void press(uint16 id) override {
		if (id == kHelp) {
			help(21100);
			return;
		}

		// One without a text is not kept.
		if (id == kDelete)
			_ui.setText(kText, "");
		else if (id == kUndo)
			_ui.setText(kText, _before);

		finish(id);
	}

	bool key(const Common::KeyState &key) override {
		if (_isEmpty && key.ascii)
			_ui.setText(kText, "");

		_isEmpty = _isEmpty && !key.ascii;

		return false;
	}

	void tick() override {
		static const uint kLength = 40;

		if (InterfaceItem *const item = _ui.item(kProfessor))
			item->picture = _ticks % kLength;
	}

private:
	const Common::String _before;
	bool _isEmpty = false;
};

void showHint(LaterEngine &engine, const Common::String &text, const Common::String &voice) {
	HintDialog dialog(engine, text, false, false, false);

	dialog.read(voice);
	dialog.run();
}

HintChoice writeHint(LaterEngine &engine, Common::String *text, bool any, bool visible) {
	Common::String shown = engine.toolkit().message(kTextNewHint);

	if (text)
		shown = *text;
	else if (any)
		shown += " " + engine.toolkit().message(kTextShowHints);

	HintDialog dialog(engine, shown, true, text != nullptr, any || text, visible);
	const uint16 id = dialog.run();

	if (text)
		*text = dialog.text();

	// Those of Contraptions can be left without a choice.
	if (id == HintDialog::kDone || id == HintDialog::kDelete || id == HintDialog::kUndo)
		return visible || text ? kHintShow : kHintHide;

	return id == HintDialog::kNew ? kHintNew : id == HintDialog::kView ? kHintShow : kHintHide;
}

// A match

class MatchDialog : public LaterDialog {
public:
	MatchDialog(LaterEngine &engine, MatchRules &rules) : LaterDialog(engine, "HEDTOHED"), _rules(rules) {
		static const uint kLongest = 10;

		_yes = kOk;
		_no = kCancel;

		for (uint i = 0; i < 2; i++)
			_ui.setText(kFirstName + i, rules.names[i]);

		edit(kFirstName, kLongest);
		update();
	}

	bool take() {
		if (run() != kOk)
			return false;

		for (uint i = 0; i < 2; i++)
			_rules.names[i] = _ui.item(kFirstName + i)->text;

		return true;
	}

protected:
	enum {
		kGames = 0x4e21,
		kFirstTens,
		kFirstOnes,
		kSecondTens,
		kSecondOnes,
		kFirstName,
		kSecondName,
		kOk = 0x4e29,
		kCancel,
		kGamesDown,
		kGamesUp,
		kSecondDown,
		kSecondUp,
		kFirstDown,
		kFirstUp
	};

	void press(uint16 id) override {
		static const int kSecond = 60;
		static const int kStep = 5;
		static const int kMostSeconds = 95;
		static const int kLeastSeconds = 10;
		static const uint kMostGames = 9;

		const auto change = [&](int player, int by) {
			int &time = _rules.times[player];

			time = CLIP(time + by * kStep * kSecond, kLeastSeconds * kSecond, kMostSeconds * kSecond);
		};

		switch (id) {
		case kGamesUp:
			_rules.games = MIN(_rules.games + 2, kMostGames);
			break;
		case kGamesDown:
			_rules.games = _rules.games > 2 ? _rules.games - 2 : 1;
			break;
		case kFirstUp:
			change(0, 1);
			break;
		case kFirstDown:
			change(0, -1);
			break;
		case kSecondUp:
			change(1, 1);
			break;
		case kSecondDown:
			change(1, -1);
			break;
		default:
			finish(id);
			return;
		}

		update();
	}

	void click(int x, int y) override {
		static const uint kLongest = 10;

		for (uint16 id = kFirstName; id <= kSecondName; id++) {
			if (_ui.item(id) && _ui.item(id)->box.contains(x, y))
				edit(id, kLongest);
		}
	}

	bool key(const Common::KeyState &key) override {
		if (key.keycode == Common::KEYCODE_TAB) {
			_field = _field == kFirstName ? kSecondName : kFirstName;
			return true;
		}

		// That is all of a name.
		if (key.keycode == Common::KEYCODE_RETURN && _field) {
			_field = 0;
			return true;
		}

		return false;
	}

private:
	void update() {
		static const int kSecond = 60;

		const auto digit = [&](uint16 id, int value) {
			if (InterfaceItem *const item = _ui.item(id))
				item->picture = value % 10;
		};

		digit(kGames, _rules.games);
		digit(kFirstTens, _rules.times[0] / kSecond / 10);
		digit(kFirstOnes, _rules.times[0] / kSecond);
		digit(kSecondTens, _rules.times[1] / kSecond / 10);
		digit(kSecondOnes, _rules.times[1] / kSecond);
	}

	MatchRules &_rules;
};

/** Contraptions asks for each of the players, and for how many games there are, one after another. */
class LatestMatchDialog : public LaterDialog {
public:
	/** For one of the players, or for what comes after both. */
	LatestMatchDialog(LaterEngine &engine, MatchRules &rules, uint step) : LaterDialog(engine, step < 2 ? "HEDTOHED" : "GAMES"),
		_rules(rules), _step(step) {
		static const uint kLongest = 10;
		static const uint kSection = 3, kWhatName = 14;

		_yes = kNext;
		_no = kBack;

		if (step < 2) {
			if (InterfaceItem *const title = _ui.named("TITLE"))
				title->setText(_toolkit.message(kSection, kWhatName + step));

			_ui.setText(kName, rules.names[step]);
			edit(kName, kLongest);
		}

		update();
	}

	bool take() {
		const bool good = run() == kNext;

		if (_step < 2 && _ui.item(kName))
			_rules.names[_step] = _ui.item(kName)->text;

		return good;
	}

protected:
	enum {
		kNumber = 0x4e22,
		kName = 0x4e26,
		kNext = 0x4e29,
		kBack,
		kLess = 0x4e2f,
		kMore
	};

	void press(uint16 id) override {
		static const int kSecond = 60;
		static const int kStep = 5;
		static const int kMostSeconds = 95;
		static const int kLeastSeconds = 10;
		static const int kMostGames = 9;

		if (id == kNext || id == kBack) {
			finish(id);
			return;
		}

		const int by = id == kMore ? 1 : -1;

		if (_step < 2)
			_rules.times[_step] = CLIP(_rules.times[_step] + by * kStep * kSecond, kLeastSeconds * kSecond, kMostSeconds * kSecond);
		else
			_rules.games = CLIP<int>((int)_rules.games + 2 * by, 1, kMostGames);

		update();
	}

private:
	void update() {
		_ui.setText(kNumber, Common::String::format("%u", _step < 2 ? (uint)_rules.times[_step] / 60 : (uint)_rules.games));
	}

	MatchRules &_rules;
	const uint _step;
};

bool chooseMatch(LaterEngine &engine, MatchRules &rules) {
	if (engine.toolkit().isLatest()) {
		for (int step = 0; step < 3;) {
			step += LatestMatchDialog(engine, rules, (step + 2) % 3).take() ? 1 : -1;

			if (step < 0 || engine.isOver())
				return false;
		}

		return true;
	}

	return MatchDialog(engine, rules).take();
}

// Setting up a part

/** What the color of a block may be, and what the letter on a screen. */
static const byte kBlockColors[] = {
	0x1c, 0x41, 0x01, 0x90, 0x19, 0x09, 0x39, 0x83, 0x03, 0x37, 0xb3, 0xb7, 0x0b, 0xbf, 0x23,
	0xab, 0xa3, 0x72, 0x02, 0x2a, 0x0a, 0xaf, 0xa7, 0x28, 0x62, 0x6a, 0xae, 0xbe, 0xef, 0x0e,
	0x6e, 0x76, 0x06, 0x0c, 0x4c, 0x04, 0x0d, 0x40, 0x05, 0x08, 0x63, 0x07, 0x7f, 0x0f
};

static const byte kLetters[] = {
	'@', '!', '?', '$', '#', '*', '+', '&', '-', '=', '/', '"', '\'', ',', '.', ':', ' ',
	'0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
	'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
	'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z',
	0xa0, 0x85, 0x83, 0x8e, 0x84, 0x80, 0x87, 0x82, 0x8a, 0x88, 0xa1, 0x8d, 0x8c, 0xa5, 0xa4, 0xa7, 0xa2, 0x95,
	0x93, 0x99, 0x94, 0xe1, 0xa3, 0x97, 0x96, 0x9a, 0x81, 0xad, 0xa8
};

/** What each slider of a ball goes through. */
static const int16 kPulls[] = {0, 8, 12, 16, 24, 34, 46, 60, 78, 98, 128};
static const int16 kBounces[] = {0, 64, 96, 128, 144, 160, 192, 224, 256, 302, 396};
static const int16 kDensities[] = {1, 250, 750, 1100, 1200, 1500, 1800, 3000, 6000, 9000, 11000};
static const int16 kMasses[] = {1, 2, 6, 10, 21, 50, 121, 151, 201, 1801, 28000};

static const uint kSliderSteps = 10;

/** The sliders of a ball, with what each has to do with it. */
struct Slider {
	uint16 knob;
	uint16 track;
	uint16 less;
	uint16 more;
	uint field; ///< of what makes the ball its own
	const int16 *values;
};

static const Slider kSliders[] = {
	{0x5e00, 0x5df6, 0x5df8, 0x5df9, 4, kMasses},
	{0x5dfe, 0x5ded, 0x5def, 0x5df0, 1, kBounces},
	{0x5dff, 0x5de4, 0x5de6, 0x5de7, 0, kDensities},
	{0x5e0d, 0x5e0c, 0x5e0b, 0x5e0e, 2, kPulls}
};

class SettingsDialog : public LaterDialog {
public:
	SettingsDialog(LaterEngine &engine, LaterWorkbench &bench, uint part) :
		LaterDialog(engine, nameFor(engine, bench.parts()[part].type).c_str()), _bench(bench), _part(part),
		_choice(0), _dragged(-1), _changed(false) {
		const Common::StringArray &lines = _toolkit.lines("PROGPART.RES");
		const Part &one = bench.parts()[part];
		const Animation *const art = _toolkit.renderer().animationForPart(one.type);

		_ui.showNamed("OTHERS_TEXT", false);
		_yes = _no = kDone;
		_preview = _toolkit.isLatest() ? art : _toolkit.animation("PROGPART.ANM");

		for (uint i = 0; i < lines.size(); i++) {
			int type;
			int state;
			int preview;

			if (sscanf(lines[i].c_str(), "%d %d %d", &type, &state, &preview) != 3 || type != one.type || !art)
				continue;

			// They are the other way around there, and what is shown is the part.
			if (_toolkit.isLatest())
				SWAP(state, preview);

			Choice choice;

			choice.appearance = art->startOf(state);
			choice.preview = preview;

			if (choice.appearance == current())
				_choice = _choices.size();

			_choices.push_back(choice);
		}

		if (one.type == kPartColorBlock || one.type == kPartMessage) {
			const byte *const values = one.type == kPartColorBlock ? kBlockColors : kLetters;
			const uint count = one.type == kPartColorBlock ? ARRAYSIZE(kBlockColors) : ARRAYSIZE(kLetters);

			for (uint i = 0; i < count; i++) {
				if (values[i] == (byte)one.behavior)
					_choice = i;
			}
		}
	}

	bool take() {
		run();
		return _changed;
	}

protected:
	static Common::String nameFor(const LaterEngine &engine, uint16 type) {
		// Most of those of Contraptions look the same.
		if (engine.isLatest() && type != kPartProgrammable && type != kPartBucket)
			return "PROG";

		return Common::String::format("PROG%u", type);
	}

	enum {
		kPartProgrammable = 0x57,
		kPartBucket = 0x6c,

		kUp = 0x5dc2,
		kDown,
		kDone,
		kPreview = 0x5dc1,
		kBucketTrack = 0x5e02,
		kBucketLess,
		kBucketMore,
		kBucketKnob = 0x5e09,
		kHelp = 0x5e0f
	};

	/** A look that the part may have. */
	struct Choice {
		uint appearance;
		uint preview;
	};

	uint current() const {
		const Part &part = _bench.parts()[_part];

		// What is plugged into it shows as well.
		if (part.type == kPartLaserOutlet)
			return part.appearance % kLaserColors;

		return part.type == kPartProgrammable ? (uint16)part.ball[5] : part.appearance;
	}

	void choose(int choice) {
		Part &part = _bench.part(_part);

		_changed = true;

		if (part.type == kPartPhazer) {
			static const int kMostShots = 99;

			part.behavior = CLIP<int>(choice, 0, kMostShots);
			return;
		}

		if (part.type == kPartColorBlock || part.type == kPartMessage) {
			const uint count = part.type == kPartColorBlock ? ARRAYSIZE(kBlockColors) : ARRAYSIZE(kLetters);

			// The letters have a first and a last one.
			_choice = part.type == kPartMessage ? CLIP<int>(choice, 0, count - 1) : (choice + count) % count;
			part.behavior = part.type == kPartColorBlock ? kBlockColors[_choice] : kLetters[_choice];
			_bench.refresh();
			return;
		}

		if (_choices.empty())
			return;

		// The bucket only goes from empty to full.
		if (part.type == kPartBucket)
			_choice = CLIP<int>(choice, 0, _choices.size() - 1);
		else
			_choice = (choice + _choices.size()) % _choices.size();

		if (part.type == kPartProgrammable)
			part.ball[5] = _choices[_choice].appearance;

		part.appearance = _choices[_choice].appearance;
		_bench.refresh();
	}

	void press(uint16 id) override {
		const Part &part = _bench.parts()[_part];
		const int now = part.type == kPartPhazer ? (int)part.behavior : (int)_choice;

		switch (id) {
		case kUp:
			// A number goes up, but a list goes back.
			choose(part.type == kPartPhazer ? now + 1 : now - 1);
			return;
		case kDown:
			choose(part.type == kPartPhazer ? now - 1 : now + 1);
			return;
		case kBucketLess:
			choose(now + 1);
			return;
		case kBucketMore:
			choose(now - 1);
			return;
		case kHelp:
			showInfo(_engine, part.type);
			return;
		default:
			break;
		}

		for (uint i = 0; i < ARRAYSIZE(kSliders); i++) {
			if (id == kSliders[i].less || id == kSliders[i].more) {
				setSlider(i, (int)sliderAt(i) + (id == kSliders[i].more ? 1 : -1));
				return;
			}
		}

		finish(id);
	}

	uint sliderAt(uint slider) const {
		const int16 value = _bench.parts()[_part].ball[kSliders[slider].field];
		uint at = 0;

		while (at < kSliderSteps && kSliders[slider].values[at] < value)
			at++;

		return at;
	}

	void setSlider(uint slider, int to) {
		_changed = true;
		_bench.part(_part).ball[kSliders[slider].field] = kSliders[slider].values[CLIP<int>(to, 0, kSliderSteps)];
	}

	void click(int x, int y) override {
		for (uint i = 0; i < ARRAYSIZE(kSliders); i++) {
			const InterfaceItem *const track = _ui.item(kSliders[i].track);
			const InterfaceItem *const knob = _ui.item(kSliders[i].knob);

			if ((track && track->box.contains(x, y)) || (knob && knob->box.contains(x, y)))
				_dragged = i;
		}

		const InterfaceItem *const track = _ui.item(kBucketTrack);
		const InterfaceItem *const knob = _ui.item(kBucketKnob);

		if ((track && track->box.contains(x, y)) || (knob && knob->box.contains(x, y)))
			_dragged = kDragsBucket;
	}

	void tick() override {
		const Input &input = _engine.input();

		if (_dragged >= 0) {
			const bool bucket = _dragged == kDragsBucket;
			const InterfaceItem *const track = _ui.item(bucket ? (uint16)kBucketTrack : kSliders[_dragged].track);
			const InterfaceItem *const knob = _ui.item(bucket ? (uint16)kBucketKnob : kSliders[_dragged].knob);
			const int steps = bucket ? (int)_choices.size() - 1 : (int)kSliderSteps;
			const int room = track->box.width() - knob->box.width();
			const int at = (CLIP<int>(input.mouse.x - track->box.left - knob->box.width() / 2, 0, room) * steps + room / 2) / room;

			if (!bucket)
				setSlider(_dragged, at);
			else if (at != steps - (int)_choice)
				choose(steps - at);

			if (!input.down)
				_dragged = -1;
		}

		const auto place = [&](uint16 knobId, uint16 trackId, int at, int steps) {
			InterfaceItem *const knob = _ui.item(knobId);
			const InterfaceItem *const track = _ui.item(trackId);

			if (knob)
				knob->hidden = false;

			if (knob && track && steps > 0)
				knob->box.moveTo(track->box.left + at * (track->box.width() - knob->box.width()) / steps, knob->box.top);
		};

		if (_bench.parts()[_part].type == kPartProgrammable) {
			for (uint i = 0; i < ARRAYSIZE(kSliders); i++)
				place(kSliders[i].knob, kSliders[i].track, sliderAt(i), kSliderSteps);
		}

		place(kBucketKnob, kBucketTrack, (int)_choices.size() - 1 - (int)_choice, (int)_choices.size() - 1);
	}

	void draw(Graphics::Surface &dest) override {
		const InterfaceItem *const box = _ui.item(kPreview);
		const Part &part = _bench.parts()[_part];

		if (!box)
			return;

		if (!_choices.empty() && _preview) {
			const uint start = _preview->startOf(_choices[_choice].preview);
			uint length = 1;

			while (start + length < _preview->length() && !_preview->sequenceAt(start + length))
				length++;

			const AnimationFrame *const first = _preview->frame(_preview->frameFor(start));

			if (first) {
				Graphics::Surface area = dest.getSubArea(box->box);

				_toolkit.renderer().drawAnimation(area, *_preview, _preview->frameFor(start + _ticks / 2 % length),
												  (area.w - first->width) / 2 - first->x, (area.h - first->height) / 2 - first->y);
			}

			return;
		}

		TextStyle style;

		style.font = 1;

		// It is on something black there.
		if (const InterfaceItem *const text = _ui.named("OTHERS_TEXT")) {
			style.font = text->font;
			style.ink = 0xffffff;

			if (part.type != kPartColorBlock)
				dest.fillRect(box->box, dest.format.RGBToColor(0, 0, 0));
		}

		if (part.type == kPartPhazer)
			_toolkit.drawText(dest, Common::String::format("%u", part.behavior), box->box, style);
		else if (part.type == kPartMessage)
			_toolkit.drawText(dest, Common::String((char)part.behavior), box->box, style);
		else if (part.type == kPartColorBlock)
			drawBlock(_toolkit.renderer(), dest, box->box, part.behavior);
	}

private:
	static const int kDragsBucket = ARRAYSIZE(kSliders);

	/** Every other point is of the other color. */
	static void drawBlock(const Renderer &renderer, Graphics::Surface &dest, const Common::Rect &box, byte colors) {
		static const int kEdge = 6;

		for (int y = box.top + kEdge; y < box.bottom - kEdge; y++) {
			for (int x = box.left + kEdge; x < box.right - kEdge; x++)
				dest.setPixel(x, y, renderer.color(dest, (x + y) & 1 ? colors >> 4 : colors & 0xf));
		}
	}

	LaterWorkbench &_bench;
	uint _part;
	const Animation *_preview;
	Common::Array<Choice> _choices;
	uint _choice;
	int _dragged;
	bool _changed;
};

bool showSettings(LaterEngine &engine, LaterWorkbench &bench, uint part) {
	return SettingsDialog(engine, bench, part).take();
}

// What a machine is meant to do

/** Where a part has to get to when any place beyond a side will do. */
static const int16 kOffTop[] = {-500, -2000, 1640, 2000};
static const int16 kOffBottom[] = {-500, 400, 1640, 3000};
static const int16 kOffScreen[] = {-1, -1, -1, -1};

/** In what is known of a kind of part: it is always where it was put. */
static const uint16 kNeverMoves = 0x4000;

class GoalsDialog : public LaterDialog {
public:
	GoalsDialog(LaterEngine &engine, LaterWorkbench &bench, uint part, bool advanced) :
		LaterDialog(engine, nameFor(engine, bench, part, advanced)), _bench(bench),
		_part(part), _state(0), _advanced(advanced), _changed(false) {
		_yes = _no = kDone;
		_art = _toolkit.renderer().animationForPart(bench.parts()[part].type);
		readStates();

		if (goal()) {
			for (uint i = 0; i < _states.size(); i++) {
				if (_states[i].from == goal()->from && _states[i].to == goal()->to)
					_state = i;
			}
		}

		if (_ui.item(kCount))
			_ui.item(kCount)->ownText = true;

		if (_ui.item(kDelay))
			_ui.item(kDelay)->ownText = true;

		update();
	}

	bool changedAny() const { return _changed; }
	bool isAdvanced() const { return _advanced; }

	/** Set where it has to be, once that has been drawn. */
	static bool place(LaterWorkbench &bench, uint part, const Common::Rect &box) {
		LevelGoal *const goal = findOrAdd(bench, part);

		if (!goal || box.isEmpty())
			return false;

		goal->from = goal->to = 0;
		goal->x = box.left;
		goal->y = box.top;
		goal->width = box.width();
		goal->height = box.height();

		return true;
	}

	enum {
		kDone = 0x4a3d,
		kNotUsed = 0x4a44,
		kTop,
		kBottom = 0x4a4d,
		kAway,
		kHelp = 0x4a51,
		kStateUp = 0x4a54,
		kStateDown,
		kAdvanced,
		kAnimation,
		kStateText,
		kPanel = 0x4a5b,
		kDelayText,
		kPlaceText,
		kUsesDelay,
		kUsesPlace,
		kUsesCount,
		kCountText,
		kCount = 0x4a64,
		kDelay,
		kUsesState
	};

protected:
	/** Contraptions has windows of their own for less and for more, and for what never moves. */
	static const char *nameFor(const LaterEngine &engine, const LaterWorkbench &bench, uint part, bool advanced) {
		if (!engine.isLatest())
			return "SOLVE";

		if (bench.kinds()[bench.parts()[part].type].flags1 & kNeverMoves)
			return advanced ? "SOLVESTAYSMORE" : "SOLVESTAYS";

		return advanced ? "SOLVEMORE" : "SOLVE";
	}

	/** Something a part can do. */
	struct State {
		int from;
		int to;
		int shownFrom;
		int shownTo;
		bool moves;
		Common::String name;
	};

	static LevelGoal *find(LaterWorkbench &bench, uint part) {
		Common::Array<LevelGoal> &goals = bench.level().goals();

		for (uint i = 0; i < goals.size(); i++) {
			if (goals[i].part == (int)part)
				return &goals[i];
		}

		return nullptr;
	}

	static LevelGoal *findOrAdd(LaterWorkbench &bench, uint part) {
		static const uint kMostGoals = 8;

		Common::Array<LevelGoal> &goals = bench.level().goals();

		if (LevelGoal *const goal = find(bench, part))
			return goal;

		if (goals.size() >= kMostGoals)
			return nullptr;

		LevelGoal goal;

		goal.part = part;
		goals.push_back(goal);

		return &goals.back();
	}

	LevelGoal *goal() const { return find(_bench, _part); }

	void readStates() {
		const Common::StringArray &lines = _toolkit.lines("SOLVE.RES");
		const Part &part = _bench.parts()[_part];
		int type = -1;
		uint line = 0;

		// They are in order, and what says which one each is for is not to be trusted.
		for (; line < lines.size(); line++) {
			if (lines[line].hasPrefix("!") && ++type == part.type)
				break;
		}

		if (line + 1 >= lines.size() || !_art)
			return;

		_name = lines[line + 1];

		// Which of the ways to look it has now goes for what comes after as well.
		int way = -1;

		for (line += 2; line < lines.size() && !lines[line].hasPrefix("!"); line += 2) {
			Common::String ranges = lines[line];
			State state;

			if (ranges.hasPrefix("@"))
				ranges.deleteChar(0);
			else if (line + 1 < lines.size())
				state.name = lines[line + 1];

			ranges.trim();

			Common::StringArray ways;
			Common::StringTokenizer tokens(ranges, " ");

			while (!tokens.empty())
				ways.push_back(tokens.nextToken());

			if (ways.empty())
				break;

			if (way < 0) {
				way = 0;

				for (uint i = 0; i < ways.size(); i++) {
					if (_art->startOf(atoi(ways[i].c_str())) == part.appearance)
						way = i;
				}
			}

			const Common::String &now = ways[MIN<uint>(way, ways.size() - 1)];
			int from = 0;
			int to = -1;

			sscanf(now.c_str(), "%d,%d", &from, &to);
			state.from = _art->startOf(from);
			state.to = _art->startOf(to) - 1;
			state.shownFrom = state.from;
			state.shownTo = state.to;
			state.moves = now.contains('%');

			const size_t shown = now.findFirstOf('&');

			if (shown != Common::String::npos) {
				state.shownFrom = _art->startOf(atoi(now.c_str() + shown + 1));
				state.shownTo = state.shownFrom;

				while (state.moves && state.shownTo + 1 < (int)_art->length() && !_art->sequenceAt(state.shownTo + 1))
					state.shownTo++;
			}

			_states.push_back(state);

			if (state.name.empty())
				break;
		}
	}

	bool hasStates() const { return !_states.empty() && !_states[0].name.empty(); }

	/** Have it need to be so for the puzzle to be solved. */
	bool take(bool state, const int16 *box) {
		LevelGoal *const one = findOrAdd(_bench, _part);

		if (!one) {
			ask(_engine, kTextNoMoreGoals, kTextOk);
			return false;
		}

		_changed = true;
		one->from = state ? _states[_state].from : 0;
		one->to = state ? _states[_state].to : 0;
		one->x = box ? box[0] : 0;
		one->y = box ? box[1] : 0;
		one->width = box ? box[2] : 0;
		one->height = box ? box[3] : 0;

		return true;
	}

	void press(uint16 id) override {
		Common::Array<LevelGoal> &goals = _bench.level().goals();

		switch (id) {
		case kNotUsed:
			for (uint i = 0; i < goals.size(); i++) {
				if (goals[i].part == (int)_part)
					goals.remove_at(i--);
			}

			if (goals.empty())
				_bench.level().setGoalHold(0);

			_changed = true;
			break;

		case kUsesState:
			if (hasStates())
				take(true, nullptr);
			break;

		case kStateUp:
		case kStateDown:
			if (hasStates()) {
				_state = (_state + _states.size() + (id == kStateUp ? 1 : -1)) % _states.size();
				take(true, nullptr);
			}
			break;

		case kTop:
			take(false, kOffTop);
			break;

		case kBottom:
			take(false, kOffBottom);
			break;

		case kAway:
			take(false, kOffScreen);
			break;

		case kAdvanced:
			_advanced = !_advanced;

			if (_toolkit.isLatest()) {
				finish(id);
				return;
			}

			break;

		case kUsesCount:
			if (!goal()) {
				ask(_engine, kTextNoGoalHere, kTextOk);
			} else {
				goal()->count = goal()->count ? 0 : 1;
				_changed = true;
			}
			break;

		case kUsesDelay:
			if (goals.empty()) {
				ask(_engine, kTextNoGoalsYet, kTextOk);
			} else if (_bench.level().goalHold()) {
				_bench.level().setGoalHold(0);
				_changed = true;
			} else if (ask(_engine, kTextRunForDelay, kMessageYes, kMessageNo)) {
				finish(id);
			}
			break;

		case kUsesPlace:
			if (ask(_engine, kTextDragBox, kTextOk))
				finish(id);
			break;

		case kHelp:
			help(19000);
			break;

		default:
			finish(id);
			return;
		}

		update();
	}

	void click(int x, int y) override {
		if (_advanced && goal() && _ui.item(kCount) && _ui.item(kCount)->box.contains(x, y))
			edit(kCount, 2);
		else if (_advanced && !_bench.level().goals().empty() && _ui.item(kDelay) && _ui.item(kDelay)->box.contains(x, y))
			edit(kDelay, 4);
		else
			_field = 0;
	}

	void tick() override {
		// What was written counts at once.
		if (_field == kCount && goal() && goal()->count != atoi(_ui.item(kCount)->text.c_str())) {
			goal()->count = atoi(_ui.item(kCount)->text.c_str());
			_changed = true;
		} else if (_field == kDelay && _bench.level().goalHold() != atoi(_ui.item(kDelay)->text.c_str())) {
			_bench.level().setGoalHold(atoi(_ui.item(kDelay)->text.c_str()));
			_changed = true;
		}
	}

	void draw(Graphics::Surface &dest) override {
		const InterfaceItem *const box = _ui.item(kAnimation);

		if (!box || !_art)
			return;

		Graphics::Surface area = dest.getSubArea(box->box);
		uint look = _bench.parts()[_part].appearance;

		if (!_states.empty()) {
			const State &state = _states[_state];
			const int length = MAX(1, state.shownTo - state.shownFrom + 1);

			look = state.shownFrom + (state.moves ? _ticks / 2 % length : 0);
		}

		const AnimationFrame *const frame = _art->frame(_art->frameFor(look));

		if (frame)
			_toolkit.renderer().drawAnimation(area, *_art, _art->frameFor(look), (area.w - frame->width) / 2 - frame->x, (area.h - frame->height) / 2 - frame->y);
	}

private:
	void update() {
		static const uint16 kPanelItems[] = {kPanel, kDelayText, kPlaceText, kUsesDelay, kUsesPlace, kUsesCount, kCountText, kCount, kDelay};
		static const uint16 kPlaceItems[] = {kTop, kTop - 0xb, kBottom, kBottom + 2, kAway, kAway + 2, kPlaceText, kUsesPlace};

		const LevelGoal *const one = goal();
		const bool stays = (_bench.kinds()[_bench.parts()[_part].type].flags1 & kNeverMoves) != 0;
		const auto on = [&](uint16 id, bool is) {
			if (InterfaceItem *const item = _ui.item(id))
				item->on = is;
		};
		const auto is = [&](const int16 *box) { return one && one->width == box[2] && one->y == box[1]; };

		for (uint i = 0; i < ARRAYSIZE(kPanelItems); i++)
			_ui.show(kPanelItems[i], _advanced);

		for (uint i = 0; stays && i < ARRAYSIZE(kPlaceItems); i++)
			_ui.show(kPlaceItems[i], false);


		_ui.show(kStateText, hasStates());
		_ui.show(kStateUp, _states.size() > 1);
		_ui.show(kStateDown, _states.size() > 1);
		_ui.show(kUsesState, hasStates());
		_ui.setText(kStateText, hasStates() ? _states[_state].name : "");
		_ui.setText(kAdvanced, _toolkit.message(_advanced ? kTextNormal : kTextAdvanced));
		_ui.setText(0x4a4c, _name);

		on(kNotUsed, !one);
		on(kTop, is(kOffTop));
		on(kBottom, is(kOffBottom));
		on(kAway, is(kOffScreen));
		on(kUsesState, one && !one->width);
		on(kUsesPlace, one && one->width && !is(kOffTop) && !is(kOffBottom) && !is(kOffScreen));
		on(kUsesCount, one && one->count);
		on(kUsesDelay, _bench.level().goalHold() != 0);

		const Common::String none = _toolkit.isLatest() ? "0" : "";

		_ui.setText(kCount, one && one->count ? Common::String::format("%d", one->count) : none);
		_ui.setText(kDelay, _bench.level().goalHold() ? Common::String::format("%u", _bench.level().goalHold()) : none);
	}

	LaterWorkbench &_bench;
	uint _part;
	const Animation *_art;
	Common::String _name;
	Common::Array<State> _states;
	uint _state;
	bool _advanced;
	bool _changed;
};

GoalsChoice showGoals(LaterEngine &engine, LaterWorkbench &bench, uint part, bool &advanced, bool &changed) {
	uint16 id;

	do {
		GoalsDialog dialog(engine, bench, part, advanced);

		if (engine.isLatest() && engine.isFirst(advanced ? kFirstAdvanced : kFirstNormal))
			dialog.speak(advanced ? "HELP4002.WAV" : "HELP4003.WAV", kFirstWait);

		id = dialog.run();
		advanced = dialog.isAdvanced();
		changed = changed || dialog.changedAny();
	} while (id == GoalsDialog::kAdvanced && !engine.isOver());

	return id == GoalsDialog::kUsesDelay ? kGoalsRun : id == GoalsDialog::kUsesPlace ? kGoalsPlace : kGoalsDone;
}

bool placeGoal(LaterWorkbench &bench, uint part, const Common::Rect &box) {
	return GoalsDialog::place(bench, part, box);
}

// Somebody to say how to go about it

class GuideDialog : public SpokenDialog {
public:
	enum {
		kProfessor = 0x5a42,
		kText,
		kGoOn = 0x5a47,
		kBye,
		kGoBack,
		kField,
		kOk,
		kDone = 0x5a4e,
		kUp,
		kDown,
		kButtonHelp
	};

	GuideDialog(LaterEngine &engine, uint line, bool mayGoBack, bool last) : SpokenDialog(engine, "HELP") {
		const Common::String text = _toolkit.text("PROFESOR.RES", line);

		if (_toolkit.isLatest()) {
			_ui.showGroup("PH_GREY_BACK", !mayGoBack);
			setText(text);
			speak(Common::String::format("HELP1%03u.WAV", line), 500);
			_yes = kGoOn;
			_no = kBye;

			if (InterfaceItem *const back = _ui.item(kGoBack))
				back->disabled = !mayGoBack;

			return;
		}

		_ui.show(kField, false);
		_ui.show(kOk, false);
		_ui.show(kUp, false);
		_ui.show(kDown, false);
		_ui.show(kButtonHelp, false);
		_ui.show(kDone, last);
		_ui.show(kGoOn, !last);
		_ui.show(kBye, !last);
		_ui.show(kGoBack, mayGoBack);
		_ui.setText(kText, text);
		_yes = last ? (uint16)kDone : (uint16)kGoOn;
		_no = last ? (uint16)kDone : (uint16)kBye;
	}

	/** The same, but to write a name. */
	GuideDialog(LaterEngine &engine, const Common::String &text, const Common::String &name) : SpokenDialog(engine, "HELP") {
		static const uint16 kUnused[] = {kGoOn, kBye, kGoBack, kDone, kUp, kDown, kButtonHelp};
		static const uint kLongest = 30;

		for (uint i = 0; i < ARRAYSIZE(kUnused); i++)
			_ui.show(kUnused[i], false);

		_ui.setText(kText, text);
		_ui.setText(kField, name);
		_yes = _no = kOk;
		edit(kField, kLongest);
	}

	Common::String name() { return _ui.item(kField) ? _ui.item(kField)->text : ""; }

protected:
	void press(uint16 id) override {
		if (_toolkit.isLatest())
			SpokenDialog::press(id);
		else
			finish(id);
	}

	void tick() override {
		static const uint kLength = 40;

		if (_toolkit.isLatest())
			SpokenDialog::tick();
		else if (InterfaceItem *const item = _ui.item(kProfessor))
			item->picture = _ticks % kLength;
	}
};

GuideChoice showGuide(LaterEngine &engine, uint line, bool mayGoBack, bool last) {
	switch (GuideDialog(engine, line, mayGoBack, last).run()) {
	case GuideDialog::kGoOn:
	case GuideDialog::kDone:
		return kGuideGoOn;
	case GuideDialog::kGoBack:
		return kGuideGoBack;
	default:
		return kGuideBye;
	}
}

/** The same for Contraptions, where there is a box for it at hand. */
class LatestNameDialog : public LatestQuestionDialog {
public:
	LatestNameDialog(LaterEngine &engine, const Common::String &text, const Common::String &name) : LatestQuestionDialog(engine, text, kTextOk, 0, kField) {
		static const uint kLongest = 30;

		_ui.setText(kField, name);
		edit(kField, kLongest);
	}

	static const uint16 kField = 9;

	Common::String name() const { return _ui.item(kField)->text; }
};

Common::String askForName(LaterEngine &engine, const Common::String &name) {
	if (engine.toolkit().isLatest()) {
		static const uint kSection = 4, kTypeName = 20;

		LatestNameDialog dialog(engine, engine.toolkit().message(kSection, kTypeName), name);

		dialog.run();

		return dialog.name();
	}

	static const uint kLine = 34;

	GuideDialog dialog(engine, engine.toolkit().text("PROFESOR.RES", kLine), name);

	dialog.run();

	return dialog.name();
}

} // End of namespace Tim
