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

#ifndef TIM_INTERFACE_H
#define TIM_INTERFACE_H

#include "common/array.h"
#include "common/hash-str.h"
#include "common/hashmap.h"
#include "common/rect.h"
#include "common/scummsys.h"
#include "common/str-array.h"
#include "common/str.h"

#include "tim/touch.h"

namespace Common {
class SeekableReadStream;
}

namespace Graphics {
struct Surface;
}

namespace Tim {

class Animation;
class GameFont;
class Renderer;
class TimArchive;

/** How a text is laid out within a box. */
struct TextStyle {
	enum Align {
		kCentered, ///< each line in the middle
		kLeft,     ///< at the left edge of the box
		kBlock,    ///< in line at the left, but all of them in the middle
		kRight
	};

	Align align;
	bool middle; ///< whether it is halfway down the box, and not at the top
	byte color;
	int32 ink; ///< red, green and blue, in place of that color, unless it is negative

	/** From 2 up, the letters stand out, with a lighter edge from 3 up. */
	uint edges;
	uint font;
	bool writing; ///< there is a line after the last letter, for more to go there
	Common::Point shadow; ///< how far away there is the same in white behind it, if at all

	TextStyle() : align(kCentered), middle(true), color(0), ink(-1), edges(1), font(0), writing(false) {}
};

/** A picture to cover with what there is behind the screens without a board. */
struct Paper {
	const char *file;
	uint picture;

	Paper(const char *f = "SIGN_IN.BMP", uint p = 2) : file(f), picture(p) {}
};

/** What all the screens of The Incredible Machine 2 are drawn with. */
class Toolkit {
public:
	Toolkit(TimArchive &archive, Renderer &renderer);
	~Toolkit();

	/** Read what has to be there for anything to show. */
	bool load();

	/** Whether the screens are those of Contraptions, which are in true colour and have their own files. */
	bool isLatest() const { return _latest; }

	/** The color of a board, as a level has it. */
	uint32 boardColor(const Graphics::Surface &dest, uint32 color) const;

	Renderer &renderer() { return _renderer; }
	Touch &touch() { return _touch; }

	/** A line of one of the files with what the game says, from the first. */
	const Common::String &text(const Common::String &file, uint line);
	const Common::StringArray &lines(const Common::String &file);

	/** One of the messages that are told or asked, or that buttons bear. */
	const Common::String &message(uint number);

	/** What Contraptions has in one of the sections of its messages, from the first. */
	const Common::String &message(uint section, uint line);

	const Animation *animation(const Common::String &name);

	const GameFont &font(uint index) const { return *_fonts[index < _fonts.size() ? index : 0]; }

	/** The number of the font that is in a file. */
	uint fontNamed(const Common::String &name);

	/** Draw a text, whose first letters may say how. Lines are at most as wide as the box. */
	void drawText(Graphics::Surface &dest, const Common::String &text, const Common::Rect &box, TextStyle style) const;

	/** Break a text into the lines that it takes. */
	void breakText(const Common::String &text, int width, uint font, Common::StringArray &lines) const;

	/** Take off what a text says about how it is drawn. */
	static Common::String plainText(const Common::String &text, TextStyle &style);

	/** Draw a box with one of the frames there are for them. */
	void drawBox(Graphics::Surface &dest, const Common::Rect &box, uint style) const;
	void drawFramed(Graphics::Surface &dest, const Common::Rect &box, uint firstPicture, byte fill) const;

	/** Cover an area with paper, which is where it would be if it went over the whole screen. */
	void drawWallpaper(Graphics::Surface &dest, const Common::Rect &area, const Paper &paper, byte color) const;

	/** One of the pictures of that paper, with what is behind it. */
	const Graphics::Surface *paperTile(const Paper &paper, byte color);

	/** Where one of them is on the screen. */
	static const int kPaperLeft = -16;
	static const int kPaperTop = -23;

	/** Black out every other point, as is done to what is behind a question. */
	void dim(Graphics::Surface &dest, const Common::Rect &area) const;

private:
	static const uint kFontCount = 3;

	TimArchive &_archive;
	Renderer &_renderer;
	bool _latest;
	Common::Array<GameFont *> _fonts;
	Common::HashMap<Common::String, uint> _fontNumbers;
	Common::HashMap<uint, Common::StringArray> _messages;
	Common::HashMap<Common::String, Common::StringArray> _texts;
	Common::HashMap<Common::String, Animation *> _animations;
	Common::HashMap<Common::String, Graphics::Surface *> _papers;
	Common::String _nothing;
	Touch _touch;
};

/** What Contraptions has more than once. */
enum {
	kSpoken = 0x5701, ///< what the professor says
	kSayAgain
};

/** Something on one of the screens. */
struct ListColumn {
	ListColumn(int w, bool r) : width(w), toRight(r) {}

	int width;
	bool toRight;
};

struct InterfaceItem {
	enum Kind {
		kPicture = 0,
		kButton,
		kPictureButton,
		kSwitch,
		kField,
		kRepeating,
		kLabel ///< something to read, on a screen of Contraptions
	};

	uint16 kind;
	uint16 id;

	/** What Contraptions calls it. The parts of a scroll bar have the name of all of it. */
	Common::String name;

	/** What is said about it when it is pointed at, or a negative one. */
	int16 tip;
	Common::Rect box;

	/** Whether it is drawn from an animation, and which part of it, or how else. */
	const Animation *animation;
	bool isArt;
	int16 look;
	int16 artX;
	int16 artY;

	/** On what can be typed into, where that shows. */
	Common::Rect textBox;
	uint16 textFlags;

	bool middle; ///< on a screen of Contraptions, whether that is halfway down

	/** How far from the middle of its box what it says is. */
	int16 textX;
	int16 textY;
	uint font;

	/** On a screen of Contraptions, the colors of what it says, and of what is chosen on a list. */
	int32 ink;
	int32 chosenInk;
	int32 overInk; ///< and of what is pointed at
	Common::Point shadow; ///< how far from it there is the same in white, if at all

	/** What the lines of a list are made up of, one next to the other. None stands for all of it. */
	Common::Array<ListColumn> columns;

	/** What is heard when it is pressed: 0 for what is usual, and less for nothing. */
	int16 sound;

	/** Whether it goes through its pictures by itself. */
	bool moves;

	/** What it says, if not what the game's files have. */
	Common::String text;
	bool ownText;
	bool writing;

	bool hidden;
	bool disabled;
	bool on;
	bool atEnd; ///< there is no more that way

	/** Which of the pictures of its part of the animation it shows. */
	uint picture;

	InterfaceItem() : kind(kPicture), id(0), tip(-1), animation(nullptr), isArt(false), look(0), artX(0), artY(0), textFlags(0), middle(false), textX(0), textY(0), font(0), ink(-1), chosenInk(-1), overInk(-1), sound(0), moves(false),
		ownText(false), writing(false), hidden(false), disabled(false), on(false), atEnd(false), picture(0) {}

	/** Whether it is something to press. */
	bool isButton() const { return kind == kButton || kind == kPictureButton || kind == kSwitch || kind == kRepeating; }
	void move(int dx, int dy);
	void setText(const Common::String &newText) {
		text = newText;
		ownText = true;
	}
};

/**
 * An ".ITF" file, which says what there is on one of the screens of The
 * Incredible Machine 2, and where.
 */
class Interface {
public:
	Interface(Toolkit &toolkit, const Common::String &name);

	/** Whether there is any such thing. */
	bool loaded() const { return !_items.empty(); }

	InterfaceItem *item(uint16 id);
	const InterfaceItem *item(uint16 id) const;
	Common::Array<InterfaceItem> &items() { return _items; }
	const Common::Array<InterfaceItem> &items() const { return _items; }

	/** Hide or show something, if it is there. */
	void show(uint16 id, bool shown = true);
	void showNamed(const Common::String &name, bool shown = true);
	InterfaceItem *named(const Common::String &name);

	/** Hide or show all with a name that starts like this. */
	void showGroup(const Common::String &start, bool shown);

	/** Have what there is in another file in front of all the rest. */
	bool append(const Common::String &name);

	/** Move the knob of a bar to where it goes for one of so many steps. Without any, there is no knob. */
	void setKnob(uint16 knob, uint16 track, int at, int most);
	void setText(uint16 id, const Common::String &text);

	void move(int dx, int dy);

	/**
	 * Have something more, behind or in front of all the rest. The Incredible
	 * Machine 3 leaves out what its windows had no use for.
	 */
	void add(uint16 id, uint16 kind, const Common::Rect &box, bool isArt, int16 look, bool behind);

	/** Cover the whole screen with the paper, if there was nothing for that. */
	void addPaper(const Common::Rect &screen);

	/** What there is to press at a place, or 0. A finger need not be right on it, if it may be near. */
	uint16 buttonAt(int x, int y, bool near = false) const;

	/** What there is to say something about, or nullptr. */
	const InterfaceItem *tipAt(int x, int y) const;

	/** Everything, with one of the buttons down. */
	void draw(Graphics::Surface &dest, uint16 pressed = 0, uint16 over = 0) const;

	/** Only what Contraptions calls that, for when something has gone over it. */
	void drawNamed(Graphics::Surface &dest, const char *name, uint16 pressed = 0, uint16 over = 0) const;
	void drawItem(Graphics::Surface &dest, const InterfaceItem &item, bool pressed, bool over = false) const;

	/** The paper behind it, for those that have some. */
	void setPaper(const Paper &paper, byte color) {
		_paper = paper;
		_paperColor = color;
	}

	/** One of the pictures of the paper, with what is behind it. */
	const Graphics::Surface *paperTile() { return _toolkit.paperTile(_paper, _paperColor); }

	/** The box that everything is in, which is that of the item at the back. */
	Common::Rect bounds() const { return _items.empty() ? Common::Rect() : _items.back().box; }

	/** How many pictures an item has to go through. */
	uint pictureCount(const InterfaceItem &item) const;

private:
	bool load(Common::SeekableReadStream &stream);

	/** Read a ".TBI" file, which is what Contraptions has for its screens. */
	bool loadLatest(Common::SeekableReadStream &stream, const Common::String &file);
	void loadScroller(const InterfaceItem &whole, const uint32 *looks, Common::Array<InterfaceItem> &items);
	void drawLatest(Graphics::Surface &dest, const InterfaceItem &item, bool pressed, bool over) const;

	Toolkit &_toolkit;
	const Animation *_animation;

	/** Those in front come first. */
	Common::Array<InterfaceItem> _items;
	Paper _paper;
	byte _paperColor;
};

} // End of namespace Tim

#endif
