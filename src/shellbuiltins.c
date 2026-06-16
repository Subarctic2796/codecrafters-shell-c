#include <stdio.h>

#include <linux/limits.h>
#include <readline/history.h>
#include <readline/readline.h>
#include <sys/wait.h>

#include "common.h"
#include "maps.h"
#include "shellbuiltins.h"

Jobs JOBS = {0};
extern char FPATH_BUF[PATH_MAX];
extern stringViews PATH_ARR;

static int typeBuiltin(const stringViews cmd);

static int echoBuiltin(const stringViews cmd) {
    for (size_t i = 0; i < cmd.cnt; i++) {
        stringView s = cmd.items[i];
        printf("%.*s", (int)s.cnt, s.items);
        if (i != cmd.cnt - 1) putchar(' ');
    }
    putchar('\n');
    return 0;
}

extern bool STOP;
static int exitBuiltin(const stringViews cmd) {
    UNUSED(cmd);
    STOP = true;
    return 0;
}

static int pwdBuiltin(const stringViews cmd) {
    UNUSED(cmd);
    puts(getcwd(NULL, 0));
    return 0;
}

static int cdBuiltin(const stringViews cmd) {
    const char *path = cmd.items[0].items;
    if (chdir(path) != 0) {
        printf("cd: %s: No such file or directory\n", path);
    }
    return 0;
}

StrStrMap USER_COMPLETIONS = {0};

static int completeBuiltin(const stringViews cmd) {
    stringView flag = cmd.items[0];
    if (stringsEqual(flag, svConst("-p"))) {
        stringView name = cmd.items[1];
        // for (size_t i = 0; i < USER_COMPLETIONS.cnt; i++) {
        //     UserCompletion uc = USER_COMPLETIONS.items[i];
        //     if (stringsEqual(name, uc.name)) {
        //         printf("complete -C '%.*s' %.*s\n", (int)uc.path.cnt,
        //                uc.path.items, (int)name.cnt, name.items);
        //         return 0;
        //     }
        // }
        string path = {0};
        if (StrStrMapGet(&USER_COMPLETIONS, name, &path)) {
            printf("complete -C '%.*s' %.*s\n", (int)path.cnt, path.items,
                   (int)name.cnt, name.items);
            return 0;
        }

        printf("complete: %.*s: no completion specification\n", (int)name.cnt,
               name.items);
        return 0;
    } else if (stringsEqual(flag, svConst("-C"))) {
        // UserCompletion uc = {stringCopy(cmd.items[1]),
        //                      stringCopy(cmd.items[2])};
        // da_append(&USER_COMPLETIONS, uc);

        string name = cmd.items[1];
        if (!StrStrMapContains(&USER_COMPLETIONS, name)) {
            name = stringCopy(cmd.items[1]);
        }
        StrStrMapSet(&USER_COMPLETIONS, name, stringCopy(cmd.items[2]));
        return 0;
    } else if (stringsEqual(flag, svConst("-r"))) {
        stringView name = cmd.items[1];
        // int idx = -1;
        // UserCompletion uc = {0};
        // for (size_t i = 0; i < USER_COMPLETIONS.cnt; i++) {
        //     uc = USER_COMPLETIONS.items[i];
        //     if (stringsEqual(name, uc.name)) {
        //         idx = (int)i;
        //         break;
        //     }
        // }
        // if (idx == -1) return 0;
        //
        // free_string(uc.name);
        // free_string(uc.path);
        // da_remove_unordered(&USER_COMPLETIONS, idx);
        StrStrMapDelete(&USER_COMPLETIONS, name);
    }
    return 0;
}

static int jobsBuiltin(const stringViews cmd) {
    UNUSED(cmd);

    for (size_t i = 0; i < JOBS.cnt; i++) {
        Job *job = &JOBS.items[i];

        // check if done
        int status;
        pid_t result = waitpid(job->pid, &status, WNOHANG);
        switch (result) {
        case -1: break;
        case 0:  break;
        default: {
            if (WIFEXITED(status) || WIFSIGNALED(status)) job->status = JS_DONE;
        } break;
        }

        // display
        char kind = ' ';
        if (i == JOBS.cnt - 2) {
            kind = '-';
        } else if (i == JOBS.cnt - 1) {
            kind = '+';
        }
        const char *amp = job->status == JS_RUNNING ? " &" : "";
        printf("[%d]%c  %-24s%s%s\n", job->number, kind,
               JobStatusString(job->status), job->name.items, amp);
    }

    // update jobs arr
    size_t cnt = JOBS.cnt;
    for (size_t i = 0; i < cnt; i++) {
        if (JOBS.items[i].status == JS_DONE) {
            free_string(JOBS.items[i].name);
            da_remove_unordered(&JOBS, i);
        }
    }
    return 0;
}

static int historyBuiltin(const stringViews cmd) {
    HISTORY_STATE *state = history_get_history_state();

    stringView arg = cmd.items[0];
    if (stringsEqual(arg, svConst("-r"))) {
        read_history(cmd.items[1].items);
        return 0;
    } else if (stringsEqual(arg, svConst("-w"))) {
        write_history(cmd.items[1].items);
        return 0;
    } else if (stringsEqual(arg, svConst("-a"))) {
        append_history(history_length - history_lines_written_to_file,
                       cmd.items[1].items);
        return 0;
    }

    int start = 0;
    if (cmd.cnt != 0) {
        int tmp = atoi(cmd.items[0].items);
        start = state->length - tmp;
    }

    for (int i = start; i < state->length; i++) {
        HIST_ENTRY *entry = state->entries[i];
        printf("    %d %s\n", i + 1, entry->line);
    }

    return 0;
}

static inline bool isValidIdent(const stringView ident) {
    if (isdigit(ident.items[0])) return false;
    for (size_t i = 0; i < ident.cnt; i++) {
        char c = ident.items[i];
        if (!(isalnum(c) || c == '_')) return false;
    }
    return true;
}

extern StrStrMap ENV;
static int declareBuiltin(const stringViews cmd) {
    switch (cmd.cnt) {
    case 1: {
        stringViews split = svSplitChar(cmd.items[0], '=');

        string key = split.items[0];
        if (!isValidIdent(key)) {
            printf("declare: `%s': not a valid identifier\n", key.items);
            break;
        }

        if (!StrStrMapContains(&ENV, key)) key = stringCopy(key);
        StrStrMapSet(&ENV, key, stringCopy(split.items[1]));
        da_free(split);
    } break;
    case 2: {
        stringView flag = cmd.items[0];
        if (!stringsEqual(flag, svConst("-p"))) break;

        stringView var = cmd.items[1];
        string value = {0};
        if (StrStrMapGet(&ENV, var, &value)) {
            printf("declare -- %.*s=\"%s\"\n", (int)var.cnt, var.items,
                   value.items);
        } else {
            printf("declare: %.*s: not found\n", (int)var.cnt, var.items);
        }
    } break;
    default: break;
    }
    return 0;
}

static int typeBuiltin(const stringViews cmd) {
    stringView fpath = svLit(FPATH_BUF, 0);
    const stringView arg = cmd.items[0];
    int type = typeXBuiltin(arg, &fpath);
    switch (type) {
    case -2: printf("%.*s: not found\n", (int)arg.cnt, arg.items); break;
    case -1:
        printf("%.*s is %s\n", (int)arg.cnt, arg.items, fpath.items);
        break;
    default:
        printf("%.*s is a shell builtin\n", (int)arg.cnt, arg.items);
        break;
    }
    return 0;
}

#define BUILTIN(name, fn) {svConst(name), fn}

const Builtin BUILTINS[] = {
    BUILTIN("echo", echoBuiltin),       BUILTIN("exit", exitBuiltin),
    BUILTIN("type", typeBuiltin),       BUILTIN("pwd", pwdBuiltin),
    BUILTIN("cd", cdBuiltin),           BUILTIN("complete", completeBuiltin),
    BUILTIN("jobs", jobsBuiltin),       BUILTIN("history", historyBuiltin),
    BUILTIN("declare", declareBuiltin),
};

const size_t BUILTINS_CNT = ARRAY_LEN(BUILTINS);

// if arg is a builtin return the index
// if arg is in the PATH return -1, and sets fpath to the path
// if arg is not found return -2
int typeXBuiltin(const stringView arg, stringView *fpath) {
    for (size_t i = 0; i < ARRAY_LEN(BUILTINS); i++) {
        if (stringsEqual(arg, BUILTINS[i].name)) return i;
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
