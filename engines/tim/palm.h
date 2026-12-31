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

#ifndef TIM_PALM_H
#define TIM_PALM_H

#include "engines/engine.h"

#include "tim/palmdata.h"
#include "tim/palmsim.h"
#include "tim/palmui.h"

namespace Tim {

/** The Incredible Machine for Palm OS. */
class PalmEngine : public Engine {
public:
	explicit PalmEngine(OSystem *syst);
	~PalmEngine() override;

	Common::Error run() override;
	bool hasFeature(EngineFeature f) const override;

private:
	/** How many parts of the toolbar are seen at once. */
	static const uint kSlots = 3;

	// The list of the puzzles.
	void runIntro();
	void runList();
	void fillList(PalmForm &form);
	void handleListMenu(uint16 id);
	bool checkValid();
	bool checkEditable();
	void chooseSet();
	void newSet();
	void renameSet();
	void replicateSet();
	bool copyPuzzle();
	void deletePuzzle();

	// A puzzle, to play or to edit.
	bool loadPuzzle();
	bool loadNextPuzzle();
	void runPuzzle(bool edit);
	void resumePuzzle();
	void openPuzzle();
	bool handlePuzzleMenu(uint16 id);
	bool savePuzzle();
	void editSetInfo();
	void editAuthor();
	bool startMachine();
	void stopMachine();
	void showGoals();
	bool finishPuzzle();
	bool step();

	// Its screen.
	void redraw();
	void drawBoard();
	void drawPart(const PalmPart &part, int layer);
	void drawConnection(const PalmPart &part);
	void drawBelt(const PalmPart &part);
	void drawSelection(const PalmPart &part, bool handles);
	void drawToolbar();
	Common::Rect trashBox(const PalmPart &part);
	Common::Rect turnBox(const PalmPart &part);
	Common::Rect goalBox(const PalmPart &part);

	void pressPuzzle();
	void pressBoard();
	void pressSlot(uint slot);
	void nudge(int dx, int dy);
	PalmPart *createPart(PalmKind kind);
	void returnPart(PalmPart *part);
	void dragPart(PalmPart *part);
	void movePart(PalmPart &part, int x, int y);
	void scrollToolbar(int by);
	void scrollToolbarTo(PalmKind kind);
	int slotKind(uint slot) const;

	TouchDefaults _touchDefaults;
	Common::PalmDatabase _program;
	PalmMemory _memory;
	PalmUi *_ui;
	bool _firstList;
	bool _firstPuzzle;
	Common::Array<byte> _copied;

	PalmMachine _machine;
	PalmPart *_selected;
	bool _edit;
	bool _intro;
	bool _goalsShown;
	uint _solvedSteps;      ///< since it is
	uint _steps;
	uint32 _nextStep;
	uint _offset;           ///< of the toolbar
	int _armed;             ///< the slot that was pressed, for its part to go to the board
	uint32 _armedUntil;

	Common::Rect _board;
	Common::Rect _toolbar;
	Common::Rect _arrows[2];
	Common::Rect _slots[kSlots];
	Common::Rect _less[kSlots];
	Common::Rect _more[kSlots];
	Common::Rect _goButton;
	Common::Rect _doneButton;
};

} // End of namespace Tim

#endif
