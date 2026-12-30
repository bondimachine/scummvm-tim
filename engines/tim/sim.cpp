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

#include "common/util.h"
#include "graphics/surface.h"

#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/level.h"
#include "tim/maths.h"
#include "tim/shapes.h"
#include "tim/sim.h"

namespace Tim {

/** Numbers of the sounds the machine plays, from the bank's own table. */
enum {
	kSoundConveyor = 1,
	kSoundBike = 2,
	kSoundSpring = 3,
	kSoundCannon = 6,
	kSoundCat = 7,
	kSoundExplode = 8,
	kSoundFan = 9,
	kSoundGlass = 10,
	kSoundGunshot = 11,
	kSoundMotor = 12,
	kSoundMouse = 13,
	kSoundPop = 14,
	kSoundRocket = 15,
	kSoundShears = 16,
	kSoundSwitch = 17,
	kSoundTeeter = 18,
	kSoundVacuum = 51,
	kSoundMelFalls = 54,
	kSoundHouse = 58,
	kSoundAlligator = 61,
	kSoundKettle = 62,
	kSoundBumper = 64
};

/** How near a glass a light or a fuse has to be, and how near it focuses. */
static const int kGlassReach = 32;
static const int kGlassFocus = 48;

/** How far down a glass the middle of the lens is. */
static const int kGlassMiddle = 8;

/** How long a fuse can be heated before it catches. */
static const int kCatchesFire = 20;

/** Anything is nearer than this. */
static const int kNowhereNear = 400;

/** How fast a cannonball or a bullet leaves. */
static const int kShotSpeed = 0x3000;

/** How long Mort runs for once something has startled him. */
static const int kMortRuns = 100;

/** How long a windmill goes on turning after it was last blown on. */
static const int kWindmillTurns = 20;

/** Mel Schlemming: walking, then falling, landing, and staying down. */
enum MelPicture {
	kMelFalls = 6,
	kMelLands = 9,
	kMelGetsUp = 23,
	kMelDown = 30
};

/** How fast he may fall before he takes notice, and before it hurts. */
static const int kMelTrips = 0x600;
static const int kMelHurt = 0x1c00;

/** How far he goes with each of his steps. */
static const int kMelSteps[] = {1, 2, 2, 1, 2, 2};

/** An alligator: at rest, swinging its tail, and then chewing if it can. */
enum AlligatorPicture {
	kAlligatorBlinks = 6,
	kAlligatorSwings = 7,
	kAlligatorHits = 8,
	kAlligatorChews = 10,
	kAlligatorDone = 15
};

/** Steam out of a teapot: when it starts, and how long it can go on. */
static const int kSteamStarts = 6;
static const int kSteamOver = 12;
static const int kTeapotBoils = 20;
static const int kTeapotHot = 40;

/** How hard a gear throws what lands on it along, and how hard outwards. */
static const int kGearSpeed = 0x1000;

/** Where the plank of a see-saw lies in each of its pictures. */
static const int kTeeterPlank[3][4] = {{0, 32, 79, 3}, {0, 17, 79, 17}, {0, 3, 79, 32}};

/** What an end of a see-saw does as it lands on something. */
static const int kTeeterFar = 74;

/** How far from the plank something is put to find which side it stays on. */
static const int kTeeterLift = 16;

/** How the heavier a thing is, the slower it is sent on its way. */
struct Throw {
	int mass; ///< anything lighter
	int speed;
};

static const Throw kTeeterThrows[] = {
	{2, 0x1c00}, {6, 0x1a00}, {10, 0x1800}, {21, 0x1600}, {121, 0x1400}, {151, 0x1200}, {0, 0x1000}
};

static const Throw kBlastThrows[] = {
	{2, 0x1800}, {6, 0x1600}, {10, 0x1400}, {21, 0x1200}, {121, 0x1000}, {151, 0xe00},
	{201, 0xc00}, {1801, 0xa00}, {0, 0x800}
};

/** And the harder it is for a vacuum cleaner to lift. */
static const Throw kSuctionPulls[] = {
	{2, 0xc00}, {6, 0xa00}, {10, 0x800}, {21, 0x600}, {121, 0x400}, {151, 0x200}, {201, 0x100}, {0, 0x80}
};

static const Throw kSteamPushes[] = {{151, 0x600}, {0, 0x400}};

static const Throw kPunchThrows[] = {
	{6, 0x1a00}, {10, 0x1800}, {21, 0x1600}, {121, 0x1400}, {151, 0x1200}, {201, 0x1000},
	{1801, 0xe00}, {0, 0xc00}
};

static int throwFor(const Throw *table, uint16 type) {
	const int mass = materialOf(type).mass;

	while (table->mass && mass >= table->mass)
		table++;

	return table->speed;
}

Piece::Piece() :
		part(0), type(0), own(false), loose(false), drags(false), drives(false), burns(false),
		firm(false), turned(false), upsideDown(false), gone(false), home(false), eaten(false), sucked(false), punched(false), done(false), held(false), freed(false),
		asked(false), next(nullptr), near(nullptr), nearX(0), nearY(0), picture(0), lastPicture(0),
		earlierPicture(0), restPicture(0), run(0), counter(0), heat(0), x(0), y(0), lastX(0),
		lastY(0), earlierX(0), earlierY(0), startX(0), startY(0), fineX(0), fineY(0), drawX(0),
		drawY(0), vx(0), vy(0), width(0), height(0), fullWidth(0), fullHeight(0), solidWidth(0),
		solidHeight(0), mass(0), force(0), resting(false), metFixed(false), metLoose(false),
		knocked(false), riding(false), hit(nullptr), hitAngle(0), hitSide(0), heldLeft(false),
		heldRight(false), solid(false), corners(0), belt(nullptr), target(nullptr) {
	for (uint i = 0; i < ARRAYSIZE(link); i++)
		link[i] = nullptr;

	for (int i = 0; i < 2; i++) {
		plug[i] = nullptr;
		rope[i] = nullptr;
		tieX[i] = tieY[i] = 0;
	}

	for (uint i = 0; i < kMaxCorners; i++)
		outline[i].x = outline[i].y = outline[i].angle = 0;
}

RunningRope::RunningRope() : slack(0), noted(false) {
	for (int i = 0; i < 2; i++) {
		end[i] = nullptr;
		slot[i] = 0;
		x[i] = y[i] = lastX[i] = lastY[i] = earlierX[i] = earlierY[i] = 0;
		allowed[i] = 0;
	}
}

Simulation::Simulation() :
		_renderer(nullptr), _originX(0), _originY(0), _fixed(nullptr), _loose(nullptr),
		_betweenSteps(false), _evenMore(false), _steps(0), _goalCount(0), _puzzle(0),
		_leftOver(false), _won(false) {
	for (uint i = 0; i < kTypeCount; i++)
		_pull[i] = _top[i] = 0;
}

Simulation::~Simulation() {
	clear();
}

void Simulation::clear() {
	for (uint i = 0; i < _pieces.size(); i++)
		delete _pieces[i];

	for (uint i = 0; i < _ropes.size(); i++)
		delete _ropes[i];

	_pieces.clear();
	_ropes.clear();
	_tipping.clear();
	_beams.clear();
	_hasRun.clear();
	_pendingSounds.clear();
	_fixed = _loose = nullptr;
	_betweenSteps = false;
	_steps = 0;
	_goalCount = 0;
	_won = false;
}

void Simulation::requestSound(uint16 id) {
	for (uint i = 0; i < _pendingSounds.size(); i++) {
		if (_pendingSounds[i] == id)
			return;
	}

	_pendingSounds.push_back(id);
}

Piece *Simulation::newPiece(uint16 type) {
	Piece *const piece = new Piece();

	piece->type = type;
	piece->loose = isMovableType(type);
	piece->mass = materialOf(type).mass;
	_pieces.push_back(piece);
	return piece;
}

void Simulation::addFixed(Piece *piece) {
	Piece **at = &_fixed;
	const Piece *before = nullptr;

	while (_evenMore && *at && !(before && before->type == kPartLooseEnd)
		   && materialOf((*at)->type).mass == materialOf(piece->type).mass && !goesAhead(piece, *at)) {
		before = *at;
		at = &(*at)->next;
	}

	piece->next = *at;
	*at = piece;
}

uint Simulation::placeAmong(const Common::Array<uint> &standing, uint index) const {
	const Part &part = _parts[index];

	for (uint i = 0; i < standing.size(); i++) {
		const Part &other = _parts[standing[i]];

		if ((i && _parts[standing[i - 1]].type == kPartRope)
			|| materialOf(other.type).mass != materialOf(part.type).mass || other.y < part.y
			|| (other.y == part.y && other.x < part.x))
			return i;
	}

	return standing.size();
}

void Simulation::addLoose(Piece *piece) {
	// The lightest things have their go first.
	const int mass = materialOf(piece->type).mass;
	Piece **at = &_loose;

	while (*at && materialOf((*at)->type).mass <= mass) {
		if (_evenMore && materialOf((*at)->type).mass == mass && goesAhead(piece, *at))
			break;

		at = &(*at)->next;
	}

	piece->next = *at;
	*at = piece;
}

bool Simulation::goesAhead(const Piece *piece, const Piece *other) const {
	if (piece->type == kPartLooseEnd)
		return true;

	return other->startY < piece->startY || (other->startY == piece->startY && other->startX < piece->startX);
}

void Simulation::addPart(Piece *piece) {
	// Something that was not there when the machine was started.
	Part part;

	part.type = piece->type;
	part.flags2 = piece->turned ? kAppearanceFlipHoriz : 0;
	piece->part = _parts.size();
	_parts.push_back(part);

	place(piece);
	piece->fullWidth = piece->width;
	piece->fullHeight = piece->height;
	place(piece);
	buildOutline(piece);

	if (piece->loose)
		addLoose(piece);
	else
		addFixed(piece);
}

void Simulation::build(Renderer &renderer, const Level &level, const Common::Array<Part> &parts,
					   uint puzzle, bool leftOver, bool evenMore) {
	Common::Array<Piece *> pieces;

	clear();
	_renderer = &renderer;
	_originX = level.originX();
	_originY = level.originY();
	_parts = parts;
	_puzzle = puzzle;
	_leftOver = leftOver;
	_evenMore = evenMore;
	pieces.resize(parts.size());

	renderer.setOrigin(_originX, _originY);
	setGravity(level);

	Common::Array<uint> standing;

	for (uint i = 0; i < _parts.size(); i++) {
		Part &part = _parts[i];

		pieces[i] = nullptr;

		// Ropes are in among what stands still in the later release, and
		// what is put in after one does not go any further than it.
		if (evenMore && part.type == kPartRope && part.placement != kPlacementBin)
			standing.insert_at(0, i);

		if (part.isLink() || part.placement == kPlacementBin)
			continue;

		Piece *const piece = newPiece(part.type);

		piece->part = i;
		piece->own = (part.flags1 & kPartOwn) != 0;
		piece->drags = (part.flags1 & kPartDrags) != 0;
		piece->drives = (part.flags2 & kPartDrives) != 0;
		piece->burns = (part.flags3 & kPartBurns) != 0;
		piece->firm = (part.flags2 & kPartFirm) != 0;
		piece->turned = part.flipHoriz();
		piece->upsideDown = part.flipVert();
		piece->picture = part.appearance;

		// Turning a see-saw about only tips it the other way.
		if (part.type == kPartTeeter && piece->turned) {
			piece->picture = teeterSide(part, part.appearance);
			piece->turned = false;
			part.flags2 &= ~kAppearanceFlipHoriz;
		}

		piece->restPicture = piece->picture;
		piece->x = piece->lastX = piece->earlierX = piece->startX = part.x;
		piece->y = piece->lastY = piece->earlierY = piece->startY = part.y;
		setAcross(piece, part.x);
		setDown(piece, part.y);
		piece->fullWidth = part.width1;
		piece->fullHeight = part.height1;
		piece->solidWidth = part.width2;
		piece->solidHeight = part.height2;

		if (part.isPulley() || part.type == kPartTitleWord || part.type == kPartCredit) {
			piece->tieX[0] = part.ropeAnchorX;
			piece->tieY[0] = part.ropeAnchorY;
			piece->tieX[1] = part.ropeAnchorX2;
			piece->tieY[1] = part.ropeAnchorY2;
		}

		pieces[i] = piece;

		if (piece->loose)
			addLoose(piece);
		else if (!evenMore)
			addFixed(piece);
		else
			standing.insert_at(placeAmong(standing, i), i);
	}

	for (uint i = standing.size(); i > 0; i--) {
		if (Piece *const piece = pieces[standing[i - 1]]) {
			piece->next = _fixed;
			_fixed = piece;
		}
	}

	for (uint i = 0; i < _parts.size(); i++) {
		Piece *const piece = pieces[i];
		const Part &part = _parts[i];

		if (part.isLink())
			continue;

		if (!piece)
			continue;

		const int link[2] = {part.isPulley() ? part.ropeNeighbourA : part.connected1,
							 part.isPulley() ? part.ropeNeighbourB : part.connected2};
		const int plug[2] = {part.plugA, part.plugB};

		for (int k = 0; k < 2; k++) {
			if (link[k] >= 0 && link[k] < (int)pieces.size())
				piece->link[k] = pieces[link[k]];

			if (plug[k] >= 0 && plug[k] < (int)pieces.size())
				piece->plug[k] = pieces[plug[k]];
		}

		place(piece);
		buildOutline(piece);
		piece->lastPicture = piece->earlierPicture = piece->picture;
	}

	joinRopes(pieces);
	joinGears();
	syncParts();
}

void Simulation::joinRopes(const Common::Array<Piece *> &pieces) {
	for (uint i = 0; i < _parts.size(); i++) {
		const Part &part = _parts[i];

		if (!part.isLink() || part.placement == kPlacementBin || part.linkA < 0 || part.linkB < 0
			|| part.linkA >= (int)pieces.size() || part.linkB >= (int)pieces.size())
			continue;

		Piece *const a = pieces[part.linkA];
		Piece *const b = pieces[part.linkB];

		if (!a || !b)
			continue;

		if (part.drivesLink()) {
			a->belt = b;
			b->belt = a;
			continue;
		}

		RunningRope *const rope = new RunningRope();

		rope->end[0] = a;
		rope->end[1] = b;
		rope->slot[0] = part.ropeSlotA & 1;
		rope->slot[1] = part.ropeSlotB & 1;
		_ropes.push_back(rope);

		for (int end = 0; end < 2; end++)
			rope->end[end]->rope[rope->slot[end]] = rope;

		tieLengths(rope);
		noteEnds(rope);

		for (int end = 0; end < 2; end++) {
			rope->lastX[end] = rope->earlierX[end] = rope->x[end];
			rope->lastY[end] = rope->earlierY[end] = rope->y[end];
		}
	}
}

void Simulation::joinGears() {
	for (Piece *gear = _fixed; gear; gear = gear->next) {
		if (gear->type != kPartGear)
			continue;

		for (uint i = 0; i < ARRAYSIZE(gear->link); i++)
			gear->link[i] = nullptr;

		// They mesh when they stand just far enough apart.
		for (Piece *other = _fixed; other; other = other->next) {
			if (other == gear || other->type != kPartGear)
				continue;

			const int dx = gear->startX - other->startX;
			const int dy = gear->startY - other->startY;

			if (!dy && ABS(dx) == 32)
				gear->link[dx > 0 ? 0 : 1] = other;
			else if (!dx && ABS(dy) == 32)
				gear->link[dy > 0 ? 2 : 3] = other;
		}
	}
}

void Simulation::syncParts() {
	for (uint i = 0; i < _pieces.size(); i++) {
		const Piece &piece = *_pieces[i];
		Part &part = _parts[piece.part];

		part.x = piece.x;
		part.y = piece.y;
		part.appearance = piece.picture;
		part.placement = piece.gone ? kPlacementBin
			: piece.loose ? kPlacementMoving : kPlacementFixed;
		part.flags2 = (part.flags2 & ~(kAppearanceFlipHoriz | kAppearanceFlipVert))
			| (piece.turned ? kAppearanceFlipHoriz : 0) | (piece.upsideDown ? kAppearanceFlipVert : 0);

		if (part.isWall()) {
			part.width1 = piece.width;
			part.height1 = piece.height;
		} else {
			part.width1 = piece.fullWidth;
			part.height1 = piece.fullHeight;
		}
	}
}

void Simulation::ropeRuns(Common::Array<RopeRun> &runs) const {
	runs.clear();

	for (uint i = 0; i < _ropes.size(); i++) {
		const RunningRope &rope = *_ropes[i];
		const Piece *from = rope.end[0];
		const Piece *piece = from->link[rope.slot[0]];
		int x = rope.x[0] + _originX;
		int y = rope.y[0] + _originY;
		const uint first = runs.size();

		// Over one pulley after another, from the one end to the other.
		for (uint guard = 0; piece && piece != rope.end[1] && guard < _pieces.size(); guard++) {
			const int inX = piece->x + piece->tieX[0] + _originX;
			const int inY = piece->y + piece->tieY[0] + _originY;

			runs.push_back(RopeRun(x, y, inX, inY));
			x = piece->x + piece->tieX[1] + _originX;
			y = piece->y + piece->tieY[1] + _originY;
			from = piece;
			piece = piece->link[0];
		}

		if (piece)
			runs.push_back(RopeRun(x, y, rope.x[1] + _originX, rope.y[1] + _originY));

		if (runs.size() == first)
			continue;

		// Rope that has nothing to hold hangs, but only next to where it is
		// tied: what is between pulleys is always tight.
		RopeRun &start = runs[first];
		RopeRun &stop = runs.back();

		// The end that was cut off has no knot. If there are no pulleys it is
		// all one, and what counts is what there is from the first end.
		start.knot1 = rope.end[0]->type != kPartLooseEnd;
		stop.knot2 = rope.end[1]->type != kPartLooseEnd;
		stop.sag = rope.allowed[1] - notedRun(&rope, 1);
		start.sag = rope.allowed[0] - notedRun(&rope, 0);
	}
}

Piece *Simulation::first(int which) const {
	if ((which & kWhichFixed) && _fixed)
		return _fixed;

	return (which & kWhichLoose) ? _loose : nullptr;
}

Piece *Simulation::after(const Piece *piece, int which) const {
	if (piece->next || piece->loose || !(which & kWhichLoose))
		return piece->next;

	return _loose;
}

void Simulation::setAcross(Piece *piece, int x) const {
	piece->x = x;
	piece->fineX = x * kFraction;
}

void Simulation::setDown(Piece *piece, int y) const {
	piece->y = y;
	piece->fineY = y * kFraction;
}

static bool sizedBySpan(uint16 type) {
	return type == kPartBrickWall || type == kPartPipeWall || type == kPartWoodWall
		|| type == kPartDirtWall;
}

void Simulation::place(Piece *piece) const {
	int offX, offY;

	if (sizedBySpan(piece->type)) {
		piece->width = piece->solidWidth;
		piece->height = piece->solidHeight;
	} else if (!pictureSize(piece->type, piece->picture, piece->width, piece->height)) {
		const Bitmap *const bitmap = (piece->type == kPartLooseEnd)
			? nullptr : _renderer->bitmapForPart(piece->type);
		const Graphics::Surface *const frame = (bitmap && piece->picture < (int)bitmap->frameCount())
			? bitmap->frame(piece->picture) : nullptr;

		piece->width = frame ? frame->w : 0;
		piece->height = frame ? frame->h : 0;
	}

	pictureOffset(piece->type, piece->picture, offX, offY);

	if (piece->turned)
		offX = piece->fullWidth - offX - piece->width;

	if (piece->upsideDown)
		offY = piece->fullHeight - offY - piece->height;

	piece->drawX = piece->x + offX;
	piece->drawY = piece->y + offY;
}

void Simulation::setAngles(Piece *piece, uint count) {
	for (uint i = 0; i < count; i++) {
		const Piece::Corner &to = piece->outline[(i + 1) % count];
		Line side = {piece->outline[i].x, piece->outline[i].y, to.x, to.y};

		lengthen(side);
		piece->outline[i].angle = wrap(0xc000 - angleOf(side.x2 - side.x1, side.y2 - side.y1));
	}
}

void Simulation::boxOutline(Piece *piece, int right, int bottom) const {
	const int corner[4][2] = {{0, 0}, {right, 0}, {right, bottom}, {0, bottom}};

	piece->solid = true;
	piece->corners = 4;

	for (uint i = 0; i < 4; i++) {
		piece->outline[i].x = (byte)corner[i][0];
		piece->outline[i].y = (byte)corner[i][1];
	}

	setAngles(piece, 4);
}

void Simulation::buildOutline(Piece *piece) const {
	tie(piece);

	switch (piece->type) {
	case kPartConveyor:
	case kPartMouseCage:
		boxOutline(piece, piece->width, piece->height);
		return;

	case kPartBrickWall:
	case kPartPipeWall:
	case kPartWoodWall:
	case kPartDirtWall:
		boxOutline(piece, piece->width - 1, piece->height - 1);
		return;

	case kPartTitleWord:
		boxOutline(piece, 84, piece->height - 1);
		return;

	case kPartCredit:
		// A couple of them are not quite as large as their pictures.
		if (piece->picture == 8) {
			boxOutline(piece, 105, piece->height - 1);
			piece->outline[0].y = piece->outline[1].y = 10;
			setAngles(piece, 4);
		} else {
			boxOutline(piece, piece->width - 1, piece->picture ? piece->height - 1 : 1);
		}

		piece->tieX[0] = piece->width / 2;
		piece->tieY[0] = 0;
		return;

	case kPartOutlet:
		piece->picture = (piece->picture & 4) | (piece->plug[0] ? 1 : 0) | (piece->plug[1] ? 2 : 0);
		break;

	case kPartGenerator:
		piece->picture = (piece->picture & 3) | (piece->plug[0] ? 4 : 0) | (piece->plug[1] ? 8 : 0);
		break;

	case kPartSolarPanel:
		piece->picture = (piece->plug[0] ? 1 : 0) | (piece->plug[1] ? 2 : 0);
		break;

	default:
		break;
	}

	byte points[kMaxCorners][2];
	const uint count = outlineOf(piece->type, piece->picture, piece->turned, _evenMore, points);

	if (!count)
		return;

	piece->solid = true;
	piece->corners = count;

	for (uint i = 0; i < count; i++) {
		piece->outline[i].x = points[i][0];
		piece->outline[i].y = points[i][1];
	}

	// What is left of a bowl keeps the way the whole one faced, and all there
	// is to an outlet is its switch.
	if (piece->type != kPartFishbowl || piece->picture < 11)
		setAngles(piece, count);

	if (piece->type == kPartOutlet)
		piece->corners = 1;
}

void Simulation::tie(Piece *piece) const {
	for (uint slot = 0; slot < 2; slot++) {
		int x, y;

		if (ropePoint(piece->type, piece->picture, piece->turned, piece->upsideDown, slot, x, y)) {
			piece->tieX[slot] = x;
			piece->tieY[slot] = y;
		}
	}
}

/** The nearer of two edges, and never quite level with either. */
static int howFar(int before, int after) {
	return (ABS(after) < ABS(before)) ? MAX(after, 1) : MIN(before, -1);
}

void Simulation::lookAround(Piece *from, int which, int left, int right, int above, int below) {
	from->near = nullptr;

	for (Piece *piece = first(which); piece; piece = after(piece, which)) {
		if (piece == from || piece->gone)
			continue;

		const int before = piece->x + piece->width - from->x;
		const int beyond = piece->x - (from->x + from->width);
		const int over = piece->y + piece->height - from->y;
		const int under = piece->y - (from->y + from->height);

		if (before < left || beyond > right || over < above || under > below)
			continue;

		piece->nearX = howFar(before, beyond);
		piece->nearY = howFar(over, under);
		piece->near = from->near;
		from->near = piece;
	}
}

void Simulation::lookInBox(Piece *from, int which, int left, int right, int top, int bottom) {
	from->near = nullptr;

	for (Piece *piece = first(which); piece; piece = after(piece, which)) {
		if (piece == from || piece->gone)
			continue;

		// Only the pot itself counts of a teapot, and not its steam.
		const int width = piece->type == kPartTeapot ? piece->fullWidth : piece->width;

		if (piece->x < from->x + right && piece->x + width > from->x + left
			&& piece->y < from->y + bottom && piece->y + piece->height > from->y + top) {
			piece->near = from->near;
			from->near = piece;
		}
	}
}

/** Where the fuse of something is, from its corner. */
static void fusePoint(const Piece *piece, int &x, int &y) {
	switch (piece->type) {
	case kPartCannon:
		x = piece->turned ? 62 : 1;
		y = 3;
		break;

	case kPartDynamite:
		x = piece->turned ? 1 : 45;
		y = 15;
		break;

	case kPartCandle:
		x = 15;
		y = 2;
		break;

	default:
		x = 11;
		y = 60;
		break;
	}

	x += piece->x;
	y += piece->y;
}

void Simulation::lookForFuses(Piece *from, int left, int right, int top, int bottom) {
	from->near = nullptr;

	for (Piece *piece = first(kWhichBoth); piece; piece = after(piece, kWhichBoth)) {
		int x, y;

		if (piece == from || piece->gone || !piece->burns)
			continue;

		fusePoint(piece, x, y);

		if (x >= from->x + left && x <= from->x + right && y >= from->y + top && y <= from->y + bottom) {
			piece->near = from->near;
			from->near = piece;
		}
	}
}

void Simulation::lookAlong(Piece *from, const int line[4]) {
	const Line along = {line[0], line[1], line[2], line[3]};

	from->near = nullptr;

	for (Piece *piece = _loose; piece; piece = piece->next) {
		if (piece == from || piece->gone || !piece->solid)
			continue;

		for (uint i = 0; i < piece->corners; i++) {
			const Piece::Corner &a = piece->outline[i];
			const Piece::Corner &b = piece->outline[(i + 1) % piece->corners];
			const int dx = piece->x - from->x;
			const int dy = piece->y - from->y;
			const Line side = {dx + a.x, dy + a.y, dx + b.x, dy + b.y};
			int x, y;

			if (cross(side, along, x, y)) {
				piece->near = from->near;
				from->near = piece;
				break;
			}
		}
	}
}

/** Whether the outlines of two parts cross anywhere. */
static bool outlinesCross(const Piece *a, const Piece *b) {
	if (!a->solid || !b->solid)
		return false;

	for (uint i = 0; i < a->corners; i++) {
		const Piece::Corner &from = a->outline[i];
		const Piece::Corner &to = a->outline[(i + 1) % a->corners];
		Line side = {0, 0, to.x - from.x, to.y - from.y};

		lengthen(side);

		for (uint j = 0; j < b->corners; j++) {
			const Piece::Corner &start = b->outline[j];
			const Piece::Corner &stop = b->outline[(j + 1) % b->corners];
			const int dx = b->x - a->x - from.x;
			const int dy = b->y - a->y - from.y;
			Line other = {dx + start.x, dy + start.y, dx + stop.x, dy + stop.y};
			int x, y;

			lengthen(other);

			if (cross(side, other, x, y) && (x != side.x2 || y != side.y2))
				return true;
		}
	}

	return false;
}

bool Simulation::roomFor(const Piece *piece) {
	for (const Piece *other = first(kWhichBoth); other; other = after(other, kWhichBoth)) {
		if (other == piece || other->gone || passesThrough(piece->type, other->type))
			continue;

		if (other->x < piece->x + piece->width && other->x + other->width > piece->x
			&& other->y < piece->y + piece->height && other->y + other->height > piece->y
			&& outlinesCross(piece, other))
			return false;
	}

	return true;
}

bool Simulation::lastFits(Renderer &renderer, const Level &level, const Common::Array<Part> &parts,
						  bool evenMore) {
	Simulation board;

	board.build(renderer, level, parts, 0, false, evenMore);

	const Piece *held = nullptr;

	for (const Piece *piece = board.first(kWhichBoth); piece; piece = board.after(piece, kWhichBoth)) {
		if (piece->part + 1 == parts.size())
			held = piece;
	}

	if (!held)
		return true;

	for (const Piece *other = board.first(kWhichBoth); other; other = board.after(other, kWhichBoth)) {
		if (other == held || other->gone
			|| board.passesThrough(held->type, other->type)
			|| (held->type == kPartMouse && other->type == kPartCat))
			continue;

		const bool built = !held->loose && !other->loose;
		const int width = built ? held->solidWidth : held->width;
		const int height = built ? held->solidHeight : held->height;
		const int otherWidth = built ? other->solidWidth : other->width;
		const int otherHeight = built ? other->solidHeight : other->height;

		if (other->x < held->x + width && other->x + otherWidth > held->x
			&& other->y < held->y + height && other->y + otherHeight > held->y
			&& (built || outlinesCross(held, other)))
			return false;
	}

	return true;
}

void Simulation::tick() {
	// The game waits for two of these between one step and the next.
	_betweenSteps = !_betweenSteps;

	if (_betweenSteps)
		step();
}

void Simulation::step() {
	_beams.clear();

	for (Piece *piece = _fixed; piece; piece = piece->next)
		piece->done = piece->held = piece->freed = false;

	// See-saws that something landed on go first, the hardest hit in front.
	for (uint i = 0; i < _tipping.size(); i++) {
		if (!_tipping[i].piece->done)
			work(_tipping[i].piece);
	}

	_tipping.clear();

	// Then what turns by itself, the gears, and everything else.
	for (int turn = 0; turn < 3; turn++) {
		for (Piece *piece = _fixed; piece; piece = piece->next) {
			if (piece->gone || piece->done)
				continue;

			if (turn == 0 ? piece->drives : turn == 1 ? piece->type == kPartGear : !piece->drives)
				work(piece);
		}
	}

	for (Piece *piece = _loose; piece; piece = piece->next) {
		if (piece->type == kPartTeapot)
			work(piece);
	}

	for (Piece *piece = _loose; piece; piece = piece->next) {
		if (!piece->gone)
			fall(piece);

		piece->mass = materialOf(piece->type).mass;
		piece->riding = false;
	}

	for (Piece *piece = _loose; piece; piece = piece->next) {
		if (piece->type != kPartBucket)
			move(piece);
	}

	// A bucket is as heavy as what is in it, and takes it along.
	for (Piece *bucket = _loose; bucket; bucket = bucket->next) {
		if (bucket->type != kPartBucket)
			continue;

		findRiders(bucket);
		loadBucket(bucket);
	}

	for (Piece *bucket = _loose; bucket; bucket = bucket->next) {
		if (bucket->type != kPartBucket)
			continue;

		findRiders(bucket);
		move(bucket);
	}

	for (Piece *bucket = _loose; bucket; bucket = bucket->next) {
		if (bucket->type != kPartBucket)
			continue;

		findRiders(bucket);
		carryRiders(bucket);
	}

	// Now that everything is where it is going, see what it ran into there.
	for (Piece *piece = _loose; piece; piece = piece->next) {
		if (piece->gone || piece->knocked)
			continue;

		if ((piece->metFixed || piece->metLoose) && piece->type == kPartMel)
			landMel(piece, piece->hit, piece->hitAngle);

		if (piece->metFixed) {
			if (answerHit(piece)) {
				if (piece->resting && piece->type != kPartMel)
					rest(piece);
				else
					bounce(piece);
			}
		} else if (piece->metLoose && answerHit(piece)) {
			knock(piece);
		}
	}

	noteMoves();
	syncParts();

	if (!_won)
		_won = solved();

	_steps++;
}

void Simulation::noteMoves() {
	for (uint i = 0; i < _ropes.size(); i++)
		_ropes[i]->noted = false;

	for (Piece *piece = first(kWhichBoth); piece; piece = after(piece, kWhichBoth)) {
		if (piece->gone)
			continue;

		const bool moved = piece->x != piece->earlierX || piece->y != piece->earlierY
			|| piece->picture != piece->earlierPicture;
		const bool turned = piece->x != piece->lastX || piece->y != piece->lastY
			|| piece->picture != piece->lastPicture;

		for (int slot = 0; slot < 2 && (moved || turned); slot++) {
			RunningRope *const rope = piece->rope[slot];

			if (!rope || rope->noted)
				continue;

			rope->noted = true;

			if (moved) {
				noteEnds(rope);
				continue;
			}

			// Back where it was the step before last, and so is its rope.
			for (int end = 0; end < 2; end++) {
				rope->x[end] = rope->earlierX[end];
				rope->y[end] = rope->earlierY[end];
			}
		}
	}

	for (Piece *piece = first(kWhichBoth); piece; piece = after(piece, kWhichBoth)) {
		piece->earlierX = piece->lastX;
		piece->earlierY = piece->lastY;
		piece->lastX = piece->x;
		piece->lastY = piece->y;
		piece->earlierPicture = piece->lastPicture;
		piece->lastPicture = piece->picture;
	}

	for (uint i = 0; i < _ropes.size(); i++) {
		RunningRope &rope = *_ropes[i];

		for (int end = 0; end < 2; end++) {
			rope.earlierX[end] = rope.lastX[end];
			rope.earlierY[end] = rope.lastY[end];
			rope.lastX[end] = rope.x[end];
			rope.lastY[end] = rope.y[end];
		}
	}
}

void Simulation::work(Piece *piece) {
	switch (piece->type) {
	case kPartCredit:
		// One of them is put right when something knocks it.
		if (piece->picture == 1 && piece->vx) {
			piece->picture = 3;
			place(piece);
			buildOutline(piece);
			requestSound(kSoundSpring);
		}
		break;
	case kPartTeeter:
		workTeeter(piece);
		break;
	case kPartBalloon:
		workBalloon(piece);
		break;
	case kPartConveyor:
		workConveyor(piece);
		break;
	case kPartMouseCage:
		workMouseCage(piece);
		break;
	case kPartCat:
		workCat(piece);
		break;
	case kPartJackInTheBox:
		workJack(piece);
		break;
	case kPartGear:
		workGear(piece);
		break;
	case kPartFishbowl:
		workFishbowl(piece);
		break;
	case kPartBellows:
		workBellows(piece);
		break;
	case kPartCannon:
		workCannon(piece);
		break;
	case kPartDynamite:
		workDynamite(piece);
		break;
	case kPartBullet:
		workBullet(piece);
		break;
	case kPartOutlet:
		piece->done = true;
		power(piece);
		break;
	case kPartPlunger:
		workPlunger(piece);
		break;
	case kPartFan:
		workFan(piece);
		break;
	case kPartFlashlight:
		workFlashlight(piece);
		break;
	case kPartGenerator:
		workGenerator(piece);
		break;
	case kPartPistol:
		workPistol(piece);
		break;
	case kPartBulb:
		workBulb(piece);
		break;
	case kPartMagnifier:
		workMagnifier(piece);
		break;
	case kPartMonkey:
		workMonkey(piece);
		break;
	case kPartBoxingGlove:
		workGlove(piece);
		break;
	case kPartRocket:
		workRocket(piece);
		break;
	case kPartScissors:
		workScissors(piece);
		break;
	case kPartSolarPanel:
		workSolarPanel(piece);
		break;
	case kPartTrampoline:
		workTrampoline(piece);
		break;
	case kPartWindmill:
		workWindmill(piece);
		break;
	case kPartExplosion:
		workExplosion(piece);
		break;
	case kPartMouse:
		workMouse(piece);
		break;
	case kPartCandle:
		workCandle(piece);
		break;
	case kPartMotor:
		workMotor(piece);
		break;
	case kPartVacuum:
		workVacuum(piece);
		break;
	case kPartMel:
		workMel(piece);
		break;
	case kPartMelHouse:
		workMelHouse(piece);
		break;
	case kPartAlligator:
		workAlligator(piece);
		break;
	case kPartTeapot:
		workTeapot(piece);
		break;
	case kPartBumper:
		workBumper(piece);
		break;
	default:
		return;
	}

	tie(piece);
}

/**
 * Push something along, up to the speed it is being pushed at.
 *
 * To the right and down it gathers speed. To the left and up the original
 * has the sign of the limit wrong, so there it is at full speed at once,
 * unless it was coming the other way much too fast to be turned round.
 */
static void carry(int &speed, int push) {
	speed += push;

	if (push > 0)
		speed = MIN(speed, push);
	else if (push < 0 && speed < -push)
		speed = push;
}

bool Simulation::answerHit(Piece *mover) {
	Piece *const other = mover->hit;
	const int side = mover->hitSide;
	const bool balloon = mover->type == kPartBalloon;

	switch (other->type) {
	case kPartTeeter:
		return hitTeeter(mover, other);

	case kPartBalloon:
		if (mover->type == kPartBullet)
			other->run = 1;
		return true;

	case kPartConveyor:
		if (other->run) {
			const bool top = side == 0 || (_evenMore && ABS<int>(mover->hitAngle) <= 0x800);

			if (top || side == 2)
				carry(mover->vx, ((other->run > 0) == top) ? 0x1000 : -0x1000);
		}
		return true;

	case kPartMouseCage:
		startCage(other);
		return true;

	case kPartCat:
		scareCat(other);
		return true;

	case kPartGear:
		return hitGear(mover, other);

	case kPartFishbowl:
		if (other->picture >= 11)
			return true;

		breakBowl(other);
		return false;

	case kPartBellows:
		if (other->turned ? (side == 1 || side == 3) : (side == 0 || side == 4))
			other->run = 1;
		return true;

	case kPartBucket: {
		const int middle = mover->lastX + mover->width / 2 - other->lastX;

		return middle <= 4 || middle >= 0x20 || mover->vy <= 0;
	}

	case kPartDynamite:
		if (mover->type == kPartBullet)
			explode(other);
		return true;

	case kPartBullet:
		if (balloon)
			mover->run = 1;
		else if (mover->type == kPartDynamite)
			explode(mover);
		return true;

	case kPartOutlet:
		return hitOutlet(mover, other);

	case kPartPlunger:
		if (side == 0 || (mover->vy > 0 && wrap(mover->hitAngle + 0x800) < 0x1000
						  && mover->y + mover->fullHeight < other->y + 12))
			other->run = 1;
		return true;

	case kPartFlashlight:
		if (mover->hitAngle == 0)
			other->run = 1;
		return true;

	case kPartMonkey:
		if (!other->counter && side < 3) {
			other->counter = 0x1c;
			other->run = 0;
			other->picture = other->picture ? 9 : 5;
		}
		return true;

	case kPartBoxingGlove:
		if (side == 2)
			other->run = 1;
		return true;

	case kPartScissors:
		if (other->turned ? (side == 1 || side == 2 || side == 4 || side == 5)
						  : (side == 0 || side == 1 || side == 5 || side == 6))
			other->run = 1;
		else if (balloon && side == (other->turned ? 7 : 3))
			mover->run = 1;
		return true;

	case kPartTrampoline:
		return hitTrampoline(mover, other);

	case kPartVacuum:
		if (!other->run || (side != 5 && mover->hitAngle != wrap(0x8000)))
			return true;

		swallow(mover);
		return false;

	case kPartNail:
		// Sharp at its point and down both of its sides.
		if (balloon && (mover->hitAngle == 0x5e00 || mover->hitAngle == wrap(0x8000)
						|| mover->hitAngle == wrap(0x9c90)))
			mover->run = 1;
		return true;

	case kPartMel:
		landMel(other, mover, mover->hitAngle);
		return true;

	case kPartAlligator:
		return hitAlligator(mover, other);

	case kPartBumper:
		other->home = true;
		other->run = 1;
		throwOff(mover, angleBetween(other, mover), 0x1c00);
		return false;

	default:
		return true;
	}
}

bool Simulation::hitTeeter(Piece *mover, Piece *teeter) {
	int run = 0;

	if (teeter->held)
		return true;

	if (mover->hitSide == 0) {
		const int across = mover->middleX() - teeter->x;

		run = (across >= 0x2c) ? 1 : (across <= 0x24) ? -1 : 0;
	} else if (mover->hitSide == 2) {
		run = -1;
	} else if (mover->hitSide == 6) {
		run = 1;
	}

	if (!run || teeter->picture == ((run > 0) ? kTeeterRightDown : kTeeterLeftDown))
		return true;

	if (!queueTipping(teeter, mover->force))
		return true;

	teeter->run = run;
	teeter->force = mover->force;
	mover->hit = nullptr;
	return false;
}

bool Simulation::hitGear(Piece *mover, Piece *gear) {
	static const int aside[8] = {2, 1, 0, -1, -2, -1, 0, 1};
	static const int down[8] = {0, 1, 2, 1, 0, -1, -2, -1};
	int turned = gear->picture - gear->lastPicture;

	if (turned > 1)
		turned = -1;
	else if (turned < -1)
		turned = 1;

	if (!turned)
		return true;

	if (mover->type == kPartBalloon) {
		mover->run = 1;
		return true;
	}

	const int side = (turned > 0) ? mover->hitSide : ((mover->hitSide + 4) & 7);

	if (side < 8) {
		carry(mover->vx, aside[side] * kGearSpeed / 2);
		carry(mover->vy, down[side] * kGearSpeed / 2);
	}

	return true;
}

void Simulation::flipSwitch(Piece *outlet) {
	outlet->picture ^= 4;
	buildOutline(outlet);
	requestSound(kSoundSwitch);
	outlet->run = outlet->picture != outlet->restPicture;
}

bool Simulation::hitOutlet(Piece *mover, Piece *outlet) {
	const bool below = wrap(mover->hitAngle + 0x4000) < 0;

	if ((outlet->picture >= 4) == below)
		flipSwitch(outlet);
	else
		outlet->run = outlet->picture != outlet->restPicture;

	if (mover->type == kPartBullet)
		mover->vx--;

	return false;
}

bool Simulation::hitTrampoline(Piece *mover, Piece *trampoline) {
	const bool mel = mover->type == kPartMel;

	if (mover->hitSide)
		return true;

	if (ABS(mover->x + (mel ? bodyWidth(mover->type, mover->fullWidth) : mover->width) / 2 - trampoline->middleX()) > 14) {
		if (mel) {
			mover->vy = 0;

			if (mover->picture >= kMelFalls && mover->picture < kMelLands)
				mover->picture = kMelLands;

			place(mover);
		}

		return true;
	}

	trampoline->run = 1;

	if (ABS(mover->vx) >= 0x400)
		mover->vx >>= 1;

	mover->hit = nullptr;
	mover->resting = false;
	setDown(mover, mover->y);

	if (trampoline->picture == 3) {
		mover->vy = -ABS(mover->vy) - 0x400;
		limitSpeed(mover);
	}

	return false;
}

void Simulation::power(Piece *piece) {
	for (int i = 0; i < 2; i++) {
		if (piece->plug[i])
			piece->plug[i]->run = piece->run;
	}
}

void Simulation::turnBelt(Piece *piece, int run) {
	if (piece->belt && !piece->belt->drives)
		piece->belt->run = run;
}

bool Simulation::geared(const Piece *piece) const {
	return piece->belt && piece->belt->type == kPartGear
		&& piece->belt->lastPicture == piece->belt->earlierPicture;
}

void Simulation::startCage(Piece *cage) {
	if (!cage->run)
		requestSound(kSoundMouse);

	cage->run = cage->turned ? -1 : 1;
	cage->counter = kMortRuns;
}

void Simulation::startMonkey(Piece *monkey) {
	requestSound(kSoundBike);
	monkey->run = monkey->turned ? -1 : 1;
}

void Simulation::breakBowl(Piece *bowl) {
	if (bowl->picture >= 11)
		return;

	bowl->picture = 11;
	place(bowl);
	buildOutline(bowl);
	requestSound(kSoundGlass);
}

Piece *Simulation::addExplosion(int x, int y) {
	Piece *const piece = newPiece(kPartExplosion);

	piece->x = piece->lastX = piece->earlierX = x;
	piece->y = piece->lastY = piece->earlierY = y;
	requestSound(kSoundExplode);
	addPart(piece);
	return piece;
}

void Simulation::explode(Piece *dynamite) {
	dynamite->picture = 5;
	dynamite->gone = true;
	addExplosion(dynamite->x - 15, dynamite->y - 19);
}

void Simulation::scareCat(Piece *cat) {
	if (cat->picture)
		return;

	cat->picture = 1;
	cat->counter = 0;
	place(cat);
	requestSound(kSoundCat);
}

void Simulation::singe(Piece *from, int left, int right, int top, int bottom) {
	// A flame lights what is held in it, and is not good for animals.
	lookForFuses(from, left, right, top, bottom);

	for (Piece *piece = from->near; piece; piece = piece->near) {
		if (!piece->run)
			piece->run = 1;
	}

	if (!(from->picture & 1))
		return;

	lookInBox(from, kWhichLoose, left, right, top, bottom);

	for (Piece *piece = from->near; piece; piece = piece->near) {
		if (piece->type == kPartBalloon || piece->type == kPartTeapot)
			piece->run = 1;
		else if (piece->type == kPartCat)
			scareCat(piece);
	}
}

void Simulation::blow(Piece *from, int strength) {
	const bool fan = from->type == kPartFan;
	const int reach = fan ? 0x100 : 0x80;

	lookAround(from, kWhichBoth, from->turned ? -reach : 0, from->turned ? 0 : reach, -10, 0);

	for (Piece *piece = from->near; piece; piece = piece->near) {
		if (piece->loose) {
			const int push = ((0x100 - ABS(piece->nearX)) * strength) >> 8;

			piece->vx += push / materialOf(piece->type).mass;
			limitSpeed(piece);

			if (piece->type == kPartCandle)
				piece->heat = piece->run = piece->picture = 0;
		} else if (piece->type == kPartWindmill && (!fan || ABS(piece->nearX) < 0xc8)) {
			piece->run = 1;
			piece->heat = kWindmillTurns;
		}
	}
}

void Simulation::tripUnder(Piece *teeter, bool down, int across) {
	for (Piece *piece = teeter->near; piece; piece = piece->near) {
		const int at = teeter->x + across - piece->x;
		int from, to;

		switch (piece->type) {
		case kPartMouseCage:
			startCage(piece);
			continue;

		case kPartFishbowl:
			breakBowl(piece);
			continue;

		case kPartBellows:
			from = piece->turned ? 0x36 : 0;
			to = piece->turned ? 0x3c : 8;
			break;

		case kPartPlunger:
			from = piece->turned ? 0 : 0x67;
			to = piece->turned ? 0x1f : 0x87;
			break;

		case kPartFlashlight:
			from = piece->turned ? 0xd : 5;
			to = piece->turned ? 0x18 : 0x10;
			break;

		case kPartScissors:
			from = piece->turned ? 0x19 : 0;
			to = piece->turned ? 0x25 : 0xc;
			break;

		default:
			continue;
		}

		if (!down && (piece->type == kPartPlunger || piece->type == kPartFlashlight))
			continue;

		if (at >= from && at <= to)
			piece->run = 1;
	}
}

void Simulation::tipTeeter(Piece *piece) {
	piece->done = true;

	// Whatever is tied to it has to let it go, and then go along.
	if (!piece->freed) {
		const int mass = materialOf(piece->type).mass;

		if (teeterHeld(nullptr, piece, kRopeTrying, mass, piece->force)) {
			piece->held = true;
			return;
		}

		teeterHeld(nullptr, piece, 0, mass, piece->force);
	}

	piece->picture += piece->run;

	if (piece->picture == piece->lastPicture)
		return;

	buildOutline(piece);

	if (piece->lastPicture != kTeeterLevel)
		requestSound(kSoundTeeter);

	place(piece);
	lookAlong(piece, kTeeterPlank[CLIP(piece->picture, 0, 2)]);

	// Whatever the plank has swung into is sent on its way: up on the end
	// that rises and down on the end that drops, and outwards.
	for (Piece *thrown = piece->near; thrown; thrown = thrown->near) {
		const int speed = throwFor(kTeeterThrows, thrown->type);
		const bool left = thrown->middleX() < piece->middleX();

		thrown->vx = left ? -(speed >> 2) : (speed >> 2);
		thrown->vy = (left == (piece->run < 0)) ? speed : -speed;

		// Put it on its own side of the plank.
		const int lift = (thrown->vy < 0) ? -kTeeterLift : kTeeterLift;

		thrown->lastY = thrown->y + lift;
		findContact(thrown);
		thrown->lastY = thrown->y - lift;
		piece->gone = true;
		findContact(thrown);
		piece->gone = false;
		thrown->lastY = thrown->y;
		thrown->fineY = (thrown->vy < 0) ? thrown->y * kFraction : (thrown->y + 1) * kFraction - 1;
	}
}

void Simulation::workTeeter(Piece *piece) {
	if (piece->run) {
		tipTeeter(piece);
		piece->run = 0;
		piece->force = 0;
	}

	if (piece->lastPicture == kTeeterLeftDown && piece->earlierPicture != kTeeterLeftDown) {
		lookInBox(piece, kWhichFixed, 0x4a, 0x4f, -2, 2);
		tripUnder(piece, false, kTeeterFar);
		lookInBox(piece, kWhichFixed, 0, 6, 0x20, 0x24);
		tripUnder(piece, true, 0);
	} else if (piece->lastPicture == kTeeterRightDown && piece->earlierPicture != kTeeterRightDown) {
		lookInBox(piece, kWhichFixed, 0x4a, 0x4f, 0x20, 0x24);
		tripUnder(piece, true, kTeeterFar);
		lookInBox(piece, kWhichFixed, 0, 6, -2, 2);
		tripUnder(piece, false, 0);
	}
}

void Simulation::workBalloon(Piece *piece) {
	if (!piece->run)
		return;

	piece->done = true;

	if (piece->picture == 6) {
		piece->gone = true;
		return;
	}

	if (piece->run == 1 && piece->rope[0]) {
		// The end of its rope is left hanging where it was.
		RunningRope *const rope = piece->rope[0];
		Piece *const end = newPiece(kPartLooseEnd);
		const int at = (rope->end[0] == piece) ? 0 : 1;
		Piece *const next = piece->link[0];

		end->rope[0] = rope;
		end->link[0] = next;

		if (next) {
			for (int i = 0; i < 2; i++) {
				if (next->link[i] == piece) {
					next->link[i] = end;
					break;
				}
			}
		}

		rope->end[at] = end;
		rope->slot[at] = 0;
		setAcross(end, rope->x[at]);
		setDown(end, rope->y[at]);
		addPart(end);
		piece->rope[0] = nullptr;
		piece->link[0] = nullptr;
	}

	if (!piece->picture)
		requestSound(kSoundPop);

	piece->picture++;
	place(piece);
}

void Simulation::workConveyor(Piece *piece) {
	if (!piece->run)
		return;

	if (geared(piece)) {
		piece->run = 0;
		return;
	}

	if (piece->picture == piece->lastPicture)
		requestSound(kSoundConveyor);

	if (piece->run > 0)
		piece->picture += ((piece->picture + 1) % 7) ? 1 : -6;
	else
		piece->picture += (piece->picture % 7) ? -1 : 6;
}

void Simulation::workMouseCage(Piece *piece) {
	if (!piece->run) {
		lookAround(piece, kWhichLoose, -0x10, 0x10, 0, 0);

		for (const Piece *other = piece->near; other; other = other->near) {
			if (other->type != kPartCat)
				continue;

			// In the first game a cat keeps him running for good.
			if (_evenMore)
				startCage(piece);
			else
				piece->run = 1;

			break;
		}
	}

	turnBelt(piece, piece->run);

	if (piece->run) {
		piece->picture ^= 1;

		if (!--piece->counter)
			piece->run = 0;
	}
}

void Simulation::workCat(Piece *piece) {
	const int stride = piece->turned ? 0x20 : -0x20;

	if (piece->upsideDown) {
		if (piece->metFixed) {
			piece->upsideDown = false;
			piece->picture = 0;
			place(piece);
		}

		return;
	}

	if (ABS(piece->y - piece->earlierY) > 1 && piece->picture < 2) {
		if (piece->counter > 4) {
			piece->upsideDown = true;
			piece->picture = 1;
			piece->counter = 0;
			place(piece);
		} else {
			piece->counter++;
		}

		return;
	}

	if (piece->picture == 1) {
		if (++piece->counter > 12) {
			piece->counter = 0;
			piece->x += stride;

			place(piece);

			if (!roomFor(piece)) {
				piece->x -= 2 * stride;
				place(piece);

				if (!roomFor(piece)) {
					piece->x += stride;
					piece->picture = 0;
				} else {
					piece->picture = 2;
					piece->turned = !piece->turned;
					buildOutline(piece);
				}
			} else {
				piece->picture = 2;
			}

			piece->fineX = piece->x * kFraction;
		}
	} else {
		const bool walking = piece->picture != 0;

		if (walking && ++piece->picture == 10)
			piece->picture = 0;

		if (!piece->picture || (_evenMore && piece->picture >= 8)) {
			lookAround(piece, kWhichBoth, piece->turned ? 0 : -0xf0, piece->turned ? 0xf0 : 0, 0, 0);

			for (Piece *seen = piece->near; seen; seen = seen->near) {
				int range = -1;

				if (seen->type == kPartMouse) {
					const int dx = seen->x - piece->x + 0x10;
					const int dy = seen->y - piece->y;

					if (dx > 0 && dx < 0x38 && dy > 0 && dy < 0x28) {
						seen->gone = seen->eaten = true;
						piece->home = true;
						requestSound(kSoundMouse);
					} else {
						range = walking ? 0xc0 : 0x80;
					}
				} else if (seen->type == kPartFishbowl) {
					range = (seen->picture >= 11) ? 0x124 : 0x60;
				}

				if (ABS(seen->nearX) >= range || piece->picture)
					continue;

				piece->counter = 0;
				piece->x += stride;
				place(piece);

				if (!roomFor(piece)) {
					piece->x -= stride;
					piece->picture = 0;
				} else {
					piece->picture = 2;
				}

				piece->fineX = piece->x * kFraction;
				break;
			}
		}
	}

	if (piece->picture != piece->lastPicture)
		place(piece);
}

void Simulation::punchAbove(Piece *piece, int middle) {
	const int at = middle - piece->x;
	const bool turned = piece->turned;

	switch (piece->type) {
	case kPartTeeter:
		if (piece->picture == kTeeterLeftDown)
			piece->run = (at < 0x24) ? 1 : piece->run;
		else if (piece->picture == kTeeterLevel)
			piece->run = (at < 0x28) ? 1 : -1;
		else
			piece->run = (at > 0x2c) ? -1 : piece->run;
		break;

	case kPartMouseCage:
		startCage(piece);
		break;

	case kPartFishbowl:
		breakBowl(piece);
		break;

	case kPartBellows:
		if (!piece->picture && (turned ? at > 0xc : at < 0x2c))
			piece->run = 1;
		break;

	case kPartOutlet:
		if (piece->picture >= 4 && at > -2 && at < 0x14)
			flipSwitch(piece);
		break;

	case kPartScissors:
		if (!piece->picture && (turned ? at > 0x12 : at < 0x18))
			piece->run = 1;
		break;

	default:
		break;
	}
}

void Simulation::workJack(Piece *piece) {
	if (piece->picture > 7) {
		if (piece->picture != 18)
			piece->picture++;
	} else if (piece->run) {
		piece->picture += piece->turned ? -piece->run : piece->run;

		if (piece->picture == 8 || piece->picture == -1) {
			piece->picture = (piece->picture == 8) ? 0 : 7;

			// It only takes so much winding.
			if (++piece->counter == 6) {
				requestSound(kSoundSpring);
				piece->picture = 8;
			}
		}
	}

	if (piece->picture != piece->lastPicture)
		place(piece);

	if (piece->picture < 8 || piece->picture > 10)
		return;

	static const int reach[3] = {-21, -34, -59};
	const int middle = piece->middleX();

	lookInBox(piece, kWhichBoth, 0, 0x1f, reach[piece->picture - 8], 0);

	for (Piece *other = piece->near; other; other = other->near) {
		if (other->loose) {
			const int speed = throwFor(kBlastThrows, other->type);

			other->vx = piece->turned ? speed : -speed;
			other->vy = -speed;
		} else {
			punchAbove(other, middle);
		}
	}
}

bool Simulation::turnGears(Piece *from, Piece *piece, bool same, bool jammed) {
	if (piece->run) {
		if ((piece->run == from->run) != same)
			jammed = true;
	} else {
		piece->run = same ? from->run : -from->run;
	}

	if (piece->type != kPartGear || piece->done)
		return jammed;

	piece->done = true;

	for (int i = 0; i < 5; i++) {
		Piece *const next = (i < 4) ? piece->link[i] : piece->belt;

		if (next && !next->drives)
			jammed = turnGears(piece, next, i == 4, jammed);
	}

	return jammed;
}

void Simulation::moveGears(Piece *piece, bool jammed) {
	piece->picture += piece->run;

	if (piece->picture == -1)
		piece->picture = 3;
	else if (piece->picture == 4)
		piece->picture = 0;

	piece->run = 0;

	for (int i = 0; i < 5; i++) {
		Piece *const next = (i < 4) ? piece->link[i] : piece->belt;

		if (!next || !next->run || next->drives)
			continue;

		if (jammed)
			next->run = 0;

		if (next->type == kPartGear)
			moveGears(next, jammed);
	}
}

void Simulation::workGear(Piece *piece) {
	bool jammed = false;

	if (!piece->run)
		return;

	piece->done = true;

	for (int i = 0; i < 4; i++) {
		if (piece->link[i])
			jammed = turnGears(piece, piece->link[i], false, jammed);
	}

	if (jammed)
		piece->run = 0;

	moveGears(piece, jammed);
}

void Simulation::workFishbowl(Piece *piece) {
	// The fish goes round and round, and then flaps about.
	if (piece->heat < 20)
		piece->picture++;

	if (piece->picture > 22) {
		piece->picture = 14;
		piece->heat++;
	} else if (piece->picture == 11) {
		piece->picture = 0;
	}

	if (piece->picture != piece->lastPicture)
		place(piece);
}

void Simulation::workBellows(Piece *piece) {
	piece->done = true;

	if (piece->run == 1) {
		if (piece->picture != 2) {
			piece->picture++;
			blow(piece, piece->turned ? -0x800 : 0x800);
		}
	} else if (piece->run == -1 && piece->picture) {
		piece->picture--;
	}

	if (piece->picture == piece->lastPicture)
		return;

	buildOutline(piece);

	if (piece->lastPicture != 1)
		requestSound(kSoundTeeter);

	place(piece);
}

void Simulation::shoot(Piece *from, uint16 type, int x, int y, int backX, int backY, int vy) {
	Piece *const shot = newPiece(type);

	shot->turned = type == kPartBullet && from->turned;
	setAcross(shot, x);
	shot->lastX = shot->earlierX = x + backX;
	shot->y = y;
	shot->lastY = shot->earlierY = y + backY;
	setDown(shot, shot->y);
	shot->vx = from->turned ? -kShotSpeed : kShotSpeed;
	shot->vy = vy;
	limitSpeed(shot);
	addPart(shot);
}

void Simulation::workCannon(Piece *piece) {
	if (!piece->run && piece->heat > kCatchesFire)
		piece->run = 1;

	if (!piece->run || piece->picture == 11)
		return;

	if (piece->picture == 7) {
		if (++piece->heat > 3)
			piece->picture++;
	} else {
		piece->picture++;
	}

	if (piece->picture == 8 && piece->lastPicture != 8)
		requestSound(kSoundCannon);

	if (piece->picture == 9) {
		if (piece->turned)
			shoot(piece, kPartCannonball, piece->x - 0x30, piece->y - 7, 0x18, 8, -0x1000);
		else
			shoot(piece, kPartCannonball, piece->x + 0x61, piece->y - 7, -0x18, 8, -0x1000);
	}

	place(piece);
}

void Simulation::workDynamite(Piece *piece) {
	if (piece->heat > kCatchesFire)
		piece->run = 1;

	if (!piece->run)
		return;

	if (piece->picture == 5) {
		explode(piece);
		return;
	}

	piece->picture++;
	place(piece);
}

void Simulation::workBullet(Piece *piece) {
	if (piece->picture == 2) {
		piece->gone = true;
	} else if (piece->picture == 1) {
		piece->picture = 2;
		place(piece);
	} else if (ABS(piece->vx) != kShotSpeed) {
		piece->corners = 0;
		piece->picture = 1;
		requestSound(kSoundGunshot);
		place(piece);
	}
}

void Simulation::workPlunger(Piece *piece) {
	if (!piece->run)
		return;

	if (piece->picture == 1)
		addExplosion(piece->x - 0x10 + (piece->turned ? 0x60 : 0), piece->y);

	if (piece->picture < 2) {
		piece->picture++;
		place(piece);
		buildOutline(piece);
	}
}

void Simulation::workFan(Piece *piece) {
	if (!piece->run)
		return;

	if (piece->picture == piece->lastPicture)
		requestSound(kSoundFan);

	piece->picture = (piece->picture + 1) & 3;
	blow(piece, piece->turned ? -0x1000 : 0x1000);
}

void Simulation::workFlashlight(Piece *piece) {
	if (!piece->run || piece->picture)
		return;

	piece->picture = 1;
	place(piece);
	requestSound(kSoundSwitch);
}

void Simulation::workGenerator(Piece *piece) {
	if (piece->run && geared(piece))
		piece->run = 0;

	if (piece->run) {
		if (piece->run > 0)
			piece->picture += ((piece->picture & 3) == 3) ? -3 : 1;
		else
			piece->picture += (piece->picture & 3) ? -1 : 3;

		requestSound(kSoundMotor);
		place(piece);
	}

	power(piece);
}

void Simulation::workPistol(Piece *piece) {
	if (!piece->run || piece->picture == 6)
		return;

	piece->picture++;
	place(piece);

	if (piece->picture == 2)
		requestSound(kSoundGunshot);

	if (piece->picture == 3) {
		if (piece->turned)
			shoot(piece, kPartBullet, piece->x - 0x20, piece->y + 3, 0x18, 0, 0);
		else
			shoot(piece, kPartBullet, piece->x + 0x24, piece->y + 3, -0x18, 0, 0);
	}
}

void Simulation::workBulb(Piece *piece) {
	if (!piece->run || (piece->picture & 1))
		return;

	piece->picture++;
	place(piece);
}

void Simulation::workMagnifier(Piece *piece) {
	const int edge = piece->x + (piece->turned ? 0 : piece->width);
	const int middle = piece->y + kGlassMiddle;
	int nearest = kNowhereNear;
	Piece *target = nullptr;
	bool lit = false;
	bool kept = false;

	lookAround(piece, kWhichBoth, -kGlassReach, kGlassReach, 0, 0);

	for (Piece *other = piece->near; other && !(lit && kept); other = other->near) {
		const bool ahead = piece->turned ? (other->nearX < 0) : (other->nearX > 0);
		const bool light = other->type == kPartBulb || other->type == kPartFlashlight
			|| other->type == kPartCandle;

		if (light && other->picture && !ahead) {
			lit = !(other->type == kPartFlashlight && other->turned != piece->turned)
				&& !(other->type == kPartBulb && other->picture == 2);
		} else if (other->burns && !other->picture && !kept && ahead) {
			int x, y;

			fusePoint(other, x, y);

			const int across = ABS(edge - x);

			if (across >= kGlassFocus || ABS(middle - y) > across)
				continue;

			// It stays on what it was already heating.
			kept = other == piece->target;

			if (kept || ABS(other->nearX) < nearest) {
				target = other;
				nearest = ABS(other->nearX);
			}
		}
	}

	piece->target = lit ? target : nullptr;

	if (piece->target) {
		int x, y;

		fusePoint(target, x, y);
		target->heat++;
		_beams.push_back(Beam(x + _originX, y + _originY,
							  piece->x + (piece->turned ? -1 : 15) + _originX,
							  piece->y + 6 + _originY, piece->y + 16 + _originY));
	}
}

void Simulation::workMonkey(Piece *piece) {
	turnBelt(piece, piece->run);

	if (piece->counter) {
		if (!--piece->counter) {
			if (piece->picture > 8) {
				startMonkey(piece);
				piece->picture = 1;
			} else {
				piece->picture = 0;
			}
		} else {
			// Knocked silly for a while.
			piece->picture++;

			if (piece->picture == 9)
				piece->picture = 5;
			else if (piece->picture == 13)
				piece->picture = 9;
		}

		place(piece);
	} else if (piece->run) {
		piece->picture = (piece->picture >= 4) ? 1 : piece->picture + 1;
		place(piece);
	}
}

void Simulation::workGlove(Piece *piece) {
	if (!piece->run || piece->picture >= 9)
		return;

	if (!piece->picture)
		requestSound(kSoundSpring);

	piece->picture++;
	buildOutline(piece);
	place(piece);

	if (piece->picture != 2 && piece->picture != 3)
		return;

	static const int reach[2][2] = {{-32, -82}, {80, 130}};
	const int far = reach[piece->turned ? 1 : 0][piece->picture - 2];

	lookInBox(piece, kWhichBoth, piece->turned ? 0x30 : far, piece->turned ? far : 0, 0, 0x1f);

	for (Piece *other = piece->near; other; other = other->near) {
		if (other->loose || other->type == kPartFishbowl || other->type == kPartMouseCage)
			other->punched = true;

		if (other->loose) {
			const int speed = throwFor(kPunchThrows, other->type);

			other->vx = piece->turned ? speed : -speed;
		} else if (other->type == kPartFishbowl) {
			breakBowl(other);
		} else if (other->type == kPartMouseCage) {
			startCage(other);
		}
	}
}

void Simulation::workRocket(Piece *piece) {
	// One that is standing by can lie still in the later game.
	if (!_evenMore)
		piece->hit = nullptr;

	if (!piece->run && piece->heat > kCatchesFire)
		piece->run = 1;

	if (!piece->run)
		return;

	if (++piece->picture == 10)
		piece->picture = 7;

	if (piece->picture == 6)
		requestSound(kSoundRocket);

	if (piece->picture >= 7) {
		piece->hit = nullptr;
		piece->vy -= 0x400;
		limitSpeed(piece);
	}

	place(piece);

	if (piece->picture >= 7)
		singe(piece, -4, 0x12, 0x30, 0x51);
}

void Simulation::workCandle(Piece *piece) {
	if (!piece->run && piece->heat > kCatchesFire)
		piece->run = 1;

	if (!piece->run)
		return;

	piece->picture = (piece->picture == 5) ? 1 : piece->picture + 1;
	place(piece);
	singe(piece, 9, 0x12, -10, 5);
}

void Simulation::cutRopes(Piece *scissors) {
	const Line blade = {scissors->turned ? 0 : 22, 15, scissors->turned ? 16 : 39, 15};

	for (uint i = 0, count = _ropes.size(); i < count; i++) {
		RunningRope *const rope = _ropes[i];
		Piece *const start = rope->end[0];
		Piece *from = start;
		Piece *to = start->link[rope->slot[0]];
		int fromX = start->drawX + start->tieX[rope->slot[0]] - scissors->x;
		int fromY = start->drawY + start->tieY[rope->slot[0]] - scissors->y;

		// Along the rope, from pulley to pulley, until it runs between the blades.
		for (uint guard = 0; to && guard < _pieces.size(); guard++) {
			const bool last = to == rope->end[1];
			const int side = last ? rope->slot[1] : 0;
			const Line run = {fromX, fromY, to->drawX + to->tieX[side] - scissors->x,
							  to->drawY + to->tieY[side] - scissors->y};
			int x, y;

			if (cross(run, blade, x, y)) {
				RunningRope *const rest = new RunningRope();
				Piece *const ends[2] = {newPiece(kPartLooseEnd), newPiece(kPartLooseEnd)};
				Piece *const beyond = rope->end[1];

				_ropes.push_back(rest);

				for (int k = 0; k < 2; k++) {
					ends[k]->x = ends[k]->lastX = ends[k]->earlierX = x + scissors->x;
					ends[k]->y = ends[k]->lastY = ends[k]->earlierY = y + scissors->y;
					setAcross(ends[k], ends[k]->x);
					setDown(ends[k], ends[k]->y);
					addPart(ends[k]);
				}

				ends[0]->rope[0] = rope;
				ends[0]->link[0] = from;
				ends[1]->rope[0] = rest;
				ends[1]->link[0] = to;

				rest->end[0] = ends[1];
				rest->end[1] = beyond;
				rest->slot[1] = rope->slot[1];
				beyond->rope[rope->slot[1]] = rest;

				// Pulleys name what is before them second and after them first.
				from->link[from == start ? rope->slot[0] : 0] = ends[0];
				to->link[last ? rope->slot[1] : 1] = ends[1];
				rope->end[1] = ends[0];
				rope->slot[1] = 0;

				for (Piece *pulley = to; pulley && pulley != beyond && pulley->type == kPartPulley;
					 pulley = pulley->link[0])
					pulley->rope[0] = rest;

				tieLengths(rope);
				tieLengths(rest);

				for (int end = 0; end < 2; end++) {
					rope->lastX[end] = rope->earlierX[end] = rope->x[end];
					rope->lastY[end] = rope->earlierY[end] = rope->y[end];
					rest->lastX[end] = rest->earlierX[end] = rest->x[end];
					rest->lastY[end] = rest->earlierY[end] = rest->y[end];
				}

				break;
			}

			if (last)
				break;

			fromX = to->drawX + to->tieX[1] - scissors->x;
			fromY = to->drawY + to->tieY[1] - scissors->y;
			from = to;
			to = to->link[0];
		}
	}
}

void Simulation::workScissors(Piece *piece) {
	if (!piece->run || piece->picture)
		return;

	cutRopes(piece);
	piece->picture++;
	buildOutline(piece);
	place(piece);
	requestSound(kSoundShears);
}

void Simulation::workSolarPanel(Piece *piece) {
	piece->done = true;

	// It only looks up every so often.
	if ((_steps & 7) == 4) {
		piece->run = 0;
		lookAround(piece, kWhichBoth, -0x1a, 0x1a, -0x1a, 0x1a);

		for (const Piece *other = piece->near; other; other = other->near) {
			if (!other->run)
				continue;

			if (other->type == kPartBulb || other->type == kPartCandle || other->type == kPartExplosion
				|| (other->type == kPartFlashlight && other->turned == (other->nearX >= 0)))
				piece->run = 1;
		}
	}

	power(piece);
}

void Simulation::workTrampoline(Piece *piece) {
	if (!piece->run)
		return;

	piece->picture++;

	if (piece->picture == 3)
		requestSound(kSoundSpring);

	if (piece->picture == 5)
		piece->picture = piece->run = 0;

	place(piece);
}

void Simulation::workWindmill(Piece *piece) {
	piece->run = 0;

	if (piece->heat && --piece->heat)
		piece->run = 1;

	turnBelt(piece, piece->run ? (piece->turned ? -1 : 1) : 0);

	if (piece->run) {
		piece->picture = (piece->picture == 3) ? 0 : piece->picture + 1;
		place(piece);
	}
}

void Simulation::cutWall(Piece *wall, const Piece *explosion) {
	const bool across = wall->width > wall->height;
	const int middle = across ? explosion->middleX() : explosion->middleY();

	// Whole tiles are blown out of it.
	const int from = ((middle - 0x20) & ~15) + 8;
	const int to = ((middle + 0x18) & ~15) + 8;
	int &start = across ? wall->x : wall->y;
	int &span = across ? wall->solidWidth : wall->solidHeight;
	const int end = start + span;

	if (start < from) {
		if (end > to) {
			Piece *const rest = newPiece(wall->type);

			rest->own = wall->own;
			rest->picture = wall->picture;
			rest->x = across ? to : wall->x;
			rest->y = across ? wall->y : to;
			rest->solidWidth = across ? end - to : wall->solidWidth;
			rest->solidHeight = across ? wall->solidHeight : end - to;
			rest->lastX = rest->earlierX = rest->x;
			rest->lastY = rest->earlierY = rest->y;
			addPart(rest);
			span = from - start;
		} else if (end > from) {
			span = from - start;
		}
	} else if (end > to) {
		if (start < to) {
			span = end - to;
			start = to;
		}
	} else if (start < to && end > from) {
		wall->gone = true;
	}

	place(wall);
	buildOutline(wall);
}

void Simulation::workExplosion(Piece *piece) {
	if (piece->picture == 5) {
		piece->gone = true;
		return;
	}

	piece->picture++;
	place(piece);

	if (piece->picture != 2)
		return;

	lookAround(piece, kWhichBoth, -0x14, 0x14, -0x18, 0x18);

	for (Piece *other = piece->near; other; other = other->near) {
		if (other->loose) {
			if (other->type == kPartBalloon)
				other->run = 1;
			else if (other->type == kPartDynamite)
				explode(other);
			else
				throwOff(other, angleBetween(piece, other), throwFor(kBlastThrows, other->type));
		} else if (other->type == kPartBrickWall || other->type == kPartWoodWall) {
			cutWall(other, piece);
		} else if (other->type == kPartMouseCage) {
			startCage(other);
		} else if (other->type == kPartFishbowl) {
			breakBowl(other);
		}
	}
}

void Simulation::workMouse(Piece *piece) {
	if (piece->counter) {
		piece->counter--;
		piece->picture ^= 1;

		const int stride = piece->picture ? 4 : 3;

		piece->x += piece->turned ? stride : -stride;
	} else if (piece->resting) {
		int nearest = kNowhereNear;
		int cheese = kNowhereNear;

		lookAround(piece, kWhichLoose, -0x100, 0x100, -8, 8);

		for (const Piece *other = piece->near; other; other = other->near) {
			if (other->type == kPartCat) {
				if (ABS(other->nearX) <= 0x80 && ABS(other->nearX) < ABS(nearest))
					nearest = other->nearX;
			} else if (other->type == kPartCheese && ABS(other->nearX) < ABS(cheese)
					   && (piece->x < other->x || other->x + piece->width < piece->x)) {
				cheese = other->nearX;
			}
		}

		// Getting away from a cat goes before getting at the cheese.
		if (nearest == kNowhereNear && cheese != kNowhereNear)
			nearest = -cheese;

		if (nearest != kNowhereNear) {
			piece->picture = 1;
			piece->counter = 5;
			piece->turned = nearest <= 0;
			piece->x += piece->turned ? 3 : -3;
		}
	}

	if (piece->picture != piece->lastPicture) {
		piece->fineX = piece->x * kFraction;
		place(piece);
	}
}

void Simulation::workMotor(Piece *piece) {
	turnBelt(piece, piece->run ? (piece->turned ? 1 : -1) : 0);

	if (!piece->run)
		return;

	if (piece->picture == piece->lastPicture)
		requestSound(kSoundMotor);

	if (--piece->picture < 0)
		piece->picture = 2;
}

void Simulation::swallow(Piece *piece) {
	if (piece->type == kPartBalloon) {
		piece->run = 1;
		return;
	}

	piece->gone = piece->sucked = true;

	if (piece->type == kPartMouse)
		requestSound(kSoundMouse);
}

void Simulation::workVacuum(Piece *piece) {
	if (!piece->run) {
		if (piece->picture) {
			piece->picture = (piece->picture < 5) ? piece->picture - 1 : 4;
			place(piece);
		}

		return;
	}

	if (piece->picture == piece->lastPicture)
		requestSound(kSoundVacuum);

	if (++piece->picture == 9)
		piece->picture = 5;

	lookAround(piece, kWhichLoose, 0, 0, 0, 0x40);

	const int middle = piece->middleX();
	int pull = 0;

	for (Piece *other = piece->near; other; other = other->near) {
		if (other->y > piece->y + 0x2c) {
			other->resting = false;

			if (other->y < piece->y + 0x2f)
				swallow(other);

			if (other->vy > -0x400) {
				pull = (throwFor(kSuctionPulls, other->type) * (0x50 - ABS(other->nearY))) >> 6;
				other->vy -= pull;
				limitSpeed(other);
				other->vy = MAX(other->vy, -0x400);
			}

			// Once it is off the ground it is drawn in under the hose as well.
			if (other->y != other->earlierY) {
				const int from = middle - other->middleX();

				if (other->type == kPartMel && other->picture < kMelFalls) {
					other->picture = kMelFalls;
					place(other);
				}

				if (from > 4) {
					if (other->vx < 0x200)
						other->vx = MIN(other->vx + (pull >> 1), 0x200);
				} else if (from < -4) {
					if (other->vx > -0x200)
						other->vx = MAX(other->vx - (pull >> 1), -0x200);
				} else if (other->vx > 0) {
					other->vx = MAX(other->vx - (pull >> 1), 0);
				} else {
					other->vx = MIN(other->vx + (pull >> 1), 0);
				}
			}
		}

		if (other->type == kPartCandle)
			other->heat = other->run = other->picture = 0;
	}

	place(piece);
}

void Simulation::landMel(Piece *mel, const Piece *other, int angle) {
	if (mel->picture >= kMelFalls && mel->picture < kMelLands) {
		if (other->type != kPartTrampoline && angle >= -0x4000 && angle < 0x4000) {
			mel->picture = kMelLands;
			mel->heat = mel->vy > kMelHurt;

			if (angle == 0) {
				mel->vy = 0;

				if (other->type != kPartConveyor || !other->run)
					mel->vx = 0;
			}
		}
	} else if (mel->picture != kMelDown && (mel->turned ? angle < -0x2000 : angle > 0x2000)) {
		mel->turned = !mel->turned;
	} else {
		return;
	}

	place(mel);
}

void Simulation::workMel(Piece *piece) {
	if (piece->picture < kMelFalls) {
		if (piece->y != piece->earlierY && ABS(piece->vy) > kMelTrips) {
			piece->picture = kMelFalls;
			requestSound(kSoundMelFalls);
		} else {
			if (++piece->picture == kMelFalls)
				piece->picture = 0;

			// A belt that is running takes him along instead.
			if (!piece->hit || !piece->hit->run || piece->hit->type != kPartConveyor) {
				const int stride = kMelSteps[piece->picture];

				setAcross(piece, piece->x + (piece->turned ? -stride : stride));
				piece->vx = 0;
			}
		}
	} else if (piece->picture < kMelLands) {
		if (++piece->picture == kMelLands)
			piece->picture = kMelFalls;
	} else if (piece->picture == kMelDown) {
		return;
	} else if (++piece->picture == kMelGetsUp && !piece->heat) {
		piece->picture = 0;
	}

	place(piece);

	if (piece->picture == kMelDown)
		buildOutline(piece);
}

void Simulation::workMelHouse(Piece *piece) {
	lookInBox(piece, kWhichLoose, 0x24, 0x26, 0x28, 0x32);

	for (Piece *other = piece->near; other; other = other->near) {
		if (other->type == kPartMel && other->picture < kMelFalls) {
			piece->run = 1;
			other->gone = other->home = true;
		}
	}

	if (!piece->run)
		return;

	if (piece->picture == 1)
		requestSound(kSoundHouse);

	if (++piece->picture == 9)
		piece->picture = 6;

	place(piece);
}

bool Simulation::hitAlligator(Piece *mover, Piece *alligator) {
	const int side = mover->hitSide;
	const int at = mover->middleX() - alligator->x;
	bool eats = false, swings = false, lifts = false;

	if (mover->type == kPartMouse || mover->type == kPartMel) {
		if (alligator->turned) {
			eats = side == 1 || (side == 0 && at > 0x40);
			lifts = side == 0 && at < 0x10;
		} else {
			eats = side == 3 || (side == 0 && at < 0x10);
			lifts = side == 0 && at > 0x40;
		}
	} else if (side == 0) {
		if (alligator->turned) {
			swings = at > 0x36;
			lifts = at < 0x10;
		} else {
			swings = at < 0x1a;
			lifts = at > 0x40;
		}
	}

	if (eats) {
		alligator->picture = kAlligatorSwings;
		alligator->heat = 1;
		alligator->home = true;
		mover->gone = mover->eaten = true;

		if (mover->type == kPartMouse)
			requestSound(kSoundMouse);

		return false;
	}

	if (swings) {
		alligator->picture = kAlligatorSwings;
		mover->vx += alligator->turned ? -0x600 : 0x600;
		mover->vy = -0x1600;
		limitSpeed(mover);
		return false;
	}

	if (lifts) {
		mover->vy = -MAX(ABS(mover->vy), 0x600);
		return false;
	}

	if (side == 2 && alligator->picture < kAlligatorSwings && mover->vy < -0x400)
		alligator->picture = kAlligatorSwings;

	return true;
}

void Simulation::workAlligator(Piece *piece) {
	piece->picture++;

	if (piece->picture == kAlligatorBlinks) {
		piece->picture = 0;
	} else if (piece->picture == kAlligatorChews) {
		if (piece->heat)
			requestSound(kSoundAlligator);
		else
			piece->picture = 0;
	} else if (piece->picture == kAlligatorDone) {
		piece->picture = piece->heat = 0;
	}

	place(piece);

	if (piece->picture != kAlligatorHits)
		return;

	const int left = piece->turned ? 0x40 : 0;

	lookInBox(piece, kWhichFixed, left, left + 0x10, -0x11, 0);

	for (Piece *other = piece->near; other; other = other->near) {
		const int at = piece->x + left + 8 - other->x;

		switch (other->type) {
		case kPartTeeter:
			if (other->picture == kTeeterLeftDown && at < 0x1a)
				other->run = 1;
			else if (other->picture == kTeeterRightDown && at > 0x36)
				other->run = -1;
			break;

		case kPartMouseCage:
			startCage(other);
			break;

		case kPartFishbowl:
			breakBowl(other);
			break;

		case kPartBellows:
			if (!other->picture && (other->turned ? at > 0x14 : at < 0x24))
				other->run = 1;
			break;

		case kPartOutlet:
			if (other->picture >= 4 && at > -2 && at < 0x14)
				flipSwitch(other);
			break;

		case kPartScissors:
			if (!other->picture && (other->turned ? at > 0x12 : at < 0x18))
				other->run = 1;
			break;

		default:
			break;
		}
	}
}

void Simulation::workTeapot(Piece *piece) {
	if (piece->run) {
		if (piece->heat < kTeapotBoils && !piece->picture)
			piece->heat++;
		else
			piece->heat = kTeapotHot;

		if (piece->heat == kTeapotHot) {
			if (++piece->picture == kSteamOver)
				piece->picture = kSteamStarts;

			place(piece);
		}

		piece->run = 0;
	} else if (piece->picture) {
		if (piece->heat)
			piece->heat--;

		if (!piece->heat)
			piece->picture = 0;
		else if (++piece->picture == kSteamOver)
			piece->picture = kSteamStarts;

		place(piece);
	}

	if (piece->picture < kSteamStarts)
		return;

	if (piece->picture == piece->lastPicture)
		requestSound(kSoundKettle);

	// It is pushed back by its own steam.
	if (piece->turned) {
		if (piece->vx > -0x100)
			piece->vx -= 0x20;

		lookInBox(piece, kWhichBoth, 0x1e, 0x4b, -0x23, 0);
	} else {
		if (piece->vx < 0x100)
			piece->vx += 0x20;

		lookInBox(piece, kWhichBoth, -0x2d, 0, -0x23, 0);
	}

	for (Piece *other = piece->near; other; other = other->near) {
		if (other->loose) {
			const int push = throwFor(kSteamPushes, other->type);

			if (piece->turned) {
				if (other->vx < 0x600)
					other->vx += push;
			} else if (other->vx > -0x600) {
				other->vx -= push;
			}

			if (other->vy > -0x600)
				other->vy -= push;

			limitSpeed(other);

			if (other->type == kPartCandle)
				other->heat = other->run = other->picture = 0;
		} else if (other->type == kPartWindmill) {
			other->run = 1;
			other->heat = kWindmillTurns;
		} else if (other->type == kPartMouseCage) {
			startCage(other);
		}
	}
}

void Simulation::workBumper(Piece *piece) {
	if (piece->run) {
		requestSound(kSoundBumper);
		piece->picture = 1;
		piece->run = 0;
	} else if (piece->picture) {
		piece->picture = 0;
	} else {
		return;
	}

	place(piece);
}

} // End of namespace Tim
