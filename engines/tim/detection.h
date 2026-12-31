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

#ifndef TIM_DETECTION_H
#define TIM_DETECTION_H

#include "engines/advancedDetector.h"

namespace Tim {

enum TimDebugChannels {
	kDebugResource = 1,
	kDebugGraphics,
	kDebugLevel
};

/** Which game in the series a target is. */
enum GameId {
	GID_TIM = 0,   ///< The Incredible Machine, and The Even More Incredible
				   ///< Machine, which shares its file formats
	GID_TIM2,      ///< The Incredible Machine 2
	GID_TIM3,      ///< The Incredible Machine 3, the same puzzles in 256 colours
	GID_CONTRAPTIONS, ///< Return of the Incredible Machine: Contraptions, in true colour
	GID_PALM       ///< The one for Palm OS, which has a simulation of its own
};

struct TimGameDescription {
	AD_GAME_DESCRIPTION_HELPERS(desc);

	ADGameDescription desc;
	GameId gameId;
};

} // End of namespace Tim

#endif
