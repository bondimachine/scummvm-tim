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

#ifndef TIM_TIM_H
#define TIM_TIM_H

#include "common/array.h"
#include "common/error.h"
#include "common/events.h"
#include "common/rect.h"
#include "common/str.h"
#include "engines/engine.h"
#include "graphics/palette.h"
#include "graphics/surface.h"

#include "tim/detection.h"
#include "tim/level.h"
#include "tim/sim.h"
#include "audio/mixer.h"

#include "tim/sound.h"

namespace Tim {

class Bitmap;
class Console;
class Renderer;
class TimArchive;

/** The Incredible Machine ran in 640x480 with a sixteen colour palette. */
static const int kScreenWidth = 640;
static const int kScreenHeight = 480;

/**
 * Screen furniture, laid out the way the original game does it: the puzzle
 * fills the top left, the parts bin is a column down the right hand side, and
 * the score and bonus panels run along the bottom.
 */
static const int kScoreHeight = 69; ///< the height of SCORE1.BMP
static const int kBinWidth = 64;
static const int kPlayfieldWidth = kScreenWidth - kBinWidth;
static const int kPlayfieldHeight = kScreenHeight - kScoreHeight;

/** One kind of part waiting in the bin, and how many of it are left. */
struct BinSlot {
	Part part;
	uint count;
	const Graphics::Surface *image;

	BinSlot() : count(0), image(nullptr) {}
};

/** Height of the strip at the top of the bin column holding the controls. */
static const int kBinHeaderHeight = 42;

/** What the player is doing right now. */
enum GameMode {
	kModeBuild = 0, ///< placing parts
	kModeRun,       ///< the machine is running
	kModeSolved     ///< the machine ran and the puzzle was solved
};

/**
 * The little tools that appear over a part the player has put down.
 *
 * Which of them show depends on the part: everything can be taken away and
 * turned about, but only something with more than one length can be
 * stretched, and then from either end.
 */
enum PartTool {
	kToolNone = 0,
	kToolDelete,
	kToolFlipHoriz,
	kToolFlipVert,
	kToolSizeLeft,
	kToolSizeRight
};

/** What the player is dragging, if anything. */
enum DragMode {
	kDragNothing = 0,
	kDragMove,      ///< carrying a part to a new place
	kDragSizeLeft,  ///< stretching a part by its near end
	kDragSizeRight  ///< stretching a part by its far end
};

/** The controls the player can press, and what the pointer is over. */
enum Button {
	kButtonNone = 0,
	kButtonPlay,
	kButtonStop,
	kButtonReplay,
	kButtonAdvance
};

class TimEngine : public Engine {
public:
	TimEngine(OSystem *syst, const TimGameDescription *gameDesc);
	~TimEngine() override;

	Common::Error run() override;

	GameId getGameId() const { return _gameDescription->gameId; }
	const char *getGameStringId() const { return _gameDescription->desc.gameId; }

	TimArchive *archive() const { return _archive; }
	SoundBank &sounds() { return _sounds; }
	SoundPlayer &sound() { return _sound; }
	const Graphics::Palette &palette() const { return _palette; }

	/** The puzzle currently on screen, or nullptr before one is loaded. */
	const Level *level() const { return _level; }

	/** Names of every puzzle found in the archive, in alphabetical order. */
	const Common::StringArray &levelNames() const { return _levelNames; }

	/** Load and show the puzzle at @p index, clamped to the available range. */
	bool showLevel(uint index);

private:
	bool loadArchive();
	bool loadGamePalette();
	void findLevels();

	/** Start whichever track the puzzle on screen asks for. */
	void playLevelMusic();

public:
	/** Play one sound from the bank, whether it is notes or a recording. */
	void playSound(uint16 id);

private:

	/** Split a freshly loaded puzzle into the board and the parts bin. */
	void layOutLevel();

	bool loadInterfaceArt();

	// Controls
	Common::Rect playButtonRect() const;
	Common::Rect stopButtonRect() const;
	Common::Rect dialogRect() const;
	Common::Rect replayButtonRect() const;
	Common::Rect advanceButtonRect() const;
	Button buttonAt(int x, int y) const;
	void pressButton(Button button);

	// Building
	int slotAtBinPosition(int y) const;
	int binSlotHeight(uint slot) const;
	int binTotalHeight() const;
	int placedPartAt(int x, int y) const;
	int partAt(int x, int y) const;
	void flipPart();

	// The tools that hover over a part the player has put down
	int hoveredPart() const;
	bool canResize(const Part &part) const;
	Common::Rect toolRect(const Part &part, PartTool tool) const;
	PartTool toolAt(int index, int x, int y) const;
	void applyTool(int index, PartTool tool);
	void drawPartTools();

	// Carrying and stretching what has been placed
	void beginDrag(int index, PartTool tool);
	void updateDrag();
	void setLength(Part &part, int wanted, bool fromLeft);
	uint pointerFrame() const;
	void refreshPointer();
	bool partHasBelt(int index, int ignoreLink) const;
	int partTakingBeltAt(int x, int y, int ignoreLink) const;

	/** Likewise for a rope, which can go over pulleys on its way. */
	int partTakingRopeAt(int x, int y, int ignoreLink) const;
	int partTakingLinkAt(int x, int y, bool rope, int ignoreLink) const;

	/** Where a part is on the screen. */
	Common::Rect partRect(const Part &part) const;

	/** See to what a part is joined to, once it has been moved or turned. */
	void settlePart(int index);

	// Whether what is being carried will fit where the pointer is
	void keepOnBoard(const Part &part, int &x, int &y) const;
	bool placementFits(const Part &part, int x, int y);
	void dropLongBelts();
	void heldPartPosition(const Part &part, int &x, int &y) const;
	void drawPlacementHint();

	// Taking a belt or a rope off what it is hooked to
	byte ropeSlotAt(int part, int x, int y) const;
	void linkEndAnchor(const Part &link, int end, int &x, int &y) const;
	int linkEndAt(int x, int y, int &end) const;
	int hoveredLinkEnd(int &end) const;
	Common::Rect linkTrashRect(const Part &link, int end) const;
	void drawLinkEnd();

	void placeHeldPart(int x, int y);
	void dropHeldPart();
	void attachBelt(int from, int to);
	void creditToBin(const Part &part);

public:
	/**
	 * Put down every piece out of the drawer where the puzzle's own answer
	 * says it goes, and return how many went down.
	 *
	 * Each puzzle carries the places its pieces belong, which is how the
	 * game shows the player the answer. Laying it out is the only way to see
	 * whether a machine runs the way it was built to.
	 */
	int layOutShippedAnswer();

private:
	void returnPartToBin(int index);

	// Running
	void startMachine();
	void stopMachine();

	void redraw();
	void drawPlayfield();
	void drawLight();
	void drawPartsBin();
	void drawScoreBar();
	void drawNumber(uint value, int digits, int x, int y);
	void drawStatusText();
	void drawControls();
	void drawSolvedDialog();
	void fillDithered(const Common::Rect &box, byte first, byte second);
	void drawDialogFrame(const Common::Rect &box);
	void drawDialogButton(const Common::Rect &box, const Common::String &label, bool hot);
	void drawHeldPart();
	void drawPendingBelt();
	void handleEvent(const Common::Event &event);

	const TimGameDescription *_gameDescription;

	TimArchive *_archive;
	Renderer *_renderer;
	Level *_level;
	Simulation _simulation;
	SoundBank _sounds;
	SoundPlayer _sound;

	/** The track that is playing, so changing puzzle does not restart it. */
	uint16 _playingMusic;
	Audio::SoundHandle _sampleHandle;

	Graphics::Surface _screen;
	Graphics::Surface _playfield;

	/** The game's own interface artwork. */
	Bitmap *_icons;
	Bitmap *_scorePanels;
	Bitmap *_scoreDigits;
	Bitmap *_controlPanel;
	Bitmap *_pointerArt;
	Bitmap *_boardArt;
	Graphics::Palette _palette;
	byte _transparentColor;
	byte _backgroundColor;

	Common::StringArray _levelNames;
	uint _levelIndex;

	/** Everything on the board. Entries from _placedFirst on were put there
	 *  by the player and can be picked up again. */
	Common::Array<Part> _parts;
	uint _placedFirst;

	Common::Array<BinSlot> _bin;
	int _heldSlot;
	int _binScroll;

	/** While stringing a belt, the part its first end is hooked to. */
	int _beltFrom;
	byte _beltFromSlot; ///< which end of a see-saw a rope was started on
	Common::Array<uint> _ropePulleys; ///< what a rope goes over so far
	int _dragFromX;  ///< where a part being carried was picked up from
	int _dragFromY;
	int _linkPart;   ///< the belt or rope whose end is being moved, or -1
	int _linkEnd;    ///< which end of it is loose, 0 for the first

	/** What is being carried or stretched, and where it was taken hold of. */
	DragMode _drag;
	int _dragPart;
	int _dragOffsetX;
	int _dragOffsetY;

	/** The pointer picture on show, so it is only replaced when it changes. */
	uint _pointer;

	GameMode _mode;
	Common::Point _mouse;

	/** The control the pointer is holding down, so it can be drawn pressed. */
	Button _heldButton;
	bool _quit;
};

} // End of namespace Tim

#endif
