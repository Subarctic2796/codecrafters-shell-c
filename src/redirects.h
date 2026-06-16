#ifndef INCLUDE_SRC_REDIRECTS_H_
#define INCLUDE_SRC_REDIRECTS_H_

#include "common.h"

typedef struct {
    bool append;
    int fd;
    stringBuilder file;
} Redirect;

static inline void resetRedirect(Redirect *r) {
    r->append = false;
    r->fd = -1;
    r->file.cnt = 0;
}

typedef struct {
    Redirect out;
    Redirect err;
} Redirects;

static inline void resetRedirects(Redirects *r) {
    resetRedirect(&r->out);
    resetRedirect(&r->err);
}

void printRedirects(const Redirects r);
void freeRedirects(Redirects *r);
void setupRedirects(Redirects *r);
void tearDownRedirects(Redirects *r);

#endif // INCLUDE_SRC_REDIRECTS_H_
