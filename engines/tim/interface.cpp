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
#include "common/debug.h"
#include "common/stream.h"
#include "common/textconsole.h"
#include "graphics/surface.h"

#include "tim/anm.h"
#include "tim/font.h"
#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/interface.h"
#include "tim/level.h"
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

Toolkit::Toolkit(TimArchive &archive, Renderer &renderer) : _archive(archive), _renderer(renderer),
	_latest(renderer.isDrawnAnew()) {
}

Toolkit::~Toolkit() {
	for (uint i = 0; i < _fonts.size(); i++)
		delete _fonts[i];

	for (Common::HashMap<Common::String, Animation *>::iterator it = _animations.begin(); it != _animations.end(); ++it)
		delete it->_value;

	for (Common::HashMap<Common::String, Graphics::Surface *>::iterator it = _papers.begin(); it != _papers.end(); ++it) {
		it->_value->free();
		delete it->_value;
	}
}

bool Toolkit::load() {
	static const char *const kFonts[2][kFontCount] = {
		{"SYS12.FNT", "10X10NOP.FNT", "DESCRIPT.FNT"},
		{"GENERICTEXT.TBF", "GENERIC.TBF", "PARTSBIN.TBF"}
	};

	for (uint i = 0; i < kFontCount; i++) {
		if (fontNamed(kFonts[_latest][i]) != i)
			return false;
	}

	return _latest || _renderer.picture(kFrames, 0) != nullptr;
}

uint Toolkit::fontNamed(const Common::String &name) {
	if (_fontNumbers.contains(name))
		return _fontNumbers[name];

	Common::SeekableReadStream *const stream = _archive.createReadStreamForMember(Common::Path(name));
	GameFont *const font = new GameFont();
	uint number = 0;

	if (stream && font->load(*stream)) {
		number = _fonts.size();
		_fonts.push_back(font);
	} else {
		warning("Toolkit: no use in %s", name.c_str());
		delete font;

		// There is nothing to write with at all.
		if (_fonts.empty())
			number = kFontCount;
	}

	delete stream;
	_fontNumbers[name] = number;

	return number;
}

/** Where Contraptions has what the others say, by the numbers they have for it. */
static const struct {
	uint16 number;
	byte section;
	byte line;
} kLatestMessages[] = {
	{87, 4, 10}, {88, 4, 11}, {89, 4, 14}, {90, 4, 12}, {100, 3, 12}, {101, 3, 13}, {107, 0, 0}, {112, 3, 9}, {113, 0, 9},
	{114, 0, 2}, {115, 0, 3}, {116, 3, 4}, {117, 3, 10}, {118, 0, 11}, {119, 0, 8}, {120, 3, 11}, {121, 0, 12}, {132, 4, 3},
	{133, 4, 4}, {134, 4, 5}, {136, 4, 2}, {137, 3, 16}, {138, 4, 13}, {143, 4, 7}, {146, 3, 17}, {152, 3, 0}, {153, 3, 8},
	{154, 3, 6}, {174, 1, 1}, {175, 1, 0}, {178, 4, 9}, {209, 2, 10}, {210, 2, 0}, {259, 4, 15}, {265, 4, 1}
};

const Common::String &Toolkit::message(uint number) {
	if (!_latest)
		return text("INTRFACE.RES", number);

	for (uint i = 0; i < ARRAYSIZE(kLatestMessages); i++) {
		if (kLatestMessages[i].number == number)
			return message(kLatestMessages[i].section, kLatestMessages[i].line);
	}

	return _nothing;
}

const Common::String &Toolkit::message(uint section, uint line) {
	if (_messages.empty()) {
		const Common::StringArray &all = lines("CONTRAPTIONS.TBT");
		uint sections = 0;

		// Each section starts with its name, and each message with its number.
		for (uint i = 0; i < all.size(); i++) {
			if (all[i].hasPrefix("#"))
				sections++;
			else if (sections && all[i].size() > 3 && Common::isDigit(all[i][0]))
				_messages[sections - 1].push_back(all[i].substr(3));
		}
	}

	return _messages.contains(section) && line < _messages[section].size() ? _messages[section][line] : _nothing;
}

const Common::StringArray &Toolkit::lines(const Common::String &file) {
	if (!_texts.contains(file)) {
		Common::StringArray &found = _texts[file];
		Common::SeekableReadStream *const stream = _archive.createReadStreamForMember(Common::Path(_renderer.fileNamed(file)));

		if (stream) {
			while (!stream->eos() && !stream->err()) {
				Common::String line = stream->readLine();

				// One that goes on is put together with what follows.
				while (line.hasSuffix("\\") && !stream->eos()) {
					line.deleteLastChar();
					line += stream->readLine();
				}

				// Some of Contraptions have their quotes as in a program.
				if (isLatest())
					Common::replace(line, "\\\"", "\"");

				found.push_back(line);
			}
		} else {
			warning("Toolkit: there is no %s", file.c_str());
		}

		delete stream;
	}

	return _texts[file];
}

uint32 Toolkit::boardColor(const Graphics::Surface &dest, uint32 color) const {
	static const uint32 kUsualOne = 3, kInItsPlace = 106;

	if (color >= Level::kMixedColor)
		return dest.format.RGBToColor((color >> 10 & 31) << 3, (color >> 5 & 31) << 3, (color & 31) << 3);

	// Contraptions has another one instead of that which most have.
	return _renderer.color(dest, color == kUsualOne && isLatest() ? kInItsPlace : color);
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
	Common::SeekableReadStream *const stream = _archive.createReadStreamForMember(Common::Path(_renderer.fileNamed(name)));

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

		// The last ones leave no line that is as wide as it could be.
		if (!line.empty() && letters.getStringWidth(line + word) > (isLatest() ? width - 1 : width)) {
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
	const uint32 color = style.ink < 0 ? _renderer.color(dest, style.color) : dest.format.RGBToColor(style.ink >> 16, style.ink >> 8, style.ink);
	const GameFont &letters = font(style.font);
	const int height = letters.getFontHeight();
	Common::StringArray lines;
	int widest = 0;

	if (style.shadow != Common::Point()) {
		TextStyle behind = style;
		Common::Rect there = box;

		behind.shadow = Common::Point();
		behind.ink = 0xffffff;
		behind.writing = false;
		drawText(dest, text, there, behind);

		// What is in front is what moves.
		there.translate(-style.shadow.x, -style.shadow.y);
		behind = style;
		behind.shadow = Common::Point();
		drawText(dest, text, there, behind);
		return;
	}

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
				letters.drawChar(&dest, letter, x - 1, y - 1, _renderer.color(dest, style.edges == 2 ? kDarkEdgeColor : kEdgeColor));
				letters.drawChar(&dest, letter, x + 1, y + 1, _renderer.color(dest, kShadowColor));
			}

			letters.drawChar(&dest, letter, x, y, color);
			x += letters.getCharWidth(letter);
		}

		if (style.writing && i + 1 == lines.size())
			dest.fillRect(Common::Rect(x, y, x + 1, MIN<int>(y + height, dest.h)), color);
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

const Graphics::Surface *Toolkit::paperTile(const Paper &paper, byte color) {
	const Common::String name = Common::String::format("%s:%u:%u", paper.file, paper.picture, color);
	const Graphics::Surface *const picture = _renderer.picture(paper.file, paper.picture);

	if (!_papers.contains(name) && picture && picture->w && picture->h) {
		Graphics::Surface *const tile = new Graphics::Surface();

		tile->create(picture->w, picture->h, picture->format);
		tile->fillRect(Common::Rect(tile->w, tile->h), color);
		_renderer.blit(*tile, *picture, 0, 0);
		_papers[name] = tile;
	}

	return _papers.getValOrDefault(name, nullptr);
}

void Toolkit::dim(Graphics::Surface &dest, const Common::Rect &area) const {
	if (dest.format.bytesPerPixel == 4) {
		// There are enough colours for a darker one of each.
		for (int y = area.top; y < area.bottom; y++) {
			uint32 *const line = (uint32 *)dest.getBasePtr(0, y);

			for (int x = area.left; x < area.right; x++) {
				byte red, green, blue;

				dest.format.colorToRGB(line[x], red, green, blue);
				line[x] = dest.format.RGBToColor(red / 2, green / 2, blue / 2);
			}
		}

		return;
	}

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

/** The files that Contraptions has for the screens of the others. */
static const char *const kLatestFiles[][2] = {
	{"MAINMENU", "MAINMENU.TBI"},
	{"PUZZDISP", "CONTRAPTITLE.TBI"},
	{"PUZZSOLV", "CONTRAPTIONSOLVED.TBI"},
	{"PLAY", "PLAYFIELDCONTRAP.TBI"},
	{"PLAYTWO", "PLAYFIELD2PLAY.TBI"},
	{"BUILD", "PLAYFIELDBUILD.TBI"},
	{"BUILDGUIDED", "PLAYFIELDHOWTO.TBI"},
	{"DOSBOX", "CONTRAPSELECT.TBI"},
	{"HTLOCK", "LOCKING.TBI"},
	{"LOADSAVE", "SAVELOAD.TBI"},
	{"GRAVITY", "ENVIRONMENT.TBI"},
	{"HINT", "HINTS.TBI"},
	{"HINTMAKE", "HINTMAKE.TBI"},
	{"HINTPROMPT", "HINTPROMPT.TBI"},
	{"SIGNIN", "SIGNIN.TBI"},
	{"INFO", "INFOPART.TBI"},
	{"HELP", "PROFHOWTO.TBI"},
	{"BINSOLVE", "PROFTYPESOLVED.TBI"},
	{"INTRO", "PROFINTRO.TBI"},
	{"BUTTONHELP", "PROFPLAYFIELDHELP.TBI"},
	{"SOLVE", "SOLUTIONDIALOGMN.TBI"},
	{"SOLVEMORE", "SOLUTIONDIALOGMA.TBI"},
	{"SOLVESTAYS", "SOLUTIONDIALOGSN.TBI"},
	{"SOLVESTAYSMORE", "SOLUTIONDIALOGSA.TBI"},
	{"PROG87", "PROGBALLDIALOG.TBI"},
	{"PROG108", "PROGPAINTDIALOG.TBI"},
	{"PROG", "PROGPARTSDIALOG.TBI"},
	{"HEDTOHED", "SIGNIN2PLAY.TBI"},
	{"GAMES", "SIGNIN2PLAYGAMES.TBI"},
	{"USERPREF", "PREFERENCES.TBI"},
	{"PREFGRAPHICS", "PREFGRAPHICS.TBI"},
	{"PREFSOUND", "PREFSOUND.TBI"},
	{"PREFMUSIC", "PREFMUSIC.TBI"},
	{"DIPLOMASOLVED", "PROFSOLVED.TBI"},
	{"DIPLOMANAME", "PROFGETNAME.TBI"},
	{"DIPLOMA", "PROFCERT.TBI"},
	{"DIPLOMABACK", "PROFCOMEBACK.TBI"}
};

/**
 * What there is to use on them, by the numbers that the others have. Which of
 * the screens it is comes first in the names, and is left out for those that
 * are on all the boards.
 */
static const struct {
	const char *name;
	uint16 id;
	const char *file; ///< where others have the same name
} kLatestItems[] = {
	{"MM_HELP", 0x3e88, nullptr}, {"MM_PLAY", 0x3e8a, nullptr}, {"MM_BUILD", 0x3e8b, nullptr},
	{"MM_TWOPLAYER", 0x3e8c, nullptr}, {"MM_SIGNIN", 0x3e8e, nullptr}, {"MM_HOW", 0x3e8f, nullptr},
	{"MM_EXIT", 0x3e90, nullptr}, {"MM_PREF", 0x3e92, nullptr}, {"MM_PLAY_SOUND", kSayAgain, nullptr},
	{"MM_SOUND", kSayAgain, nullptr}, {"MAIN_MENU_DIPLOMA", 0x3e93, nullptr}, {"MM_PUZZLE_SWAP", 0x3e94, nullptr},
	{"CT_TYPE", 0x84d2, nullptr}, {"CT_TITLE", 0x84d3, nullptr}, {"CT_OK", 0x84d4, nullptr},
	{"CS_RESTART", 0x426a, nullptr}, {"CS_NEXT", 0x426b, nullptr}, {"CS_REPLAY", 0x426c, nullptr},
	{"CS_SHOW_SOLUTION", 0x426d, nullptr},
	{"CC_LISTBOX", 0x32cc, nullptr}, {"CC_LOAD", 0x32df, nullptr}, {"CC_BACK", 0x32ca, nullptr},
	{"CC_TYPE", 0x32e4, nullptr}, {"CC_RED_BUTTON", 0x32e6, nullptr}, {"CC_TYPE_LIST", 0x32e7, nullptr},
	{"LK_LOCK", 0x791c, nullptr}, {"LK_LOCK_ANIM", 0x791c, nullptr}, {"LK_UNLOCK", 0x791d, nullptr},
	{"LK_UNLOCK_ANIM", 0x791d, nullptr}, {"LK_BACK", 0x791f, nullptr},
	{"SL_SAVE", 0x36b5, nullptr}, {"SL_SAVE_ANIM", 0x36b5, nullptr}, {"SL_LOAD", 0x36b7, nullptr},
	{"SL_LOAD_ANIM", 0x36b7, nullptr}, {"SL_BACK", 0x36b8, nullptr},
	{"EN_BACK", 0x4657, nullptr}, {"EN_PICTURE", 0x465b, nullptr}, {"EN_PREV", 0x465c, nullptr}, {"EN_NEXT", 0x465d, nullptr},
	{"HI_TEXT", 0x5273, nullptr}, {"HI_BACK", 0x5271, nullptr}, {"HI_PUSHHERE", kSayAgain, nullptr},
	{"HM_TEXT", 0x5273, nullptr}, {"HM_PLACEHINT", 0x5279, nullptr}, {"HM_DELETE", 0x5275, nullptr}, {"HM_BACK", 0x5276, nullptr},
	{"HP_SHOWHINTS", 0x5279, nullptr}, {"HP_HIDEHINTS", 0x5274, nullptr}, {"HP_NEWHINT", 0x5278, nullptr}, {"HP_BACK", 0x5271, nullptr},
	{"SI_LIST", 0x61aa, nullptr}, {"SI_ENTRY", 0x61ab, nullptr}, {"SI_NEXT", 0x61af, nullptr}, {"SI_BACK", 0x61b0, nullptr},
	{"SI_RED_BUTTON", 0x61b3, nullptr}, {"DI_DELETE", 0x61b4, nullptr},
	{"PI_TITLE", 0x55fb, nullptr}, {"PI_TEXT", 0x55fe, nullptr}, {"PI_PICTURE", 0x55fa, nullptr}, {"IP_OK", 0x55f5, nullptr},
	{"PI_TEXTBOX", kSpoken, nullptr}, {"PI_NEXT", 0x5703, nullptr}, {"PI_BACK", 0x5704, nullptr}, {"PI_DONE", 0x5705, nullptr},
	{"PI_PLAYSOUND", kSayAgain, nullptr}, {"PI_PART_ICON", 0x5706, nullptr}, {"PH_PLAYSOUND", kSayAgain, nullptr},
	{"PH_LIST", kSpoken, nullptr}, {"PH_NEXT", 0x5a47, "PROFHOWTO.TBI"}, {"PH_BACK", 0x5a49, "PROFHOWTO.TBI"},
	{"PH_HELP", 0x5a48, "PROFHOWTO.TBI"},
	{"PH_TEXTBOX", kSpoken, nullptr}, {"PH_NEXT", 0x7d08, "PROFTYPESOLVED.TBI"},
	{"PH_HELP", 0x5703, "PROFPLAYFIELDHELP.TBI"}, {"PH_BACK", 0x5704, "PROFPLAYFIELDHELP.TBI"},
	{"PP_BALL_APPLY", 0x5dc4, nullptr}, {"PP_BALL_HELP", 0x5e0f, nullptr}, {"PP_BALL_NEXT", 0x5dc3, nullptr},
	{"PP_BALL_PREV", 0x5dc2, nullptr}, {"PP_BALL_PICTURE", 0x5dc1, nullptr}, {"PP_PAINT_PICTURE", 0x5dc1, nullptr},
	{"PP_PAINT_APPLY", 0x5dc4, nullptr}, {"PP_OTHERS_PICTURE", 0x5dc1, nullptr}, {"PP_OTHERS_APPLY", 0x5dc4, nullptr},
	{"SPP_ENTRY", 0x4e26, nullptr}, {"SPP_TIMELENGTH", 0x4e22, nullptr}, {"SPP_NEXT", 0x4e29, nullptr}, {"SPP_BACK", 0x4e2a, nullptr},
	{"SPP_INCREASE", 0x4e30, nullptr}, {"SPP_DECREASE", 0x4e2f, nullptr},
	{"SPG_NUMGAMES", 0x4e22, nullptr}, {"SPG_NEXT", 0x4e29, nullptr}, {"SPG_BACK", 0x4e2a, nullptr},
	{"SPG_INCREASE", 0x4e30, nullptr}, {"SPG_DECREASE", 0x4e2f, nullptr},
	{"PREF_BACK", 0x7201, nullptr}, {"PREF_APPLY", 0x7202, nullptr}, {"PREF_GRAPHICS", 0x7203, nullptr},
	{"PREF_SOUND", 0x7204, nullptr}, {"PREF_MUSIC", 0x7205, nullptr},
	{"PG_SCENERY_ON", 0x7210, nullptr}, {"PG_SCENERY_OFF", 0x7211, nullptr}, {"PG_TOOLTIPS_ON", 0x7212, nullptr},
	{"PG_TOOLTIPS_OFF", 0x7213, nullptr}, {"PG_INFO_ON", 0x7214, nullptr}, {"PG_INFO_OFF", 0x7215, nullptr},
	{"PG_FULLSCREEN_ON", 0x7230, nullptr}, {"PG_FULLSCREEN_OFF", 0x7231, nullptr},
	{"PS_ON", 0x7216, nullptr}, {"PS_OFF", 0x7217, nullptr}, {"PM_DIGITAL", 0x7218, nullptr}, {"PM_NONE", 0x7219, nullptr},
	{"PS_PLAY_SOUND", 0x721a, nullptr}, {"PS_LIST", 0x721b, nullptr}, {"PM_LIST", 0x721c, nullptr},
	{"PS_PROFESSOR_ON", 0x7232, nullptr}, {"PS_PROFESSOR_MUFFLED", 0x7233, nullptr}, {"PS_PROFESSOR_OFF", 0x7234, nullptr},
	{"PROF_SOLVED_LIST", kSpoken, nullptr}, {"PROF_SOLVED_BUTN", kSayAgain, nullptr}, {"PROF_SOLVED_NEXT", 0x5733, nullptr},
	{"PROF_GETNAME_LIST", kSpoken, nullptr}, {"PROF_GETNAME_HORN_BUTN", kSayAgain, nullptr}, {"PROF_GETNAME_NEXT", 0x5733, nullptr},
	{"PROF_GETNAME_EDIT_BOX", 0x5735, nullptr},
	{"PROF_COMEBACK_LIST", kSpoken, nullptr}, {"PROF_COMEBACK_HORN_BUTN", kSayAgain, nullptr}, {"PROF_COMEBACK_NEXT_BUTN", 0x5733, nullptr},
	{"PROF_COMEBACK_BACK", 0x5734, nullptr},
	{"PROF_DLG_MAINMENU", 0x5736, nullptr}, {"PROF_DLG_PRINT", 0x5737, nullptr}, {"PROF_DLG_WEBLIST", 0x573a, nullptr}, {"PROF_DLG_TEXT", 0x5738, nullptr},
	{"PROF_DIPLOMA_DATE", 0x5739, nullptr}
};

/** What has the same in white behind it, and how far to the left and down that is. */
static const struct {
	const char *name;
	int16 left;
	int16 down;
} kLatestShadows[] = {
	{"CC_LISTBOX", 2, 2}, {"CC_TITLE", 1, 2}, {"CC_TYPE_LABEL", 2, 2}, {"CC_TYPE_LIST", 3, 3},
	{"SI_TITLE", 2, 2}, {"SI_ENTRY_LABEL", 2, 2}, {"SI_LIST_TITLE", 2, 3}, {"SI_LIST_UNDERSCORE", 2, 3}, {"SI_LIST", 2, 3},
	{"PH_TITLE", 1, 1}, {"PB_TITLE", 1, 1}, {"PF2_TITLE", 1, 1}, {"PC_TITLE", 1, 1}
};

/** The same for what they have on the boards, without what they start with. */
static const struct {
	const char *name;
	uint16 id;
} kLatestBoardItems[] = {
	{"START", 0x2afb}, {"OPTIONS", 0x2afc}, {"HIDE_OPTIONS", 0x2afc}, {"MAINMENU", 0x2afd}, {"END_TURN", 0x2b02},
	{"LOAD", 0x2712}, {"SAVELOAD", 0x2712}, {"PREFERENCES", 0x2713}, {"ENVIRONMENT", 0x2714}, {"CLEAR", 0x2715},
	{"LOCK", 0x2718}, {"PROFESSOR", 0x2719}, {"HINTS", 0x271a}, {"HELP", 0x2716}, {"TESTRUN", 0x271b}, {"GOAL", 0x2b12}
};

/** And for what they have for a solution, whatever kind it is. */
static const struct {
	const char *name;
	uint16 id;
} kLatestSolutionItems[] = {
	{"APPLY", 0x4a3d}, {"NOT_IN_SOLUTION", 0x4a44}, {"OFF_TOP", 0x4a45}, {"OFF_BOTTOM", 0x4a4d}, {"OFF_SCREEN", 0x4a4e},
	{"NEXT", 0x4a54}, {"PREV", 0x4a55}, {"ADVANCED", 0x4a56}, {"NORMAL", 0x4a56}, {"PICTURE", 0x4a57},
	{"TYPE_ENTRY", 0x4a58}, {"PART_NAME", 0x4a4c}, {"DELAY", 0x4a5e}, {"POSITION", 0x4a5f}, {"PART_COUNT", 0x4a60},
	{"PART_COUNT_ENTRY", 0x4a64}, {"DELAY_ENTRY", 0x4a65}, {"TYPE", 0x4a66}
};

/** What the bars to go on and back with do: less, more, their knobs, and what those move on. */
static const struct {
	const char *name;
	uint16 ids[4];
} kLatestScrollers[] = {
	{"PARTSBIN_SCROLL2", {0x2af9, 0x2afa, 0x2b16, 0x2b17}},
	{"PARTSBIN_SCROLL", {0x2af9, 0x2afa, 0x2b13, 0x2b14}},
	{"GOAL_SCROLL", {0x2b10, 0x2b11, 0x2b18, 0x2b19}},
	{"CC_SCROLLBAR", {0x32d5, 0x32d4, 0x32f0, 0x32f1}},
	{"SI_SCROLLBAR", {0x61ad, 0x61ae, 0x61c0, 0x61c1}},
	{"PI_SCROLLBAR", {0x55fd, 0x55fc, 0x5601, 0x5602}},
	{"PH_SCROLLBAR", {0x55fd, 0x55fc, 0x5601, 0x5602}},
	{"PROF_SOLVED_SCROLLBAR", {0x55fd, 0x55fc, 0x5601, 0x5602}},
	{"PROF_GETNAME_SCROLLBAR", {0x55fd, 0x55fc, 0x5601, 0x5602}},
	{"PROF_COMEBACK_SCROLLBAR", {0x55fd, 0x55fc, 0x5601, 0x5602}},
	{"TITLE_SCROLLBAR", {0x55fd, 0x55fc, 0x5601, 0x5602}},
	{"EN_GRAVITY", {0x4660, 0x4661, 0x4656, 0x4654}},
	{"EN_AIRPRESSURE", {0x4662, 0x4663, 0x4655, 0x4653}},
	{"PP_BALL_MASS", {0x5df8, 0x5df9, 0x5e00, 0x5df6}},
	{"PP_BALL_ELASTICITY", {0x5def, 0x5df0, 0x5dfe, 0x5ded}},
	{"PP_BALL_DENSITY", {0x5de6, 0x5de7, 0x5dff, 0x5de4}},
	{"PP_BALL_FRICTION", {0x5e0b, 0x5e0e, 0x5e0d, 0x5e0c}},
	{"PP_PAINT_SLIDER", {0x5e03, 0x5e04, 0x5e09, 0x5e02}},
	{"PP_OTHERS_SCROLLBAR", {0x5dc2, 0x5dc3, 0x5e20, 0x5e21}},
	{"PS_LIST_SCROLLBAR", {0x7220, 0x7221, 0x7222, 0x7223}},
	{"PM_SCROLLBAR", {0x7224, 0x7225, 0x7226, 0x7227}},
	{"PS_VOLUME", {0x7228, 0x7229, 0x722a, 0x722b}},
	{"PM_VOLUME", {0x722c, 0x722d, 0x722e, 0x722f}}
};

/** The number that something is used by, or 0 if it is not. */
static uint16 latestId(const Common::String &file, const Common::String &name) {
	const char *const line = strchr(name.c_str(), '_');

	for (uint i = 0; i < ARRAYSIZE(kLatestItems); i++) {
		if (name == kLatestItems[i].name && (!kLatestItems[i].file || file == kLatestItems[i].file))
			return kLatestItems[i].id;
	}

	for (uint i = 0; line && file.hasPrefix("PLAYFIELD") && i < ARRAYSIZE(kLatestBoardItems); i++) {
		if (!strcmp(line + 1, kLatestBoardItems[i].name))
			return kLatestBoardItems[i].id;
	}

	for (uint i = 0; line && file.hasPrefix("SOLUTION") && i < ARRAYSIZE(kLatestSolutionItems); i++) {
		if (!strcmp(line + 1, kLatestSolutionItems[i].name))
			return kLatestSolutionItems[i].id;
	}

	return 0;
}

Interface::Interface(Toolkit &toolkit, const Common::String &name) :
	_toolkit(toolkit), _animation(nullptr), _paperColor(0) {
	Common::String file = name + ".ITF";

	if (toolkit.isLatest()) {
		// Its questions are not on file.
		if (name.equalsIgnoreCase("GENERIC"))
			return;

		file.clear();

		for (uint i = 0; i < ARRAYSIZE(kLatestFiles); i++) {
			if (name.equalsIgnoreCase(kLatestFiles[i][0]))
				file = kLatestFiles[i][1];
		}

		// Not all of them can be shown yet.
		if (file.empty()) {
			debug(1, "Interface: there is nothing for %s", name.c_str());
			return;
		}
	}

	Common::SeekableReadStream *stream = SearchMan.createReadStreamForMember(Common::Path(file));

	// The demo has some of its own.
	if (!stream && toolkit.isLatest())
		stream = SearchMan.createReadStreamForMember(Common::Path("DEMO" + file));

	if (!stream || !(toolkit.isLatest() ? loadLatest(*stream, file) : load(*stream))) {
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

bool Interface::append(const Common::String &name) {
	const Interface other(_toolkit, name);

	_items.insert_at(0, other._items);

	return other.loaded();
}

bool Interface::loadLatest(Common::SeekableReadStream &stream, const Common::String &file) {
	enum {
		kLatestPicture = 0,
		kLatestList = 9,
		kLatestScroller = 10,
		kLatestWords = 11,
		kLatestButton = 12,
		kLatestLabel = 13
	};

	// Where there is what in what there is about a label, and about a list.
	static const uint kFlagsAt = 46, kMarginsAt = 54, kInkAt = 63, kWordsAt = 87;
	static const uint kListFlagsAt = 42, kListColumnsAt = 54, kListInkAt = 64, kListFontAt = 108;
	static const uint16 kColumnRight = 0x20;
	static const uint16 kListCentered = 2;
	static const uint32 kCentered = 8, kMiddle = 0x300;
	static const uint16 kMoves = 0x200;
	static const uint kScrollerAt = 54;

	Common::HashMap<uint16, Common::String> names;
	Common::Array<InterfaceItem> found;
	Common::Array<uint32> looks;

	if (stream.readUint32BE() != MKTAG('I', 'T', 'F', ':'))
		return false;

	stream.readUint32LE(); // size

	while (stream.pos() + 8 <= stream.size()) {
		const uint32 tag = stream.readUint32BE();
		const uint32 size = stream.readUint32LE();
		const int64 start = stream.pos();

		if (start + size > stream.size())
			return false;

		if (tag == MKTAG('I', 'N', 'F', ':')) {
			stream.readUint16LE(); // version
			_animation = _toolkit.animation(stream.readString());
		} else if (tag == MKTAG('B', 'T', 'N', ':')) {
			InterfaceItem item;

			const uint16 kind = stream.readUint16LE();

			item.id = stream.readUint16LE();
			stream.readUint16LE();
			item.moves = (stream.readUint16LE() & kMoves) != 0;
			stream.skip(4);
			item.box.left = stream.readSint16LE();
			item.box.top = stream.readSint16LE();
			item.box.right = item.box.left + stream.readUint16LE();
			item.box.bottom = item.box.top + stream.readUint16LE();
			stream.readUint16LE(); // the order they are gone through with the keys
			item.look = stream.readSint16LE();
			item.artX = stream.readSint16LE();
			item.artY = stream.readSint16LE();
			item.isArt = item.look > 0;

			if (kind == kLatestButton) {
				stream.skip(4);

				const int16 whenDown = stream.readSint16LE();
				const int16 whenPressed = stream.readSint16LE();

				item.sound = whenPressed ? whenPressed : whenDown;
			}

			item.kind = kind == kLatestButton ? InterfaceItem::kPictureButton : InterfaceItem::kPicture;

			if ((kind == kLatestWords || kind == kLatestLabel) && size > kWordsAt) {
				stream.seek(start + kFlagsAt);

				const uint32 flags = stream.readUint32LE();

				item.textFlags = flags & kCentered ? TextStyle::kCentered : TextStyle::kLeft;
				item.middle = (flags & kMiddle) == kMiddle;
				stream.seek(start + kMarginsAt);
				item.box.left += stream.readSint16LE();
				item.box.top += stream.readSint16LE();
				item.box.right -= stream.readSint16LE();
				item.box.bottom -= stream.readSint16LE();
				stream.seek(start + kInkAt);
				item.ink = stream.readUint32BE() >> 8;
				stream.seek(start + kWordsAt);
				stream.readUint32LE(); // how many letters there are
				item.setText(stream.readString());
				item.font = _toolkit.fontNamed(stream.readString());
				item.kind = InterfaceItem::kLabel;
			} else if (kind == kLatestList && size > kListFontAt) {
				stream.seek(start + kListFlagsAt);
				item.textFlags = stream.readUint16LE() & kListCentered ? TextStyle::kCentered : TextStyle::kLeft;
				stream.seek(start + kListColumnsAt);

				for (uint count = stream.readUint16LE(); count > 0; count--) {
					const uint32 wide = stream.readUint32LE();

					item.columns.push_back(ListColumn(wide, (stream.readUint32LE() & kColumnRight) != 0));
				}

				const uint more = item.columns.size() * 8;

				stream.seek(start + kListInkAt + more);
				item.ink = stream.readUint32BE() >> 8;
				stream.skip(4);
				item.chosenInk = stream.readUint32BE() >> 8;
				stream.skip(4);
				item.overInk = stream.readUint32BE() >> 8;
				stream.seek(start + kListFontAt + more);
				item.font = _toolkit.fontNamed(stream.readString());
			}

			// It is made up of others, which there is a line for in the animation.
			for (uint i = 0; i < 4; i++)
				looks.push_back(0);

			if (kind == kLatestScroller && size >= kScrollerAt + 16) {
				stream.seek(start + kScrollerAt);

				for (uint i = 0; i < 4; i++)
					looks[looks.size() - 4 + i] = stream.readUint32LE();
			}

			found.push_back(item);
		} else if (tag == MKTAG('T', 'A', 'G', ':')) {
			const uint count = stream.readUint16LE();

			// Some say more before the first.
			if (stream.readUint16LE() != 0)
				stream.seek(-2, SEEK_CUR);

			for (uint i = 0; i < count && stream.pos() < start + size; i++) {
				const uint16 id = stream.readUint16LE();

				names[id] = stream.readString();
			}
		}

		stream.seek(start + size);
	}

	for (uint i = 0; i < found.size(); i++) {
		InterfaceItem &item = found[i];

		item.name = names.getValOrDefault(item.id);

		for (uint k = 0; k < ARRAYSIZE(kLatestShadows); k++) {
			if (item.name == kLatestShadows[k].name)
				item.shadow = Common::Point(-kLatestShadows[k].left, kLatestShadows[k].down);
		}

		item.animation = _animation;
		item.tip = item.id;

		if (looks[i * 4]) {
			loadScroller(item, &looks[i * 4], _items);
			continue;
		}

		static const uint16 kFirstSort = 0x61bd, kLastSort = 0x61c8;

		const uint16 id = latestId(file, item.name);

		// Those that sort the parts all go by the name of the first.
		const bool sorts = file.hasPrefix("PLAYFIELD") && item.isButton() && item.id >= kFirstSort && item.id <= kLastSort;

		if (id)
			item.id = id;
		else if (sorts)
			item.disabled = false;
		else
			item.disabled = item.isButton();

		_items.push_back(item);
	}

	return !stream.err() && !_items.empty();
}

void Interface::loadScroller(const InterfaceItem &whole, const uint32 *looks, Common::Array<InterfaceItem> &items) {
	enum {
		kBack,
		kOn,
		kKnob,
		kBar
	};

	// Those in front come first.
	static const uint kOrder[] = {kKnob, kBack, kOn, kBar};

	const uint16 *ids = nullptr;
	Common::Rect boxes[4];

	for (uint i = 0; !ids && i < ARRAYSIZE(kLatestScrollers); i++) {
		if (whole.name.hasSuffix(kLatestScrollers[i].name))
			ids = kLatestScrollers[i].ids;
	}

	if (!_animation)
		return;

	for (uint i = 0; i < ARRAYSIZE(boxes); i++) {
		const int start = looks[i] ? _animation->startOf(looks[i]) : -1;
		const AnimationFrame *const frame = start >= 0 ? _animation->frame(_animation->frameFor(start)) : nullptr;

		// The animation has them where they are on the screen.
		if (frame)
			boxes[i] = Common::Rect(frame->x, frame->y, frame->x + frame->width, frame->y + frame->height);
	}

	// Some have the bar in what is behind them.
	const bool drawn = !boxes[kBar].isEmpty();

	if (!drawn)
		boxes[kBar] = whole.box;

	for (uint i = 0; i < ARRAYSIZE(kOrder); i++) {
		const uint which = kOrder[i];
		InterfaceItem item = whole;

		if (boxes[which].isEmpty())
			continue;

		item.look = looks[which];
		item.box = boxes[which];
		item.isArt = which != kBar || drawn;
		item.kind = which == kBack || which == kOn ? InterfaceItem::kRepeating : InterfaceItem::kPicture;
		item.disabled = !ids;

		if (ids)
			item.id = ids[which];

		// All that the knob can be moved on is what there is between the buttons.
		if (which == kBar && !boxes[kBack].isEmpty() && !boxes[kOn].isEmpty()) {
			if (boxes[kOn].top >= boxes[kBack].bottom)
				item.box = Common::Rect(item.box.left, boxes[kBack].bottom, item.box.right, boxes[kOn].top);
			else if (boxes[kOn].left >= boxes[kBack].right)
				item.box = Common::Rect(boxes[kBack].right, item.box.top, boxes[kOn].left, item.box.bottom);
		}

		item.artX = -item.box.left;
		item.artY = -item.box.top;

		// There may be nothing to go through.
		item.hidden = which == kKnob;
		items.push_back(item);
	}
}

void Interface::setKnob(uint16 knobId, uint16 trackId, int at, int most) {
	InterfaceItem *const knob = item(knobId);
	const InterfaceItem *const track = item(trackId);

	if (!knob || !track)
		return;

	// The buttons next to it say whether it goes on.
	for (uint i = 0, count = 0; _toolkit.isLatest() && i < _items.size(); i++) {
		if (_items[i].kind == InterfaceItem::kRepeating && _items[i].name == knob->name)
			_items[i].atEnd = count++ ? at >= most : at <= 0;
	}

	knob->hidden = most <= 0;

	if (most <= 0)
		return;

	at = CLIP(at, 0, most);

	if (track->box.height() > track->box.width())
		knob->box.moveTo(knob->box.left, track->box.top + at * (track->box.height() - knob->box.height()) / most);
	else
		knob->box.moveTo(track->box.left + at * (track->box.width() - knob->box.width()) / most, knob->box.top);
}

void Interface::showGroup(const Common::String &start, bool shown) {
	for (uint i = 0; i < _items.size(); i++) {
		if (_items[i].name.hasPrefix(start))
			_items[i].hidden = !shown;
	}
}

InterfaceItem *Interface::named(const Common::String &name) {
	for (uint i = 0; i < _items.size(); i++) {
		const char *const line = strchr(_items[i].name.c_str(), '_');

		if (line && name == line + 1)
			return &_items[i];
	}

	return nullptr;
}

void Interface::showNamed(const Common::String &name, bool shown) {
	for (uint i = 0; i < _items.size(); i++) {
		const char *const line = strchr(_items[i].name.c_str(), '_');

		if (line && name == line + 1)
			_items[i].hidden = !shown;
	}
}

uint Interface::pictureCount(const InterfaceItem &item) const {
	uint length = 1;

	const Animation *const animation = item.animation;

	if (!animation || !item.isArt)
		return length;

	const int start = animation->startOf(item.look);

	while (start + length < animation->length() && !animation->sequenceAt(start + length))
		length++;

	return length;
}

void Interface::drawLatest(Graphics::Surface &dest, const InterfaceItem &item, bool pressed, bool over) const {
	Renderer &renderer = _toolkit.renderer();
	TextStyle style;

	if (item.kind == InterfaceItem::kLabel) {
		style.font = item.font;
		style.align = (TextStyle::Align)item.textFlags;
		style.middle = item.middle;
		style.writing = item.writing;
		style.ink = item.ink;

		Common::Rect box = item.box;
		const int more = _toolkit.font(item.font).getStringWidth(item.text) + 2 - box.width();

		// What there is only room for a line of does not go on in another.
		if (more > 0 && item.box.height() < 2 * _toolkit.font(item.font).getFontHeight()) {
			box.left -= style.align == TextStyle::kLeft ? 0 : (more + 1) / 2;
			box.right += style.align == TextStyle::kLeft ? more : (more + 1) / 2;
		}

		style.shadow = item.shadow;
		_toolkit.drawText(dest, item.text, box, style);
		return;
	}

	static const char *const kPictures = "GENERIC.TBB";
	const Common::Rect &box = item.box;
	const auto put = [&](uint piece, int x, int y) {
		if (const Graphics::Surface *const picture = renderer.picture(kPictures, piece))
			renderer.blit(dest, *picture, x, y);
	};
	const auto fill = [&](uint piece, const Common::Rect &area) {
		const Common::Rect shown = area.findIntersectingRect(Common::Rect(dest.w, dest.h));
		const Graphics::Surface *const picture = renderer.picture(kPictures, piece);

		if (shown.isEmpty() || !picture || !picture->w || !picture->h)
			return;

		Graphics::Surface part = dest.getSubArea(shown);

		for (int y = area.top; y < area.bottom; y += picture->h) {
			for (int x = area.left; x < area.right; x += picture->w)
				renderer.blit(part, *picture, x - shown.left, y - shown.top);
		}
	};

	if (item.isButton()) {
		// Three pieces for how it is, for when it is pointed at, and for when
		// it is pressed; and as many for one on the other side.
		static const uint kButtonPieces = 8, kPieces = 3, kSides = 9;
		static const int kBefore = 36, kAfter = 33, kAbove = 10, kBelow = 17;
		const uint first = kButtonPieces + item.look * kSides + (pressed ? 2 : over) * kPieces;
		const Graphics::Surface *const start = renderer.picture(kPictures, first), *const end = renderer.picture(kPictures, first + 2);

		if (start && end) {
			fill(first + 1, Common::Rect(box.left + start->w, box.top, box.right - end->w, box.bottom));
			put(first, box.left, box.top);
			put(first + 2, box.right - end->w, box.top);
		}

		style.color = pressed ? 15 : 0;
		style.font = 1;
		_toolkit.drawText(dest, item.text, Common::Rect(box.left + kBefore, box.top + kAbove, box.right - kAfter, box.bottom - kBelow), style);
		return;
	}

	if (!item.ownText) {
		// Pipes all around it, with something on them in the corners.
		static const int kInside = 32;

		if (const Graphics::Surface *const back = renderer.picture("GENERICFILL.TBB", 0)) {
			Common::Rect area = box;

			area.grow(-kInside);
			area.clip(Common::Rect(dest.w, dest.h));

			Graphics::Surface part = dest.getSubArea(area);

			renderer.blit(part, *back, 0, 0);
		}

		fill(1, Common::Rect(box.left + 125, box.top, box.right - 257, box.top + 59));
		fill(3, Common::Rect(box.left, box.top + 114, box.left + 51, box.bottom - 148));
		fill(4, Common::Rect(box.right - 54, box.top + 112, box.right, box.bottom - 138));
		fill(6, Common::Rect(box.left + 224, box.bottom - 65, box.right - 157, box.bottom));
		put(0, box.left, box.top);
		put(2, box.right - 257, box.top);
		put(5, box.left, box.bottom - 148);
		put(7, box.right - 157, box.bottom - 138);
		return;
	}

	// There is something light behind it.
	Common::Rect above = box;

	above.translate(-1, -1);
	style.ink = 0xc0c0c0;
	_toolkit.drawText(dest, item.text, box, style);
	style.ink = 0;
	_toolkit.drawText(dest, item.text, above, style);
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

void Interface::draw(Graphics::Surface &dest, uint16 pressed, uint16 over) const {
	for (int i = (int)_items.size() - 1; i >= 0; i--) {
		if (!_items[i].hidden)
			drawItem(dest, _items[i], pressed && _items[i].id == pressed, over && _items[i].id == over);
	}
}

void Interface::drawNamed(Graphics::Surface &dest, const char *name, uint16 pressed, uint16 over) const {
	for (int i = (int)_items.size() - 1; i >= 0; i--) {
		const char *const line = strchr(_items[i].name.c_str(), '_');

		if (!_items[i].hidden && line && !strcmp(line + 1, name))
			drawItem(dest, _items[i], pressed && _items[i].id == pressed, over && _items[i].id == over);
	}
}

void Interface::drawItem(Graphics::Surface &dest, const InterfaceItem &item, bool pressed, bool over) const {
	if (item.isArt) {
		const Animation *const animation = item.animation ? item.animation : _animation;

		if (!animation)
			return;

		int start = animation->startOf(item.look);
		uint picture = item.picture + (item.kind == InterfaceItem::kSwitch ? item.on : pressed);

		// Those of Contraptions look some other way when they are pointed at.
		if (_toolkit.isLatest() && item.moves) {
			// What moves has as many pictures again for each.
			if (item.isButton())
				start = animation->startOf(item.look + (pressed ? 2 : over));

			picture = item.picture;
		} else if (_toolkit.isLatest() && (pressed || item.on || item.atEnd || over)) {
			picture = MIN<uint>(item.atEnd ? 3 : pressed || item.on ? 2 : 1, pictureCount(item) - 1);

			// Some are drawn like that on what is behind them, and have
			// next to nothing for it.
			for (uint i = 0; item.atEnd && start >= 0 && i < pictureCount(item); i++) {
				static const int kNothing = 4;
				const AnimationFrame *const frame = animation->frame(animation->frameFor(start + i));

				if (frame && frame->height < kNothing)
					picture = i;
			}
		}

		// Without a picture for it, it is on what is behind them.
		if (_toolkit.isLatest() && item.atEnd && !item.moves && pictureCount(item) < 4)
			return;

		// Some lamps go on and off little by little.
		if (item.kind == InterfaceItem::kSwitch && start >= 0) {
			static const uint kLampPictures = 7;
			static const uint kLit = 6;
			static const uint kLitPressed = 4;
			uint length = 1;

			while (start + length < animation->length() && !animation->sequenceAt(start + length))
				length++;

			if (length >= kLampPictures)
				picture = item.on ? (pressed ? kLitPressed : kLit) : pressed;
		}

		if (start >= 0)
			_toolkit.renderer().drawAnimation(dest, *animation, animation->frameFor(start + picture),
											  item.box.left + item.artX, item.box.top + item.artY);

		return;
	}

	if (_toolkit.isLatest()) {
		// What has no picture is only there to be pressed, or to say where something goes.
		if (item.name.empty() || item.kind == InterfaceItem::kLabel)
			drawLatest(dest, item, pressed, over);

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
