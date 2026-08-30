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

#ifndef TIM_CONSOLE_H
#define TIM_CONSOLE_H

#include "gui/debugger.h"

namespace Tim {

class TimEngine;

class Console : public GUI::Debugger {
public:
	explicit Console(TimEngine *engine);
	~Console() override;

private:
	bool cmdListLevels(int argc, const char **argv);
	bool cmdLevel(int argc, const char **argv);
	bool cmdParts(int argc, const char **argv);
	bool cmdSolution(int argc, const char **argv);
	bool cmdListArchive(int argc, const char **argv);
	bool cmdBitmap(int argc, const char **argv);
	bool cmdSounds(int argc, const char **argv);
	bool cmdPlaySound(int argc, const char **argv);

	TimEngine *_engine;
};

} // End of namespace Tim

#endif
