#include "config.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int settings_set_string(char **destination, const char *value) {
    char *copy = value ? strdup(value) : NULL;

    if (value && !copy) {
        perror("strdup");
        return -1;
    }

    free(*destination);
    *destination = copy;

    return 0;
}

void settings_free(struct settings *settings) {
    free(settings->model_path);
    free(settings->vad_model_path);
    free(settings->language);

    *settings = (struct settings){0};
}

int settings_parse_threads(const char *text, int *threads) {
    char *end = NULL;

    errno = 0;

    long value = strtol(text, &end, 10);

    if (errno || end == text || *end != '\0'
            || value < 1 || value > 256) {
        return -1;
    }

    *threads = (int)value;

    return 0;
}

static char *trim(char *text) {
    while (isspace((unsigned char)*text)) {
        ++text;
    }

    char *end = text + strlen(text);

    while (end > text && isspace((unsigned char)end[-1])) {
        --end;
    }

    *end = '\0';

    return text;
}

static int parse_bool(const char *text, bool *result) {
    if (strcmp(text, "true") == 0) {
        *result = true;
    } else if (strcmp(text, "false") == 0) {
        *result = false;
    } else {
        return -1;
    }

    return 0;
}

static int set_path(
        char **destination,
        const char *value,
        const char *config
) {
    if (!*value) {
        return settings_set_string(destination, NULL);
    }

    if (*value == '/') {
        return settings_set_string(destination, value);
    }

    const char *slash = strrchr(config, '/');

    if (!slash) {
        return settings_set_string(destination, value);
    }

    size_t prefix = (size_t)(slash - config) + 1;
    size_t length = strlen(value);

    if (length > (size_t)-1 - prefix - 1) {
        return -1;
    }

    char *joined = malloc(prefix + length + 1);

    if (!joined) {
        return -1;
    }

    memcpy(joined, config, prefix);
    memcpy(joined + prefix, value, length + 1);

    free(*destination);
    *destination = joined;

    return 0;
}

int settings_load(struct settings *settings, const char *path) {
    *settings = (struct settings){
            .threads = 4,
            .gpu = true,
            .no_context = true
    };

    if (settings_set_string(&settings->language, "auto")) {
        return -1;
    }

    FILE *file = fopen(path, "r");

    if (!file) {
        fprintf(stderr, "Cannot open config: %s\n", path);
        perror("config");

        settings_free(settings);
        return -1;
    }

    char *line = NULL;
    size_t capacity = 0;
    unsigned number = 0;
    int rc = 0;

    while (getline(&line, &capacity, file) >= 0) {
        ++number;

        char *key = trim(line);

        if (!*key || *key == '#') {
            continue;
        }

        char *separator = strchr(key, '=');

        if (!separator) {
            rc = -1;
            break;
        }

        *separator = '\0';

        char *value = trim(separator + 1);
        key = trim(key);

        if (strcmp(key, "model") == 0) {
            rc = set_path(&settings->model_path, value, path);
        } else if (strcmp(key, "vad_model") == 0) {
            rc = set_path(&settings->vad_model_path, value, path);
        } else if (strcmp(key, "language") == 0) {
            rc = *value
                    ? settings_set_string(&settings->language, value)
                    : -1;
        } else if (strcmp(key, "threads") == 0) {
            rc = settings_parse_threads(value, &settings->threads);
        } else if (strcmp(key, "gpu") == 0) {
            rc = parse_bool(value, &settings->gpu);
        } else if (strcmp(key, "no_context") == 0) {
            rc = parse_bool(value, &settings->no_context);
        } else {
            rc = -1;
        }

        if (rc) {
            break;
        }
    }

    if (ferror(file)) {
        rc = -1;
    }

    free(line);

    if (fclose(file) != 0) {
        rc = -1;
    }

    if (rc) {
        fprintf(
                stderr,
                "Invalid configuration: %s, line %u\n",
                path,
                number
        );

        settings_free(settings);
    }

    return rc;
}