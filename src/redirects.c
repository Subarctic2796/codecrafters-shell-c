#include <fcntl.h>
#include <unistd.h>

#include "common.h"
#include "redirects.h"

void printRedirects(const Redirects r) {
    printf("stdoutAppend: %s\n", r.stdoutAppend ? "true" : "false");
    printf("stderrAppend: %s\n", r.stderrAppend ? "true" : "false");
    printf("stdoutFD    : %d\n", r.stdoutFD);
    printf("stderrFD    : %d\n", r.stderrFD);
    printf("stdoutFile  : %.*s\n", (int)r.stdoutFile.cnt, r.stdoutFile.items);
    printf("stderrFile  : %.*s\n", (int)r.stderrFile.cnt, r.stderrFile.items);
}

void setupRedirects(Redirects *r) {
    int flags = O_WRONLY | O_CREAT;
    if (r->stdoutFile.cnt != 0) {
        r->stdoutFD = dup(STDOUT_FILENO);
        if (r->stdoutAppend) {
            flags |= O_APPEND;
        } else {
            flags |= O_TRUNC;
        }
        int fd = open(r->stdoutFile.items, flags, 0644);
        dup2(fd, STDOUT_FILENO);
        close(fd);
    }
    if (r->stderrFile.cnt != 0) {
        r->stderrFD = dup(STDERR_FILENO);
        if (r->stderrAppend) {
            flags |= O_APPEND;
        } else {
            flags |= O_TRUNC;
        }
        int fd = open(r->stderrFile.items, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        dup2(fd, STDERR_FILENO);
        close(fd);
    }
}

void tearDownRedirects(Redirects *r) {
    if (r->stdoutFD != -1) {
        dup2(r->stdoutFD, STDOUT_FILENO);
        close(r->stdoutFD);
    }
    if (r->stderrFD != -1) {
        dup2(r->stderrFD, STDERR_FILENO);
        close(r->stderrFD);
    }
    resetRedirects(r);
}

void freeRedirects(Redirects *r) {
    tearDownRedirects(r);
    if (r->stdoutFile.cap != 0) da_free(r->stdoutFile);
    if (r->stderrFile.cap != 0) da_free(r->stderrFile);
    *r = (Redirects){0};
    resetRedirects(r);
}
