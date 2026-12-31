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

#include "common/endian.h"
#include "common/stream.h"
#include "common/textconsole.h"

#include "tim/anm.h"

namespace Tim {

static const uint32 kFramesChunk = MKTAG('A', 'N', 'M', ':');
static const uint32 kFilesChunk = MKTAG('T', 'A', 'G', ':');

/** From this version on there is some more to say in a few places. */
static const uint16 kLaterVersion = 0x3ea;
static const uint16 kLatestVersion = 0x3ed;

bool Animation::load(Common::SeekableReadStream &stream) {
	_order.clear();
	_sequences.clear();
	_sequenceIds.clear();
	_frames.clear();
	_files.clear();

	while (stream.pos() + 8 <= stream.size()) {
		const uint32 tag = stream.readUint32BE();
		const uint32 size = stream.readUint32LE();
		const int64 end = stream.pos() + size;

		if (end > stream.size())
			return false;

		if (tag == kFramesChunk) {
			if (!loadFrames(stream, size))
				return false;
		} else if (tag == kFilesChunk) {
			loadFileNames(stream);
		}

		stream.seek(end);
	}

	return !_frames.empty() && !stream.err();
}

bool Animation::loadFrames(Common::SeekableReadStream &stream, uint32 size) {
	const int64 end = stream.pos() + size;

	stream.readUint16LE(); // what kind of file it is

	const uint16 version = stream.readUint16LE();
	const uint numOrder = stream.readUint16LE();
	const uint numFrames = stream.readUint16LE();
	const uint numSequences = stream.readUint16LE();

	stream.skip(6); // how much there is of steps, and the size of it all

	if (version >= kLaterVersion)
		stream.skip(version >= kLatestVersion ? 8 : 6);

	if (stream.pos() + numOrder * 2 + numFrames * 10 + numSequences * 4 > end)
		return false;

	for (uint i = 0; i < numOrder; i++)
		_order.push_back(stream.readUint16LE());

	Common::Array<uint16> starts;

	for (uint i = 0; i < numFrames; i++) {
		AnimationFrame frame;

		frame.x = stream.readSint16LE();
		frame.y = stream.readSint16LE();
		frame.width = stream.readUint16LE();
		frame.height = stream.readUint16LE();
		starts.push_back(stream.readUint16LE());

		if (version >= kLaterVersion)
			stream.readUint16LE();

		_frames.push_back(frame);
	}

	for (uint i = 0; i < numSequences; i++) {
		_sequences.push_back(stream.readUint16LE());
		_sequenceIds.push_back(stream.readUint16LE());
	}

	const int64 steps = stream.pos();

	for (uint i = 0; i < numFrames; i++) {
		// Frames can share their steps, and count to them in words.
		stream.seek(steps + starts[i] * 2);

		if (stream.pos() > end || !loadSteps(stream, _frames[i]))
			return false;
	}

	return true;
}

bool Animation::loadSteps(Common::SeekableReadStream &stream, AnimationFrame &frame) {
	while (stream.pos() + 2 <= stream.size()) {
		const uint16 kind = stream.readUint16LE();
		AnimationStep step;

		step.kind = (AnimationStep::Kind)kind;

		switch (kind) {
		case 0:
		case 1:
			return true;

		case AnimationStep::kPicture: {
			step.file = stream.readUint16LE();
			step.picture = stream.readUint16LE();
			step.x = stream.readSint16LE();
			step.y = stream.readSint16LE();

			const uint16 flip = stream.readUint16LE();

			step.flipHoriz = (flip & 2) != 0;
			step.flipVert = (flip & 1) != 0;
			break;
		}

		case AnimationStep::kBox:
			step.x = stream.readSint16LE();
			step.y = stream.readSint16LE();
			step.x2 = stream.readSint16LE();
			step.y2 = stream.readSint16LE();
			step.borderColor = stream.readUint16LE() & 0xff;
			step.color = stream.readUint16LE() & 0xff;
			break;

		case AnimationStep::kLine:
			step.x = stream.readSint16LE();
			step.y = stream.readSint16LE();
			step.x2 = stream.readSint16LE();
			step.y2 = stream.readSint16LE();
			step.color = stream.readUint16LE() & 0xff;
			break;

		case AnimationStep::kSound:
			step.file = stream.readUint16LE();
			break;

		case AnimationStep::kLatestSound:
			step.kind = AnimationStep::kSound;
			step.file = stream.readUint16LE();
			stream.skip(2); // always 0
			break;

		case AnimationStep::kLaterSound:
			step.kind = AnimationStep::kSound;
			step.file = stream.readUint16LE();
			stream.skip(4); // what these are for is not known
			break;

		default:
			warning("Animation: unknown step %d", kind);
			return false;
		}

		frame.steps.push_back(step);
	}

	return !stream.err();
}

void Animation::loadFileNames(Common::SeekableReadStream &stream) {
	const uint count = stream.readUint16LE();

	for (uint i = 0; i < count && !stream.eos(); i++) {
		const uint16 file = stream.readUint16LE();

		_files[file] = stream.readString();
	}
}

const AnimationFrame *Animation::frame(uint index) const {
	return index < _frames.size() ? &_frames[index] : nullptr;
}

uint Animation::frameFor(uint appearance) const {
	return appearance < _order.size() ? _order[appearance] : appearance;
}

int Animation::sequenceAt(int frame) const {
	if (frame < 0 || (uint)frame >= length())
		return -1;

	for (uint i = 0; i < _sequences.size() && _sequenceIds[i]; i++) {
		if (_sequences[i] == frame)
			return _sequenceIds[i];
	}

	return 0;
}

int Animation::startOf(int sequence) const {
	if (sequence == -1)
		return length();

	for (uint i = 0; i < _sequences.size() && _sequenceIds[i]; i++) {
		if (_sequenceIds[i] == sequence)
			return _sequences[i];
	}

	return 0;
}

Common::String Animation::fileName(uint16 file) const {
	return _files.getValOrDefault(file);
}

} // End of namespace Tim
