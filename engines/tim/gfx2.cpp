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
#include "common/textconsole.h"
#include "graphics/surface.h"

#include "tim/anm.h"
#include "tim/gfx.h"
#include "tim/image.h"
#include "tim/level.h"
#include "tim/sim2.h"
#include "tim/resource.h"

/**
 * How the boards of The Incredible Machine 2 are drawn, whose parts are put
 * together from pictures by files of their own.
 */

namespace Tim {

static const int kTileSize = 16;

/** The pictures for where two walls meet come after the rest of a wall's. */
static const uint kJointFrames = 12;
static const uint kLeastWithJoints = 18;

/** The one kind of wall that has fewer. */
static const uint16 kPoolWall = 118;

/** What fills a stretch of the board with one or two colours. */
static const uint16 kPartBackgroundColor = 127;

/** What a cage is drawn from. */
static const int kCageNearSide = 0;
static const int kCageFarSide = 1;

/** Which of the things that open shears are drawn from is the near blade. */
static const int kShearsNearBlade = 1;

/** Bits of Part::flags3. */
static const uint16 kPartRepeats = 0x80;

const Animation *Renderer::animationForPart(uint16 type) {
	Common::HashMap<uint16, Animation *>::iterator it = _animations.find(type);

	if (it != _animations.end())
		return it->_value;

	Animation *animation = nullptr;
	const Common::String name = partFile(type, true);
	Common::SeekableReadStream *stream = _archive.createReadStreamForMember(Common::Path(name));

	if (stream) {
		animation = new Animation();

		if (!animation->load(*stream)) {
			delete animation;
			animation = nullptr;
		}

		delete stream;
	}

	if (!animation)
		warning("Renderer: no use in %s", name.c_str());

	_animations[type] = animation;

	return animation;
}

Common::String Renderer::fileNamed(const Common::String &name) const {
	static const char *const kKinds[][2] = {{".BMP", ".TBB"}, {".ANM", ".TBA"}, {".RES", ".TBT"}};
	static const char *const kOthers[][2] = {
		{"DESCRIPT.RES", "TOOLTIPS.TBT"}, {"PROGPART.RES", "PROGRAMMABLEPARTS.TBT"}, {"PROFESOR.RES", "PROFESSOR.TBT"},
		{"BINSOLVE.RES", "TYPESOLVED.TBT"}, {"MUSIC.RES", "DIGITALMUSIC.TBT"}, {"SOUND.RES", "SOUNDS.TBT"}
	};

	Common::String latest;

	for (uint i = 0; i < ARRAYSIZE(kKinds); i++) {
		if (name.hasSuffixIgnoreCase(kKinds[i][0]))
			latest = Common::String(name.c_str(), name.size() - 4) + kKinds[i][1];
	}

	for (uint i = 0; i < ARRAYSIZE(kOthers); i++) {
		if (name.equalsIgnoreCase(kOthers[i][0]))
			latest = kOthers[i][1];
	}

	// There may be only the tunes that are for a synthesizer.
	if (latest == "DIGITALMUSIC.TBT" && !_archive.hasFile("SX_1000.WAV") && _archive.hasFile("MIDIMUSIC.TBT"))
		return "MIDIMUSIC.TBT";

	return !latest.empty() && _archive.hasFile(Common::Path(latest)) ? latest : name;
}

const Bitmap *Renderer::bitmapNamed(const Common::String &name) {
	Common::HashMap<Common::String, Bitmap *>::iterator it = _namedBitmaps.find(name);

	if (it != _namedBitmaps.end())
		return it->_value;

	Bitmap *bitmap = nullptr;
	Common::SeekableReadStream *stream = _archive.createReadStreamForMember(Common::Path(fileNamed(name)));

	if (stream) {
		bitmap = new Bitmap();

		if (!bitmap->load(*stream, _transparentColor)) {
			delete bitmap;
			bitmap = nullptr;
		}

		delete stream;
	}

	if (!bitmap)
		warning("Renderer: no use in %s", name.c_str());

	_namedBitmaps[name] = bitmap;

	return bitmap;
}

const Graphics::Surface *Renderer::picture(const Common::String &fileName, uint frame) {
	const Bitmap *const bitmap = bitmapNamed(fileName);

	return bitmap ? bitmap->frame(frame) : nullptr;
}

void Renderer::drawAnimation(Graphics::Surface &dest, const Animation &animation, uint frame, int x, int y) {
	const AnimationFrame *const found = animation.frame(frame);

	if (found)
		drawFrame(dest, animation, frame, x, y, found->width, found->height, false, false);
}

void Renderer::drawFrame(Graphics::Surface &dest, const Animation &animation, uint index, int x, int y,
						 int width, int height, bool flipHoriz, bool flipVert, int only) {
	const AnimationFrame *const frame = animation.frame(index);

	if (!frame)
		return;

	for (uint i = 0; i < frame->steps.size(); i++) {
		const AnimationStep &step = frame->steps[i];

		if (only >= 0 && (int)i != only)
			continue;

		if (step.kind == AnimationStep::kPicture) {
			const Bitmap *const bitmap = bitmapNamed(animation.fileName(step.file));
			const Graphics::Surface *const picture = bitmap ? bitmap->frame(step.picture) : nullptr;

			if (!picture)
				continue;

			int left = frame->x + step.x;
			int top = frame->y + step.y;

			if (flipHoriz)
				left = width - left - picture->w;

			if (flipVert)
				top = height - top - picture->h;

			blit(dest, *picture, x + left, y + top, flipHoriz != step.flipHoriz, flipVert != step.flipVert);
		} else if (step.kind == AnimationStep::kBox) {
			const int near = frame->x + step.x;
			const int above = frame->y + step.y;
			const int left = x + (flipHoriz ? width - near - step.x2 : near);
			const int top = y + (flipVert ? height - above - step.y2 : above);
			const Common::Rect box(left, top, left + step.x2, top + step.y2);

			dest.fillRect(box, color(dest, step.color));
			dest.frameRect(box, color(dest, step.borderColor));
		} else if (step.kind == AnimationStep::kLine) {
			dest.drawLine(x + frame->x + step.x, y + frame->y + step.y, x + frame->x + step.x2, y + frame->y + step.y2,
						  color(dest, step.color));
		}
	}
}

/** Whether a wall lies, rather than stands. */
static bool liesDown(const Part &part) {
	return part.width1 > kTileSize || part.height1 == kTileSize;
}

/** Whether a part can be made longer both ways, a tile at a time. */
static bool madeOfTiles(const Part &part) {
	const uint16 both = kPartWider | kPartTaller;

	return (part.flags2 & both) == both && !(part.flags3 & kPartRepeats);
}

/** The first of the pictures of where walls meet, or as many as there are. */
static uint firstJoint(const Animation &animation, uint16 type) {
	const uint count = animation.frameCount();

	if (type == kPoolWall)
		return count - 1;

	return count >= kLeastWithJoints ? count - kJointFrames : count;
}

void Renderer::drawTiles(Graphics::Surface &dest, const Part &part, const Animation &animation) {
	const uint joints = firstJoint(animation, part.type);
	const AnimationFrame *const end = animation.frame(0);
	const bool lies = end && part.height1 == end->height;
	uint standing = 0;

	// There is an end, some that go one after the other, and another end: for
	// one that lies and then for one that stands.
	for (uint i = 0; i < animation.sequences().size(); i++) {
		if (animation.sequences()[i] < joints)
			standing = MAX<uint>(standing, animation.sequences()[i]);
	}

	const uint first = lies ? 0 : standing;
	const uint last = (lies ? standing : joints) - 1;

	if (last < first + 2)
		return;

	const int count = (lies ? part.width1 : part.height1) / kTileSize;

	for (int i = 0; i < count; i++) {
		uint tile = first + 1 + (i - 1) % (last - first - 1);

		if (!i)
			tile = first;
		else if (i == count - 1)
			tile = last;

		// One that is turned about has its other side out.
		drawFrame(dest, animation, tile, part.x + _originX + (lies ? i * kTileSize : 0),
				  part.y + _originY + (lies ? 0 : i * kTileSize), lies ? kTileSize : part.width1,
				  lies ? part.height1 : kTileSize, !lies && part.flipVert(), lies && part.flipVert());
	}
}

void Renderer::drawJoints(Graphics::Surface &dest, const Common::Array<Part> &parts, const Part &part) {
	if (!madeOfTiles(part) || part.type == kPoolWall)
		return;

	const Animation *const animation = animationForPart(part.type);

	if (!animation)
		return;

	const uint joints = firstJoint(*animation, part.type);

	if (joints == animation->frameCount())
		return;

	const bool lies = liesDown(part);

	for (uint i = 0; i < parts.size(); i++) {
		const Part &other = parts[i];

		if (other.placement == kPlacementBin || !madeOfTiles(other) || liesDown(other) == lies)
			continue;

		// The end of this one has to be against the side of the other, and
		// it shows on that one whether it is at its near end, along it, or
		// at its far end.
		const int at = lies ? part.y : part.x;
		const int side = lies ? other.y : other.x;
		const int length = lies ? other.height1 : other.width1;

		if (at < side || at >= side + length)
			continue;

		const uint where = at == side ? 0 : at + kTileSize == side + length ? 2 : 1;
		const int start = lies ? part.x : part.y;
		const int end = start + (lies ? part.width1 : part.height1);
		const int near = lies ? other.x : other.y;

		for (uint k = 0; k < 2; k++) {
			if (k ? end != near : start != near + kTileSize)
				continue;

			const uint joint = lies ? where * 2 + k : 6 + 3 * k + where;

			drawFrame(dest, *animation, joints + joint, (lies ? other.x : part.x) + _originX,
					  (lies ? part.y : other.y) + _originY, kTileSize, kTileSize, false, false);
		}
	}
}

void Renderer::drawAnimatedPart(Graphics::Surface &dest, const Part &part, int only) {
	const Common::Rect place(part.x + _originX, part.y + _originY,
							 part.x + _originX + part.width1, part.y + _originY + part.height1);
	const Common::Rect shown = place.findIntersectingRect(Common::Rect(dest.w, dest.h));

	if (part.type == kPartBackgroundColor) {
		const byte index = part.behavior & 0x0f;
		const byte otherIndex = (part.behavior >> 4) & 0x0f;
		const uint32 one = color(dest, index);
		const uint32 other = color(dest, otherIndex);

		for (int y = shown.top; y < shown.bottom; y++) {
			for (int x = shown.left; x < shown.right; x++)
				dest.setPixel(x, y, otherIndex && !((x + y) & 1) ? other : one);
		}

		return;
	}

	const Animation *const animation = animationForPart(part.type);

	if (!animation)
		return;

	if (madeOfTiles(part)) {
		drawTiles(dest, part, *animation);
		return;
	}

	const uint index = animation->frameFor(part.appearance);
	const AnimationFrame *const frame = animation->frame(index);

	if (!frame)
		return;

	if ((part.flags3 & kPartRepeats) && frame->width && frame->height) {
		if (shown.isEmpty())
			return;

		Graphics::Surface area = dest.getSubArea(shown);

		// They go by where they are on the screen, not in the part.
		for (int y = shown.top - shown.top % frame->height; y < shown.bottom; y += frame->height) {
			for (int x = shown.left - shown.left % frame->width; x < shown.right; x += frame->width)
				drawFrame(area, *animation, index, x - shown.left, y - shown.top, frame->width, frame->height, false, false);
		}

		return;
	}

	drawFrame(dest, *animation, index, place.left, place.top, part.width2, part.height2,
			  part.flipHoriz(), part.flipVert(), only);
}

/** What is in a box is between its two sides. */
void Renderer::drawBoxSide(Graphics::Surface &dest, const Part &part, bool near) {
	const Animation *const animation = animationForPart(part.type);
	Part side = part;

	if (!animation)
		return;

	// Either all of them have the far side as well, after the near ones, or it
	// is the near side that comes after, and the last of them is closed.
	if (animation->frameCount() >= 2 * kBoxKinds) {
		if (!near)
			side.appearance += kBoxKinds;
	} else if (part.appearance == kBoxKinds - 1) {
		if (!near)
			return;
	} else if (near) {
		side.appearance += kBoxKinds;
	}

	drawAnimatedPart(dest, side);
}

/** How far forward a part is shown, from the back. */
enum Depth {
	kDepthBackdrop,
	kDepthScenery,
	kDepthBehind,
	kDepthFixed,
	kDepthStriped,
	kDepthSmall,
	kDepthLoose,
	kNumDepths
};

static Depth depthOf(const Part &part) {
	if (part.flags3 & kPartScenery)
		return part.flags3 & kPartRepeats ? kDepthBackdrop : kDepthScenery;

	if (part.placement == kPlacementMoving)
		return kDepthLoose;

	if (part.isPulley())
		return kDepthSmall;

	switch (part.type) {
	case kPartCautionWall:
		return kDepthStriped;

	// These stand on or hang from the rest.
	case kPartJackInTheBox:
	case kPartHook:
	case kPartMatch:
	case kPartBulb:
	case kPartBoxingGlove:
	case kPartMagnifier:
	case kPartCurvedPipe:
	case kPartFlint:
	case kPartPoolCue:
		return kDepthSmall;

	// Things are plugged into these, or go in or onto them.
	case kPartOutlet:
	case kPartGenerator:
	case kPartSolarPanel:
	case kPartTrampoline:
	case kPartMelHouse:
	case kPartMouseHole:
	case kPartMirror:
	case kPartLaserOutlet:
	case kPartElectricPlug:
	case kPartLaserDetector:
		return kDepthBehind;

	default:
		return kDepthFixed;
	}
}

void Renderer::drawAnimatedParts(Graphics::Surface &dest, const Common::Array<Part> &parts,
		const Common::Array<LightRun> *lights) {
	const Bitmap *const knot = bitmapNamed(partFile(kPartRope, false));

	_animated = true;

	for (uint depth = 0; depth < kNumDepths; depth++) {
		Common::Array<uint> order;

		// The first of them are in front, but what is fixed goes by how far
		// down it starts.
		for (int i = (int)parts.size() - 1; i >= 0; i--) {
			if (parts[i].placement == kPlacementBin || parts[i].isLink() || depthOf(parts[i]) != depth)
				continue;

			uint at = order.size();

			while (depth == kDepthFixed && at > 0 && parts[order[at - 1]].y > parts[i].y)
				at--;

			order.insert_at(at, i);
		}

		// The far side of a cage goes behind what is in it.
		for (uint i = 0; i < order.size(); i++) {
			if (parts[order[i]].type == kPartBirdcage)
				drawAnimatedPart(dest, parts[order[i]], kCageFarSide);
		}

		for (uint i = 0; i < order.size(); i++) {
			if (parts[order[i]].type == kPartBirdcage)
				continue;

			if (parts[order[i]].type == kPartBox)
				drawBoxSide(dest, parts[order[i]], false);
			else
				drawAnimatedPart(dest, parts[order[i]]);

			for (uint j = 0; lights && j < lights->size(); j++) {
				const LightRun &light = (*lights)[j];

				for (uint k = 1; k < light.points.size() && light.part == order[i]; k++)
					dest.drawLine(light.points[k - 1].x, light.points[k - 1].y, light.points[k].x, light.points[k].y,
								  color(dest, light.color));
			}
		}

		for (uint i = 0; i < order.size(); i++) {
			if (parts[order[i]].type == kPartBirdcage)
				drawAnimatedPart(dest, parts[order[i]], kCageNearSide);
		}

		for (int i = (int)parts.size() - 1; i >= 0 && depth == kDepthStriped; i--) {
			if (parts[i].placement != kPlacementBin)
				drawJoints(dest, parts, parts[i]);
		}
	}

	for (int i = (int)parts.size() - 1; i >= 0; i--) {
		if (parts[i].type == kPartBox && parts[i].placement != kPlacementBin)
			drawBoxSide(dest, parts[i], true);
	}

	drawLinks(dest, parts, knot ? knot->frame(0) : nullptr);

	// A rope goes between the blades of what is there to cut it, if that
	// comes after it.
	for (int i = (int)parts.size() - 1; i >= 0 && parts[i].type != kPartRope && parts[i].type != kPartSteelCable; i--) {
		if ((parts[i].type == kPartScissors || parts[i].type == kPartSnips) && !parts[i].appearance
			&& parts[i].placement != kPlacementBin)
			drawAnimatedPart(dest, parts[i], kShearsNearBlade);
	}
}

} // End of namespace Tim
