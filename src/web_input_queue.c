/**
 * web_input_queue.c - Key event queue implementation
 * 
 * Ring buffer for handling keyboard/touch events from JavaScript.
 */

#include "web_input_queue.h"
#include "web_platform.h"

// Key event structure stored in queue
typedef struct {
    unsigned char doom_key;
    unsigned char pressed;
} key_event_t;

// Ring buffer for key events
static key_event_t key_queue[KEY_QUEUE_SIZE];
static unsigned int queue_write_index = 0;
static unsigned int queue_read_index = 0;

void input_queue_init(void) {
    queue_write_index = 0;
    queue_read_index = 0;
}

void input_queue_push(unsigned char doom_key, int pressed) {
    // Calculate next write index
    unsigned int next_write = (queue_write_index + 1) % KEY_QUEUE_SIZE;
    
    // Check if queue is full (would overwrite unread data)
    if (next_write == queue_read_index) {
        // Queue is full, drop oldest event
        queue_read_index = (queue_read_index + 1) % KEY_QUEUE_SIZE;
    }
    
    // Store the event
    key_queue[queue_write_index].doom_key = doom_key;
    key_queue[queue_write_index].pressed = pressed ? 1 : 0;
    
    // Advance write index
    queue_write_index = next_write;
}

int input_queue_pop(int* pressed, unsigned char* doom_key) {
    // Check if queue is empty
    if (queue_read_index == queue_write_index) {
        return 0;
    }
    
    // Read the event
    *doom_key = key_queue[queue_read_index].doom_key;
    *pressed = key_queue[queue_read_index].pressed;
    
    // Advance read index
    queue_read_index = (queue_read_index + 1) % KEY_QUEUE_SIZE;
    
    return 1;
}

int input_queue_has_events(void) {
    return queue_read_index != queue_write_index;
}

void input_queue_clear(void) {
    queue_write_index = 0;
    queue_read_index = 0;
}
