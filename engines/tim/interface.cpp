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

#include "common/archive.h"
#include "common/stream.h"
#include "common/textconsole.h"
#include "graphics/surface.h"

#include "tim/anm.h"
#include "tim/font.h"
#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/interface.h"
#include "tim/resource.h"

namespace Tim {

static const char *const kFrames = "CORNERS.BMP";

/** The pictures that a frame is made of, in order. */
enum FramePiece {
	kTopLeft = 0,
	kTop,
	kTopRight,
	kLeft,
	kRight,
	kBottomLeft,
	kBottom,
	kBottomRight
};

struct FrameStyle {
	byte first;
	byte fill;
};

static const FrameStyle kFrameStyles[] = {
	{0x00, 15}, {0x20, 5}, {0x28, 5}, {0x30, 15}, {0x08, 15}, {0, 0}, {0x38, 7}, {0x40, 5}, {0x48, 5}, {0x50, 15},
	{0x58, 15}, {0x10, 15}, {0x60, 11}, {0x68, 15}, {0x70, 11}, {0x78, 9}, {0x80, 2}, {0, 0}, {0, 0}, {0x88, 9}
};

/** Those that are drawn some other way. */
static const uint kStyleGoal = 5;
static const uint kStyleField = 15;
static const uint kStyleNone = 17;
static const uint kStylePaper = 18;
static const uint kStyleTitle = 19;
static const int kTitleMargin = 6;

static const uint kButtonFrame = 0x10;
static const uint kPressedFrame = 0x18;
static const byte kButtonFill = 15;

/** What is above the letters that stand out, and below them. */
static const byte kEdgeColor = 14;
static const byte kDarkEdgeColor = 6;
static const byte kShadowColor = 15;

/** From here up, how something looks is what it says. */
static const int kFirstText = 1000;

// Toolkit

Toolkit::Toolkit(TimArchive &archive, Renderer &renderer) : _archive(archive), _renderer(renderer) {
	for (uint i = 0; i < kFontCount; i++)
		_fonts[i] = new GameFont();
}

Toolkit::~Toolkit() {
	for (uint i = 0; i < kFontCount; i++)
		delete _fonts[i];

	for (Common::HashMap<Common::String, Animation *>::iterator it = _animations.begin(); it != _animations.end(); ++it)
		delete it->_value;
}

bool Toolkit::load() {
	static const char *const kFonts[kFontCount] = {"SYS12.FNT", "10X10NOP.FNT", "DESCRIPT.FNT"};

	for (uint i = 0; i < kFontCount; i++) {
		Common::SeekableReadStream *const stream = _archive.createReadStreamForMember(kFonts[i]);
		const bool good = stream && _fonts[i]->load(*stream);

		delete stream;

		if (!good)
			return false;
	}

	return _renderer.picture(kFrames, 0) != nullptr;
}

const Common::StringArray &Toolkit::lines(const Common::String &file) {
	if (!_texts.contains(file)) {
		Common::StringArray &found = _texts[file];
		Common::SeekableReadStream *const stream = _archive.createReadStreamForMember(Common::Path(file));

		if (stream) {
			while (!stream->eos() && !stream->err()) {
				Common::String line = stream->readLine();

				// One that goes on is put together with what follows.
				while (line.hasSuffix("\\") && !stream->eos()) {
					line.deleteLastChar();
					line += stream->readLine();
				}

				found.push_back(line);
			}
		} else {
			warning("Toolkit: there is no %s", file.c_str());
		}

		delete stream;
	}

	return _texts[file];
}

const Common::String &Toolkit::text(const Common::String &file, uint line) {
	const Common::StringArray &all = lines(file);

	return line >= 1 && line <= all.size() ? all[line - 1] : _nothing;
}

const Animation *Toolkit::animation(const Common::String &name) {
	Common::HashMap<Common::String, Animation *>::iterator it = _animations.find(name);

	if (it != _animations.end())
		return it->_value;

	Animation *animation = nullptr;
	Common::SeekableReadStream *const stream = _archive.createReadStreamForMember(Common::Path(name));

	if (stream) {
		animation = new Animation();

		if (!animation->load(*stream)) {
			delete animation;
			animation = nullptr;
		}

		delete stream;
	}

	if (!animation)
		warning("Toolkit: no use in %s", name.c_str());

	_animations[name] = animation;

	return animation;
}

Common::String Toolkit::plainText(const Common::String &text, TextStyle &style) {
	uint at = 0;

	while (at + 1 < text.size() && text[at] == '~') {
		const char code = toupper(text[at + 1]);

		at += 2;

		if (code == 'J' && at < text.size()) {
			switch (toupper(text[at++])) {
			case 'C':
				style.align = TextStyle::kCentered;
				break;
			case 'L':
				style.align = TextStyle::kLeft;
				break;
			case 'R':
				style.align = TextStyle::kRight;
				break;
			case 'X':
				style.align = TextStyle::kBlock;
				break;
			default:
				break;
			}
		} else {
			uint number = 0;

			while (at < text.size() && Common::isDigit(text[at]))
				number = number * 10 + text[at++] - '0';

			if (code == 'C')
				style.color = number;
			else if (code == 'S')
				style.edges = number;
		}
	}

	return text.substr(at);
}

void Toolkit::breakText(const Common::String &text, int width, uint font, Common::StringArray &lines) const {
	const GameFont &letters = this->font(font);
	Common::String line;

	for (uint at = 0; at <= text.size();) {
		// What comes up to the next space, which stays with it.
		Common::String word;
		bool ends = false;

		while (at < text.size() && text[at] == ' ')
			word += text[at++];

		while (at < text.size() && text[at] != ' ') {
			if (text[at] == '\\' && at + 1 < text.size() && text[at + 1] == 'n') {
				at += 2;
				ends = true;
				break;
			}

			if (text[at] == '\n') {
				at++;
				ends = true;
				break;
			}

			word += text[at++];
		}

		if (!line.empty() && letters.getStringWidth(line + word) > width) {
			lines.push_back(line);
			line.clear();

			while (word.hasPrefix(" "))
				word.deleteChar(0);
		}

		line += word;

		if (ends) {
			lines.push_back(line);
			line.clear();
		} else if (at >= text.size()) {
			lines.push_back(line);
			break;
		}
	}

	while (!lines.empty() && lines.back().empty())
		lines.pop_back();
}

void Toolkit::drawText(Graphics::Surface &dest, const Common::String &text, const Common::Rect &box, TextStyle style) const {
	const Common::String plain = plainText(text, style);
	const GameFont &letters = font(style.font);
	const int height = letters.getFontHeight();
	Common::StringArray lines;
	int widest = 0;

	breakText(plain, box.width(), style.font, lines);

	for (uint i = 0; i < lines.size(); i++)
		widest = MAX(widest, letters.getStringWidth(lines[i]));

	if (style.writing && lines.empty())
		lines.push_back("");

	int y = box.top;

	if (style.middle)
		y += (box.height() - (int)lines.size() * height) / 2 + 1;

	for (uint i = 0; i < lines.size(); i++, y += height) {
		int x = box.left;

		if (style.align == TextStyle::kCentered)
			x += (box.width() - widest) / 2 + (widest - letters.getStringWidth(lines[i])) / 2;
		else if (style.align == TextStyle::kBlock)
			x += (box.width() - widest) / 2;
		else if (style.align == TextStyle::kRight)
			x += box.width() - letters.getStringWidth(lines[i]);

		for (uint k = 0; k < lines[i].size(); k++) {
			const byte letter = lines[i][k];

			if (style.edges >= 2) {
				letters.drawChar(&dest, letter, x - 1, y - 1, style.edges == 2 ? kDarkEdgeColor : kEdgeColor);
				letters.drawChar(&dest, letter, x + 1, y + 1, kShadowColor);
			}

			letters.drawChar(&dest, letter, x, y, style.color);
			x += letters.getCharWidth(letter);
		}

		if (style.writing && i + 1 == lines.size())
			dest.fillRect(Common::Rect(x, y, x + 1, MIN<int>(y + height, dest.h)), style.color);
	}
}

void Toolkit::drawFramed(Graphics::Surface &dest, const Common::Rect &box, uint firstPicture, byte fill) const {
	const Graphics::Surface *pieces[8];

	for (uint i = 0; i < ARRAYSIZE(pieces); i++) {
		pieces[i] = _renderer.picture(kFrames, firstPicture + i);

		if (!pieces[i])
			return;
	}

	const Common::Rect shown = box.findIntersectingRect(Common::Rect(dest.w, dest.h));

	if (shown.isEmpty())
		return;

	Graphics::Surface area = dest.getSubArea(shown);
	const int left = box.left - shown.left;
	const int top = box.top - shown.top;
	const int right = left + box.width();
	const int bottom = top + box.height();

	if (left + pieces[kLeft]->w < right - pieces[kRight]->w && top + pieces[kTop]->h < bottom - pieces[kBottom]->h)
		area.fillRect(Common::Rect(left + pieces[kLeft]->w, top + pieces[kTop]->h, right - pieces[kRight]->w,
								   bottom - pieces[kBottom]->h), fill);

	// The sides are drawn as many times as they fit, and the corners cover
	// what is too much of the last.
	for (int x = left + pieces[kTopLeft]->w; x < right - pieces[kTopRight]->w; x += pieces[kTop]->w)
		_renderer.blit(area, *pieces[kTop], x, top);

	for (int x = left + pieces[kBottomLeft]->w; x < right - pieces[kBottomRight]->w; x += pieces[kBottom]->w)
		_renderer.blit(area, *pieces[kBottom], x, bottom - pieces[kBottom]->h);

	for (int y = top + pieces[kTopLeft]->h; y < bottom - pieces[kBottomLeft]->h; y += pieces[kLeft]->h)
		_renderer.blit(area, *pieces[kLeft], left, y);

	for (int y = top + pieces[kTopRight]->h; y < bottom - pieces[kBottomRight]->h; y += pieces[kRight]->h)
		_renderer.blit(area, *pieces[kRight], right - pieces[kRight]->w, y);

	_renderer.blit(area, *pieces[kTopLeft], left, top);
	_renderer.blit(area, *pieces[kTopRight], right - pieces[kTopRight]->w, top);
	_renderer.blit(area, *pieces[kBottomLeft], left, bottom - pieces[kBottomLeft]->h);
	_renderer.blit(area, *pieces[kBottomRight], right - pieces[kBottomRight]->w, bottom - pieces[kBottomRight]->h);
}

void Toolkit::drawBox(Graphics::Surface &dest, const Common::Rect &box, uint style) const {
	if (style < ARRAYSIZE(kFrameStyles) && style != kStyleGoal && style != kStyleNone && style != kStylePaper)
		drawFramed(dest, box, kFrameStyles[style].first, kFrameStyles[style].fill);
}

void Toolkit::drawWallpaper(Graphics::Surface &dest, const Common::Rect &area, const Paper &paper, byte color) const {
	static const int kPaperLeft = -16;
	static const int kPaperTop = -23;

	// What is below the board is covered on its own.
	static const int kBoardBottom = 377;

	const Graphics::Surface *const picture = _renderer.picture(paper.file, paper.picture);
	const Common::Rect shown = area.findIntersectingRect(Common::Rect(dest.w, dest.h));

	if (!picture || shown.isEmpty())
		return;

	Graphics::Surface place = dest.getSubArea(shown);

	place.fillRect(Common::Rect(place.w, place.h), color);

	const auto cover = [&](int from, int top, int bottom) {
		if (top >= bottom)
			return;

		Graphics::Surface part = place.getSubArea(Common::Rect(0, top - shown.top, place.w, bottom - shown.top));

		for (int y = from; y < bottom; y += picture->h) {
			for (int x = kPaperLeft; x < shown.right; x += picture->w)
				_renderer.blit(part, *picture, x - shown.left, y - top);
		}
	};

	cover(kPaperTop, shown.top, MIN<int>(shown.bottom, kBoardBottom));
	cover(kBoardBottom + 1 - picture->h, MAX<int>(shown.top, kBoardBottom), shown.bottom);
}

void Toolkit::dim(Graphics::Surface &dest, const Common::Rect &area) {
	for (int y = area.top; y < area.bottom; y++) {
		byte *const line = (byte *)dest.getBasePtr(0, y);

		for (int x = area.left + ((y - area.top) & 1); x < area.right; x += 2)
			line[x] = 0;
	}
}

// What there is on a screen

void InterfaceItem::move(int dx, int dy) {
	box.translate(dx, dy);
	textBox.translate(dx, dy);
}

Interface::Interface(Toolkit &toolkit, const Common::String &name) :
	_toolkit(toolkit), _animation(nullptr), _paperColor(0) {
	Common::SeekableReadStream *const stream = SearchMan.createReadStreamForMember(Common::Path(name + ".ITF"));

	if (!stream || !load(*stream)) {
		warning("Interface: no use in %s", name.c_str());
		_items.clear();
	}

	delete stream;
}

bool Interface::load(Common::SeekableReadStream &stream) {
	/** Since when there are things that are not in the animation. */
	static const uint16 kWithOwnLooks = 0x44f;
	static const uint16 kWithPlaces = 0x44e;

	if (stream.readUint32BE() != MKTAG('I', 'T', 'F', ':'))
		return false;

	stream.readUint32LE(); // size
	stream.readUint16LE(); // "TB"

	const uint16 version = stream.readUint16LE();
	const Common::String animation = stream.readString();
	const uint count = stream.readUint16LE();

	if (!animation.empty())
		_animation = _toolkit.animation(animation);

	stream.skip(count * 2); // the kinds, which are there again with the rest

	for (uint i = 0; i < count && !stream.err() && !stream.eos(); i++) {
		InterfaceItem item;

		item.kind = stream.readUint16LE();
		item.id = stream.readUint16LE();
		item.tip = stream.readSint16LE();
		item.box.left = stream.readSint16LE();
		item.box.top = stream.readSint16LE();
		item.box.right = item.box.left + stream.readUint16LE();
		item.box.bottom = item.box.top + stream.readUint16LE();
		item.isArt = version < kWithOwnLooks || stream.readUint16LE();
		item.look = stream.readSint16LE();

		if (version >= kWithPlaces) {
			item.artX = stream.readSint16LE();
			item.artY = stream.readSint16LE();
		}

		if (item.kind == InterfaceItem::kField) {
			stream.skip(6); // its colours
			item.textBox.left = stream.readSint16LE();
			item.textBox.top = stream.readSint16LE();
			item.textBox.right = item.textBox.left + stream.readUint16LE();
			item.textBox.bottom = item.textBox.top + stream.readUint16LE();
			item.textFlags = stream.readUint16LE();
			stream.readUint16LE(); // the color of the text
		}

		_items.push_back(item);
	}

	return !stream.err() && _items.size() == count;
}

void Interface::add(uint16 id, uint16 kind, const Common::Rect &box, bool isArt, int16 look, bool behind) {
	InterfaceItem item;

	item.id = id;
	item.kind = kind;
	item.box = box;
	item.isArt = isArt;
	item.look = look;
	_items.insert_at(behind ? _items.size() : 0, item);
}

void Interface::addPaper(const Common::Rect &screen) {
	add(0, InterfaceItem::kPicture, screen, false, kStylePaper, true);
}

InterfaceItem *Interface::item(uint16 id) {
	for (uint i = 0; i < _items.size(); i++) {
		if (_items[i].id == id)
			return &_items[i];
	}

	return nullptr;
}

const InterfaceItem *Interface::item(uint16 id) const {
	return const_cast<Interface *>(this)->item(id);
}

void Interface::show(uint16 id, bool shown) {
	InterfaceItem *const found = item(id);

	if (found)
		found->hidden = !shown;
}

void Interface::setText(uint16 id, const Common::String &text) {
	InterfaceItem *const found = item(id);

	if (found)
		found->setText(text);
}

void Interface::move(int dx, int dy) {
	for (uint i = 0; i < _items.size(); i++)
		_items[i].move(dx, dy);
}

uint16 Interface::buttonAt(int x, int y, bool near) const {
	static const int kButtonSlack = 6;

	Nearest nearest(x, y, near ? _toolkit.touch().slack(kButtonSlack) : 0);

	for (uint i = 0; i < _items.size(); i++) {
		if (!_items[i].hidden && !_items[i].disabled && _items[i].isButton())
			nearest.add(_items[i].id, _items[i].box);
	}

	return nearest.found() ? nearest.id() : 0;
}

const InterfaceItem *Interface::tipAt(int x, int y) const {
	for (uint i = 0; i < _items.size(); i++) {
		if (!_items[i].hidden && _items[i].isButton() && _items[i].box.contains(x, y))
			return &_items[i];
	}

	return nullptr;
}

void Interface::draw(Graphics::Surface &dest, uint16 pressed) const {
	for (int i = (int)_items.size() - 1; i >= 0; i--) {
		if (!_items[i].hidden)
			drawItem(dest, _items[i], pressed && _items[i].id == pressed);
	}
}

void Interface::drawItem(Graphics::Surface &dest, const InterfaceItem &item, bool pressed) const {
	if (item.isArt) {
		if (!_animation)
			return;

		const int start = _animation->startOf(item.look);
		uint picture = item.picture + (item.kind == InterfaceItem::kSwitch ? item.on : pressed);

		// Some lamps go on and off little by little.
		if (item.kind == InterfaceItem::kSwitch && start >= 0) {
			static const uint kLampPictures = 7;
			static const uint kLit = 6;
			static const uint kLitPressed = 4;
			uint length = 1;

			while (start + length < _animation->length() && !_animation->sequenceAt(start + length))
				length++;

			if (length >= kLampPictures)
				picture = item.on ? (pressed ? kLitPressed : kLit) : pressed;
		}

		if (start >= 0)
			_toolkit.renderer().drawAnimation(dest, *_animation, _animation->frameFor(start + picture),
											  item.box.left + item.artX, item.box.top + item.artY);

		return;
	}

	TextStyle style;
	Common::Rect box = item.box;

	if (item.kind == InterfaceItem::kField) {
		static const byte kFieldFrames[][3] = {{2, 0x80, 2}, {3, 0, 15}, {4, 0x78, 9}, {15, 0x78, 9}, {14, 0x70, 11}};
		uint frame = 0x20;
		byte fill = 5;

		for (uint i = 0; i < ARRAYSIZE(kFieldFrames); i++) {
			if (kFieldFrames[i][0] == item.look) {
				frame = kFieldFrames[i][1];
				fill = kFieldFrames[i][2];
			}
		}

		if (item.look == (int)kStyleGoal)
			dest.fillRect(box, 15);
		else
			_toolkit.drawFramed(dest, box, frame, fill);

		if (!item.text.empty() || item.writing) {
			style.align = item.textFlags & 0x100 ? TextStyle::kCentered : TextStyle::kLeft;
			style.middle = (item.textFlags & 0x200) != 0;
			style.writing = item.writing;
			style.color = item.look == (int)kStyleGoal ? 0 : 15;
			_toolkit.drawText(dest, item.text, item.textBox, style);
		}

		return;
	}

	if (item.isButton() && item.look >= kFirstText) {
		_toolkit.drawFramed(dest, box, pressed ? kPressedFrame : kButtonFrame, kButtonFill);
		box.translate(0, pressed ? 4 : 1);
	} else if (item.look < kFirstText) {
		if (item.look == (int)kStylePaper) {
			_toolkit.drawWallpaper(dest, item.box, _paper, _paperColor);
			return;
		}

		_toolkit.drawBox(dest, box, item.look);

		if (item.look != (int)kStyleGoal && item.look != (int)kStyleNone && !item.ownText)
			return;
	}

	// The boxes to write in are dark.
	if (item.look == (int)kStyleField || item.look == (int)kStyleTitle)
		style.color = 15;

	if (item.look >= kFirstText) {
		style.font = (item.look / 1000) % 10 - 1;
		style.edges = item.look / 10000;
	}

	box.translate(item.textX, item.textY);

	if (item.look == (int)kStyleTitle)
		box.grow(-kTitleMargin);

	_toolkit.drawText(dest, item.ownText ? item.text : _toolkit.message(item.look % 1000), box, style);
}

} // End of namespace Tim
