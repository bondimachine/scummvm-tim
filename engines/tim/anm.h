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

#ifndef TIM_ANM_H
#define TIM_ANM_H

#include "common/array.h"
#include "common/hashmap.h"
#include "common/scummsys.h"
#include "common/str.h"

namespace Common {
class SeekableReadStream;
}

namespace Tim {

/** One of the things a frame of an animation is put together from. */
struct AnimationStep {
	enum Kind {
		kPicture = 2,
		kBox = 3,
		kLine = 4,
		kSound = 5,
		kLatestSound = 6,
		kLaterSound = 8 ///< Turned into kSound as they are read
	};

	Kind kind;

	/** The picture's file and place in it, or else a sound. */
	uint16 file;
	uint16 picture;

	int16 x;
	int16 y;

	/** The size of a box, or where a line ends. */
	int16 x2;
	int16 y2;

	byte borderColor;
	byte color;

	bool flipHoriz;
	bool flipVert;

	AnimationStep() : kind(kPicture), file(0), picture(0), x(0), y(0), x2(0), y2(0),
		borderColor(0), color(0), flipHoriz(false), flipVert(false) {}
};

struct AnimationFrame {
	int16 x;
	int16 y;
	uint16 width;
	uint16 height;
	Common::Array<AnimationStep> steps;

	AnimationFrame() : x(0), y(0), width(0), height(0) {}
};

/**
 * An ".ANM" file, which says how the parts of The Incredible Machine 2 are
 * put together from the pictures in its ".BMP" files.
 */
class Animation {
public:
	bool load(Common::SeekableReadStream &stream);

	uint frameCount() const { return _frames.size(); }

	/** The frame at a place, or nullptr if there are not so many. */
	const AnimationFrame *frame(uint index) const;

	/** The frame that goes with how a part looks, which may be in another order. */
	uint frameFor(uint appearance) const;

	/** How many looks it has, which can use the same frame more than once. */
	uint length() const { return _order.empty() ? _frames.size() : _order.size(); }

	/** The first frames of the sequences there are, in order. */
	const Common::Array<uint16> &sequences() const { return _sequences; }

	/**
	 * What starts at a frame: the number of a sequence, 0 if none does, or
	 * -1 if there is no such frame.
	 */
	int sequenceAt(int frame) const;

	/** Where a sequence starts, or how many frames there are for -1. */
	int startOf(int sequence) const;

	/** The name of one of the files its pictures are in. */
	Common::String fileName(uint16 file) const;

private:
	bool loadFrames(Common::SeekableReadStream &stream, uint32 size);
	bool loadSteps(Common::SeekableReadStream &stream, AnimationFrame &frame);
	void loadFileNames(Common::SeekableReadStream &stream);

	Common::Array<uint16> _order;
	Common::Array<uint16> _sequences;
	Common::Array<uint16> _sequenceIds;
	Common::Array<AnimationFrame> _frames;
	Common::HashMap<uint16, Common::String> _files;
};

} // End of namespace Tim

#endif
