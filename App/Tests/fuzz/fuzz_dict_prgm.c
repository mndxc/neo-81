/* Seeds and dictionary for fuzz_prgm: program bodies, one command per line. */
#include <stddef.h>

const char *const k_fuzz_seeds[] = {
    "1->A\nA+1->A\nDisp A",
    "Lbl 1\nIS>(A,5)\nDisp A\nEnd",
    "If A=0\nStop\nDisp 7",
    "prgm1",
    "ClrHome\nDisp \"HI\"\nPause\nDisp 2",
    "Input B\nDisp B*2",
    "All-\nDispGraph\nDrawF X^2\nLine(0,0,1,1)", NULL,
};

const char *const k_fuzz_dict[] = {
    "\n", ":", "1", "5", "A", "B", "->", "+", "*", "=", "<", "(", ")", ",", "\"",
    "Lbl ", "If ", "Then", "Else", "End", "Stop", "Return", "Pause", "Disp ",
    "Input ", "Prompt ", "ClrHome", "DispHome", "DispGraph", "DrawF ",
    "IS>(", "DS<(", "prgm1", "prgm2", "Line(", "PT-On(", "Shade(", "ClrDraw",
    "All-", "Y1-On", "sin ", "[A]", "nDeriv(", "{x}(", NULL,
};
