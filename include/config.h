#ifndef TRANSCRIBE_CONFIG_H
#define TRANSCRIBE_CONFIG_H

#include <stdbool.h>

struct settings {
    char *model_path;
    char *vad_model_path;
    char *language;

    int threads;
    bool gpu;
    bool no_context;
};

int settings_load(struct settings *settings, const char *path);

void settings_free(struct settings *settings);

int settings_set_string(char **destination, const char *value);

int settings_parse_threads(const char *text, int *threads);

#endif