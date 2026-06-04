#include <linux/limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "common.h"

typedef struct {
    stringView *items;
    size_t cnt, cap;
} stringViews;

static stringViews stringViewSplitChar(const stringView s, const char delim) {
    stringViews svs = {0};
    stringView sv = (stringView)s;
    while (sv.cnt != 0) {
        size_t i = 0;
        while (i < sv.cnt && sv.items[i] != delim) {
            i++;
        }
        da_append(&svs, svLit(sv.items, i));

        if (i < sv.cnt) i++;
        sv.cnt -= i;
        sv.items += i;
    }
    return svs;
}

static const stringView BUILTINS[] = {
    svConst("echo"), svConst("exit"), svConst("type"),
    svConst("pwd"),  svConst("cd"),
};

static stringView HOME = {0};
static stringView PATH = {0};
static stringViews PATH_ARR = {0};

// if arg is a builtin return the index
// if arg is in the PATH return -1, and sets fpath to the path
// if arg is not found return -2
static int typeX_builtin(const stringView arg, stringView *fpath) {
    for (size_t i = 0; i < ARRAY_LEN(BUILTINS); i++) {
        if (stringsEqual(arg, BUILTINS[i])) return i;
    }
    for (size_t i = 0; i < PATH_ARR.cnt; i++) {
        stringView dir = PATH_ARR.items[i];
        int len = snprintf((char *)fpath->items, PATH_MAX, "%.*s/%.*s",
                           (int)dir.cnt, dir.items, (int)arg.cnt, arg.items);
        if (access(fpath->items, X_OK) == 0) {
            fpath->cnt = len;
            return -1;
        }
    }
    return -2;
}

static void type_builtin(const stringView arg) {
    static char FPATH_BUF[PATH_MAX] = {0};
    stringView fpath = svLit(FPATH_BUF, 0);
    int type = typeX_builtin(arg, &fpath);
    switch (type) {
    case -2: printf("%.*s: not found\n", (int)arg.cnt, arg.items); break;
    case -1:
        printf("%.*s is %s\n", (int)arg.cnt, arg.items, fpath.items);
        break;
    default:
        printf("%.*s is a shell builtin\n", (int)arg.cnt, arg.items);
        break;
    }
}

static void execCmd(const stringViews cmd) {
    char FPATH_BUF[PATH_MAX] = {0};
    stringView fpath = svLit(FPATH_BUF, 0);
    int type = typeX_builtin(cmd.items[0], &fpath);

    switch (type) {
    case -2:
        printf("%.*s: command not found\n", (int)cmd.items[0].cnt,
               cmd.items[0].items);
        break;
    case -1: {
        char *argv[1025] = {0};
        bool isCustomExe = false;
        if (strncmp("custom_exe_", cmd.items[0].items, 11) == 0) {
            string tmp = stringCopy(cmd.items[0]);
            argv[0] = (char *)tmp.items;
            isCustomExe = true;
        } else {
            argv[0] = (char *)fpath.items;
        }
        pid_t pid = fork();
        switch (pid) {
        case -1: perror("fork"); exit(EXIT_FAILURE);
        case 0:  { // child
                  // make cmd into a form that execvp will accept
            for (size_t i = 1; i < cmd.cnt; i++) {
                string tmp = stringCopy(cmd.items[i]);
                argv[i] = (char *)tmp.items;
            }
            argv[cmd.cnt] = NULL;

            execvp(fpath.items, argv);
        } break;
        default: { // parent
            waitpid(pid, NULL, 0);
            for (size_t i = 1; i < cmd.cnt; i++) {
                free(argv[i]);
            }
            if (isCustomExe) free(argv[0]);
        } break;
        }
    } break;
    default: {
        // TODO: do all of these commands properly and return
        // an exit code of some sort
        int builtinIdx = type;
        switch (builtinIdx) {
        case 0: /* echo */ printf("%s\n", cmd.items[1].items); break;
        case 1: /* exit */ exit(0); break;
        case 2: /* type */ type_builtin(cmd.items[1]); break;
        case 3: /* pwd */ printf("%s\n", getcwd(NULL, 0)); break;
        case 4: /* cd */ {
            stringView pathSV = cmd.items[1];
            const char *path = pathSV.items;
            if (stringsEqual(pathSV, svConst("~"))) path = HOME.items;
            if (chdir(path) != 0) {
                printf("cd: %s: No such file or directory\n", path);
            }
        } break;
        default: UNREACHABLE("somehow got a non builtin"); break;
        }
    } break;
    }
}

int main(int argc, char *argv[]) {
    UNUSED(argc);
    UNUSED(argv);

    // SETUP STUFF
    // Flush after every printf
    setbuf(stdout, NULL);

    // get HOME env var
    const char *homeBuf = getenv("HOME");
    HOME = svLit(homeBuf, strnlen(homeBuf, PATH_MAX));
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
        if (len == 0) continue;
        input[len] = '\0';

        stringView CMD_SV = svLit(input, len);
        stringViews CMD = stringViewSplitChar(CMD_SV, ' ');

        execCmd(CMD);
    }

    da_free(PATH_ARR);

    return 0;
}
