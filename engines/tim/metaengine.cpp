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

#include "base/plugins.h"

#include "engines/advancedDetector.h"

#include "tim/detection.h"
#include "tim/later.h"
#include "tim/palm.h"
#include "tim/tim.h"

class TimMetaEngine : public AdvancedMetaEngine<Tim::TimGameDescription> {
	const char *getName() const override {
		return "tim";
	}

	Common::Error createInstance(OSystem *syst, Engine **engine,
								 const Tim::TimGameDescription *desc) const override {
		if (desc->gameId == Tim::GID_PALM)
			*engine = new Tim::PalmEngine(syst);
		else if (desc->gameId != Tim::GID_TIM)
			*engine = new Tim::LaterEngine(syst, desc);
		else
			*engine = new Tim::TimEngine(syst, desc);

		return Common::kNoError;
	}

	bool hasFeature(MetaEngineFeature f) const override {
		return checkExtendedSaves(f) || f == kSupportsLoadingDuringStartup;
	}
};

#if PLUGIN_ENABLED_DYNAMIC(TIM)
	REGISTER_PLUGIN_DYNAMIC(TIM, PLUGIN_TYPE_ENGINE, TimMetaEngine);
#else
	REGISTER_PLUGIN_STATIC(TIM, PLUGIN_TYPE_ENGINE, TimMetaEngine);
#endif
