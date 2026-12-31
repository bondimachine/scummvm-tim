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

// Disable symbol overrides so that we can use system headers.
#define FORBIDDEN_SYMBOL_ALLOW_ALL

#include "backends/platform/ios7/ios7_touch_controller.h"
#include "backends/platform/ios7/ios7_video.h"

@implementation TouchController {
	UITouch *_touch;
	CGPoint _start; ///< where that was put down, as the view has it
	BOOL _mayDrag;  ///< it is on its own, and has not gone far yet
}

@dynamic view;
@dynamic isConnected;

- (id)initWithView:(iPhoneView *)view {
	self = [super initWithView:view];

	_touch = nil;
	// Touches should always be present in iOS view
	[self setIsConnected:YES];

	return self;
}

- (BOOL)shouldHandleTouch:(UITouch *)touch {
	// In iOS touchpads will trigger UITouchTypeIndirect events
	// However, they will also send mose events. Make sure to
	// block the UITouchTypeIndirect but not in Apple TV OS where
	// they are required as the Apple TV remote sends touh events
	// but no mouse events.
#if TARGET_OS_IOS
	return touch != nil && (touch.type == UITouchTypeDirect || touch.type == UITouchTypePencil);
#else
	return YES;
#endif
}

#if TARGET_OS_IOS
- (BOOL)isDragging {
	return [[self view] isTouchDragging];
}

- (void)endDrag {
	if ([self isDragging]) {
		[[self view] addEvent:InternalEvent(kInputMouseLeftButtonUp, 0, 0)];
		[[self view] setIsTouchDragging:NO];
	}

	_mayDrag = NO;
}

/** Whether what a finger does next is only for the button that it may press. */
- (BOOL)waitsForDrag:(UITouch *)touch {
	// As far as a finger may go while it is held still
	const CGFloat reach = 10;

	if (![[self view] touchDrag] || iOS7_getCurrentTouchMode() != kTouchModeDirect || [self isDragging] || [[self view] isLongPressing])
		return NO;

	if (!_mayDrag)
		return YES;

	const CGPoint p = [touch locationInView:[self view]];

	if (hypot(p.x - _start.x, p.y - _start.y) <= reach)
		return YES;

	// The pointer is still where it was put down
	_mayDrag = NO;
	[[self view] cancelTap];
	[[self view] setIsTouchDragging:YES];
	[[self view] addEvent:InternalEvent(kInputMouseLeftButtonDown, 0, 0)];

	return NO;
}
#endif

- (void)touchesBegan:(NSSet *)touches withEvent:(UIEvent *)event {
#if TARGET_OS_IOS
	// Another finger does not take it from the one that drags something
	if ([self isDragging])
		return;

	_mayDrag = [[event allTouches] count] == 1;
	_start = [[touches anyObject] locationInView:[self view]];
#endif

	_touch = [touches anyObject];

	if ([self shouldHandleTouch:_touch]) {
		CGPoint p = [self getLocationInView:_touch];
		[[self view] addEvent:InternalEvent(kInputTouchBegan, p.x, p.y)];
	}
}

- (void)touchesMoved:(NSSet *)touches withEvent:(UIEvent *)event {
	UITouch *t = [touches containsObject:_touch] ? _touch : [touches anyObject];

	if (t != _touch) {
		// We shouldn't end up here but if we do bail out
		return;
	}
	_touch = t;
	if ([self shouldHandleTouch:_touch]) {
#if TARGET_OS_IOS
		if ([self waitsForDrag:_touch])
			return;
#endif

		CGPoint p = [self getLocationInView:_touch];
		[[self view] addEvent:InternalEvent(kInputTouchMoved, p.x, p.y)];
	}
}

- (void)touchesEnded:(NSSet *)touches withEvent:(UIEvent *)event {
#if TARGET_OS_IOS
	if ([self isDragging] && ![touches containsObject:_touch])
		return;

	[self endDrag];
#endif
	_touch = nil;
}

- (void)touchesCancelled:(NSSet *)touches withEvent:(UIEvent *)event {
#if TARGET_OS_IOS
	if ([self isDragging] && ![touches containsObject:_touch])
		return;

	[self endDrag];
#endif
	_touch = nil;
}

@end
