#include <stdio.h>

#include <dirent.h>
#include <readline/readline.h>
// #include <unistd.h>

#include "common.h"
#include "completion.h"

typedef int (*BuiltinFn)(const stringViews cmd);

typedef struct {
    stringView name;
    BuiltinFn fn;
} Builtin;

extern stringView PATH;
extern const Builtin BUILTINS[];

static stringViews EXECUTABLES = {0};

char *generator(const char *input, int state) {
    static size_t i, len;
    if (state == 0) {
        i = 0;
        len = strnlen(input, 1024);
    }

    while (i < EXECUTABLES.cnt) {
        stringView name = EXECUTABLES.items[i++];
        if (strncmp(name.items, input, len) == 0) {
            return strndup(name.items, name.cnt);
        }
    }
    return NULL;
}

char **completor(const char *input, int start, int end) {
    UNUSED(end);
    if (start != 0) return NULL;
    rl_attempted_completion_over = 1;
    return rl_completion_matches(input, generator);
}

static void addExecutable(stringView exe) {
    for (size_t i = 0; i < EXECUTABLES.cnt; i++) {
        if (stringsEqual(EXECUTABLES.items[i], exe)) return;
    }
    da_append(&EXECUTABLES, stringCopy(exe));
}

static inline void addExecutables(const size_t builtinsLen) {
    // add builtins first
    for (size_t i = 0; i < builtinsLen; i++) {
        addExecutable(BUILTINS[i].name);
    }

    // add things from path
    char *pathCopy = strdup(PATH.items);
    for (char *curPath = strtok(pathCopy, ":"); curPath != NULL;
         curPath = strtok(NULL, ":")) {
        DIR *dir = opendir(curPath);
        if (!dir) continue;

        struct dirent *entry;
        while ((entry = readdir(dir))) {
            if (entry->d_name[0] == '.') continue;
            stringView exe = svLit(entry->d_name, strnlen(entry->d_name, 258));
            addExecutable(exe);
        }
    }
    free(pathCopy);
}

void setupCompletions(const size_t builtinsLen) {
    addExecutables(builtinsLen);
    rl_attempted_completion_function = completor;
}

void tearDownCompletions() {
    for (size_t i = 0; i < EXECUTABLES.cnt; i++) {
        free_string(EXECUTABLES.items[i]);
    }
    da_free(EXECUTABLES);
    rl_attempted_completion_function = NULL;
}
