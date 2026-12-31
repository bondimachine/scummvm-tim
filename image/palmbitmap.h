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

/**
 * @file
 * Image decoder used in engines:
 *  - tim
 */

#ifndef IMAGE_PALMBITMAP_H
#define IMAGE_PALMBITMAP_H

#include "graphics/palette.h"
#include "graphics/surface.h"

#include "image/image_decoder.h"

namespace Image {

/**
 * @defgroup image_palmbitmap Palm OS bitmap decoder
 * @ingroup image
 *
 * @brief Decoder for the bitmaps of Palm OS, which its applications have as
 * resources of type Tbmp.
 *
 * One of them may come in several depths, out of which this takes the deepest.
 * Those which are compressed or of more than 256 colors aren't supported.
 * @{
 */

class PalmBitmapDecoder : public ImageDecoder {
public:
	PalmBitmapDecoder();
	~PalmBitmapDecoder() override;

	// ImageDecoder API
	void destroy() override;
	bool loadStream(Common::SeekableReadStream &stream) override;
	const Graphics::Surface *getSurface() const override { return _surface; }
	const Graphics::Palette &getPalette() const override { return _palette; }
	bool hasTransparentColor() const override { return _transparent; }
	uint32 getTransparentColor() const override { return _transparentColor; }

	/** The colors that a device has as long as an application doesn't change them. */
	static Graphics::Palette systemPalette();

private:
	Graphics::Surface *_surface;
	Graphics::Palette _palette;
	bool _transparent;
	uint32 _transparentColor;
};

/** @} */
} // End of namespace Image

#endif
