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

#include "audio/mixer.h"

#include "common/config-manager.h"
#include "common/algorithm.h"
#include "common/tokenizer.h"
#include "common/system.h"

#include "engines/metaengine.h"

#include "tim/anm.h"
#include "tim/font.h"
#include "tim/gfx.h"
#include "tim/later.h"

/*
 * What comes up in front of the board of The Incredible Machine 2, and the
 * screens that are of the same kind.
 */

namespace Tim {

/** The clicks that the buttons make. */
static const uint kSoundButton = 0xe1b;

/** The kinds of text there are in the files of the interface, by their looks. */
static const byte kListColor = 9;
static const byte kChosenColor = 12;
static const byte kDarkListColor = 15;
static const byte kDarkChosenColor = 14;
static const int kDarkBox = 1;
static const int kListEdge = 6;

LaterDialog::LaterDialog(LaterEngine &engine, const char *name, bool wholeScreen) : _engine(engine), _toolkit(engine.toolkit()),
	_ui(engine.toolkit(), name), _staysUp(false), _yes(0), _no(0), _field(0), _most(0), _ticks(0), _overGoal(true), _wholeScreen(wholeScreen),
	_finished(false), _result(0), _pressed(0), _held(false), _asking(false) {
	// The paper goes behind what the puzzle is about as well.
	for (uint i = 0; i < _ui.items().size(); i++) {
		InterfaceItem &item = _ui.items()[i];

		if (wholeScreen && item.box.width() >= _engine.screen().w)
			item.box = Common::Rect(_engine.screen().w, _engine.screen().h);
	}

	if (!wholeScreen && _toolkit.isLatest() && _ui.loaded())
		centre();

	// Where it was a window of its own there is no paper yet.
	if (wholeScreen && _ui.loaded() && _ui.bounds().width() < _engine.screen().w) {
		centre();
		_ui.addPaper(Common::Rect(_engine.screen().w, _engine.screen().h));
	}
}

void LaterDialog::centre() {
	const Common::Rect box = _ui.bounds();

	_ui.move((_engine.screen().w - box.width()) / 2 - box.left, ((_wholeScreen ? _engine.screen().h : _engine.goalTop()) - box.height()) / 2 - box.top);
}

Common::Rect LaterDialog::shownArea() const {
	if (!_wholeScreen)
		return _ui.bounds();

	// There is no need for all of the paper.
	Common::Rect area;

	for (uint i = 0; i < _ui.items().size(); i++) {
		const Common::Rect &box = _ui.items()[i].box;

		if (box.width() < _engine.screen().w - 1 && !box.isEmpty()) {
			if (area.isEmpty())
				area = box;
			else
				area.extend(box);
		}
	}

	return area;
}

void LaterDialog::layOutTall() {
	_engine.tall().showArea(shownArea());

	// There is more of the paper all around.
	if (!_toolkit.isLatest())
		_engine.tall().setBackdrop(_ui.paperTile(), Toolkit::kPaperLeft, Toolkit::kPaperTop);
}

void LaterDialog::showTall(const Common::Rect &middle, const uint16 *buttons, uint count, int above, const uint16 *others, uint otherCount) {
	static const int kHighest = 180;
	static const int kGap = 8;

	TallScreen &tall = _engine.tall();
	const int width = MAX<int>(middle.width(), TallScreen::kWidth);
	const auto row = [&](const uint16 *ids, uint idCount, int left, int more) {
		Common::Array<Common::Rect> boxes, targets;
		int highest = 0;
		int across = 0;

		for (uint i = 0; i < idCount; i++) {
			const InterfaceItem *const item = _ui.item(ids[i]);

			if (!item || item->hidden)
				continue;

			targets.push_back(item->box);
			boxes.push_back(item->box);
			boxes.back().top -= more;
			highest = MAX<int>(highest, boxes.back().height());
			across += item->box.width();
		}

		if (!across)
			return;

		highest = MIN(MIN(highest, kHighest), highest * (width - left) / across);

		const int y = tall.below() + kGap;

		tall.addRow(boxes, targets, Common::Rect(left, y, width, y + highest));

		// Those with a sign over them are round. The way back is always the first.
		for (uint i = 0; more && i < targets.size(); i++)
			tall.setRound(targets[i], i ? TallScreen::kSignRight : TallScreen::kSignLeft);
	};

	tall.showPieces(width);
	tall.add(middle, (width - middle.width()) / 2, 0);
	row(others, otherCount, 0, 0);
	row(buttons, count, TallScreen::kCorner * width / TallScreen::kWidth, above);
}

void LaterDialog::edit(uint16 id, uint most) {
	InterfaceItem *const item = _ui.item(id);

	_field = id;
	_most = most;

	if (item)
		item->ownText = true;
}

void LaterDialog::type(const Common::KeyState &key) {
	InterfaceItem *const item = _ui.item(_field);

	if (!item || item->hidden)
		return;

	if (key.keycode == Common::KEYCODE_BACKSPACE) {
		if (key.hasFlags(Common::KBD_CTRL))
			item->text.clear();
		else if (!item->text.empty())
			item->text.deleteLastChar();
	} else if (key.ascii >= 32 && key.ascii < 127 && !key.hasFlags(Common::KBD_CTRL) && item->text.size() < _most) {
		item->text += (char)key.ascii;
	}
}

uint16 LaterDialog::run() {
	Graphics::Surface &screen = _engine.screen();
	Graphics::Surface before;
	bool typing = false;

	if (!_ui.loaded()) {
		if (_engine.isDemo())
			tellNotInDemo(_engine);

		return 0;
	}

	_finished = false;
	_result = 0;
	_pressed = 0;
	_held = false;
	before.copyFrom(screen);
	_behind.copyFrom(screen);

	for (uint i = 0; i < _voices.size(); i++)
		_engine.say(_voices[i], i ? 0 : _voiceWait);

	if (!_wholeScreen && !_toolkit.isLatest()) {
		_toolkit.dim(_behind, Common::Rect(0, 0, _engine.screen().w, _engine.goalTop()));

		if (_overGoal)
			_toolkit.dim(_behind, Common::Rect(0, _engine.goalTop(), _engine.screen().w, _engine.screen().h));
	}

	while (!_finished) {
		_toolkit.touch().showKeyboard(typing && _field);
		_engine.setPointer(_asking ? kPointerWhat : kPointerPlain);
		screen.copyRectToSurface(_behind, 0, 0, Common::Rect(_behind.w, _behind.h));

		if (InterfaceItem *const field = _field ? _ui.item(_field) : nullptr)
			field->writing = (_ticks / 8) % 2;

		const Common::Point mouse = _engine.input().mouse;

		animate();
		_ui.draw(screen, _held ? _pressed : 0, _toolkit.isLatest() && !_toolkit.touch() ? _ui.buttonAt(mouse.x, mouse.y) : 0);

		if (InterfaceItem *const field = _field ? _ui.item(_field) : nullptr)
			field->writing = false;

		draw(screen);

		if (_engine.tall().isTall())
			layOutTall();

		if (!_engine.frame())
			break;

		const Input &input = _engine.input();
		const uint16 over = _ui.buttonAt(input.mouse.x, input.mouse.y, true);

		_ticks++;

		if (_asking) {
			if (input.pressed) {
				const uint topic = helpAt(_engine, _ui, input.mouse.x, input.mouse.y);

				_asking = topic && showHelp(_engine, topic);
			} else if (!input.keys.empty()) {
				_asking = false;
			}

			continue;
		}

		tick();

		InterfaceItem *const item = _pressed ? _ui.item(_pressed) : nullptr;

		if (input.pressed && !_pressed) {
			_pressed = over;
			_held = over != 0;
			_repeater.start();

			if (over && _ui.item(over)->sound >= 0)
				_engine.playSound(_ui.item(over)->sound ? _ui.item(over)->sound : kSoundButton);
			else if (!over)
				click(input.mouse.x, input.mouse.y);
		} else if (item && item->kind == InterfaceItem::kRepeating) {
			const uint16 id = _pressed;
			bool last;
			const bool acts = _repeater.step(input, last);

			if (last) {
				_pressed = 0;
				_held = false;
			}

			if (acts)
				press(id);
		} else if (_pressed && input.down) {
			_held = over == _pressed;
		} else if (_pressed) {
			const uint16 id = _pressed;

			_pressed = 0;
			_held = false;

			if (over == id && item) {
				if (item->kind == InterfaceItem::kSwitch)
					item->on = !item->on;

				if (id == kSayAgain)
					sayAgain();
				else
					press(id);
			}
		}

		// The keyboard is for who presses what can be written. A button leaves it
		// as it is, or all would move from under the finger.
		if (input.pressed && !over) {
			const InterfaceItem *const field = _field ? _ui.item(_field) : nullptr;

			typing = field && field->box.contains(input.mouse);
		}

		for (uint i = 0; i < input.keys.size() && !_finished; i++) {
			const Common::KeyState &state = input.keys[i];

			if (key(state))
				continue;

			if (_yes && (state.keycode == Common::KEYCODE_RETURN || state.keycode == Common::KEYCODE_KP_ENTER))
				press(_yes);
			else if (_no && state.keycode == Common::KEYCODE_ESCAPE)
				press(_no);
			else if (_field)
				type(state);
		}

		if (const InterfaceItem *const pointed = _ui.tipAt(input.mouse.x, input.mouse.y))
			_engine.setTip(pointed->isButton() ? _engine.description("DESCRIPT.RES", _toolkit.isLatest() ? (uint16)pointed->tip : pointed->id) : "");
	}

	_toolkit.touch().showKeyboard(false);

	if (_toolkit.isLatest() && (!_voices.empty() || _ui.item(kSayAgain)))
		_engine.hush();

	// The next one there does not have to be of the whole screen.
	if (!_staysUp && (!_wholeScreen || _toolkit.isLatest()))
		screen.copyRectToSurface(before, 0, 0, Common::Rect(before.w, before.h));

	before.free();
	_behind.free();

	return _result;
}

void LaterDialog::speak(const Common::String &file, uint wait) {
	if (_voices.empty())
		_voiceWait = wait;

	_voices.push_back(file);
}

void LaterDialog::sayAgain() {
	_engine.hush();

	for (uint i = 0; i < _voices.size(); i++)
		_engine.say(_voices[i]);
}

void LaterDialog::animate() {
	if (!_toolkit.isLatest())
		return;

	for (uint i = 0; i < _ui.items().size(); i++) {
		InterfaceItem &item = _ui.items()[i];

		// The horn only shakes while something comes out of it.
		if (item.name.hasSuffix("_HORN"))
			item.picture = _engine.isSpeaking() ? _ticks % _ui.pictureCount(item) : 0;
		else if (item.moves)
			item.picture = _ticks % _ui.pictureCount(item);
	}
}

void SpokenDialog::setText(const Common::String &text) {
	const InterfaceItem *const words = _ui.item(kSpoken);

	if (!words)
		return;

	_lines.clear();
	_toolkit.breakText(text, words->box.width(), words->font, _lines);
	_shown = MAX(1, words->box.height() / _toolkit.font(words->font).getFontHeight());
	turnTo(0);
}

void SpokenDialog::turnTo(int line) {
	Common::String page;

	_first = CLIP<int>(line, 0, MAX(0, most()));

	for (uint i = _first; i < _lines.size() && i < _first + _shown; i++)
		page += _lines[i] + "\n";

	_ui.setText(kSpoken, page);
}

void SpokenDialog::press(uint16 id) {
	if (id == kUp || id == kDown)
		turnTo((int)_first + (id == kUp ? -1 : 1));
	else
		finish(id);
}

void SpokenDialog::tick() {
	_ui.setKnob(kKnob, kTrack, _first, most());
	_ui.showNamed("GREY_KNOB", most() <= 0);
}

void LaterDialog::help(uint topic) {
	_asking = showHelp(_engine, topic);
}

uint helpAt(LaterEngine &engine, const Interface &ui, int x, int y) {
	for (uint i = 0; i < ui.items().size(); i++) {
		const InterfaceItem &item = ui.items()[i];

		if (!item.hidden && item.box.contains(x, y) && !engine.description("HELP.RES", item.id).empty())
			return item.id;
	}

	return 0;
}

/** On a list of Contraptions. */
int LaterDialog::lineHeight(const InterfaceItem &item) const {
	static const int kMore = 5;

	// There is something more between those with a picture.
	return _toolkit.font(item.font).getFontHeight() + (item.columns.empty() ? 0 : kMore);
}

uint LaterDialog::linesIn(uint16 id) const {
	const InterfaceItem *const item = _ui.item(id);

	if (item && _toolkit.isLatest())
		return item->box.height() / lineHeight(*item);

	return item ? (item->box.height() - 2 * kListEdge) / (_toolkit.font(0).getFontHeight() + 2) : 0;
}

int LaterDialog::lineAt(uint16 id, int x, int y, uint first) const {
	const InterfaceItem *const item = _ui.item(id);

	if (!item || !item->box.contains(x, y))
		return -1;

	const int line = _toolkit.isLatest() ? (y - item->box.top) / _toolkit.font(item->font).getFontHeight() :
		(y - item->box.top - kListEdge) / (_toolkit.font(0).getFontHeight() + 2);

	return line >= 0 && line < (int)linesIn(id) ? first + line : -1;
}

void LaterDialog::drawList(Graphics::Surface &dest, uint16 id, const Common::StringArray &lines, uint first, int chosen,
					  int indent) {
	const InterfaceItem *const item = _ui.item(id);

	if (!item)
		return;

	if (_toolkit.isLatest()) {
		const int high = lineHeight(*item);
		const Common::Point at = _engine.input().mouse;
		const int over = item->overInk < 0 ? -1 : lineAt(id, at.x, at.y, first);
		TextStyle look;

		look.font = item->font;
		look.shadow = item->shadow;
		look.middle = false;

		for (uint i = 0; i < linesIn(id) && first + i < lines.size(); i++) {
			const int y = item->box.top + i * high;
			int x = item->box.left;
			Common::StringTokenizer parts(lines[first + i], "\t");

			look.ink = (int)(first + i) == chosen ? item->chosenInk : (int)(first + i) == over ? item->overInk : item->ink;

			for (uint k = 0; k < MAX<uint>(item->columns.size(), 1); k++) {
				const int right = item->columns.empty() ? item->box.right : x + item->columns[k].width;
				Common::String line = item->columns.empty() ? lines[first + i] : parts.nextToken();

				while (!line.empty() && _toolkit.font(item->font).getStringWidth(line) > right - x)
					line.deleteLastChar();

				look.align = item->columns.empty() ? (TextStyle::Align)item->textFlags : item->columns[k].toRight ? TextStyle::kRight : TextStyle::kLeft;
				_toolkit.drawText(dest, line, Common::Rect(x, y, right, y + high), look);
				x = right;
			}
		}

		return;
	}

	const int height = _toolkit.font(0).getFontHeight() + 2;
	const uint count = linesIn(id);
	const int spare = (item->box.height() - 2 * kListEdge) % height;

	for (uint i = 0; i < count && first + i < lines.size(); i++) {
		const int y = item->box.top + kListEdge + spare / 2 + i * height;
		TextStyle style;

		style.align = TextStyle::kLeft;
		style.middle = false;
		if (item->look == kDarkBox)
			style.color = (int)(first + i) == chosen ? kDarkChosenColor : kDarkListColor;
		else
			style.color = (int)(first + i) == chosen ? kChosenColor : kListColor;

		// The end of a long one does not show.
		Common::String line = lines[first + i];
		const int width = item->box.width() - indent - kListEdge;

		while (!line.empty() && _toolkit.font(0).getStringWidth(line) > width)
			line.deleteLastChar();

		_toolkit.drawText(dest, line, Common::Rect(item->box.left + indent, y, item->box.right - kListEdge + 1, y + height), style);
	}
}

void LaterDialog::drawInBox(Graphics::Surface &dest, uint16 id, const Animation &animation, uint picture) {
	const InterfaceItem *const item = _ui.item(id);
	const AnimationFrame *const first = animation.frame(animation.frameFor(0));

	if (!item || !first || !animation.length())
		return;

	Graphics::Surface box = dest.getSubArea(item->box);

	_toolkit.renderer().drawAnimation(box, animation, animation.frameFor(picture % animation.length()),
									  (box.w - first->width) / 2, (box.h - first->height) / 2);
}

// A question, or something to be told

class QuestionDialog : public LaterDialog {
public:
	QuestionDialog(LaterEngine &engine, const Common::String &text, uint yes, uint no, uint title) : LaterDialog(engine, "GENERIC") {
		static const uint16 kFrame = 0xfde8, kYes = 0xfde9, kNo = 0xfdea, kBar = 0xfdeb, kText = 0xfdec, kTitle = 0xfded;
		static const int kLeast = 100;

		InterfaceItem *const frame = _ui.item(kFrame);
		InterfaceItem *const words = _ui.item(kText);
		InterfaceItem *const agree = _ui.item(kYes);
		InterfaceItem *const refuse = _ui.item(kNo);
		InterfaceItem *const heading = _ui.item(kTitle);
		InterfaceItem *const bar = _ui.item(kBar);
		TextStyle style;

		if (!frame || !words || !agree || !refuse)
			return;

		if (!heading || !bar)
			title = 0;

		const Common::String plain = Toolkit::plainText(text, style);
		const GameFont &font = _toolkit.font(style.font);
		const int height = font.getFontHeight();

		// Room for the words and then half as much again, four times as wide as high.
		const int needed = font.getStringWidth(plain) * height * 2 / 5;
		int high = 1;

		while ((high + 1) * (high + 1) - needed <= needed - high * high)
			high++;

		int width = high * 4;

		if (title) {
			TextStyle titleStyle;
			const Common::String name = Toolkit::plainText(_toolkit.message(title), titleStyle);

			_ui.setText(kTitle, _toolkit.message(title));
			width = MAX(width, _toolkit.font(titleStyle.font).getStringWidth(name) + 1
						+ words->box.width() - heading->box.width());
		}

		for (uint i = 0; i < plain.size(); i++) {
			if (plain[i] == '\n')
				high += height;
		}

		int wider = width - words->box.width();
		int taller = high - words->box.height();
		const int between = title || !heading ? 0 : words->box.top - heading->box.top;

		_ui.show(kTitle, title != 0);
		_ui.show(kBar, title != 0);
		words->setText(text);
		words->box.top -= between;
		words->box.bottom = words->box.top + high;
		taller -= between;

		const auto fit = [&](InterfaceItem *item, uint message) {
			item->setText(_toolkit.message(message));
			item->box.setWidth(_toolkit.font(0).getStringWidth(item->text) + 16);
		};

		fit(agree, yes);

		const int right = refuse->box.right;

		if (no) {
			fit(refuse, no);
			refuse->box.moveTo(right - refuse->box.width(), refuse->box.top);

			const int room = frame->box.width() - 80;

			if (agree->box.width() + refuse->box.width() > room)
				wider += agree->box.width() + refuse->box.width() - room;
		}

		if (frame->box.height() + taller < kLeast) {
			const int more = kLeast - frame->box.height() - taller;

			words->box.translate(0, -more / 4);
			words->box.bottom += more;
			taller += more;
		}

		words->box.right += wider;

		if (heading && bar) {
			heading->box.right += wider;
			bar->box.right += wider;
		}

		frame->box.right += wider;
		frame->box.bottom += taller;
		agree->box.translate(0, taller);
		refuse->box.translate(wider, taller);

		// Without a title the buttons were further in, for a wider window.
		if (!heading) {
			static const int kMargin = 28;

			agree->box.moveTo(frame->box.left + kMargin, agree->box.top);
			refuse->box.moveTo(frame->box.right - kMargin - refuse->box.width(), refuse->box.top);
		}

		if (!no) {
			_ui.show(kNo, false);
			agree->box.moveTo(frame->box.left + (frame->box.width() - agree->box.width()) / 2, agree->box.top);
		}

		_yes = kYes;
		_no = no ? kNo : kYes;
		centre();
	}
};

LatestQuestionDialog::LatestQuestionDialog(LaterEngine &engine, const Common::String &text, uint yes, uint no, uint16 field) :
	LaterDialog(engine, "GENERIC") {
	static const uint16 kFrame = 1, kText = 2;

	// What there is around the words, and around those of a button.
	static const int kLeft = 56, kTop = 61, kRight = 54, kBottom = 71;
	static const int kButtonEdges = 69, kButtonWidth = 129, kButtonHeight = 45;
	static const int kButtonsHigh = 55, kButtonsLeft = 55, kButtonsRight = 57, kButtonsBelow = 111;
	static const int kNarrowest = 288, kLowest = 80;

	TextStyle style;
	const Common::String plain = Toolkit::plainText(text, style);
	const int line = _toolkit.font(0).getFontHeight();
	Common::StringArray lines;
	int wide = 0;

	// It is to be some four times as wide as it is high.
	_toolkit.breakText(plain, 99999, 0, lines);

	for (uint i = 0; i < lines.size(); i++)
		wide = MAX(wide, _toolkit.font(0).getStringWidth(lines[i]));

	const int most = 4 * (int)sqrt(wide * (int)lines.size() * line * 2 / 5.0);

	lines.clear();
	_toolkit.breakText(plain, most, 0, lines);
	wide = 0;

	for (uint i = 0; i < lines.size(); i++)
		wide = MAX(wide, _toolkit.font(0).getStringWidth(lines[i]));

	const Common::String agree = _toolkit.message(yes), refuse = no ? _toolkit.message(no) : "";
	const int agreeWidth = MAX(_toolkit.font(1).getStringWidth(agree) + kButtonEdges, kButtonWidth);
	const int refuseWidth = MAX(_toolkit.font(1).getStringWidth(refuse) + kButtonEdges, kButtonWidth);

	wide = MAX(MAX(wide + 2, kNarrowest), agreeWidth - 10 + (no ? refuseWidth : 0));

	const int words = MAX<int>(lines.size() * line, kLowest);
	const int fieldHeight = field ? 2 * line : 0;
	const int all = kLeft + wide + kRight;
	const int high = kTop + words + fieldHeight + kBottom + kButtonsHigh;
	const int buttons = high - kButtonsBelow;

	_ui.add(kFrame, InterfaceItem::kPicture, Common::Rect(all, high), false, 0, true);
	_ui.add(kText, InterfaceItem::kPicture, Common::Rect(kLeft, kTop, kLeft + wide, kTop + words), false, 0, false);
	_ui.setText(kText, text);

	if (field) {
		_ui.add(field, InterfaceItem::kLabel, Common::Rect(kLeft, kTop + words, kLeft + wide, kTop + words + line + 4), false, 0, false);
		_ui.setText(field, "");
	}

	const int left = no ? MAX((all / 2 - agreeWidth) / 2, kButtonsLeft) : (all - agreeWidth) / 2;

	_ui.add(kAgree, InterfaceItem::kButton, Common::Rect(left, buttons, left + agreeWidth, buttons + kButtonHeight), false, 0, false);
	_ui.setText(kAgree, agree);

	if (no) {
		const int right = MIN(all / 2 + (all / 2 - refuseWidth) / 2, all - refuseWidth - kButtonsRight);

		_ui.add(kRefuse, InterfaceItem::kButton, Common::Rect(right, buttons, right + refuseWidth, buttons + kButtonHeight), false, 1, false);
		_ui.setText(kRefuse, refuse);
	}

	_yes = kAgree;
	_no = no ? (uint16)kRefuse : (uint16)kAgree;
	centre();
}

bool ask(LaterEngine &engine, const Common::String &text, uint yes, uint no, uint title) {
	if (engine.toolkit().isLatest())
		return LatestQuestionDialog(engine, text, yes, no).run() == LatestQuestionDialog::kAgree;

	return QuestionDialog(engine, text, yes, no, title).run() == 0xfde9;
}

bool ask(LaterEngine &engine, uint text, uint yes, uint no, uint title) {
	return ask(engine, engine.toolkit().message(text), yes, no, title);
}

void tellWebIsGone(LaterEngine &engine) {
	ask(engine, "This was on the web site of the game, which is no longer there.", kMessageOk);
}

void tellNotInDemo(LaterEngine &engine, uint text) {
	static const uint kNotInThisVersion = 156;

	if (engine.toolkit().isLatest())
		ask(engine, "This item is not available in the demo.", kMessageOk);
	else if (!engine.isForWindows())
		ask(engine, kNotInThisVersion, kMessageOk);
	else if (text)
		ask(engine, text, kMessageOk);
}

// The main menu

class MenuDialog : public LaterDialog {
public:
	enum {
		kHelp = 0x3e88,
		kPlay = 0x3e8a,
		kWorkshop,
		kTwoPlayers,
		kTour,
		kSignIn,
		kBuilder,
		kQuit,
		kText,
		kPreferences,
		kDiploma,
		kSwap
	};

	/** With nothing done for this long, it goes and shows something. */
	static const uint kPatience = 0xe10 / 3;
	static const uint kSureToQuit = 113;

	MenuDialog(LaterEngine &engine) : LaterDialog(engine, "MAINMENU", true), _idle(0) {
		_staysUp = true;
		_ui.setPaper(Paper("MAINBUTN.BMP", 4), 3);
		_no = kQuit;

		// It is how to get the whole game that is there in the demo of TIM 2.
		_ui.show(kDiploma, !engine.player().diplomaName.empty() || (engine.isDemo() && !engine.isForWindows()));

		if (_toolkit.isLatest())
			greet(engine.nextGreeting(), 1000);
	}

protected:
	/** All of it the first time, some the second, and no more then. */
	void greet(uint time, uint wait) {
		static const char *const kGreetings[] = {"HELP2901.WAV", "HELP2902.WAV", "HELP2903.WAV"};

		if (time == 0) {
			speak(kGreetings[0], wait);
			speak(kGreetings[1]);
		} else if (time == 1) {
			speak(kGreetings[2], wait);
		}
	}

	void sayAgain() override {
		static const char *const kAgain[][2] = {{"HELP2901.WAV", "HELP2902.WAV"}, {"HELP2903.WAV", nullptr}};
		const char *const *const again = kAgain[_asked++ % 2];

		_engine.hush();

		for (uint i = 0; i < 2 && again[i]; i++)
			_engine.say(again[i], i * 200);
	}

	void press(uint16 id) override {
		if (id == kHelp)
			help(16001);
		else if (id == kSwap)
			tellWebIsGone(_engine);
		else if (id != kQuit || !_toolkit.isLatest() || ask(_engine, kSureToQuit, kMessageYes, kMessageNo))
			finish(id);
	}

	void layOutTall() override {
		static const uint16 kBelow[] = {kQuit, kSignIn, kHelp};

		// The signs are what matters.
		if (_toolkit.isLatest())
			showTall(Common::Rect(36, 4, 330, 508), kBelow, ARRAYSIZE(kBelow));
		else
			LaterDialog::layOutTall();
	}

	void tick() override {
		static const uint kTipsFrom = 100;

		const Input &input = _engine.input();
		const uint16 over = _ui.buttonAt(input.mouse.x, input.mouse.y, true);
		Common::String text;

		if (over)
			text = _engine.description("DESCRIPT.RES", over + kTipsFrom);

		_ui.setText(kText, text);
		_idle = input.mouse != _was || input.down ? 0 : _idle + 1;
		_was = input.mouse;

		if (_idle >= kPatience && _engine.hasTours())
			finish(0);
	}

private:
	uint _idle;
	uint _asked = 0;
	Common::Point _was;
};

/** How to get the whole game, in the demo of TIM 2. */
class OrderDialog : public LaterDialog {
public:
	OrderDialog(LaterEngine &engine) : LaterDialog(engine, "ORDRINFO", true) {
		static const uint16 kDone = 0x84d8, kText = 0x853d;

		_ui.setPaper(Paper("CREDITS.BMP", 0), 3);
		_ui.setText(kText, "~JX" + _toolkit.text("ORDRINFO.RES", 1));
		_yes = _no = kDone;
	}
};

void LaterEngine::runMenu(bool signIn) {
	static const uint kTours = 6;
	static const uint kAboutMenu = 16001;
	static const uint kNoSignIn = 407;
	static const uint kNoBuilder = 408;

	if (signIn && !_hasLoaded)
		showSignIn(*this);

	while (!shouldQuit() && !_tourOver) {
		// A machine that was loaded goes to where it can be changed.
		if (_hasLoaded) {
			showBoard(*this, kModeWorkshop);
			continue;
		}

		playMusic(1000);

		const uint16 choice = MenuDialog(*this).run();

		// In the last one it is asked for only when it matters.
		if (isLatest() && !_signedIn && !isDemo() && (choice == MenuDialog::kPlay || choice == MenuDialog::kWorkshop || choice == MenuDialog::kTwoPlayers ||
										 choice == MenuDialog::kBuilder || choice == MenuDialog::kPreferences) && !showSignIn(*this))
			continue;

		switch (choice) {
		case MenuDialog::kPlay:
			showBoard(*this, kModePlay);
			break;
		case MenuDialog::kWorkshop:
			showBoard(*this, kModeWorkshop);
			break;
		case MenuDialog::kTwoPlayers:
			showBoard(*this, kModeTwoPlayers);
			break;
		case MenuDialog::kTour:
			if (isDemo() && !isForWindows()) {
				tellNotInDemo(*this);
				break;
			}

			if (isDemo() && !isLatest()) {
				showOrderPictures();
				break;
			}

			// The last of them had Windows show a manual there, which is not
			// for reading here.
			if (!hasTours()) {
				showHelp(*this, kAboutMenu);
				break;
			}

			while (const uint tour = _tour ? 0 : showTour(*this))
				showBoard(*this, kModeTour, tour);
			break;
		case MenuDialog::kSignIn:
			if (isDemo()) {
				tellNotInDemo(*this, kNoSignIn);
				break;
			}

			_signedIn = showSignIn(*this) || _signedIn;
			break;
		case MenuDialog::kBuilder:
			if (isDemo()) {
				tellNotInDemo(*this, kNoBuilder);
				break;
			}

			showBoard(*this, kModeBuilder);
			break;
		case MenuDialog::kPreferences:
			showPreferences(*this);
			break;
		case MenuDialog::kDiploma:
			if (isDemo() && !isForWindows())
				OrderDialog(*this).run();
			else
				showDiploma(*this, false);

			break;
		case MenuDialog::kQuit:
			if (isDemo() && isLatest())
				showOrderPictures();

			if (_toolkit->isLatest() || ask(*this, MenuDialog::kSureToQuit, kMessageYes, kMessageNo))
				return;
			break;
		default:
			if (!isOver() && hasTours())
				showBoard(*this, kModeTour, _random.getRandomNumberRng(1, kTours));
			break;
		}
	}
}

// What is on the screens that look like one

bool LaterDialog::drawCredits(Graphics::Surface &dest, const char *where, uint32 since) {
	static const int kFromTop = 20, kFromBottom = 44;
	static const uint kSpeed = 28;
	static const char *const kVersion = "Final version 1.0.0.0";

	const InterfaceItem *const box = _ui.named(where);
	const Common::StringArray &lines = _toolkit.lines("CREDITS.TBT");

	if (!box || lines.empty())
		return false;

	const uint plain = _toolkit.fontNamed("CreditsText.tbf"), picked = _toolkit.fontNamed("CreditsHiLight.tbf");
	const int high = _toolkit.font(plain).getFontHeight() + 4;
	const int gone = (g_system->getMillis() - since) * kSpeed / 1000;
	Graphics::Surface window = dest.getSubArea(box->box);
	Graphics::Surface behind;

	behind.create(window.w, high, window.format);

	int y = window.h / 2 - gone;

	for (uint i = 0; i < lines.size() && y < window.h; i++, y += high) {
		Common::String line = lines[i];

		if (y + high <= 0)
			continue;

		// What comes after a bar is for those who know where to look.
		if (line.contains('|'))
			line = line.substr(0, line.findFirstOf('|'));

		if (line.contains('%'))
			line = kVersion;

		const char kind = line.empty() ? 0 : line[0];
		const bool special = kind == '_' || kind == ':' || kind == '>';

		if (special)
			line.deleteChar(0);

		TextStyle style;
		const Common::Rect area(0, y, window.w, y + high);
		const Common::Rect shown = area.findIntersectingRect(Common::Rect(window.w, window.h));
		const int ink = kind == ':' ? 0x6a006a : kind == '_' ? 0xbd0f32 : 0x1a0065;
		const int wide = _toolkit.font(special ? picked : plain).getStringWidth(line);

		behind.copyRectToSurface(window, 0, 0, shown);
		style.font = special ? picked : plain;
		style.middle = false;

		for (uint k = 0; k < 2; k++) {
			Common::Rect at = area;

			// There is something white behind it.
			if (!k)
				at.translate(-1, 1);

			style.ink = k ? ink : 0xffffff;
			_toolkit.drawText(window, line, at, style);

			if (kind == ':')
				window.fillRect(Common::Rect((window.w - wide) / 2 - 2, at.bottom - 4, (window.w + wide) / 2 + 2, at.bottom - 3).findIntersectingRect(Common::Rect(window.w, window.h)),
								window.format.RGBToColor(style.ink >> 16, style.ink >> 8, style.ink));
		}

		// It fades away on both ends.
		const int part = y < kFromTop ? MAX(y, 0) * 256 / kFromTop : y > window.h - kFromBottom ? (window.h - y) * 256 / kFromBottom : 256;

		for (int row = 0; part < 256 && row < shown.height(); row++) {
			for (int x = 0; x < window.w; x++) {
				byte r, g, b, r2, g2, b2;
				const uint32 now = window.getPixel(x, shown.top + row), before = behind.getPixel(x, row);

				if (now == before)
					continue;

				window.format.colorToRGB(now, r, g, b);
				window.format.colorToRGB(before, r2, g2, b2);
				window.setPixel(x, shown.top + row, window.format.RGBToColor(r2 + (r - r2) * part / 256, g2 + (g - g2) * part / 256, b2 + (b - b2) * part / 256));
			}
		}
	}

	behind.free();

	return gone <= (int)lines.size() * high;
}

// Who is playing

class SignInDialog : public LaterDialog {
public:
	SignInDialog(LaterEngine &engine) : LaterDialog(engine, "SIGNIN", true), _first(0), _chosen(engine.playerIndex()) {
		static const uint kLongest = 20;

		_ui.setPaper(Paper(), 3);

		for (uint i = 0; i < engine.players().size(); i++)
			_names.push_back(engine.players()[i].name);

		_ui.setText(kName, _names[_chosen]);
		edit(kName, kLongest);
		_yes = _no = kDone;

		if (_toolkit.isLatest()) {
			_ui.showNamed("LIGHT_ON", false);
			showCredits(false);
			_no = kBack;
			_first = MAX(0, _chosen - (int)linesIn(kList) + 1);
			return;
		}

		if (_names.size() <= linesIn(kList)) {
			static const int kNarrower = 25;

			_ui.show(kUp, false);
			_ui.show(kDown, false);
			_ui.item(kPlatform)->box.right -= kNarrower;
			_ui.item(kDone)->move(-kNarrower / 2, 0);
			_ui.item(kHelp)->move(-kNarrower / 2, 0);
		} else if (_chosen >= (int)linesIn(kList)) {
			_first = _chosen - linesIn(kList) + 1;
		}
	}

	/** Whether anybody signed in. */
	bool take() {
		const uint16 id = run();

		return id && id != kBack;
	}

protected:
	enum {
		kPlatform = 0x61a9,
		kList,
		kName,
		kUp = 0x61ad,
		kDown,
		kDone,
		kBack,
		kHelp = 0x61b2,
		kCredits,
		kRemove,
		kKnob = 0x61c0,
		kTrack
	};

	void layOutTall() override {
		static const uint16 kBelow[] = {kBack, kDone};

		if (_toolkit.isLatest())
			showTall(Common::Rect(140, 4, 665, 440), kBelow, ARRAYSIZE(kBelow), 45);
		else
			LaterDialog::layOutTall();
	}

	void press(uint16 id) override {
		static const uint kNewPlayer = 174;
		static const uint kNameNeeded = 175;

		if (_crediting) {
			showCredits(false);
			return;
		}

		switch (id) {
		case kCredits:
			showCredits(true);
			break;

		case kRemove:
			remove();
			break;

		case kUp:
			if (_first)
				_first--;
			break;

		case kDown:
			if (_first + linesIn(kList) < _names.size())
				_first++;
			break;

		case kHelp:
			help(25001);
			break;

		case kBack:
			finish(id);
			break;

		default: {
			Common::String name = _ui.item(kName)->text;

			name.trim();

			if (name.empty()) {
				ask(_engine, kNameNeeded, 107);
				break;
			}

			bool known = false;

			for (uint i = 0; i < _names.size(); i++)
				known = known || _names[i].equalsIgnoreCase(name);

			if (known || ask(_engine, kNewPlayer, kMessageYes, kMessageNo)) {
				_engine.signIn(name);
				finish(id);
			}

			break;
		}
		}
	}

	void click(int x, int y) override {
		const int line = lineAt(kList, x, y, _first);

		if (_crediting) {
			showCredits(false);
		} else if (line >= 0 && line < (int)_names.size()) {
			_chosen = line;
			_ui.setText(kName, _names[line]);
		}
	}

	void draw(Graphics::Surface &dest) override {
		if (_crediting && !drawCredits(dest, "CREDITS", _creditsSince))
			showCredits(false);

		if (!_crediting)
			drawList(dest, kList, _names, _first, _chosen, 30);
	}

	void tick() override {
		const int most = (int)_names.size() - (int)linesIn(kList);

		_ui.setKnob(kKnob, kTrack, _first, most);
		_ui.showNamed("GREYED_KNOB", most <= 0);
	}

private:
	/** Contraptions has them where the names are. */
	void showCredits(bool shown) {
		static const char *const kOthers[] = {"LIST_TITLE", "LIST_UNDERSCORE", "ENTRY", "ENTRY_LABEL"};
		static const uint kSection = 1, kSignInTitle = 4;

		for (uint i = 0; i < ARRAYSIZE(kOthers); i++)
			_ui.showNamed(kOthers[i], !shown);

		_ui.showNamed("CREDITS_CLICK_OUT", shown);

		if (InterfaceItem *const title = _ui.named("TITLE"))
			title->setText(_toolkit.message(kSection, kSignInTitle + shown));

		_crediting = shown;
		_creditsSince = g_system->getMillis();
	}

	void remove() {
		static const uint kSection = 1, kSure = 2, kNotThatOne = 3;

		if (_names[_chosen].equalsIgnoreCase(_toolkit.message(6, 0))) {
			ask(_engine, _toolkit.message(kSection, kNotThatOne), 107);
			return;
		}

		if (!ask(_engine, Common::String::format(_toolkit.message(kSection, kSure).c_str(), _names[_chosen].c_str()), kMessageYes, kMessageNo))
			return;

		_engine.removePlayer(_chosen);
		_names.remove_at(_chosen);
		_chosen = MIN<int>(_chosen, _names.size() - 1);
		_first = MIN<uint>(_first, MAX<int>(0, (int)_names.size() - (int)linesIn(kList)));
		_ui.setText(kName, _names[_chosen]);
	}

	bool _crediting = false;
	uint32 _creditsSince = 0;
	Common::StringArray _names;
	uint _first;
	int _chosen;
};

bool showSignIn(LaterEngine &engine) {
	return SignInDialog(engine).take();
}

class PreferencesDialog : public LaterDialog {
public:
	PreferencesDialog(LaterEngine &engine) : LaterDialog(engine, "USERPREF", true) {
		_ui.setPaper(Paper(), 3);
		_yes = _no = kDone;

		for (uint i = 0; i < ARRAYSIZE(kSwitches); i++) {
			if (InterfaceItem *const item = _ui.item(kSwitches[i].id))
				item->on = engine.prefers(kSwitches[i].preference);
		}

		if (InterfaceItem *const item = _ui.item(kSound))
			item->on = engine.player().effects;

		// There is only the one language in the files.
		if (_ui.item(kLanguage)) {
			static const uint16 kLanguages[] = {kLanguage, kLanguage + 1, kLanguage + 2};
			static const uint16 kBelow[] = {kDone, kHelp};
			static const int kShorter = 34;

			for (uint i = 0; i < ARRAYSIZE(kLanguages); i++)
				_ui.show(kLanguages[i], false);

			for (uint i = 0; i < ARRAYSIZE(kBelow); i++)
				_ui.item(kBelow[i])->box.translate(0, -kShorter);

			_ui.item(kWindow)->box.bottom -= kShorter;
		}
	}

protected:
	enum {
		kDone = 0x714a,
		kHelp = 0x7157,
		kSound = 0x7159,
		kWindow = 0x7149,
		kLanguage = 0x715b
	};

	struct Switch {
		uint16 id;
		Preference preference;
	};

	static const Switch kSwitches[4];

	void press(uint16 id) override {
		if (id == kHelp) {
			help(29001);
		} else if (id == kDone) {
			_engine.savePlayers();
			finish(id);
		} else if (id == kSound) {
			_engine.player().effects = _ui.item(id)->on;
		} else {
			for (uint i = 0; i < ARRAYSIZE(kSwitches); i++) {
				if (kSwitches[i].id != id)
					continue;

				if (_ui.item(id)->on)
					_engine.player().preferences |= kSwitches[i].preference;
				else
					_engine.player().preferences &= ~kSwitches[i].preference;
			}
		}
	}
};

const PreferencesDialog::Switch PreferencesDialog::kSwitches[4] = {
	{0x7156, kPrefersAmbient}, {0x714b, kPrefersScenery}, {0x714c, kPrefersBackground}, {0x714e, kPrefersNoInfo}
};

/** Contraptions has them in three parts, and only keeps what is changed if it is told to. */
class LatestPreferencesDialog : public LaterDialog {
public:
	LatestPreferencesDialog(LaterEngine &engine) : LaterDialog(engine, "USERPREF", true), _was(engine.player()),
		_wasMusic(ConfMan.getInt("music_volume")), _wasSound(ConfMan.getInt("sfx_volume")) {
		static const char *const kUnused[] = {
			"PREF_PROCESS", "PM_MIDI", "PM_GREY_KNOB"
		};

		_ui.append("PREFGRAPHICS");
		_ui.append("PREFMUSIC");
		_ui.append("PREFSOUND");

		for (uint i = 0; i < ARRAYSIZE(kUnused); i++)
			_ui.showGroup(kUnused[i], false);

		read("MUSIC.RES", _tunes[0]);
		read("SOUND.RES", _tunes[1]);
		_yes = kApply;
		_no = kBack;

		// It starts at what is heard.
		for (uint i = 0; i < _tunes[0].size(); i++) {
			if (_tunes[0][i].id == _engine.music())
				_chosen[0] = i;
		}

		scroll(0, _chosen[0] - (int)linesIn(kMusicList) + 2);
		turnTo(kMusic);
	}

protected:
	enum {
		kBack = 0x7201,
		kApply,
		kGraphics,
		kSound,
		kMusic,
		kSceneryOn = 0x7210,
		kSceneryOff,
		kTipsOn,
		kTipsOff,
		kInfoOn,
		kInfoOff,
		kSoundOn,
		kSoundOff,
		kMusicOn,
		kMusicOff,
		kPlaySound,
		kSoundList,
		kMusicList,
		kSoundUp = 0x7220,
		kSoundDown,
		kSoundKnob,
		kSoundTrack,
		kMusicUp,
		kMusicDown,
		kMusicKnob,
		kMusicTrack,
		kSoundLouder,
		kSoundSofter,
		kSoundVolumeKnob,
		kSoundVolumeTrack,
		kMusicLouder,
		kMusicSofter,
		kMusicVolumeKnob,
		kMusicVolumeTrack,
		kFullscreenOn,
		kFullscreenOff,
		kVoiceButtons ///< one for each of how loud it can be
	};

	struct Tune {
		uint id;
		Common::String name;
	};

	static const int kVolumes = 8;

	void layOutTall() override {
		static const uint16 kBelow[] = {kBack, kApply};
		static const uint16 kParts[] = {kSound, kMusic, kGraphics};

		showTall(Common::Rect(165, 4, 655, 388), kBelow, ARRAYSIZE(kBelow), 42, kParts, ARRAYSIZE(kParts));

		// Here the sign over the first hardly leans, and the second has none.
		if (const InterfaceItem *const back = _ui.item(kBack))
			_engine.tall().setRound(back->box, TallScreen::kSignMiddle);

		if (const InterfaceItem *const apply = _ui.item(kApply))
			_engine.tall().setRound(apply->box);
	}

	void read(const char *file, Common::Array<Tune> &tunes) {
		const Common::StringArray &lines = _toolkit.lines(file);

		for (uint i = 0; i < lines.size(); i++) {
			Tune tune;

			tune.id = atoi(lines[i].c_str());

			// Some are only there to have another in their place.
			if (!tune.id || lines[i].contains('@'))
				continue;

			tune.name = _engine.description(file, tune.id);
			tunes.push_back(tune);
		}

		Common::sort(tunes.begin(), tunes.end(), [](const Tune &one, const Tune &other) {
			return one.name.compareToIgnoreCase(other.name) < 0;
		});
	}

	void turnTo(uint16 page) {
		_page = page;
		update();
	}

	/** What there is to see of the part that is open. */
	void update() {
		static const struct {
			uint16 page;
			const char *start;
		} kPages[] = {{kGraphics, "PG_"}, {kMusic, "PM_"}, {kSound, "PS_"}};

		const Player &player = _engine.player();

		for (uint i = 0; i < _ui.items().size(); i++) {
			InterfaceItem &item = _ui.items()[i];

			for (uint k = 0; k < ARRAYSIZE(kPages); k++) {
				if (item.name.hasPrefix(kPages[k].start))
					item.hidden = kPages[k].page != _page;
			}
		}

		static const char *const kUnused[] = {"PM_MIDI", "PM_GREY_KNOB"};

		for (uint i = 0; i < ARRAYSIZE(kUnused); i++)
			_ui.showGroup(kUnused[i], false);

		pair(kGraphics, kSceneryOn, (player.preferences & kPrefersScenery) != 0);
		pair(kGraphics, kTipsOn, !(player.preferences & kPrefersNoTips));
		pair(kGraphics, kInfoOn, !(player.preferences & kPrefersNoInfo));
		pair(kGraphics, kFullscreenOn, g_system->getFeatureState(OSystem::kFeatureFullscreenMode));
		pair(kSound, kSoundOn, player.effects);

		for (uint i = 0; i <= kVoiceOff; i++)
			_ui.show(kVoiceButtons + i, _page == kSound && player.voice == i);

		pair(kMusic, kMusicOn, player.music);
		_ui.item(_page)->on = true;

		for (uint16 id = kGraphics; id <= kMusic; id++)
			_ui.item(id)->on = id == _page;

		// It is louder further up.
		if (_page == kSound) {
			_ui.setKnob(kSoundVolumeKnob, kSoundVolumeTrack, kVolumes - volume("sfx_volume"), kVolumes);
			_ui.setKnob(kSoundKnob, kSoundTrack, _first[1], (int)_tunes[1].size() - (int)linesIn(kSoundList));
		} else if (_page == kMusic) {
			_ui.setKnob(kMusicVolumeKnob, kMusicVolumeTrack, kVolumes - volume("music_volume"), kVolumes);
			_ui.setKnob(kMusicKnob, kMusicTrack, _first[0], (int)_tunes[0].size() - (int)linesIn(kMusicList));
		}
	}

	void pair(uint16 page, uint16 first, bool on) {
		_ui.show(first, page == _page && on);
		_ui.show(first + 1, page == _page && !on);
	}

	static int volume(const char *key) {
		return (ConfMan.getInt(key) * kVolumes + Audio::Mixer::kMaxMixerVolume / 2) / Audio::Mixer::kMaxMixerVolume;
	}

	void changeVolume(const char *key, int by) {
		ConfMan.setInt(key, CLIP(volume(key) + by, 0, kVolumes) * Audio::Mixer::kMaxMixerVolume / kVolumes);
		_engine.syncSoundSettings();
	}

	void scroll(uint which, int by) {
		const int most = (int)_tunes[which].size() - (int)linesIn(which ? (uint16)kSoundList : (uint16)kMusicList);

		_first[which] = CLIP<int>((int)_first[which] + by, 0, MAX(0, most));
	}

	void press(uint16 id) override {
		Player &player = _engine.player();

		switch (id) {
		case kGraphics:
		case kSound:
		case kMusic:
			turnTo(id);
			return;
		case kSceneryOn:
		case kSceneryOff:
			player.preferences ^= kPrefersScenery;
			break;
		case kTipsOn:
		case kTipsOff:
			player.preferences ^= kPrefersNoTips;
			break;
		case kInfoOn:
		case kInfoOff:
			player.preferences ^= kPrefersNoInfo;
			break;
		case kFullscreenOn:
		case kFullscreenOff:
			g_system->beginGFXTransaction();
			g_system->setFeatureState(OSystem::kFeatureFullscreenMode, id == kFullscreenOff);
			g_system->endGFXTransaction();
			break;
		case kSoundOn:
		case kSoundOff:
			player.effects = !player.effects;
			break;
		case kVoiceButtons + kVoiceOn:
		case kVoiceButtons + kVoiceMuffled:
		case kVoiceButtons + kVoiceOff:
			player.voice = (VoiceLoudness)((id - kVoiceButtons + 1) % (kVoiceOff + 1));
			_engine.hush();
			break;
		case kMusicOn:
		case kMusicOff:
			player.music = !player.music;
			_engine.playMusic(_engine.music(), true);
			break;
		case kPlaySound:
			if (_chosen[1] < (int)_tunes[1].size() && _chosen[1] >= 0)
				_engine.playSound(_tunes[1][_chosen[1]].id);
			break;
		case kSoundUp:
		case kSoundDown:
			scroll(1, id == kSoundUp ? -1 : 1);
			break;
		case kMusicUp:
		case kMusicDown:
			scroll(0, id == kMusicUp ? -1 : 1);
			break;
		case kSoundLouder:
		case kSoundSofter:
			changeVolume("sfx_volume", id == kSoundLouder ? 1 : -1);
			break;
		case kMusicLouder:
		case kMusicSofter:
			changeVolume("music_volume", id == kMusicLouder ? 1 : -1);
			break;
		case kApply:
			ConfMan.flushToDisk();
			_engine.savePlayers();
			finish(id);
			return;
		default: {
			const bool other = player.music != _was.music;

			player.preferences = _was.preferences;
			player.effects = _was.effects;
			player.voice = _was.voice;
			player.music = _was.music;
			ConfMan.setInt("music_volume", _wasMusic);
			ConfMan.setInt("sfx_volume", _wasSound);
			_engine.syncSoundSettings();

			if (other)
				_engine.playMusic(_engine.music(), true);

			finish(id);
			return;
		}
		}

		update();
	}

	void click(int x, int y) override {
		if (_page == kGraphics)
			return;

		const uint which = _page == kSound;
		const int line = lineAt(which ? kSoundList : kMusicList, x, y, _first[which]);

		if (line < 0 || line >= (int)_tunes[which].size())
			return;

		_chosen[which] = line;

		if (!which)
			_engine.playMusic(_tunes[0][line].id);
	}

	void draw(Graphics::Surface &dest) override {
		if (_page == kGraphics)
			return;

		const uint which = _page == kSound;
		Common::StringArray names;

		for (uint i = 0; i < _tunes[which].size(); i++)
			names.push_back(_tunes[which][i].name);

		drawList(dest, which ? kSoundList : kMusicList, names, _first[which], _chosen[which]);
	}

private:
	const Player _was;
	const int _wasMusic;
	const int _wasSound;
	uint16 _page = kMusic;

	/** The music, and then the other sounds. */
	Common::Array<Tune> _tunes[2];
	uint _first[2] = {0, 0};
	int _chosen[2] = {-1, -1};
};

void showPreferences(LaterEngine &engine) {
	if (engine.toolkit().isLatest()) {
		if (engine.isDemo()) {
			tellNotInDemo(engine);
			return;
		}

		LatestPreferencesDialog(engine).run();
		return;
	}

	PreferencesDialog(engine).run();
}

// Help, and what the parts are

class HelpDialog : public LaterDialog {
public:
	HelpDialog(LaterEngine &engine, const Common::String &text) : LaterDialog(engine, "HELP"), _first(0), _shown(1) {
		static const uint16 kUnused[] = {0x5a47, 0x5a48, 0x5a49, 0x5a4a, 0x5a4b};

		for (uint i = 0; i < ARRAYSIZE(kUnused); i++)
			_ui.show(kUnused[i], false);

		if (const InterfaceItem *const item = _ui.item(kText)) {
			_shown = MAX(1, item->textBox.height() / _toolkit.font(0).getFontHeight());
			_toolkit.breakText(text, item->textBox.width() + 2, 0, _lines);
		}

		_ui.show(kUp, _lines.size() > _shown);
		_ui.show(kDown, _lines.size() > _shown);
		_yes = _no = kDone;
		turnTo(0);
	}

	enum {
		kProfessor = 0x5a42,
		kText,
		kDone = 0x5a4e,
		kUp,
		kDown,
		kAsk
	};

protected:
	void press(uint16 id) override {
		if (id == kUp)
			turnTo(_first > _shown ? _first - _shown : 0);
		else if (id == kDown)
			turnTo(_first + _shown < _lines.size() ? _first + _shown : _first);
		else
			finish(id);
	}

	void tick() override {
		static const uint kLength = 40;

		if (InterfaceItem *const item = _ui.item(kProfessor))
			item->picture = _ticks % kLength;
	}

private:
	void turnTo(uint line) {
		Common::String page;

		_first = line;

		for (uint i = line; i < _lines.size() && i < line + _shown; i++)
			page += _lines[i] + "\\n";

		_ui.setText(kText, page);
	}

	Common::StringArray _lines;
	uint _first;
	uint _shown;
};

bool showHelp(LaterEngine &engine, uint topic) {
	const Common::String text = engine.description("HELP.RES", topic);

	return !text.empty() && HelpDialog(engine, text).run() == HelpDialog::kAsk;
}

bool showButtonHelp(LaterEngine &engine, uint topic) {
	enum {
		kMore = 0x5703
	};

	static const uint kNumberLength = 5;
	static const uint kNothing = 25000;

	Common::String text = engine.description("PROFDIALOG.TBT", topic);

	if (text.empty())
		text = engine.description("PROFDIALOG.TBT", kNothing);

	// Which of the voices says it comes first.
	class ButtonHelpDialog : public SpokenDialog {
	public:
		ButtonHelpDialog(LaterEngine &e, const Common::String &t) : SpokenDialog(e, "BUTTONHELP", t.size() > kNumberLength ? t.substr(kNumberLength) : t) {
			speak(Common::String::format("HELP%04d.WAV", atoi(t.c_str())), 1000);
			_yes = kMore;
			_no = kMore + 1;
		}
	};

	return ButtonHelpDialog(engine, text).run() == kMore;
}

uint buttonHelpAt(LaterEngine &engine, const Interface &ui, uint mode, int x, int y) {
	static const uint kModes = 100000;

	for (uint i = 0; i < ui.items().size(); i++) {
		const InterfaceItem &item = ui.items()[i];

		if (item.hidden || item.tip <= 0 || !item.box.contains(x, y))
			continue;

		if (!engine.description("PROFDIALOG.TBT", mode * kModes + item.tip).empty())
			return mode * kModes + item.tip;

		if (!engine.description("PROFDIALOG.TBT", item.tip).empty())
			return item.tip;
	}

	return 0;
}

/** It goes on from one page to the next, some of which show what they are about. */
class IntroductionDialog : public SpokenDialog {
public:
	IntroductionDialog(LaterEngine &engine, uint category) : SpokenDialog(engine, "INTRO") {
		const Common::StringArray &lines = _toolkit.lines("PROFINTRO.TBT");

		for (uint i = 0, sections = 0; i < lines.size(); i++) {
			if (lines[i].hasPrefix("#"))
				sections++;
			else if (sections == category + 1 && !lines[i].empty() && Common::isDigit(lines[i][0]))
				_pages.push_back(lines[i]);
		}

		_yes = kNext;
		_no = kDone;
		turn(0);
	}

	bool hasPages() const { return !_pages.empty(); }

protected:
	enum {
		kNext = 0x5703,
		kBack,
		kDone,
		kIcon
	};

	void press(uint16 id) override {
		if (id == kNext && _page + 1 < _pages.size())
			turn(_page + 1);
		else if (id == kBack && _page)
			turn(_page - 1);
		else if (id == kNext || id == kDone)
			finish(id);
		else if (id != kBack)
			SpokenDialog::press(id);
	}

	void sayAgain() override {
		_engine.hush();

		for (uint i = 0; i < _said.size(); i++)
			_engine.say(_said[i]);
	}

	void draw(Graphics::Surface &dest) override {
		static const uint kSide = 36, kEach = 100;

		const InterfaceItem *const box = _ui.item(kIcon);
		const Animation *const art = _toolkit.animation("HANDLES.ANM");

		if (!box || !art)
			return;

		int x = box->box.left + (box->box.width() - (int)(_icons.size() * kSide)) / 2;

		// They go through what they do on the board when they are pointed at.
		for (uint i = 0; i < _icons.size(); i++, x += kSide) {
			const int start = art->startOf(_icons[i]);
			uint length = 1;

			while (start + length < art->length() && !art->sequenceAt(start + length))
				length++;

			_toolkit.renderer().drawAnimation(dest, *art, art->frameFor(start + g_system->getMillis() / kEach % length), x, box->box.top + (box->box.height() - (int)kSide) / 2);
		}
	}

private:
	/** Each page has the voices that say it, and then the pictures it shows. */
	void turn(uint page) {
		if (page >= _pages.size())
			return;

		const char *text = _pages[page].c_str();

		_page = page;
		_said.clear();
		_icons.clear();

		for (; Common::isDigit(text[0]) && Common::isDigit(text[1]) && Common::isDigit(text[2]) && text[3] == ' '; text += 4)
			_said.push_back(Common::String::format("HELP2%03d.WAV", atoi(text)));

		for (; text[0] == '!' && Common::isDigit(text[1]) && Common::isDigit(text[2]) && text[3] == ' '; text += 4)
			_icons.push_back(atoi(text + 1));

		setText(text);
		_ui.showNamed("BACK_GRAY", !page);
		_ui.showNamed("BACK", page != 0);
		_ui.showNamed("NEXT_GRAY", false);
		sayAgain();
	}

	Common::StringArray _pages;
	Common::StringArray _said;
	Common::Array<uint> _icons;
	uint _page = 0;
};

void showIntroduction(LaterEngine &engine, uint category) {
	IntroductionDialog dialog(engine, category);

	if (dialog.hasPages())
		dialog.run();

	engine.hush();
}

class InfoDialog : public LaterDialog {
public:
	InfoDialog(LaterEngine &engine, uint16 type) : LaterDialog(engine, "INFO"), _first(0) {
		const Common::StringArray &lines = _toolkit.lines("INFO.RES");

		_animation = _toolkit.animation(Common::String::format(_toolkit.isLatest() ? "INFOPART%u.TBA" : "INFO%u.ANM", type));
		_yes = _no = kDone;

		for (uint i = 0; i < lines.size(); i++) {
			const size_t title = lines[i].findFirstOf('\t');

			if (title == Common::String::npos || atoi(lines[i].c_str()) != type)
				continue;

			const size_t text = lines[i].findFirstOf('\t', title + 1);

			if (text == Common::String::npos)
				continue;

			_ui.setText(kTitle, lines[i].substr(title + 1, text - title - 1));
			_text = lines[i].substr(text + 1);
			break;
		}

		InterfaceItem *const box = _ui.item(kText);
		InterfaceItem *const back = _ui.item(kTextBox);

		if (box && _toolkit.isLatest()) {
			_font = box->font;
			_shown = MAX(1, box->box.height() / _toolkit.font(_font).getFontHeight());
			_toolkit.breakText(_text, box->box.width(), _font, _lines);
			_ui.show(kText, false);
			return;
		}

		if (!box || !back)
			return;

		_shown = MAX(1, box->box.height() / _toolkit.font(0).getFontHeight());
		_toolkit.breakText(_text, box->box.width(), 0, _lines);
		_ui.show(kText, false);

		if (_lines.size() <= _shown) {
			_ui.show(kUp, false);
			_ui.show(kDown, false);
		} else {
			box->box.right -= 27;
			back->box.right -= 27;
			_lines.clear();
			_toolkit.breakText(_text, box->box.width(), 0, _lines);
		}
	}

protected:
	enum {
		kDone = 0x55f5,
		kTextBox = 0x55f7,
		kPart = 0x55fa,
		kTitle,
		kDown,
		kUp,
		kText,
		kKnob = 0x5601,
		kTrack
	};

	void press(uint16 id) override {
		if (id == kUp)
			_first -= _first > 0;
		else if (id == kDown)
			_first += _first + _shown < _lines.size();
		else
			finish(id);
	}

	void draw(Graphics::Surface &dest) override {
		const Common::Rect box = _ui.item(kText)->box;
		const int height = _toolkit.font(_font).getFontHeight();

		_ui.setKnob(kKnob, kTrack, _first, (int)_lines.size() - (int)_shown);

		for (uint i = 0; i < _shown && _first + i < _lines.size(); i++) {
			TextStyle style;

			style.align = TextStyle::kLeft;
			style.middle = false;
			style.font = _font;
			_toolkit.drawText(dest, _lines[_first + i], Common::Rect(box.left, box.top + i * height, box.right + 1, box.top + (i + 1) * height), style);
		}

		if (_animation)
			drawInBox(dest, kPart, *_animation, _ticks);
	}

private:
	const Animation *_animation;
	Common::String _text;
	Common::StringArray _lines;
	uint _first;
	uint _shown = 0;
	uint _font = 0;
};

void showInfo(LaterEngine &engine, uint16 type) {
	InfoDialog(engine, type).run();
}

// The music, and other noises

class MusicDialog : public LaterDialog {
public:
	MusicDialog(LaterEngine &engine, uint music) : LaterDialog(engine, "MUSICBOX"), _tune(0), _noise(0), _wait(0) {
		read("MUSIC.RES", _tunes);
		read("SOUND.RES", _noises);

		for (uint i = 0; i < _tunes.size(); i++) {
			if (_tunes[i].id == music)
				_tune = i;
		}

		_yes = _no = kDone;
		_ui.item(kMusicSwitch)->on = engine.player().music;
		_ui.item(kSoundSwitch)->on = engine.player().effects;
		update();
	}

	uint music() const { return _tunes.empty() ? 1000 : _tunes[_tune].id; }

protected:
	enum {
		kPlayMusic = 0x3a9a,
		kMusicSwitch,
		kNextMusic,
		kLastMusic,
		kMusicTitle,
		kSoundSwitch = 0x3aa1,
		kNextSound,
		kLastSound,
		kSoundTitle,
		kLouder = 0x3aa6,
		kSofter,
		kDone = 0x3aa9,
		kSpeaker,
		kHelp,
		kPlaySound
	};

	struct Tune {
		uint id;
		Common::String name;
	};

	static const uint kVolumes = 6;

	void read(const char *file, Common::Array<Tune> &tunes) {
		const Common::StringArray &lines = _toolkit.lines(file);

		for (uint i = 0; i < lines.size(); i++) {
			const size_t space = lines[i].findFirstOf(' ');
			Tune tune;

			tune.id = atoi(lines[i].c_str());

			if (!tune.id || space == Common::String::npos)
				continue;

			tune.name = lines[i].substr(space + 1);
			tunes.push_back(tune);
		}
	}

	uint volume() const { return (ConfMan.getInt("music_volume") * kVolumes + Audio::Mixer::kMaxMixerVolume / 2) / Audio::Mixer::kMaxMixerVolume; }

	void setVolume(int to) {
		const int level = CLIP<int>(to, 0, kVolumes) * Audio::Mixer::kMaxMixerVolume / kVolumes;

		ConfMan.setInt("music_volume", level);
		ConfMan.setInt("sfx_volume", level);
		_engine.syncSoundSettings();
	}

	void update() {
		if (!_tunes.empty())
			_ui.setText(kMusicTitle, "~C15" + _tunes[_tune].name);

		if (!_noises.empty())
			_ui.setText(kSoundTitle, "~C15" + _noises[_noise].name);

		_ui.item(kSpeaker)->picture = MIN(volume(), kVolumes);
	}

	void press(uint16 id) override {
		switch (id) {
		case kPlayMusic:
			_engine.playMusic(music(), true);
			break;
		case kMusicSwitch:
			_engine.player().music = _ui.item(id)->on;
			_engine.playMusic(music(), true);
			break;
		case kNextMusic:
		case kLastMusic:
			if (!_tunes.empty())
				_tune = (_tune + (id == kNextMusic ? _tunes.size() - 1 : 1)) % _tunes.size();
			_wait = 5;
			break;
		case kSoundSwitch:
			_engine.player().effects = _ui.item(id)->on;
			break;
		case kNextSound:
		case kLastSound:
			if (!_noises.empty())
				_noise = (_noise + (id == kNextSound ? _noises.size() - 1 : 1)) % _noises.size();
			break;
		case kPlaySound:
			if (!_noises.empty())
				_engine.playSound(_noises[_noise].id);
			break;
		case kLouder:
			setVolume(volume() + 1);
			break;
		case kSofter:
			setVolume((int)volume() - 1);
			break;
		case kHelp:
			help(15000);
			break;
		default:
			finish(id);
			break;
		}

		update();
	}

	void tick() override {
		// It is not to be started for each of those that go by.
		if (_wait && !--_wait)
			_engine.playMusic(music());
	}

private:
	Common::Array<Tune> _tunes;
	Common::Array<Tune> _noises;
	uint _tune;
	uint _noise;
	uint _wait;
};

void showMusic(LaterEngine &engine, Level *level, bool &changed) {
	MusicDialog dialog(engine, engine.music());

	dialog.run();
	engine.playMusic(dialog.music());
	engine.savePlayers();

	if (level && level->music() != dialog.music()) {
		level->setMusic(dialog.music());
		changed = true;
	}
}

// Gravity, and how thick the air is

class GravityDialog : public LaterDialog {
public:
	GravityDialog(LaterEngine &engine, Level &level, bool mayChange) : LaterDialog(engine, "GRAVITY"), _mayChange(mayChange), _color(level.backgroundColor()), _dragged(-1), _grabbed(0) {
		_yes = _no = kDone;
		_values[0] = level.gravity();
		_values[1] = level.airPressure();

		for (uint i = 0; i < 2; i++)
			place(i);
	}

	int value(uint which) const { return _values[which]; }
	uint32 color() const { return _color; }

protected:
	enum {
		kDone = 0x4657,
		kHelp = 0x465a,
		kWindow,
		kLastColor,
		kNextColor,
		kMoreGravity = 0x4660
	};

	/** Gravity, and then the air. */
	static const uint16 kSliders[2];
	static const uint16 kKnobs[2];
	static const int kMost[2];

	void place(uint which) {
		const Common::Rect slider = _ui.item(kSliders[which])->box;
		InterfaceItem *const knob = _ui.item(kKnobs[which]);
		const int room = slider.height() - knob->box.height();

		knob->hidden = false;

		// There is none at the bottom.
		knob->box.moveTo(knob->box.left, slider.top + room - CLIP(_values[which], 0, kMost[which]) * room / kMost[which]);
	}

	bool refuse() {
		static const uint kNotHere = 137;

		if (!_mayChange)
			ask(_engine, kNotHere, 107);

		return !_mayChange;
	}

	void press(uint16 id) override {
		static const int kColors = 16;

		if (id == kHelp)
			help(18000);
		else if (id == kDone)
			finish(id);
		else if (id >= kMoreGravity && id < kMoreGravity + 4) {
			// The knobs can also be moved a step at a time.
			static const int kSteps = 16;
			const uint which = (id - kMoreGravity) / 2;
			const int by = kMost[which] / kSteps;

			if (!refuse()) {
				_values[which] = CLIP(_values[which] + ((id - kMoreGravity) % 2 ? -by : by), 0, kMost[which]);
				place(which);
			}
		} else if (!refuse()) {
			if (_engine.isLatest())
				_color = otherColor(id == kNextColor);
			else
				_color = (_color + (id == kNextColor ? 1 : kColors - 1)) % kColors;
		}
	}

	/** Contraptions has more of them, which are not in its palette. */
	uint32 otherColor(bool next) const {
		static const uint32 kMixed[] = {
			0xb700b7, 0x870087, 0x9f00ff, 0x9b00e7, 0x8300cf, 0x0000ef, 0x4343ff, 0x836bb7, 0x70e7ff, 0x9fb3eb,
			0x9bdbff, 0xbfe3ff, 0x63ab63, 0x6bd38b, 0x00a300, 0x00d700, 0x00ff00, 0x83ff7f, 0x5b6f4f, 0x5bbb00,
			0x6bdb00, 0x7bf300, 0xcfff93, 0xffff7f, 0xf3f300, 0xf3d700, 0xd7a37b, 0xf3b300, 0xffb311, 0xcb0000,
			0xa30000, 0x935f3f, 0x9f009f, 0x000000, 0x737373, 0xbf9787, 0xc3c3c3, 0xdfdfe1, 0xffffff
		};
		static const uint kUsualOne = 8;

		uint at = kUsualOne;

		for (uint i = 0; i < ARRAYSIZE(kMixed); i++) {
			if (mixed(kMixed[i]) == _color)
				at = i;
		}

		return mixed(kMixed[(at + (next ? 1 : ARRAYSIZE(kMixed) - 1)) % ARRAYSIZE(kMixed)]);
	}

	static uint32 mixed(uint32 color) {
		return Level::kMixedColor | (color >> 9 & 0x7c00) | (color >> 6 & 0x3e0) | (color >> 3 & 31);
	}

	void click(int x, int y) override {
		for (uint i = 0; i < 2; i++) {
			const Common::Rect knob = _ui.item(kKnobs[i])->box;

			if (!knob.contains(x, y) && !_ui.item(kSliders[i])->box.contains(x, y))
				continue;

			if (refuse())
				return;

			_dragged = i;
			_grabbed = knob.contains(x, y) ? y - knob.top : knob.height() / 2;
		}
	}

	void tick() override {
		if (_dragged < 0)
			return;

		if (!_engine.input().down && !_engine.input().released) {
			_dragged = -1;
			return;
		}

		const Common::Rect slider = _ui.item(kSliders[_dragged])->box;
		const int room = slider.height() - _ui.item(kKnobs[_dragged])->box.height();
		const int down = CLIP(_engine.input().mouse.y - _grabbed - slider.top, 0, room);

		_values[_dragged] = (room - down) * kMost[_dragged] / room;
		place(_dragged);
	}

	void draw(Graphics::Surface &dest) override {
		Common::Rect window = _ui.item(kWindow)->box;

		if (!_engine.isLatest())
			window.grow(-5);

		dest.fillRect(window, _toolkit.boardColor(dest, _color));
	}

private:
	bool _mayChange;
	int _values[2];
	uint32 _color;
	int _dragged;
	int _grabbed;
};

const uint16 GravityDialog::kSliders[2] = {0x4654, 0x4653};
const uint16 GravityDialog::kKnobs[2] = {0x4656, 0x4655};
const int GravityDialog::kMost[2] = {0x200, 0x80};

void showGravity(LaterEngine &engine, Level &level, bool &changed) {
	GravityDialog dialog(engine, level, true);

	dialog.run();

	if (dialog.value(0) == level.gravity() && dialog.value(1) == level.airPressure() && dialog.color() == level.backgroundColor())
		return;

	level.setGravity(dialog.value(0));
	level.setAirPressure(dialog.value(1));
	level.setBackgroundColor(dialog.color());
	changed = true;
}

// Before and after a puzzle

class CardDialog : public SpokenDialog {
public:
	CardDialog(LaterEngine &engine, uint category, uint number, const Common::String &title, const Common::String &goal, const Common::String &voice) : SpokenDialog(engine, "PUZZDISP") {
		static const uint16 kName = 0x84d1, kNumber = 0x84d2, kTitle = 0x84d3, kDone = 0x84d4, kFirst = 0x84d5;

		if (!voice.empty())
			speak(voice, 1000);

		_yes = _no = kDone;

		// Even More Contraptions has only the goal.
		if (_toolkit.isLatest() && !_ui.named("TYPE")) {
			_ui.item(kTitle)->id = kSpoken;
			setText(goal);
			return;
		}

		for (uint i = 0; i <= kHomeMadePuzzles; i++)
			_ui.show(kFirst + i, i == category);

		if (InterfaceItem *const name = _ui.item(kName))
			name->look = 30000 + 1000 + 48 + category;

		if (_toolkit.isLatest())
			_ui.setText(kNumber, _toolkit.message(6, 3 + category) + Common::String::format(" # %u", number));
		else
			_ui.setText(kNumber, _toolkit.message(64) + Common::String::format(" %u", number));
		_ui.show(kNumber, category != kHomeMadePuzzles);
		_ui.setText(kTitle, title);

		if (InterfaceItem *const item = _ui.item(kNumber)) {
			item->textX = -1;
			item->textY = 3;
		}

		if (InterfaceItem *const item = _ui.item(kTitle))
			item->textX = 2;
	}
};

void showPuzzleCard(LaterEngine &engine, uint category, uint number, const Common::String &title, const Common::String &goal, const Common::String &voice) {
	CardDialog(engine, category, number, title, goal, voice).run();
}

class SolvedDialog : public LaterDialog {
public:
	SolvedDialog(LaterEngine &engine) : LaterDialog(engine, "PUZZSOLV") {
		_yes = kPlayNext;
		_no = kPlaySame;
	}
};

SolvedChoice showSolved(LaterEngine &engine) {
	const uint16 choice = SolvedDialog(engine).run();

	return choice ? (SolvedChoice)choice : kPlaySame;
}

class CategoryDialog : public SpokenDialog {
public:
	CategoryDialog(LaterEngine &engine, uint category) : SpokenDialog(engine, "BINSOLVE") {
		static const uint16 kGoldCup = 0x7d12, kSilverCup = 0x7d13, kFirst = 0x7d14, kAll = 5;

		for (uint i = 0; i <= kAll; i++)
			_ui.show(kFirst + i, i == category);

		_ui.show(kGoldCup, category == kAll);
		_ui.show(kSilverCup, category != kAll);
		_ui.setText(kText, _toolkit.text("BINSOLVE.RES", category + 1));

		if (_toolkit.isLatest()) {
			setText(_toolkit.text("BINSOLVE.RES", category + 1));
			speak(Common::String::format("HELP3%03u.WAV", category + 1), 1000);
		}

		_animation = _toolkit.isLatest() ? nullptr : _toolkit.animation("PROFESR2.ANM");
		_yes = _no = 0x7d08;
	}

protected:
	static const uint16 kText = 0x7d07;

	void draw(Graphics::Surface &dest) override {
		static const uint kFrom = 41;

		if (_animation)
			drawInBox(dest, 0x7d6a, *_animation, kFrom + _ticks % (_animation->length() - kFrom));
	}

private:
	const Animation *_animation;
};

void showCategorySolved(LaterEngine &engine, uint category) {
	// The last demo goes on without a word.
	if (engine.isDemo() && engine.toolkit().isLatest())
		return;

	CategoryDialog(engine, category).run();
}

// Which puzzle to play

class CategoriesDialog : public LaterDialog {
public:
	enum {
		kCancel = 0x659a,
		kHelp,
		kEasy = 0x659d,
		kTutorial = 0x65a1,
		kTwoPlayers,
		kHomeMade
	};

	CategoriesDialog(LaterEngine &engine) : LaterDialog(engine, "DOSBIN") {
		_no = kCancel;
		_ui.move(0, 15);
	}

	static uint categoryFor(uint16 id) {
		switch (id) {
		case kTutorial:
			return kTutorialPuzzles;
		case kTwoPlayers:
			return kTwoPlayerPuzzles;
		case kHomeMade:
			return kHomeMadePuzzles;
		default:
			return kEasyPuzzles + id - kEasy;
		}
	}

protected:
	void press(uint16 id) override {
		if (id == kHelp)
			help(26000);
		else
			finish(id);
	}
};

class PuzzlesDialog : public LaterDialog {
public:
	enum {
		kWindow = 0x32c9,
		kCancel = 0x32ca,
		kList = 0x32cc,
		kDown = 0x32d4,
		kUp,
		kHelp = 0x32e2,
		kBinTitle,
		kBin
	};

	static const uint16 kLoad = 0x32df;
	static const uint16 kRedButton = 0x32e6, kTypesList = 0x32e7;

	PuzzlesDialog(LaterEngine &engine, uint category) : LaterDialog(engine, "DOSBOX", engine.toolkit().isLatest()), _first(0), _chosen(-1) {
		if (_toolkit.isLatest()) {
			_yes = kLoad;
			_no = kCancel;

			for (uint i = 0; i < kTypes; i++)
				_types.push_back(_toolkit.message(kNamesSection, kFirstType + i));

			if (InterfaceItem *const types = _ui.item(kTypesList))
				types->textFlags = TextStyle::kCentered;

			setCategory(category);

			turnTo(kPuzzles);
			return;
		}

		static const uint16 kUnused[] = {0x32da, 0x32db, 0x32dc, 0x32dd, 0x32e0};
		static const uint kFirstTitle = 48;

		for (uint i = 0; i < ARRAYSIZE(kUnused); i++)
			_ui.show(kUnused[i], false);

		// There is no use for looking into other folders, nor for names to
		// save by.
		static const int kShorter = 46;
		static const int kNarrower = 38;
		static const int kLeft = 62;
		static const int kTop = 81;
		static const uint16 kBelow[] = {kLoad, kCancel};
		static const uint16 kBeside[] = {kLoad, kCancel, kUp, kDown, kHelp, kBin};

		if (const InterfaceItem *const name = _ui.item(0x32da))
			_ui.item(kList)->box.bottom = name->box.bottom;

		_ui.item(kList)->box.bottom -= kShorter;
		_ui.item(kWindow)->box.bottom -= kShorter;

		for (uint i = 0; i < ARRAYSIZE(kBelow); i++)
			_ui.item(kBelow[i])->box.translate(0, -kShorter);

		// The names of those that come with the game are shorter.
		if (category != kHomeMadePuzzles) {
			_ui.item(kList)->box.right -= kNarrower;
			_ui.item(kBinTitle)->box.right -= kNarrower;
			_ui.item(kWindow)->box.right -= kNarrower;

			for (uint i = 0; i < ARRAYSIZE(kBeside); i++)
				_ui.item(kBeside[i])->box.translate(-kNarrower, 0);
		}

		_yes = kLoad;
		_no = kCancel;
		_ui.move(kLeft - _ui.bounds().left, kTop - _ui.bounds().top);
		setCategory(category);
		_ui.item(kBinTitle)->look = 21000 + kFirstTitle + category;
	}

	uint category() const { return _category; }
	int chosen() const { return _chosen >= 0 && _chosen < (int)_slots.size() ? _slots[_chosen] : -1; }

protected:
	void layOutTall() override {
		static const uint16 kBelow[] = {kCancel, kBin, kLoad};

		if (_toolkit.isLatest())
			showTall(Common::Rect(165, 8, 665, 425), kBelow, ARRAYSIZE(kBelow));
		else
			LaterDialog::layOutTall();
	}

	void setCategory(uint category) {
		_category = category;
		_titles.clear();
		_slots.clear();
		_states.clear();
		_first = 0;

		if (InterfaceItem *const title = _toolkit.isLatest() ? _ui.named("TITLE") : nullptr)
			title->setText(Common::String::format("%s Contraptions", _types[category].c_str()));

		if (category == kHomeMadePuzzles) {
			const SaveStateList saves = _engine.getMetaEngine()->listSaves(ConfMan.getActiveDomainName().c_str());

			for (uint i = 0; i < saves.size(); i++) {
				if (saves[i].getSaveSlot() == _engine.getAutosaveSlot())
					continue;

				Common::String name = Common::convertFromU32String(saves[i].getDescription(), Common::kISO8859_1);

				_titles.push_back(_toolkit.isLatest() ? " \t \t" + name : name);
				_slots.push_back(saves[i].getSaveSlot());
				_states.push_back(kPuzzleNew);
			}

			_chosen = _slots.empty() ? -1 : 0;
			return;
		}

		const uint first = _engine.firstPuzzle(category);

		for (uint i = first; i < _engine.firstPuzzle(category + 1); i++) {
			Level level;

			_engine.loadPuzzle(i, level);
			_titles.push_back(Common::String::format(_toolkit.isLatest() ? " \t%u. \t%s" : "%u. %s", i - first + 1, level.title().c_str()));
			_slots.push_back(i);
			_states.push_back(_engine.player().puzzles[i]);
		}

		_chosen = CLIP<int>(_engine.player().puzzle, first, _engine.firstPuzzle(category + 1) - 1) - first;
		_first = CLIP<int>(_chosen - (int)linesIn(kList) / 2, 0, MAX<int>(0, (int)_titles.size() - (int)linesIn(kList)));
	}

	void press(uint16 id) override {
		static const uint kNothingChosen = 0;
		const uint step = _toolkit.isLatest() ? 1 : linesIn(kList);

		// Anything at all takes the credits away.
		if (_shows == kCredits) {
			turnTo(kPuzzles);
			return;
		}

		switch (id) {
		case kRedButton:
			turnTo(kCredits);
			break;
		case kBin:
			if (_toolkit.isLatest())
				turnTo(kTypeList);
			else
				finish(id);
			break;
		case kCancel:
			// From there it is only back to where it was.
			if (_shows == kTypeList)
				turnTo(kPuzzles);
			else
				finish(id);
			break;
		case kUp:
			_first -= MIN(_first, step);
			break;
		case kDown:
			if (_titles.size() > linesIn(kList))
				_first = MIN<uint>(_first + step, _titles.size() - linesIn(kList));

			break;
		case kHelp:
			help(13000);
			break;
		case kLoad:
			if (chosen() >= (int)kNothingChosen)
				finish(id);
			break;
		default:
			finish(id);
			break;
		}
	}

	bool key(const Common::KeyState &key) override {
		int to = _chosen;

		switch (key.keycode) {
		case Common::KEYCODE_UP:
			to--;
			break;
		case Common::KEYCODE_DOWN:
			to++;
			break;
		case Common::KEYCODE_PAGEUP:
			to -= linesIn(kList);
			break;
		case Common::KEYCODE_PAGEDOWN:
			to += linesIn(kList);
			break;
		default:
			return false;
		}

		if (!_titles.empty()) {
			_chosen = CLIP<int>(to, 0, _titles.size() - 1);
			_first = CLIP<int>(_first, MAX<int>(0, _chosen - (int)linesIn(kList) + 1), _chosen);
		}

		return true;
	}

	void click(int x, int y) override {
		if (_shows == kCredits) {
			turnTo(kPuzzles);
			return;
		}

		if (_shows == kTypeList) {
			const int type = lineAt(kTypesList, x, y, 0);

			if (type >= 0 && type < (int)_types.size()) {
				setCategory(type);
				turnTo(kPuzzles);
			}

			return;
		}

		const int line = lineAt(kList, x, y, _first);
		const uint32 now = g_system->getMillis();

		if (line < 0 || line >= (int)_titles.size())
			return;

		if (line == _chosen && now - _clicked < 500)
			finish(kLoad);

		_chosen = line;
		_clicked = now;
	}

	void tick() override {
		static const uint16 kKnob = 0x32f0, kTrack = 0x32f1;
		const int most = (int)_titles.size() - (int)linesIn(kList);

		if (_shows != kTypeList)
			_ui.setKnob(kKnob, kTrack, _first, most);

		_ui.showNamed("KNOB_MASK", most <= 0 && _shows != kTypeList);

		if (_toolkit.isLatest())
			moveParts();
	}

	void draw(Graphics::Surface &dest) override {
		static const int kUnlit = 35;
		static const int kLit = 36;
		static const int kIndent = 54;

		if (_toolkit.isLatest()) {
			drawLatest(dest);
			return;
		}

		const Common::Rect box = _ui.item(kList)->box;
		const int height = _toolkit.font(0).getFontHeight() + 2;
		const Animation *const art = _toolkit.animation("BUTTONS.ANM");

		drawList(dest, kList, _titles, _first, _chosen, kIndent);

		for (uint i = 0; art && _category != kHomeMadePuzzles && i < linesIn(kList) && _first + i < _states.size(); i++) {
			const int start = art->startOf(_states[_first + i] == kPuzzleSolved ? kLit : kUnlit);

			const AnimationFrame *const frame = art->frame(art->frameFor(start));

			if (frame)
				_toolkit.renderer().drawAnimation(dest, *art, art->frameFor(start), box.left + 20 - frame->x, box.top + 6 - frame->y + i * height);
		}
	}

private:
	static const uint kTypes = kHomeMadePuzzles + 1;
	static const uint kNamesSection = 6, kFirstType = 3;

	/** What there is on the screen of Contraptions. */
	enum Shows {
		kPuzzles,
		kTypeList,
		kCredits
	};

	void turnTo(Shows shows) {
		static const char *const kWithPuzzles[] = {"LOAD", "TYPE", "SCROLLBAR", "GEARS"};
		static const char *const kUnusedParts[] = {"ADVANCED", "DUAL_TYPE", "TRAP_DUAL_CONTRACT"};

		_shows = shows;
		_creditsSince = g_system->getMillis();

		for (uint i = 0; i < ARRAYSIZE(kWithPuzzles); i++)
			_ui.showNamed(kWithPuzzles[i], shows != kTypeList);

		for (uint i = 0; i < ARRAYSIZE(kUnusedParts); i++)
			_ui.showNamed(kUnusedParts[i], false);

		_ui.showNamed("TITLE", shows != kTypeList);
		_ui.showNamed("TYPE_LABEL", shows == kTypeList);

		if (shows == kCredits) {
			_ui.named("TITLE")->setText(_toolkit.message(1, 5));
		} else if (shows == kPuzzles) {
			_ui.named("TITLE")->setText(Common::String::format("%s Contraptions", _types[_category].c_str()));
		}
	}

	/** Things come out and go in as it goes from one to the other. */
	void moveParts() {
		static const char *const kMoving[] = {"GEARS_RETRACT", "LOAD_RETRACT", "TRAP_CONTRACT"};
		static const uint kLongest = 24;

		if (_shows == kTypeList)
			_out = MIN(_out + 1, kLongest - 1);
		else if (_out)
			_out--;

		for (uint i = 0; i < ARRAYSIZE(kMoving); i++) {
			if (InterfaceItem *const item = _ui.named(kMoving[i]))
				item->picture = MIN<uint>(_out, _ui.pictureCount(*item) - 1);
		}

		// That is where the button comes out.
		if (InterfaceItem *const item = _ui.named("TRAP_CONTRACT"))
			item->picture = _ui.pictureCount(*item) - 1 - item->picture;
	}

	void drawLatest(Graphics::Surface &dest) {
		if (_shows == kTypeList) {
			drawList(dest, kTypesList, _types, 0, _category);
			return;
		}

		if (_shows == kCredits) {
			if (!drawCredits(dest, "CREDITS_WINDOW", _creditsSince))
				turnTo(kPuzzles);

			return;
		}

		drawList(dest, kList, _titles, _first, _chosen);

		const InterfaceItem &list = *_ui.item(kList);
		const Animation *const art = _toolkit.animation("CSICONS.TBA");

		for (uint i = 0; art && _category != kHomeMadePuzzles && i < linesIn(kList) && _first + i < _states.size(); i++)
			_toolkit.renderer().drawAnimation(dest, *art, art->frameFor(_states[_first + i] == kPuzzleSolved), list.box.left, list.box.top + i * lineHeight(list));
	}

	Shows _shows = kPuzzles;
	uint _out = 0;
	uint32 _creditsSince = 0;
	Common::StringArray _types;
	uint _category;
	Common::StringArray _titles;
	Common::Array<int> _slots;
	Common::Array<byte> _states;
	uint _first;
	int _chosen;
	uint32 _clicked = 0;
};

/**
 * How a machine used to be saved. It is only for the guided tours to show, and
 * there is nothing kept of what is saved with it.
 */
class SaveDialog : public LaterDialog {
public:
	SaveDialog(LaterEngine &engine) : LaterDialog(engine, "DOSBOX") {
		static const uint16 kSaveLook = 31041;
		static const uint16 kHomeMadeLook = 21000 + 48 + kHomeMadePuzzles;
		static const uint kLongest = 40;
		static const int kLeft = 43;
		static const int kTop = 58;

		_ui.item(kSave)->look = kSaveLook;
		_ui.item(kBinTitle)->look = kHomeMadeLook;
		_ui.item(kFile)->ownText = true;
		_ui.setText(kFile, "");
		_ui.setText(kTitle, "");
		edit(kTitle, kLongest);
		_ui.move(kLeft - _ui.bounds().left, kTop - _ui.bounds().top);
		_yes = kSave;
		_no = kCancel;
	}

	bool take() { return run() == kSave; }

protected:
	enum {
		kCancel = 0x32ca,
		kList = 0x32cc,
		kFile = 0x32da,
		kTitle,
		kSave = 0x32df,
		kBinTitle = 0x32e3
	};

	void press(uint16 id) override {
		if (id == kSave || id == kCancel)
			finish(id);
	}

	void draw(Graphics::Surface &dest) override {
		static const uint kNoPuzzles = 184;
		TextStyle style;

		style.color = kDarkListColor;
		_toolkit.drawText(dest, _toolkit.message(kNoPuzzles), _ui.item(kList)->box, style);
		style.font = 1;
		_toolkit.drawText(dest, "HOME0001.TIM", _ui.item(kFile)->box, style);
	}
};

bool showSave(LaterEngine &engine) {
	return SaveDialog(engine).take();
}

bool choosePuzzle(LaterEngine &engine, PuzzleChoice &choice, uint category) {
	uint last = ~0U;

	if (engine.isDemo() && engine.toolkit().isLatest()) {
		tellNotInDemo(engine);
		return false;
	}

	for (;;) {
		if (category > kHomeMadePuzzles) {
			const uint16 id = CategoriesDialog(engine).run();

			if (!id || id == CategoriesDialog::kCancel) {
				if (engine.isOver() || last > kHomeMadePuzzles)
					return false;

				category = last;
				continue;
			}

			category = CategoriesDialog::categoryFor(id);
		}

		PuzzlesDialog dialog(engine, category);
		const uint16 id = dialog.run();

		if (id == PuzzlesDialog::kLoad) {
			choice.category = category;
			choice.puzzle = dialog.chosen();
			return choice.puzzle >= 0;
		}

		if (id != PuzzlesDialog::kBin)
			return false;

		last = category;
		category = ~0U;
	}
}

// The guided tour

class TourDialog : public LaterDialog {
public:
	static const uint16 kFirst = 0x6d65;

	TourDialog(LaterEngine &engine) : LaterDialog(engine, "TOUR", true) {
		// Everything but the paper goes to the middle.
		_ui.move(11, 24);
		_ui.items().back().box = Common::Rect(_engine.screen().w, _engine.screen().h);
		_ui.setPaper(Paper(), 3);
		_no = 0x6d64;
	}

protected:
	void press(uint16 id) override {
		if (id == 0x6d63)
			help(28001);
		else
			finish(id);
	}

	void tick() override {
		static const uint kLength = 40;

		if (InterfaceItem *const item = _ui.item(0x6d6c))
			item->picture = _ticks % kLength;
	}
};

uint showTour(LaterEngine &engine) {
	const uint16 id = TourDialog(engine).run();

	return id >= TourDialog::kFirst && id < TourDialog::kFirst + 6 ? id - TourDialog::kFirst + 1 : 0;
}

} // End of namespace Tim
