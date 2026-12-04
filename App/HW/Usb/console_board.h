/**
 * @file    console_board.h
 * @brief   The console (console.c) on the USB serial port: the hooks that
 *          read the board, and the CDC glue. Runs on the USB task.
 */

#ifndef CONSOLE_BOARD_H
#define CONSOLE_BOARD_H

/** Once, on the USB task. */
void ConsoleBoard_Init(void);

/** Every pass of the USB task: input from the host to the console, and
 *  the first prompt when a terminal opens the port. */
void ConsoleBoard_Poll(void);

#endif /* CONSOLE_BOARD_H */
