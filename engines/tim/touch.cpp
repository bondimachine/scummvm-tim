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

#include "common/system.h"
#include "common/util.h"

#include "tim/touch.h"

namespace Tim {

/** How much a finger may shake. */
static const int kTapReach = 8;

Touch::Touch() : _on(g_system->hasFeature(OSystem::kFeatureTouchscreen)), _keyboard(false) {
}

bool Touch::hasMoved(const Common::Point &from, const Common::Point &to, int mouse) const {
	if (_on)
		return from.sqrDist(to) > kTapReach * kTapReach;

	return ABS(from.x - to.x) + ABS(from.y - to.y) > mouse;
}

void Touch::showKeyboard(bool show) {
	if (!_on || show == _keyboard)
		return;

	g_system->setFeatureState(OSystem::kFeatureVirtualKeyboard, show);
	_keyboard = show;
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
