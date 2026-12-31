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


#include "common/system.h"

#include "tim/later.h"

/*
 * Even More Contraptions: the diploma for who has solved them all.
 *
 * Who had one could be on a list on the web, which is long gone.
 */

namespace Tim {

/** The texts, by their numbers on file. The months come after them. */
enum {
	kDiplomaSolved = 1,
	kDiplomaName,
	kDiplomaComeBack,
	kDiplomaMonths = 7
};

/** The professor says something about it, with a button to go on and maybe one to go back. */
class DiplomaTalkDialog : public SpokenDialog {
public:
	enum {
		kNext = 0x5733,
		kBack
	};

	DiplomaTalkDialog(LaterEngine &engine, const char *name, uint what) : SpokenDialog(engine, name) {
		static const uint kNumberLength = 4;
		const Common::String text = _toolkit.isLatest() ? line(engine, what) : "";

		_ui.showNamed("SOLVED_SLIDER", false);
		setText(text.size() > kNumberLength ? text.substr(kNumberLength) : text);
		speak(Common::String::format("HELP5%03u.WAV", what), 1000);
		_yes = kNext;
		_no = kBack;
	}

	/** Including its number. */
	static Common::String line(LaterEngine &engine, uint number) {
		const Common::StringArray &lines = engine.toolkit().lines("PROFDIPLOMA.TBT");

		for (uint i = 0; i < lines.size(); i++) {
			if (atoi(lines[i].c_str()) == (int)number)
				return lines[i];
		}

		return "";
	}

protected:
	void press(uint16 id) override {
		// There is no way back from some of them.
		if (id != kBack || _ui.item(kBack))
			SpokenDialog::press(id);
	}
};

class DiplomaNameDialog : public DiplomaTalkDialog {
public:
	DiplomaNameDialog(LaterEngine &engine) : DiplomaTalkDialog(engine, "DIPLOMANAME", kDiplomaName) {
		static const uint kLongest = 40;
		const Player &player = engine.player();

		_ui.setText(kName, player.diplomaName.empty() ? player.name : player.diplomaName);
		edit(kName, kLongest);
	}

	Common::String name() const {
		Common::String name = _ui.item(kName) ? _ui.item(kName)->text : "";

		name.trim();

		return name;
	}

private:
	static const uint16 kName = 0x5735;
};

class DiplomaDialog : public LaterDialog {
public:
	DiplomaDialog(LaterEngine &engine) : LaterDialog(engine, "DIPLOMA", true) {
		_ui.setText(kName, engine.player().diplomaName);
		_ui.setText(kDate, engine.player().diplomaDate);
		_ui.showNamed("DIPLOMA_MESSAGE", false);
		_yes = _no = kMenu;
	}

protected:
	/** There is no printer, but a picture of it can be had. */
	void press(uint16 id) override {
		if (id == kPrint)
			g_system->saveScreenshot();
		else if (id == kWebList)
			tellWebIsGone(_engine);
		else
			finish(id);
	}

private:
	enum {
		kMenu = 0x5736,
		kPrint,
		kName,
		kDate,
		kWebList
	};
};

static Common::String today(LaterEngine &engine) {
	TimeDate now;

	g_system->getTimeAndDate(now);

	const Common::String month = DiplomaTalkDialog::line(engine, kDiplomaMonths + now.tm_mon);

	return Common::String::format("%s %d, %d", month.size() > 4 ? month.c_str() + 4 : "", now.tm_mday, now.tm_year + 1900);
}

void showDiploma(LaterEngine &engine, bool fromStart) {
	if (!engine.hasDiploma())
		return;

	if (fromStart) {
		DiplomaTalkDialog(engine, "DIPLOMASOLVED", kDiplomaSolved).run();

		if (engine.isOver())
			return;

		DiplomaNameDialog dialog(engine);

		dialog.run();

		Player &player = engine.player();

		player.diplomaName = dialog.name().empty() ? player.name : dialog.name();
		player.diplomaDate = today(engine);
		engine.savePlayers();
	}

	do {
		if (engine.isOver())
			return;

		DiplomaDialog(engine).run();
	} while (fromStart && !engine.isOver() && DiplomaTalkDialog(engine, "DIPLOMABACK", kDiplomaComeBack).run() == DiplomaTalkDialog::kBack);
}

} // End of namespace Tim
