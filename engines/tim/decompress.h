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


#ifndef TIM_DECOMPRESS_H
#define TIM_DECOMPRESS_H

#include "common/scummsys.h"

namespace Tim {

/**
 * Decompress a block packed with Dynamix's compression method one, which only
 * gathers up bytes that repeat. The game's letters are kept this way.
 *
 * @returns the number of bytes actually produced.
 */
uint32 decompressRle(byte *dest, uint32 destSize, const byte *src, uint32 srcSize);

/**
 * Decompress a block packed with Dynamix's compression method two.
 *
 * Adaptive LZW with a dictionary that grows from nine bits to twelve. The
 * game keeps its interface artwork this way, and it is the same method the
 * Dynamix games already in ScummVM use.
 *
 * @returns the number of bytes actually produced.
 */
uint32 decompressLzw(byte *dest, uint32 destSize, const byte *src, uint32 srcSize);

/**
 * Decompress a block packed with Dynamix's compression method three.
 *
 * This is Okumura's LZHUF: an LZSS window of four kilobytes coded by an
 * adaptive Huffman tree that both ends rebuild as they go, so no table is
 * stored in the stream. The method is used by The Incredible Machine's sound
 * bank, and is the one method of the four that the Dynamix games already in
 * ScummVM do not need.
 *
 * @returns the number of bytes actually produced.
 */
uint32 decompressLzHuf(byte *dest, uint32 destSize, const byte *src, uint32 srcSize);

/**
 * Decompress a block of Contraptions, whose method three is a plain LZSS.
 *
 * It starts with how many things there are to put out, in as many bytes as
 * the first one says, and a bit for each: a byte, or two that have how far
 * back to go in their upper ten bits and how much to copy in the other six.
 *
 * @returns the number of bytes actually produced.
 */
uint32 decompressLzss(byte *dest, uint32 destSize, const byte *src, uint32 srcSize);

} // End of namespace Tim

#endif
