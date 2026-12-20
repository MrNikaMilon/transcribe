#ifndef TRANSCRIBE_CLI_H
#define TRANSCRIBE_CLI_H

#include "config.h"

enum cli_command {
    CLI_TRANSCRIBE,
    CLI_HELP,
    CLI_VERSION,
    CLI_SHOW_CONFIG,
    CLI_PROBE_AUDIO,
    CLI_TUI
};

struct cli_options {
    enum cli_command command;

    const char *input;
    const char *output;
    const char *config;

    const char *model;
    const char *vad_model;
    const char *language;

    int threads;

    bool no_gpu;
    bool no_vad;
    bool verbose;
};

int cli_parse(
        int argc,
        char **argv,
        struct cli_options *options
);

int cli_load_settings(
        const struct cli_options *options,
        struct settings *settings
);

void cli_print_help(const char *program);

#endif