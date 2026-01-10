/**
 * doomgeneric_web.c - Web platform layer for DOOM
 * 
 * Implements the DG_* interface required by doomgeneric for browser environments.
 * Uses Emscripten for WebAssembly compilation and exports functions for
 * JavaScript to call for input handling and screen buffer access.
 * 
 * Key features:
 * - No SDL dependency (pure Canvas2D rendering via JS)
 * - Single-threaded (no pthreads/SharedArrayBuffer required)
 * - Input events received from JavaScript via exported functions
 * - Screen buffer exposed to JavaScript for direct Canvas rendering
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include <emscripten.h>
#include <emscripten/html5.h>

// Include doomgeneric headers
#include "doomgeneric.h"
#include "doomkeys.h"
#include "m_argv.h"

// Include our web platform headers
#include "web_platform.h"
#include "web_input_queue.h"

// Screen buffer pointer (defined in doomgeneric.c, we just access it)
extern pixel_t* DG_ScreenBuffer;

// Start time for tick calculation
static double start_time_ms = 0;

// Flag to indicate if DOOM has been initialized
static int doom_initialized = 0;

// ---------------------------------------------------------------------------
// EMSCRIPTEN EXPORTED FUNCTIONS (called from JavaScript)
// ---------------------------------------------------------------------------

/**
 * Push a key event into the input queue.
 * Called from JavaScript when a key is pressed or released.
 * 
 * @param doom_key The DOOM key code (see web_platform.h constants)
 * @param pressed 1 for key press, 0 for key release
 */
EMSCRIPTEN_KEEPALIVE
void web_push_key_event(int doom_key, int pressed) {
    input_queue_push((unsigned char)doom_key, pressed);
}

/**
 * Check if there are pending key events.
 * 
 * @return 1 if events are pending, 0 otherwise
 */
EMSCRIPTEN_KEEPALIVE
int web_has_key_event(void) {
    return input_queue_has_events();
}

/**
 * Get the pointer to the screen buffer for direct JS access.
 * The buffer is RGBA format, 32 bits per pixel.
 * 
 * @return Pointer to the screen buffer (can be used with Module.HEAPU8)
 */
EMSCRIPTEN_KEEPALIVE
uintptr_t web_get_screen_buffer_ptr(void) {
    return (uintptr_t)DG_ScreenBuffer;
}

/**
 * Get the screen width.
 * @return Screen width in pixels (320)
 */
EMSCRIPTEN_KEEPALIVE
int web_get_screen_w(void) {
    return DOOMGENERIC_RESX;
}

/**
 * Get the screen height.
 * @return Screen height in pixels (200)
 */
EMSCRIPTEN_KEEPALIVE
int web_get_screen_h(void) {
    return DOOMGENERIC_RESY;
}

/**
 * Check if DOOM has been fully initialized.
 * @return 1 if initialized, 0 otherwise
 */
EMSCRIPTEN_KEEPALIVE
int web_is_doom_initialized(void) {
    return doom_initialized;
}

/**
 * Clear all pending input events.
 * Useful when restarting or refocusing.
 */
EMSCRIPTEN_KEEPALIVE
void web_clear_input(void) {
    input_queue_clear();
}

// ---------------------------------------------------------------------------
// DOOM GENERIC PLATFORM FUNCTIONS (called by doomgeneric)
// ---------------------------------------------------------------------------

/**
 * Initialize the platform.
 * Called once at startup by doomgeneric.
 */
void DG_Init(void) {
    // Initialize the input queue
    input_queue_init();
    
    // Record start time for tick calculation
    start_time_ms = emscripten_get_now();
    
    printf("[DOOM Web] Platform initialized\n");
    printf("[DOOM Web] Screen: %dx%d\n", DOOMGENERIC_RESX, DOOMGENERIC_RESY);
}

/**
 * Draw a frame to the screen.
 * Called every frame by doomgeneric after rendering.
 * 
 * In this implementation, we don't do anything here because JavaScript
 * reads the screen buffer directly and handles the Canvas rendering.
 * The rendering is triggered by the main loop in JavaScript.
 */
void DG_DrawFrame(void) {
    // Mark as initialized after first frame
    if (!doom_initialized) {
        doom_initialized = 1;
        printf("[DOOM Web] First frame rendered, game ready\n");
    }
    
    // Notify JavaScript that a frame is ready
    // This is handled by the main loop calling doomgeneric_Tick
    // JS will read DG_ScreenBuffer and render to Canvas
}

/**
 * Sleep for a specified number of milliseconds.
 * In browser environment, we can't actually sleep without blocking,
 * so this is effectively a no-op. The main loop timing is handled
 * by emscripten_set_main_loop.
 * 
 * @param ms Milliseconds to sleep (ignored in browser)
 */
void DG_SleepMs(uint32_t ms) {
    // No-op in browser - can't block the main thread
    // The emscripten main loop handles timing
    (void)ms;
}

/**
 * Get the current time in milliseconds.
 * Used by DOOM for timing calculations.
 * 
 * @return Current time in milliseconds since initialization
 */
uint32_t DG_GetTicksMs(void) {
    double now = emscripten_get_now();
    return (uint32_t)(now - start_time_ms);
}

/**
 * Get the next key event from the input queue.
 * Called repeatedly by DOOM to process input events.
 * 
 * @param pressed Output: 1 if key was pressed, 0 if released
 * @param doom_key Output: The DOOM key code
 * @return 1 if an event was available, 0 if no more events
 */
int DG_GetKey(int* pressed, unsigned char* doom_key) {
    return input_queue_pop(pressed, doom_key);
}

/**
 * Set the window title.
 * In browser, we update the document title via JavaScript.
 * 
 * @param title The new title
 */
void DG_SetWindowTitle(const char* title) {
    // Update browser title via JavaScript
    EM_ASM({
        if (typeof document !== 'undefined') {
            document.title = UTF8ToString($0);
        }
    }, title);
}

// ---------------------------------------------------------------------------
// MAIN FUNCTION
// ---------------------------------------------------------------------------

/**
 * Main loop callback for Emscripten.
 * Called repeatedly by the browser's requestAnimationFrame.
 */
static void main_loop(void) {
    doomgeneric_Tick();
}

/**
 * Main entry point.
 * Sets up DOOM with command line arguments and starts the main loop.
 * EMSCRIPTEN_KEEPALIVE ensures this function is not removed by dead code elimination.
 */
EMSCRIPTEN_KEEPALIVE
int main(int argc, char** argv) {
    printf("[DOOM Web] Starting DOOM...\n");
    
    // If no arguments provided, use default IWAD path
    if (argc < 2) {
        // Create default arguments
        static char* default_argv[] = {
            "doom",
            "-iwad",
            "/wad/iwad.wad",
            NULL
        };
        argc = 3;
        argv = default_argv;
    }
    
    printf("[DOOM Web] Args: ");
    for (int i = 0; i < argc; i++) {
        printf("%s ", argv[i]);
    }
    printf("\n");
    
    // Create DOOM instance
    doomgeneric_Create(argc, argv);
    
    printf("[DOOM Web] DOOM initialized, starting main loop\n");
    
    // Start the main loop
    // 0 = use requestAnimationFrame
    // 1 = simulate infinite loop (required for proper operation)
    emscripten_set_main_loop(main_loop, 0, 1);
    
    return 0;
}
