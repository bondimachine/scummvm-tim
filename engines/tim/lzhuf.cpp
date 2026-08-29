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


#include "common/scummsys.h"

#include "tim/lzhuf.h"

namespace Tim {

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

/** High bits of a match offset, by the byte that introduces it. */
static const byte kOffsetHigh[256] = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20,
	0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30,
	0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40,
	0x50, 0x50, 0x50, 0x50, 0x50, 0x50, 0x50, 0x50, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58, 0x58,
	0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x68, 0x68, 0x68, 0x68, 0x68, 0x68, 0x68, 0x68,
	0x70, 0x70, 0x70, 0x70, 0x70, 0x70, 0x70, 0x70, 0x78, 0x78, 0x78, 0x78, 0x78, 0x78, 0x78, 0x78,
	0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88,
	0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x98, 0x98, 0x98, 0x98, 0x98, 0x98, 0x98, 0x98,
	0xa0, 0xa0, 0xa0, 0xa0, 0xa0, 0xa0, 0xa0, 0xa0, 0xa8, 0xa8, 0xa8, 0xa8, 0xa8, 0xa8, 0xa8, 0xa8,
	0xb0, 0xb0, 0xb0, 0xb0, 0xb0, 0xb0, 0xb0, 0xb0, 0xb8, 0xb8, 0xb8, 0xb8, 0xb8, 0xb8, 0xb8, 0xb8,
	0xc0, 0xc0, 0xc0, 0xc0, 0xc4, 0xc4, 0xc4, 0xc4, 0xc8, 0xc8, 0xc8, 0xc8, 0xcc, 0xcc, 0xcc, 0xcc,
	0xd0, 0xd0, 0xd0, 0xd0, 0xd4, 0xd4, 0xd4, 0xd4, 0xd8, 0xd8, 0xd8, 0xd8, 0xdc, 0xdc, 0xdc, 0xdc,
	0xe0, 0xe0, 0xe0, 0xe0, 0xe4, 0xe4, 0xe4, 0xe4, 0xe8, 0xe8, 0xe8, 0xe8, 0xec, 0xec, 0xec, 0xec,
	0xf0, 0xf0, 0xf0, 0xf0, 0xf4, 0xf4, 0xf4, 0xf4, 0xf8, 0xf8, 0xf8, 0xf8, 0xfc, 0xfc, 0xfe, 0xfe
};

/** How many bits that introducing byte is worth. */
static const byte kOffsetBits[256] = {
	3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
	3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
	4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
	4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
	4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
	5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
	5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
	5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
	6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
	6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
	6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
	6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
	7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
	7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
	7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
	7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 8, 8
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


} // End of namespace Tim
