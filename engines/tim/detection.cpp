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

#include "common/file.h"
#include "common/fs.h"
#include "common/gui_options.h"
#include "common/str.h"
#include "engines/advancedDetector.h"
#include "engines/game.h"

#include "tim/detection.h"

static const PlainGameDescriptor timGames[] = {
	{"tim", "The Incredible Machine"},
	{"tim2", "The Incredible Machine 2"},
	{"tim3", "The Incredible Machine 3"},
	{"contraptions", "Return of the Incredible Machine: Contraptions"},
	{"evenmore", "The Incredible Machine: Even More Contraptions"},
	{nullptr, nullptr}
};

static const DebugChannelDef debugFlagList[] = {
	{Tim::kDebugResource, "resource", "Resource archive handling"},
	{Tim::kDebugGraphics, "graphics", "Image decoding and drawing"},
	{Tim::kDebugLevel, "level", "Level parsing"},
	DEBUG_CHANNEL_END
};

namespace Tim {

// Sierra's SCI games also ship a RESOURCE.MAP alongside numbered data files,
// so a release has to be pinned down by checksum. Releases that are not in
// this table are still picked up by fallbackDetect() below, which identifies
// one by reading the index out of the archive.
static const TimGameDescription gameDescriptions[] = {
	{
		{
			"tim",
			nullptr,
			AD_ENTRY2s("RESOURCE.MAP", "696119dbb6653c97ea3e9ca266e3369d", 1338,
					   "RESOURCE.004", "32c5522c9cc41a03aa3bfbae69f23365", 2815),
			Common::EN_ANY,
			Common::kPlatformDOS,
			ADGF_UNSTABLE,
			GUIO0()
		},
		GID_TIM
	},

	{
		{
			"tim",
			"Demo",
			AD_ENTRY2s("RESOURCE.MAP", "47dded00962a97f21badccc224000ddb", 381,
					   "RESOURCE.001", "6cd250520f9739fe1ba803fe38fe1c49", 295501),
			Common::EN_ANY,
			Common::kPlatformDOS,
			ADGF_DEMO | ADGF_UNSTABLE,
			GUIO0()
		},
		GID_TIM
	},

	{
		{
			"tim",
			"The Even More Incredible Machine",
			AD_ENTRY2s("RESOURCE.MAP", "830159a252c4299e830a1cdcb49a2afb", 2098,
					   "RESOURCE.004", "2ae1cfbceef9bdda0c17851e96d99441", 166516),
			Common::EN_ANY,
			Common::kPlatformDOS,
			ADGF_UNSTABLE,
			GUIO0()
		},
		GID_TIM
	},

	{
		{
			"tim",
			"The Even More Incredible Machine Demo",
			AD_ENTRY2s("RESOURCE.MAP", "09e8358d0530609dbf93ee97593c6937", 789,
					   "RESOURCE.001", "cedd834292abb9b57b76846213d9e607", 509786),
			Common::EN_ANY,
			Common::kPlatformDOS,
			ADGF_DEMO | ADGF_UNSTABLE,
			GUIO0()
		},
		GID_TIM
	},

	{
		{
			"tim",
			"The Even More Incredible Machine",
			AD_ENTRY2s("TIMWIN.PRS", "74529e95945d611b521dbc6d2b5e81d9", 651598,
					   "TEMIM.EXE", "245710d2a27ade22ecd6fc3486455dc4", 306688),
			Common::EN_ANY,
			Common::kPlatformWindows,
			ADGF_UNSTABLE,
			GUIO0()
		},
		GID_TIM
	},

	{
		{
			"tim2",
			nullptr,
			AD_ENTRY2s("RESOURCE.MAP", "aeacfb0467dac724d01769c94474fd99", 11757,
					   "RESOURCE.001", "6208677722f580cc7e1930a8dab0d5c8", 3689142),
			Common::EN_ANY,
			Common::kPlatformDOS,
			ADGF_UNSTABLE,
			GUIO0()
		},
		GID_TIM2
	},

	{
		{
			"tim2",
			"Demo",
			AD_ENTRY2s("RESOURCE.MAP", "8a12488f991789c452038dd1fb63b669", 2357,
					   "RESOURCE.001", "d0ca905198b91a463e60567342fa4f3b", 1469664),
			Common::EN_ANY,
			Common::kPlatformDOS,
			ADGF_DEMO | ADGF_UNSTABLE,
			GUIO0()
		},
		GID_TIM2
	},

	{
		{
			"tim3",
			nullptr,
			AD_ENTRY2s("RESOURCE.MAP", "d1e487d96ab3672e50302fef2efc24d4", 12276,
					   "RESOURCE.001", "2b50b09c50090d4a589181129107a66c", 7508126),
			Common::EN_ANY,
			Common::kPlatformWindows,
			ADGF_UNSTABLE,
			GUIO0()
		},
		GID_TIM3
	},

	{
		{
			"tim3",
			"Demo",
			AD_ENTRY2s("RESOURCE.MAP", "f065a40eff17509611d0c072aadf6096", 10636,
					   "RESOURCE.001", "287bebdc9671e52bc6180d30c4428979", 7565415),
			Common::EN_ANY,
			Common::kPlatformWindows,
			ADGF_DEMO | ADGF_UNSTABLE,
			GUIO0()
		},
		GID_TIM3
	},

	{
		{
			"contraptions",
			nullptr,
			AD_ENTRY2s("Levels.tbv", "8ef6f07f937837b2fe0296ea4553b9df", 653933,
					   "Parts.tbv", "06570b3643b962048ebbef8f7b6bd276", 11106854),
			Common::EN_ANY,
			Common::kPlatformWindows,
			ADGF_UNSTABLE,
			GUIO0()
		},
		GID_CONTRAPTIONS
	},

	{
		{
			"contraptions",
			"Demo",
			AD_ENTRY1s("Contraptions Demo.tbv", "c43bba539fef9e3dfef6cee33550281c", 16185455),
			Common::EN_ANY,
			Common::kPlatformMacintosh,
			ADGF_DEMO | ADGF_UNSTABLE,
			GUIO0()
		},
		GID_CONTRAPTIONS
	},

	{
		{
			"evenmore",
			nullptr,
			AD_ENTRY2s("Levels.tbv", "08d74b78ce64f3a977a5e134a65fb5d4", 1113137,
					   "Parts.tbv", "1d375de5966db6a1872672126297d1dd", 11106455),
			Common::EN_ANY,
			Common::kPlatformWindows,
			ADGF_UNSTABLE,
			GUIO0()
		},
		GID_CONTRAPTIONS
	},

	{
		{
			"evenmore",
			"Demo",
			AD_ENTRY2s("EvenMore Demo.tbv", "9a7573b41c8a15ce40eacc0d1aa75949", 16652432,
					   "EvenMore Demo Voice.tbv", "689b5932fd8820b7845a430573a0fd00", 7662291),
			Common::EN_ANY,
			Common::kPlatformWindows,
			ADGF_DEMO | ADGF_UNSTABLE,
			GUIO0()
		},
		GID_CONTRAPTIONS
	},

	// As it was given away, inside of its installer.
	{
		{
			"evenmore",
			"Demo",
			AD_ENTRY2s("data1.hdr", "cd17df691a0c5fbf6e9d1d400b73520f", 12365,
					   "data2.cab", "641bd0175996ae496b85c495cf79bd1c", 18079334),
			Common::EN_ANY,
			Common::kPlatformWindows,
			ADGF_DEMO | ADGF_UNSTABLE,
			GUIO0()
		},
		GID_CONTRAPTIONS
	},

	{
		{
			"evenmore",
			nullptr,
			AD_ENTRY1s("TIMCOLOR.PRC", "cc1027f0120836fbe488c4f9d6179ce6", 159179),
			Common::EN_ANY,
			Common::kPlatformPalmOS,
			ADGF_UNSTABLE,
			GUIO3(GUIO_NOMUSIC, GUIO_NOSFX, GUIO_NOSPEECH)
		},
		GID_PALM
	},

	{AD_TABLE_END_MARKER, GID_TIM}
};

/** The descriptor handed back by fallbackDetect(). */
static TimGameDescription g_fallbackDesc = {
	{
		"tim",
		nullptr,
		AD_ENTRY1(nullptr, nullptr),
		Common::UNK_LANG,
		Common::kPlatformDOS,
		ADGF_UNSTABLE,
		GUIO0()
	},
	GID_TIM
};

static TimGameDescription g_fallbackDescContraptions = {
	{
		"contraptions",
		nullptr,
		AD_ENTRY1(nullptr, nullptr),
		Common::UNK_LANG,
		Common::kPlatformWindows,
		ADGF_UNSTABLE,
		GUIO0()
	},
	GID_CONTRAPTIONS
};

static TimGameDescription g_fallbackDescEvenMore = {
	{
		"evenmore",
		nullptr,
		AD_ENTRY1(nullptr, nullptr),
		Common::UNK_LANG,
		Common::kPlatformWindows,
		ADGF_UNSTABLE,
		GUIO0()
	},
	GID_CONTRAPTIONS
};

static TimGameDescription g_fallbackDesc2 = {
	{
		"tim2",
		nullptr,
		AD_ENTRY1(nullptr, nullptr),
		Common::UNK_LANG,
		Common::kPlatformDOS,
		ADGF_UNSTABLE,
		GUIO0()
	},
	GID_TIM2
};

static TimGameDescription g_fallbackDesc3 = {
	{
		"tim3",
		nullptr,
		AD_ENTRY1(nullptr, nullptr),
		Common::UNK_LANG,
		Common::kPlatformWindows,
		ADGF_UNSTABLE,
		GUIO0()
	},
	GID_TIM3
};

/** Size of the NUL padded name fields in the resource archive. */
static const uint kNameFieldSize = 13;

static Common::String readNameField(Common::SeekableReadStream &stream) {
	char buf[kNameFieldSize + 1];

	stream.read(buf, kNameFieldSize);
	buf[kNameFieldSize] = 0;

	return Common::String(buf);
}

/**
 * Walk a candidate RESOURCE.MAP and report the names it indexes.
 *
 * Sierra's SCI games ship a RESOURCE.MAP too, so the file name alone proves
 * nothing; reading the index out of it does.
 */
static bool listArchive(const Common::FSNode &mapNode, const Common::FSList &fslist,
						Common::StringArray &names) {
	Common::File map;

	if (!map.open(mapNode))
		return false;

	map.readUint32LE(); // bytes reserved at the head of each data file
	const uint numDataFiles = map.readUint16LE();

	if (!numDataFiles || numDataFiles > 16)
		return false;

	for (uint i = 0; i < numDataFiles; i++) {
		const Common::String dataFileName = readNameField(map);
		const uint numEntries = map.readUint16LE();

		if (map.eos() || !numEntries)
			return false;

		Common::File data;
		bool opened = false;

		for (const auto &file : fslist) {
			if (!file.isDirectory() && file.getName().equalsIgnoreCase(dataFileName)) {
				opened = data.open(file);
				break;
			}
		}

		if (!opened)
			return false;

		for (uint j = 0; j < numEntries; j++) {
			map.readUint32LE(); // name hash
			const uint32 headerOffset = map.readUint32LE();

			if (headerOffset + kNameFieldSize + 4 > (uint32)data.size())
				return false;

			data.seek(headerOffset);
			names.push_back(readNameField(data));
		}
	}

	return !map.err();
}

} // End of namespace Tim

/**
 * Where the files are on the discs of Contraptions, and in what folder on that
 * of the second one, and where the one for Palm OS has its program.
 */
static const char *const directoryGlobs[] = {
	"Files",
	"Contraptions",
	"Handheld",
	"Color",
	nullptr
};

class TimMetaEngineDetection : public AdvancedMetaEngineDetection<Tim::TimGameDescription> {
public:
	TimMetaEngineDetection() : AdvancedMetaEngineDetection(Tim::gameDescriptions, timGames) {
		_directoryGlobs = directoryGlobs;
		_maxScanDepth = 3;
	}

	const char *getName() const override {
		return "tim";
	}

	const char *getEngineName() const override {
		return "The Incredible Machine";
	}

	const char *getOriginalCopyright() const override {
		return "The Incredible Machine (C) 1992-2000 Dynamix, Inc.";
	}

	const DebugChannelDef *getDebugChannels() const override {
		return debugFlagList;
	}

	ADDetectedGame fallbackDetect(const FileMap &allFiles, const Common::FSList &fslist,
								  ADDetectedGameExtraInfo **extra) const override;
};

ADDetectedGame TimMetaEngineDetection::fallbackDetect(const FileMap &allFiles, const Common::FSList &fslist,
													  ADDetectedGameExtraInfo **extra) const {
	Common::FSNode mapNode;
	bool haveMap = false;

	for (const auto &file : fslist) {
		if (!file.isDirectory() && file.getName().equalsIgnoreCase("RESOURCE.MAP")) {
			mapNode = file;
			haveMap = true;
			break;
		}
	}

	if (!haveMap) {
		if (allFiles.contains("System.tbv") && allFiles.contains("Levels.tbv") && allFiles.contains("Parts.tbv"))
			return ADDetectedGame(allFiles.contains("EvenMore.exe") ? &Tim::g_fallbackDescEvenMore.desc : &Tim::g_fallbackDescContraptions.desc);

		return ADDetectedGame();
	}

	Common::StringArray names;

	if (!Tim::listArchive(mapNode, fslist, names))
		return ADDetectedGame();

	// Every release keeps its palette and its part artwork in the archive,
	// and at least one puzzle alongside them.
	bool havePalette = false;
	bool haveArtwork = false;
	bool haveLevel = false;
	bool isTim2 = false;
	bool isTim3 = false;

	for (uint i = 0; i < names.size(); i++) {
		const Common::String &name = names[i];

		if (name.equalsIgnoreCase("TIM.PAL"))
			havePalette = true;
		else if (name.equalsIgnoreCase("TIM2.PAL")) {
			havePalette = true;
			isTim2 = true;
		} else if (name.hasSuffixIgnoreCase(".BMP"))
			haveArtwork = true;
		else if (name.hasSuffixIgnoreCase(".LEV"))
			haveLevel = true;
		else if (name.hasSuffixIgnoreCase(".ANM"))
			isTim2 = true;
		else if (name.hasSuffixIgnoreCase(".HMI"))
			isTim3 = true;
	}

	if (!havePalette || !haveArtwork || !haveLevel)
		return ADDetectedGame();

	if (isTim3)
		return ADDetectedGame(&Tim::g_fallbackDesc3.desc);

	if (isTim2)
		return ADDetectedGame(&Tim::g_fallbackDesc2.desc);

	return ADDetectedGame(&Tim::g_fallbackDesc.desc);
}

REGISTER_PLUGIN_STATIC(TIM_DETECTION, PLUGIN_TYPE_ENGINE_DETECTION, TimMetaEngineDetection);
