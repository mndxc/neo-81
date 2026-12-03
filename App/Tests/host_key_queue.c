/**
 * @file    host_key_queue.c
 * @brief   Host stand-in for the FreeRTOS keypad queue: a small FIFO of
 *          Token_t. Process_Hardware_Key() pushes; tests pop and execute.
 */
#include "host_key_queue.h"

#define QUEUE_LEN 16   /* same depth as the firmware's keypadQueue */

static Token_t s_queue[QUEUE_LEN];
static int     s_head, s_count;

bool HostKeyQueue_Push(const void *token)
{
    if (s_count == QUEUE_LEN) return false;
    s_queue[(s_head + s_count) % QUEUE_LEN] = *(const Token_t *)token;
    s_count++;
    return true;
}

bool HostKeyQueue_Pop(Token_t *out)
{
    if (s_count == 0) return false;
    *out = s_queue[s_head];
    s_head = (s_head + 1) % QUEUE_LEN;
    s_count--;
    return true;
}

void HostKeyQueue_Clear(void)
{
    s_head = s_count = 0;
}
