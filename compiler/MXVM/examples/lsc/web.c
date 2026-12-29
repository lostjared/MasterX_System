// Fixed-signature cstd imports used by the games. The checked ls-C runtime
// handles virtual pointers, formatted I/O and files in Emscripten's MEMFS.
#include <emscripten.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "../../modules/cstd/cstd.h"

int cstd_ready(void) { return 1; }
long long cstd_time(void) { return (long long)time(NULL); }
int cstd_puts(const char *text) { return puts(text); }
double cstd_fmin(double x, double y) { return fmin(x, y); }
double cstd_fmax(double x, double y) { return fmax(x, y); }
long long cstd_strrchr_index(const char *text, int c) {
    const char *found = strrchr(text, c);
    return found ? found - text : -1;
}

// Yield to the browser between frames in the SDK's synchronous graphics loop.
int __wrap_gfx_delay(int milliseconds) {
    if (milliseconds < 0) return 0;
    emscripten_sleep(milliseconds);
    return 1;
}
