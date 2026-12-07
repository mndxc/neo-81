/**
 * @file    web.h
 * @brief   The simulator's hooks for the browser build.
 *
 * web.c implements them for Emscripten; web_none.c, for the desktop, does
 * nothing. CMake builds one or the other, so no other simulator file needs
 * to know which it is.
 */
#ifndef SIM_WEB_H
#define SIM_WEB_H

/** Before the calculator starts: load what an earlier visit saved. */
void SimWeb_Start(void);

/** After a save: keep the saved files in the browser. */
void SimWeb_Saved(void);

/** Press the keys the page's keypad queued (it calls Web_PressKey). */
void SimWeb_PressQueued(void);

/** While a program runs: give the page a moment to draw and take clicks. */
void SimWeb_Yield(void);

#endif /* SIM_WEB_H */
