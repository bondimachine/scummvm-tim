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

#include "common/path.h"
#include "common/str.h"
#include "common/stream.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "tim/image.h"
#include "tim/kinds.h"
#include "tim/maths.h"
#include "tim/resource.h"
#include "tim/shapes.h"

namespace Tim {

static const uint32 kPartChunk = MKTAG('P', 'A', 'R', ':');
static const uint32 kPropertiesChunk = MKTAG('P', 'R', 'O', 'P');
static const uint16 kLatestVersion = 0x149;

/** What a part weighs if its file has nothing to say about it. */
static const int kHeavy = 1000;

/** Which other ways round a part has outlines for. */
static const uint16 kTurnsAbout = 8;
static const uint16 kTurnsOver = 0x10;

/** There to be looked at, and in nothing's way. */
static const uint16 kScenery = 0x1000;

/** The kind that all ramps have their outlines from. */
static const uint16 kRamp = 2;

/** The last corner of an outline. */
static const uint16 kLastCorner = 0x4000;

/** Balls and bullets that are shot go at this speed at the most. */
static const int kShotTop = 0x3000;
static const int kUsualTop = 0x2600;

/** What a part starts out with. */
struct Traits {
	uint16 flags1;
	uint16 flags2;
	uint16 flags3;
	int16 solidWidth;
	int16 solidHeight;
};

static const Traits kTraits[] = {
	{0x0000, 0x0000, 0x8008, 0, 0},
	{0x4000, 0x0180, 0x2000, 32, 16},
	{0x4600, 0x0080, 0x0000, 32, 32},
	{0x4400, 0x000c, 0x0000, 0, 0},
	{0x0020, 0x0004, 0x8408, 0, 0},
	{0x4000, 0x0081, 0x0000, 48, 16},
	{0x4400, 0x0801, 0x8000, 0, 0},
	{0x4000, 0x0004, 0x0008, 0, 0},
	{0x4000, 0x0000, 0x0000, 0, 0},
	{0x0020, 0x0004, 0x8008, 0, 0},
	{0x0400, 0x8000, 0x8008, 0, 0},
	{0x4400, 0x0001, 0x8000, 0, 0},
	{0x4000, 0x0001, 0x0000, 32, 32},
	{0x4000, 0x0000, 0x8008, 0, 0},
	{0x4400, 0x0000, 0x8008, 0, 0},
	{0x4600, 0x0000, 0x800c, 0, 0},
	{0x0420, 0x0000, 0x800c, 0, 0},
	{0x0000, 0x0000, 0x0008, 0, 0},
	{0x4200, 0x0000, 0x0002, 0, 0},
	{0x4000, 0x0004, 0x8008, 0, 0},
	{0x4200, 0x0004, 0x0008, 0, 0},
	{0x4400, 0x0000, 0x8009, 0, 0},
	{0x4000, 0x0001, 0x000a, 0, 0},
	{0x4400, 0x0004, 0x8408, 0, 0},
	{0x4400, 0x0000, 0x0008, 0, 0},
	{0x4400, 0x0805, 0x8008, 0, 0},
	{0x0400, 0x0000, 0x0008, 0, 0},
	{0x4000, 0x0000, 0x8009, 0, 0},
	{0x0600, 0x0000, 0x800c, 0, 0},
	{0x4000, 0x0000, 0x000a, 0, 0},
	{0x4000, 0x0000, 0x0008, 0, 0},
	{0x4400, 0x0801, 0x8008, 0, 0},
	{0x4600, 0x0000, 0x0000, 0, 0},
	{0x0000, 0x0004, 0x0008, 0, 0},
	{0x4400, 0x0801, 0x8009, 0, 0},
	{0x4600, 0x0000, 0x0008, 0, 0},
	{0x0420, 0x8000, 0x8408, 0, 0},
	{0x4e00, 0x0000, 0x0000, 0, 0},
	{0x4000, 0x0000, 0x8408, 0, 0},
	{0x4400, 0x0000, 0x8000, 0, 0},
	{0x0420, 0x0000, 0x8008, 0, 0},
	{0x0000, 0x0000, 0x8408, 0, 0},
	{0x4000, 0x0000, 0x8000, 0, 0},
	{0x4000, 0x0000, 0x0400, 0, 0},
	{0x4400, 0x0004, 0x8008, 0, 0},
	{0x0020, 0x0004, 0x800c, 0, 0},
	{0x0000, 0x0000, 0x840c, 0, 0},
	{0x4400, 0x0000, 0x8409, 0, 0},
	{0x4000, 0x0001, 0x0000, 16, 16},
	{0x4600, 0x0805, 0x0008, 0, 0},
	{0x4200, 0x0005, 0x0008, 0, 0},
	{0x4600, 0x0000, 0x8009, 0, 0},
	{0x4000, 0x0000, 0x040a, 0, 0},
	{0x4800, 0x0180, 0x0000, 48, 38},
	{0x4800, 0x0000, 0x0000, 80, 80},
	{0x0400, 0x0000, 0x8008, 0, 0},
	{0x4600, 0x0000, 0x1008, 0, 0},
	{0x4000, 0x0180, 0x1000, 64, 64},
	{0x4000, 0x0000, 0x1008, 0, 0},
	{0x4600, 0x0000, 0x8008, 0, 0},
	{0x4200, 0x0180, 0x2000, 32, 32},
	{0x4600, 0x0000, 0x8000, 0, 0},
	{0x4000, 0x0180, 0x1080, 64, 64},
	{0x4000, 0x0180, 0x1080, 96, 80},
	{0x4000, 0x0180, 0x1080, 80, 48},
	{0x4000, 0x0180, 0x1480, 48, 48},
	{0x4400, 0x0000, 0x1008, 0, 0},
	{0x4400, 0x0000, 0x8408, 0, 0},
	{0x0020, 0x0000, 0x800c, 0, 0}
};

/** Which of those goes with each kind. */
static const byte kTraitsOf[kLaterKindCount] = {
	0, 1, 2, 3, 4, 5, 6, 7, 8, 0, 8, 9, 10, 11, 12, 13, 14, 9, 15, 16,
	17, 18, 19, 20, 21, 14, 22, 23, 0, 19, 24, 25, 17, 26, 27, 14, 28, 14, 29, 30,
	31, 17, 10, 0, 0, 16, 1, 32, 1, 33, 34, 21, 0, 35, 36, 13, 1, 37, 38, 0,
	1, 39, 40, 41, 30, 0, 13, 27, 0, 42, 28, 43, 17, 39, 0, 44, 8, 14, 13, 45,
	46, 47, 1, 1, 1, 1, 48, 41, 37, 49, 50, 51, 51, 51, 35, 35, 52, 53, 54, 2,
	2, 2, 2, 8, 8, 8, 8, 27, 4, 55, 56, 57, 57, 57, 56, 58, 24, 59, 60, 61,
	29, 62, 63, 62, 64, 1, 2, 65, 66, 66, 66, 66, 66, 66, 58, 58, 38, 67, 68, 3,
	66, 66, 66, 56, 66, 66, 66, 66, 13
};

Kind::Kind() :
		density(0), mass(kHeavy), bounce(0), friction(0), width(0), height(0),
		leastWidth(0), leastHeight(0), mostWidth(0), mostHeight(0), solidWidth(0),
		solidHeight(0), flags1(0), flags2(0), flags3(0), pull(0), top(0), shapesEachWay(0), isThere(true) {
}

/** Work out which way the sides of an outline face. */
static void faceSides(Shape &shape) {
	const uint count = shape.corners.size();

	for (uint i = 0; i < count; i++) {
		Corner &corner = shape.corners[i];
		const Corner &next = shape.corners[(i + 1) % count];
		Line side = {corner.x, corner.y, next.x, next.y};

		lengthen(side);
		corner.angle = wrap(0xc000 - angleOf(side.x2 - side.x1, side.y2 - side.y1));
	}
}

bool Kind::load(Common::SeekableReadStream &stream, bool wide) {
	if (stream.readUint32BE() != kPartChunk)
		return false;

	stream.readUint32LE(); // how much there is

	if (stream.readUint32BE() != kPropertiesChunk || stream.readUint16LE() > kLatestVersion)
		return false;


	const uint16 type = stream.readUint16LE();

	density = stream.readUint16LE();
	mass = stream.readSint16LE();
	bounce = stream.readSint16LE();
	friction = stream.readSint16LE();
	stream.skip(2); // how fast it goes
	leastWidth = stream.readSint16LE();
	leastHeight = stream.readSint16LE();
	mostWidth = stream.readSint16LE();
	mostHeight = stream.readSint16LE();
	width = stream.readSint16LE();
	height = stream.readSint16LE();

	if (!mass)
		mass = kHeavy;

	const uint16 flags = stream.readUint16LE();
	const uint count = stream.readUint16LE();
	const uint total = stream.readUint16LE();

	shapesEachWay = count;
	shapes.clear();

	for (uint i = 0; i < count; i++) {
		Shape shape;

		shape.width = stream.readSint16LE();
		shape.height = stream.readSint16LE();

		uint16 mark = 0;

		// All of them count as having as many corners, even when one has more.
		while (!(mark & kLastCorner) && !stream.eos()) {
			Corner corner;

			mark = stream.readUint16LE();
			corner.x = wide ? stream.readUint16LE() : stream.readSint16LE();
			corner.y = wide ? stream.readUint16LE() : stream.readSint16LE();

			if (shape.corners.size() < total / count)
				shape.corners.push_back(corner);
		}

		if (stream.eos() || stream.err())
			return false;

		faceSides(shape);
		shapes.push_back(shape);
	}

	if (flags & kTurnsAbout)
		addMirrored(type, true, false);

	if (flags & kTurnsOver)
		addMirrored(type, false, true);

	if ((flags & kTurnsAbout) && (flags & kTurnsOver))
		addMirrored(type, true, true);

	return true;
}

void Kind::addMirrored(uint16 type, bool horiz, bool vert) {
	for (uint i = 0; i < shapesEachWay; i++) {
		const Shape from = shapes[i];
		const uint count = from.corners.size();
		Shape shape = from;
		int across = width;

		// Those of a ramp are each for one of another length.
		if (type == kRamp) {
			across = 0;

			for (uint k = 0; k < count; k++)
				across = MAX<int>(across, from.corners[k].x + 1);
		}

		// Turned one way only, it has to be gone round from the other end.
		for (uint k = 0; k < count; k++) {
			const Corner &corner = from.corners[horiz != vert ? count - 1 - k : k];

			shape.corners[k].x = horiz ? across - corner.x - 1 : corner.x;
			shape.corners[k].y = vert ? height - corner.y - 1 : corner.y;
		}

		faceSides(shape);
		shapes.push_back(shape);
	}
}

bool Kinds::load(TimArchive &archive, bool wide) {
	_wide = wide;

	for (uint i = 0; i < kLaterKindCount; i++) {
		const Traits &traits = kTraits[kTraitsOf[i]];
		const Common::String name = Common::String::format("PART%d.PAR", i);
		Common::SeekableReadStream *const stream = archive.createReadStreamForMember(Common::Path(name));
		const bool loaded = stream && _kinds[i].load(*stream, wide);

		// The demos have only those that they need.
		const bool leftOut = !stream && i;

		delete stream;

		if (!loaded && !leftOut) {
			warning("Kinds: no use in %s", name.c_str());
			return false;
		}

		_kinds[i].isThere = !leftOut;
		_kinds[i].flags1 = traits.flags1;
		_kinds[i].flags2 = traits.flags2;
		_kinds[i].flags3 = traits.flags3;
		_kinds[i].solidWidth = traits.solidWidth;
		_kinds[i].solidHeight = traits.solidHeight;

		// The third game goes by the last of all scenery for the rest of it.
		if (wide && (traits.flags3 & kScenery))
			_kinds[i].mass = kHeavy;
	}

	// All the ramps are the same, whatever they are made of.
	static const byte kRamps[] = {0x63, 0x64, 0x65, 0x66, 0x7e};

	for (uint i = 0; i < ARRAYSIZE(kRamps); i++) {
		_kinds[kRamps[i]].shapes = _kinds[kRamp].shapes;
		_kinds[kRamps[i]].shapesEachWay = _kinds[kRamp].shapesEachWay;
	}

	// And so are the lasers.
	for (uint i = 0x5c; i <= 0x5d; i++) {
		_kinds[i].shapes = _kinds[0x5b].shapes;
		_kinds[i].shapesEachWay = _kinds[0x5b].shapesEachWay;
	}

	_count = kKindCount;

	for (uint i = kLaterKindCount; i < kKindCount; i++)
		loadScenery(archive, i);

	return true;
}

/** The rest of the scenery has pictures and nothing else. */
void Kinds::loadScenery(TimArchive &archive, uint16 type) {
	static const uint16 kUsual = 141, kStretched = 121;
	static const uint16 kThoseStretched[] = {203, 205, 271, 280};
	static const int kSizeAt = 18;

	Common::SeekableReadStream *stream = archive.createReadStreamForMember(Common::Path(Common::String::format("PART%d.TBB", type)));
	const bool older = !stream;

	if (older)
		stream = archive.createReadStreamForMember(Common::Path(Common::String::format("PART%d.BMP", type)));

	bool stretched = false;

	for (uint i = 0; i < ARRAYSIZE(kThoseStretched); i++)
		stretched |= type == kThoseStretched[i];

	Kind &kind = _kinds[type];

	kind = _kinds[stretched ? kStretched : kUsual];

	// There are numbers that nothing has.
	kind.isThere = stream != nullptr;

	if (!stream)
		return;

	if (older) {
		Bitmap bitmap;

		kind.isThere = bitmap.load(*stream, 0) && bitmap.frame(0);

		if (kind.isThere) {
			kind.width = bitmap.frame(0)->w;
			kind.height = bitmap.frame(0)->h;
		}
	} else {
		stream->seek(kSizeAt);
		kind.width = stream->readSint16LE();
		kind.height = stream->readSint16LE();
		kind.isThere = !stream->err() && !stream->eos();
	}

	delete stream;
}

void Kinds::loadFirst() {
	for (uint i = 0; i < kLaterKindCount; i++) {
		const Material &material = materialOf(i);

		_kinds[i].density = material.density;
		_kinds[i].mass = material.mass;
		_kinds[i].bounce = material.bounce;
		_kinds[i].friction = material.friction;
	}
}

static int thicknessOf(int airPressure) {
	return airPressure < 70 ? airPressure >> 1 : airPressure * 16;
}

int Kinds::pullFor(int density, int gravity, int airPressure) {
	const int air = thicknessOf(airPressure);

	if (gravity < 140)
		gravity = (gravity >> 2) + 1;
	else if (gravity > 278)
		gravity *= 2;

	if (density == air)
		return 0;

	if (density > air)
		return gravity - gravity * air / density;

	return density * gravity / air - gravity;
}

void Kinds::setGravity(int gravity, int airPressure) {
	for (uint i = 0; i < _count; i++) {
		_kinds[i].pull = pullFor(_kinds[i].density, gravity, airPressure);
		_kinds[i].top = kUsualTop - thicknessOf(airPressure);
	}

	// What is shot goes straight, or is let fall by something else.
	static const byte kWeightless[] = {0x14, 0x20, 0x21, 0x3f, 0x4f, 0x6d};

	for (uint i = 0; i < ARRAYSIZE(kWeightless); i++)
		_kinds[kWeightless[i]].pull = 0;

	_kinds[0x14].top = kShotTop;
	_kinds[0x2b].top = kShotTop;
}

} // End of namespace Tim
