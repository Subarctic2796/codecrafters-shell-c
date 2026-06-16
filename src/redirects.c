#include <fcntl.h>
#include <unistd.h>

#include "common.h"
#include "redirects.h"

static inline void printRedirect(const Redirect r, const char *prefix) {
    printf("%sAppend: %s\n", prefix, r.append ? "true" : "false");
    printf("%sFD    : %d\n", prefix, r.fd);
    printf("%sFile  : %.*s\n", prefix, (int)r.file.cnt, r.file.items);
}

void printRedirects(const Redirects r) {
    printRedirect(r.out, "stdout");
    printRedirect(r.err, "stderr");
}

static inline void setupRedirect(Redirect *r, int fd) {
    if (r->file.cnt == 0) return;

    int flags = O_WRONLY | O_CREAT;
    r->fd = dup(fd);
    if (r->append) {
        flags |= O_APPEND;
    } else {
        flags |= O_TRUNC;
    }
    int tmpfd = open(r->file.items, flags, 0644);
    dup2(tmpfd, fd);
    close(tmpfd);
}

void setupRedirects(Redirects *r) {
    setupRedirect(&r->out, STDOUT_FILENO);
    setupRedirect(&r->err, STDERR_FILENO);
}

static inline void tearDownRedirect(Redirect *r, int fd) {
    if (r->fd == -1) return;
    dup2(r->fd, fd);
    close(r->fd);
}

void tearDownRedirects(Redirects *r) {
    tearDownRedirect(&r->out, STDOUT_FILENO);
    tearDownRedirect(&r->err, STDERR_FILENO);
    resetRedirects(r);
}

void freeRedirects(Redirects *r) {
    tearDownRedirects(r);
    if (r->out.file.cap != 0) da_free(r->out.file);
    if (r->err.file.cap != 0) da_free(r->err.file);
    *r = (Redirects){0};
    resetRedirects(r);
}
