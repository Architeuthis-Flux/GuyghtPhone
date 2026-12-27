// The X11 window, kept in its own file (xwin.cpp): Xlib's names (Display, Window, Font, None ...) collide with
// the firmware's, so nothing that includes Xlib.h includes a firmware header.
#pragma once
#include <stdint.h>

enum { XW_KEY = 1, XW_BUTTON, XW_MOTION };
struct XwEvent {
    int kind;  // XW_KEY, XW_BUTTON, XW_MOTION
    int code;  // key: 'U' 'D' 'L' 'R' (arrows), '\n' (Enter), 27 (Escape), or the letter; button: 1 left, 2 middle, 3 right, 4 / 5 the wheel
    bool down; // pressed (true) or let go
    int x, y;  // the pointer (buttons and motion)
};

bool xwOpen( int w, int h, bool grab ); // a borderless w x h window at 0,0 on $DISPLAY; false (and why on stderr) without one
bool xwNext( XwEvent* e );              // the next event waiting, false when there is none
void xwShow( const uint16_t* rgb565 );  // the whole frame, w x h, RGB565
void xwClose( );
