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

#if !defined(BACKEND_EVENTS_EMSCRIPTEN_H) && !defined(DISABLE_DEFAULT_EVENTMANAGER)
#define BACKEND_EVENTS_EMSCRIPTEN_H

#include "backends/events/sdl/sdl-events.h"
#include "backends/platform/sdl/emscripten/emscripten.h"
#include "common/events.h"

/**
 * SDL Events manager for Emscripten
 */
class EmscriptenSdlEventSource : public SdlEventSource {
public:
	/**
	 * Gets and processes SDL events.
	 */
	bool pollEvent(Common::Event &event) override;

	/** What a game may ask for, see OSystem::kFeatureTouchDrag and kFeaturePinchGesture. */
	void setTouchDrag(bool enable);
	bool isTouchDrag() const { return _touchDrag; }
	void setPinchToGame(bool enable) { _pinchToGame = enable; }
	bool isPinchToGame() const { return _pinchToGame; }

protected:
	void preprocessEvents(SDL_Event *event) override;

private:
	struct Finger {
		SDL_FingerID id = 0; ///< 0 if it is not down
		float x = 0;
		float y = 0;
	};

	Common::Point toWindow(const Finger &finger);
	void press(SDL_Event *event, uint8 button, const Common::Point &at);
	void release(SDL_Event *event, uint8 button, const Common::Point &at);
	void fingerDown(SDL_Event *event);
	void fingerMoved(SDL_Event *event);
	void fingerUp(SDL_Event *event);
	int spread();

	bool _touchDrag = false;
	bool _pinchToGame = false;

	Finger _fingers[2];
	Common::Point _start;     ///< where the first one was put down
	bool _mayTap = false;     ///< neither has gone anywhere yet
	bool _dragging = false;   ///< the left button is down
	bool _two = false;        ///< there have been two since the first was put down
	int _spread = 0;          ///< how far apart they were at the last pinch
	int _pinch = 0;           ///< one that is still to be sent, 0 if there is none
	Common::Point _pinchedAt;

	uint8 _tapped = 0;        ///< the button that a tap still has to let go of
	Common::Point _tappedAt;
	uint32 _tapEnds = 0;
};

#endif /* BACKEND_EVENTS_EMSCRIPTEN_H */
