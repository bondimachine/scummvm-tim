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

#include "common/config-manager.h"
#include "common/system.h"
#include "common/util.h"

#include "tim/touch.h"

namespace Tim {

/** How much a finger may shake. */
static const int kTapReach = 8;

static const char *const kTouchSettings[][2] = {
	{"touch_mode_2d_games", "direct"},
	{"onscreen_only_menu", "true"},
	{"keyboard_auto_show", "false"},
	{"keyboard_fn_bar", "false"}
};

Touch::Touch() : _on(g_system->hasFeature(OSystem::kFeatureTouchscreen)), _keyboard(false), _across(0) {
}

bool Touch::hasMoved(const Common::Point &from, const Common::Point &to, int mouse) const {
	if (_on)
		return from.sqrDist(to) > slack(kTapReach) * slack(kTapReach);

	return ABS(from.x - to.x) + ABS(from.y - to.y) > mouse;
}

int Touch::slack(int finger) const {
	// With more on the screen, all of it is smaller.
	static const int kUsual = 440;

	return _on ? finger * MAX(_across, kUsual) / kUsual : 0;
}

void Touch::showKeyboard(bool show) {
	if (!_on || show == _keyboard)
		return;

	g_system->setFeatureState(OSystem::kFeatureVirtualKeyboard, show);
	_keyboard = show;
}

TouchDefaults::TouchDefaults() : _pinch(g_system->hasFeature(OSystem::kFeaturePinchGesture)),
	_drag(g_system->hasFeature(OSystem::kFeatureTouchDrag)) {
	if (_pinch)
		g_system->setFeatureState(OSystem::kFeaturePinchGesture, true);

	if (_drag)
		g_system->setFeatureState(OSystem::kFeatureTouchDrag, true);

	for (int i = 0; i < kSettings; i++) {
		_changed[i] = false;

#ifdef IPHONE
		// Only what the player chose for this game goes before it. The options
		// for all games store every value they show, chosen or not.
		if (ConfMan.hasKey(kTouchSettings[i][0], ConfMan.getActiveDomainName()))
			continue;

		_changed[i] = true;
		ConfMan.set(kTouchSettings[i][0], kTouchSettings[i][1], Common::ConfigManager::kTransientDomain);
#endif
	}
}

TouchDefaults::~TouchDefaults() {
	if (_pinch)
		g_system->setFeatureState(OSystem::kFeaturePinchGesture, false);

	if (_drag)
		g_system->setFeatureState(OSystem::kFeatureTouchDrag, false);

	for (int i = 0; i < kSettings; i++) {
		if (_changed[i])
			ConfMan.removeKey(kTouchSettings[i][0], Common::ConfigManager::kTransientDomain);
	}
}

void Nearest::add(int id, const Common::Rect &box) {
	if (box.isEmpty())
		return;

	const int dx = MAX(MAX(box.left - _x, _x - (box.right - 1)), 0);
	const int dy = MAX(MAX(box.top - _y, _y - (box.bottom - 1)), 0);
	const int distance = dx * dx + dy * dy;

	if (dx > _slack || dy > _slack || (_distance >= 0 && distance >= _distance))
		return;

	_id = id;
	_distance = distance;
}

} // End of namespace Tim
