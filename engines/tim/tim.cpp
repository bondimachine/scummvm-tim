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

#include "common/algorithm.h"
#include "common/debug.h"
#include "common/events.h"
#include "common/stream.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "engines/util.h"

#include "graphics/cursorman.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
#include "graphics/paletteman.h"

#include "tim/console.h"
#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/resource.h"
#include "tim/tim.h"

namespace Tim {

/** The teal the original game paints its playfield with. */
static const byte kBackgroundR = 0x00;
static const byte kBackgroundG = 0xa0;
static const byte kBackgroundB = 0xa0;

/** Parts snap to this grid, which is what every shipped puzzle lines up to. */
static const int kPlacementGrid = 8;

/** Where the playfield ends and the parts bin begins. */
static const int kPlayfieldBottom = kScreenHeight - kBinHeight;

/** Height of the caption bar along the top. */
static const int kStatusHeight = 12;

static const byte kArrowCursor[] = {
	1,0,0,0,0,0,0,0,0,0,0,
	1,1,0,0,0,0,0,0,0,0,0,
	1,2,1,0,0,0,0,0,0,0,0,
	1,2,2,1,0,0,0,0,0,0,0,
	1,2,2,2,1,0,0,0,0,0,0,
	1,2,2,2,2,1,0,0,0,0,0,
	1,2,2,2,2,2,1,0,0,0,0,
	1,2,2,2,2,2,2,1,0,0,0,
	1,2,2,2,2,2,2,2,1,0,0,
	1,2,2,2,2,2,2,2,2,1,0,
	1,2,2,2,2,2,1,1,1,1,1,
	1,2,2,1,2,2,1,0,0,0,0,
	1,2,1,0,1,2,2,1,0,0,0,
	1,1,0,0,1,2,2,1,0,0,0,
	1,0,0,0,0,1,2,2,1,0,0,
	0,0,0,0,0,1,1,1,1,0,0
};

static const byte kCursorPalette[] = {
	0x00, 0x00, 0x00,
	0x00, 0x00, 0x00,
	0xff, 0xff, 0xff
};

TimEngine::TimEngine(OSystem *syst, const TimGameDescription *gameDesc) :
		Engine(syst), _gameDescription(gameDesc), _archive(nullptr), _renderer(nullptr),
		_level(nullptr), _transparentColor(0), _backgroundColor(0), _levelIndex(0),
		_placedFirst(0), _heldSlot(-1), _mode(kModeBuild), _quit(false) {
}

TimEngine::~TimEngine() {
	_screen.free();

	delete _level;
	delete _renderer;

	if (_archive) {
		SearchMan.remove("tim-archive");
		delete _archive;
	}
}

bool TimEngine::loadArchive() {
	_archive = new TimArchive();

	if (!_archive->open(Common::Path("RESOURCE.MAP"))) {
		delete _archive;
		_archive = nullptr;
		return false;
	}

	// Make the archive visible to Common::File so the debugger and any future
	// sound code can reach its members by name.
	SearchMan.add("tim-archive", _archive, 0, false);

	return true;
}

bool TimEngine::loadGamePalette() {
	// TIM1 and TIM2 name their palette differently, and a release may carry
	// either one.
	static const char *const paletteNames[] = {"TIM.PAL", "TIM2.PAL"};
	Common::SeekableReadStream *stream = nullptr;

	for (uint i = 0; i < ARRAYSIZE(paletteNames) && !stream; i++)
		stream = _archive->createReadStreamForMember(Common::Path(paletteNames[i]));

	if (!stream) {
		warning("TimEngine: the archive holds no palette");
		return false;
	}

	int transparentColor = -1;
	const bool ok = Tim::loadPalette(*stream, _palette, transparentColor);

	delete stream;

	if (!ok)
		return false;

	// When the palette declares no transparent entry, index 0 still acts as
	// the background everywhere the artwork leaves a gap.
	_transparentColor = (transparentColor >= 0) ? (byte)transparentColor : 0;
	_backgroundColor = _palette.findBestColor(kBackgroundR, kBackgroundG, kBackgroundB);

	debugC(1, kDebugResource, "Loaded a %d colour palette, transparent index %d",
		   (int)_palette.size(), _transparentColor);

	return true;
}

void TimEngine::findLevels() {
	Common::ArchiveMemberList members;

	_archive->listMembers(members);

	for (Common::ArchiveMemberList::const_iterator it = members.begin(); it != members.end(); ++it) {
		const Common::String name = (*it)->getFileName();

		// Puzzles use .LEV; saved machines use .TIM and, in TIM2, .GKC.
		if (name.hasSuffixIgnoreCase(".LEV"))
			_levelNames.push_back(name);
	}

	Common::sort(_levelNames.begin(), _levelNames.end());

	debugC(1, kDebugLevel, "Found %d puzzles in the archive", (int)_levelNames.size());
}

void TimEngine::layOutLevel() {
	_parts.clear();
	_bin.clear();
	_heldSlot = -1;
	_mode = kModeBuild;

	const Common::Array<Part> &parts = _level->parts();

	for (uint i = 0; i < parts.size(); i++) {
		const Part &part = parts[i];

		if (part.placement != kPlacementBin) {
			_parts.push_back(part);
			continue;
		}

		// Bin entries repeat once per copy the player is given.
		bool merged = false;

		for (uint j = 0; j < _bin.size(); j++) {
			if (_bin[j].part.type == part.type && _bin[j].part.appearance == part.appearance) {
				_bin[j].count++;
				merged = true;
				break;
			}
		}

		if (merged)
			continue;

		BinSlot slot;

		slot.part = part;
		slot.count = 1;

		// Belts and ropes join two parts rather than standing on their own,
		// so they have no artwork to show here.
		if (!part.isLink())
			slot.image = _renderer->spriteForPart(part);

		_bin.push_back(slot);
	}

	_placedFirst = _parts.size();
}

bool TimEngine::showLevel(uint index) {
	if (_levelNames.empty())
		return false;

	_levelIndex = MIN<uint>(index, _levelNames.size() - 1);

	Common::SeekableReadStream *stream =
		_archive->createReadStreamForMember(Common::Path(_levelNames[_levelIndex]));

	if (!stream) {
		warning("TimEngine: could not read puzzle %s", _levelNames[_levelIndex].c_str());
		return false;
	}

	delete _level;
	_level = new Level();

	const bool ok = _level->load(*stream);

	delete stream;

	if (!ok) {
		warning("TimEngine: could not parse puzzle %s", _levelNames[_levelIndex].c_str());
		return false;
	}

	_renderer->setOrigin(_level->originX(), _level->originY());

	layOutLevel();

	debugC(1, kDebugLevel, "Loaded %s: \"%s\", %d part(s) on the board, %d bin slot(s)",
		   _levelNames[_levelIndex].c_str(), _level->title().c_str(),
		   (int)_parts.size(), (int)_bin.size());

	redraw();

	return true;
}

int TimEngine::slotAtBinPosition(int x) const {
	int left = 4;

	for (uint i = 0; i < _bin.size(); i++) {
		const int width = MAX<int>(_bin[i].image ? _bin[i].image->w : 0, 32);

		if (x >= left && x < left + width)
			return (int)i;

		left += width + 6;
	}

	return -1;
}

int TimEngine::placedPartAt(int x, int y) const {
	// Later parts are drawn on top, so search backwards.
	for (uint i = _parts.size(); i > _placedFirst; i--) {
		const Part &part = _parts[i - 1];
		const Common::Rect box(part.x + _level->originX(), part.y + _level->originY(),
							   part.x + _level->originX() + MAX<int>(part.width1, 8),
							   part.y + _level->originY() + MAX<int>(part.height1, 8));

		if (box.contains(x, y))
			return (int)(i - 1);
	}

	return -1;
}

void TimEngine::placeHeldPart(int x, int y) {
	if (_heldSlot < 0 || _heldSlot >= (int)_bin.size() || !_bin[_heldSlot].count)
		return;

	Part part = _bin[_heldSlot].part;

	part.placement = kPlacementMoving;

	// Drop the part centred on the pointer, snapped to the grid the game
	// lays its own parts out on.
	const int width = MAX<int>(part.width1, 8);
	const int height = MAX<int>(part.height1, 8);

	part.x = x - _level->originX() - width / 2;
	part.y = y - _level->originY() - height / 2;
	part.x -= part.x % kPlacementGrid;
	part.y -= part.y % kPlacementGrid;

	_parts.push_back(part);

	if (--_bin[_heldSlot].count == 0)
		_heldSlot = -1;
}

void TimEngine::returnPartToBin(int index) {
	if (index < (int)_placedFirst || index >= (int)_parts.size())
		return;

	const Part &part = _parts[index];

	for (uint i = 0; i < _bin.size(); i++) {
		if (_bin[i].part.type == part.type && _bin[i].part.appearance == part.appearance) {
			_bin[i].count++;
			break;
		}
	}

	_parts.remove_at(index);
}

void TimEngine::startMachine() {
	_simulation.build(*_renderer, *_level, _parts);
	_mode = kModeRun;
	_heldSlot = -1;
}

void TimEngine::stopMachine() {
	_mode = kModeBuild;
}

void TimEngine::drawPartsBin() {
	const byte frameColor = _palette.findBestColor(255, 255, 255);
	const byte backColor = _palette.findBestColor(0, 0, 170);
	const byte pickedColor = _palette.findBestColor(255, 255, 85);

	_screen.fillRect(Common::Rect(0, kPlayfieldBottom, kScreenWidth, kScreenHeight), backColor);
	_screen.hLine(0, kPlayfieldBottom, kScreenWidth - 1, frameColor);

	const Graphics::Font *font = FontMan.getFontByUsage(Graphics::FontManager::kGUIFont);

	int x = 4;

	for (uint i = 0; i < _bin.size() && x < kScreenWidth; i++) {
		const Graphics::Surface *image = _bin[i].image;
		const int width = MAX<int>(image ? image->w : 0, 32);

		if (image && _bin[i].count)
			_renderer->blit(_screen, *image, x, kPlayfieldBottom + 6);

		if ((int)i == _heldSlot)
			_screen.frameRect(Common::Rect(x - 2, kPlayfieldBottom + 3,
										   x + width + 2, kScreenHeight - 12), pickedColor);

		if (font) {
			// A belt has to be strung between two parts, which is not
			// supported yet, so its slot is shown but cannot be picked up.
			const bool usable = _bin[i].count && !_bin[i].part.isLink();
			const Common::String count = Common::String::format("%d", _bin[i].count);

			font->drawString(&_screen, count, x, kScreenHeight - font->getFontHeight() - 2,
							 width, usable ? frameColor : backColor + 1);
		}

		x += width + 6;
	}
}

void TimEngine::drawStatusText() {
	const Graphics::Font *font = FontMan.getFontByUsage(Graphics::FontManager::kGUIFont);

	if (!font || !_level)
		return;

	const byte textColor = _palette.findBestColor(255, 255, 255);
	const byte backColor = _palette.findBestColor(0, 0, 0);

	_screen.fillRect(Common::Rect(0, 0, kScreenWidth, kStatusHeight), backColor);

	Common::String caption;

	switch (_mode) {
	case kModeSolved:
		caption = Common::String::format("SOLVED!  %s   -  space to build again",
										 _level->title().c_str());
		break;

	case kModeRun:
		caption = Common::String::format("Running   %s   -  space to stop",
										 _level->title().c_str());
		break;

	default:
		caption = Common::String::format("%s  (%d/%d)  %s   -  space to run",
										 _levelNames[_levelIndex].c_str(), _levelIndex + 1,
										 (int)_levelNames.size(), _level->title().c_str());
		break;
	}

	font->drawString(&_screen, caption, 2, 1, kScreenWidth - 4, textColor);

	// The goal text sits just under the caption while the player is building.
	if (_mode == kModeBuild && !_level->goal().empty()) {
		_screen.fillRect(Common::Rect(0, kStatusHeight, kScreenWidth, kStatusHeight * 2), backColor);
		font->drawString(&_screen, _level->goal(), 2, kStatusHeight + 1, kScreenWidth - 4, textColor);
	}
}

void TimEngine::drawSolvedBanner() {
	if (_mode != kModeSolved)
		return;

	const Graphics::Font *font = FontMan.getFontByUsage(Graphics::FontManager::kGUIFont);

	if (!font)
		return;

	const byte inkColor = _palette.findBestColor(255, 255, 85);
	const byte backColor = _palette.findBestColor(0, 0, 0);
	const int height = font->getFontHeight() * 3;
	const int top = (kPlayfieldBottom - height) / 2;

	Common::Rect banner(kScreenWidth / 4, top, kScreenWidth * 3 / 4, top + height);

	_screen.fillRect(banner, backColor);
	_screen.frameRect(banner, inkColor);

	font->drawString(&_screen, "PUZZLE SOLVED", banner.left, top + font->getFontHeight(),
					 banner.width(), inkColor, Graphics::kTextAlignCenter);
}

void TimEngine::drawHeldPart() {
	if (_heldSlot < 0 || _mouse.y >= kPlayfieldBottom)
		return;

	const Graphics::Surface *image = _bin[_heldSlot].image;

	if (!image)
		return;

	int x = _mouse.x - image->w / 2;
	int y = _mouse.y - image->h / 2;

	x -= x % kPlacementGrid;
	y -= y % kPlacementGrid;

	_renderer->blit(_screen, *image, x, y,
					_bin[_heldSlot].part.flipHoriz(), _bin[_heldSlot].part.flipVert());
}

void TimEngine::redraw() {
	_screen.fillRect(Common::Rect(kScreenWidth, kPlayfieldBottom), _backgroundColor);

	if (_level) {
		if (_mode == kModeBuild) {
			_renderer->drawParts(_screen, _parts);
			drawHeldPart();
		} else {
			_renderer->drawParts(_screen, _parts, kDrawScenery);

			const Common::Array<Body> &bodies = _simulation.bodies();

			for (uint i = 0; i < bodies.size(); i++) {
				const Body &body = bodies[i];

				if (!body.active)
					continue;

				const Bitmap *bitmap = _renderer->bitmapForPart(body.type);
				const Graphics::Surface *sprite = bitmap ? bitmap->frame(body.appearance) : nullptr;

				if (sprite)
					_renderer->blit(_screen, *sprite, (int)body.x - sprite->w / 2,
									(int)body.y - sprite->h / 2);
			}
		}
	}

	drawPartsBin();
	drawStatusText();
	drawSolvedBanner();

	g_system->copyRectToScreen(_screen.getPixels(), _screen.pitch, 0, 0, kScreenWidth, kScreenHeight);
}

void TimEngine::handleEvent(const Common::Event &event) {
	switch (event.type) {
	case Common::EVENT_QUIT:
	case Common::EVENT_RETURN_TO_LAUNCHER:
		_quit = true;
		break;

	case Common::EVENT_MOUSEMOVE:
		_mouse = event.mouse;
		break;

	case Common::EVENT_LBUTTONDOWN:
		_mouse = event.mouse;

		if (_mode != kModeBuild)
			break;

		if (_mouse.y >= kPlayfieldBottom) {
			const int slot = slotAtBinPosition(_mouse.x);

			_heldSlot = (slot >= 0 && _bin[slot].count && !_bin[slot].part.isLink()) ? slot : -1;
		} else if (_heldSlot >= 0) {
			placeHeldPart(_mouse.x, _mouse.y);
		}
		break;

	case Common::EVENT_RBUTTONDOWN:
		_mouse = event.mouse;

		if (_mode != kModeBuild)
			break;

		if (_heldSlot >= 0) {
			_heldSlot = -1;
		} else {
			const int index = placedPartAt(_mouse.x, _mouse.y);

			if (index >= 0)
				returnPartToBin(index);
		}
		break;

	case Common::EVENT_KEYDOWN:
		switch (event.kbd.keycode) {
		case Common::KEYCODE_ESCAPE:
			_quit = true;
			break;

		case Common::KEYCODE_SPACE:
			if (_mode == kModeBuild)
				startMachine();
			else
				stopMachine();
			break;

		case Common::KEYCODE_r:
			if (_mode == kModeBuild)
				showLevel(_levelIndex);
			else
				startMachine();
			break;

		case Common::KEYCODE_RIGHT:
		case Common::KEYCODE_PAGEDOWN:
			if (_levelIndex + 1 < _levelNames.size())
				showLevel(_levelIndex + 1);
			break;

		case Common::KEYCODE_LEFT:
		case Common::KEYCODE_PAGEUP:
			if (_levelIndex > 0)
				showLevel(_levelIndex - 1);
			break;

		default:
			break;
		}
		break;

	default:
		break;
	}
}

Common::Error TimEngine::run() {
	initGraphics(kScreenWidth, kScreenHeight);

	setDebugger(new Console(this));

	if (!loadArchive())
		return Common::Error(Common::kReadingFailed, "Could not read RESOURCE.MAP");

	if (!loadGamePalette())
		return Common::Error(Common::kReadingFailed, "Could not read the game palette");

	g_system->getPaletteManager()->setPalette(_palette);

	findLevels();

	if (_levelNames.empty())
		return Common::Error(Common::kNoGameDataFoundError, "The archive holds no puzzles");

	_screen.create(kScreenWidth, kScreenHeight, Graphics::PixelFormat::createFormatCLUT8());
	_renderer = new Renderer(*_archive, _transparentColor);

	CursorMan.replaceCursor(kArrowCursor, 11, 16, 0, 0, 0);
	CursorMan.replaceCursorPalette(kCursorPalette, 0, 3);
	CursorMan.showMouse(true);

	showLevel(0);

	while (!shouldQuit() && !_quit) {
		Common::Event event;

		while (g_system->getEventManager()->pollEvent(event))
			handleEvent(event);

		if (_mode == kModeRun) {
			_simulation.tick();

			if (_simulation.won())
				_mode = kModeSolved;
		}

		redraw();

		g_system->updateScreen();
		g_system->delayMillis(16);
	}

	return Common::kNoError;
}

} // End of namespace Tim
