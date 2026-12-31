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

#include "common/events.h"
#include "common/memstream.h"
#include "common/system.h"

#include "engines/engine.h"

#include "graphics/cursorman.h"
#include "graphics/fontman.h"
#include "graphics/paletteman.h"

#include "image/palmbitmap.h"

#include "tim/palmui.h"

namespace Tim {

static const uint kFrameDelay = 10;

/** The bar with the title of what comes up over the rest. */
static const int kTitleHeight = 13;
static const int kButtonHeight = 12;
static const int kMenuHeight = 13;
static const int kSpaceWidth = 3;

/** The tab with the title of a whole screen. */
static const int kTabHeight = 13;

/** How far off a finger may press things here. */
static const int kFingerSlack = 5;

static const uint32 kFormType = MKTAG('t', 'F', 'R', 'M');
static const uint32 kAlertType = MKTAG('T', 'a', 'l', 't');
static const uint32 kMenuType = MKTAG('M', 'B', 'A', 'R');
static const uint32 kTextType = MKTAG('t', 'S', 'T', 'R');
static const uint32 kPictureType = MKTAG('T', 'b', 'm', 'p');

// The font

PalmFont::PalmFont() : _font(FontMan.getFontByUsage(Graphics::FontManager::kGUIFont)) {
	const int w = _font->getMaxCharWidth(), h = _font->getFontHeight();
	Graphics::Surface glyph;

	glyph.create(w, h, Graphics::PixelFormat::createFormatCLUT8());

	for (int i = 0; i < kChars; i++) {
		int left = w, right = -1;

		glyph.fillRect(Common::Rect(w, h), 0);
		_font->drawChar(&glyph, i, 0, 0, 1);

		for (int y = 0; y < h; y++) {
			for (int x = 0; x < w; x++) {
				if (*(const byte *)glyph.getBasePtr(x, y)) {
					left = MIN(left, x);
					right = MAX(right, x);
				}
			}
		}

		_left[i] = right < 0 ? 0 : left;
		_width[i] = right < 0 ? kSpaceWidth : right - left + 2;
	}

	glyph.free();
}

int PalmFont::getFontHeight() const {
	return _font->getFontHeight();
}

int PalmFont::getFontAscent() const {
	return _font->getFontAscent();
}

int PalmFont::getMaxCharWidth() const {
	return _font->getMaxCharWidth() + 1;
}

int PalmFont::getCharWidth(uint32 chr) const {
	return chr < (uint32)kChars ? _width[chr] : 0;
}

void PalmFont::drawChar(Graphics::Surface *dst, uint32 chr, int x, int y, uint32 color) const {
	if (chr < (uint32)kChars)
		_font->drawChar(dst, chr, x - _left[chr], y, color);
}

// The forms

PalmItem &PalmForm::item(uint16 which) {
	for (auto &one : items) {
		if (one.id == which)
			return one;
	}

	error("The form %d has nothing with the number %d", id, which);
}

void PalmForm::remove(uint16 which) {
	for (uint i = 0; i < items.size(); i++) {
		if (items[i].id == which) {
			items.remove_at(i);
			return;
		}
	}
}

static Common::String readText(Common::SeekableReadStream &stream) {
	return stream.readString();
}

static Common::Rect readBox(Common::SeekableReadStream &stream) {
	const int x = stream.readSint16BE(), y = stream.readSint16BE();
	const int w = stream.readSint16BE(), h = stream.readSint16BE();

	return Common::Rect(x, y, x + MAX(w, 0), y + MAX(h, 0));
}

PalmForm PalmUi::loadForm(uint16 id) const {
	static const uint kFrameMask = 0x2000; // it takes all that is done for itself

	enum {
		kEditable = 0x2000,
		kSingleLine = 0x1000,
		kRight = 0x0020
	};

	PalmForm form;
	Common::ScopedPtr<Common::SeekableReadStream> stream(_program.getResource(kFormType, id));

	if (!stream)
		error("The program has no form %d", id);

	form.id = id;
	stream->seek(8);
	const uint flags = stream->readUint16BE();
	form.modal = flags & kFrameMask;
	form.box = readBox(*stream);
	stream->seek(58);
	form.help = stream->readUint16BE();
	stream->seek(62);
	const uint count = stream->readUint16BE();

	for (uint i = 0; i < count; i++) {
		PalmItem item;

		stream->seek(68 + 6 * i);
		item.type = (PalmItemType)stream->readByte();
		stream->readByte();
		stream->seek(stream->readUint32BE());

		switch (item.type) {
		case kPalmTitle:
			item.box = readBox(*stream);
			stream->readUint32BE();
			item.text = readText(*stream);
			break;

		case kPalmControl: {
			item.id = stream->readUint16BE();
			item.box = readBox(*stream);
			stream->readUint32BE();
			stream->readUint16BE();
			item.isCheckbox = stream->readByte() == 2;
			stream->skip(3);
			item.text = readText(*stream);
			break;
		}

		case kPalmLabel: {
			item.id = stream->readUint16BE();
			const int x = stream->readSint16BE(), y = stream->readSint16BE();
			stream->skip(8);
			item.text = readText(*stream);
			item.box = Common::Rect(x, y, x + _font.getStringWidth(item.text), y + kRowHeight);
			break;
		}

		case kPalmField: {
			item.id = stream->readUint16BE();
			item.box = readBox(*stream);
			const uint attributes = stream->readUint16BE();
			item.singleLine = attributes & kSingleLine;
			item.right = attributes & kRight;
			stream->skip(16);
			item.maxLength = attributes & kEditable || form.modal ? stream->readUint16BE() : 0;
			break;
		}

		case kPalmList:
		case kPalmGadget:
			item.id = stream->readUint16BE();
			if (item.type == kPalmGadget)
				stream->readUint16BE();
			item.box = readBox(*stream);
			break;

		default:
			continue;
		}

		// Some have a button to put the cursor on outside of the form.
		if (item.box.top >= form.box.height())
			continue;

		item.box.translate(form.box.left, form.box.top);
		form.items.push_back(item);
	}

	return form;
}

// The screen

PalmUi::PalmUi(const Common::PalmDatabase &program) : _program(program), _stripPressed(false) {
	_screen.create(kSize, kSize + kStripHeight, Graphics::PixelFormat::createFormatCLUT8());
	_touch.setAcross(kSize);
}

PalmUi::~PalmUi() {
	for (auto &entry : _pictures)
		entry._value.surface.free();

	_screen.free();
}

void PalmUi::open() {
	// As big as fits what there is on the screen.
	static const byte kPointer[] = {
		1, 0, 0, 0, 0, 0, 0,
		1, 1, 0, 0, 0, 0, 0,
		1, 2, 1, 0, 0, 0, 0,
		1, 2, 2, 1, 0, 0, 0,
		1, 2, 2, 2, 1, 0, 0,
		1, 2, 2, 2, 2, 1, 0,
		1, 2, 2, 2, 2, 2, 1,
		1, 2, 2, 1, 1, 1, 1,
		1, 2, 1, 0, 0, 0, 0,
		1, 1, 0, 0, 0, 0, 0
	};
	static const byte kPointerColors[] = {0, 0, 0, 0, 0, 0, 0xff, 0xff, 0xff};

	g_system->getPaletteManager()->setPalette(Image::PalmBitmapDecoder::systemPalette());
	CursorMan.replaceCursor(kPointer, 7, 10, 0, 0, 0);
	CursorMan.replaceCursorPalette(kPointerColors, 0, 3);
	CursorMan.showMouse(!_touch);
	_screen.fillRect(Common::Rect(_screen.w, _screen.h), kWhite);
}

/** The button for the menu, below the screen. */
static Common::Rect menuButton() {
	return Common::Rect(4, PalmUi::kSize + 2, 40, PalmUi::kSize + 14);
}

void PalmUi::drawStrip() {
	const Common::Rect button = menuButton();
	const byte face = _stripPressed ? kGray : kDark;

	_screen.fillRect(Common::Rect(0, kSize, _screen.w, _screen.h), kDark);
	_screen.fillRect(button, face);
	_screen.frameRect(button, kGray);
	_font.drawString(&_screen, "Menu", button.left, button.top, button.width(), _stripPressed ? kBlack : kWhite,
					 Graphics::kTextAlignCenter);
}

void PalmUi::present() {
	drawStrip();
	g_system->copyRectToScreen(_screen.getPixels(), _screen.pitch, 0, 0, _screen.w, _screen.h);
	g_system->updateScreen();
}

bool PalmUi::pump() {
	Common::Event event;

	_input.pressed = _input.released = _input.menu = false;
	_input.wheel = 0;
	_input.keys.clear();

	present();
	g_system->delayMillis(kFrameDelay);

	// Each time the button goes down or up it is seen on its own.
	while (!_input.pressed && !_input.released && g_system->getEventManager()->pollEvent(event)) {
		switch (event.type) {
		case Common::EVENT_LBUTTONDOWN:
			_input.pen = event.mouse;
			if (event.mouse.y >= kSize) {
				_stripPressed = menuButton().contains(event.mouse) || (_touch && event.mouse.x < menuButton().right + kFingerSlack);
				break;
			}
			_input.down = _input.pressed = true;
			break;

		case Common::EVENT_LBUTTONUP:
			_input.pen = event.mouse;
			if (_stripPressed) {
				_stripPressed = false;
				_input.menu = event.mouse.y >= kSize - kFingerSlack;
				break;
			}
			if (_input.down) {
				_input.down = false;
				_input.released = true;
			}
			break;

		case Common::EVENT_MOUSEMOVE:
			_input.pen = event.mouse;
			break;

		case Common::EVENT_RBUTTONDOWN:
			_input.menu = !_input.down;
			break;

		case Common::EVENT_WHEELUP:
			_input.wheel--;
			break;

		case Common::EVENT_WHEELDOWN:
			_input.wheel++;
			break;

		case Common::EVENT_KEYDOWN:
			if (event.kbd.keycode == Common::KEYCODE_MENU || event.kbd.keycode == Common::KEYCODE_F10)
				_input.menu = true;
			else
				_input.keys.push_back(event.kbd);
			break;

		default:
			break;
		}
	}

	return !Engine::shouldQuit();
}

bool PalmUi::tap(const Common::Rect &box) {
	Common::Rect reach = box;

	reach.grow(_touch.slack(kFingerSlack));

	while (_input.down) {
		if (!pump())
			return false;
	}

	return reach.contains(_input.pen);
}

const PalmUi::Picture &PalmUi::picture(uint16 id) {
	if (!_pictures.contains(id)) {
		Common::ScopedPtr<Common::SeekableReadStream> stream(_program.getResource(kPictureType, id));
		Image::PalmBitmapDecoder decoder;
		Picture &one = _pictures[id];

		// All of them have it, although only some of them say so.
		one.transparent = kSky;

		if (stream && decoder.loadStream(*stream))
			one.surface.copyFrom(*decoder.getSurface());
		else
			warning("The program has no picture %d", id);
	}

	return _pictures[id];
}

void PalmUi::drawPicture(uint16 id, int x, int y) {
	const Picture &one = picture(id);

	for (int row = 0; row < one.surface.h; row++) {
		if (y + row < 0 || y + row >= kSize)
			continue;

		const byte *in = (const byte *)one.surface.getBasePtr(0, row);
		byte *out = (byte *)_screen.getBasePtr(0, y + row);

		for (int column = 0; column < one.surface.w; column++) {
			if (in[column] != one.transparent && x + column >= 0 && x + column < kSize)
				out[x + column] = in[column];
		}
	}
}

Common::Point PalmUi::pictureSize(uint16 id) {
	const Picture &one = picture(id);

	return Common::Point(one.surface.w, one.surface.h);
}

void PalmUi::drawText(const Common::String &text, int x, int y, byte color) {
	_font.drawString(&_screen, text, x, y, kSize - x, color);
}

void PalmUi::drawCentered(const Common::String &text, int y) {
	_font.drawString(&_screen, text, 0, y, kSize, kBlack, Graphics::kTextAlignCenter);
}

/** As much of a text as there is room for. */
Common::String PalmUi::shorten(const Common::String &text, int width) const {
	if (_font.getStringWidth(text) <= width)
		return text;

	Common::String part = text;

	while (!part.empty() && _font.getStringWidth(part + "...") > width)
		part.deleteLastChar();

	return part + "...";
}

/** A box with its corners off. */
static void drawRound(Graphics::Surface &screen, const Common::Rect &box, byte color, bool filled) {
	if (filled) {
		screen.fillRect(Common::Rect(box.left + 1, box.top, box.right - 1, box.bottom), color);
		screen.fillRect(Common::Rect(box.left, box.top + 1, box.right, box.bottom - 1), color);
		return;
	}

	screen.hLine(box.left + 2, box.top, box.right - 3, color);
	screen.hLine(box.left + 2, box.bottom - 1, box.right - 3, color);
	screen.vLine(box.left, box.top + 2, box.bottom - 3, color);
	screen.vLine(box.right - 1, box.top + 2, box.bottom - 3, color);
	screen.setPixel(box.left + 1, box.top + 1, color);
	screen.setPixel(box.right - 2, box.top + 1, color);
	screen.setPixel(box.left + 1, box.bottom - 2, color);
	screen.setPixel(box.right - 2, box.bottom - 2, color);
}

void PalmUi::drawButton(const Common::Rect &box, const Common::String &text, bool pressed) {
	drawRound(_screen, box, pressed ? kBlue : kWhite, true);
	drawRound(_screen, box, kBlue, false);
	_font.drawString(&_screen, text, box.left, box.top, box.width(), pressed ? kWhite : kBlack,
					 Graphics::kTextAlignCenter);
}

Common::Rect PalmUi::helpButton(const Common::Rect &box) {
	return Common::Rect(box.right - 13, box.top, box.right - 1, box.top + kTitleHeight);
}

void PalmUi::drawFrame(const Common::Rect &box, const Common::String &title, bool hasHelp) {
	Common::Rect frame = box;

	frame.grow(2);
	drawRound(_screen, frame, kBlue, true);
	_screen.fillRect(Common::Rect(box.left, box.top + kTitleHeight, box.right, box.bottom), kWhite);
	_font.drawString(&_screen, title, box.left, box.top, box.width(), kWhite, Graphics::kTextAlignCenter);

	if (hasHelp) {
		const Common::Rect button = helpButton(box);

		drawRound(_screen, Common::Rect(button.left + 1, button.top + 1, button.right - 1, button.bottom - 1), kWhite, true);
		_font.drawString(&_screen, "i", button.left + 1, button.top, button.width() - 1, kBlue, Graphics::kTextAlignCenter);
	}
}

/** The name of a screen, with a line along the top of it. */
void PalmUi::drawTitle(const Common::String &title) {
	const int width = _font.getStringWidth(title) + 8;

	drawRound(_screen, Common::Rect(0, 0, width, kTabHeight + 1), kBlue, true);
	_screen.fillRect(Common::Rect(0, kTabHeight, kSize, kTabHeight + 2), kBlue);
	drawText(title, 4, 1, kWhite);
}

/** Where each line of a field starts, and at last where it ends. */
Common::Array<uint> PalmUi::wrapField(const PalmItem &item) const {
	Common::Array<uint> starts;
	const Common::String &text = item.text;
	uint start = 0, space = 0;
	int width = 0;

	starts.push_back(0);

	for (uint i = 0; i < text.size() && !item.singleLine; i++) {
		if (text[i] == '\n') {
			starts.push_back(start = i + 1);
			width = 0;
			continue;
		}

		if (text[i] == ' ')
			space = i + 1;

		width += _font.getCharWidth((byte)text[i]);

		if (width > item.box.width() && i > start && text[i] != ' ') {
			start = space > start ? space : i;
			starts.push_back(start);
			width = _font.getStringWidth(Common::String(text.c_str() + start, i + 1 - start));
		}
	}

	starts.push_back(text.size() + 1);

	return starts;
}

void PalmUi::drawField(const PalmForm &form, const PalmItem &item, bool focused) {
	_screen.fillRect(item.box, kWhite);

	if (!form.modal) {
		_font.drawString(&_screen, shorten(item.text, item.box.width()), item.box.left, item.box.top, item.box.width(), kBlack,
						 item.right ? Graphics::kTextAlignRight : Graphics::kTextAlignLeft);
		return;
	}

	const Common::Array<uint> starts = wrapField(item);
	const uint rows = MAX(visibleRows(item), 1);
	uint caretRow = 0;

	while (caretRow + 2 < starts.size() && starts[caretRow + 1] <= item.caret)
		caretRow++;

	const uint first = caretRow >= rows ? caretRow + 1 - rows : 0;

	for (uint row = 0; row < rows; row++) {
		const int y = item.box.top + row * kRowHeight;

		// They are to be written on.
		for (int x = item.box.left; x < item.box.right; x += 2)
			_screen.setPixel(x, y + kRowHeight, kBlack);

		if (first + row + 1 >= starts.size())
			continue;

		const uint start = starts[first + row], end = starts[first + row + 1] - 1;
		Common::String line(item.text.c_str() + start, MIN<uint>(end + 1, item.text.size()) - start);

		if (line.hasSuffix("\n"))
			line.deleteLastChar();

		const uint before = CLIP<int>((int)item.caret - (int)start, 0, line.size());
		const int width = _font.getStringWidth(Common::String(line.c_str(), before));

		// What doesn't fit goes off to the left as it is typed.
		const int shift = item.singleLine ? MAX(width + 2 - item.box.width(), 0) : 0;

		uint skipped = 0;
		int x = item.box.left - shift;

		while (x < item.box.left && skipped < line.size())
			x += _font.getCharWidth((byte)line[skipped++]);

		_font.drawString(&_screen, Common::String(line.c_str() + skipped), x, y, item.box.right - x, kBlack);

		if (focused && first + row == caretRow && g_system->getMillis() / 500 % 2 == 0)
			_screen.vLine(MIN<int>(item.box.left - shift + width, item.box.right - 1), y, y + kRowHeight - 1, kBlue);
	}
}

void PalmUi::drawList(const PalmItem &item) {
	const int rows = visibleRows(item);

	_screen.fillRect(item.box, kWhite);

	for (int i = 0; i < rows && item.top + i < (int)item.rows.size(); i++) {
		const int y = item.box.top + i * kRowHeight;
		const bool chosen = item.top + i == item.selected;

		if (chosen)
			_screen.fillRect(Common::Rect(item.box.left, y, item.box.right, y + kRowHeight), kBlue);

		drawText(shorten(item.rows[item.top + i], item.box.width() - 12), item.box.left + 2, y - 1, chosen ? kWhite : kBlack);
	}

	// There is more in that direction.
	for (int i = 0; i < 4; i++) {
		const int x = item.box.right - 6;

		if (item.top > 0)
			_screen.hLine(x - i, item.box.top + 3 + i, x + i, kBlack);
		if (item.top + rows < (int)item.rows.size())
			_screen.hLine(x - i, item.box.top + rows * kRowHeight - 4 - i, x + i, kBlack);
	}

	_screen.frameRect(Common::Rect(item.box.left - 1, item.box.top - 1, item.box.right + 1, item.box.bottom + 1), kBlack);
}

void PalmUi::drawForm(PalmForm &form) {
	bool focused = false;

	if (!form.modal)
		_screen.fillRect(form.box, kWhite);

	for (const auto &item : form.items) {
		if (item.type == kPalmTitle) {
			if (form.modal)
				drawFrame(form.box, item.text, form.help != 0);
			else
				drawTitle(item.text);
		}
	}

	for (const auto &item : form.items) {
		switch (item.type) {
		case kPalmControl:
			if (item.isCheckbox) {
				const Common::Rect box(item.box.left, item.box.top + 1, item.box.left + 10, item.box.top + 11);

				_screen.fillRect(box, kWhite);
				_screen.frameRect(box, kBlack);
				if (item.on) {
					_screen.drawLine(box.left + 2, box.top + 4, box.left + 4, box.top + 7, kBlue);
					_screen.drawLine(box.left + 4, box.top + 7, box.left + 8, box.top + 1, kBlue);
				}
				drawText(item.text, item.box.left + 14, item.box.top);
			} else {
				drawButton(item.box, item.text);
			}
			break;
		case kPalmLabel:
			drawText(item.text, item.box.left, item.box.top);
			break;
		case kPalmList:
			drawList(item);
			break;
		case kPalmField:
			drawField(form, item, !focused);
			focused = true;
			break;
		default:
			break;
		}
	}
}

void PalmUi::scroll(PalmItem &item, int rows) {
	item.top = CLIP<int>(item.top + rows, 0, MAX<int>(item.rows.size() - visibleRows(item), 0));
}

/** The pen went down on a list, and may go along it. Returns whether it was let go of on something. */
bool PalmUi::pickRow(PalmItem &item) {
	static const uint kScrollDelay = 150;
	static const int kArrowWidth = 14;
	const int rows = visibleRows(item);
	const Common::Rect up(item.box.right - kArrowWidth, item.box.top, item.box.right, item.box.top + kRowHeight);
	const Common::Rect down(item.box.right - kArrowWidth, item.box.top + (rows - 1) * kRowHeight, item.box.right, item.box.bottom);
	const int before = item.selected;
	uint32 next = 0;

	while (true) {
		const uint32 now = g_system->getMillis();
		const int row = (_input.pen.y - item.box.top) / kRowHeight;
		int direction = 0;

		if (up.contains(_input.pen) && item.top > 0)
			direction = -1;
		else if (down.contains(_input.pen) && item.top + rows < (int)item.rows.size())
			direction = 1;

		if (direction && _input.down) {
			if (now >= next) {
				scroll(item, direction * MAX(rows - 1, 1));
				next = now + kScrollDelay * 3;
			}
		} else if (!next) {
			const bool inside = item.box.contains(_input.pen) && row < rows && item.top + row < (int)item.rows.size();

			item.selected = inside ? item.top + row : before;
			if (!_input.down)
				return inside;
		}

		if (!_input.down)
			return false;

		drawList(item);

		if (!pump())
			return false;
	}
}

/** A key goes into a field. Returns whether it did something. */
bool PalmUi::typeInto(PalmItem &item, const Common::KeyState &key) {
	switch (key.keycode) {
	case Common::KEYCODE_BACKSPACE:
		if (item.caret)
			item.text.deleteChar(--item.caret);
		return true;
	case Common::KEYCODE_DELETE:
		if (item.caret < item.text.size())
			item.text.deleteChar(item.caret);
		return true;
	case Common::KEYCODE_LEFT:
		if (item.caret)
			item.caret--;
		return true;
	case Common::KEYCODE_RIGHT:
		item.caret = MIN<uint>(item.caret + 1, item.text.size());
		return true;
	case Common::KEYCODE_HOME:
		item.caret = 0;
		return true;
	case Common::KEYCODE_END:
		item.caret = item.text.size();
		return true;
	default:
		break;
	}

	char typed = key.ascii >= 32 && key.ascii < 256 && key.ascii != 127 ? key.ascii : 0;

	if (!item.singleLine && (key.keycode == Common::KEYCODE_RETURN || key.keycode == Common::KEYCODE_KP_ENTER))
		typed = '\n';

	if (!typed || key.flags & (Common::KBD_CTRL | Common::KBD_META) || item.text.size() >= item.maxLength)
		return false;

	item.text.insertChar(typed, item.caret++);

	return true;
}

uint16 PalmUi::runForm(PalmForm &form) {
	PalmItem *field = nullptr, *list = nullptr;
	uint16 result = 0, accept = 0, cancel = 0;
	Graphics::Surface below;

	below.copyFrom(_screen);

	for (auto &item : form.items) {
		if (item.type == kPalmField && item.maxLength && form.modal && !field) {
			field = &item;
			field->caret = field->text.size();
		} else if (item.type == kPalmList) {
			list = &item;
			// What is chosen has to be seen.
			const int rows = visibleRows(item);
			if (item.selected < item.top || item.selected >= item.top + rows)
				item.top = item.selected - rows / 2;
			scroll(item, 0);
		} else if (item.type == kPalmControl && !item.isCheckbox) {
			if (!accept)
				accept = item.id;
			cancel = item.id;
		}
	}

	if (field)
		_touch.showKeyboard(true);

	while (!result) {
		drawForm(form);

		if (!pump())
			break;

		if (_input.menu && form.menu) {
			result = runMenu(form.menu);
			continue;
		}

		for (const auto &key : _input.keys) {
			const bool enter = key.keycode == Common::KEYCODE_RETURN || key.keycode == Common::KEYCODE_KP_ENTER;

			if (form.menu)
				result = shortcut(form.menu, key);
			if (result)
				break;

			if (form.modal && key.keycode == Common::KEYCODE_ESCAPE) {
				result = cancel;
			} else if (enter && !(field && !field->singleLine)) {
				result = accept;
			} else if (field) {
				typeInto(*field, key);
			} else if (list && (key.keycode == Common::KEYCODE_UP || key.keycode == Common::KEYCODE_DOWN) && !list->rows.empty()) {
				const int rows = visibleRows(*list);

				list->selected = CLIP<int>(list->selected + (key.keycode == Common::KEYCODE_UP ? -1 : 1), 0, list->rows.size() - 1);
				scroll(*list, MIN(list->selected - list->top, 0) + MAX(list->selected - list->top - rows + 1, 0));
			}
		}

		if (list && _input.wheel)
			scroll(*list, _input.wheel);

		if (result || !_input.pressed)
			continue;

		if (form.modal && form.help && helpButton(form.box).contains(_input.pen)) {
			if (tap(helpButton(form.box)))
				showHelp(form.help);
			continue;
		}

		// The title is where the menu is, too.
		if (form.menu && _input.pen.y < kTabHeight && _input.pen.x < kSize / 4) {
			if (tap(Common::Rect(0, 0, kSize / 4, kTabHeight)))
				result = runMenu(form.menu);
			continue;
		}

		if (list && list->box.contains(_input.pen)) {
			pickRow(*list);
			continue;
		}

		Nearest nearest(_input.pen.x, _input.pen.y, _touch.slack(kFingerSlack));

		for (uint i = 0; i < form.items.size(); i++) {
			if (form.items[i].type == kPalmControl || form.items[i].type == kPalmField)
				nearest.add(i, form.items[i].box);
		}

		if (!nearest.found())
			continue;

		PalmItem &item = form.items[nearest.id()];

		if (&item == field) {
			// The cursor goes to where it is pressed.
			const Common::Array<uint> starts = wrapField(item);
			const uint row = CLIP<int>((_input.pen.y - item.box.top) / kRowHeight, 0, starts.size() - 2);
			const uint end = MIN<uint>(starts[row + 1] - 1, item.text.size());
			int x = item.box.left;

			item.caret = starts[row];
			while (item.caret < end && x + _font.getCharWidth((byte)item.text[item.caret]) / 2 < _input.pen.x)
				x += _font.getCharWidth((byte)item.text[item.caret++]);
			continue;
		}

		if (item.type == kPalmControl && !item.isCheckbox)
			drawButton(item.box, item.text, true);

		if (!tap(item.box))
			continue;

		if (item.isCheckbox)
			item.on = !item.on;
		else
			result = item.id;
	}

	if (field)
		_touch.showKeyboard(false);

	if (form.modal)
		_screen.copyRectToSurface(below, 0, 0, Common::Rect(below.w, below.h));
	below.free();

	return result;
}

bool PalmUi::askText(uint16 formId, uint16 fieldId, uint16 okId, Common::String &text) {
	PalmForm form = loadForm(formId);

	form.item(fieldId).text = text;

	if (runForm(form) != okId)
		return false;

	text = form.item(fieldId).text;

	return true;
}

int PalmUi::drawLines(const Common::StringArray &lines, int from, int x, int y, int bottom) {
	for (uint i = from; i < lines.size() && y + kRowHeight <= bottom; i++, y += kRowHeight)
		drawText(lines[i], x, y);

	return y;
}

void PalmUi::showHelp(uint16 id) {
	const Common::PalmDatabase::Entry *entry = _program.findResource(kTextType, id);

	if (!entry)
		return;

	Common::String text;

	for (uint i = 0; i < entry->data.size() && entry->data[i]; i++)
		text += (char)entry->data[i];

	const Common::Rect box(2, 2, kSize - 2, kSize - 2);
	const Common::Rect done(box.left + 4, box.bottom - 16, box.left + 40, box.bottom - 16 + kButtonHeight);
	const Common::Rect arrows[2] = {Common::Rect(box.right - 32, done.top, box.right - 20, done.bottom),
									Common::Rect(box.right - 16, done.top, box.right - 4, done.bottom)};
	const int top = box.top + kTitleHeight + 3, rows = (done.top - 2 - top) / kRowHeight;
	Common::StringArray lines;
	Graphics::Surface below;
	int first = 0;

	_font.wordWrapText(text, box.width() - 8, lines);
	below.copyFrom(_screen);

	const int last = MAX<int>(lines.size() - rows, 0);

	while (true) {
		drawFrame(box, "Tips", false);
		drawLines(lines, first, box.left + 4, top, top + rows * kRowHeight);
		drawButton(done, "Done");

		for (int i = 0; i < 4 && last; i++) {
			if (first > 0)
				_screen.hLine(arrows[0].left + 6 - i, done.top + 4 + i, arrows[0].left + 6 + i, kBlack);
			if (first < last)
				_screen.hLine(arrows[1].left + 6 - i, done.bottom - 5 - i, arrows[1].left + 6 + i, kBlack);
		}

		if (!pump())
			break;

		int move = _input.wheel;
		bool over = false;

		for (const auto &key : _input.keys) {
			if (key.keycode == Common::KEYCODE_UP || key.keycode == Common::KEYCODE_DOWN)
				move += key.keycode == Common::KEYCODE_UP ? -1 : 1;
			else if (key.keycode == Common::KEYCODE_PAGEUP || key.keycode == Common::KEYCODE_PAGEDOWN)
				move += key.keycode == Common::KEYCODE_PAGEUP ? 1 - rows : rows - 1;
			else if (key.keycode == Common::KEYCODE_ESCAPE || key.keycode == Common::KEYCODE_RETURN)
				over = true;
		}

		if (_input.pressed) {
			Nearest nearest(_input.pen.x, _input.pen.y, _touch.slack(kFingerSlack));

			nearest.add(0, arrows[0]);
			nearest.add(1, arrows[1]);
			nearest.add(2, done);

			if (nearest.found()) {
				if (nearest.id() == 2)
					over = tap(done);
				else if (tap(arrows[nearest.id()]))
					move += nearest.id() ? rows - 1 : 1 - rows;
			}
		}

		if (over)
			break;

		first = CLIP(first + move, 0, last);
	}

	_screen.copyRectToSurface(below, 0, 0, Common::Rect(below.w, below.h));
	below.free();
}

int PalmUi::alert(uint16 id, const Common::String &a, const Common::String &b) {
	static const char *const kSigns[] = {"i", "?", "!", "X"};
	static const int kIconWidth = 24;

	Common::ScopedPtr<Common::SeekableReadStream> stream(_program.getResource(kAlertType, id));

	if (!stream) {
		warning("The program has no alert %d", id);
		return 0;
	}

	const uint kind = stream->readUint16BE(), help = stream->readUint16BE(), count = stream->readUint16BE();
	const uint standard = stream->readUint16BE();
	const Common::String title = readText(*stream), pattern = readText(*stream);
	Common::StringArray names, lines;
	Common::String text;

	for (uint i = 0; i < count; i++)
		names.push_back(readText(*stream));

	for (uint i = 0; i < pattern.size(); i++) {
		if (pattern[i] == '^' && i + 1 < pattern.size() && Common::isDigit(pattern[i + 1])) {
			i++;
			text += pattern[i] == '1' ? a : pattern[i] == '2' ? b : "";
		} else {
			text += pattern[i];
		}
	}

	const int width = kSize - 4, margin = 4;

	_font.wordWrapText(text, width - kIconWidth - margin * 2, lines);

	const int height = MIN<int>(kTitleHeight + 4 + MAX<int>(lines.size() * kRowHeight, kIconWidth) + 4 + kButtonHeight + 4, kSize - 4);
	const Common::Rect box(2, kSize - 2 - height, 2 + width, kSize - 2);
	Common::Array<Common::Rect> buttons;
	int x = box.left + margin;

	for (const auto &name : names) {
		const int w = MAX(_font.getStringWidth(name) + 10, 36);

		buttons.push_back(Common::Rect(x, box.bottom - 4 - kButtonHeight, x + w, box.bottom - 4));
		x += w + 6;
	}

	Graphics::Surface below;
	int result = -1;

	below.copyFrom(_screen);

	while (result < 0) {
		const Common::Rect icon(box.left + margin, box.top + kTitleHeight + 5, box.left + margin + 17, box.top + kTitleHeight + 22);

		drawFrame(box, title, help != 0);
		drawRound(_screen, icon, kBlue, true);
		_font.drawString(&_screen, kSigns[MIN<uint>(kind, ARRAYSIZE(kSigns) - 1)], icon.left, icon.top + 3, icon.width() + 1, kWhite,
						 Graphics::kTextAlignCenter);
		drawLines(lines, 0, box.left + margin + kIconWidth, box.top + kTitleHeight + 3, buttons[0].top);

		for (uint i = 0; i < buttons.size(); i++)
			drawButton(buttons[i], names[i]);

		if (!pump()) {
			result = standard;
			break;
		}

		// For what can't be undone this is the button that leaves it alone.
		for (const auto &key : _input.keys) {
			if (key.keycode == Common::KEYCODE_RETURN || key.keycode == Common::KEYCODE_KP_ENTER || key.keycode == Common::KEYCODE_ESCAPE)
				result = standard;
		}

		if (!_input.pressed)
			continue;

		if (help && helpButton(box).contains(_input.pen)) {
			if (tap(helpButton(box)))
				showHelp(help);
			continue;
		}

		Nearest nearest(_input.pen.x, _input.pen.y, _touch.slack(kFingerSlack));

		for (uint i = 0; i < buttons.size(); i++)
			nearest.add(i, buttons[i]);

		if (nearest.found()) {
			drawButton(buttons[nearest.id()], names[nearest.id()], true);
			if (tap(buttons[nearest.id()]))
				result = nearest.id();
		}
	}

	_screen.copyRectToSurface(below, 0, 0, Common::Rect(below.w, below.h));
	below.free();

	return result;
}

// The menus

Common::Array<PalmUi::Menu> PalmUi::loadMenu(uint16 id) const {
	Common::ScopedPtr<Common::SeekableReadStream> stream(_program.getResource(kMenuType, id));
	Common::Array<Menu> menus;

	// To send puzzles to another device, and to pay for them.
	static const uint16 kMissing[] = {1305, 1307, 1602};

	if (!stream)
		return menus;

	stream->seek(26);
	const uint count = stream->readUint16BE();
	int x = 4;

	for (uint i = 0; i < count; i++) {
		Menu menu;

		stream->seek(32 + 34 * i + 24);
		const uint32 title = stream->readUint32BE();
		const uint items = stream->readUint16BE() & 0x7fff;
		const uint32 first = stream->readUint32BE();

		stream->seek(title);
		menu.title = readText(*stream);

		int width = 0;

		for (uint j = 0; j < items; j++) {
			MenuItem item;

			stream->seek(first + 8 * j);
			item.id = stream->readUint16BE();
			item.key = stream->readByte();
			stream->readByte();
			stream->seek(stream->readUint32BE());
			item.text = readText(*stream);

			if (Common::find(kMissing, kMissing + ARRAYSIZE(kMissing), item.id) != kMissing + ARRAYSIZE(kMissing))
				continue;

			width = MAX(width, _font.getStringWidth(item.text) + (item.key ? 20 : 0));
			menu.items.push_back(item);
		}

		const int titleWidth = _font.getStringWidth(menu.title) + 8;

		menu.titleBox = Common::Rect(x, 1, x + titleWidth, kMenuHeight);
		menu.box = Common::Rect(x, kMenuHeight + 1, x + width + 8, kMenuHeight + 1 + menu.items.size() * kRowHeight + 2);
		if (menu.box.right > kSize - 2)
			menu.box.translate(kSize - 2 - menu.box.right, 0);
		x += titleWidth;
		menus.push_back(menu);
	}

	return menus;
}

uint16 PalmUi::shortcut(uint16 id, const Common::KeyState &key) const {
	if (!(key.flags & (Common::KBD_CTRL | Common::KBD_META)) || key.keycode < Common::KEYCODE_a || key.keycode > Common::KEYCODE_z)
		return 0;

	for (const auto &menu : loadMenu(id)) {
		for (const auto &item : menu.items) {
			if (item.key && tolower(item.key) == (char)key.keycode)
				return item.id;
		}
	}

	return 0;
}

uint16 PalmUi::runMenu(uint16 id) {
	const Common::Array<Menu> menus = loadMenu(id);
	uint16 result = 0;
	uint open = 0;
	bool over = menus.empty();
	Graphics::Surface below;

	below.copyFrom(_screen);

	while (!over) {
		const Menu &menu = menus[open];
		const Common::Rect bar(0, 0, kSize, kMenuHeight);
		int pointed = -1;

		if (menu.box.contains(_input.pen) && (_input.down || _input.released || !_touch))
			pointed = (_input.pen.y - menu.box.top - 1) / kRowHeight;
		if (pointed >= (int)menu.items.size() || (pointed >= 0 && menu.items[pointed].text == "-"))
			pointed = -1;

		_screen.copyRectToSurface(below, 0, 0, Common::Rect(below.w, below.h));
		_screen.fillRect(bar, kWhite);
		_screen.frameRect(Common::Rect(0, 0, kSize, kMenuHeight + 1), kBlack);

		for (uint i = 0; i < menus.size(); i++) {
			if (i == open)
				_screen.fillRect(menus[i].titleBox, kBlue);
			drawText(menus[i].title, menus[i].titleBox.left + 4, 1, i == open ? kWhite : kBlack);
		}

		Common::Rect frame = menu.box;
		frame.grow(1);
		_screen.fillRect(frame, kWhite);
		_screen.frameRect(frame, kBlack);

		for (uint i = 0; i < menu.items.size(); i++) {
			const MenuItem &item = menu.items[i];
			const Common::Rect row(menu.box.left, menu.box.top + 1 + i * kRowHeight, menu.box.right, menu.box.top + 1 + (i + 1) * kRowHeight);
			const byte color = (int)i == pointed ? kWhite : kBlack;

			if (item.text == "-") {
				for (int x = row.left; x < row.right; x += 2)
					_screen.setPixel(x, row.top + kRowHeight / 2, kBlack);
				continue;
			}

			if ((int)i == pointed)
				_screen.fillRect(row, kBlue);
			drawText(item.text, row.left + 4, row.top - 1, color);
			if (item.key)
				drawText(Common::String::format("/%c", item.key), row.right - 14, row.top - 1, color);
		}

		if (!pump())
			break;

		for (const auto &key : _input.keys) {
			if (key.keycode == Common::KEYCODE_ESCAPE)
				over = true;
			else if (key.keycode == Common::KEYCODE_LEFT || key.keycode == Common::KEYCODE_RIGHT)
				open = (open + menus.size() + (key.keycode == Common::KEYCODE_LEFT ? -1 : 1)) % menus.size();
		}

		if (_input.menu)
			over = true;

		if (_input.down || _input.pressed) {
			for (uint i = 0; i < menus.size(); i++) {
				if (menus[i].titleBox.contains(_input.pen))
					open = i;
			}

			if (_input.pressed && !bar.contains(_input.pen) && !menu.box.contains(_input.pen))
				over = true;
		}

		if (_input.released && menu.box.contains(_input.pen)) {
			const uint row = (_input.pen.y - menu.box.top - 1) / kRowHeight;

			if (row < menu.items.size() && menu.items[row].text != "-") {
				result = menu.items[row].id;
				over = true;
			}
		}
	}

	_screen.copyRectToSurface(below, 0, 0, Common::Rect(below.w, below.h));
	below.free();

	return result;
}

} // End of namespace Tim
