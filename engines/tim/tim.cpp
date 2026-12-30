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
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/events.h"
#include "common/stream.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "engines/util.h"

#include "graphics/cursorman.h"
#include "graphics/paletteman.h"

#include "audio/audiostream.h"
#include "audio/decoders/raw.h"

#include "tim/console.h"
#include "tim/font.h"
#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/panels.h"
#include "tim/resource.h"
#include "tim/shapes.h"
#include "tim/tim.h"

namespace Tim {

/** The teal the original game paints its playfield with. */
static const byte kBackgroundR = 0x00;
static const byte kBackgroundG = 0xa0;
static const byte kBackgroundB = 0xa0;

/**
 * Frames of MOUSE.BMP. It holds the pointer itself and, after the pointers
 * the game uses over its menus, the little tools that hover over a part.
 */
static const uint kFramePointer = 0;
static const uint kFrameRun = 26;
static const uint kFrameHand = 2;        ///< carrying a part about
static const uint kFrameStretchWide = 6; ///< stretching one sideways
static const uint kFrameStretchTall = 7; ///< stretching one up and down
static const uint kFrameTrash = 27;
static const uint kFrameStretch = 28;
static const uint kFrameStretchDown = 29;
static const uint kFrameTurnAbout = 30;
static const uint kFrameTurnOver = 31;

/** In NEWMOUSE.BMP, where these are, besides the ones for the new controls. */
static const uint kFrameLockPointer = 8;
static const uint kFrameLockShut = 33;
static const uint kFrameLockOpen = 34;
static const uint kFramePaused = 35;
static const uint kFrameGoal = 36;
static const uint kFrameAdjust = 37;
static const uint kFrameMore = 38;
static const uint kFrameClear = 39;

/** The later release has one more frame ahead of this one, and more after the last. */
static const uint kFirstMovedFrame = 8;
static const uint kFirstNewFrame = 33;

/** In GP_BORD.BMP, among the pieces of the frame round the board. */
static const uint kFrameKnot = 36;

/** How much room a tool takes when the artwork is missing. */
static const int kToolSize = 11;

/** How far from one of those a finger may be, and how much it may shake. */
static const int kTouchSlack = 10;
static const int kTapReach = 8;

/** Walls are built from tiles of this size, and only get so long. */
static const int kWallTileSize = 16;
static const int kLongestWall = 240;

/**
 * What things are built from is kept to the grid that the walls of every
 * puzzle are on. The rest goes anywhere.
 */
static const int kPlacementGrid = 16;

/** How much of a part that goes anywhere has to show at the edges. */
static const int kLeastShown = 12;
static const int kFurthestAcross = 565;
static const int kFurthestDown = 357;

TimEngine::TimEngine(OSystem *syst, const TimGameDescription *gameDesc) :
		Engine(syst), _gameDescription(gameDesc), _archive(nullptr), _evenMore(false), _renderer(nullptr),
		_level(nullptr), _playingMusic(0), _icons(nullptr), _scorePanels(nullptr), _scoreDigits(nullptr),
		_controlPanel(nullptr), _pointerArt(nullptr), _boardArt(nullptr), _menuArt(nullptr),
		_font(nullptr), _panels(nullptr), _transparentColor(0), _backgroundColor(0),
		_levelIndex(0), _unlocked(0), _view(kViewBoard), _freeform(false), _ownBin(false), _typingGoal(false),
		_touch(false), _keyboard(false), _taken(false), _toolsShown(-1), _toolsUp(-1),
		_adjustTop(0), _replaying(false),
		_score(0), _heldSteps(0), _frame(0), _nextTick(0), _listTop(0), _listPick(0), _saving(false),
		_scene(kSceneMaker), _sceneStep(0), _creditsMusic(0), _sceneLevel(nullptr), _makerArt(nullptr), _corners(nullptr),
		_placedFirst(0), _heldSlot(-1), _binTop(0), _beltFrom(-1), _beltFromSlot(0),
		_dragFromX(0), _dragFromY(0), _linkPart(-1), _linkEnd(0),
		_drag(kDragNothing), _dragBy(kToolNone), _dragPart(-1), _dragOffsetX(0), _dragOffsetY(0),
		_pointer(kFramePointer), _mode(kModeBuild), _heldButton(kButtonNone), _quit(false) {
}

TimEngine::~TimEngine() {
	_screen.free();
	_playfield.free();
	_makerPicture.free();

	delete _panels;
	delete _font;
	delete _makerArt;
	delete _corners;
	delete _sceneLevel;
	delete _menuArt;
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

	// The Even More Incredible Machine is the one with this many puzzles.
	_evenMore = _archive->hasFile("L160.LEV");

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
	// The later release keeps the first one's artwork next to its own.
	const char *const names[] = {"ICONS.BMP", "SCORE1.BMP", "SCORE2.BMP",
								 _evenMore ? "NEWCP.BMP" : "CP.BMP", _evenMore ? "NEWMOUSE.BMP" : "MOUSE.BMP",
								 _evenMore ? "NEWGPBOR.BMP" : "GP_BORD.BMP",
								 _evenMore ? "GP_GO.BMP" : "GP_MENU.BMP"};
	Bitmap **targets[] = {&_icons, &_scorePanels, &_scoreDigits, &_controlPanel, &_pointerArt,
						  &_boardArt, &_menuArt};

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

bool TimEngine::loadFont() {
	Common::SeekableReadStream *const stream = _archive->createReadStreamForMember("MEMOFNT8.FNT");

	if (!stream)
		return false;

	_font = new GameFont();

	const bool ok = _font->load(*stream);

	delete stream;

	return ok;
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
		// One of them has a second version that no release ever shows.
		if (name.hasSuffixIgnoreCase(".LEV") && !name.equalsIgnoreCase("NL17.LEV"))
			_levelNames.push_back(name);
	}

	Common::sort(_levelNames.begin(), _levelNames.end(), PuzzleOrder());

	debugC(1, kDebugLevel, "Found %d puzzles in the archive", (int)_levelNames.size());

	for (uint i = 0; i < _levelNames.size(); i++) {
		Common::SeekableReadStream *const stream =
			_archive->createReadStreamForMember(Common::Path(_levelNames[i]));
		Level level;

		if (stream)
			level.load(*stream);

		_titles.push_back(Common::String::format("PUZZLE %u: %s", puzzleNumber(_levelNames[i]), level.title().c_str()));
		delete stream;
	}
}

void TimEngine::loadPasswords() {
	Common::SeekableReadStream *const stream = _archive->createReadStreamForMember("PASSWORD.TXT");

	// One to a line, in the order of the puzzles that give them.
	while (stream && !stream->eos()) {
		Common::String line = stream->readLine();

		line.trim();

		if (!line.empty())
			_passwords.push_back(line);
	}

	delete stream;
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

void TimEngine::startMusic(uint16 track) {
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

void TimEngine::playLevelMusic() {
	if (_level)
		startMusic(_level->music());
}

void TimEngine::playMachineSounds() {
	// Only a couple a frame, so a noisy machine does not drown itself.
	const Common::Array<uint16> &wanted = _simulation.pendingSounds();

	for (uint i = 0; i < wanted.size() && i < 2; i++)
		playSound(wanted[i]);

	_simulation.clearPendingSounds();
}

void TimEngine::syncSoundSettings() {
	Engine::syncSoundSettings();
	_sound.syncVolume();
}

/** Whether two parts go under the same picture in the bin. */
static bool sameKind(const Part &a, const Part &b) {
	// A wall that stands is another thing from one that lies.
	if (a.isWall() && (a.width1 < a.height1) != (b.width1 < b.height1))
		return false;

	return a.type == b.type && a.appearance == b.appearance;
}

uint TimEngine::slotFor(const Part &part) {
	for (uint i = 0; i < _bin.size(); i++) {
		if (sameKind(_bin[i].part, part))
			return i;
	}

	BinSlot slot;

	slot.part = part;
	slot.part.unjoin();
	slot.part.flags3 &= ~kPartLocked;
	slot.part.placement = kPlacementBin;
	slot.part.binSlot = _bin.size();

	// The bin shows the game's own icon for a part rather than the part
	// itself, which is also the only artwork belts and ropes have.
	slot.image = _icons->frame(part.type);

	_bin.push_back(slot);

	return _bin.size() - 1;
}

void TimEngine::layOutLevel() {
	_parts.clear();
	_bin.clear();
	_heldSlot = -1;
	_binTop = 0;
	_drag = kDragNothing;
	_dragPart = -1;
	_beltFrom = -1;
	_ropePulleys.clear();
	_linkPart = -1;
	_heldButton = kButtonNone;
	_mode = kModeBuild;
	_replaying = false;

	Common::Array<Part> parts = _level->parts();

	_ownBin = false;

	// There is one of everything there is, and nothing on the board.
	if (_freeform)
		parts = _kinds;

	for (uint i = 0; i < parts.size(); i++) {
		const Part &part = parts[i];

		if (part.placement != kPlacementBin) {
			_parts.push_back(part);
			continue;
		}

		// Bin entries repeat once per copy the player is given.
		_bin[slotFor(part)].count++;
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

	_freeform = false;
	setView(kViewBoard);
	layOutLevel();

	// The wheel of the first is a little short of its place to begin with.
	_bonus[0].points = _level->bonus1();
	_bonus[0].turn = -4;
	_bonus[1].points = _level->bonus2();
	_bonus[1].turn = 0;

	playLevelMusic();

	debugC(1, kDebugLevel, "Loaded %s: \"%s\", %d part(s) on the board, %d bin slot(s)",
		   _levelNames[_levelIndex].c_str(), _level->title().c_str(),
		   (int)_parts.size(), (int)_bin.size());

	redraw();

	return true;
}

void TimEngine::enterFreeform() {
	_freeform = true;
	_score = 0;
	_bonus[0] = _bonus[1] = Bonus();

	_level->startFreeform(_kinds, _evenMore);
	_renderer->setOrigin(_level->originX(), _level->originY());
	layOutLevel();
	playLevelMusic();
	openPanel();
}

int TimEngine::placedPartAt(int x, int y) const {
	int locked = -1;

	// Later parts are drawn on top, so search backwards.
	for (uint i = _parts.size(); i > _placedFirst; i--) {
		const Part &part = _parts[i - 1];
		const Common::Rect box(part.x + _level->originX(), part.y + _level->originY(),
							   part.x + _level->originX() + MAX<int>(part.width1, 8),
							   part.y + _level->originY() + MAX<int>(part.height1, 8));

		if (!box.contains(x, y))
			continue;

		// Something that is locked only counts where there is nothing else.
		if (!(part.flags3 & kPartLocked))
			return (int)(i - 1);

		if (locked < 0)
			locked = i - 1;
	}

	return locked;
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
	const Graphics::Surface *art = pointerArt(kFrameTrash);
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

Common::Rect TimEngine::linkLockRect(const Part &link, int end) const {
	if (!canLock())
		return Common::Rect();

	// Next to the trash can.
	const Common::Rect trash = linkTrashRect(link, end);

	return Common::Rect(trash.right + 1, trash.top, trash.right + 1 + kToolSize, trash.bottom);
}

bool TimEngine::linkToolHit(Common::Rect box, int x, int y) const {
	if (box.isEmpty())
		return false;

	// They are above the end itself, so that is where there is room for a finger.
	if (_touch) {
		box.top -= kTouchSlack;
		box.left -= kTouchSlack / 2;
		box.right += kTouchSlack / 2;
	}

	return box.contains(x, y);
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
				&& !linkToolHit(linkTrashRect(link, e), x, y) && !linkToolHit(linkLockRect(link, e), x, y))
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

	if (index >= 0 && _parts[index].mayFlipHoriz() && !(_parts[index].flags3 & kPartLocked))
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
		for (int t = kToolDelete; t <= kToolSizeDown; t++) {
			Common::Rect box = toolRect(_parts[i - 1], (PartTool)t);

			if (box.isEmpty())
				continue;

			if (_touch && (int)(i - 1) == _toolsUp)
				box.grow(kTouchSlack);

			if (box.contains(_mouse.x, _mouse.y))
				return (int)(i - 1);
		}
	}

	return -1;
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
	case kToolSizeUp:
	case kToolSizeDown:
		return kFrameStretchDown;
	case kToolLock:
		return kFrameLockOpen;
	default:
		return kFrameStretch;
	}
}

Common::Rect TimEngine::toolRect(const Part &part, PartTool tool) const {
	const int left = part.x + _level->originX();
	const int top = part.y + _level->originY();
	const int width = MAX<int>(part.width1, 8);
	const int height = MAX<int>(part.height1, 8);
	int x, y;

	if ((part.flags3 & kPartLocked) && tool != kToolLock)
		return Common::Rect();

	// All round the part, one at each corner and one in the middle of each side.
	switch (tool) {
	case kToolLock:
		if (!canLock())
			return Common::Rect();

		x = left + width;
		y = top - kToolSize;
		break;

	case kToolDelete:
		x = left - kToolSize - 1;
		y = top - kToolSize;
		break;

	case kToolFlipHoriz:
		if (!part.mayFlipHoriz())
			return Common::Rect();

		x = left - kToolSize - 1;
		y = top + height + 1;
		break;

	case kToolFlipVert:
		if (!part.mayFlipVert())
			return Common::Rect();

		x = left + width;
		y = top + height + 1;
		break;

	case kToolSizeLeft:
	case kToolSizeRight:
		if (!(part.flags2 & kPartWider))
			return Common::Rect();

		x = tool == kToolSizeLeft ? left - kToolSize - 1 : left + width;
		y = top + height / 2 - 5;
		break;

	case kToolSizeUp:
	case kToolSizeDown:
		if (!(part.flags2 & kPartTaller))
			return Common::Rect();

		x = left + width / 2 - 6;
		y = tool == kToolSizeUp ? top - kToolSize : top + height + 1;
		break;

	default:
		return Common::Rect();
	}

	return Common::Rect(x, y, x + kToolSize, y + kToolSize);
}

PartTool TimEngine::toolNear(int index, int x, int y) const {
	const PartTool exact = toolAt(index, x, y);

	if (exact != kToolNone || index < 0 || index >= (int)_parts.size() || placedPartAt(x, y) == index)
		return exact;

	PartTool nearest = kToolNone;
	int distance = 0;

	for (int t = kToolDelete; t <= kToolSizeDown; t++) {
		Common::Rect box = toolRect(_parts[index], (PartTool)t);

		if (box.isEmpty())
			continue;

		const int dx = x - (box.left + box.right) / 2;
		const int dy = y - (box.top + box.bottom) / 2;

		box.grow(kTouchSlack);

		if (box.contains(x, y) && (nearest == kToolNone || dx * dx + dy * dy < distance)) {
			nearest = (PartTool)t;
			distance = dx * dx + dy * dy;
		}
	}

	return nearest;
}

PartTool TimEngine::toolAt(int index, int x, int y) const {
	if (index < 0 || index >= (int)_parts.size())
		return kToolNone;

	for (int t = kToolDelete; t <= kToolSizeDown; t++) {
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

	case kToolLock:
		part.flags3 ^= kPartLocked;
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

	if (tool >= kToolSizeLeft) {
		_drag = kDragSize;
		_dragBy = tool;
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

void TimEngine::setLength(Part &part, int wanted, PartTool by) {
	const bool upright = by == kToolSizeUp || by == kToolSizeDown;
	const bool fromStart = by == kToolSizeLeft || by == kToolSizeUp;

	if (part.isWall()) {
		// Stretching one the other way stands it up, or lays it down.
		const int now = CLIP(wanted & ~(kWallTileSize - 1), part.type == kPartBrickWall ? 16 : 32, kLongestWall);

		if (fromStart && upright)
			part.y = (int16)(part.y - (now - part.height1));
		else if (fromStart)
			part.x = (int16)(part.x - (now - part.width1));

		part.width1 = part.width2 = (int16)(upright ? kWallTileSize : now);
		part.height1 = part.height2 = (int16)(upright ? now : kWallTileSize);
		return;
	}

	// Otherwise the artwork holds the lengths it comes in, so take whichever
	// is nearest what is being asked for.
	const Bitmap *bitmap = _renderer->bitmapForPart(part.type);

	if (!bitmap || !bitmap->frameCount())
		return;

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

	// Some of the pictures are a little wider than what they are of.
	const int now = bitmap->frame(best)->w & ~(kWallTileSize - 1);

	if (fromStart)
		part.x = (int16)(part.x - (now - part.width2));

	part.appearance = (uint16)best;
	part.width1 = part.width2 = (int16)now;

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

	// Stretching follows the pointer over the grid, with the far end staying
	// put, as far as there is room for it.
	const bool upright = _dragBy == kToolSizeUp || _dragBy == kToolSizeDown;
	const bool fromStart = _dragBy == kToolSizeLeft || _dragBy == kToolSizeUp;
	const int near = upright ? part.y + _level->originY() : part.x + _level->originX();
	const int far = near + (upright ? part.height2 : part.width2);
	const int at = CLIP<int>(upright ? _mouse.y : _mouse.x, 0, (upright ? kPlayfieldHeight : kPlayfieldWidth) - 1)
		& ~(kWallTileSize - 1);
	const Part before = part;
	bool fits = false;

	for (int wanted = fromStart ? far - at : at + kWallTileSize - near; !fits; wanted -= kWallTileSize) {
		part = before;
		setLength(part, wanted, _dragBy);
		fits = placementFits(part, part.x, part.y);

		if (wanted <= kWallTileSize)
			break;
	}

	if (!fits)
		part = before;

	settlePart(_dragPart);
}

/** The pointer for something being stretched, one way or the other. */
static uint stretchFrame(PartTool tool) {
	return tool == kToolSizeUp || tool == kToolSizeDown ? kFrameStretchTall : kFrameStretchWide;
}

uint TimEngine::pointerFrame() const {
	// Over a control, the pointer says what it is for.
	if (_dialog.kind == kDialogNone && _mode == kModePaused)
		return kFramePaused;

	if (_dialog.kind == kDialogNone && (_view == kViewPanel || _view == kViewBoard || _view == kViewAdjust)) {
		switch (buttonAt(_mouse.x, _mouse.y)) {
		case kButtonRun:
			return kFrameRun;
		case kButtonPlay:
			return 16;
		case kButtonVolumeUp:
		case kButtonVolumeDown:
			return 17;
		case kButtonRestart:
			return 18;
		case kButtonSelect:
			return 19;
		case kButtonFreeform:
			return 20;
		case kButtonQuit:
			return 21;
		case kButtonSave:
			return 22;
		case kButtonLoad:
			return 23;
		case kButtonGravity:
			return 24;
		case kButtonAir:
			return 25;
		case kButtonGoal:
			return kFrameGoal;
		case kButtonAdjust:
			return kFrameAdjust;
		case kButtonMore:
			return kFrameMore;
		case kButtonClear:
			return kFrameClear;
		default:
			break;
		}
	}

	if (_view != kViewBoard || _dialog.kind != kDialogNone || _mode != kModeBuild)
		return kFramePointer;

	if (_drag == kDragMove)
		return kFrameHand;

	if (_drag != kDragNothing)
		return stretchFrame(_dragBy);

	if (_heldSlot >= 0)
		return kFramePointer;

	const int index = hoveredPart();

	if (index < 0)
		return kFramePointer;

	const PartTool tool = toolAt(index, _mouse.x, _mouse.y);

	if (tool >= kToolSizeLeft)
		return stretchFrame(tool);

	// Over the part itself, so it can be picked up and carried.
	if (tool == kToolLock)
		return kFrameLockPointer;

	if (tool == kToolNone && placedPartAt(_mouse.x, _mouse.y) == index && !(_parts[index].flags3 & kPartLocked))
		return kFrameHand;

	return kFramePointer;
}

const Graphics::Surface *TimEngine::pointerArt(uint frame) const {
	if (!_pointerArt)
		return nullptr;

	// The later release has one more among them, after the first few.
	return _pointerArt->frame(_evenMore && frame >= kFirstMovedFrame && frame < kFirstNewFrame
							  && frame != kFrameLockPointer ? frame + 1 : frame);
}

void TimEngine::refreshPointer() {
	const uint wanted = pointerFrame();

	if (wanted == _pointer || !_pointerArt)
		return;

	const Graphics::Surface *art = pointerArt(wanted);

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
	// A dashed box round what is being worked on, the way the game marks it.
	const int left = part.x + _level->originX();
	const int top = part.y + _level->originY();
	const int right = left + MAX<int>(part.width1, 8) - 1;
	const int bottom = top + MAX<int>(part.height1, 8) - 1;
	const Common::Rect screen(_screen.w, _screen.h);

	const auto dash = [&](int x, int y, byte color) {
		if (screen.contains(x, y))
			*(byte *)_screen.getBasePtr(x, y) = color;
	};

	for (int y = top; y <= bottom; y++) {
		dash(left, y, (y - top + 1) % 4 < 2 ? kColorWhite : kColorBlack);
		dash(right, y, (y - top + 3) % 4 < 2 ? kColorWhite : kColorBlack);
	}

	// Between these it is what is under it that shows.
	for (int x = left; x <= right; x++) {
		if ((x - left + 1) % 4 < 2) {
			dash(x, top, kColorWhite);
			dash(x, bottom, kColorWhite);
		}
	}

	for (int t = kToolDelete; t <= kToolSizeDown; t++) {
		const Common::Rect box = toolRect(part, (PartTool)t);

		if (box.isEmpty())
			continue;

		const Graphics::Surface *art =
			pointerArt(t == kToolLock && (part.flags3 & kPartLocked) ? kFrameLockShut : toolFrame((PartTool)t));

		if (art)
			_renderer->blit(_screen, *art, box.left, box.top);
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
	useHeldPart();
}

void TimEngine::useHeldPart() {
	if (!_freeform || _ownBin)
		_bin[_heldSlot].count--;

	// Putting one down lets go of it, so the pointer goes back to being just
	// a pointer rather than staying loaded with another.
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

	return Simulation::lastFits(*_renderer, *_level, parts, _evenMore);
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

	useHeldPart();
}

int TimEngine::layOutShippedAnswer() {
	if (!_level || _mode != kModeBuild || _freeform)
		return 0;

	emptyHands();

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
				_parts.back().binSlot = b;
				_bin[b].count--;
				break;
			}
		}

		placed++;
	}

	return placed;
}

void TimEngine::creditToBin(const Part &part) {
	if (_freeform && !_ownBin)
		return;

	if (part.binSlot >= 0 && part.binSlot < (int)_bin.size())
		_bin[part.binSlot].count++;
	else if (_freeform)
		_bin[slotFor(part)].count++;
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

	_simulation.build(*_renderer, *_level, _parts, puzzle(), leftOver, _evenMore);
	_mode = kModeRun;
	_heldSlot = -1;
	_beltFrom = -1;
	_ropePulleys.clear();
	_heldButton = kButtonNone;
}

void TimEngine::stopMachine() {
	_mode = kModeBuild;
	_heldButton = kButtonNone;
	_replaying = false;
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

	const bool locked = (_parts[link].flags3 & kPartLocked) != 0;

	// And the trash can, for doing away with the whole belt.
	const Common::Rect box = linkTrashRect(_parts[link], end);
	const Graphics::Surface *art = pointerArt(kFrameTrash);

	if (art && !locked)
		_renderer->blit(_screen, *art, box.left, box.top);

	const Common::Rect lock = linkLockRect(_parts[link], end);

	if (!lock.isEmpty() && (art = pointerArt(locked ? kFrameLockShut : kFrameLockOpen)))
		_renderer->blit(_screen, *art, lock.left, lock.top);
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

void TimEngine::drawLight(Graphics::Surface &dest) {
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

			dest.vLine(beam.x + way * step, top, bottom, color);
		}
	}
}

void TimEngine::drawBoard(Graphics::Surface &dest, const Common::Array<Part> &parts, bool building) {
	const Bitmap *const ropeArt = _evenMore ? _renderer->bitmapForPart(kPartRope) : nullptr;
	const Graphics::Surface *const knot = ropeArt ? ropeArt->frame(0) : _boardArt->frame(kFrameKnot);

	_renderer->drawParts(dest, parts, kBackLayer, kLightLayer);

	if (!building)
		drawLight(dest);

	_renderer->drawParts(dest, parts, kLightLayer - 1, kLinkLayer);

	if (building) {
		_renderer->drawLinks(dest, parts, knot, _linkPart);
	} else {
		Common::Array<RopeRun> ropes;

		_simulation.ropeRuns(ropes);
		_renderer->drawLinks(dest, parts, knot, -1, &ropes);
	}

	_renderer->drawParts(dest, parts, kLinkLayer - 1, 0);
}

void TimEngine::drawPlayfield() {
	_playfield.fillRect(Common::Rect(kBoardWidth, kBoardHeight), _backgroundColor);

	// While the machine runs, draw the board the simulation is working on,
	// which is the one whose teeter-totters have tipped.
	if (_level)
		drawBoard(_playfield, _mode == kModeBuild ? _parts : _simulation.parts(), _mode == kModeBuild);
}

void TimEngine::redraw() {
	if (_view == kViewIntro) {
		drawIntro();
	} else {
		if (_view == kViewBoard) {
			drawPlayfield();
			_screen.copyRectToSurface(_playfield, 0, 0, Common::Rect(kBoardWidth, kBoardHeight));

			// The held part follows the pointer over the playfield, so it is
			// drawn on the screen rather than along with the rest.
			drawHeldPart();
			drawPlacementHint();
			drawPendingBelt();
			drawLinkEnd();
			drawPartTools();
		} else {
			_screen.fillRect(Common::Rect(kBoardWidth, kBoardHeight), _backgroundColor);
		}

		_panels->boardFrame();
		drawPartsBin();
		drawScores();

		if (_view == kViewPanel)
			drawPanel();
		else if (_view == kViewSelect)
			drawSelect();
		else if (_view == kViewFiles)
			drawFiles();
		else if (_view == kViewAdjust)
			drawAdjust();

		drawDialog();
	}

	g_system->copyRectToScreen(_screen.getPixels(), _screen.pitch, 0, 0, kScreenWidth, kScreenHeight);
}

void TimEngine::handleBoardClick() {
	// A click anywhere while the machine runs stops it, the way the game does it.
	if (_mode == kModePaused) {
		_mode = kModeRun;
		return;
	}

	if (_mode != kModeBuild) {
		stopMachine();
		return;
	}

	// Putting down whatever is being carried or stretched. One being carried
	// stays in hand until it has somewhere it will go, and goes back into the
	// bin from over it.
	if (_drag != kDragNothing) {
		if (_drag == kDragMove && _mouse.x >= kPlayfieldWidth) {
			returnPartToBin(_dragPart);
			return;
		}

		if (_drag == kDragMove && _dragPart >= 0 && _dragPart < (int)_parts.size()
			&& !placementFits(_parts[_dragPart], _parts[_dragPart].x, _parts[_dragPart].y))
			return;

		_drag = kDragNothing;
		_dragPart = -1;
		dropLongBelts();
		return;
	}

	// Hooking the loose end of a belt back on to something.
	if (_linkPart >= 0) {
		Part &link = _parts[_linkPart];
		const int held = _linkEnd ? link.linkA : link.linkB;
		const int hit = partTakingLinkAt(_mouse.x, _mouse.y, !link.drivesLink(), _linkPart);

		if (_mouse.x >= kPlayfieldWidth) {
			returnPartToBin(_linkPart);
			return;
		}

		if (hit < 0 || hit == held)
			return;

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

		_linkPart = -1;
		return;
	}

	// An end of a belt or rope under the pointer can be taken off what it is
	// hooked to, or thrown away along with the rest of the belt.
	int end = 0;
	const int hovered = hoveredLinkEnd(end);

	if (hovered >= 0) {
		const Common::Rect trash = linkTrashRect(_parts[hovered], end);
		const Common::Rect lock = linkLockRect(_parts[hovered], end);

		// Between the two, whichever is the nearer.
		const bool onLock = linkToolHit(lock, _mouse.x, _mouse.y)
			&& (!linkToolHit(trash, _mouse.x, _mouse.y) || _mouse.x >= trash.right);

		if (onLock) {
			_parts[hovered].flags3 ^= kPartLocked;
		} else if (_parts[hovered].flags3 & kPartLocked) {
			return;
		} else if (linkToolHit(trash, _mouse.x, _mouse.y)) {
			returnPartToBin(hovered);
		} else {
			_linkPart = hovered;
			_linkEnd = end;
		}

		return;
	}

	// A tool hovering over a placed part takes the click. The ones that stretch
	// it start following the pointer rather than acting at once.
	int part = hoveredPart();
	PartTool tool = toolAt(part, _mouse.x, _mouse.y);

	// With a finger only the tools that can be seen are there to be used.
	if (_touch) {
		const PartTool nearest = toolNear(_toolsShown, _mouse.x, _mouse.y);

		if (nearest != kToolNone) {
			part = _toolsShown;
			tool = nearest;
		} else if (tool != kToolNone && part != _toolsShown) {
			return;
		}
	}

	if (tool >= kToolSizeLeft) {
		beginDrag(part, tool);
		return;
	}

	if (tool != kToolNone) {
		applyTool(part, tool);
		return;
	}

	// Otherwise take hold of the part and carry it.
	if (part >= 0 && placedPartAt(_mouse.x, _mouse.y) == part && !(_parts[part].flags3 & kPartLocked)) {
		beginDrag(part, kToolNone);
		return;
	}

	if (_mouse.x >= kPlayfieldWidth && _mouse.y < kBoardHeight) {
		if (_heldSlot >= 0)
			emptyHands();
		else
			_heldSlot = slotAtBinPosition(_mouse.y);

		return;
	}

	if (_heldSlot < 0 || _mouse.x >= kPlayfieldWidth || _mouse.y >= kPlayfieldHeight)
		return;

	if (!_bin[_heldSlot].part.isLink()) {
		placeHeldPart(_mouse.x, _mouse.y);
		return;
	}

	// Stringing a belt takes two clicks, one on each pulley, and a rope one
	// more for every pulley that it is to go over.
	const int hit = partTakingLinkAt(_mouse.x, _mouse.y, !_bin[_heldSlot].part.drivesLink(), -1);

	if (hit < 0)
		return;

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

void TimEngine::handleEvent(const Common::Event &event) {
	switch (event.type) {
	case Common::EVENT_QUIT:
	case Common::EVENT_RETURN_TO_LAUNCHER:
		_quit = true;
		break;

	case Common::EVENT_MOUSEMOVE:
		_mouse = event.mouse;

		if ((_heldButton == kButtonGravity || _heldButton == kButtonAir) && _freeform)
			moveSlider(_heldButton);
		else if (_view == kViewBoard && _dialog.kind == kDialogNone)
			updateDrag();

		_toolsUp = _touch && _view == kViewBoard && _dialog.kind == kDialogNone ? hoveredPart() : -1;
		break;

	case Common::EVENT_LBUTTONDOWN:
		_toolsShown = _touch && _view == kViewBoard && _dialog.kind == kDialogNone ? hoveredPart() : -1;
		_toolsUp = _toolsShown;

		// A finger may be somewhere else at once, and what is in hand has to
		// go there before it is let go of. Only a tap where it was leaves it.
		if (_touch && _drag != kDragNothing && _view == kViewBoard
			&& event.mouse.sqrDist(_mouse) > kTapReach * kTapReach) {
			_mouse = event.mouse;
			updateDrag();
		}

		_mouse = event.mouse;
		_pressedAt = event.mouse;
		_taken = false;

		if (_view == kViewIntro) {
			endIntro();
			break;
		}

		if (_dialog.kind == kDialogCompleted) {
			answer(true);
			break;
		}

		// The controls round the board are for when there is nothing in hand,
		// and the machine is not running.
		_heldButton = kButtonNone;

		if (_view != kViewBoard || _dialog.kind != kDialogNone
			|| (_mode == kModeBuild && _drag == kDragNothing && _linkPart < 0))
			_heldButton = buttonAt(_mouse.x, _mouse.y);

		if (_heldButton == kButtonRun && _heldSlot >= 0)
			_heldButton = kButtonNone;

		if (_heldButton == kButtonGravity || _heldButton == kButtonAir)
			moveSlider(_heldButton);
		else if (_heldButton != kButtonNone)
			repeatButton();
		else if (_dialog.kind != kDialogNone)
			break;
		else if (_view == kViewBoard) {
			const bool before = handsFull();

			handleBoardClick();
			_taken = !before && handsFull();
		} else
			handlePanelClick();
		break;

	case Common::EVENT_LBUTTONUP:
		_mouse = event.mouse;

		// A button only fires if the pointer is still on it.
		if (_heldButton != kButtonNone) {
			const Button button = isDown(_heldButton) ? _heldButton : kButtonNone;

			_heldButton = kButtonNone;
			pressButton(button);
		} else if (_touch && _taken && _view == kViewBoard && _mode == kModeBuild && _dialog.kind == kDialogNone && handsFull()
				   && _mouse.sqrDist(_pressedAt) > kTapReach * kTapReach) {
			// Dragged there in one go, instead of the two clicks of the original.
			updateDrag();
			handleBoardClick();
		}

		_taken = false;
		_toolsUp = _touch && _view == kViewBoard && _dialog.kind == kDialogNone ? hoveredPart() : -1;
		break;

	case Common::EVENT_WHEELUP:
	case Common::EVENT_WHEELDOWN:
		if ((_view == kViewBoard || _view == kViewAdjust) && _dialog.kind == kDialogNone)
			turnBinPage(event.type == Common::EVENT_WHEELDOWN);
		break;

	case Common::EVENT_RBUTTONDOWN:
		_mouse = event.mouse;

		if (_view == kViewIntro)
			endIntro();
		else if (_dialog.kind == kDialogCompleted)
			answer(true);
		else if ((_view == kViewBoard || _view == kViewAdjust) && _dialog.kind == kDialogNone)
			openPanel();
		break;

	case Common::EVENT_KEYDOWN:
		if (_view == kViewIntro) {
			if (!event.kbdRepeat && !event.kbd.hasFlags(Common::KBD_NON_STICKY))
				endIntro();
			break;
		}

		if (_view != kViewBoard || _dialog.kind != kDialogNone) {
			handleKey(event.kbd);
			break;
		}

		switch (event.kbd.keycode) {
		case Common::KEYCODE_ESCAPE:
			openPanel();
			break;

		case Common::KEYCODE_SPACE:
			if (_mode != kModeBuild) {
				stopMachine();
			} else {
				emptyHands();
				startMachine();
			}
			break;

		case Common::KEYCODE_f:
			if (_mode == kModeBuild)
				flipPart();
			break;

		case Common::KEYCODE_p:
			if (_mode == kModeRun && _evenMore)
				_mode = kModePaused;
			else if (_mode == kModePaused)
				_mode = kModeRun;
			break;

		default:
			break;
		}
		break;

	default:
		break;
	}

	refreshPointer();
}

Common::Error TimEngine::run() {
	initGraphics(kScreenWidth, kScreenHeight);
	_touch = g_system->hasFeature(OSystem::kFeatureTouchscreen);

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
	syncSoundSettings();

	findLevels();
	loadPasswords();

	if (_levelNames.empty())
		return Common::Error(Common::kNoGameDataFoundError, "The archive holds no puzzles");

	if (ConfMan.hasKey("unlocked_puzzle"))
		_unlocked = CLIP<int>(ConfMan.getInt("unlocked_puzzle"), 0, _levelNames.size() - 1);

	_screen.create(kScreenWidth, kScreenHeight, Graphics::PixelFormat::createFormatCLUT8());
	_playfield.create(kBoardWidth, kBoardHeight, Graphics::PixelFormat::createFormatCLUT8());
	_renderer = new Renderer(*_archive, _transparentColor);

	if (!loadInterfaceArt() || !loadFont())
		return Common::Error(Common::kReadingFailed, "Could not read the interface artwork");

	_panels = new Panels(_screen, *_renderer, *_boardArt, *_controlPanel, *_font);

	// The game keeps its pointer with the rest of its artwork.
	if (const Graphics::Surface *pointer = _pointerArt->frame(kFramePointer))
		CursorMan.replaceCursor(*pointer, 0, 0, _transparentColor);

	CursorMan.showMouse(true);
	_pointer = kFramePointer;

	startIntro();

	const int slot = ConfMan.hasKey("save_slot") ? ConfMan.getInt("save_slot") : -1;

	if (slot >= 0)
		loadGameState(slot);

	_nextTick = g_system->getMillis();

	for (uint tick = 0; !shouldQuit() && !_quit; tick++) {
		Common::Event event;

		while (g_system->getEventManager()->pollEvent(event))
			handleEvent(event);

		if (_view == kViewBoard && _mode == kModeRun) {
			_simulation.tick();
			playMachineSounds();

			if (_simulation.won())
				solved();
		}

		// The rest of it goes once for every two of these.
		if (tick % 2)
			step();

		refreshPointer();
		redraw();
		g_system->updateScreen();

		// Keep to the pace, but do not try to make up for a long stop.
		const uint32 now = g_system->getMillis();

		_nextTick += kTickLength;

		if (_nextTick > now)
			g_system->delayMillis(_nextTick - now);
		else if (now - _nextTick > 10 * kTickLength)
			_nextTick = now;
	}

	return Common::kNoError;
}

} // End of namespace Tim
