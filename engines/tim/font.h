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

#ifndef TIM_FONT_H
#define TIM_FONT_H

#include "common/array.h"
#include "graphics/font.h"

namespace Common {
class SeekableReadStream;
}

namespace Tim {

/** The letters the game writes with, out of a Dynamix ".FNT" file. */
class GameFont : public Graphics::Font {
public:
	GameFont();

	bool load(Common::SeekableReadStream &stream);

	int getFontHeight() const override { return _height; }
	int getMaxCharWidth() const override { return _maxWidth; }
	int getCharWidth(uint32 chr) const override;
	void drawChar(Graphics::Surface *dst, uint32 chr, int x, int y, uint32 color) const override;

private:
	bool has(uint32 chr) const { return chr >= _first && chr < _first + _widths.size(); }

	int _maxWidth;
	int _height;
	uint _first;
	Common::Array<uint16> _offsets; ///< where the rows of each letter begin
	Common::Array<byte> _widths;
	Common::Array<byte> _rows;      ///< a bit for each pixel, by whole bytes
};

} // End of namespace Tim

#endif
