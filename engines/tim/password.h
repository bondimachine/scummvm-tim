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

#ifndef TIM_PASSWORD_H
#define TIM_PASSWORD_H

#include "common/str.h"

namespace Tim {

/** Put the score at the end of a password, the way the game does. */
Common::String addScore(const Common::String &password, uint score);

/**
 * Take the score off the end of a password, if it has one.
 *
 * @param password  left with the password alone
 * @param score     what it says, or nothing if it is wrong
 * @returns whether the score, if any, is one that the game gave
 */
bool takeScore(Common::String &password, uint &score);

} // End of namespace Tim

#endif
