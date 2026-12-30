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

#include "tim/gfx.h"
#include "tim/kinds.h"
#include "tim/workbench.h"

/*
 * The board while a machine is put together on it, as far as it is the same
 * in all of the games.
 */

namespace Tim {

bool Workbench::isThere(uint part) const {
	return _parts[part].type < kKindCount && _parts[part].placement != kPlacementBin;
}

void Workbench::hide(uint part) {
	_parts[part].placement = kPlacementBin;
}

void Workbench::restore(uint part, const Part &was) {
	Part &now = _parts[part];

	now.x = was.x;
	now.y = was.y;
	now.placement = was.placement;
	refresh();
}

bool Workbench::isEmpty() const {
	for (uint i = 0; i < _parts.size(); i++) {
		if (isThere(i))
			return false;
	}

	return true;
}

void Workbench::setLocked(uint part, bool locked) {
	if (locked)
		_parts[part].flags3 |= kPartLocked;
	else
		_parts[part].flags3 &= ~kPartLocked;

	// What goes together stays together.
	const int mate = mateOf(part);

	if (mate >= 0)
		_parts[mate].flags3 = (_parts[mate].flags3 & ~kPartLocked) | (_parts[part].flags3 & kPartLocked);
}

Common::Point Workbench::anchorOf(const Part &link, uint part, uint slot) const {
	int x, y;

	if (link.drivesLink())
		_renderer.beltAnchor(_parts[part], x, y);
	else
		_renderer.ropeAnchor(_parts[part], x, y, slot);

	return Common::Point(x, y);
}

void Workbench::join(uint link, uint from, uint fromSlot, uint to, uint toSlot, const Common::Array<uint> &pulleys) {
	Part &part = _parts[link];

	part.linkA = from;
	part.linkB = to;
	part.ropeSlotA = fromSlot;
	part.ropeSlotB = toSlot;
	place(link);

	if (!part.drivesLink())
		tieRope(_parts, _parts[link], pulleys, _later);

	refresh();
}

void Workbench::release(uint link) {
	Part &part = _parts[link];

	if (!part.drivesLink() && part.linkA >= 0 && part.linkB >= 0
		&& part.linkA < (int)_parts.size() && part.linkB < (int)_parts.size())
		untieRope(_parts, part);

	part.linkA = part.linkB = -1;
	part.placement = kPlacementBin;
}

void Workbench::pulleysOf(uint link, Common::Array<uint> &pulleys) const {
	Common::Array<uint> path;

	pulleys.clear();
	followRope(_parts, _parts[link], path);

	for (uint i = 1; i + 1 < path.size(); i++)
		pulleys.push_back(path[i]);
}

} // End of namespace Tim
