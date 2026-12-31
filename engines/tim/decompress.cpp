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
#include "common/scummsys.h"
#include "common/util.h"

#include "tim/decompress.h"

namespace Tim {

uint32 decompressRle(byte *dest, uint32 destSize, const byte *src, uint32 srcSize) {
	uint32 from = 0;
	uint32 to = 0;

	while (from < srcSize && to < destSize) {
		const byte code = src[from++];
		const uint32 count = MIN<uint32>(code & 0x7f, destSize - to);

		if (code & 0x80) {
			if (from >= srcSize)
				break;

			memset(dest + to, src[from++], count);
		} else {
			if (from + count > srcSize)
				break;

			memcpy(dest + to, src + from, count);
			from += count;
		}

		to += count;
	}

	return to;
}

// Okumura's LZHUF. The window is four kilobytes preset to spaces, matches run
// from three to sixty two bytes, and every literal and match length shares one
// adaptive Huffman tree that is reordered as symbols are seen. Match offsets
// use a fixed table instead.

static const int kWindowSize = 4096;
static const int kMaxMatch = 60;
static const int kThreshold = 2;
static const int kSymbolCount = 256 - kThreshold + kMaxMatch;
static const int kTreeSize = kSymbolCount * 2 - 1;
static const int kRoot = kTreeSize - 1;
static const uint16 kMaxFrequency = 0x8000;

/** Top six bits of a match offset, by the byte that introduces it. */
static const byte kOffsetHigh[256] = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
	0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02,
	0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
	0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05,
	0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07,
	0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09, 0x09,
	0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0a, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b,
	0x0c, 0x0c, 0x0c, 0x0c, 0x0d, 0x0d, 0x0d, 0x0d, 0x0e, 0x0e, 0x0e, 0x0e, 0x0f, 0x0f, 0x0f, 0x0f,
	0x10, 0x10, 0x10, 0x10, 0x11, 0x11, 0x11, 0x11, 0x12, 0x12, 0x12, 0x12, 0x13, 0x13, 0x13, 0x13,
	0x14, 0x14, 0x14, 0x14, 0x15, 0x15, 0x15, 0x15, 0x16, 0x16, 0x16, 0x16, 0x17, 0x17, 0x17, 0x17,
	0x18, 0x18, 0x19, 0x19, 0x1a, 0x1a, 0x1b, 0x1b, 0x1c, 0x1c, 0x1d, 0x1d, 0x1e, 0x1e, 0x1f, 0x1f,
	0x20, 0x20, 0x21, 0x21, 0x22, 0x22, 0x23, 0x23, 0x24, 0x24, 0x25, 0x25, 0x26, 0x26, 0x27, 0x27,
	0x28, 0x28, 0x29, 0x29, 0x2a, 0x2a, 0x2b, 0x2b, 0x2c, 0x2c, 0x2d, 0x2d, 0x2e, 0x2e, 0x2f, 0x2f,
	0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f
};

/** How many bits of that introducing byte the prefix used. */
static const byte kOffsetBits[256] = {
	0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
	0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03,
	0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04,
	0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04,
	0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04,
	0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05,
	0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05,
	0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05,
	0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05, 0x05,
	0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06,
	0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06,
	0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06, 0x06,
	0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07,
	0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07,
	0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07,
	0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08
};

namespace {

/** The adaptive Huffman tree, shared by the coder at both ends. */
class LzHufDecoder {
public:
	LzHufDecoder(const byte *src, uint32 srcSize);

	uint32 decode(byte *dest, uint32 destSize);

private:
	uint getBit();
	uint getByte();
	void startHuffman();
	void rebuild();
	void update(int symbol);
	int decodeSymbol();
	int decodeOffset();

	const byte *_src;
	uint32 _srcSize;
	uint32 _srcPos;

	uint16 _bits;
	int _bitCount;

	uint16 _freq[kTreeSize + 1];
	int16 _parent[kTreeSize + kSymbolCount];
	int16 _child[kTreeSize];

	byte _window[kWindowSize];
};

LzHufDecoder::LzHufDecoder(const byte *src, uint32 srcSize) :
		_src(src), _srcSize(srcSize), _srcPos(0), _bits(0), _bitCount(0) {
	memset(_window, ' ', sizeof(_window));
	startHuffman();
}

uint LzHufDecoder::getBit() {
	while (_bitCount <= 8) {
		const byte next = (_srcPos < _srcSize) ? _src[_srcPos] : 0;

		_srcPos++;
		_bits |= (uint16)(next << (8 - _bitCount));
		_bitCount += 8;
	}

	const uint16 taken = _bits;

	_bits <<= 1;
	_bitCount--;

	return (taken & 0x8000) ? 1 : 0;
}

uint LzHufDecoder::getByte() {
	while (_bitCount <= 8) {
		const byte next = (_srcPos < _srcSize) ? _src[_srcPos] : 0;

		_srcPos++;
		_bits |= (uint16)(next << (8 - _bitCount));
		_bitCount += 8;
	}

	const uint16 taken = _bits;

	_bits <<= 8;
	_bitCount -= 8;

	return (taken >> 8) & 0xff;
}

void LzHufDecoder::startHuffman() {
	for (int i = 0; i < kSymbolCount; i++) {
		_freq[i] = 1;
		_child[i] = (int16)(i + kTreeSize);
		_parent[i + kTreeSize] = (int16)i;
	}

	int i = 0;

	for (int j = kSymbolCount; j <= kRoot; j++) {
		_freq[j] = (uint16)(_freq[i] + _freq[i + 1]);
		_child[j] = (int16)i;
		_parent[i] = _parent[i + 1] = (int16)j;
		i += 2;
	}

	_freq[kTreeSize] = 0xffff;
	_parent[kRoot] = 0;
}

void LzHufDecoder::rebuild() {
	// Halve every count, keeping only the leaves, then build the tree back up
	// from the least frequent pair.
	int j = 0;

	for (int i = 0; i < kTreeSize; i++) {
		if (_child[i] >= kTreeSize) {
			_freq[j] = (uint16)((_freq[i] + 1) / 2);
			_child[j] = _child[i];
			j++;
		}
	}

	int i = 0;

	for (j = kSymbolCount; j < kTreeSize; j++) {
		const uint16 total = (uint16)(_freq[i] + _freq[i + 1]);

		int k = j - 1;

		while (total < _freq[k])
			k--;

		k++;

		for (int m = j; m > k; m--) {
			_freq[m] = _freq[m - 1];
			_child[m] = _child[m - 1];
		}

		_freq[k] = total;
		_child[k] = (int16)i;
		i += 2;
	}

	for (i = 0; i < kTreeSize; i++) {
		const int k = _child[i];

		_parent[k] = (int16)i;

		if (k < kTreeSize)
			_parent[k + 1] = (int16)i;
	}
}

void LzHufDecoder::update(int symbol) {
	if (_freq[kRoot] == kMaxFrequency)
		rebuild();

	int node = _parent[symbol + kTreeSize];

	do {
		_freq[node]++;

		const uint16 count = _freq[node];

		// Swap with the last node of the same weight so the tree stays sorted.
		int higher = node + 1;

		if (count > _freq[higher]) {
			while (count > _freq[higher + 1])
				higher++;

			_freq[node] = _freq[higher];
			_freq[higher] = count;

			const int left = _child[node];

			_parent[left] = (int16)higher;

			if (left < kTreeSize)
				_parent[left + 1] = (int16)higher;

			const int right = _child[higher];

			_child[higher] = (int16)left;
			_parent[right] = (int16)node;

			if (right < kTreeSize)
				_parent[right + 1] = (int16)node;

			_child[node] = (int16)right;
			node = higher;
		}

		node = _parent[node];
	} while (node != 0);
}

int LzHufDecoder::decodeSymbol() {
	int node = _child[kRoot];

	// Walk down from the root, a bit per branch, until a leaf falls out.
	while (node < kTreeSize)
		node = _child[node + getBit()];

	node -= kTreeSize;
	update(node);

	return node;
}

int LzHufDecoder::decodeOffset() {
	uint introducer = getByte();
	const uint high = (uint)kOffsetHigh[introducer] << 6;

	int remaining = kOffsetBits[introducer] - 2;

	while (remaining > 0) {
		introducer = ((introducer << 1) | getBit()) & 0xff;
		remaining--;
	}

	return (int)(high | (introducer & 0x3f));
}

uint32 LzHufDecoder::decode(byte *dest, uint32 destSize) {
	uint32 written = 0;
	int cursor = kWindowSize - kMaxMatch;

	while (written < destSize) {
		const int symbol = decodeSymbol();

		if (symbol < 256) {
			dest[written++] = (byte)symbol;
			_window[cursor] = (byte)symbol;
			cursor = (cursor + 1) & (kWindowSize - 1);
			continue;
		}

		const int from = (cursor - decodeOffset() - 1) & (kWindowSize - 1);
		const int length = symbol - 255 + kThreshold;

		for (int i = 0; i < length && written < destSize; i++) {
			const byte value = _window[(from + i) & (kWindowSize - 1)];

			dest[written++] = value;
			_window[cursor] = value;
			cursor = (cursor + 1) & (kWindowSize - 1);
		}
	}

	return written;
}

} // End of anonymous namespace

uint32 decompressLzHuf(byte *dest, uint32 destSize, const byte *src, uint32 srcSize) {
	if (!dest || !src || !destSize)
		return 0;

	LzHufDecoder decoder(src, srcSize);

	return decoder.decode(dest, destSize);
}


// --- Dynamix compression method two ---------------------------------------
//
// Adaptive LZW. Codes start at nine bits and the dictionary grows to twelve,
// with code 0x100 meaning start the dictionary over.

namespace {

class LzwDecoder {
public:
	LzwDecoder(const byte *src, uint32 srcSize) :
			_src(src), _srcSize(srcSize), _srcPos(0), _bits(0), _bitCount(0) {
		reset();
	}

	uint32 decode(byte *dest, uint32 destSize);

private:
	static const uint kMaxCode = 0x1000;
	static const uint kFirstCode = 0x101;
	static const uint kResetCode = 0x100;
	static const uint kNoCode = 0xffff;

	void reset();
	uint read(uint bits);

	/** Put out what a code stands for, and return how long it is. */
	uint32 write(uint code, byte *dest, uint32 room) const;

	uint lengthOf(uint code) const { return code < kResetCode ? 1 : _length[code]; }
	byte firstOf(uint code) const { return code < kResetCode ? (byte)code : _first[code]; }

	const byte *_src;
	uint32 _srcSize;
	uint32 _srcPos;

	uint _bits;
	uint _bitCount;

	// Every code is another one with a byte after it.
	uint16 _prefix[kMaxCode];
	byte _last[kMaxCode];
	byte _first[kMaxCode];
	uint16 _length[kMaxCode];

	uint _size;     ///< how many codes there are
	uint _codeBits;
	uint _group;    ///< how many bits of the group of codes have been read
	uint _previous;
};

void LzwDecoder::reset() {
	_size = kFirstCode;
	_codeBits = 9;
	_group = 0;
	_previous = kNoCode;
}

uint LzwDecoder::read(uint bits) {
	uint result = 0;

	for (uint done = 0; done < bits;) {
		if (!_bitCount) {
			if (_srcPos >= _srcSize)
				return kNoCode;

			_bitCount = 8;
			_bits = _src[_srcPos++];
		}

		const uint take = MIN(bits - done, _bitCount);

		result |= (_bits & ((1 << take) - 1)) << done;
		done += take;
		_bitCount -= take;
		_bits >>= take;
	}

	return result;
}

uint32 LzwDecoder::write(uint code, byte *dest, uint32 room) const {
	const uint length = lengthOf(code);

	// The bytes come out last to first.
	for (uint at = length; at > 0; at--) {
		if (at <= room)
			dest[at - 1] = code < kResetCode ? (byte)code : _last[code];

		if (code >= kResetCode)
			code = _prefix[code];
	}

	return MIN<uint32>(length, room);
}

uint32 LzwDecoder::decode(byte *dest, uint32 destSize) {
	uint32 written = 0;

	while (written < destSize) {
		const uint code = read(_codeBits);

		if (code == kNoCode)
			break;

		_group = (_group + _codeBits) % (_codeBits * 8);

		if (code == kResetCode) {
			// Start the dictionary over, after skipping to the end of the
			// group of codes this one was packed with.
			for (uint left = _group ? _codeBits * 8 - _group : 0; left > 0; left -= _codeBits)
				read(_codeBits);

			reset();
			continue;
		}

		// A code that is yet to be defined stands for what came last with its
		// own first byte after it.
		const bool next = code >= _size;

		if (next && (code > _size || _previous == kNoCode))
			break;

		const byte first = firstOf(next ? _previous : code);

		if (_previous != kNoCode && _size < kMaxCode) {
			_prefix[_size] = (uint16)_previous;
			_last[_size] = first;
			_first[_size] = firstOf(_previous);
			_length[_size] = (uint16)(lengthOf(_previous) + 1);
			_size++;
			_group = 0;

			if (_size == (1u << _codeBits) && _codeBits < 12)
				_codeBits++;
		} else if (next) {
			break;
		}

		written += write(code, dest + written, destSize - written);
		_previous = code;
	}

	return written;
}

} // End of anonymous namespace

uint32 decompressLzw(byte *dest, uint32 destSize, const byte *src, uint32 srcSize) {
	if (!dest || !src || !destSize)
		return 0;

	LzwDecoder decoder(src, srcSize);

	return decoder.decode(dest, destSize);
}

uint32 decompressLzss(byte *dest, uint32 destSize, const byte *src, uint32 srcSize) {
	static const uint kLeastCopied = 3;

	if (!srcSize || src[0] > 2)
		return 0;

	const uint countSize = 1 << src[0];
	uint32 at = 1 + countSize;

	if (srcSize < at)
		return 0;

	uint32 count = 0;

	for (uint i = 0; i < countSize; i++)
		count = count << 8 | src[1 + i];

	const byte *const flags = src + at;
	const uint32 flagsSize = count / 8 + (count % 8 ? 1 : 0);

	if (flagsSize > srcSize - at)
		return 0;

	at += flagsSize;

	uint32 done = 0;

	for (uint32 i = 0; i < count && done < destSize; i++) {
		if (!(flags[i / 8] & (0x80 >> (i % 8)))) {
			if (at >= srcSize)
				break;

			dest[done++] = src[at++];
			continue;
		}

		if (srcSize - at < 2)
			break;

		const uint16 copied = READ_BE_UINT16(src + at);
		const uint32 back = (copied >> 6) + 1;

		at += 2;

		if (back > done)
			break;

		// What is copied can go on into what it has just put there.
		for (uint k = (copied & 0x3f) + kLeastCopied; k && done < destSize; k--, done++)
			dest[done] = dest[done - back];
	}

	return done;
}

} // End of namespace Tim
