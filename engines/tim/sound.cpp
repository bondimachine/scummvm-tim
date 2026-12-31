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

#include "audio/adlib_ms.h"
#include "audio/mididrv.h"
#include "audio/mididrv_ms.h"
#include "audio/mt32gm.h"
#include "audio/midiparser.h"

#include "common/algorithm.h"
#include "common/array.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/memstream.h"
#include "common/stream.h"
#include "common/textconsole.h"

#include "tim/detection.h"
#include "tim/decompress.h"
#include "tim/resource.h"
#include "tim/sound.h"

namespace Tim {

// --- the ".SX" sound bank -------------------------------------------------

/** Chunk tags are four characters followed by a size. */
static const uint kChunkHeaderSize = 8;

/** A chunk whose size has this bit set holds other chunks rather than data. */
static const uint32 kContainerFlag = 0x80000000;

SoundBank::SoundBank() : _file(nullptr), _fileSize(0) {
}

SoundBank::~SoundBank() {
	free(_file);
}

Common::String SoundBank::nameFor(uint16 id) const {
	Common::HashMap<uint16, Entry>::const_iterator it = _entries.find(id);

	return (it == _entries.end()) ? Common::String() : it->_value.name;
}

bool SoundBank::open(TimArchive &archive, const Common::String &fileName) {
	Common::SeekableReadStream *stream = archive.createReadStreamForMember(Common::Path(fileName));

	if (!stream) {
		warning("SoundBank: the archive holds no %s", fileName.c_str());
		return false;
	}

	_fileSize = (uint32)stream->size();
	_file = (byte *)malloc(_fileSize);

	if (!_file || stream->read(_file, _fileSize) != _fileSize) {
		warning("SoundBank: could not read %s", fileName.c_str());
		delete stream;
		return false;
	}

	delete stream;

	// Walk the chunks, stepping into containers rather than over them.
	uint32 pos = 0;

	while (pos + kChunkHeaderSize <= _fileSize) {
		const uint32 rawSize = READ_LE_UINT32(_file + pos + 4);
		const uint32 size = rawSize & ~kContainerFlag;
		const bool container = (rawSize & kContainerFlag) != 0;
		const byte *tag = _file + pos;

		if (!memcmp(tag, "INF:", 4)) {
			// A count, then one entry per sound giving its number and where
			// in the file its data chunk starts. The byte between them has
			// not been identified.
			const byte *inf = _file + pos + kChunkHeaderSize;
			const uint16 count = READ_LE_UINT16(inf + 2);
			const byte *entry = inf + 5;

			for (uint16 i = 0; i < count; i++, entry += 6) {
				if ((uint32)(entry + 6 - _file) > _fileSize)
					break;

				const uint16 id = READ_LE_UINT16(entry);

				_entries[id].offset = READ_LE_UINT32(entry + 2);
				_ids.push_back(id);
			}
		} else if (!memcmp(tag, "TAG:", 4)) {
			const byte *table = _file + pos + kChunkHeaderSize;
			const uint16 count = READ_LE_UINT16(table);
			const byte *entry = table + 2;

			for (uint16 i = 0; i < count; i++) {
				if ((uint32)(entry + 2 - _file) > _fileSize)
					break;

				const uint16 id = READ_LE_UINT16(entry);

				entry += 2;

				const char *name = (const char *)entry;

				while ((uint32)(entry - _file) < _fileSize && *entry)
					entry++;

				_entries[id].name = Common::String(name, (const char *)entry);
				entry++;
			}
		}

		pos += kChunkHeaderSize + (container ? 0 : size);
	}

	debugC(1, kDebugResource, "SoundBank: %s holds %d sound(s)", fileName.c_str(), (int)_ids.size());

	return !_ids.empty();
}

byte *SoundBank::loadSound(uint16 id, uint32 &size) {
	size = 0;

	Common::HashMap<uint16, Entry>::const_iterator it = _entries.find(id);

	if (it == _entries.end() || !it->_value.offset)
		return nullptr;

	const uint32 chunk = it->_value.offset;

	if (chunk + kChunkHeaderSize + 9 > _fileSize)
		return nullptr;

	const uint32 chunkSize = READ_LE_UINT32(_file + chunk + 4) & ~kContainerFlag;
	const byte *payload = _file + chunk + kChunkHeaderSize;

	// Each sound repeats its own number, then two bytes not yet identified,
	// then the compression method and the size it unpacks to.
	const byte compression = payload[4];
	const uint32 unpackedSize = READ_LE_UINT32(payload + 5);

	if (compression != 3) {
		warning("SoundBank: sound %d uses compression %d, which is not supported", id, compression);
		return nullptr;
	}

	if (!unpackedSize || chunkSize < 9)
		return nullptr;

	byte *unpacked = (byte *)malloc(unpackedSize);

	if (!unpacked)
		return nullptr;

	const uint32 produced = decompressLzHuf(unpacked, unpackedSize, payload + 9, chunkSize - 9);

	if (produced != unpackedSize) {
		warning("SoundBank: sound %d unpacked to %d bytes of the %d it claims",
				id, produced, unpackedSize);
		free(unpacked);
		return nullptr;
	}

	size = unpackedSize;

	return unpacked;
}

// --- turning a sound into a standard MIDI file ----------------------------

/** The sound's own header, before the list of sound cards. */
static const uint kSoundHeaderSize = 2;

/** Each channel begins with this much setup before its first event. */
static const uint kChannelHeaderSize = 4;

/** A delta of this length means a long wait and no event. */
static const byte kLongRest = 0xf8;
static const uint kLongRestTicks = 240;

/** The sound stops, or goes back to the beginning, here. */
static const byte kEndOfChannel = 0xfc;

/** A channel that tells the player what to do, and what it says to mark where to go back to. */
static const byte kControlChannel = 15;
static const byte kLoopHere = 127;

/** The game's music runs at sixty ticks a second. */
static const uint kTicksPerSecond = 60;

/** General MIDI, which every one of the game's sounds carries. */
static const byte kDriverGeneralMidi = 7;
static const byte kDriverAdLib = 0;

namespace {

/** One event, with the time it falls at counted from the start. */
struct TimedEvent {
	uint32 tick;
	uint32 order; ///< keeps events at the same tick in the order they were read
	byte data[3];
	byte length;
};

bool earlierThan(const TimedEvent &a, const TimedEvent &b) {
	return (a.tick != b.tick) ? (a.tick < b.tick) : (a.order < b.order);
}

/** Append a value in the variable length form a MIDI file uses. */
void writeVariableLength(Common::Array<byte> &out, uint32 value) {
	byte buffer[4];
	int count = 0;

	buffer[count++] = value & 0x7f;
	value >>= 7;

	while (value) {
		buffer[count++] = (value & 0x7f) | 0x80;
		value >>= 7;
	}

	while (count)
		out.push_back(buffer[--count]);
}

void writeUint32BE(Common::Array<byte> &out, uint32 value) {
	out.push_back((value >> 24) & 0xff);
	out.push_back((value >> 16) & 0xff);
	out.push_back((value >> 8) & 0xff);
	out.push_back(value & 0xff);
}

} // End of anonymous namespace

byte *convertSoundToSmf(const byte *data, uint32 size, uint32 &smfSize, uint32 *loopFrom, uint32 *loopTo) {
	smfSize = 0;

	if (loopFrom)
		*loopFrom = 0;

	if (!data || size < kSoundHeaderSize + 2)
		return nullptr;

	// Walk the list of sound cards and take the General MIDI one, falling
	// back on the AdLib one. In this game they point at the same channels.
	Common::Array<uint32> chosen;
	uint pos = kSoundHeaderSize;
	byte chosenDriver = 0xff;

	while (pos < size && data[pos] != 0xff) {
		const byte driver = data[pos++];

		Common::Array<uint32> parts;

		while (pos + 6 <= size && data[pos] != 0xff) {
			const uint16 offset = READ_LE_UINT16(data + pos + 2);
			const uint16 length = READ_LE_UINT16(data + pos + 4);

			parts.push_back(((uint32)offset << 16) | length);
			pos += 6;
		}

		pos++; // the 0xff that ends this card's channels

		const bool better = (chosenDriver != kDriverGeneralMidi) &&
							(driver == kDriverGeneralMidi || driver == kDriverAdLib);

		if (better && !parts.empty()) {
			chosen = parts;
			chosenDriver = driver;
		}
	}

	if (chosen.empty())
		return nullptr;

	// Read every channel, keeping the time each event falls at.
	Common::Array<TimedEvent> events;
	uint32 order = 0;

	for (uint i = 0; i < chosen.size(); i++) {
		const uint32 offset = chosen[i] >> 16;
		const uint32 length = chosen[i] & 0xffff;

		if (offset + length > size || length <= kChannelHeaderSize)
			continue;

		uint at = offset + kChannelHeaderSize;
		const uint end = offset + length;

		uint32 tick = 0;
		byte status = 0;

		while (at < end) {
			const byte delta = data[at++];

			if (delta == kLongRest) {
				tick += kLongRestTicks;
				continue;
			}

			tick += delta;

			if (at >= end)
				break;

			if (data[at] & 0x80) {
				status = data[at++];

				if (status == kEndOfChannel)
					break;
			}

			if (!(status & 0x80))
				break;

			const byte command = status & 0xf0;
			const uint needed = (command == 0xc0 || command == 0xd0) ? 1 : 2;

			if (at + needed > end)
				break;

			// The last channel is not for the sound card. All that matters
			// here is where a tune goes on from once it is over.
			if ((status & 0x0f) == kControlChannel) {
				if (command == 0xc0 && data[at] == kLoopHere && loopFrom)
					*loopFrom = tick;

				at += needed;
				continue;
			}

			TimedEvent event;

			event.tick = tick;
			event.order = order++;
			event.data[0] = status;
			event.data[1] = data[at];
			event.data[2] = (needed > 1) ? data[at + 1] : 0;
			event.length = (byte)(needed + 1);

			events.push_back(event);
			at += needed;
		}
	}

	if (events.empty())
		return nullptr;

	Common::sort(events.begin(), events.end(), earlierThan);

	// Write it out as a single track file. One tick of the game is one tick
	// of the file, so the tempo is set to make sixty of them a second.
	Common::Array<byte> track;
	const uint32 microsecondsPerBeat = 1000000;

	writeVariableLength(track, 0);
	track.push_back(0xff);
	track.push_back(0x51);
	track.push_back(0x03);
	track.push_back((microsecondsPerBeat >> 16) & 0xff);
	track.push_back((microsecondsPerBeat >> 8) & 0xff);
	track.push_back(microsecondsPerBeat & 0xff);

	uint32 previous = 0;

	for (uint i = 0; i < events.size(); i++) {
		writeVariableLength(track, events[i].tick - previous);
		previous = events[i].tick;

		for (uint k = 0; k < events[i].length; k++)
			track.push_back(events[i].data[k]);
	}

	if (loopTo)
		*loopTo = previous;

	// It is over a tick later, for the parser to go back before that.
	writeVariableLength(track, loopTo ? 1 : 0);
	track.push_back(0xff);
	track.push_back(0x2f);
	track.push_back(0x00);

	Common::Array<byte> file;

	file.push_back('M'); file.push_back('T'); file.push_back('h'); file.push_back('d');
	writeUint32BE(file, 6);
	file.push_back(0); file.push_back(0);              // one track, played as one
	file.push_back(0); file.push_back(1);
	file.push_back(0); file.push_back(kTicksPerSecond); // ticks per beat
	file.push_back('M'); file.push_back('T'); file.push_back('r'); file.push_back('k');
	writeUint32BE(file, track.size());

	for (uint i = 0; i < track.size(); i++)
		file.push_back(track[i]);

	byte *out = (byte *)malloc(file.size());

	if (!out)
		return nullptr;

	for (uint i = 0; i < file.size(); i++)
		out[i] = file[i];

	smfSize = file.size();

	debugC(1, kDebugResource, "convertSoundToSmf: card %d, %d channel(s), %d event(s), %d bytes",
		   chosenDriver, (int)chosen.size(), (int)events.size(), (int)smfSize);

	return out;
}

bool getSampledSound(const byte *data, uint32 size, uint16 &rate,
					 const byte *&samples, uint32 &length) {
	rate = 0;
	samples = nullptr;
	length = 0;

	if (!data || size < kSoundHeaderSize + 2)
		return false;

	// Find the first channel of the first card listed.
	uint pos = kSoundHeaderSize;

	if (data[pos] == 0xff)
		return false;

	pos++;

	if (pos + 6 > size || data[pos] == 0xff)
		return false;

	const uint32 offset = READ_LE_UINT16(data + pos + 2);
	const uint32 partSize = READ_LE_UINT16(data + pos + 4);

	if (offset + partSize > size || partSize < kChannelHeaderSize + 8)
		return false;

	// A recording announces itself right after the channel's two byte start.
	const byte *part = data + offset + 2;

	if (READ_LE_UINT16(part) != 0x00fe)
		return false;

	rate = READ_LE_UINT16(part + 2);
	length = READ_LE_UINT16(part + 4);

	const uint16 first = READ_LE_UINT16(part + 6);

	samples = part + 10 + first;

	if (!rate || !length || (uint32)(samples + length - data) > size)
		return false;

	return true;
}

// --- playing it -----------------------------------------------------------

/**
 * Files made for Windows 3 have every tune twice: all of it in the first ten
 * channels, and in the last four a simpler one for cards that cannot do as
 * much, with its drums in the last. This lets only one of them through.
 */
class TuneChooser : public MidiDriver_BASE {
public:
	TuneChooser(MidiDriver_BASE &driver, bool simple) : _driver(driver), _simple(simple) {}

	void send(uint32 b) override { send(-1, b); }

	void send(int8 source, uint32 b) override {
		static const uint kFirstSimple = 12, kSimpleDrums = 15, kDrums = 9;

		const uint channel = b & 0x0f;

		if ((b & 0xf0) != 0xf0 && (channel >= kFirstSimple) != _simple)
			return;

		_driver.send(source, _simple && channel == kSimpleDrums ? (b & ~0x0f) | kDrums : b);
	}

	void sysEx(const byte *msg, uint16 length) override { _driver.sysEx(msg, length); }
	uint16 sysExNoDelay(const byte *msg, uint16 length) override { return _driver.sysExNoDelay(msg, length); }
	void metaEvent(int8 source, byte type, const byte *data, uint16 length) override { _driver.metaEvent(source, type, data, length); }
	void stopAllNotes(bool stopSustainedNotes) override { _driver.stopAllNotes(stopSustainedNotes); }
	bool isReady(int8 source) override { return _driver.isReady(source); }

private:
	MidiDriver_BASE &_driver;
	bool _simple;
};

SoundPlayer::SoundPlayer() :
		_driver(nullptr), _chooser(nullptr), _musicParser(nullptr), _effectParser(nullptr),
		_musicSmf(nullptr), _effectSmf(nullptr), _songs(kSongsInBank) {
}

SoundPlayer::~SoundPlayer() {
	if (_driver)
		_driver->setTimerCallback(nullptr, nullptr);

	if (_musicParser) {
		_musicParser->unloadMusic();
		_musicParser->setMidiDriver(nullptr);
		delete _musicParser;
	}

	if (_effectParser) {
		_effectParser->unloadMusic();
		_effectParser->setMidiDriver(nullptr);
		delete _effectParser;
	}

	if (_driver) {
		_driver->close();
		delete _driver;
	}

	delete _chooser;
	free(_musicSmf);
	free(_effectSmf);
}

bool SoundPlayer::open(SongFormat songs) {
	const MidiDriver::DeviceHandle device =
		MidiDriver::detectDevice(MDT_MIDI | MDT_ADLIB | MDT_PREFER_GM);

	// Only a driver that takes more than one source can play an effect
	// without stopping the music.
	switch (MidiDriver::getMusicType(device)) {
	case MT_ADLIB:
		_driver = new MidiDriver_ADLIB_Multisource(OPL::Config::kOpl2);
		break;

	case MT_GM:
	case MT_MT32:
		_driver = new MidiDriver_MT32GM(MidiDriver::getMusicType(device));
		break;

	default:
		_driver = new MidiDriver_NULL_Multisource();
		break;
	}

	if (!_driver || _driver->open() != 0) {
		warning("SoundPlayer: no MIDI device could be opened");
		delete _driver;
		_driver = nullptr;
		return false;
	}

	_driver->setSourceType(kSourceMusic, MidiDriver_Multisource::SOURCE_TYPE_MUSIC);
	_driver->setSourceType(kSourceEffect, MidiDriver_Multisource::SOURCE_TYPE_SFX);

	_songs = songs;
	_musicParser = songs == kSongsHmi ? MidiParser::createParser_HMI(kSourceMusic) : MidiParser::createParser_SMF(kSourceMusic);

	if (songs == kSongsForWindows)
		_chooser = new TuneChooser(*_driver, MidiDriver::getMusicType(device) == MT_ADLIB);

	_musicParser->setMidiDriver(_chooser ? _chooser : _driver);
	_musicParser->setTimerRate(_driver->getBaseTempo());

	_effectParser = MidiParser::createParser_SMF(kSourceEffect);
	_effectParser->setMidiDriver(_driver);
	_effectParser->setTimerRate(_driver->getBaseTempo());

	_driver->setTimerCallback(this, &onTimer);

	debugC(1, kDebugResource, "SoundPlayer: opened %s",
		   MidiDriver::getDeviceString(device, MidiDriver::kDriverName).c_str());

	return true;
}

void SoundPlayer::onTimer(void *self) {
	((SoundPlayer *)self)->tick();
}

void SoundPlayer::tick() {
	if (_musicParser)
		_musicParser->onTimer();

	if (_effectParser)
		_effectParser->onTimer();
}

void SoundPlayer::start(MidiParser *parser, byte *&slot, const byte *data, uint32 size, bool loop) {
	if (!parser)
		return;

	parser->unloadMusic();
	free(slot);
	slot = nullptr;

	uint32 smfSize = 0;
	uint32 loopFrom = 0, loopTo = 0;
	byte *smf = convertSoundToSmf(data, size, smfSize, &loopFrom, &loopTo);

	if (!smf)
		return;

	// The parser reads from this as it plays, so it has to outlive the call.
	slot = smf;

	if (!parser->loadMusic(slot, smfSize)) {
		warning("SoundPlayer: the converted sound would not load");
		free(slot);
		slot = nullptr;
		return;
	}

	parser->property(MidiParser::mpAutoLoop, loop ? 1 : 0);

	if (loop)
		parser->setLoopSection(loopFrom, loopTo);
	else
		parser->clearLoopSection();

	parser->setTrack(0);
}

void SoundPlayer::playMusic(const byte *data, uint32 size) {
	if (_songs != kSongsInBank) {
		stopMusic();

		// The parser takes these as they are, and knows how they loop.
		_musicSmf = _musicParser ? (byte *)malloc(size) : nullptr;

		if (!_musicSmf)
			return;

		memcpy(_musicSmf, data, size);
		_musicParser->property(MidiParser::mpAutoLoop, 1);

		if (!_musicParser->loadMusic(_musicSmf, size))
			stopMusic();

		return;
	}

	start(_musicParser, _musicSmf, data, size, true);
}

void SoundPlayer::playEffect(const byte *data, uint32 size) {
	start(_effectParser, _effectSmf, data, size, false);
}

void SoundPlayer::stopMusic() {
	if (_musicParser)
		_musicParser->unloadMusic();

	free(_musicSmf);
	_musicSmf = nullptr;
}

void SoundPlayer::syncVolume() {
	if (_driver)
		_driver->syncSoundSettings();
}

bool SoundPlayer::isMusicPlaying() const {
	return _musicParser && _musicParser->isPlaying();
}

bool SoundPlayer::isEffectPlaying() const {
	return _effectParser && _effectParser->isPlaying();
}

} // End of namespace Tim
