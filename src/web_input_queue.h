/**
 * web_input_queue.h - Key event queue for DOOM WebAssembly port
 * 
 * Ring buffer implementation for receiving key events from JavaScript.
 */

#ifndef WEB_INPUT_QUEUE_H
#define WEB_INPUT_QUEUE_H

#include <stdint.h>

/**
 * Initialize the input queue.
 * Must be called before any other input functions.
 */
void input_queue_init(void);

/**
 * Push a key event to the queue.
 * @param doom_key The DOOM key code
 * @param pressed 1 if key pressed, 0 if released
 */
void input_queue_push(unsigned char doom_key, int pressed);

/**
 * Pop a key event from the queue.
 * @param pressed Output: 1 if key pressed, 0 if released
 * @param doom_key Output: The DOOM key code
 * @return 1 if an event was available, 0 if queue was empty
 */
int input_queue_pop(int* pressed, unsigned char* doom_key);

/**
 * Check if there are pending key events.
 * @return 1 if events are pending, 0 if queue is empty
 */
int input_queue_has_events(void);

/**
 * Clear all pending key events.
 */
void input_queue_clear(void);

#endif // WEB_INPUT_QUEUE_H
