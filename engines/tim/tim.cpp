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

#include "common/file.h"
#include "image/bmp.h"

#include "common/file.h"
#include "image/bmp.h"

#include "common/file.h"
#include "image/bmp.h"

#include "engines/util.h"

#include "graphics/cursorman.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
#include "graphics/paletteman.h"

#include "audio/audiostream.h"
#include "audio/decoders/raw.h"

#include "tim/console.h"
#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/resource.h"
#include "tim/shapes.h"
#include "tim/tim.h"

namespace Tim {

/** The teal the original game paints its playfield with. */
static const byte kBackgroundR = 0x00;
static const byte kBackgroundG = 0xa0;
static const byte kBackgroundB = 0xa0;

/**
 * Frames of CP.BMP. The control panel artwork holds each button twice, once
 * as it sits and once as it looks pressed.
 */
static const uint kFramePlay = 16;
static const uint kFramePlayPressed = 17;
static const uint kFrameStop = 18;
static const uint kFrameStopPressed = 19;

/**
 * Frames of MOUSE.BMP. It holds the pointer itself and, after the pointers
 * the game uses over its menus, the little tools that hover over a part.
 */
static const uint kFramePointer = 0;
static const uint kFrameHand = 2;        ///< carrying a part about
static const uint kFrameStretchWide = 6; ///< stretching one sideways
static const uint kFrameStretchTall = 7; ///< stretching one up and down
static const uint kFrameTrash = 27;
static const uint kFrameStretch = 28;
static const uint kFrameTurnAbout = 30;
static const uint kFrameTurnOver = 31;

/** In GP_BORD.BMP, among the pieces of the frame round the board. */
static const uint kFrameKnot = 36;

/** How much room a tool takes when the artwork is missing. */
static const int kToolSize = 11;

/** Walls are built from tiles of this size. */
static const int kWallTileSize = 16;

/**
 * What things are built from is kept to the grid that the walls of every
 * puzzle are on. The rest goes anywhere.
 */
static const int kPlacementGrid = 16;

/** How much of a part that goes anywhere has to show at the edges. */
static const int kLeastShown = 12;
static const int kFurthestAcross = 565;
static const int kFurthestDown = 357;

/**
 * Geometry of the score panels, measured from SCORE1.BMP. Each panel carries
 * a row of windows the digit wheels show through, all of them 24 pixels wide
 * and 32 apart; the SCORE panel has six and each bonus panel has four.
 */
static const int kScorePanelX[3] = {0, 264, 440};
static const int kScoreDigitCount[3] = {6, 4, 4};
static const int kScoreFirstWindowX[3] = {45, 29, 29};
static const int kScoreWindowPitch = 32;
static const int kScoreWindowY = 19;
static const int kScoreWindowW = 24;
static const int kScoreWindowH = 26;

/**
 * SCORE2.BMP holds two windows onto one cyclic strip of digits, twenty one
 * pixels apart. The first frame runs nine, nought, one, two, three, four,
 * five and the second four through nought, so between them every digit can
 * be shown. These offsets are the glyph centres measured off the artwork.
 */
static const int kDigitPitch = 21;
static const int kDigitZeroCentre = 41; ///< of "0" in the first frame
static const int kDigitSixCentre = 62;  ///< of "6" in the second frame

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

TimEngine::TimEngine(OSystem *syst, const TimGameDescription *gameDesc) :
		Engine(syst), _gameDescription(gameDesc), _archive(nullptr), _renderer(nullptr),
		_level(nullptr), _icons(nullptr), _scorePanels(nullptr), _scoreDigits(nullptr),
		_controlPanel(nullptr), _pointerArt(nullptr), _boardArt(nullptr),
		_transparentColor(0), _backgroundColor(0), _levelIndex(0),
		_playingMusic(0), _placedFirst(0), _heldSlot(-1), _binScroll(0), _beltFrom(-1), _beltFromSlot(0),
		_mode(kModeBuild), _heldButton(kButtonNone), _quit(false),
		_dragFromX(0), _dragFromY(0), _linkPart(-1), _linkEnd(0),
		_drag(kDragNothing), _dragPart(-1), _dragOffsetX(0), _dragOffsetY(0),
		_pointer(kFramePointer) {
}

TimEngine::~TimEngine() {
	_screen.free();
	_playfield.free();

	delete _icons;
	delete _scorePanels;
	delete _scoreDigits;
	delete _controlPanel;
	delete _pointerArt;
	delete _boardArt;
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

bool TimEngine::loadInterfaceArt() {
	static const char *const names[] = {"ICONS.BMP", "SCORE1.BMP", "SCORE2.BMP", "CP.BMP",
									   "MOUSE.BMP", "GP_BORD.BMP"};
	Bitmap **targets[] = {&_icons, &_scorePanels, &_scoreDigits, &_controlPanel, &_pointerArt,
						  &_boardArt};

	for (uint i = 0; i < ARRAYSIZE(names); i++) {
		Common::SeekableReadStream *stream =
			_archive->createReadStreamForMember(Common::Path(names[i]));

		if (!stream) {
			warning("TimEngine: the archive is missing %s", names[i]);
			return false;
		}

		Bitmap *bitmap = new Bitmap();
		const bool ok = bitmap->load(*stream, _transparentColor);

		delete stream;

		if (!ok) {
			warning("TimEngine: could not decode %s", names[i]);
			delete bitmap;
			return false;
		}

		*targets[i] = bitmap;
	}

	return true;
}

/**
 * The puzzles are named L1 to L87, so ordering them by name would put L10
 * straight after L1. Order by the number instead.
 */
static uint puzzleNumber(const Common::String &name) {
	uint number = 0;

	for (uint i = 0; i < name.size(); i++) {
		if (Common::isDigit(name[i]))
			number = number * 10 + (name[i] - '0');
		else if (number)
			break;
	}

	return number;
}

struct PuzzleOrder {
	bool operator()(const Common::String &a, const Common::String &b) const {
		const uint left = puzzleNumber(a);
		const uint right = puzzleNumber(b);

		return (left != right) ? (left < right) : (a < b);
	}
};

void TimEngine::findLevels() {
	Common::ArchiveMemberList members;

	_archive->listMembers(members);

	for (Common::ArchiveMemberList::const_iterator it = members.begin(); it != members.end(); ++it) {
		const Common::String name = (*it)->getFileName();

		// Puzzles use .LEV; saved machines use .TIM and, in TIM2, .GKC.
		if (name.hasSuffixIgnoreCase(".LEV"))
			_levelNames.push_back(name);
	}

	Common::sort(_levelNames.begin(), _levelNames.end(), PuzzleOrder());

	debugC(1, kDebugLevel, "Found %d puzzles in the archive", (int)_levelNames.size());
}

void TimEngine::playSound(uint16 id) {
	uint32 size = 0;
	byte *data = _sounds.loadSound(id, size);

	if (!data) {
		warning("TimEngine: the bank holds no sound %d", id);
		return;
	}

	uint16 rate = 0;
	const byte *samples = nullptr;
	uint32 length = 0;

	if (getSampledSound(data, size, rate, samples, length)) {
		// A recording goes straight to the mixer. The stream is given its
		// own copy so the sound can be let go of here.
		byte *copy = (byte *)malloc(length);

		if (copy) {
			memcpy(copy, samples, length);

			Audio::SeekableAudioStream *stream =
				Audio::makeRawStream(copy, length, rate, Audio::FLAG_UNSIGNED);

			_mixer->stopHandle(_sampleHandle);
			_mixer->playStream(Audio::Mixer::kSFXSoundType, &_sampleHandle, stream);
		}
	} else if (SoundBank::isMusic(id)) {
		_sound.playMusic(data, size);
	} else {
		_sound.playEffect(data, size);
	}

	free(data);
}

void TimEngine::playLevelMusic() {
	const uint16 track = _level ? _level->music() : 0;

	if (!track || track == _playingMusic)
		return;

	uint32 size = 0;
	byte *data = _sounds.loadSound(track, size);

	if (!data) {
		warning("TimEngine: the bank holds no track %d", track);
		return;
	}

	_sound.playMusic(data, size);
	_playingMusic = track;

	debugC(1, kDebugResource, "Playing track %d, \"%s\"", track,
		   _sounds.nameFor(track).c_str());

	// The player keeps its own copy of what it needs.
	free(data);
}

/** Whether two parts go under the same picture in the bin. */
static bool sameKind(const Part &a, const Part &b) {
	// Nothing turns a wall that stands into one that lies.
	if (a.isWall() && (a.width1 < a.height1) != (b.width1 < b.height1))
		return false;

	return a.type == b.type && a.appearance == b.appearance;
}

void TimEngine::layOutLevel() {
	_parts.clear();
	_bin.clear();
	_heldSlot = -1;
	_binScroll = 0;
	_beltFrom = -1;
	_ropePulleys.clear();
	_linkPart = -1;
	_heldButton = kButtonNone;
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
			if (sameKind(_bin[j].part, part)) {
				_bin[j].count++;
				merged = true;
				break;
			}
		}

		if (merged)
			continue;

		BinSlot slot;

		slot.part = part;
		slot.part.unjoin();
		slot.count = 1;

		// The bin shows the game's own icon for a part rather than the part
		// itself, which is also the only artwork belts and ropes have.
		slot.image = _icons->frame(part.type);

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
	playLevelMusic();

	debugC(1, kDebugLevel, "Loaded %s: \"%s\", %d part(s) on the board, %d bin slot(s)",
		   _levelNames[_levelIndex].c_str(), _level->title().c_str(),
		   (int)_parts.size(), (int)_bin.size());

	redraw();

	return true;
}

Common::Rect TimEngine::playButtonRect() const {
	return Common::Rect(kPlayfieldWidth + 7, 4, kPlayfieldWidth + 31, 38);
}

Common::Rect TimEngine::stopButtonRect() const {
	return Common::Rect(kPlayfieldWidth + 35, 10, kPlayfieldWidth + 59, 33);
}

Common::Rect TimEngine::dialogRect() const {
	const int width = 320;
	const int height = 132;

	return Common::Rect((kPlayfieldWidth - width) / 2, (kPlayfieldHeight - height) / 2,
						(kPlayfieldWidth + width) / 2, (kPlayfieldHeight + height) / 2);
}

Common::Rect TimEngine::replayButtonRect() const {
	const Common::Rect box = dialogRect();

	return Common::Rect(box.left + 36, box.bottom - 36, box.left + 136, box.bottom - 14);
}

Common::Rect TimEngine::advanceButtonRect() const {
	const Common::Rect box = dialogRect();

	return Common::Rect(box.right - 136, box.bottom - 36, box.right - 36, box.bottom - 14);
}

Button TimEngine::buttonAt(int x, int y) const {
	if (_mode == kModeSolved) {
		// The dialog takes every click while it is up.
		if (replayButtonRect().contains(x, y))
			return kButtonReplay;
		if (advanceButtonRect().contains(x, y))
			return kButtonAdvance;
		if (dialogRect().contains(x, y))
			return kButtonNone;
	}

	if (playButtonRect().contains(x, y))
		return kButtonPlay;
	if (stopButtonRect().contains(x, y))
		return kButtonStop;

	return kButtonNone;
}

void TimEngine::pressButton(Button button) {
	switch (button) {
	case kButtonPlay:
		if (_mode != kModeRun)
			startMachine();
		break;

	case kButtonStop:
		if (_mode != kModeBuild)
			stopMachine();
		break;

	case kButtonReplay:
		// Put the machine back to the start and let it run again.
		startMachine();
		break;

	case kButtonAdvance:
		if (_levelIndex + 1 < _levelNames.size())
			showLevel(_levelIndex + 1);
		else
			stopMachine();
		break;

	default:
		break;
	}
}

int TimEngine::binSlotHeight(uint slot) const {
	if (slot >= _bin.size())
		return 0;

	// One the player has used up leaves the bin rather than sitting there
	// with nothing against it, and the rest close up over its place.
	if (!_bin[slot].count)
		return 0;

	const Graphics::Surface *image = _bin[slot].image;

	// Enough room for the icon plus the count printed underneath it.
	return MAX<int>(image ? image->h : 0, 16) + 12;
}

int TimEngine::binTotalHeight() const {
	int total = 0;

	for (uint i = 0; i < _bin.size(); i++)
		total += binSlotHeight(i);

	return total;
}

int TimEngine::slotAtBinPosition(int y) const {
	if (y < kBinHeaderHeight)
		return -1;

	int top = kBinHeaderHeight + 2 - _binScroll;

	for (uint i = 0; i < _bin.size(); i++) {
		const int height = binSlotHeight(i);

		if (y >= top && y < top + height)
			return (int)i;

		top += height;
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

/** How far below the pointer the belt in hand is carried. */
static const int kHeldLinkOffset = 6;

/** How far apart, across or down, a belt can join things. */
static const int kBeltReach = 140;

static bool beltReaches(const Part &from, const Part &to) {
	return ABS(from.x - to.x) <= kBeltReach && ABS(from.y - to.y) <= kBeltReach;
}

/** How near the pointer has to come to an end before it answers. */
static const int kLinkEndReach = 8;

void TimEngine::linkEndAnchor(const Part &link, int end, int &x, int &y) const {
	const int on = end ? link.linkB : link.linkA;

	x = y = -1000;

	if (on < 0 || on >= (int)_parts.size())
		return;

	const Part &part = _parts[on];

	// A belt sits on the pulley, a rope is tied where the part says.
	if (link.drivesLink()) {
		_renderer->beltAnchor(part, x, y);
		return;
	}

	_renderer->ropeAnchor(part, x, y, end ? link.ropeSlotB : link.ropeSlotA);
}

byte TimEngine::ropeSlotAt(int part, int x, int y) const {
	const Part &on = _parts[part];

	if (on.type != kPartTeeter)
		return 0;

	int leftX, rightX, unused;

	_renderer->ropeAnchor(on, leftX, unused, 0);
	_renderer->ropeAnchor(on, rightX, unused, 1);

	return ABS(x - rightX) < ABS(x - leftX) ? 1 : 0;
}

Common::Rect TimEngine::linkTrashRect(const Part &link, int end) const {
	const Graphics::Surface *art = _pointerArt ? _pointerArt->frame(kFrameTrash) : nullptr;
	const int w = art ? art->w : kToolSize;
	const int h = art ? art->h : kToolSize;

	int x, y;

	linkEndAnchor(link, end, x, y);

	const int on = end ? link.linkB : link.linkA;
	const int radius = (on >= 0 && on < (int)_parts.size())
					   ? MAX(_parts[on].beltRadius(), 4) : 4;

	// Up and to the right of the end, clear of the ring drawn round it.
	return Common::Rect(x + radius + 2, y - radius - 2 - h,
						x + radius + 2 + w, y - radius - 2);
}

int TimEngine::linkEndAt(int x, int y, int &end) const {
	int best = -1;
	int bestDistance = 0;

	// Only what the player strung up can be unhooked, and the end nearest
	// the pointer wins when two of them sit on the same pulley.
	for (uint i = _placedFirst; i < _parts.size(); i++) {
		const Part &link = _parts[i];

		if (!link.isLink() || link.placement == kPlacementBin)
			continue;

		for (int e = 0; e < 2; e++) {
			int ax, ay;

			linkEndAnchor(link, e, ax, ay);

			const int dx = x - ax;
			const int dy = y - ay;
			const int distance = dx * dx + dy * dy;

			// The little trash can counts as part of the end, so that it
			// stays up while the pointer travels onto it.
			if (distance > kLinkEndReach * kLinkEndReach
				&& !linkTrashRect(link, e).contains(x, y))
				continue;

			if (best < 0 || distance < bestDistance) {
				best = (int)i;
				bestDistance = distance;
				end = e;
			}
		}
	}

	return best;
}

int TimEngine::hoveredLinkEnd(int &end) const {
	if (_mode != kModeBuild || _heldSlot >= 0 || _linkPart >= 0 || _drag != kDragNothing)
		return -1;

	if (_mouse.x >= kPlayfieldWidth || _mouse.y >= kPlayfieldHeight)
		return -1;

	return linkEndAt(_mouse.x, _mouse.y, end);
}

bool TimEngine::partHasBelt(int index, int ignoreLink) const {
	for (uint i = 0; i < _parts.size(); i++) {
		const Part &link = _parts[i];

		if ((int)i == ignoreLink || !link.drivesLink() || link.placement == kPlacementBin)
			continue;

		if (link.linkA == index || link.linkB == index)
			return true;
	}

	return false;
}

int TimEngine::partTakingBeltAt(int x, int y, int ignoreLink) const {
	const int other = ignoreLink < 0 ? _beltFrom
					: _linkEnd ? _parts[ignoreLink].linkA : _parts[ignoreLink].linkB;
	int best = -1;
	int bestDistance = 0;

	// Go by how close the click is to the pulley, so that overlapping parts
	// pick the one the player was aiming at.
	for (uint i = 0; i < _parts.size(); i++) {
		const Part &part = _parts[i];

		if (!part.takesBelt() || part.placement == kPlacementBin)
			continue;

		// One pulley carries one belt, so one that is already driving
		// something is not on offer for another.
		if (partHasBelt((int)i, ignoreLink))
			continue;

		// And a belt only stretches so far.
		if (other >= 0 && other < (int)_parts.size()
			&& !beltReaches(part, _parts[other]))
			continue;

		int px, py;

		_renderer->beltAnchor(part, px, py);

		const int dx = x - px;
		const int dy = y - py;
		const int distance = dx * dx + dy * dy;

		// Anywhere on the part will do, but the nearest pulley wins.
		if (!partRect(part).contains(x, y))
			continue;

		if (best < 0 || distance < bestDistance) {
			best = (int)i;
			bestDistance = distance;
		}
	}

	return best;
}

Common::Rect TimEngine::partRect(const Part &part) const {
	const int left = part.x + _level->originX();
	const int top = part.y + _level->originY();

	return Common::Rect(left, top, left + MAX<int>(part.width1, 8), top + MAX<int>(part.height1, 8));
}

int TimEngine::partTakingRopeAt(int x, int y, int ignoreLink) const {
	int best = -1;
	int bestDistance = 0;

	for (uint i = 0; i < _parts.size(); i++) {
		const Part &part = _parts[i];

		if (part.placement == kPlacementBin || !partRect(part).contains(x, y))
			continue;

		byte slot = 0;

		if (part.isPulley()) {
			// It goes over a pulley on the way to somewhere else, so there is
			// nothing to begin or to end at one, nor to go back to.
			if (_beltFrom < 0 || ignoreLink >= 0 || part.ropeNeighbourA >= 0 || part.ropeNeighbourB >= 0)
				continue;

			bool used = false;

			for (uint k = 0; k < _ropePulleys.size(); k++)
				used = used || _ropePulleys[k] == i;

			if (used)
				continue;
		} else {
			if (!part.ropeEnds())
				continue;

			slot = ropeSlotAt((int)i, x, y);

			// Only one rope can be tied to each end of a thing, but one that
			// has been taken off can go back.
			const bool same = ignoreLink >= 0
				&& (_linkEnd ? _parts[ignoreLink].linkB : _parts[ignoreLink].linkA) == (int)i
				&& (_linkEnd ? _parts[ignoreLink].ropeSlotB : _parts[ignoreLink].ropeSlotA) == slot;

			if (!same && (slot ? part.connected2 : part.connected1) >= 0)
				continue;
		}

		int px, py;

		_renderer->ropeAnchor(part, px, py, slot);

		const int distance = (x - px) * (x - px) + (y - py) * (y - py);

		if (best < 0 || distance < bestDistance) {
			best = (int)i;
			bestDistance = distance;
		}
	}

	return best;
}

int TimEngine::partTakingLinkAt(int x, int y, bool rope, int ignoreLink) const {
	return rope ? partTakingRopeAt(x, y, ignoreLink) : partTakingBeltAt(x, y, ignoreLink);
}

void TimEngine::settlePart(int index) {
	if (_parts[index].flags3 & kPartNeedsPower)
		plugIn(_parts, index);

	// The ropes the player tied to it may pull another way now.
	for (uint i = _placedFirst; i < _parts.size(); i++) {
		if (_parts[i].isLink() && !_parts[i].drivesLink())
			turnPulleys(_parts, _parts[i]);
	}
}

int TimEngine::partAt(int x, int y) const {
	// Later parts are drawn on top, so search backwards.
	for (uint i = _parts.size(); i > 0; i--) {
		const Part &part = _parts[i - 1];

		if (part.placement == kPlacementBin)
			continue;

		const Common::Rect box(part.x + _level->originX(), part.y + _level->originY(),
							   part.x + _level->originX() + MAX<int>(part.width1, 8),
							   part.y + _level->originY() + MAX<int>(part.height1, 8));

		if (box.contains(x, y))
			return (int)(i - 1);
	}

	return -1;
}

void TimEngine::flipPart() {
	// Flipping turns a wall switch on, and faces a part the other way.
	if (_heldSlot >= 0) {
		if (_bin[_heldSlot].part.mayFlipHoriz())
			_bin[_heldSlot].part.flags2 ^= kAppearanceFlipHoriz;

		return;
	}

	if (_mouse.x >= kPlayfieldWidth || _mouse.y >= kPlayfieldHeight)
		return;

	const int index = partAt(_mouse.x, _mouse.y);

	if (index >= 0 && _parts[index].mayFlipHoriz())
		applyTool(index, kToolFlipHoriz);
}

int TimEngine::hoveredPart() const {
	// Whatever is being carried or stretched stays the one in hand.
	if (_drag != kDragNothing)
		return _dragPart;

	// Only what the player put down can be fiddled with.
	if (_mode != kModeBuild || _heldSlot >= 0)
		return -1;

	if (_mouse.x >= kPlayfieldWidth || _mouse.y >= kPlayfieldHeight)
		return -1;

	// An end hooked to this part is the nearer thing to be working on, so it
	// takes the pointer and the tools stay down.
	int end;

	if (linkEndAt(_mouse.x, _mouse.y, end) >= 0)
		return -1;

	const int index = placedPartAt(_mouse.x, _mouse.y);

	if (index >= 0)
		return index;

	// Keep the tools up while the pointer is on one of them.
	for (uint i = _parts.size(); i > _placedFirst; i--) {
		for (int t = kToolDelete; t <= kToolSizeRight; t++) {
			const Common::Rect box = toolRect(_parts[i - 1], (PartTool)t);

			if (!box.isEmpty() && box.contains(_mouse.x, _mouse.y))
				return (int)(i - 1);
		}
	}

	return -1;
}

bool TimEngine::canResize(const Part &part) const {
	return (part.flags2 & (kPartWider | kPartTaller)) != 0;
}

/** The picture the game uses for each of the tools. */
static uint toolFrame(PartTool tool) {
	switch (tool) {
	case kToolDelete:
		return kFrameTrash;
	case kToolFlipHoriz:
		return kFrameTurnAbout;
	case kToolFlipVert:
		return kFrameTurnOver;
	default:
		return kFrameStretch;
	}
}

Common::Rect TimEngine::toolRect(const Part &part, PartTool tool) const {
	const Graphics::Surface *art = _pointerArt ? _pointerArt->frame(toolFrame(tool)) : nullptr;
	const int w = art ? art->w : kToolSize;
	const int h = art ? art->h : kToolSize;

	const int left = part.x + _level->originX();
	const int top = part.y + _level->originY();
	const int width = MAX<int>(part.width1, 8);
	const int height = MAX<int>(part.height1, 8);
	const int middle = top + height / 2 - h / 2;

	switch (tool) {
	case kToolDelete:
		// Above the part and off to the left, as the game puts it.
		return Common::Rect(left - w - 2, top - h - 2, left - 2, top - 2);

	case kToolFlipHoriz:
		if (!part.mayFlipHoriz())
			return Common::Rect();

		return Common::Rect(left - w - 2, top + height + 2, left - 2, top + height + 2 + h);

	case kToolFlipVert:
		if (!part.mayFlipVert())
			return Common::Rect();

		return Common::Rect(left + width + 2, top + height + 2,
							left + width + 2 + w, top + height + 2 + h);

	case kToolSizeLeft:
		if (!canResize(part))
			return Common::Rect();

		return Common::Rect(left - w - 2, middle, left - 2, middle + h);

	case kToolSizeRight:
		if (!canResize(part))
			return Common::Rect();

		return Common::Rect(left + width + 2, middle, left + width + 2 + w, middle + h);

	default:
		return Common::Rect();
	}
}

PartTool TimEngine::toolAt(int index, int x, int y) const {
	if (index < 0 || index >= (int)_parts.size())
		return kToolNone;

	for (int t = kToolDelete; t <= kToolSizeRight; t++) {
		const Common::Rect box = toolRect(_parts[index], (PartTool)t);

		if (!box.isEmpty() && box.contains(x, y))
			return (PartTool)t;
	}

	return kToolNone;
}

void TimEngine::applyTool(int index, PartTool tool) {
	if (index < 0 || index >= (int)_parts.size())
		return;

	Part &part = _parts[index];

	switch (tool) {
	case kToolDelete:
		returnPartToBin(index);
		return;

	case kToolFlipHoriz:
		part.flags2 ^= kAppearanceFlipHoriz;
		settlePart(index);
		return;

	case kToolFlipVert:
		part.flags2 ^= kAppearanceFlipVert;
		settlePart(index);
		return;

	default:
		// The ones that stretch it follow the pointer instead.
		return;
	}
}

void TimEngine::beginDrag(int index, PartTool tool) {
	if (index < 0 || index >= (int)_parts.size())
		return;

	_dragPart = index;

	const Part &part = _parts[index];

	if (tool == kToolSizeLeft || tool == kToolSizeRight) {
		_drag = (tool == kToolSizeLeft) ? kDragSizeLeft : kDragSizeRight;
		return;
	}

	_drag = kDragMove;
	_dragOffsetX = _mouse.x - (part.x + _level->originX());
	_dragOffsetY = _mouse.y - (part.y + _level->originY());
	_dragFromX = part.x;
	_dragFromY = part.y;

	// What is plugged into it does not come along.
	if (part.flags3 & kPartGivesPower)
		unplug(_parts, index);
}

void TimEngine::setLength(Part &part, int wanted, bool fromLeft) {
	const bool upright = part.isWall() && part.width1 <= kWallTileSize;

	if (wanted < kWallTileSize)
		wanted = kWallTileSize;

	if (part.isWall()) {
		// A wall is built from tiles, so it comes in whole ones.
		int tiles = (wanted + kWallTileSize / 2) / kWallTileSize;

		tiles = CLIP(tiles, part.type == kPartBrickWall ? 1 : 2, 15);

		const int now = tiles * kWallTileSize;
		const int was = upright ? part.height1 : part.width1;

		if (upright) {
			part.height1 = part.height2 = (int16)now;

			if (fromLeft)
				part.y = (int16)(part.y - (now - was));
		} else {
			part.width1 = part.width2 = (int16)now;

			if (fromLeft)
				part.x = (int16)(part.x - (now - was));
		}

		return;
	}

	// Otherwise the artwork holds the lengths it comes in, so take whichever
	// is nearest what is being asked for.
	const Bitmap *bitmap = _renderer->bitmapForPart(part.type);

	if (!bitmap || !bitmap->frameCount())
		return;

	const Graphics::Surface *was = bitmap->frame(part.appearance);
	int best = -1, bestGap = 0;

	for (uint i = 0; i < bitmap->frameCount(); i++) {
		const Graphics::Surface *frame = bitmap->frame(i);

		if (!frame || !frame->w)
			continue;

		const int gap = ABS(frame->w - wanted);

		if (best < 0 || gap < bestGap) {
			best = (int)i;
			bestGap = gap;
		}
	}

	if (best < 0 || best == (int)part.appearance)
		return;

	const Graphics::Surface *now = bitmap->frame(best);

	part.appearance = (uint16)best;

	if (now) {
		if (fromLeft && was)
			part.x = (int16)(part.x - (now->w - was->w));

		part.width1 = part.width2 = now->w;
	}

	// The wheel of a conveyor is somewhere else in each of its lengths, and
	// each has a picture for every step of its going round.
	static const byte wheels[] = {9, 23, 38, 44, 59};

	if (part.type == kPartConveyor && best / 7 < ARRAYSIZE(wheels))
		part.beltAnchorX = wheels[best / 7];
}

void TimEngine::updateDrag() {
	if (_drag == kDragNothing || _dragPart < 0 || _dragPart >= (int)_parts.size())
		return;

	Part &part = _parts[_dragPart];

	if (_drag == kDragMove) {
		int x = _mouse.x - _dragOffsetX - _level->originX();
		int y = _mouse.y - _dragOffsetY - _level->originY();

		keepOnBoard(part, x, y);

		part.x = (int16)x;
		part.y = (int16)y;
		settlePart(_dragPart);
		return;
	}

	// Stretching follows the pointer, with the far end staying put, as far as
	// there is room for it.
	const bool upright = part.isWall() && part.width1 <= kWallTileSize;
	const int near = upright ? (part.y + _level->originY()) : (part.x + _level->originX());
	const int far = near + (upright ? part.height1 : part.width1);
	const int at = upright ? _mouse.y : _mouse.x;

	const bool fromLeft = (_drag == kDragSizeLeft);
	const Part before = part;

	for (int wanted = fromLeft ? far - at : at - near;; wanted -= kWallTileSize) {
		part = before;
		setLength(part, wanted, fromLeft);

		if (wanted <= kWallTileSize || placementFits(part, part.x, part.y))
			break;
	}

	settlePart(_dragPart);
}

uint TimEngine::pointerFrame() const {
	if (_mode != kModeBuild)
		return kFramePointer;

	if (_drag == kDragMove)
		return kFrameHand;

	if (_drag != kDragNothing) {
		const Part &part = _parts[_dragPart];

		return (part.isWall() && part.width1 <= kWallTileSize)
			   ? kFrameStretchTall : kFrameStretchWide;
	}

	if (_heldSlot >= 0)
		return kFramePointer;

	const int index = hoveredPart();

	if (index < 0)
		return kFramePointer;

	const PartTool tool = toolAt(index, _mouse.x, _mouse.y);

	if (tool == kToolSizeLeft || tool == kToolSizeRight) {
		const Part &part = _parts[index];

		return (part.isWall() && part.width1 <= kWallTileSize)
			   ? kFrameStretchTall : kFrameStretchWide;
	}

	// Over the part itself, so it can be picked up and carried.
	if (tool == kToolNone && placedPartAt(_mouse.x, _mouse.y) == index)
		return kFrameHand;

	return kFramePointer;
}

void TimEngine::refreshPointer() {
	const uint wanted = pointerFrame();

	if (wanted == _pointer || !_pointerArt)
		return;

	const Graphics::Surface *art = _pointerArt->frame(wanted);

	if (!art)
		return;

	CursorMan.replaceCursor(*art, 0, 0, _transparentColor);
	_pointer = wanted;
}

void TimEngine::drawPartTools() {
	const int index = hoveredPart();

	if (index < 0)
		return;

	const Part &part = _parts[index];
	const byte marker = _palette.findBestColor(243, 243, 0);

	// A dashed box round what is being worked on, the way the game marks it.
	const int left = part.x + _level->originX() - 2;
	const int top = part.y + _level->originY() - 2;
	const int right = left + MAX<int>(part.width1, 8) + 4;
	const int bottom = top + MAX<int>(part.height1, 8) + 4;

	for (int x = left; x <= right; x += 2) {
		if (x >= 0 && x < _screen.w) {
			if (top >= 0)
				*(byte *)_screen.getBasePtr(x, top) = marker;
			if (bottom < _screen.h)
				*(byte *)_screen.getBasePtr(x, bottom) = marker;
		}
	}

	for (int y = top; y <= bottom; y += 2) {
		if (y >= 0 && y < _screen.h) {
			if (left >= 0)
				*(byte *)_screen.getBasePtr(left, y) = marker;
			if (right < _screen.w)
				*(byte *)_screen.getBasePtr(right, y) = marker;
		}
	}

	for (int t = kToolDelete; t <= kToolSizeRight; t++) {
		const Common::Rect box = toolRect(part, (PartTool)t);

		if (box.isEmpty())
			continue;

		const Graphics::Surface *art =
			_pointerArt ? _pointerArt->frame(toolFrame((PartTool)t)) : nullptr;

		if (art) {
			_renderer->blit(_screen, *art, box.left, box.top);
			continue;
		}

		// No artwork, so a plain box will have to do.
		_screen.fillRect(box, marker);
		_screen.frameRect(box, _palette.findBestColor(0, 0, 0));
	}
}

void TimEngine::dropHeldPart() {
	// Whatever is in hand is let go of first, and one that was being carried
	// goes back where it was picked up from.
	if (_drag != kDragNothing) {
		if (_drag == kDragMove && _dragPart >= 0 && _dragPart < (int)_parts.size()) {
			_parts[_dragPart].x = (int16)_dragFromX;
			_parts[_dragPart].y = (int16)_dragFromY;
			settlePart(_dragPart);
		}

		_drag = kDragNothing;
		_dragPart = -1;
		return;
	}

	// A belt taken off at one end goes back where it was.
	if (_linkPart >= 0) {
		_linkPart = -1;
		return;
	}

	// Stringing a belt takes two clicks, so a belt half hooked up is put down
	// before the belt itself is.
	if (!_ropePulleys.empty())
		_ropePulleys.pop_back();
	else if (_beltFrom >= 0)
		_beltFrom = -1;
	else
		_heldSlot = -1;
}

void TimEngine::attachBelt(int from, int to) {
	if (_heldSlot < 0 || from < 0 || to < 0 || from == to)
		return;

	Part belt = _bin[_heldSlot].part;

	// A pulley takes one belt and no more.
	if (belt.drivesLink() && (partHasBelt(from, -1) || partHasBelt(to, -1)))
		return;

	belt.placement = kPlacementMoving;
	belt.linkA = (int16)from;
	belt.linkB = (int16)to;

	if (!belt.drivesLink()) {
		belt.ropeSlotA = _beltFromSlot;
		belt.ropeSlotB = ropeSlotAt(to, _mouse.x, _mouse.y);
	}

	_parts.push_back(belt);

	if (!belt.drivesLink())
		tieRope(_parts, belt, _ropePulleys);

	_ropePulleys.clear();

	if (--_bin[_heldSlot].count == 0)
		_heldSlot = -1;
}

void TimEngine::keepOnBoard(const Part &part, int &x, int &y) const {
	const int width = MAX<int>(part.width1, 8);
	const int height = MAX<int>(part.height1, 8);
	int left = x + _level->originX();
	int top = y + _level->originY();

	// Things may hang over the edges, as long as some of them shows.
	if (part.flags3 & kPartGoesAnywhere) {
		left = CLIP(left, kLeastShown - width, kFurthestAcross);
		top = CLIP(top, kLeastShown - height, kFurthestDown);
	} else {
		left = CLIP(left, 1 - width, kPlayfieldWidth - 1) & ~(kPlacementGrid - 1);
		top = CLIP(top, 1 - height, kPlayfieldHeight - 1) & ~(kPlacementGrid - 1);

		if (left + width <= 0)
			left += kPlacementGrid;

		if (top + height <= 0)
			top += kPlacementGrid;
	}

	x = left - _level->originX();
	y = top - _level->originY();
}

void TimEngine::heldPartPosition(const Part &part, int &x, int &y) const {
	// Centred on the pointer.
	const int width = MAX<int>(part.width1, 8);
	const int height = MAX<int>(part.height1, 8);

	x = _mouse.x - _level->originX() - width / 2;
	y = _mouse.y - _level->originY() - height / 2;
	keepOnBoard(part, x, y);
}

bool TimEngine::placementFits(const Part &part, int x, int y) {
	Common::Array<Part> parts;

	for (uint i = 0; i < _parts.size(); i++) {
		if (_parts[i].placement != kPlacementBin && !_parts[i].isLink()
			&& !(_drag != kDragNothing && (int)i == _dragPart))
			parts.push_back(_parts[i]);
	}

	parts.push_back(part);
	parts.back().x = (int16)x;
	parts.back().y = (int16)y;
	parts.back().placement = kPlacementMoving;

	for (uint i = 0; i < parts.size(); i++)
		parts[i].unjoin();

	return Simulation::lastFits(*_renderer, *_level, parts);
}

void TimEngine::placeHeldPart(int x, int y) {
	if (_heldSlot < 0 || _heldSlot >= (int)_bin.size() || !_bin[_heldSlot].count)
		return;

	_mouse = Common::Point(x, y);

	Part part = _bin[_heldSlot].part;

	part.placement = kPlacementMoving;

	int px, py;

	heldPartPosition(part, px, py);

	// It stays in hand until the player finds somewhere it will go.
	if (!placementFits(part, px, py))
		return;

	part.x = (int16)px;
	part.y = (int16)py;

	_parts.push_back(part);
	settlePart((int)_parts.size() - 1);

	// Putting one down lets go of it, so the pointer goes back to being just
	// a pointer rather than staying loaded with another.
	_bin[_heldSlot].count--;
	_heldSlot = -1;
}

int TimEngine::layOutShippedAnswer() {
	if (!_level || _mode != kModeBuild)
		return 0;

	dropHeldPart();

	// The pieces come after the puzzle's own parts in the file, so a belt
	// naming the two it joins names them by the same numbers the board uses.
	const Common::Array<Part> &shipped = _level->parts();
	int placed = 0;

	for (uint i = 0; i < shipped.size(); i++) {
		const Part &piece = shipped[i];

		if (piece.placement != kPlacementBin)
			continue;

		// A belt belongs to the two parts it is strung between; everything
		// else belongs somewhere on the board.
		if (piece.isLink()) {
			if (piece.linkA < 0 || piece.linkB < 0
				|| piece.linkA >= (int16)_parts.size() || piece.linkB >= (int16)_parts.size())
				continue;
		} else if (piece.x <= 0 && piece.y <= 0) {
			continue;
		}

		Part copy = piece;

		copy.unjoin();
		copy.placement = kPlacementMoving;

		if (piece.isLink()) {
			copy.linkA = piece.linkA;
			copy.linkB = piece.linkB;
		}

		_parts.push_back(copy);

		if (!piece.isLink())
			settlePart((int)_parts.size() - 1);
		else if (!piece.drivesLink())
			tieRope(_parts, copy, Common::Array<uint>());

		for (uint b = 0; b < _bin.size(); b++) {
			if (_bin[b].count && sameKind(_bin[b].part, piece)) {
				_bin[b].count--;
				break;
			}
		}

		placed++;
	}

	return placed;
}

void TimEngine::creditToBin(const Part &part) {
	for (uint i = 0; i < _bin.size(); i++) {
		if (sameKind(_bin[i].part, part)) {
			_bin[i].count++;
			return;
		}
	}

	// It may have been stretched, or a rope may have turned it.
	for (uint i = 0; i < _bin.size(); i++) {
		if (_bin[i].part.type == part.type
			&& (!part.isWall() || (_bin[i].part.width1 < _bin[i].part.height1) == (part.width1 < part.height1))) {
			_bin[i].count++;
			return;
		}
	}
}

void TimEngine::dropLongBelts() {
	for (uint i = _parts.size(); i > _placedFirst; i--) {
		if (i > _parts.size())
			continue;

		const Part &belt = _parts[i - 1];

		if (belt.isLink() && belt.drivesLink() && belt.linkA >= 0 && belt.linkB >= 0
			&& !beltReaches(_parts[belt.linkA], _parts[belt.linkB]))
			returnPartToBin(i - 1);
	}
}

void TimEngine::returnPartToBin(int index) {
	if (index < (int)_placedFirst || index >= (int)_parts.size())
		return;

	Common::Array<bool> doomed;

	doomed.resize(_parts.size());

	for (uint i = 0; i < _parts.size(); i++)
		doomed[i] = false;

	doomed[index] = true;

	// Nor can a rope do without a pulley that it goes over.
	for (uint i = _placedFirst; i < _parts.size(); i++) {
		if (!_parts[i].isLink() || _parts[i].drivesLink())
			continue;

		Common::Array<uint> path;

		followRope(_parts, _parts[i], path);

		for (uint k = 0; k < path.size(); k++)
			doomed[i] = doomed[i] || (int)path[k] == index;
	}

	// A belt cannot stay up once either of the parts it is strung between
	// has gone, and taking that belt down may in turn strand another.
	bool changed = true;

	while (changed) {
		changed = false;

		for (uint i = 0; i < _parts.size(); i++) {
			const Part &part = _parts[i];

			if (doomed[i] || !part.isLink())
				continue;

			const bool lostA = part.linkA >= 0 && doomed[part.linkA];
			const bool lostB = part.linkB >= 0 && doomed[part.linkB];

			if (lostA || lostB) {
				doomed[i] = true;
				changed = true;
			}
		}
	}

	for (uint i = 0; i < _parts.size(); i++) {
		if (!doomed[i])
			continue;

		if (_parts[i].isLink() && !_parts[i].drivesLink())
			untieRope(_parts, _parts[i]);
		else if (!_parts[i].isLink())
			unplug(_parts, i);
	}

	// Parts name the ones they are joined to by position in this list, so rebuilding
	// it means remapping every one of those references.
	Common::Array<int> remap;
	Common::Array<Part> kept;

	remap.resize(_parts.size());

	for (uint i = 0; i < _parts.size(); i++) {
		if (doomed[i]) {
			remap[i] = -1;

			if (i >= _placedFirst)
				creditToBin(_parts[i]);

			continue;
		}

		remap[i] = (int)kept.size();
		kept.push_back(_parts[i]);
	}

	for (uint i = 0; i < kept.size(); i++) {
		Part &part = kept[i];

		int16 *const joined[] = {&part.linkA, &part.linkB, &part.plugA, &part.plugB, &part.connected1,
								 &part.connected2, &part.ropeNeighbourA, &part.ropeNeighbourB};

		for (uint k = 0; k < ARRAYSIZE(joined); k++) {
			// A rope keeps other things than parts in the last few.
			if (part.isLink() && k >= 2)
				break;

			if (*joined[k] >= 0 && *joined[k] < (int)remap.size())
				*joined[k] = (int16)remap[*joined[k]];
		}
	}

	_parts = kept;
	_drag = kDragNothing;
	_dragPart = -1;
	_linkPart = -1;
	_beltFrom = -1;
	_ropePulleys.clear();
}

void TimEngine::startMachine() {
	_drag = kDragNothing;
	_dragPart = -1;

	bool leftOver = false;

	for (uint i = 0; i < _bin.size(); i++) {
		if (_bin[i].part.type == kPartPistol && _bin[i].count)
			leftOver = true;
	}

	// The puzzles go by number, as in L12.LEV.
	_simulation.build(*_renderer, *_level, _parts, atoi(_levelNames[_levelIndex].c_str() + 1), leftOver);
	_mode = kModeRun;
	_heldSlot = -1;
	_beltFrom = -1;
	_ropePulleys.clear();
	_heldButton = kButtonNone;
}

void TimEngine::stopMachine() {
	_mode = kModeBuild;
	_heldButton = kButtonNone;
}

void TimEngine::drawPartsBin() {
	// The original paints the bin column a pale cyan, which the icons are
	// drawn to sit on; several of them are dark and vanish against anything
	// darker.
	const byte backColor = _palette.findBestColor(85, 255, 255);
	const byte inkColor = _palette.findBestColor(0, 0, 0);
	const byte pickedColor = _palette.findBestColor(170, 0, 0);
	const Common::Rect column(kPlayfieldWidth, 0, kScreenWidth, kPlayfieldHeight);

	_screen.fillRect(column, backColor);
	_screen.vLine(kPlayfieldWidth, 0, kPlayfieldHeight - 1, inkColor);

	const Graphics::Font *font = FontMan.getFontByUsage(Graphics::FontManager::kGUIFont);

	// Using the last of something shortens the list, so the scroll may have
	// run off the end of it.
	_binScroll = CLIP(_binScroll, 0, MAX(binTotalHeight() - kPlayfieldHeight + 4, 0));

	int top = kBinHeaderHeight + 2 - _binScroll;

	for (uint i = 0; i < _bin.size(); i++) {
		const int height = binSlotHeight(i);

		if (!height)
			continue;

		if (top + height > kBinHeaderHeight && top < kPlayfieldHeight) {
			const Graphics::Surface *image = _bin[i].image;

			if (image) {
				const int x = kPlayfieldWidth + (kBinWidth - image->w) / 2;

				_renderer->blit(_screen, *image, x, top + 2);
			}

			if ((int)i == _heldSlot) {
				_screen.frameRect(Common::Rect(kPlayfieldWidth + 2, top,
											   kScreenWidth - 2, top + height - 2), pickedColor);
			}

			if (font) {
				const Common::String count = Common::String::format("%d", _bin[i].count);

				font->drawString(&_screen, count, kPlayfieldWidth, top + height - 12,
								 kBinWidth - 4, inkColor, Graphics::kTextAlignRight);
			}
		}

		top += height;
	}

	// Clip anything that scrolled past the score bar.
	if (top > kPlayfieldHeight)
		_screen.fillRect(Common::Rect(kPlayfieldWidth + 1, kPlayfieldHeight,
									  kScreenWidth, kPlayfieldHeight), backColor);
}

void TimEngine::drawNumber(uint value, int digits, int x, int y) {
	for (int i = digits - 1; i >= 0; i--) {
		const uint digit = value % 10;

		value /= 10;

		// Digits nought to five sit in the first window onto the wheel and
		// the rest in the second.
		const uint frame = (digit < 6) ? 0 : 1;
		const int centre = (digit < 6) ? (kDigitZeroCentre + kDigitPitch * digit)
									   : (kDigitSixCentre + kDigitPitch * (digit - 6));
		const Graphics::Surface *strip = _scoreDigits->frame(frame);

		if (!strip)
			continue;

		const int windowX = x + i * kScoreWindowPitch;
		int sourceTop = centre - kScoreWindowH / 2;

		sourceTop = CLIP(sourceTop, 0, strip->h - kScoreWindowH);

		for (int row = 0; row < kScoreWindowH; row++) {
			const int destY = y + row;

			if (destY < 0 || destY >= kScreenHeight)
				continue;

			const byte *src = (const byte *)strip->getBasePtr(0, sourceTop + row);
			byte *dst = (byte *)_screen.getBasePtr(0, destY);

			for (int col = 0; col < kScoreWindowW; col++) {
				const int destX = windowX + col;

				if (destX >= 0 && destX < kScreenWidth && src[col] != _transparentColor)
					dst[destX] = src[col];
			}
		}
	}
}

void TimEngine::drawScoreBar() {
	const byte backColor = _palette.findBestColor(0, 0, 0);

	_screen.fillRect(Common::Rect(0, kPlayfieldHeight, kScreenWidth, kScreenHeight), backColor);

	if (!_scorePanels || !_scoreDigits)
		return;

	// SCORE is not kept yet; the two bonus figures come from the puzzle.
	const uint values[3] = {0, _level ? (uint)_level->bonus1() : 0u, _level ? (uint)_level->bonus2() : 0u};

	for (uint panel = 0; panel < 3; panel++) {
		const int left = kScorePanelX[panel];

		drawNumber(values[panel], kScoreDigitCount[panel],
				   left + kScoreFirstWindowX[panel], kPlayfieldHeight + kScoreWindowY);

		// The panel art frames the wheels, so it goes on top of them.
		if (const Graphics::Surface *art = _scorePanels->frame(panel))
			_renderer->blit(_screen, *art, left, kPlayfieldHeight);
	}
}

void TimEngine::drawStatusText() {
	const Graphics::Font *font = FontMan.getFontByUsage(Graphics::FontManager::kGUIFont);

	if (!font || !_level)
		return;

	const byte textColor = _palette.findBestColor(255, 255, 255);
	const byte backColor = _palette.findBestColor(0, 0, 0);

	_screen.fillRect(Common::Rect(0, 0, kPlayfieldWidth, kStatusHeight), backColor);

	Common::String caption;

	switch (_mode) {
	case kModeSolved:
		caption = Common::String::format("SOLVED!  %s", _level->title().c_str());
		break;

	case kModeRun:
		caption = Common::String::format("Running   %s", _level->title().c_str());
		break;

	default:
		if (_linkPart >= 0) {
			caption = Common::String("Click the pulley to hook the loose end on");
		} else if (_heldSlot >= 0 && _bin[_heldSlot].part.isLink()) {
			caption = (_beltFrom < 0)
					  ? Common::String("Belt: click the first pulley")
					  : Common::String("Belt: click the pulley to join it to");
		} else {
			caption = Common::String::format("%s  (%d/%d)  %s",
											 _levelNames[_levelIndex].c_str(), _levelIndex + 1,
											 (int)_levelNames.size(), _level->title().c_str());
		}
		break;
	}

	font->drawString(&_screen, caption, 2, 1, kPlayfieldWidth - 4, textColor);

	// The goal text sits just under the caption while the player is building.
	if (_mode == kModeBuild && !_level->goal().empty()) {
		_screen.fillRect(Common::Rect(0, kStatusHeight, kPlayfieldWidth, kStatusHeight * 2), backColor);
		font->drawString(&_screen, _level->goal(), 2, kStatusHeight + 1, kPlayfieldWidth - 4, textColor);
	}
}

void TimEngine::drawPendingBelt() {
	if (_mode != kModeBuild)
		return;

	// Either a new belt whose first pulley has been picked, or one already
	// strung up that has been taken off at one end. Both trail from the end
	// that is still hooked on.
	int held = -1;
	uint slot = 0;
	bool rope = false;

	if (_linkPart >= 0 && _linkPart < (int)_parts.size()) {
		const Part &link = _parts[_linkPart];

		held = _linkEnd ? link.linkA : link.linkB;
		slot = _linkEnd ? link.ropeSlotA : link.ropeSlotB;
		rope = !link.drivesLink();
	} else if (_beltFrom >= 0 && _beltFrom < (int)_parts.size()) {
		held = _beltFrom;
		slot = _beltFromSlot;
		rope = (_heldSlot >= 0) && !_bin[_heldSlot].part.drivesLink();
	}

	if (held < 0 || held >= (int)_parts.size())
		return;

	const Part &part = _parts[held];
	const bool inside = (_mouse.x < kPlayfieldWidth && _mouse.y < kPlayfieldHeight);
	const int over = inside ? partTakingLinkAt(_mouse.x, _mouse.y, rope, _linkPart) : -1;

	// Red while it has nowhere to go, green over something it can be hooked
	// to, so the player can see the click will take.
	const byte color = (over >= 0 && over != held)
					   ? _palette.findBestColor(0, 255, 0)
					   : _palette.findBestColor(255, 0, 0);

	int x, y;

	if (rope)
		_renderer->ropeAnchor(part, x, y, slot);
	else
		_renderer->beltAnchor(part, x, y);

	const int radius = MAX(part.beltRadius(), 3);

	_screen.drawEllipse(x - radius - 2, y - radius - 2, x + radius + 2, y + radius + 2, color, false);

	for (uint i = 0; _linkPart < 0 && i < _ropePulleys.size(); i++) {
		const Part &pulley = _parts[_ropePulleys[i]];
		const int nextX = pulley.x + _level->originX() + pulley.width1 / 2;
		const int nextY = pulley.y + _level->originY() + pulley.height1 / 2;

		_screen.drawLine(x, y, nextX, nextY, color);
		x = nextX;
		y = nextY;
	}

	if (inside)
		_screen.drawLine(x, y, _mouse.x, _mouse.y, color);
}

void TimEngine::drawLinkEnd() {
	int end = 0;
	const int link = hoveredLinkEnd(end);

	if (link < 0)
		return;

	int x, y;

	linkEndAnchor(_parts[link], end, x, y);

	const int on = end ? _parts[link].linkB : _parts[link].linkA;
	const int radius = ((on >= 0 && on < (int)_parts.size())
						? MAX(_parts[on].beltRadius(), 4) : 4) + 2;
	const byte marker = _palette.findBestColor(255, 255, 255);

	// A ring round the end to show it can be taken off here.
	_screen.drawEllipse(x - radius, y - radius, x + radius, y + radius, marker, false);
	_screen.drawEllipse(x - radius + 1, y - radius + 1, x + radius - 1, y + radius - 1,
						marker, false);

	// And the trash can, for doing away with the whole belt.
	const Common::Rect box = linkTrashRect(_parts[link], end);
	const Graphics::Surface *art = _pointerArt ? _pointerArt->frame(kFrameTrash) : nullptr;

	if (art) {
		_renderer->blit(_screen, *art, box.left, box.top);
		return;
	}

	_screen.fillRect(box, marker);
	_screen.frameRect(box, _palette.findBestColor(0, 0, 0));
}

void TimEngine::drawControls() {
	if (!_controlPanel)
		return;

	const byte edgeColor = _palette.findBestColor(90, 50, 10);

	_screen.hLine(kPlayfieldWidth + 1, kBinHeaderHeight - 1, kScreenWidth - 1, edgeColor);

	const bool running = (_mode == kModeRun);
	const uint playFrame = (_heldButton == kButtonPlay || running) ? kFramePlayPressed : kFramePlay;
	const uint stopFrame = (_heldButton == kButtonStop || !running) ? kFrameStopPressed : kFrameStop;

	const Common::Rect play = playButtonRect();
	const Common::Rect stop = stopButtonRect();

	if (const Graphics::Surface *art = _controlPanel->frame(playFrame))
		_renderer->blit(_screen, *art, play.left, play.top);

	if (const Graphics::Surface *art = _controlPanel->frame(stopFrame))
		_renderer->blit(_screen, *art, stop.left, stop.top);
}

/**
 * Fill a rectangle with a checkerboard of two colours.
 *
 * The game only has sixteen colours to work with and fakes the shades in
 * between by dithering, which is what gives its panels their texture.
 */
void TimEngine::fillDithered(const Common::Rect &box, byte first, byte second) {
	for (int y = box.top; y < box.bottom; y++) {
		if (y < 0 || y >= _screen.h)
			continue;

		byte *line = (byte *)_screen.getBasePtr(0, y);

		for (int x = box.left; x < box.right; x++) {
			if (x >= 0 && x < _screen.w)
				line[x] = ((x ^ y) & 1) ? first : second;
		}
	}
}

void TimEngine::drawDialogFrame(const Common::Rect &box) {
	// A brass frame around a cream panel, in the colours the game has.
	const byte ink = _palette.findBestColor(0, 0, 0);
	const byte wood = _palette.findBestColor(146, 93, 60);
	const byte brass = _palette.findBestColor(243, 178, 0);
	const byte shine = _palette.findBestColor(243, 243, 0);
	const byte paper = _palette.findBestColor(255, 255, 255);

	_screen.fillRect(box, brass);
	_screen.frameRect(box, ink);

	Common::Rect inner = box;

	inner.grow(-2);
	_screen.frameRect(inner, shine);

	inner.grow(-1);
	_screen.frameRect(inner, wood);

	Common::Rect panel = box;

	panel.grow(-10);
	panel.top += 20;

	fillDithered(panel, paper, shine);
	_screen.frameRect(panel, ink);
}

void TimEngine::drawDialogButton(const Common::Rect &box, const Common::String &label, bool hot) {
	const byte ink = _palette.findBestColor(0, 0, 0);
	const byte face = hot ? _palette.findBestColor(243, 243, 0)
						  : _palette.findBestColor(243, 178, 0);

	_screen.drawRoundRect(box, 6, face, true);
	_screen.drawRoundRect(box, 6, ink, false);

	const Graphics::Font *font = FontMan.getFontByUsage(Graphics::FontManager::kGUIFont);

	if (font) {
		font->drawString(&_screen, label, box.left, box.top + (box.height() - font->getFontHeight()) / 2,
						 box.width(), ink, Graphics::kTextAlignCenter);
	}
}

void TimEngine::drawSolvedDialog() {
	if (_mode != kModeSolved)
		return;

	const Common::Rect box = dialogRect();

	drawDialogFrame(box);

	const Graphics::Font *font = FontMan.getFontByUsage(Graphics::FontManager::kGUIFont);

	if (!font)
		return;

	const byte titleInk = _palette.findBestColor(0, 0, 0);
	const byte ink = _palette.findBestColor(0, 0, 0);

	font->drawString(&_screen, "REPLAY SOLUTION", box.left, box.top + 5, box.width(),
					 titleInk, Graphics::kTextAlignCenter);

	Common::Array<Common::String> lines;
	const int textWidth = box.width() - 32;

	font->wordWrapText("Do you want to advance to the next puzzle or replay your solution "
					   "to this puzzle?", textWidth, lines);

	int y = box.top + 32;

	for (uint i = 0; i < lines.size(); i++) {
		font->drawString(&_screen, lines[i], box.left + 16, y, textWidth, ink);
		y += font->getFontHeight() + 2;
	}

	drawDialogButton(replayButtonRect(), "REPLAY", _heldButton == kButtonReplay);
	drawDialogButton(advanceButtonRect(), "ADVANCE", _heldButton == kButtonAdvance);
}

void TimEngine::drawHeldPart() {
	if (_heldSlot < 0 || _mouse.x >= kPlayfieldWidth || _mouse.y >= kPlayfieldHeight)
		return;

	// A belt is strung between two parts rather than dropped somewhere, so
	// what follows the pointer is the little picture off the drawer, to say
	// that a belt is what is in hand.
	if (_bin[_heldSlot].part.isLink()) {
		const Graphics::Surface *icon = _bin[_heldSlot].image;

		if (icon)
			_renderer->blit(_screen, *icon, _mouse.x + kHeldLinkOffset,
							_mouse.y + kHeldLinkOffset);

		return;
	}

	// Show the part itself rather than the little picture off the bin, and
	// draw it the way it will be drawn once it is down, so that one made of
	// more than one piece of artwork, a pair of scissors say, is whole under
	// the pointer too.
	Part probe = _bin[_heldSlot].part;

	int x, y;

	heldPartPosition(probe, x, y);

	if (!_renderer->spriteForPart(probe) && _bin[_heldSlot].image) {
		_renderer->blit(_screen, *_bin[_heldSlot].image,
						x + _level->originX(), y + _level->originY(),
						probe.flipHoriz(), probe.flipVert());
		return;
	}

	probe.x = (int16)x;
	probe.y = (int16)y;

	_renderer->drawPart(_screen, probe);
}

void TimEngine::drawPlacementHint() {
	if (_mode != kModeBuild)
		return;

	// Round whatever is being carried, whether it came out of the bin or off
	// the board: green where it will go, red where it will not.
	const Part *part = nullptr;
	int x = 0, y = 0;

	if (_drag == kDragMove && _dragPart >= 0 && _dragPart < (int)_parts.size()) {
		part = &_parts[_dragPart];
		x = part->x;
		y = part->y;
	} else if (_heldSlot >= 0 && _heldSlot < (int)_bin.size()
			   && !_bin[_heldSlot].part.isLink()
			   && _mouse.x < kPlayfieldWidth && _mouse.y < kPlayfieldHeight) {
		part = &_bin[_heldSlot].part;
		heldPartPosition(*part, x, y);
	}

	if (!part)
		return;

	const bool fits = placementFits(*part, x, y);
	const byte color = fits ? _palette.findBestColor(0, 255, 0)
							: _palette.findBestColor(255, 0, 0);

	const int left = x + _level->originX() - 2;
	const int top = y + _level->originY() - 2;
	const Common::Rect box(left, top, left + MAX<int>(part->width1, 8) + 4,
						   top + MAX<int>(part->height1, 8) + 4);

	_screen.frameRect(box, color);
}

void TimEngine::drawLight() {
	// Light is drawn the way the game draws it, as a wedge closing in from
	// the glass, which stands upright, to the fuse it falls on.
	const byte color = _palette.findBestColor(243, 243, 0);
	const Common::Array<Beam> &beams = _simulation.beams();

	for (uint i = 0; i < beams.size(); i++) {
		const Beam &beam = beams[i];
		const int length = ABS(beam.glassX - beam.x);
		const int way = beam.glassX < beam.x ? -1 : 1;

		for (int step = 0; step <= length; step++) {
			const float along = length ? (float)step / length : 1.0f;
			const int top = (int)floor(beam.y + (beam.glassTop - beam.y) * along + .5f);
			const int bottom = (int)floor(beam.y + (beam.glassBottom - beam.y) * along + .5f);

			_playfield.vLine(beam.x + way * step, top, bottom, color);
		}
	}
}

void TimEngine::drawPlayfield() {
	_playfield.fillRect(Common::Rect(kPlayfieldWidth, kPlayfieldHeight), _backgroundColor);

	if (!_level)
		return;

	// While the machine runs, draw the board the simulation is working on,
	// which is the one whose teeter-totters have tipped.
	const bool building = _mode == kModeBuild;
	const Common::Array<Part> &parts = building ? _parts : _simulation.parts();
	const Graphics::Surface *const knot = _boardArt ? _boardArt->frame(kFrameKnot) : nullptr;

	_renderer->drawParts(_playfield, parts, kBackLayer, kLightLayer);

	if (!building)
		drawLight();

	_renderer->drawParts(_playfield, parts, kLightLayer - 1, kLinkLayer);

	if (building) {
		_renderer->drawLinks(_playfield, parts, knot, _linkPart);
	} else {
		Common::Array<RopeRun> ropes;

		_simulation.ropeRuns(ropes);
		_renderer->drawLinks(_playfield, parts, knot, -1, &ropes);
	}

	_renderer->drawParts(_playfield, parts, kLinkLayer - 1, 0);
}

void TimEngine::redraw() {
	drawPlayfield();

	_screen.copyRectToSurface(_playfield, 0, 0,
							  Common::Rect(kPlayfieldWidth, kPlayfieldHeight));

	// The held part follows the pointer over the playfield, so it is drawn
	// on the screen rather than into the playfield the simulation reads.
	drawHeldPart();
	drawPlacementHint();
	drawPendingBelt();
	drawLinkEnd();
	drawPartTools();

	drawPartsBin();
	drawControls();
	drawScoreBar();
	drawStatusText();
	drawSolvedDialog();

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
		updateDrag();
		refreshPointer();
		break;

	case Common::EVENT_LBUTTONDOWN:
		_mouse = event.mouse;
		_heldButton = buttonAt(_mouse.x, _mouse.y);

		if (_heldButton != kButtonNone)
			break;

		// A click on the board while the machine runs stops it, the way the
		// game does it.
		if (_mode == kModeRun) {
			if (_mouse.x < kPlayfieldWidth && _mouse.y < kPlayfieldHeight)
				stopMachine();
			break;
		}

		// The dialog swallows anything else while it is up.
		if (_mode != kModeBuild)
			break;

		// Putting down whatever is being carried or stretched. One being
		// carried stays in hand until it has somewhere it will go.
		if (_drag != kDragNothing) {
			if (_drag == kDragMove && _dragPart >= 0 && _dragPart < (int)_parts.size()
				&& !placementFits(_parts[_dragPart], _parts[_dragPart].x, _parts[_dragPart].y))
				break;

			_drag = kDragNothing;
			_dragPart = -1;
			dropLongBelts();
			refreshPointer();
			break;
		}

		// Hooking the loose end of a belt back on to something.
		if (_linkPart >= 0) {
			if (_linkPart < (int)_parts.size()) {
				Part &link = _parts[_linkPart];
				const int held = _linkEnd ? link.linkA : link.linkB;
				const int hit = partTakingLinkAt(_mouse.x, _mouse.y, !link.drivesLink(),
												 _linkPart);

				if (hit < 0 || hit == held)
					break;

				Common::Array<uint> path;

				if (!link.drivesLink()) {
					followRope(_parts, link, path);
					untieRope(_parts, link);

					// Only what is between the two ends.
					if (!path.empty()) {
						path.pop_back();
						path.remove_at(0);
					}
				}

				if (_linkEnd) {
					link.linkB = (int16)hit;
					link.ropeSlotB = ropeSlotAt(hit, _mouse.x, _mouse.y);
				} else {
					link.linkA = (int16)hit;
					link.ropeSlotA = ropeSlotAt(hit, _mouse.x, _mouse.y);
				}

				if (!link.drivesLink())
					tieRope(_parts, link, path);
			}

			_linkPart = -1;
			refreshPointer();
			break;
		}

		// An end of a belt or rope under the pointer can be taken off what it
		// is hooked to, or thrown away along with the rest of the belt.
		if (_heldSlot < 0) {
			int end = 0;
			const int link = hoveredLinkEnd(end);

			if (link >= 0) {
				if (linkTrashRect(_parts[link], end).contains(_mouse.x, _mouse.y)) {
					returnPartToBin(link);
				} else {
					_linkPart = link;
					_linkEnd = end;
				}

				refreshPointer();
				break;
			}
		}

		// A tool hovering over a placed part takes the click. The two that
		// stretch it start following the pointer rather than acting at once.
		{
			const int hovered = hoveredPart();
			const PartTool tool = toolAt(hovered, _mouse.x, _mouse.y);

			if (tool == kToolSizeLeft || tool == kToolSizeRight) {
				beginDrag(hovered, tool);
				refreshPointer();
				break;
			}

			if (tool != kToolNone) {
				applyTool(hovered, tool);
				break;
			}

			// Otherwise take hold of the part and carry it.
			if (hovered >= 0 && _heldSlot < 0
				&& placedPartAt(_mouse.x, _mouse.y) == hovered) {
				beginDrag(hovered, kToolNone);
				refreshPointer();
				break;
			}
		}

		if (_mouse.x >= kPlayfieldWidth) {
			if (_mouse.y < kPlayfieldHeight) {
				const int slot = slotAtBinPosition(_mouse.y);

				_heldSlot = (slot >= 0 && _bin[slot].count) ? slot : -1;
				_beltFrom = -1;
				_ropePulleys.clear();
			}
		} else if (_mouse.y < kPlayfieldHeight && _heldSlot >= 0) {
			if (!_bin[_heldSlot].part.isLink()) {
				placeHeldPart(_mouse.x, _mouse.y);
				break;
			}

			// Stringing a belt takes two clicks, one on each pulley, and a rope
			// one more for every pulley that it is to go over.
			const int hit = partTakingLinkAt(_mouse.x, _mouse.y, !_bin[_heldSlot].part.drivesLink(), -1);

			if (hit < 0)
				break;

			if (_beltFrom < 0) {
				_beltFrom = hit;
				_beltFromSlot = ropeSlotAt(hit, _mouse.x, _mouse.y);
			} else if (_parts[hit].isPulley() && !_bin[_heldSlot].part.drivesLink()) {
				_ropePulleys.push_back(hit);
			} else if (hit != _beltFrom) {
				attachBelt(_beltFrom, hit);
				_beltFrom = -1;
			}
		}
		break;

	case Common::EVENT_LBUTTONUP:
		_mouse = event.mouse;

		// A button only fires if the pointer is still on it.
		if (_heldButton != kButtonNone && buttonAt(_mouse.x, _mouse.y) == _heldButton)
			pressButton(_heldButton);

		_heldButton = kButtonNone;
		break;

	case Common::EVENT_WHEELUP:
		_binScroll = MAX(_binScroll - 16, 0);
		break;

	case Common::EVENT_WHEELDOWN:
		_binScroll = CLIP(_binScroll + 16, 0,
						  MAX(binTotalHeight() - kPlayfieldHeight + 4, 0));
		break;

	case Common::EVENT_RBUTTONDOWN:
		_mouse = event.mouse;

		if (_mode != kModeBuild)
			break;

		if (_beltFrom >= 0 || _heldSlot >= 0 || _linkPart >= 0 || _drag != kDragNothing) {
			dropHeldPart();
		} else if (_mouse.x < kPlayfieldWidth && _mouse.y < kPlayfieldHeight) {
			const int index = placedPartAt(_mouse.x, _mouse.y);

			if (index >= 0)
				returnPartToBin(index);
		}
		break;

	case Common::EVENT_KEYDOWN:
		switch (event.kbd.keycode) {
		case Common::KEYCODE_ESCAPE:
			// Escape puts down whatever is being held rather than leaving the
			// game. ScummVM's own quit and menu keys still do that.
			dropHeldPart();
			break;

		case Common::KEYCODE_SPACE:
			if (_mode == kModeSolved)
				break;

			pressButton((_mode == kModeBuild) ? kButtonPlay : kButtonStop);
			break;

		case Common::KEYCODE_RETURN:
		case Common::KEYCODE_KP_ENTER:
			if (_mode == kModeSolved)
				pressButton(kButtonAdvance);
			break;

		case Common::KEYCODE_f:
			if (_mode == kModeBuild)
				flipPart();
			break;

		case Common::KEYCODE_s:
			// Lay out the puzzle's own answer, to see the machine run the
			// way it was built to.
			if (_mode == kModeBuild)
				debug("Put down %d of the puzzle's own pieces", layOutShippedAnswer());
			break;

		case Common::KEYCODE_r:
			if (_mode == kModeSolved)
				pressButton(kButtonReplay);
			else if (_mode == kModeBuild)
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

	// Neither the sound bank nor a MIDI device is needed to play, so
	// missing either one is not fatal.
	_sounds.open(*_archive, "TIM.SX");
	_sound.open();

	findLevels();

	if (_levelNames.empty())
		return Common::Error(Common::kNoGameDataFoundError, "The archive holds no puzzles");

	_screen.create(kScreenWidth, kScreenHeight, Graphics::PixelFormat::createFormatCLUT8());
	_playfield.create(kPlayfieldWidth, kPlayfieldHeight, Graphics::PixelFormat::createFormatCLUT8());
	_renderer = new Renderer(*_archive, _transparentColor);

	if (!loadInterfaceArt())
		return Common::Error(Common::kReadingFailed, "Could not read the interface artwork");

	// The game keeps its pointer with the rest of its artwork.
	const Graphics::Surface *pointer = _pointerArt ? _pointerArt->frame(kFramePointer) : nullptr;

	if (pointer)
		CursorMan.replaceCursor(*pointer, 0, 0, _transparentColor);
	else
		CursorMan.replaceCursor(kArrowCursor, 11, 16, 0, 0, 0);

	CursorMan.showMouse(true);
	_pointer = kFramePointer;

	showLevel(0);

	while (!shouldQuit() && !_quit) {
		Common::Event event;

		while (g_system->getEventManager()->pollEvent(event))
			handleEvent(event);

		if (_mode == kModeRun) {
			_simulation.tick();

			// Only a couple a frame, so a noisy machine does not drown itself.
			const Common::Array<uint16> &wanted = _simulation.pendingSounds();

			for (uint i = 0; i < wanted.size() && i < 2; i++)
				playSound(wanted[i]);

			_simulation.clearPendingSounds();

			if (_simulation.won())
				_mode = kModeSolved;
		}

		refreshPointer();
		redraw();

		g_system->updateScreen();
		g_system->delayMillis(16);
	}

	return Common::kNoError;
}

} // End of namespace Tim
