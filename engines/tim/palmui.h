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

#ifndef TIM_PALMUI_H
#define TIM_PALMUI_H

#include "common/array.h"
#include "common/formats/palmos.h"
#include "common/hashmap.h"
#include "common/keyboard.h"
#include "common/ptr.h"
#include "common/str-array.h"

#include "graphics/font.h"
#include "graphics/surface.h"

#include "tim/touch.h"

namespace Tim {

/** The font of ScummVM, each letter as wide as it is, since there is so little room. */
class PalmFont : public Graphics::Font {
public:
	PalmFont();

	int getFontHeight() const override;
	int getFontAscent() const override;
	int getMaxCharWidth() const override;
	int getCharWidth(uint32 chr) const override;
	void drawChar(Graphics::Surface *dst, uint32 chr, int x, int y, uint32 color) const override;

private:
	static const int kChars = 256;

	const Graphics::Font *_font;
	byte _left[kChars];
	byte _width[kChars];
};

/** What a form is made of, numbered as its files do. */
enum PalmItemType {
	kPalmField = 0,
	kPalmControl = 1,
	kPalmList = 2,
	kPalmLabel = 8,
	kPalmTitle = 9,
	kPalmGadget = 12
};

struct PalmItem {
	PalmItemType type;
	uint16 id;
	Common::Rect box;
	Common::String text;
	bool isCheckbox;
	bool singleLine;
	bool right;           ///< its text goes to that side
	uint maxLength;       ///< of what can be typed

	// What it has now.
	bool on;
	Common::StringArray rows;
	int selected;
	int top;
	uint caret;

	PalmItem() : type(kPalmGadget), id(0), isCheckbox(false), singleLine(false), right(false), maxLength(0),
				 on(false), selected(-1), top(0), caret(0) {}
};

struct PalmForm {
	uint16 id;
	uint16 help;
	uint16 menu;          ///< the one that goes with it, or 0
	bool modal;
	Common::Rect box;
	Common::Array<PalmItem> items;

	PalmForm() : id(0), help(0), menu(0), modal(false) {}

	PalmItem &item(uint16 which);
	void remove(uint16 which);
};

/** What the player did since the last time. */
struct PalmInput {
	Common::Point pen;
	bool down;
	bool pressed;
	bool released;
	bool menu;            ///< asked for it
	int wheel;
	Common::Array<Common::KeyState> keys;

	PalmInput() : down(false), pressed(false), released(false), menu(false), wheel(0) {}
};

/** What the games for Palm OS look like, and how they ask for something. */
class PalmUi {
public:
	static const int kSize = 160;
	/** Below the screen there is what the device has there, of which only the button for the menu is needed. */
	static const int kStripHeight = 16;
	static const int kRowHeight = 11;

	explicit PalmUi(const Common::PalmDatabase &program);
	~PalmUi();

	void open();

	/** Show the screen, and see what the player does. Returns false once the game is over. */
	bool pump();
	const PalmInput &input() const { return _input; }
	const Touch &touch() const { return _touch; }

	/** Wait for the button to be let go of over a thing, as they all do. */
	bool tap(const Common::Rect &box);

	Graphics::Surface &screen() { return _screen; }
	const PalmFont &font() const { return _font; }

	/** Draw a picture of the program, without what is transparent of it. */
	void drawPicture(uint16 id, int x, int y);
	Common::Point pictureSize(uint16 id);
	void drawText(const Common::String &text, int x, int y, byte color = kBlack);
	void drawCentered(const Common::String &text, int y);
	void drawButton(const Common::Rect &box, const Common::String &text, bool pressed = false);
	void drawForm(PalmForm &form);

	PalmForm loadForm(uint16 id) const;

	/**
	 * Let the player do something with a form. Returns the number of the
	 * button that was pressed or of what was chosen in the menu, or 0.
	 */
	uint16 runForm(PalmForm &form);

	/** Tell something, with what goes into the text. Returns which of the buttons was pressed. */
	int alert(uint16 id, const Common::String &a = "", const Common::String &b = "");

	/** Ask for a text. Returns false if it is to stay as it is. */
	bool askText(uint16 formId, uint16 fieldId, uint16 okId, Common::String &text);

	/** Open the menu. Returns what was chosen, or 0. */
	uint16 runMenu(uint16 id);

	/** What the menu has for a key that was pressed along with Control, or 0. */
	uint16 shortcut(uint16 id, const Common::KeyState &key) const;

	enum Colors {
		kWhite = 0,
		kBlue = 101,
		kGray = 223,
		kDark = 218,
		kSky = 91,          ///< which the pictures have where there is nothing
		kBlack = 230
	};

private:
	struct Picture {
		Graphics::Surface surface;
		int transparent;
	};

	struct MenuItem {
		uint16 id;
		char key;
		Common::String text;
	};

	struct Menu {
		Common::String title;
		Common::Rect titleBox;
		Common::Rect box;
		Common::Array<MenuItem> items;
	};

	const Picture &picture(uint16 id);
	Common::String shorten(const Common::String &text, int width) const;
	Common::Array<Menu> loadMenu(uint16 id) const;
	void present();
	void drawStrip();
	void drawFrame(const Common::Rect &box, const Common::String &title, bool hasHelp);
	void drawField(const PalmForm &form, const PalmItem &item, bool focused);
	void drawList(const PalmItem &item);
	void drawTitle(const Common::String &title);
	int drawLines(const Common::StringArray &lines, int from, int x, int y, int bottom);
	bool typeInto(PalmItem &item, const Common::KeyState &key);
	bool pickRow(PalmItem &item);
	void scroll(PalmItem &item, int rows);
	void showHelp(uint16 id);
	static int visibleRows(const PalmItem &item) { return item.box.height() / kRowHeight; }
	static Common::Rect helpButton(const Common::Rect &box);
	Common::Array<uint> wrapField(const PalmItem &item) const;

	const Common::PalmDatabase &_program;
	PalmFont _font;
	Touch _touch;
	Graphics::Surface _screen;
	Common::HashMap<uint, Picture> _pictures;
	PalmInput _input;
	bool _stripPressed;
};

} // End of namespace Tim

#endif
