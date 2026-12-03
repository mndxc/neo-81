/**
 * @file    host_key_queue.h
 * @brief   Host stand-in for the keypad queue (see host_key_queue.c).
 */
#ifndef HOST_KEY_QUEUE_H
#define HOST_KEY_QUEUE_H

#include <stdbool.h>
#include "keypad_map.h"   /* Token_t */

bool HostKeyQueue_Push(const void *token);
bool HostKeyQueue_Pop(Token_t *out);
void HostKeyQueue_Clear(void);

#endif /* HOST_KEY_QUEUE_H */
