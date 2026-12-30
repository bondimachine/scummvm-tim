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

#ifndef AUDIO_MIDIPARSER_HMI_H
#define AUDIO_MIDIPARSER_HMI_H

#include "audio/midiparser_smf.h"

/**
 * MIDI parser for the songs of the HMI Sound Operating System that begin with
 * "HMI-MIDISONG061595", usually found in files ending in .HMI.
 *
 * For the older ones that begin with "HMIMIDI", see MidiParser_HMP.
 *
 * Loading a song that says what part of it repeats sets the loop section.
 * Call clearLoopSection() after loading to play it only once. Branching other
 * than that and the mapping of tracks to devices are not implemented.
 */
class MidiParser_HMI : public MidiParser_SMF {
protected:
	void parseNextEvent(EventInfo &info) override;

	/** Go over a track to make sure all of it can be read, and find its loop. */
	bool scanTrack(const byte *pos, const byte *end, uint32 &length, uint32 &loopStart, uint32 &loopEnd) const;

public:
	MidiParser_HMI(int8 source = -1);

	bool loadMusic(const byte *data, uint32 size) override;

	/** There is nothing in the data to tell where it ends. */
	int32 determineDataSize(Common::SeekableReadStream *stream) override { return -1; }
};

#endif
