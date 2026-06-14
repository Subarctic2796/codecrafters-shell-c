#include <stdio.h>

#include <dirent.h>
#include <readline/readline.h>

#include "common.h"
#include "completion.h"
#include "shellbuiltins.h"

extern stringView PATH;
static stringViews EXECUTABLES = {0};

UserCompList USER_COMP_LIST = {0};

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
    int len = strlen(rl_line_buffer);

    if (rl_line_buffer[len - 1] != ' ') {
        if (start != 0) return NULL;
        rl_attempted_completion_over = 1;
        return rl_completion_matches(input, generator);
    }

    // use custom completions
    // TODO("implement user defined completions");
    string tmp = stringCopy(svTrim(svLit(rl_line_buffer, len)));
    bool found = false;
    UserCompletion uc = {0};
    for (size_t i = 0; i < USER_COMPLETIONS.cnt; i++) {
        uc = USER_COMPLETIONS.items[i];
        if (stringsEqual(tmp, uc.name)) {
            found = true;
            break;
        }
    }
    if (!found) {
        free_string(tmp);
        return NULL;
    }

    static char buf[1024] = {0};
    FILE *p = popen(uc.path.items, "r");
    while (fgets(buf, sizeof(buf), p)) {
        string line = stringCopy(svTrim(svFromCstrN(buf, 1024)));
        da_append(&USER_COMP_LIST, (char *)line.items);
    }
    da_append(&USER_COMP_LIST, NULL);
    pclose(p);

    free_string(tmp);
    return USER_COMP_LIST.items;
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
            stringView exe = svFromCstrN(entry->d_name, 256);
            addExecutable(exe);
        }
    }
    free(pathCopy);
}

void setupCompletions(const size_t builtinsLen) {
    USER_COMP_LIST = (UserCompList){0};
    addExecutables(builtinsLen);
    rl_attempted_completion_function = completor;
}

void tearDownCompletions() {
    // user completions
    for (size_t i = 0; i < USER_COMPLETIONS.cnt; i++) {
        UserCompletion uc = USER_COMPLETIONS.items[i];
        free_string(uc.name);
        free_string(uc.path);
    }
    da_free(USER_COMPLETIONS);

    for (size_t i = 0; i < USER_COMP_LIST.cnt; i++) {
        char *comp = USER_COMP_LIST.items[i];
        if (comp != NULL) free(comp);
    }
    da_free(USER_COMP_LIST);

    for (size_t i = 0; i < EXECUTABLES.cnt; i++) {
        free_string(EXECUTABLES.items[i]);
    }
    da_free(EXECUTABLES);
    rl_attempted_completion_function = NULL;
}
