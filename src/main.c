#include <linux/limits.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "common.h"

typedef struct {
    stringView *items;
    size_t cnt, cap;
} stringViews;

static stringViews stringViewSplitChar(const stringView s, const char delim) {
    stringViews svs = {0};

    size_t i = 0;
    const char *start = s.items;
    const char *cur = s.items;
    while (i < s.cnt) {
        if (*cur == delim) {
            stringView part = svLit(start, cur - start);
            da_append(&svs, part);
            start = cur;
            start++;
            cur++;
            i++;
        } else {
            cur++;
            i++;
        }
    }
    return svs;
}

static const stringView BUILTINS[] = {
    svConst("echo"),
    svConst("exit"),
    svConst("type"),
};

static stringView PATH = {0};
static stringViews PATH_ARR = {0};

static inline void typeofCmd(stringView arg) {
    for (size_t i = 0; i < ARRAY_LEN(BUILTINS); i++) {
        if (stringsEqual(arg, BUILTINS[i])) {
            printf("%s is a shell builtin\n", arg.items);
            return;
        }
    }
    char fpath[PATH_MAX] = {0};
    for (size_t i = 0; i < PATH_ARR.cnt; i++) {
        stringView dir = PATH_ARR.items[i];
        snprintf(fpath, sizeof(fpath), "%.*s/%.*s", (int)dir.cnt, dir.items,
                 (int)arg.cnt, arg.items);
        if (access(fpath, X_OK) == 0) {
            printf("%s is %s\n", arg.items, fpath);
            return;
        }
    }
    printf("%s: not found\n", arg.items);
}

int main(int argc, char *argv[]) {
    UNUSED(argc);
    UNUSED(argv);

    // SETUP STUFF
    // Flush after every printf
    setbuf(stdout, NULL);

    // get PATH env var
    const char *pathBuf = getenv("PATH");
    if (pathBuf == NULL) {
        fprintf(stderr, "PATH environment variable is not set\n");
        exit(1);
    }
    PATH = svLit(pathBuf, strnlen(pathBuf, PATH_MAX));
    PATH_ARR = stringViewSplitChar(PATH, ':');

    char input[1024] = {0};
    for (;;) {
        printf("$ ");
        if (!fgets(input, sizeof(input), stdin)) break;

        int len = strnlen(input, 1024) - 1;
        input[len] = '\0';

        if (strncmp(input, "exit", 4) == 0) {
            break;
        } else if (strncmp(input, "echo ", 5) == 0) {
            printf("%s\n", input + 5);
        } else if (strncmp(input, "type ", 5) == 0) {
            stringView arg = svLit(input + 5, strnlen(input + 5, 1019));
            typeofCmd(arg);
        } else {
            printf("%s: command not found\n", input);
        }
    }

    return 0;
}
