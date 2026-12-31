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

#ifndef TIM_SOUND_H
#define TIM_SOUND_H

#include "common/array.h"
#include "common/hash-str.h"
#include "common/hashmap.h"
#include "common/scummsys.h"
#include "common/str.h"

namespace Audio {
class Mixer;
}

namespace Common {
class SeekableReadStream;
}

class MidiDriver_BASE;
class MidiDriver_Multisource;
class MidiParser;

namespace Tim {

class TimArchive;

/**
 * The sounds and music the game ships, held in one ".SX" file.
 *
 * The file is a "SND:" container holding an "INF:" index, one "DAT:" chunk
 * per sound, and a "TAG:" table naming them. Sounds numbered below a hundred
 * are effects and the rest are music; a puzzle names the track it wants by
 * the same number, so the index is what ties the two together.
 *
 * Each "DAT:" chunk holds the sound compressed with Dynamix's method three,
 * which is LZSS paired with an adaptive Huffman coder.
 */
class SoundBank {
public:
	SoundBank();
	~SoundBank();

	/** Read the index and the names out of the given ".SX" file. */
	bool open(TimArchive &archive, const Common::String &fileName);

	/** The numbers of every sound in the file, in the order it lists them. */
	const Common::Array<uint16> &ids() const { return _ids; }

	/** The name the file gives a sound, or an empty string. */
	Common::String nameFor(uint16 id) const;

	/** Whether a number belongs to a music track rather than an effect. */
	static bool isMusic(uint16 id) { return id >= kFirstMusicId; }

	/**
	 * Decompress one sound.
	 *
	 * The caller owns the returned block and should free() it. Returns
	 * nullptr if the sound is missing or will not decompress.
	 */
	byte *loadSound(uint16 id, uint32 &size);

private:
	/** Music tracks are numbered from here up; effects are below it. */
	static const uint16 kFirstMusicId = 1000;

	struct Entry {
		uint32 offset;
		Common::String name;

		Entry() : offset(0) {}
	};

	Common::HashMap<uint16, Entry> _entries;
	Common::Array<uint16> _ids;
	byte *_file;
	uint32 _fileSize;
};

/**
 * Turn one of the game's sounds into a standard MIDI file.
 *
 * A sound holds the same music once per sound card, as a list of channels
 * each carrying its own stream of MIDI events with one byte delta times.
 * Merging those streams onto a single track gives something ScummVM's own
 * MIDI parser can play, which saves teaching it this arrangement.
 *
 * A tune need not go back to its very beginning once it is over, so where it
 * goes on from and up to where is given too, in ticks.
 *
 * The caller owns the block that comes back and should free() it.
 */
byte *convertSoundToSmf(const byte *data, uint32 size, uint32 &smfSize, uint32 *loopFrom = nullptr, uint32 *loopTo = nullptr);

/**
 * Whether a sound is a recording rather than notes, and where it is.
 *
 * Most of the game's sounds are played on the sound card, but a couple are
 * recordings held straight after the same track table, marked by a word of
 * 0x00fe and followed by the rate and length.
 */
bool getSampledSound(const byte *data, uint32 size, uint16 &rate,
					 const byte *&samples, uint32 &length);

/** What the music comes as. */
enum SongFormat {
	kSongsInBank,
	kSongsHmi,
	kSongsMidi,
	kSongsForWindows ///< likewise, but with each tune in there twice
};

/**
 * Plays the game's music and its effects.
 *
 * Both go to one device, because ScummVM allows only a single OPL chip to be
 * running. The device is asked for two sources instead, so that a ball
 * bouncing does not cut the music off.
 */
class SoundPlayer {
public:
	SoundPlayer();
	~SoundPlayer();

	/**
	 * Open a MIDI device. Returns false if none could be had.
	 *
	 * The tunes are from a SoundBank, or else are files of the kind that @p songs is.
	 */
	bool open(SongFormat songs = kSongsInBank);

	/** Start a tune, which plays until something else replaces it. */
	void playMusic(const byte *data, uint32 size);

	/** Start an effect over whatever the music is doing. */
	void playEffect(const byte *data, uint32 size);

	void stopMusic();

	/** Take up a change in the volume settings. */
	void syncVolume();

	bool isMusicPlaying() const;
	bool isEffectPlaying() const;

private:
	enum Source {
		kSourceMusic = 0,
		kSourceEffect = 1
	};

	static void onTimer(void *self);
	void tick();

	/** Load a sound into one of the two parsers. */
	void start(MidiParser *parser, byte *&slot, const byte *data, uint32 size, bool loop);

	MidiDriver_Multisource *_driver;
	MidiDriver_BASE *_chooser; ///< goes between the music and that
	MidiParser *_musicParser;
	MidiParser *_effectParser;

	/** The converted files, which the parsers read from as they play. */
	byte *_musicSmf;
	byte *_effectSmf;

	SongFormat _songs;
};

} // End of namespace Tim

#endif
