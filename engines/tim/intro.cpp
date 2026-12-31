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

#include "common/stream.h"
#include "common/system.h"
#include "common/util.h"
#include "graphics/paletteman.h"

#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/panels.h"
#include "tim/resource.h"
#include "tim/tim.h"

/*
 * What comes before the first puzzle: the maker's name, and then two machines
 * that run in turns, one round the title and one round the credits.
 */

namespace Tim {

/** The first rows of the maker's picture, which are black, do not show. */
static const int kMakerTop = 24;
static const int kTitleTop = 12;

/** The machines take less than the whole height of the screen. */
static const int kSceneHeight = 400;
static const int kSceneTop = (kScreenHeight - kSceneHeight) / 2;

/** But for Windows, where they take all of it. */
static const int kCornerHeight = 27;

/** The demo has a sign that slides in instead, this much at every step, and then a picture. */
static const int kSignSpeed = 2;
static const int kSignWidth = 73;
static const int kSignTop = 432;
static const uint kSignSteps = 140;

static const uint kTitleSteps = 272;
static const uint kCreditsSteps = 338;

static const uint16 kTitleMusic = 1001;
static const uint16 kFirstCreditsMusic = 1014;
static const uint16 kLastMusic = 1016;
static const uint16 kFirstCreditsMusicLater = 1017;
static const uint16 kLastMusicLater = 1021;
static const uint16 kNotInCredits = 1020;
static const uint16 kAfterLastMusic = 1002;

/** Someone comes in under the maker's name, with a shadow. */
struct Pose {
	int16 x, y;
	byte frame;
	int16 shadowX;
};

static const Pose kPoses[] = {
	{632, 14, 3, 640}, {629, 13, 0, 640}, {629, 11, 1, 640}, {620, 11, 2, 640},
	{602, 11, 3, 640}, {594, 13, 4, 640}, {593, 13, 0, 640}, {593, 11, 1, 632},
	{584, 11, 2, 626}, {566, 11, 3, 619}, {558, 13, 4, 612}, {557, 14, 0, 605},
	{557, 12, 1, 598}, {548, 12, 2, 591}, {530, 12, 3, 584}, {522, 14, 4, 577},
	{521, 14, 0, 570}, {521, 13, 1, 563}, {512, 13, 2, 557}, {495, 13, 3, 550},
	{487, 15, 4, 543}, {486, 14, 0, 536}, {486, 12, 1, 529}, {477, 12, 2, 522},
	{460, 12, 3, 515}, {451, 14, 4, 508}, {451, 14, 4, 508}, {451, 14, 5, 501},
	{451, 14, 5, 501}, {451, 14, 5, 501}, {451, 10, 6, 494}
};

static const int kPoseX = 448;
static const int kPoseY = 415;
static const int kShadowY = 47;
static const uint kShadowFrame = 7;

/** The window of the one for Windows is smaller, and all is this much further in. */
static const int kWindowLeft = 36;
static const int kWindowUp = 16;

/** What the later release has behind them, in the palette of its picture. */
static const byte kMakerBlue = 6;

/** How long before that begins, how long each pose lasts, and what follows. */
static const uint kMakerWait = 58;
static const uint kPoseSteps = 3;
static const uint kMakerAfter = 45;
static const uint kMakerSteps = kMakerWait + ARRAYSIZE(kPoses) * kPoseSteps + kMakerAfter;

static const uint16 kSoundStep = 20;
static const uint16 kSoundArrive = 19;

/** The screen comes up out of the dark, in as many steps as this has. */
static const uint kFullBrightness = 8;

void TimEngine::setBrightness(uint brightness) {
	const Graphics::Palette &full = _view == kViewIntro && isPictureScene() ? _makerPalette : _palette;
	Graphics::Palette palette(full.size());

	for (uint i = 0; i < full.size(); i++) {
		byte r, g, b;

		full.get(i, r, g, b);
		palette.set(i, r * brightness / kFullBrightness, g * brightness / kFullBrightness,
					b * brightness / kFullBrightness);
	}

	g_system->getPaletteManager()->setPalette(palette);
}

void TimEngine::startIntro() {
	_view = kViewIntro;
	_scene = kSceneMaker;
	_sceneStep = 0;

	// That of Windows has the name on its own.
	Common::SeekableReadStream *const picture = _archive->createReadStreamForMember(_windows ? "DYNAMIX.BMP" : _evenMore ? "DYNAMIX.SCR" : "SIERRA.SCR");
	Common::SeekableReadStream *const palette = _archive->createReadStreamForMember(_windows ? "TIM.PAL" : _evenMore ? "DYNAMIX.PAL" : "SIERRA.PAL");
	Common::SeekableReadStream *const art = _archive->createReadStreamForMember(_evenMore ? "JTP.BMP" : "SIERRA.BMP");
	Common::SeekableReadStream *const corners = _archive->createReadStreamForMember("CORNERS.BMP");
	int transparentColor;
	bool ok = false;

	if (picture && palette && art) {
		_makerArt = new Bitmap();
		ok = (_windows ? loadMakerName(*picture) : loadScreen(*picture, _makerPicture)) && loadPalette(*palette, _makerPalette, transparentColor)
			&& _makerArt->load(*art, _transparentColor, &_palette);
	}

	if (corners) {
		_corners = new Bitmap();
		_corners->load(*corners, _transparentColor, &_palette);
	}

	delete picture;
	delete palette;
	delete art;
	delete corners;

	// Not every release has all of this.
	if (ok)
		setBrightness(0);
	else
		nextIntro();
}

bool TimEngine::loadMakerName(Common::SeekableReadStream &stream) {
	static const int kNameX = 171, kNameY = 150;

	Bitmap name;

	if (!name.load(stream, _transparentColor, &_palette) || !name.frame(0))
		return false;

	_makerPicture.create(kScreenWidth, 480, Graphics::PixelFormat::createFormatCLUT8());
	_makerPicture.fillRect(Common::Rect(_makerPicture.w, _makerPicture.h), kColorBlack);
	_renderer->blit(_makerPicture, *name.frame(0), kNameX, kMakerTop + kNameY);

	return true;
}

bool TimEngine::showTitlePicture() {
	Common::SeekableReadStream *const picture = _archive->createReadStreamForMember("TITLE.SCR");
	Common::SeekableReadStream *const palette = _archive->createReadStreamForMember("TITLE.PAL");
	int transparentColor;

	_makerPicture.free();

	const bool ok = picture && palette && loadScreen(*picture, _makerPicture)
		&& loadPalette(*palette, _makerPalette, transparentColor);

	delete picture;
	delete palette;

	return ok;
}

void TimEngine::endIntro() {
	delete _sceneLevel;
	delete _makerArt;
	delete _corners;
	_sceneLevel = nullptr;
	_makerArt = _corners = nullptr;
	_makerPicture.free();

	showLevel(0);
	openPanel();
	setBrightness(kFullBrightness);
}

bool TimEngine::loadScene(const char *name) {
	Common::SeekableReadStream *const stream = _archive->createReadStreamForMember(name);

	if (!stream)
		return false;

	delete _sceneLevel;
	_sceneLevel = new Level();

	const bool ok = _sceneLevel->loadMachine(*stream);

	delete stream;

	if (!ok)
		return false;

	_sceneLevel->setOrigin(_scene == kSceneTitle ? 8 : 16, 0);
	_renderer->setOrigin(_sceneLevel->originX(), _sceneLevel->originY());
	_simulation.build(*_renderer, *_sceneLevel, _sceneLevel->parts(), 0, false, _evenMore);

	return true;
}

void TimEngine::nextIntro() {
	uint16 music = kTitleMusic;

	if (isFirstDemo() && _scene == kSceneMaker && showTitlePicture()) {
		// This one stays until it is clicked away.
		_scene = kScenePicture;
		_sceneStep = 0;
		startMusic(music);
		setBrightness(0);
		return;
	}

	if (_scene == kSceneTitle) {
		// The credits have a tune of their own every time they come round.
		if (!_creditsMusic)
			_creditsMusic = _evenMore ? kFirstCreditsMusicLater : kFirstCreditsMusic;
		else if (_creditsMusic == (_evenMore ? kLastMusicLater : kLastMusic))
			_creditsMusic = kAfterLastMusic;
		else if (++_creditsMusic == kNotInCredits)
			_creditsMusic++;

		music = _creditsMusic;
	}

	_scene = _scene == kSceneTitle ? kSceneCredits : kSceneTitle;
	_sceneStep = 0;

	if (!loadScene(_scene == kSceneTitle ? "TITLE.GKC" : "CREDITS.GKC")) {
		endIntro();
		return;
	}

	_sceneLevel->setMusic(music);
	startMusic(music);
	setBrightness(0);
}

void TimEngine::stepIntro() {
	if (_scene == kScenePicture) {
		if (_sceneStep < kFullBrightness)
			setBrightness(++_sceneStep);

		return;
	}

	const uint length = _scene == kSceneMaker ? (isFirstDemo() ? kSignSteps : kMakerSteps) : _scene == kSceneTitle ? kTitleSteps : kCreditsSteps;

	if (++_sceneStep >= length) {
		nextIntro();
		return;
	}

	if (_sceneStep <= kFullBrightness)
		setBrightness(_sceneStep);
	else if (length - _sceneStep < kFullBrightness)
		setBrightness(length - _sceneStep);

	if (_scene == kSceneMaker && isFirstDemo())
		return;

	if (_scene == kSceneMaker) {
		const uint moving = _sceneStep - kMakerWait;

		if (_sceneStep >= kMakerWait && moving % kPoseSteps == 0) {
			const uint pose = moving / kPoseSteps;

			if (pose < ARRAYSIZE(kPoses) && !kPoses[pose].frame)
				playSound(kSoundStep);
			else if (pose == ARRAYSIZE(kPoses))
				playSound(kSoundArrive);
		}

		return;
	}

	// It goes by half steps.
	_simulation.tick();
	_simulation.tick();
	playMachineSounds();
}

void TimEngine::drawIntro() {
	_screen.fillRect(Common::Rect(kScreenWidth, kScreenHeight), kColorBlack);

	if (isPictureScene()) {
		// The picture is a little taller than what the rest of the game needs.
		const int over = _scene == kSceneMaker ? kMakerTop : kTitleTop;

		_screen.copyRectToSurface(_makerPicture, 0, 0, Common::Rect(0, over, kScreenWidth, over + kScreenHeight));

		if (_scene == kScenePicture)
			return;

		if (isFirstDemo()) {
			if (const Graphics::Surface *art = _makerArt->frame(0))
				_renderer->blit(_screen, *art, kScreenWidth - MIN<int>(_sceneStep * kSignSpeed, kSignWidth), kSignTop - over);

			return;
		}

		if (_sceneStep < kMakerWait)
			return;

		const Pose &pose = kPoses[MIN<uint>((_sceneStep - kMakerWait) / kPoseSteps, ARRAYSIZE(kPoses) - 1)];
		const int left = _windows ? MIN<int>((_sceneStep - kMakerWait) * 2, kWindowLeft) : 0;
		const int top = kPoseY - over - (_windows ? kWindowUp : 0);

		_screen.fillRect(Common::Rect(kPoseX - left, top, kScreenWidth, kScreenHeight), _evenMore && !_windows ? kMakerBlue : kColorBlack);

		if (const Graphics::Surface *art = _makerArt->frame(pose.frame))
			_renderer->blit(_screen, *art, pose.x - left, top + pose.y);

		if (const Graphics::Surface *art = _makerArt->frame(kShadowFrame))
			_renderer->blit(_screen, *art, pose.shadowX - left, top + kShadowY);

		return;
	}

	const int above = _windows ? 0 : kSceneTop;
	Graphics::Surface area = _screen.getSubArea(Common::Rect(0, above, kScreenWidth, kScreenHeight - above));

	area.fillRect(Common::Rect(area.w, area.h), kColorBoard);
	drawBoard(area, _simulation.parts(), false);

	static const int cornerX[] = {0, 610, 0, 610};
	const int cornerY[] = {0, 0, area.h - kCornerHeight, area.h - kCornerHeight};

	for (uint i = 0; _corners && i < ARRAYSIZE(cornerX); i++) {
		if (const Graphics::Surface *art = _corners->frame(i))
			_renderer->blit(area, *art, cornerX[i], cornerY[i]);
	}
}

} // End of namespace Tim
