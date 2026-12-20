#include "cli.h"
#include "prompt.h"
#include "renderer.h"
#include "audio.h"
#include "inference.h"
#include "output.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool readable_file(const char *path) {
    struct stat status;

    return path &&
            stat(path, &status) == 0 &&
            S_ISREG(status.st_mode) &&
            access(path, R_OK) == 0;
}

static const char *file_name(const char *path) {
    const char *separator = strrchr(path, '/');

    return separator ? separator + 1 : path;
}

static void print_config(
        const char *path,
        const struct settings *settings
) {
    printf("config:     %s\n", path);

    printf("model:      %s\n", settings->model_path
            ? settings->model_path : "not configured");

    printf("vad model:  %s\n", settings->vad_model_path
            ? settings->vad_model_path : "disabled");

    printf("language:   %s\n", settings->language);
    printf("threads:    %d\n", settings->threads);

    printf("gpu:        %s\n",
            settings->gpu ? "enabled" : "disabled");

    printf("no context: %s\n",
            settings->no_context ? "true" : "false");
}

static void print_task_info(
        const struct cli_options *options,
        const struct settings *settings,
        const struct audio_samples *audio
) {
    int duration = audio->count / AUDIO_SAMPLE_RATE;

    fprintf(stderr, "\n");

    fprintf(
            stderr,
            "input:     %s\n",
            file_name(options->input)
    );

    fprintf(
            stderr,
            "duration:  %02d:%02d:%02d\n",
            duration / 3600,
            (duration / 60) % 60,
            duration % 60
    );

    fprintf(
            stderr,
            "model:     %s\n",
            file_name(settings->model_path)
    );

    fprintf(
            stderr,
            "language:  %s\n",
            settings->language
    );

    fprintf(
            stderr,
            "device:    %s\n",
            settings->gpu ? "gpu (requested)" : "cpu"
    );

    fprintf(
            stderr,
            "threads:   %d\n",
            settings->threads
    );

    fprintf(stderr, "\n");
}

static int prompt_missing_input(
        struct cli_options *options,
        char **input,
        char **output
) {
    if (options->input) {
        return 0;
    }

    if (!prompt_available()) {
        fprintf(
                stderr,
                "input file is required when running without a terminal\n"
        );

        return -1;
    }

    fprintf(stderr, "\ntranscribe %s\n\n", TRANSCRIBE_VERSION);

    if (prompt_path(
            "input file: ",
            false,
            input
    )) {
        return -1;
    }

    options->input = *input;

    if (!options->output) {
        if (prompt_path(
                "output file or format (empty = stdout): ",
                true,
                output
        )) {
            return -1;
        }

        options->output = *output;
    }

    return 0;
}

static int probe_audio(const char *input) {
    struct audio_samples audio = {0};

    if (!readable_file(input) ||
            audio_decode(input, &audio)) {

        fprintf(
                stderr,
                "cannot inspect audio: %s\n",
                input
        );

        audio_free(&audio);

        return EXIT_FAILURE;
    }

    printf("samples:     %d\n", audio.count);
    printf("sample rate: %d Hz\n", AUDIO_SAMPLE_RATE);
    printf("channels:    1\n");

    printf(
            "duration:    %.2f sec\n",
            (double)audio.count / AUDIO_SAMPLE_RATE
    );

    printf(
            "pcm size:    %.2f MiB\n",
            (double)audio.count * sizeof(float) / 1048576.0
    );

    audio_free(&audio);

    return EXIT_SUCCESS;
}

static int transcribe(
        const struct cli_options *options,
        const struct settings *settings
) {
    struct audio_samples audio = {0};
    struct transcript transcript = {0};

    int status = EXIT_FAILURE;

    if (!readable_file(options->input)) {
        fprintf(
                stderr,
                "input file is missing or unreadable: %s\n",
                options->input
        );

        goto cleanup;
    }

    if (output_validate(options->output)) {
        goto cleanup;
    }

    if (!readable_file(settings->model_path)) {
        fprintf(
                stderr,
                "model is missing or unreadable: %s\n",
                settings->model_path
                        ? settings->model_path
                        : "(unset)"
        );

        goto cleanup;
    }

    if (settings->vad_model_path &&
            !readable_file(settings->vad_model_path)) {

        fprintf(
                stderr,
                "vad model is missing or unreadable: %s\n",
                settings->vad_model_path
        );

        goto cleanup;
    }

    fprintf(stderr, "decoding audio...\n");

    if (audio_decode(options->input, &audio)) {
        goto cleanup;
    }

    print_task_info(options, settings, &audio);

    if (inference_run(settings, &audio, &transcript)) {
        goto cleanup;
    }

    if (output_write(&transcript, options->output)) {
        goto cleanup;
    }

    renderer_summary(
            transcript.count,
            options->output
    );

    status = EXIT_SUCCESS;

    cleanup:
    renderer_finish(false);

    transcript_free(&transcript);
    audio_free(&audio);

    return status;
}

int main(int argc, char **argv) {
    struct cli_options options;

    if (cli_parse(argc, argv, &options)) {
        return EXIT_FAILURE;
    }

    switch (options.command) {
        case CLI_HELP:
            cli_print_help(argv[0]);
            return EXIT_SUCCESS;

        case CLI_VERSION:
            printf("transcribe %s\n", TRANSCRIBE_VERSION);
            return EXIT_SUCCESS;

        case CLI_PROBE_AUDIO:
            return probe_audio(options.input);

        default:
            break;
    }

    struct settings settings = {0};

    char *resolved_output = NULL;
    char *interactive_input = NULL;
    char *interactive_output = NULL;

    int status = EXIT_FAILURE;

    if (options.command == CLI_TRANSCRIBE &&
            prompt_missing_input(
                    &options,
                    &interactive_input,
                    &interactive_output
            )) {

        goto cleanup;
    }

    if (cli_load_settings(&options, &settings)) {
        goto cleanup;
    }

    if (options.command == CLI_SHOW_CONFIG) {
        print_config(options.config, &settings);

        status = EXIT_SUCCESS;

        goto cleanup;
    }

    if (output_resolve_path(
            options.input,
            options.output,
            &resolved_output
    )) {
        fprintf(stderr, "cannot resolve output path\n");

        goto cleanup;
    }

    options.output = resolved_output;

    renderer_configure(options.verbose);

    inference_configure_logging(options.verbose);

    status = transcribe(&options, &settings);

    cleanup:
    free(resolved_output);
    free(interactive_input);
    free(interactive_output);

    settings_free(&settings);

    return status;
}