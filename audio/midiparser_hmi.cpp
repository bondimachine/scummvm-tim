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

#include "audio/midiparser_hmi.h"

#include "common/endian.h"
#include "common/textconsole.h"
#include "common/util.h"

static const char kSongHeader[] = "HMI-MIDISONG061595";
static const char kTrackHeader[] = "HMI-MIDITRACK";

static const uint32 kSongTicksPerSecond = 0xd4;
static const uint32 kSongTrackCount = 0xe4;
static const uint32 kSongTrackTable = 0xe8;
static const uint32 kSongHeaderSize = 0xec;
static const uint32 kTrackDataOffset = 0x57;
static const uint32 kTrackHeaderSize = 0x5b;

/** Starts the events that are for the player rather than the device. */
static const byte kControlEvent = 0xfe;

enum HmiControl {
	kControlBranchPoint = 0x10,
	kControlSmallData = 0x12,
	kControlLargeData = 0x13,
	kControlLoopStart = 0x14,
	kControlLoopEnd = 0x15
};

/**
 * How much there is to a control event after the byte with its type, or 0 if it is not known.
 * The data has to hold at least 3 bytes.
 */
static uint32 controlSize(byte type, const byte *data) {
	switch (type) {
	case kControlBranchPoint:
		return 2 + 1 + data[2] + 4;
	case kControlSmallData:
	case kControlLoopStart:
		return 2;
	case kControlLargeData:
	case kControlLoopEnd:
		return 6;
	default:
		return 0;
	}
}

MidiParser_HMI::MidiParser_HMI(int8 source) : MidiParser_SMF(source) {
}

void MidiParser_HMI::parseNextEvent(EventInfo &info) {
	Tracker::SubtrackStatus &track = _position._subtracks[info.subtrack];
	const byte *const start = track._playPos;
	const byte *pos = start;
	uint32 delta = readVLQ(pos);

	// The base class need not know of the control events, so skip them.
	while (*pos == kControlEvent) {
		pos += 2;
		pos += controlSize(pos[-1], pos);
		delta += readVLQ(pos);
	}

	const byte status = (*pos & 0x80) ? *pos : track._runningStatus;

	if ((status & 0xf0) != 0x90) {
		// The rest is as in a standard MIDI file. The delta has been read
		// already, so leave just the last byte of it.
		track._playPos = pos - 1;
		MidiParser_SMF::parseNextEvent(info);
		info.start = start;
		info.delta = delta;
		return;
	}

	if (*pos & 0x80)
		pos++;

	info.start = start;
	info.delta = delta;
	info.event = status;
	info.basic.param1 = *pos++;
	info.basic.param2 = *pos++;
	// Notes come with how long they last, and have no event for their end.
	info.length = MAX<uint32>(readVLQ(pos), 1);

	track._runningStatus = status;
	track._playPos = pos;
}

/** Read a variable length value without going past the end. */
static bool readLength(const byte *&pos, const byte *end, uint32 &value) {
	value = 0;

	for (int i = 0; i < 4 && pos < end; i++) {
		const byte next = *pos++;

		value = (value << 7) | (next & 0x7f);

		if (!(next & 0x80))
			return true;
	}

	return false;
}

bool MidiParser_HMI::scanTrack(const byte *pos, const byte *end, uint32 &length,
							   uint32 &loopStart, uint32 &loopEnd) const {
	uint32 tick = 0;
	byte status = 0;

	while (true) {
		uint32 value;

		if (!readLength(pos, end, value) || pos >= end)
			return false;

		tick += value;

		const bool control = *pos == kControlEvent;

		if (control) {
			if (end - pos < 5)
				return false;

			const byte type = pos[1];
			const uint32 size = controlSize(type, pos + 2);

			if (!size) {
				warning("MidiParser_HMI: unknown control event %02x", type);
				return false;
			}

			if (type == kControlLoopStart)
				loopStart = tick;
			else if (type == kControlLoopEnd)
				loopEnd = tick;

			value = 2 + size;
		} else {
			if (*pos & 0x80)
				status = *pos++;

			switch (status >> 4) {
			case 0xc:
			case 0xd:
				value = 1;
				break;
			case 0x8:
			case 0xa:
			case 0xb:
			case 0xe:
				value = 2;
				break;
			case 0x9:
				if (end - pos < 2)
					return false;

				pos += 2;

				if (!readLength(pos, end, value))
					return false;

				value = 0;
				break;
			case 0xf: {
				if (status != 0xff && status != 0xf0)
					return false;

				if (pos >= end)
					return false;

				const bool last = status == 0xff && *pos == 0x2f;

				if (status == 0xff)
					pos++;

				if (!readLength(pos, end, value))
					return false;

				if (last) {
					length = tick;
					return true;
				}
				break;
			}
			default:
				return false;
			}
		}

		if (value > (uint32)(end - pos))
			return false;

		pos += value;
	}
}

bool MidiParser_HMI::loadMusic(const byte *data, uint32 size) {
	unloadMusic();

	if (size < kSongHeaderSize || memcmp(data, kSongHeader, sizeof(kSongHeader) - 1)) {
		warning("MidiParser_HMI: could not find the header of the song");
		return false;
	}

	const uint32 ticksPerSecond = READ_LE_UINT16(data + kSongTicksPerSecond);
	const uint32 count = READ_LE_UINT32(data + kSongTrackCount);
	const uint32 table = READ_LE_UINT32(data + kSongTrackTable);

	if (!ticksPerSecond || !count || count > MAXIMUM_SUBTRACKS) {
		warning("MidiParser_HMI: cannot handle %d tracks at %d ticks a second", (int)count, (int)ticksPerSecond);
		return false;
	}

	if (table > size || count * 4 > size - table)
		return false;

	uint32 length = 0;
	uint32 loopStart = 0;
	uint32 loopEnd = 0;

	for (uint32 i = 0; i < count; i++) {
		const uint32 start = READ_LE_UINT32(data + table + i * 4);

		if (start > size || size - start < kTrackHeaderSize ||
				memcmp(data + start, kTrackHeader, sizeof(kTrackHeader) - 1)) {
			warning("MidiParser_HMI: could not find track %d", (int)i);
			return false;
		}

		const uint32 first = READ_LE_UINT32(data + start + kTrackDataOffset);
		uint32 trackLength = 0;

		if (first > size - start ||
				!scanTrack(data + start + first, data + size, trackLength, loopStart, loopEnd)) {
			warning("MidiParser_HMI: could not read track %d", (int)i);
			return false;
		}

		_tracks[0][i] = data + start + first;
		length = MAX(length, trackLength);
	}

	_numTracks = 1;
	_numSubtracks[0] = count;

	// As in the other parsers, the data is not copied, and has to persist.
	resetTracking();
	_ppqn = ticksPerSecond;
	setTempo(1000000);
	setTrack(0);

	// Without an end the loop is up to that of the last track. Give it only
	// if there is something after it, for the parser to notice it went by.
	if (loopEnd > loopStart)
		setLoopSection(loopStart, loopEnd < length ? loopEnd : 0);

	return true;
}

MidiParser *MidiParser::createParser_HMI(int8 source) { return new MidiParser_HMI(source); }
