#include "cli.h"
#include "paths.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void cli_print_help(const char *program) {
    printf("usage: %s <input> [options]\n\n", program);

    puts("  -o, --output FILE     output file or format");
    puts("  -m, --model FILE      override model");
    puts("  -l, --language CODE   language (ru, en, auto)");
    puts("  -t, --threads N       CPU threads");
    puts("  --vad-model FILE      override VAD model");
    puts("  --no-vad              disable VAD");
    puts("  --no-gpu              disable GPU inference");
    puts("  --verbose             show detailed backend logs");
    puts("  --config FILE         use a custom configuration");
    puts("  --tui                 interactive mode");
    puts("  --show-config         show effective configuration");
    puts("  --probe-audio FILE    inspect audio");
    puts("  -h, --help            show help");
    puts("  --version             show version");
}

static int set_command(
        struct cli_options *options,
        enum cli_command command
) {
    if (options->command != CLI_TRANSCRIBE) {
        fprintf(stderr, "conflicting commands\n");

        return -1;
    }

    options->command = command;

    return 0;
}

int cli_parse(
        int argc,
        char **argv,
        struct cli_options *options
) {
    *options = (struct cli_options){
            .command = CLI_TRANSCRIBE
    };

    options->config = getenv("TRANSCRIBE_CONFIG");

    if (!options->config || !*options->config) {
        options->config = NULL;
    }

    if (argc == 1) {
        options->command = CLI_HELP;

        return 0;
    }

    bool positional_only = false;

    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];

        if (!positional_only && !strcmp(arg, "--")) {
            positional_only = true;

            continue;
        }

        if (positional_only || arg[0] != '-') {
            if (options->input) {
                fprintf(stderr, "unexpected input: %s\n", arg);

                return -1;
            }

            options->input = arg;

            continue;
        }

        enum cli_command command = CLI_TRANSCRIBE;

        const char **target = NULL;

        bool thread_option = false;

        if (!strcmp(arg, "-h") || !strcmp(arg, "--help")) {
            command = CLI_HELP;

        } else if (!strcmp(arg, "--version")) {
            command = CLI_VERSION;

        } else if (!strcmp(arg, "--show-config")) {
            command = CLI_SHOW_CONFIG;

        } else if (!strcmp(arg, "--probe-audio")) {
            command = CLI_PROBE_AUDIO;

        } else if (!strcmp(arg, "--tui")) {
            command = CLI_TUI;

        } else if (!strcmp(arg, "--verbose")) {
            options->verbose = true;

        } else if (!strcmp(arg, "--no-gpu")) {
            options->no_gpu = true;

        } else if (!strcmp(arg, "--no-vad")) {
            options->no_vad = true;

        } else if (!strcmp(arg, "-o") ||
                !strcmp(arg, "--output")) {

            target = &options->output;

        } else if (!strcmp(arg, "-m") ||
                !strcmp(arg, "--model")) {

            target = &options->model;

        } else if (!strcmp(arg, "--vad-model")) {
            target = &options->vad_model;

        } else if (!strcmp(arg, "-l") ||
                !strcmp(arg, "--language")) {

            target = &options->language;

        } else if (!strcmp(arg, "--config")) {
            target = &options->config;

        } else if (!strcmp(arg, "-t") ||
                !strcmp(arg, "--threads")) {

            thread_option = true;

        } else {
            fprintf(stderr, "unknown option: %s\n", arg);

            return -1;
        }

        if (command != CLI_TRANSCRIBE &&
                set_command(options, command)) {

            return -1;
        }

        if (target || thread_option) {
            if (++i >= argc ||
                    !*argv[i] ||
                    argv[i][0] == '-') {

                fprintf(
                        stderr,
                        "missing or invalid value for %s\n",
                        arg
                );

                return -1;
            }

            if (thread_option) {
                if (settings_parse_threads(
                        argv[i],
                        &options->threads
                )) {

                    fprintf(
                            stderr,
                            "invalid thread count: %s\n",
                            argv[i]
                    );

                    return -1;
                }
            } else {
                *target = argv[i];
            }
        }
    }

    if (options->no_vad && options->vad_model) {
        fprintf(stderr, "--no-vad conflicts with --vad-model\n");

        return -1;
    }

    if ((options->command == CLI_TRANSCRIBE ||
            options->command == CLI_PROBE_AUDIO) &&
            !options->input) {

        fprintf(stderr, "input file is required\n");

        return -1;
    }

    if (options->command == CLI_SHOW_CONFIG &&
            (options->input || options->output)) {

        fprintf(
                stderr,
                "--show-config does not accept input or output files\n"
        );

        return -1;
    }

    if (options->command == CLI_PROBE_AUDIO &&
            options->output) {

        fprintf(
                stderr,
                "--probe-audio does not accept an output file\n"
        );

        return -1;
    }

    if (options->command == CLI_HELP ||
            options->command == CLI_VERSION ||
            options->command == CLI_PROBE_AUDIO) {

        return 0;
    }

    if (!options->config) {
        options->config = paths_default_config();

        if (!options->config) {
            return -1;
        }
    }

    return 0;
}

int cli_load_settings(
        const struct cli_options *options,
        struct settings *settings
) {
    if (settings_load(settings, options->config)) {
        return -1;
    }

    if ((options->model &&
            settings_set_string(
                    &settings->model_path,
                    options->model
            )) ||

            (options->vad_model &&
                    settings_set_string(
                            &settings->vad_model_path,
                            options->vad_model
                    )) ||

            (options->language &&
                    settings_set_string(
                            &settings->language,
                            options->language
                    )) ||

            (options->no_vad &&
                    settings_set_string(
                            &settings->vad_model_path,
                            NULL
                    ))) {

        settings_free(settings);

        return -1;
    }

    if (options->threads) {
        settings->threads = options->threads;
    }

    if (options->no_gpu) {
        settings->gpu = false;
    }

    return 0;
}