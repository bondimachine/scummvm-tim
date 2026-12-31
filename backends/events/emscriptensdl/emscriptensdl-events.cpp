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

#ifdef __EMSCRIPTEN__

#include "backends/events/emscriptensdl/emscriptensdl-events.h"
#include "backends/graphics/sdl/sdl-graphics.h"

/** As far as a finger may go while it is held still. */
static const int kTapReach = 10;

/** How long a tap holds the button. */
static const uint32 kTapTime = 50;

/** How much two fingers have to go apart, or towards each other, to be told about. */
static const int kPinchStep = 2;

bool EmscriptenSdlEventSource::pollEvent(Common::Event &event) {
	if (_tapped && g_system->getMillis() >= _tapEnds) {
		SDL_Event up = {};
		release(&up, _tapped, _tappedAt);
		_tapped = 0;
		SDL_PushEvent(&up);
	}

	bool found = SdlEventSource::pollEvent(event);

	if (!found && _pinch) {
		processMouseEvent(event, _pinchedAt.x, _pinchedAt.y);
		event.type = Common::EVENT_PINCH;
		event.pinch = _pinch;
		_pinch = 0;
		found = true;
	}

	if (event.type != Common::EVENT_QUIT && event.type != Common::EVENT_RETURN_TO_LAUNCHER) {
		// yield to the browser and process timers
		// (after polling the events to ensure synchronous event processing)
		g_system->delayMillis(0);
	}

	return found;
}

void EmscriptenSdlEventSource::setTouchDrag(bool enable) {
	if (_touchDrag == enable)
		return;

	if (_dragging) {
		SDL_Event up = {};
		release(&up, SDL_BUTTON_LEFT, toWindow(_fingers[0]));
		SDL_PushEvent(&up);
	}

	_touchDrag = enable;
	_dragging = _mayTap = _two = false;
	_fingers[0].id = _fingers[1].id = 0;
	_pinch = 0;
}

void EmscriptenSdlEventSource::preprocessEvents(SDL_Event *event) {
	if (!_touchDrag || isTouchPortTouchpadMode(event->tfinger.touchID))
		return;

	// What becomes of them here is not for SdlEventSource to look at again
	switch (event->type) {
	case SDL_EVENT_FINGER_DOWN:
		fingerDown(event);
		break;
	case SDL_EVENT_FINGER_MOTION:
		fingerMoved(event);
		break;
	case SDL_EVENT_FINGER_UP:
	case SDL_EVENT_FINGER_CANCELED:
		fingerUp(event);
		break;
	default:
		break;
	}
}

Common::Point EmscriptenSdlEventSource::toWindow(const Finger &finger) {
	int x, y;
	convertTouchXYToGameXY(finger.x, finger.y, &x, &y);
	return Common::Point(x, y);
}

void EmscriptenSdlEventSource::press(SDL_Event *event, uint8 button, const Common::Point &at) {
	event->type = SDL_EVENT_MOUSE_BUTTON_DOWN;
	event->button.button = button;
	event->button.x = at.x;
	event->button.y = at.y;
}

void EmscriptenSdlEventSource::release(SDL_Event *event, uint8 button, const Common::Point &at) {
	press(event, button, at);
	event->type = SDL_EVENT_MOUSE_BUTTON_UP;
}

int EmscriptenSdlEventSource::spread() {
	return (int)sqrt((double)toWindow(_fingers[0]).sqrDist(toWindow(_fingers[1])));
}

void EmscriptenSdlEventSource::fingerDown(SDL_Event *event) {
	const SDL_TouchFingerEvent touch = event->tfinger;

	event->type = SDL_EVENT_FIRST;

	const int slot = !_fingers[0].id ? 0 : 1;

	// Another finger does not take it from the one that drags something, nor
	// is one that is left over the first of two.
	if (_dragging || _fingers[slot].id || (!slot && _fingers[1].id))
		return;

	_fingers[slot].id = touch.fingerID;
	_fingers[slot].x = touch.x;
	_fingers[slot].y = touch.y;

	if (slot) {
		_two = true;
		_spread = spread();
		return;
	}

	_start = toWindow(_fingers[0]);
	_mayTap = true;
	_two = false;

	event->type = SDL_EVENT_MOUSE_MOTION;
	event->motion.x = _start.x;
	event->motion.y = _start.y;
	event->motion.xrel = event->motion.yrel = 0;
}

void EmscriptenSdlEventSource::fingerMoved(SDL_Event *event) {
	const SDL_TouchFingerEvent touch = event->tfinger;

	event->type = SDL_EVENT_FIRST;

	const int slot = _fingers[0].id == touch.fingerID ? 0 : _fingers[1].id == touch.fingerID ? 1 : -1;

	if (slot < 0)
		return;

	_fingers[slot].x = touch.x;
	_fingers[slot].y = touch.y;

	if (_two) {
		if (!_fingers[0].id || !_fingers[1].id)
			return;

		const int now = spread();

		if (_mayTap && ABS(now - _spread) <= kTapReach && _start.sqrDist(toWindow(_fingers[0])) <= kTapReach * kTapReach)
			return;

		_mayTap = false;

		if (_pinchToGame && _spread > 0 && now > 0 && ABS(now - _spread) >= kPinchStep) {
			const Common::Point a = toWindow(_fingers[0]);
			const Common::Point b = toWindow(_fingers[1]);

			// All of what has not been sent yet goes in one
			_pinch = (_pinch ? _pinch : 1000) * now / _spread;
			_pinchedAt = Common::Point((a.x + b.x) / 2, (a.y + b.y) / 2);
			_spread = now;
		}

		return;
	}

	const Common::Point at = toWindow(_fingers[0]);

	if (_mayTap) {
		if (_start.sqrDist(at) <= kTapReach * kTapReach)
			return;

		// It goes down where the finger did, and where that is now comes next
		_mayTap = false;
		_dragging = true;
		press(event, SDL_BUTTON_LEFT, _start);
		return;
	}

	if (_dragging) {
		event->type = SDL_EVENT_MOUSE_MOTION;
		event->motion.x = at.x;
		event->motion.y = at.y;
		event->motion.xrel = event->motion.yrel = 0;
	}
}

void EmscriptenSdlEventSource::fingerUp(SDL_Event *event) {
	const SDL_TouchFingerEvent touch = event->tfinger;
	const bool canceled = event->type == SDL_EVENT_FINGER_CANCELED;

	event->type = SDL_EVENT_FIRST;

	const int slot = _fingers[0].id == touch.fingerID ? 0 : _fingers[1].id == touch.fingerID ? 1 : -1;

	if (slot < 0)
		return;

	_fingers[slot].id = 0;

	if (!slot && _dragging) {
		_fingers[0].x = touch.x;
		_fingers[0].y = touch.y;
		_dragging = false;
		release(event, SDL_BUTTON_LEFT, toWindow(_fingers[0]));
		return;
	}

	// A tap of two of them is only over with both
	if (!_mayTap || _fingers[0].id || _fingers[1].id)
		return;

	_mayTap = false;

	if (canceled || _tapped)
		return;

	_tapped = _two ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
	_tappedAt = _start;
	_tapEnds = g_system->getMillis() + kTapTime;
	press(event, _tapped, _start);
}

#endif
