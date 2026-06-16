#include <stdio.h>

#include <dirent.h>
#include <readline/readline.h>

#include "common.h"
#include "completion.h"
#include "maps.h"
#include "shellbuiltins.h"

extern char COMMAND_BUFFER[COMMAND_BUFFER_MAX];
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
        string name = EXECUTABLES.items[i++];
        if (strncmp(name.items, input, len) == 0) {
            return strndup(name.items, name.cnt);
        }
    }
    return NULL;
}

char *userGenerator(const char *input, int state) {
    static size_t i, len;
    if (state == 0) {
        i = 0;
        len = strnlen(input, 1024);
    }

    while (i < USER_COMP_LIST.cnt) {
        string comp = USER_COMP_LIST.items[i++];
        if (strncmp(comp.items, input, len) == 0) {
            return strndup(comp.items, comp.cnt);
        }
    }
    return NULL;
}

static stringViews PARTS = {0};
char **completor(const char *input, int start, int end) {
    UNUSED(end);
    rl_attempted_completion_over = 1;
    if (start == 0) return rl_completion_matches(input, generator);

    // use custom completions
    PARTS.cnt = 0;
    int len_ = strlen(rl_line_buffer);
    stringView rlsv = svTrim(svFromCstrN(rl_line_buffer, len_));
    svSplitCharToBuf(&PARTS, rlsv, ' ');
    stringView prog = PARTS.items[0];

    // see if exists
    // bool found = false;
    // UserCompletion uc = {0};
    // for (size_t i = 0; i < USER_COMPLETIONS.cnt; i++) {
    //     uc = USER_COMPLETIONS.items[i];
    //     if (stringsEqual(prog, uc.name)) {
    //         found = true;
    //         break;
    //     }
    // }
    // if (!found) {
    //     return rl_completion_matches(input, rl_filename_completion_function);
    // }

    string path = {0};
    if (!StrStrMapGet(&USER_COMPLETIONS, prog, &path)) {
        return rl_completion_matches(input, rl_filename_completion_function);
    }

    // build command
    memset(COMMAND_BUFFER, 0, COMMAND_BUFFER_MAX);
    stringView curCompleted = PARTS.items[PARTS.cnt - 1];
    stringView rest =
        svTrim(svSlice(rlsv, 1 + prog.cnt, prog.cnt + curCompleted.cnt + 1));
    if (PARTS.cnt == 2) rest = prog;

    // int len = snprintf(
    //     NULL, 0, "COMP_LINE='%s' COMP_POINT=%d %s %.*s %.*s %.*s",
    //     rl_line_buffer, len_, uc.path.items, (int)prog.cnt, prog.items,
    //     (int)curCompleted.cnt, curCompleted.items, (int)rest.cnt,
    //     rest.items);
    // snprintf(COMMAND_BUFFER, len + 1,
    //          "COMP_LINE='%s' COMP_POINT=%d %s %.*s %.*s %.*s",
    //          rl_line_buffer, len_, uc.path.items, (int)prog.cnt, prog.items,
    //          (int)curCompleted.cnt, curCompleted.items, (int)rest.cnt,
    //          rest.items);

    int len = snprintf(
        NULL, 0, "COMP_LINE='%s' COMP_POINT=%d %s %.*s %.*s %.*s",
        rl_line_buffer, len_, path.items, (int)prog.cnt, prog.items,
        (int)curCompleted.cnt, curCompleted.items, (int)rest.cnt, rest.items);
    snprintf(COMMAND_BUFFER, len + 1,
             "COMP_LINE='%s' COMP_POINT=%d %s %.*s %.*s %.*s", rl_line_buffer,
             len_, path.items, (int)prog.cnt, prog.items, (int)curCompleted.cnt,
             curCompleted.items, (int)rest.cnt, rest.items);

    // run command
    FILE *p = popen(COMMAND_BUFFER, "r");
    static char buf[1024] = {0};
    while (fgets(buf, sizeof(buf), p)) {
        // add completions to list
        string line = stringCopy(svTrim(svFromCstrN(buf, 1024)));
        da_append(&USER_COMP_LIST, line);
    }
    pclose(p);

    if (USER_COMP_LIST.cnt == 0) return NULL;

    return rl_completion_matches(input, userGenerator);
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
    USER_COMPLETIONS = (StrStrMap){0};
    addExecutables(builtinsLen);
    rl_attempted_completion_function = completor;
}

void tearDownCompletions() {
    // user completions
    // for (size_t i = 0; i < USER_COMPLETIONS.cnt; i++) {
    //     UserCompletion uc = USER_COMPLETIONS.items[i];
    //     free_string(uc.name);
    //     free_string(uc.path);
    // }
    // da_free(USER_COMPLETIONS);
    freeStrStrMap(&USER_COMPLETIONS);

    for (size_t i = 0; i < USER_COMP_LIST.cnt; i++) {
        free_string(USER_COMP_LIST.items[i]);
    }
    da_free(USER_COMP_LIST);
    da_free(PARTS);

    for (size_t i = 0; i < EXECUTABLES.cnt; i++) {
        free_string(EXECUTABLES.items[i]);
    }
    da_free(EXECUTABLES);

    rl_attempted_completion_function = NULL;
}
