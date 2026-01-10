/**
 * web_platform.h - Shared constants for DOOM WebAssembly port
 * 
 * Platform definitions and key mappings for the browser-based DOOM port.
 */

#ifndef WEB_PLATFORM_H
#define WEB_PLATFORM_H

// Screen dimensions (320x200 as per original DOOM)
#define DOOM_SCREEN_WIDTH  320
#define DOOM_SCREEN_HEIGHT 200

// Key queue size (ring buffer)
#define KEY_QUEUE_SIZE 64

// DOOM key codes (from doomkeys.h, duplicated for convenience in JS communication)
#define DOOM_KEY_RIGHTARROW 0xae
#define DOOM_KEY_LEFTARROW  0xac
#define DOOM_KEY_UPARROW    0xad
#define DOOM_KEY_DOWNARROW  0xaf
#define DOOM_KEY_STRAFE_L   0xa0
#define DOOM_KEY_STRAFE_R   0xa1
#define DOOM_KEY_USE        0xa2
#define DOOM_KEY_FIRE       0xa3
#define DOOM_KEY_ESCAPE     27
#define DOOM_KEY_ENTER      13
#define DOOM_KEY_TAB        9
#define DOOM_KEY_RSHIFT     0xb6  // (0x80+0x36)
#define DOOM_KEY_RCTRL      0x9d  // (0x80+0x1d)
#define DOOM_KEY_RALT       0xb8  // (0x80+0x38)
#define DOOM_KEY_F1         0xbb  // (0x80+0x3b)
#define DOOM_KEY_F2         0xbc
#define DOOM_KEY_F3         0xbd
#define DOOM_KEY_F4         0xbe
#define DOOM_KEY_F5         0xbf
#define DOOM_KEY_F6         0xc0
#define DOOM_KEY_F7         0xc1
#define DOOM_KEY_F8         0xc2
#define DOOM_KEY_F9         0xc3
#define DOOM_KEY_F10        0xc4
#define DOOM_KEY_F11        0xd7
#define DOOM_KEY_F12        0xd8
#define DOOM_KEY_BACKSPACE  0x7f
#define DOOM_KEY_PAUSE      0xff
#define DOOM_KEY_EQUALS     0x3d
#define DOOM_KEY_MINUS      0x2d

// Sound placeholder (for future implementation)
#define AUDIO_SAMPLE_RATE   44100
#define AUDIO_BUFFER_SIZE   2048

#endif // WEB_PLATFORM_H
