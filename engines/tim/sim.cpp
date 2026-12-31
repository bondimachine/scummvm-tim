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

Simulation::Simulation() :
		Physics(kRulesFirst), _renderer(nullptr), _betweenSteps(false), _goalCount(0), _puzzle(0),
		_leftOver(false) {
	_ownKinds.loadFirst();
	_kinds = &_ownKinds;
}

void Simulation::clear() {
	Physics::clear();
	_beams.clear();
	_hasRun.clear();
	_betweenSteps = false;
	_goalCount = 0;
}

Body *Simulation::newBody(uint16 type) {
	Body *const body = new Body();

	body->type = type;
	body->state = isMovableType(type) ? kBodyLoose : kBodyFixed | kBodyFirmKind;
	body->mass = materialOf(type).mass;
	_bodies.push_back(body);
	return body;
}

void Simulation::addFixed(Body *body) {
	Body **at = &_fixed;
	const Body *before = nullptr;

	while (isEvenMore() && *at && !(before && before->type == kPartLooseEnd)
		   && materialOf((*at)->type).mass == materialOf(body->type).mass && !goesAhead(body, *at)) {
		before = *at;
		at = &(*at)->next;
	}

	body->next = *at;
	*at = body;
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

void Simulation::addLoose(Body *body) {
	// The lightest things have their go first.
	const int mass = materialOf(body->type).mass;
	Body **at = &_loose;

	while (*at && materialOf((*at)->type).mass <= mass) {
		if (isEvenMore() && materialOf((*at)->type).mass == mass && goesAhead(body, *at))
			break;

		at = &(*at)->next;
	}

	body->next = *at;
	*at = body;
}

bool Simulation::goesAhead(const Body *body, const Body *other) const {
	if (body->type == kPartLooseEnd)
		return true;

	return other->startY < body->startY || (other->startY == body->startY && other->startX < body->startX);
}

void Simulation::addPart(Body *body) {
	// Something that was not there when the machine was started.
	Part part;

	part.type = body->type;
	part.flags2 = body->isTurned() ? kAppearanceFlipHoriz : 0;
	body->part = _parts.size();
	_parts.push_back(part);

	place(body);
	body->turnWidth = body->width;
	body->turnHeight = body->height;
	place(body);
	buildOutline(body);

	if (body->isLoose())
		addLoose(body);
	else
		addFixed(body);
}

void Simulation::build(Renderer &renderer, const Level &level, const Common::Array<Part> &parts,
					   uint puzzle, bool leftOver, bool evenMore) {
	Common::Array<Body *> bodies;

	clear();
	_renderer = &renderer;
	_originX = level.originX();
	_originY = level.originY();
	_parts = parts;
	_puzzle = puzzle;
	_leftOver = leftOver;
	_rules = evenMore ? kRulesEvenMore : kRulesFirst;
	bodies.resize(parts.size());

	renderer.setOrigin(_originX, _originY);
	// The usual air is 21 in the demo, and 67 from then on.
	const bool demo = level.format() == kFormatTim1Demo;

	_ownKinds.setGravity(level.gravity(), demo ? level.airPressure() * 67 / 21 : level.airPressure());

	Common::Array<uint> standing;

	for (uint i = 0; i < _parts.size(); i++) {
		Part &part = _parts[i];

		bodies[i] = nullptr;

		// Ropes are in among what stands still in the later release, and
		// what is put in after one does not go any further than it.
		if (evenMore && part.type == kPartRope && part.placement != kPlacementBin)
			standing.insert_at(0, i);

		if (part.isLink() || part.placement == kPlacementBin)
			continue;

		Body *const body = newBody(part.type);

		body->part = i;
		body->own = (part.flags1 & kPartOwn) != 0;
		body->state |= part.flags1 & kPartDrags;
		body->looks = part.flags2 & (kPartDrives | kPartFirm | kAppearanceFlipHoriz | kAppearanceFlipVert);
		body->more = part.flags3 & kPartBurns;
		body->picture = part.appearance;

		// Turning a see-saw about only tips it the other way.
		if (part.type == kPartTeeter && body->isTurned()) {
			body->picture = teeterSide(part, part.appearance);
			body->looks &= ~kBodyTurned;
			part.flags2 &= ~kAppearanceFlipHoriz;
		}

		body->startPicture = body->picture;
		body->x = body->x1 = body->x2 = body->startX = part.x;
		body->y = body->y1 = body->y2 = body->startY = part.y;
		setAcross(body, part.x);
		setDown(body, part.y);
		body->turnWidth = part.width1;
		body->turnHeight = part.height1;
		body->solidWidth = part.width2;
		body->solidHeight = part.height2;

		if (part.isPulley() || part.type == kPartTitleWord || part.type == kPartCredit) {
			body->tieX[0] = part.ropeAnchorX;
			body->tieY[0] = part.ropeAnchorY;
			body->tieX[1] = part.ropeAnchorX2;
			body->tieY[1] = part.ropeAnchorY2;
		}

		bodies[i] = body;

		// One of the words of the title does not move, nor is it in the way.
		if (part.type == kPartTitleWord && !(part.flags1 & kPartMoves))
			body->state &= ~kBodyLoose;
		else if (body->isLoose())
			addLoose(body);
		else if (!evenMore)
			addFixed(body);
		else
			standing.insert_at(placeAmong(standing, i), i);
	}

	for (uint i = standing.size(); i > 0; i--) {
		if (Body *const body = bodies[standing[i - 1]]) {
			body->next = _fixed;
			_fixed = body;
		}
	}

	for (uint i = 0; i < _parts.size(); i++) {
		Body *const body = bodies[i];
		const Part &part = _parts[i];

		if (part.isLink())
			continue;

		if (!body)
			continue;

		const int link[2] = {part.isPulley() ? part.ropeNeighbourA : part.connected1,
							 part.isPulley() ? part.ropeNeighbourB : part.connected2};
		const int plug[2] = {part.plugA, part.plugB};

		for (int k = 0; k < 2; k++) {
			if (link[k] >= 0 && link[k] < (int)bodies.size())
				body->link[k] = bodies[link[k]];

			if (plug[k] >= 0 && plug[k] < (int)bodies.size())
				body->plug[k] = bodies[plug[k]];
		}

		place(body);
		buildOutline(body);
		body->picture1 = body->picture2 = body->picture;
	}

	joinRopes(bodies);
	joinGears();
	syncParts();
}

void Simulation::joinRopes(const Common::Array<Body *> &bodies) {
	for (uint i = 0; i < _parts.size(); i++) {
		const Part &part = _parts[i];

		if (!part.isLink() || part.placement == kPlacementBin || part.linkA < 0 || part.linkB < 0
			|| part.linkA >= (int)bodies.size() || part.linkB >= (int)bodies.size())
			continue;

		Body *const a = bodies[part.linkA];
		Body *const b = bodies[part.linkB];

		if (!a || !b)
			continue;

		if (part.drivesLink()) {
			a->belt = b;
			b->belt = a;
			continue;
		}

		Rope *const rope = new Rope();

		rope->end[0] = a;
		rope->end[1] = b;
		rope->slot[0] = part.ropeSlotA & 1;
		rope->slot[1] = part.ropeSlotB & 1;
		_ropes.push_back(rope);

		for (int end = 0; end < 2; end++)
			rope->end[end]->rope[rope->slot[end]] = rope;

		tieLengths(rope);
		noteEnds(rope);

		rope->forgetHistory();
	}
}

void Simulation::joinGears() {
	for (Body *gear = _fixed; gear; gear = gear->next) {
		if (gear->type != kPartGear)
			continue;

		for (uint i = 0; i < ARRAYSIZE(gear->link); i++)
			gear->link[i] = nullptr;

		// They mesh when they stand just far enough apart.
		for (Body *other = _fixed; other; other = other->next) {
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
	for (uint i = 0; i < _bodies.size(); i++) {
		const Body &body = *_bodies[i];
		Part &part = _parts[body.part];

		part.x = body.x;
		part.y = body.y;
		part.appearance = body.picture;
		part.placement = body.gone() ? kPlacementBin
			: body.isLoose() ? kPlacementMoving : kPlacementFixed;
		part.flags2 = (part.flags2 & ~(kAppearanceFlipHoriz | kAppearanceFlipVert))
			| (body.isTurned() ? kAppearanceFlipHoriz : 0) | (body.isUpsideDown() ? kAppearanceFlipVert : 0);

		if (part.isWall()) {
			part.width1 = body.width;
			part.height1 = body.height;
		} else {
			part.width1 = body.turnWidth;
			part.height1 = body.turnHeight;
		}
	}
}

void Simulation::setAcross(Body *body, int x) const {
	body->x = x;
	body->fineX = x * kFraction;
}

void Simulation::setDown(Body *body, int y) const {
	body->y = y;
	body->fineY = y * kFraction;
}

static bool isWall(uint16 type) {
	return type == kPartBrickWall || type == kPartPipeWall || type == kPartWoodWall
		|| type == kPartDirtWall;
}

void Simulation::place(Body *body) const {
	int offX, offY;

	if (isWall(body->type)) {
		body->width = body->solidWidth;
		body->height = body->solidHeight;
	} else if (!pictureSize(body->type, body->picture, body->width, body->height)) {
		const Bitmap *const bitmap = (body->type == kPartLooseEnd)
			? nullptr : _renderer->bitmapForPart(body->type);
		const Graphics::Surface *const frame = (bitmap && body->picture < (int)bitmap->frameCount())
			? bitmap->frame(body->picture) : nullptr;

		body->width = frame ? frame->w : 0;
		body->height = frame ? frame->h : 0;
	}

	pictureOffset(body->type, body->picture, offX, offY);

	if (body->isTurned())
		offX = body->turnWidth - offX - body->width;

	if (body->isUpsideDown())
		offY = body->turnHeight - offY - body->height;

	if (!isWall(body->type)) {
		body->solidWidth = body->width;
		body->solidHeight = body->height;
	}

	body->drawX = body->x + offX;
	body->drawY = body->y + offY;
}

void Simulation::setAngles(Body *body, uint count) {
	for (uint i = 0; i < count; i++) {
		const Corner &to = body->outline[(i + 1) % count];
		Line side = {body->outline[i].x, body->outline[i].y, to.x, to.y};

		lengthen(side);
		body->ownOutline[i].angle = wrap(0xc000 - angleOf(side.x2 - side.x1, side.y2 - side.y1));
	}
}

void Simulation::boxOutline(Body *body, int right, int bottom) const {
	const int corner[4][2] = {{0, 0}, {right, 0}, {right, bottom}, {0, bottom}};

	body->outline = body->ownOutline;
	body->corners = 4;

	for (uint i = 0; i < 4; i++) {
		body->ownOutline[i].x = (byte)corner[i][0];
		body->ownOutline[i].y = (byte)corner[i][1];
	}

	setAngles(body, 4);
}

void Simulation::buildOutline(Body *body) const {
	tie(body);

	switch (body->type) {
	case kPartConveyor:
	case kPartMouseCage:
		boxOutline(body, body->width, body->height);
		return;

	case kPartBrickWall:
	case kPartPipeWall:
	case kPartWoodWall:
	case kPartDirtWall:
		boxOutline(body, body->width - 1, body->height - 1);
		return;

	case kPartTitleWord:
		boxOutline(body, 84, body->height - 1);
		return;

	case kPartCredit:
		// A couple of them are not quite as large as their pictures.
		if (body->picture == 8) {
			boxOutline(body, 105, body->height - 1);
			body->ownOutline[0].y = body->ownOutline[1].y = 10;
			setAngles(body, 4);
		} else {
			boxOutline(body, body->width - 1, body->picture ? body->height - 1 : 1);
		}

		body->tieX[0] = body->width / 2;
		body->tieY[0] = 0;
		return;

	case kPartOutlet:
		body->picture = (body->picture & 4) | (body->plug[0] ? 1 : 0) | (body->plug[1] ? 2 : 0);
		break;

	case kPartGenerator:
		body->picture = (body->picture & 3) | (body->plug[0] ? 4 : 0) | (body->plug[1] ? 8 : 0);
		break;

	case kPartSolarPanel:
		body->picture = (body->plug[0] ? 1 : 0) | (body->plug[1] ? 2 : 0);
		break;

	default:
		break;
	}

	byte points[kMaxCorners][2];
	const uint count = outlineOf(body->type, body->picture, body->isTurned(), isEvenMore(), points);

	if (!count)
		return;

	body->outline = body->ownOutline;
	body->corners = count;

	for (uint i = 0; i < count; i++) {
		body->ownOutline[i].x = points[i][0];
		body->ownOutline[i].y = points[i][1];
	}

	// What is left of a bowl keeps the way the whole one faced, and all there
	// is to an outlet is its switch.
	if (body->type != kPartFishbowl || body->picture < 11)
		setAngles(body, count);

	if (body->type == kPartOutlet)
		body->corners = 1;
}

void Simulation::tie(Body *body) const {
	for (uint slot = 0; slot < 2; slot++) {
		int x, y;

		if (ropePoint(body->type, body->picture, body->isTurned(), body->isUpsideDown(), slot, x, y)) {
			body->tieX[slot] = x;
			body->tieY[slot] = y;
		}
	}
}

/** Where the fuse of something is, from its corner. */
static void fusePoint(const Body *body, int &x, int &y) {
	switch (body->type) {
	case kPartCannon:
		x = body->isTurned() ? 62 : 1;
		y = 3;
		break;

	case kPartDynamite:
		x = body->isTurned() ? 1 : 45;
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

	x += body->x;
	y += body->y;
}

void Simulation::lookForFuses(Body *from, int left, int right, int top, int bottom) {
	from->near = nullptr;

	for (Body *body = first(kAllOnes); body; body = after(body, kAllOnes)) {
		int x, y;

		if (body == from || body->gone() || !(body->more & kBodyBurns))
			continue;

		fusePoint(body, x, y);

		if (x >= from->x + left && x <= from->x + right && y >= from->y + top && y <= from->y + bottom) {
			body->near = from->near;
			from->near = body;
		}
	}
}

void Simulation::lookAlong(Body *from, const int line[4]) {
	const Line along = {line[0], line[1], line[2], line[3]};

	from->near = nullptr;

	for (Body *body = _loose; body; body = body->next) {
		if (body == from || body->gone() || !body->outline)
			continue;

		for (uint i = 0; i < body->corners; i++) {
			const Corner &a = body->outline[i];
			const Corner &b = body->outline[(i + 1) % body->corners];
			const int dx = body->x - from->x;
			const int dy = body->y - from->y;
			const Line side = {dx + a.x, dy + a.y, dx + b.x, dy + b.y};
			int x, y;

			if (cross(side, along, x, y)) {
				body->near = from->near;
				from->near = body;
				break;
			}
		}
	}
}

/** Whether the outlines of two parts cross anywhere. */
static bool outlinesCross(const Body *a, const Body *b) {
	if (!a->outline || !b->outline)
		return false;

	for (uint i = 0; i < a->corners; i++) {
		const Corner &from = a->outline[i];
		const Corner &to = a->outline[(i + 1) % a->corners];
		Line side = {0, 0, to.x - from.x, to.y - from.y};

		lengthen(side);

		for (uint j = 0; j < b->corners; j++) {
			const Corner &start = b->outline[j];
			const Corner &stop = b->outline[(j + 1) % b->corners];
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

bool Simulation::roomFor(const Body *body) {
	for (const Body *other = first(kAllOnes); other; other = after(other, kAllOnes)) {
		if (other == body || other->gone() || passesThrough(body->type, other->type))
			continue;

		if (other->x < body->x + body->width && other->x + other->width > body->x
			&& other->y < body->y + body->height && other->y + other->height > body->y
			&& outlinesCross(body, other))
			return false;
	}

	return true;
}

bool Simulation::lastFits(Renderer &renderer, const Level &level, const Common::Array<Part> &parts,
						  bool evenMore) {
	Simulation board;

	board.build(renderer, level, parts, 0, false, evenMore);

	const Body *held = nullptr;

	for (const Body *body = board.first(kAllOnes); body; body = board.after(body, kAllOnes)) {
		if (body->part + 1 == (int)parts.size())
			held = body;
	}

	if (!held)
		return true;

	for (const Body *other = board.first(kAllOnes); other; other = board.after(other, kAllOnes)) {
		if (other == held || other->gone()
			|| board.passesThrough(held->type, other->type)
			|| (held->type == kPartMouse && other->type == kPartCat))
			continue;

		const bool built = !held->isLoose() && !other->isLoose();
		const int width = built ? parts.back().width2 : held->width;
		const int height = built ? parts.back().height2 : held->height;
		const int otherWidth = built ? parts[other->part].width2 : other->width;
		const int otherHeight = built ? parts[other->part].height2 : other->height;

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

void Simulation::beginStep() {
	_beams.clear();
}

void Simulation::react(Body *body) {
	if (body->gone())
		return;

	if ((body->state & kBodyMet) && body->type == kPartMel)
		landMel(body, body->hit, body->hitAngle);

	if (body->state & kBodyMetFixed) {
		if (answerHit(body)) {
			if ((body->state & kBodyResting) && body->type != kPartMel)
				rest(body);
			else
				bounce(body);
		}
	} else if ((body->state & kBodyMetLoose) && answerHit(body)) {
		knock(body);
	}
}

void Simulation::endStep() {
	noteMoves();
	syncParts();

	if (!_won)
		_won = solved();

	_steps++;
}

/** How far things may stray. */
static const int kFarBefore = -1000;
static const int kFarBeyond = 6000;

void Simulation::stray(Body *body) const {
	if (body->x < kFarBefore || body->x > kFarBeyond)
		setAcross(body, CLIP(body->x, kFarBefore, kFarBeyond));

	if (body->y < kFarBefore || body->y > kFarBeyond)
		setDown(body, CLIP(body->y, kFarBefore, kFarBeyond));
}

int Simulation::middleOf(const Body *body) const {
	return body->x + (isEvenMore() ? bodyWidth(body->type, body->turnWidth) : body->width) / 2;
}

void Simulation::standsAt(const Body *body, int &middle, int &foot) const {
	Physics::standsAt(body, middle, foot);

	// Not on the fire it leaves behind.
	if (isEvenMore() && body->type == kPartRocket)
		foot -= 12;
}

int Simulation::roomAcross(const Body *body) const {
	// Only the pot itself counts of a teapot, and not its steam.
	return body->type == kPartTeapot ? body->turnWidth : body->width;
}

/** A bowling ball is heard to land when it is going faster than this. */
static const int kLoudLanding = 0x1000;
static const uint16 kSoundThud = 20;

void Simulation::land(const Body *body) {
	if (body->type == kPartBowlingBall && ABS<int>(body->vx) + ABS<int>(body->vy) > kLoudLanding)
		requestSound(kSoundThud);
}

bool Simulation::passesThrough(uint16 type, uint16 other) const {
	if (type == kPartCat && other == kPartMouse)
		return true;

	if (!isEvenMore())
		return false;

	const uint16 low = MIN(type, other), high = MAX(type, other);

	return (low == kPartCat && high == kPartMouse) || (low == kPartMouse && high == kPartCheese)
		|| (low == kPartMel && (high == kPartMel || high == kPartMelHouse));
}

int Simulation::angleBetween(const Body *a, const Body *b) {
	return angleOf(a->middleX() - b->middleX(), b->middleY() - a->middleY());
}

/** Two things slower than this are pushed apart instead of leaning on each other. */
static const int kSluggish = 0x100;
static const int kPushApart = 0x200;
static const int kPushHarder = 0x400; ///< in The Even More Incredible Machine

void Simulation::knock(Body *body) {
	Body *const other = body->hit;
	const int angle = wrap(angleBetween(body, other) - 0x4000);
	const int64 massA = materialOf(body->type).mass;
	const int64 massB = materialOf(other->type).mass;
	int ax = body->vx, ay = body->vy;
	int bx = other->vx, by = other->vy;

	land(body);
	body->state |= kBodyDone;
	other->state |= kBodyDone;

	turn(ax, ay, angle);
	turn(bx, by, angle);

	const int64 speedA = ax;
	const int64 speedB = bx;

	ax = (int)((massA * speedA + 2 * massB * speedB - massB * speedA) / (massA + massB));
	bx = (int)((2 * massA * speedA + massB * speedB - massA * speedB) / (massA + massB));

	turn(ax, ay, -angle);
	turn(bx, by, -angle);

	ax >>= 1;
	bx >>= 1;

	// Two things all but still would lean on each other for ever.
	const bool riding = (body->more & kBodyRiding) != 0;
	bool push = (body->state & kBodyResting) || (ABS(ax) < kSluggish && ABS(bx) < kSluggish);

	body->vy = ay >> 1;
	other->vy = by >> 1;

	if (isEvenMore() && ABS(ax) > ABS<int>(body->vy))
		push = false;

	if (push || riding) {
		const int harder = isEvenMore() ? kPushHarder : kPushApart;
		const int apart = (body->middleX() < other->middleX()) ? -harder : harder;

		ax = (apart < 0) ? MIN(ax, apart) : MAX(ax, apart);

		if (!riding)
			bx = (apart < 0) ? MAX(bx, -apart) : MIN(bx, -apart);
	}

	body->vx = ax;
	other->vx = bx;
	limitSpeed(body);
	limitSpeed(other);
	settle(body);
	settle(other);
}

bool Simulation::pulled(Body *from, Body *body, int slot, int effect, int mass, int32 force) {
	const int way = effect & (kUp | kDown);

	switch (body->type) {
	case kPartTeeter:
		return pulledTeeter(from, body, slot, effect, mass, force);

	case kPartBalloon:
	case kPartBucket:
	case kPartCredit:
		return heldByWeight(from, body, slot, effect, mass, force);

	case kPartBirdcage:
		return pulledCage(from, body, slot, effect, mass, force);

	case kPartPistol:
		return pulledPistol(from, body, slot, effect, mass, force);

	case kPartPlunger:
	case kPartBulb:
	case kPartMonkey: {
		if (easesOff(body, effect))
			return false;

		const bool spent = (body->type == kPartPlunger) ? body->picture == 2
			: body->run || (body->type == kPartMonkey && body->picture >= 9);

		if (way == kUp || (way == kDown && spent))
			return true;

		if (way != kDown || (effect & kTrying) || body->run)
			return false;

		if (body->type == kPartMonkey) {
			if (body->picture >= 5 && body->picture <= 8)
				body->picture += 4;
			else
				startMonkey(body);
		} else {
			if (body->type == kPartBulb)
				requestSound(kSoundSwitch);

			body->run = 1;
		}

		return false;
	}

	default:
		// A hook, say, has nothing to give and does not mind.
		return false;
	}
}

void Simulation::noteMoves() {
	for (uint i = 0; i < _ropes.size(); i++)
		_ropes[i]->noted = false;

	for (Body *body = first(kAllOnes); body; body = after(body, kAllOnes)) {
		if (body->gone())
			continue;

		const bool moved = body->x != body->x2 || body->y != body->y2
			|| body->picture != body->picture2;
		const bool turned = body->x != body->x1 || body->y != body->y1
			|| body->picture != body->picture1;

		for (int slot = 0; slot < 2 && (moved || turned); slot++) {
			Rope *const rope = body->rope[slot];

			if (!rope || rope->noted)
				continue;

			rope->noted = true;

			if (moved) {
				noteEnds(rope);
				continue;
			}

			// Back where it was the step before last, and so is its rope.
			for (int end = 0; end < 2; end++) {
				rope->x[0][end] = rope->x[2][end];
				rope->y[0][end] = rope->y[2][end];
			}
		}
	}

	keepHistory();
}

void Simulation::work(Body *body) {
	switch (body->type) {
	case kPartCredit:
		// One of them is put right when something knocks it.
		if (body->picture == 1 && body->vx) {
			body->picture = 3;
			place(body);
			buildOutline(body);
			requestSound(kSoundSpring);
		}
		break;
	case kPartTeeter:
		workTeeter(body);
		break;
	case kPartBalloon:
		workBalloon(body);
		break;
	case kPartConveyor:
		workConveyor(body);
		break;
	case kPartMouseCage:
		workMouseCage(body);
		break;
	case kPartCat:
		workCat(body);
		break;
	case kPartJackInTheBox:
		workJack(body);
		break;
	case kPartGear:
		workGear(body);
		break;
	case kPartFishbowl:
		workFishbowl(body);
		break;
	case kPartBellows:
		workBellows(body);
		break;
	case kPartCannon:
		workCannon(body);
		break;
	case kPartDynamite:
		workDynamite(body);
		break;
	case kPartBullet:
		workBullet(body);
		break;
	case kPartOutlet:
		body->looks |= kBodyWorked;
		power(body);
		break;
	case kPartPlunger:
		workPlunger(body);
		break;
	case kPartFan:
		workFan(body);
		break;
	case kPartFlashlight:
		workFlashlight(body);
		break;
	case kPartGenerator:
		workGenerator(body);
		break;
	case kPartPistol:
		workPistol(body);
		break;
	case kPartBulb:
		workBulb(body);
		break;
	case kPartMagnifier:
		workMagnifier(body);
		break;
	case kPartMonkey:
		workMonkey(body);
		break;
	case kPartBoxingGlove:
		workGlove(body);
		break;
	case kPartRocket:
		workRocket(body);
		break;
	case kPartScissors:
		workScissors(body);
		break;
	case kPartSolarPanel:
		workSolarPanel(body);
		break;
	case kPartTrampoline:
		workTrampoline(body);
		break;
	case kPartWindmill:
		workWindmill(body);
		break;
	case kPartExplosion:
		workExplosion(body);
		break;
	case kPartMouse:
		workMouse(body);
		break;
	case kPartCandle:
		workCandle(body);
		break;
	case kPartMotor:
		workMotor(body);
		break;
	case kPartVacuum:
		workVacuum(body);
		break;
	case kPartMel:
		workMel(body);
		break;
	case kPartMelHouse:
		workMelHouse(body);
		break;
	case kPartAlligator:
		workAlligator(body);
		break;
	case kPartTeapot:
		workTeapot(body);
		break;
	case kPartBumper:
		workBumper(body);
		break;
	default:
		return;
	}

	tie(body);
}

/**
 * Push something along, up to the speed it is being pushed at.
 *
 * To the right and down it gathers speed. To the left and up the original
 * has the sign of the limit wrong, so there it is at full speed at once,
 * unless it was coming the other way much too fast to be turned round.
 */
static void carry(int16 &speed, int push) {
	speed += push;

	if (push > 0)
		speed = MIN<int>(speed, push);
	else if (push < 0 && speed < -push)
		speed = push;
}

bool Simulation::answerHit(Body *mover) {
	Body *const other = mover->hit;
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
			const bool top = side == 0 || (isEvenMore() && ABS<int>(mover->hitAngle) <= 0x800);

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
		if (other->isTurned() ? (side == 1 || side == 3) : (side == 0 || side == 4))
			other->run = 1;
		return true;

	case kPartBucket: {
		const int middle = mover->x1 + mover->width / 2 - other->x1;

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
						  && mover->y + mover->turnHeight < other->y + 12))
			other->run = 1;
		return true;

	case kPartFlashlight:
		if (mover->hitAngle == 0)
			other->run = 1;
		return true;

	case kPartMonkey:
		if (!other->count && side < 3) {
			other->count = 0x1c;
			other->run = 0;
			other->picture = other->picture ? 9 : 5;
		}
		return true;

	case kPartBoxingGlove:
		if (side == 2)
			other->run = 1;
		return true;

	case kPartScissors:
		if (other->isTurned() ? (side == 1 || side == 2 || side == 4 || side == 5)
						  : (side == 0 || side == 1 || side == 5 || side == 6))
			other->run = 1;
		else if (balloon && side == (other->isTurned() ? 7 : 3))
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
		launch(mover, angleBetween(other, mover), 0x1c00);
		return false;

	default:
		return true;
	}
}

bool Simulation::hitTeeter(Body *mover, Body *teeter) {
	int run = 0;

	if (teeter->is(kBodyHeld))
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

bool Simulation::hitGear(Body *mover, Body *gear) {
	static const int aside[8] = {2, 1, 0, -1, -2, -1, 0, 1};
	static const int down[8] = {0, 1, 2, 1, 0, -1, -2, -1};
	int turned = gear->picture - gear->picture1;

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

void Simulation::flipSwitch(Body *outlet) {
	outlet->picture ^= 4;
	buildOutline(outlet);
	requestSound(kSoundSwitch);
	outlet->run = outlet->picture != outlet->startPicture;
}

bool Simulation::hitOutlet(Body *mover, Body *outlet) {
	const bool below = wrap(mover->hitAngle + 0x4000) < 0;

	if ((outlet->picture >= 4) == below)
		flipSwitch(outlet);
	else
		outlet->run = outlet->picture != outlet->startPicture;

	if (mover->type == kPartBullet)
		mover->vx--;

	return false;
}

bool Simulation::hitTrampoline(Body *mover, Body *trampoline) {
	const bool mel = mover->type == kPartMel;

	if (mover->hitSide)
		return true;

	if (ABS(mover->x + (mel ? bodyWidth(mover->type, mover->turnWidth) : mover->width) / 2 - trampoline->middleX()) > 14) {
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
	mover->state &= ~kBodyResting;
	setDown(mover, mover->y);

	if (trampoline->picture == 3) {
		mover->vy = -ABS(mover->vy) - 0x400;
		limitSpeed(mover);
	}

	return false;
}

void Simulation::power(Body *body) {
	for (int i = 0; i < 2; i++) {
		if (body->plug[i])
			body->plug[i]->run = body->run;
	}
}

void Simulation::turnBelt(Body *body, int run) {
	if (body->belt && !body->belt->is(kBodyDrives))
		body->belt->run = run;
}

bool Simulation::geared(const Body *body) const {
	return body->belt && body->belt->type == kPartGear
		&& body->belt->picture1 == body->belt->picture2;
}

void Simulation::startCage(Body *cage) {
	if (!cage->run)
		requestSound(kSoundMouse);

	cage->run = cage->isTurned() ? -1 : 1;
	cage->count = kMortRuns;
}

void Simulation::startMonkey(Body *monkey) {
	requestSound(kSoundBike);
	monkey->run = monkey->isTurned() ? -1 : 1;
}

void Simulation::breakBowl(Body *bowl) {
	if (bowl->picture >= 11)
		return;

	bowl->picture = 11;
	place(bowl);
	buildOutline(bowl);
	requestSound(kSoundGlass);
}

Body *Simulation::addExplosion(int x, int y) {
	Body *const body = newBody(kPartExplosion);

	body->x = body->x1 = body->x2 = x;
	body->y = body->y1 = body->y2 = y;
	requestSound(kSoundExplode);
	addPart(body);
	return body;
}

void Simulation::explode(Body *dynamite) {
	dynamite->picture = 5;
	dynamite->looks |= kBodyGone;
	addExplosion(dynamite->x - 15, dynamite->y - 19);
}

void Simulation::scareCat(Body *cat) {
	if (cat->picture)
		return;

	cat->picture = 1;
	cat->count = 0;
	place(cat);
	requestSound(kSoundCat);
}

void Simulation::singe(Body *from, int left, int right, int top, int bottom) {
	// A flame lights what is held in it, and is not good for animals.
	lookForFuses(from, left, right, top, bottom);

	for (Body *body = from->near; body; body = body->near) {
		if (!body->run)
			body->run = 1;
	}

	if (!(from->picture & 1))
		return;

	findIn(from, kLooseOnes, left, right, top, bottom);

	for (Body *body = from->near; body; body = body->near) {
		if (body->type == kPartBalloon || body->type == kPartTeapot)
			body->run = 1;
		else if (body->type == kPartCat)
			scareCat(body);
	}
}

void Simulation::blow(Body *from, int strength) {
	const bool fan = from->type == kPartFan;
	const int reach = fan ? 0x100 : 0x80;

	findNear(from, kAllOnes, from->isTurned() ? -reach : 0, from->isTurned() ? 0 : reach, -10, 0);

	for (Body *body = from->near; body; body = body->near) {
		if (body->isLoose()) {
			const int push = ((0x100 - ABS(body->nearX)) * strength) >> 8;

			body->vx += push / materialOf(body->type).mass;
			limitSpeed(body);

			if (body->type == kPartCandle)
				body->extra = body->run = body->picture = 0;
		} else if (body->type == kPartWindmill && (!fan || ABS(body->nearX) < 0xc8)) {
			body->run = 1;
			body->extra = kWindmillTurns;
		}
	}
}

void Simulation::tripUnder(Body *teeter, bool down, int across) {
	for (Body *body = teeter->near; body; body = body->near) {
		const int at = teeter->x + across - body->x;
		int from, to;

		switch (body->type) {
		case kPartMouseCage:
			startCage(body);
			continue;

		case kPartFishbowl:
			breakBowl(body);
			continue;

		case kPartBellows:
			from = body->isTurned() ? 0x36 : 0;
			to = body->isTurned() ? 0x3c : 8;
			break;

		case kPartPlunger:
			from = body->isTurned() ? 0 : 0x67;
			to = body->isTurned() ? 0x1f : 0x87;
			break;

		case kPartFlashlight:
			from = body->isTurned() ? 0xd : 5;
			to = body->isTurned() ? 0x18 : 0x10;
			break;

		case kPartScissors:
			from = body->isTurned() ? 0x19 : 0;
			to = body->isTurned() ? 0x25 : 0xc;
			break;

		default:
			continue;
		}

		if (!down && (body->type == kPartPlunger || body->type == kPartFlashlight))
			continue;

		if (at >= from && at <= to)
			body->run = 1;
	}
}

void Simulation::tipTeeter(Body *body) {
	body->looks |= kBodyWorked;

	// Whatever is tied to it has to let it go, and then go along.
	if (!body->is(kBodyFreed)) {
		const int mass = materialOf(body->type).mass;

		if (pulledThrough(nullptr, body, true, mass, body->force)) {
			body->looks |= kBodyHeld;
			return;
		}

		pulledThrough(nullptr, body, false, mass, body->force);
	}

	body->picture += body->run;

	if (body->picture == body->picture1)
		return;

	buildOutline(body);

	if (body->picture1 != kTeeterLevel)
		requestSound(kSoundTeeter);

	place(body);
	lookAlong(body, kTeeterPlank[CLIP(body->picture, 0, 2)]);

	// Whatever the plank has swung into is sent on its way: up on the end
	// that rises and down on the end that drops, and outwards.
	for (Body *thrown = body->near; thrown; thrown = thrown->near) {
		const int speed = throwFor(kTeeterThrows, thrown->type);
		const bool left = thrown->middleX() < body->middleX();

		thrown->vx = left ? -(speed >> 2) : (speed >> 2);
		thrown->vy = (left == (body->run < 0)) ? speed : -speed;

		// Put it on its own side of the plank.
		const int lift = (thrown->vy < 0) ? -kTeeterLift : kTeeterLift;

		thrown->y1 = thrown->y + lift;
		findContact(thrown);
		thrown->y1 = thrown->y - lift;
		body->looks |= kBodyGone;
		findContact(thrown);
		body->looks &= ~kBodyGone;
		thrown->y1 = thrown->y;
		thrown->fineY = (thrown->vy < 0) ? thrown->y * kFraction : (thrown->y + 1) * kFraction - 1;
	}
}

void Simulation::workTeeter(Body *body) {
	if (body->run) {
		tipTeeter(body);
		body->run = 0;
		body->force = 0;
	}

	if (body->picture1 == kTeeterLeftDown && body->picture2 != kTeeterLeftDown) {
		findIn(body, kFixedOnes, 0x4a, 0x4f, -2, 2);
		tripUnder(body, false, kTeeterFar);
		findIn(body, kFixedOnes, 0, 6, 0x20, 0x24);
		tripUnder(body, true, 0);
	} else if (body->picture1 == kTeeterRightDown && body->picture2 != kTeeterRightDown) {
		findIn(body, kFixedOnes, 0x4a, 0x4f, 0x20, 0x24);
		tripUnder(body, true, kTeeterFar);
		findIn(body, kFixedOnes, 0, 6, -2, 2);
		tripUnder(body, false, 0);
	}
}

void Simulation::workBalloon(Body *body) {
	if (!body->run)
		return;

	body->looks |= kBodyWorked;

	if (body->picture == 6) {
		body->looks |= kBodyGone;
		return;
	}

	if (body->run == 1 && body->rope[0]) {
		// The end of its rope is left hanging where it was.
		Rope *const rope = body->rope[0];
		Body *const end = newBody(kPartLooseEnd);
		const int at = (rope->end[0] == body) ? 0 : 1;
		Body *const next = body->link[0];

		end->rope[0] = rope;
		end->link[0] = next;

		if (next) {
			for (int i = 0; i < 2; i++) {
				if (next->link[i] == body) {
					next->link[i] = end;
					break;
				}
			}
		}

		rope->end[at] = end;
		rope->slot[at] = 0;
		setAcross(end, rope->x[0][at]);
		setDown(end, rope->y[0][at]);
		addPart(end);
		body->rope[0] = nullptr;
		body->link[0] = nullptr;
	}

	if (!body->picture)
		requestSound(kSoundPop);

	body->picture++;
	place(body);
}

void Simulation::workConveyor(Body *body) {
	if (!body->run)
		return;

	if (geared(body)) {
		body->run = 0;
		return;
	}

	if (body->picture == body->picture1)
		requestSound(kSoundConveyor);

	if (body->run > 0)
		body->picture += ((body->picture + 1) % 7) ? 1 : -6;
	else
		body->picture += (body->picture % 7) ? -1 : 6;
}

void Simulation::workMouseCage(Body *body) {
	if (!body->run) {
		findNear(body, kLooseOnes, -0x10, 0x10, 0, 0);

		for (const Body *other = body->near; other; other = other->near) {
			if (other->type != kPartCat)
				continue;

			// In the first game a cat keeps him running for good.
			if (isEvenMore())
				startCage(body);
			else
				body->run = 1;

			break;
		}
	}

	turnBelt(body, body->run);

	if (body->run) {
		body->picture ^= 1;

		if (!--body->count)
			body->run = 0;
	}
}

void Simulation::workCat(Body *body) {
	const int stride = body->isTurned() ? 0x20 : -0x20;

	if (body->isUpsideDown()) {
		if (body->state & kBodyMetFixed) {
			body->looks &= ~kBodyUpsideDown;
			body->picture = 0;
			place(body);
		}

		return;
	}

	if (ABS(body->y - body->y2) > 1 && body->picture < 2) {
		if (body->count > 4) {
			body->looks |= kBodyUpsideDown;
			body->picture = 1;
			body->count = 0;
			place(body);
		} else {
			body->count++;
		}

		return;
	}

	if (body->picture == 1) {
		if (++body->count > 12) {
			body->count = 0;
			body->x += stride;

			place(body);

			if (!roomFor(body)) {
				body->x -= 2 * stride;
				place(body);

				if (!roomFor(body)) {
					body->x += stride;
					body->picture = 0;
				} else {
					body->picture = 2;
					body->looks ^= kBodyTurned;
					buildOutline(body);
				}
			} else {
				body->picture = 2;
			}

			body->fineX = body->x * kFraction;
		}
	} else {
		const bool walking = body->picture != 0;

		if (walking && ++body->picture == 10)
			body->picture = 0;

		if (!body->picture || (isEvenMore() && body->picture >= 8)) {
			findNear(body, kAllOnes, body->isTurned() ? 0 : -0xf0, body->isTurned() ? 0xf0 : 0, 0, 0);

			for (Body *seen = body->near; seen; seen = seen->near) {
				int range = -1;

				if (seen->type == kPartMouse) {
					const int dx = seen->x - body->x + 0x10;
					const int dy = seen->y - body->y;

					if (dx > 0 && dx < 0x38 && dy > 0 && dy < 0x28) {
						seen->eaten = true;
						seen->looks |= kBodyGone;
						body->home = true;
						requestSound(kSoundMouse);
					} else {
						range = walking ? 0xc0 : 0x80;
					}
				} else if (seen->type == kPartFishbowl) {
					range = (seen->picture >= 11) ? 0x124 : 0x60;
				}

				if (ABS(seen->nearX) >= range || body->picture)
					continue;

				body->count = 0;
				body->x += stride;
				place(body);

				if (!roomFor(body)) {
					body->x -= stride;
					body->picture = 0;
				} else {
					body->picture = 2;
				}

				body->fineX = body->x * kFraction;
				break;
			}
		}
	}

	if (body->picture != body->picture1)
		place(body);
}

void Simulation::punchAbove(Body *body, int middle) {
	const int at = middle - body->x;
	const bool turned = body->isTurned();

	switch (body->type) {
	case kPartTeeter:
		if (body->picture == kTeeterLeftDown)
			body->run = (at < 0x24) ? 1 : body->run;
		else if (body->picture == kTeeterLevel)
			body->run = (at < 0x28) ? 1 : -1;
		else
			body->run = (at > 0x2c) ? -1 : body->run;
		break;

	case kPartMouseCage:
		startCage(body);
		break;

	case kPartFishbowl:
		breakBowl(body);
		break;

	case kPartBellows:
		if (!body->picture && (turned ? at > 0xc : at < 0x2c))
			body->run = 1;
		break;

	case kPartOutlet:
		if (body->picture >= 4 && at > -2 && at < 0x14)
			flipSwitch(body);
		break;

	case kPartScissors:
		if (!body->picture && (turned ? at > 0x12 : at < 0x18))
			body->run = 1;
		break;

	default:
		break;
	}
}

void Simulation::workJack(Body *body) {
	if (body->picture > 7) {
		if (body->picture != 18)
			body->picture++;
	} else if (body->run) {
		body->picture += body->isTurned() ? -body->run : body->run;

		if (body->picture == 8 || body->picture == -1) {
			body->picture = (body->picture == 8) ? 0 : 7;

			// It only takes so much winding.
			if (++body->count == 6) {
				requestSound(kSoundSpring);
				body->picture = 8;
			}
		}
	}

	if (body->picture != body->picture1)
		place(body);

	if (body->picture < 8 || body->picture > 10)
		return;

	static const int reach[3] = {-21, -34, -59};
	const int middle = body->middleX();

	findIn(body, kAllOnes, 0, 0x1f, reach[body->picture - 8], 0);

	for (Body *other = body->near; other; other = other->near) {
		if (other->isLoose()) {
			const int speed = throwFor(kBlastThrows, other->type);

			other->vx = body->isTurned() ? speed : -speed;
			other->vy = -speed;
		} else {
			punchAbove(other, middle);
		}
	}
}

bool Simulation::turnGears(Body *from, Body *body, bool same, bool jammed) {
	if (body->run) {
		if ((body->run == from->run) != same)
			jammed = true;
	} else {
		body->run = same ? from->run : -from->run;
	}

	if (body->type != kPartGear || body->is(kBodyWorked))
		return jammed;

	body->looks |= kBodyWorked;

	for (int i = 0; i < 5; i++) {
		Body *const next = (i < 4) ? body->link[i] : body->belt;

		if (next && !next->is(kBodyDrives))
			jammed = turnGears(body, next, i == 4, jammed);
	}

	return jammed;
}

void Simulation::moveGears(Body *body, bool jammed) {
	body->picture += body->run;

	if (body->picture == -1)
		body->picture = 3;
	else if (body->picture == 4)
		body->picture = 0;

	body->run = 0;

	for (int i = 0; i < 5; i++) {
		Body *const next = (i < 4) ? body->link[i] : body->belt;

		if (!next || !next->run || next->is(kBodyDrives))
			continue;

		if (jammed)
			next->run = 0;

		if (next->type == kPartGear)
			moveGears(next, jammed);
	}
}

void Simulation::workGear(Body *body) {
	bool jammed = false;

	if (!body->run)
		return;

	body->looks |= kBodyWorked;

	for (int i = 0; i < 4; i++) {
		if (body->link[i])
			jammed = turnGears(body, body->link[i], false, jammed);
	}

	if (jammed)
		body->run = 0;

	moveGears(body, jammed);
}

void Simulation::workFishbowl(Body *body) {
	// The fish goes round and round, and then flaps about.
	if (body->extra < 20)
		body->picture++;

	if (body->picture > 22) {
		body->picture = 14;
		body->extra++;
	} else if (body->picture == 11) {
		body->picture = 0;
	}

	if (body->picture != body->picture1)
		place(body);
}

void Simulation::workBellows(Body *body) {
	body->looks |= kBodyWorked;

	if (body->run == 1) {
		if (body->picture != 2) {
			body->picture++;
			blow(body, body->isTurned() ? -0x800 : 0x800);
		}
	} else if (body->run == -1 && body->picture) {
		body->picture--;
	}

	if (body->picture == body->picture1)
		return;

	buildOutline(body);

	if (body->picture1 != 1)
		requestSound(kSoundTeeter);

	place(body);
}

void Simulation::shoot(Body *from, uint16 type, int x, int y, int backX, int backY, int vy) {
	Body *const shot = newBody(type);

	shot->set(kBodyTurned, type == kPartBullet && from->isTurned());
	setAcross(shot, x);
	shot->x1 = shot->x2 = x + backX;
	shot->y = y;
	shot->y1 = shot->y2 = y + backY;
	setDown(shot, shot->y);
	shot->vx = from->isTurned() ? -kShotSpeed : kShotSpeed;
	shot->vy = vy;
	limitSpeed(shot);
	addPart(shot);
}

void Simulation::workCannon(Body *body) {
	if (!body->run && body->extra > kCatchesFire)
		body->run = 1;

	if (!body->run || body->picture == 11)
		return;

	if (body->picture == 7) {
		if (++body->extra > 3)
			body->picture++;
	} else {
		body->picture++;
	}

	if (body->picture == 8 && body->picture1 != 8)
		requestSound(kSoundCannon);

	if (body->picture == 9) {
		if (body->isTurned())
			shoot(body, kPartCannonball, body->x - 0x30, body->y - 7, 0x18, 8, -0x1000);
		else
			shoot(body, kPartCannonball, body->x + 0x61, body->y - 7, -0x18, 8, -0x1000);
	}

	place(body);
}

void Simulation::workDynamite(Body *body) {
	if (body->extra > kCatchesFire)
		body->run = 1;

	if (!body->run)
		return;

	if (body->picture == 5) {
		explode(body);
		return;
	}

	body->picture++;
	place(body);
}

void Simulation::workBullet(Body *body) {
	if (body->picture == 2) {
		body->looks |= kBodyGone;
	} else if (body->picture == 1) {
		body->picture = 2;
		place(body);
	} else if (ABS(body->vx) != kShotSpeed) {
		body->corners = 0;
		body->picture = 1;
		requestSound(kSoundGunshot);
		place(body);
	}
}

void Simulation::workPlunger(Body *body) {
	if (!body->run)
		return;

	if (body->picture == 1)
		addExplosion(body->x - 0x10 + (body->isTurned() ? 0x60 : 0), body->y);

	if (body->picture < 2) {
		body->picture++;
		place(body);
		buildOutline(body);
	}
}

void Simulation::workFan(Body *body) {
	if (!body->run)
		return;

	if (body->picture == body->picture1)
		requestSound(kSoundFan);

	body->picture = (body->picture + 1) & 3;
	blow(body, body->isTurned() ? -0x1000 : 0x1000);
}

void Simulation::workFlashlight(Body *body) {
	if (!body->run || body->picture)
		return;

	body->picture = 1;
	place(body);
	requestSound(kSoundSwitch);
}

void Simulation::workGenerator(Body *body) {
	if (body->run && geared(body))
		body->run = 0;

	if (body->run) {
		if (body->run > 0)
			body->picture += ((body->picture & 3) == 3) ? -3 : 1;
		else
			body->picture += (body->picture & 3) ? -1 : 3;

		requestSound(kSoundMotor);
		place(body);
	}

	power(body);
}

void Simulation::workPistol(Body *body) {
	if (!body->run || body->picture == 6)
		return;

	body->picture++;
	place(body);

	if (body->picture == 2)
		requestSound(kSoundGunshot);

	if (body->picture == 3) {
		if (body->isTurned())
			shoot(body, kPartBullet, body->x - 0x20, body->y + 3, 0x18, 0, 0);
		else
			shoot(body, kPartBullet, body->x + 0x24, body->y + 3, -0x18, 0, 0);
	}
}

void Simulation::workBulb(Body *body) {
	if (!body->run || (body->picture & 1))
		return;

	body->picture++;
	place(body);
}

void Simulation::workMagnifier(Body *body) {
	const int edge = body->x + (body->isTurned() ? 0 : body->width);
	const int middle = body->y + kGlassMiddle;
	int nearest = kNowhereNear;
	Body *target = nullptr;
	bool lit = false;
	bool kept = false;

	findNear(body, kAllOnes, -kGlassReach, kGlassReach, 0, 0);

	for (Body *other = body->near; other && !(lit && kept); other = other->near) {
		const bool ahead = body->isTurned() ? (other->nearX < 0) : (other->nearX > 0);
		const bool light = other->type == kPartBulb || other->type == kPartFlashlight
			|| other->type == kPartCandle;

		if (light && other->picture && !ahead) {
			lit = !(other->type == kPartFlashlight && other->isTurned() != body->isTurned())
				&& !(other->type == kPartBulb && other->picture == 2);
		} else if ((other->more & kBodyBurns) && !other->picture && !kept && ahead) {
			int x, y;

			fusePoint(other, x, y);

			const int across = ABS(edge - x);

			if (across >= kGlassFocus || ABS(middle - y) > across)
				continue;

			// It stays on what it was already heating.
			kept = other == body->target;

			if (kept || ABS(other->nearX) < nearest) {
				target = other;
				nearest = ABS(other->nearX);
			}
		}
	}

	body->target = lit ? target : nullptr;

	if (body->target) {
		int x, y;

		fusePoint(target, x, y);
		target->extra++;
		_beams.push_back(Beam(x + _originX, y + _originY,
							  body->x + (body->isTurned() ? -1 : 15) + _originX,
							  body->y + 6 + _originY, body->y + 16 + _originY));
	}
}

void Simulation::workMonkey(Body *body) {
	turnBelt(body, body->run);

	if (body->count) {
		if (!--body->count) {
			if (body->picture > 8) {
				startMonkey(body);
				body->picture = 1;
			} else {
				body->picture = 0;
			}
		} else {
			// Knocked silly for a while.
			body->picture++;

			if (body->picture == 9)
				body->picture = 5;
			else if (body->picture == 13)
				body->picture = 9;
		}

		place(body);
	} else if (body->run) {
		body->picture = (body->picture >= 4) ? 1 : body->picture + 1;
		place(body);
	}
}

void Simulation::workGlove(Body *body) {
	if (!body->run || body->picture >= 9)
		return;

	if (!body->picture)
		requestSound(kSoundSpring);

	body->picture++;
	buildOutline(body);
	place(body);

	if (body->picture != 2 && body->picture != 3)
		return;

	static const int reach[2][2] = {{-32, -82}, {80, 130}};
	const int far = reach[body->isTurned() ? 1 : 0][body->picture - 2];

	findIn(body, kAllOnes, body->isTurned() ? 0x30 : far, body->isTurned() ? far : 0, 0, 0x1f);

	for (Body *other = body->near; other; other = other->near) {
		if (other->isLoose() || other->type == kPartFishbowl || other->type == kPartMouseCage)
			other->punched = true;

		if (other->isLoose()) {
			const int speed = throwFor(kPunchThrows, other->type);

			other->vx = body->isTurned() ? speed : -speed;
		} else if (other->type == kPartFishbowl) {
			breakBowl(other);
		} else if (other->type == kPartMouseCage) {
			startCage(other);
		}
	}
}

void Simulation::workRocket(Body *body) {
	// One that is standing by can lie still in the later game.
	if (!isEvenMore())
		body->hit = nullptr;

	if (!body->run && body->extra > kCatchesFire)
		body->run = 1;

	if (!body->run)
		return;

	if (++body->picture == 10)
		body->picture = 7;

	if (body->picture == 6)
		requestSound(kSoundRocket);

	if (body->picture >= 7) {
		body->hit = nullptr;
		body->vy -= 0x400;
		limitSpeed(body);
	}

	place(body);

	if (body->picture >= 7)
		singe(body, -4, 0x12, 0x30, 0x51);
}

void Simulation::workCandle(Body *body) {
	if (!body->run && body->extra > kCatchesFire)
		body->run = 1;

	if (!body->run)
		return;

	body->picture = (body->picture == 5) ? 1 : body->picture + 1;
	place(body);
	singe(body, 9, 0x12, -10, 5);
}

void Simulation::cutRopes(Body *scissors) {
	const Line blade = {scissors->isTurned() ? 0 : 22, 15, scissors->isTurned() ? 16 : 39, 15};

	for (uint i = 0, count = _ropes.size(); i < count; i++) {
		Rope *const rope = _ropes[i];
		Body *const start = rope->end[0];
		Body *from = start;
		Body *to = start->link[rope->slot[0]];
		int fromX = start->drawX + start->tieX[rope->slot[0]] - scissors->x;
		int fromY = start->drawY + start->tieY[rope->slot[0]] - scissors->y;

		// Along the rope, from pulley to pulley, until it runs between the blades.
		for (uint guard = 0; to && guard < _bodies.size(); guard++) {
			const bool last = to == rope->end[1];
			const int side = last ? rope->slot[1] : 0;
			const Line run = {fromX, fromY, to->drawX + to->tieX[side] - scissors->x,
							  to->drawY + to->tieY[side] - scissors->y};
			int x, y;

			if (cross(run, blade, x, y)) {
				Rope *const rest = new Rope();
				Body *const ends[2] = {newBody(kPartLooseEnd), newBody(kPartLooseEnd)};
				Body *const beyond = rope->end[1];

				_ropes.push_back(rest);

				for (int k = 0; k < 2; k++) {
					ends[k]->x = ends[k]->x1 = ends[k]->x2 = x + scissors->x;
					ends[k]->y = ends[k]->y1 = ends[k]->y2 = y + scissors->y;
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

				for (Body *pulley = to; pulley && pulley != beyond && pulley->type == kPartPulley;
					 pulley = pulley->link[0])
					pulley->rope[0] = rest;

				tieLengths(rope);
				tieLengths(rest);

				rope->forgetHistory();
				rest->forgetHistory();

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

void Simulation::workScissors(Body *body) {
	if (!body->run || body->picture)
		return;

	cutRopes(body);
	body->picture++;
	buildOutline(body);
	place(body);
	requestSound(kSoundShears);
}

void Simulation::workSolarPanel(Body *body) {
	body->looks |= kBodyWorked;

	// It only looks up every so often.
	if ((_steps & 7) == 4) {
		body->run = 0;
		findNear(body, kAllOnes, -0x1a, 0x1a, -0x1a, 0x1a);

		for (const Body *other = body->near; other; other = other->near) {
			if (!other->run)
				continue;

			if (other->type == kPartBulb || other->type == kPartCandle || other->type == kPartExplosion
				|| (other->type == kPartFlashlight && other->isTurned() == (other->nearX >= 0)))
				body->run = 1;
		}
	}

	power(body);
}

void Simulation::workTrampoline(Body *body) {
	if (!body->run)
		return;

	body->picture++;

	if (body->picture == 3)
		requestSound(kSoundSpring);

	if (body->picture == 5)
		body->picture = body->run = 0;

	place(body);
}

void Simulation::workWindmill(Body *body) {
	body->run = 0;

	if (body->extra && --body->extra)
		body->run = 1;

	turnBelt(body, body->run ? (body->isTurned() ? -1 : 1) : 0);

	if (body->run) {
		body->picture = (body->picture == 3) ? 0 : body->picture + 1;
		place(body);
	}
}

void Simulation::cutWall(Body *wall, const Body *explosion) {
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
			Body *const rest = newBody(wall->type);

			rest->own = wall->own;
			rest->picture = wall->picture;
			rest->x = across ? to : wall->x;
			rest->y = across ? wall->y : to;
			rest->solidWidth = across ? end - to : wall->solidWidth;
			rest->solidHeight = across ? wall->solidHeight : end - to;
			rest->x1 = rest->x2 = rest->x;
			rest->y1 = rest->y2 = rest->y;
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
		wall->looks |= kBodyGone;
	}

	place(wall);
	buildOutline(wall);
}

void Simulation::workExplosion(Body *body) {
	if (body->picture == 5) {
		body->looks |= kBodyGone;
		return;
	}

	body->picture++;
	place(body);

	if (body->picture != 2)
		return;

	findNear(body, kAllOnes, -0x14, 0x14, -0x18, 0x18);

	for (Body *other = body->near; other; other = other->near) {
		if (other->isLoose()) {
			if (other->type == kPartBalloon)
				other->run = 1;
			else if (other->type == kPartDynamite)
				explode(other);
			else
				launch(other, angleBetween(body, other), throwFor(kBlastThrows, other->type));
		} else if (other->type == kPartBrickWall || other->type == kPartWoodWall) {
			cutWall(other, body);
		} else if (other->type == kPartMouseCage) {
			startCage(other);
		} else if (other->type == kPartFishbowl) {
			breakBowl(other);
		}
	}
}

void Simulation::workMouse(Body *body) {
	if (body->count) {
		body->count--;
		body->picture ^= 1;

		const int stride = body->picture ? 4 : 3;

		body->x += body->isTurned() ? stride : -stride;
	} else if ((body->state & kBodyResting)) {
		int nearest = kNowhereNear;
		int cheese = kNowhereNear;

		findNear(body, kLooseOnes, -0x100, 0x100, -8, 8);

		for (const Body *other = body->near; other; other = other->near) {
			if (other->type == kPartCat) {
				if (ABS(other->nearX) <= 0x80 && ABS(other->nearX) < ABS(nearest))
					nearest = other->nearX;
			} else if (other->type == kPartCheese && ABS(other->nearX) < ABS(cheese)
					   && (body->x < other->x || other->x + body->width < body->x)) {
				cheese = other->nearX;
			}
		}

		// Getting away from a cat goes before getting at the cheese.
		if (nearest == kNowhereNear && cheese != kNowhereNear)
			nearest = -cheese;

		if (nearest != kNowhereNear) {
			body->picture = 1;
			body->count = 5;
			body->set(kBodyTurned, nearest <= 0);
			body->x += body->isTurned() ? 3 : -3;
		}
	}

	if (body->picture != body->picture1) {
		body->fineX = body->x * kFraction;
		place(body);
	}
}

void Simulation::workMotor(Body *body) {
	turnBelt(body, body->run ? (body->isTurned() ? 1 : -1) : 0);

	if (!body->run)
		return;

	if (body->picture == body->picture1)
		requestSound(kSoundMotor);

	if (--body->picture < 0)
		body->picture = 2;
}

void Simulation::swallow(Body *body) {
	if (body->type == kPartBalloon) {
		body->run = 1;
		return;
	}

	body->sucked = true;
	body->looks |= kBodyGone;

	if (body->type == kPartMouse)
		requestSound(kSoundMouse);
}

void Simulation::workVacuum(Body *body) {
	if (!body->run) {
		if (body->picture) {
			body->picture = (body->picture < 5) ? body->picture - 1 : 4;
			place(body);
		}

		return;
	}

	if (body->picture == body->picture1)
		requestSound(kSoundVacuum);

	if (++body->picture == 9)
		body->picture = 5;

	findNear(body, kLooseOnes, 0, 0, 0, 0x40);

	const int middle = body->middleX();
	int pull = 0;

	for (Body *other = body->near; other; other = other->near) {
		if (other->y > body->y + 0x2c) {
			other->state &= ~kBodyResting;

			if (other->y < body->y + 0x2f)
				swallow(other);

			if (other->vy > -0x400) {
				pull = (throwFor(kSuctionPulls, other->type) * (0x50 - ABS(other->nearY))) >> 6;
				other->vy -= pull;
				limitSpeed(other);
				other->vy = MAX<int>(other->vy, -0x400);
			}

			// Once it is off the ground it is drawn in under the hose as well.
			if (other->y != other->y2) {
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
			other->extra = other->run = other->picture = 0;
	}

	place(body);
}

void Simulation::landMel(Body *mel, const Body *other, int angle) {
	if (mel->picture >= kMelFalls && mel->picture < kMelLands) {
		if (other->type != kPartTrampoline && angle >= -0x4000 && angle < 0x4000) {
			mel->picture = kMelLands;
			mel->extra = mel->vy > kMelHurt;

			if (angle == 0) {
				mel->vy = 0;

				if (other->type != kPartConveyor || !other->run)
					mel->vx = 0;
			}
		}
	} else if (mel->picture != kMelDown && (mel->isTurned() ? angle < -0x2000 : angle > 0x2000)) {
		mel->looks ^= kBodyTurned;
	} else {
		return;
	}

	place(mel);
}

void Simulation::workMel(Body *body) {
	if (body->picture < kMelFalls) {
		if (body->y != body->y2 && ABS(body->vy) > kMelTrips) {
			body->picture = kMelFalls;
			requestSound(kSoundMelFalls);
		} else {
			if (++body->picture == kMelFalls)
				body->picture = 0;

			// A belt that is running takes him along instead.
			if (!body->hit || !body->hit->run || body->hit->type != kPartConveyor) {
				const int stride = kMelSteps[body->picture];

				setAcross(body, body->x + (body->isTurned() ? -stride : stride));
				body->vx = 0;
			}
		}
	} else if (body->picture < kMelLands) {
		if (++body->picture == kMelLands)
			body->picture = kMelFalls;
	} else if (body->picture == kMelDown) {
		return;
	} else if (++body->picture == kMelGetsUp && !body->extra) {
		body->picture = 0;
	}

	place(body);

	if (body->picture == kMelDown)
		buildOutline(body);
}

void Simulation::workMelHouse(Body *body) {
	findIn(body, kLooseOnes, 0x24, 0x26, 0x28, 0x32);

	for (Body *other = body->near; other; other = other->near) {
		if (other->type == kPartMel && other->picture < kMelFalls) {
			body->run = 1;
			other->home = true;
			other->looks |= kBodyGone;
		}
	}

	if (!body->run)
		return;

	if (body->picture == 1)
		requestSound(kSoundHouse);

	if (++body->picture == 9)
		body->picture = 6;

	place(body);
}

bool Simulation::hitAlligator(Body *mover, Body *alligator) {
	const int side = mover->hitSide;
	const int at = mover->middleX() - alligator->x;
	bool eats = false, swings = false, lifts = false;

	if (mover->type == kPartMouse || mover->type == kPartMel) {
		if (alligator->isTurned()) {
			eats = side == 1 || (side == 0 && at > 0x40);
			lifts = side == 0 && at < 0x10;
		} else {
			eats = side == 3 || (side == 0 && at < 0x10);
			lifts = side == 0 && at > 0x40;
		}
	} else if (side == 0) {
		if (alligator->isTurned()) {
			swings = at > 0x36;
			lifts = at < 0x10;
		} else {
			swings = at < 0x1a;
			lifts = at > 0x40;
		}
	}

	if (eats) {
		alligator->picture = kAlligatorSwings;
		alligator->extra = 1;
		alligator->home = true;
		mover->eaten = true;
		mover->looks |= kBodyGone;

		if (mover->type == kPartMouse)
			requestSound(kSoundMouse);

		return false;
	}

	if (swings) {
		alligator->picture = kAlligatorSwings;
		mover->vx += alligator->isTurned() ? -0x600 : 0x600;
		mover->vy = -0x1600;
		limitSpeed(mover);
		return false;
	}

	if (lifts) {
		mover->vy = -MAX(ABS<int>(mover->vy), 0x600);
		return false;
	}

	if (side == 2 && alligator->picture < kAlligatorSwings && mover->vy < -0x400)
		alligator->picture = kAlligatorSwings;

	return true;
}

void Simulation::workAlligator(Body *body) {
	body->picture++;

	if (body->picture == kAlligatorBlinks) {
		body->picture = 0;
	} else if (body->picture == kAlligatorChews) {
		if (body->extra)
			requestSound(kSoundAlligator);
		else
			body->picture = 0;
	} else if (body->picture == kAlligatorDone) {
		body->picture = body->extra = 0;
	}

	place(body);

	if (body->picture != kAlligatorHits)
		return;

	const int left = body->isTurned() ? 0x40 : 0;

	findIn(body, kFixedOnes, left, left + 0x10, -0x11, 0);

	for (Body *other = body->near; other; other = other->near) {
		const int at = body->x + left + 8 - other->x;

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
			if (!other->picture && (other->isTurned() ? at > 0x14 : at < 0x24))
				other->run = 1;
			break;

		case kPartOutlet:
			if (other->picture >= 4 && at > -2 && at < 0x14)
				flipSwitch(other);
			break;

		case kPartScissors:
			if (!other->picture && (other->isTurned() ? at > 0x12 : at < 0x18))
				other->run = 1;
			break;

		default:
			break;
		}
	}
}

void Simulation::workTeapot(Body *body) {
	if (body->run) {
		if (body->extra < kTeapotBoils && !body->picture)
			body->extra++;
		else
			body->extra = kTeapotHot;

		if (body->extra == kTeapotHot) {
			if (++body->picture == kSteamOver)
				body->picture = kSteamStarts;

			place(body);
		}

		body->run = 0;
	} else if (body->picture) {
		if (body->extra)
			body->extra--;

		if (!body->extra)
			body->picture = 0;
		else if (++body->picture == kSteamOver)
			body->picture = kSteamStarts;

		place(body);
	}

	if (body->picture < kSteamStarts)
		return;

	if (body->picture == body->picture1)
		requestSound(kSoundKettle);

	// It is pushed back by its own steam.
	if (body->isTurned()) {
		if (body->vx > -0x100)
			body->vx -= 0x20;

		findIn(body, kAllOnes, 0x1e, 0x4b, -0x23, 0);
	} else {
		if (body->vx < 0x100)
			body->vx += 0x20;

		findIn(body, kAllOnes, -0x2d, 0, -0x23, 0);
	}

	for (Body *other = body->near; other; other = other->near) {
		if (other->isLoose()) {
			const int push = throwFor(kSteamPushes, other->type);

			if (body->isTurned()) {
				if (other->vx < 0x600)
					other->vx += push;
			} else if (other->vx > -0x600) {
				other->vx -= push;
			}

			if (other->vy > -0x600)
				other->vy -= push;

			limitSpeed(other);

			if (other->type == kPartCandle)
				other->extra = other->run = other->picture = 0;
		} else if (other->type == kPartWindmill) {
			other->run = 1;
			other->extra = kWindmillTurns;
		} else if (other->type == kPartMouseCage) {
			startCage(other);
		}
	}
}

void Simulation::workBumper(Body *body) {
	if (body->run) {
		requestSound(kSoundBumper);
		body->picture = 1;
		body->run = 0;
	} else if (body->picture) {
		body->picture = 0;
	} else {
		return;
	}

	place(body);
}

} // End of namespace Tim
