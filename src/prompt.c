#include "prompt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <stdint.h>
#include <ctype.h>

bool prompt_available(void) {
    return isatty(STDIN_FILENO) &&
            isatty(STDERR_FILENO);
}

static bool color_enabled(void) {
    const char *term = getenv("TERM");

    return isatty(STDERR_FILENO) &&
            !getenv("NO_COLOR") &&
            term &&
            strcmp(term, "dumb") != 0;
}

void prompt_warning(const char *message) {
    if (color_enabled()) {
        fprintf(stderr, "\033[33m%s\033[0m\n", message);
    } else {
        fprintf(stderr, "%s\n", message);
    }
}

static int read_line(
        const char *label,
        char **line
) {
    if (!prompt_available()) {
        return -1;
    }

    fprintf(stderr, "%s", label);
    fflush(stderr);

    *line = NULL;

    size_t capacity = 0;
    ssize_t length = getline(line, &capacity, stdin);

    if (length < 0) {
        free(*line);
        *line = NULL;

        return -1;
    }

    while (length > 0 &&
            ((*line)[length - 1] == '\n' ||
                    (*line)[length - 1] == '\r')) {

        (*line)[--length] = '\0';
    }

    return 0;
}

static void normalize_path(char *path) {
    char *start = path;

    while (isspace((unsigned char)*start)) {
        ++start;
    }

    char *end = start + strlen(start);

    while (end > start &&
            isspace((unsigned char)end[-1])) {
        --end;
    }

    if (end - start >= 2 &&
            ((*start == '"' && end[-1] == '"') ||
                    (*start == '\'' && end[-1] == '\''))) {

        ++start;
        --end;
    }

    size_t length = (size_t)(end - start);

    memmove(path, start, length);
    path[length] = '\0';
}

int prompt_confirm(const char *question) {
    if (!prompt_available()) {
        return -1;
    }

    for (;;) {
        fprintf(stderr, "%s", question);

        char *answer = NULL;

        if (read_line(" [y/N]: ", &answer)) {
            return -1;
        }

        bool yes = !strcasecmp(answer, "y") ||
                !strcasecmp(answer, "yes");

        bool no = !*answer ||
                !strcasecmp(answer, "n") ||
                !strcasecmp(answer, "no");

        free(answer);

        if (yes) {
            return 1;
        }

        if (no) {
            return 0;
        }

        prompt_warning("please enter yes or no");
    }
}

int prompt_path(
        const char *label,
        bool optional,
        char **path
) {
    *path = NULL;

    for (;;) {
        char *line = NULL;

        if (read_line(label, &line)) {
            return -1;
        }

        normalize_path(line);

        if (!*line) {
            free(line);

            if (optional) {
                return 0;
            }

            prompt_warning("a file path is required");
            continue;
        }

        const char *home = getenv("HOME");

        if (home && line[0] == '~' && line[1] == '/') {
            size_t prefix = strlen(home);
            size_t rest = strlen(line + 1);

            if (prefix > SIZE_MAX - rest - 1) {
                free(line);
                return -1;
            }

            char *expanded = malloc(prefix + rest + 1);

            if (!expanded) {
                free(line);
                return -1;
            }

            memcpy(expanded, home, prefix);
            memcpy(expanded + prefix, line + 1, rest + 1);

            free(line);

            line = expanded;
        }

        *path = line;

        return 0;
    }
}