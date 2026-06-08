#ifndef INCLUDE_SRC_REDIRECTS_H_
#define INCLUDE_SRC_REDIRECTS_H_

#include "common.h"

typedef struct {
    int stdoutFD, stderrFD;
    stringBuilder stdoutFile, stderrFile;
} Redirects;

static inline void resetRedirects(Redirects *r) {
    r->stdoutFD = -1;
    r->stderrFD = -1;
    r->stdoutFile.cnt = 0;
    r->stderrFile.cnt = 0;
}

void printRedirects(const Redirects r);
void freeRedirects(Redirects *r);
void setupRedirects(Redirects *r);
void tearDownRedirects(Redirects *r);

#endif // INCLUDE_SRC_REDIRECTS_H_
