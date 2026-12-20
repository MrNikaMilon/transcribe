#include "config.h"
#include "audio.h"
#include "inference.h"
#include "output.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *config_path(void) {
    const char *path = getenv("TRANSCRIBE_CONFIG");

    return path && *path
            ? path
            : TRANSCRIBE_DEFAULT_CONFIG;
}

static void print_help(const char *program) {
    printf("Usage: %s [options] <input>\n\n", program);

    puts("  --help              Show help");
    puts("  --version           Show version");
    puts("  --show-config       Show current configuration");
    puts("  --probe-audio FILE  Inspect audio");
    puts("  -o, --output FILE   Save transcription");
    puts("  FILE                Transcribe audio or video");
}

static int print_config(void) {
    const char *path = config_path();

    struct settings settings = {0};

    if (settings_load(&settings, path)) {
        return EXIT_FAILURE;
    }

    printf("Config:     %s\n", path);
    printf("Model:      %s\n", settings.model_path
            ? settings.model_path : "not configured");
    printf("VAD model:  %s\n", settings.vad_model_path
            ? settings.vad_model_path : "disabled");
    printf("Language:   %s\n", settings.language);
    printf("Threads:    %d\n", settings.threads);
    printf("GPU:        %s\n", settings.gpu ? "enabled" : "disabled");
    printf("No context: %s\n", settings.no_context ? "true" : "false");

    settings_free(&settings);

    return EXIT_SUCCESS;
}

static int probe_audio(const char *input) {
    struct audio_samples audio = {0};

    if (audio_decode(input, &audio)) {
        return EXIT_FAILURE;
    }

    printf("Samples:     %d\n", audio.count);
    printf("Sample rate: %d Hz\n", AUDIO_SAMPLE_RATE);
    printf("Channels:    1\n");

    printf(
            "Duration:    %.2f sec\n",
            (double)audio.count / AUDIO_SAMPLE_RATE
    );

    printf(
            "PCM size:    %.2f MiB\n",
            (double)audio.count * sizeof(float) / 1048576.0
    );

    audio_free(&audio);

    return EXIT_SUCCESS;
}

static int transcribe(
        const char *input,
        const char *output
) {
    struct settings settings = {0};
    struct audio_samples audio = {0};
    struct transcript transcript = {0};

    int status = EXIT_FAILURE;

    if (output_validate(output)) {
        goto cleanup;
    }

    if (settings_load(&settings, config_path())) {
        goto cleanup;
    }

    fprintf(stderr, "Decoding audio: %s\n", input);

    if (audio_decode(input, &audio)) {
        goto cleanup;
    }

    fprintf(
            stderr,
            "Audio duration: %.2f sec\n",
            (double)audio.count / AUDIO_SAMPLE_RATE
    );

    if (inference_run(&settings, &audio, &transcript)) {
        goto cleanup;
    }

    if (output_write(&transcript, output)) {
        goto cleanup;
    }

    if (output) {
        fprintf(stderr, "Saved: %s\n", output);
    }

    fprintf(
            stderr,
            "Completed: %zu segments\n",
            transcript.count
    );

    status = EXIT_SUCCESS;

    cleanup:
    transcript_free(&transcript);
    audio_free(&audio);
    settings_free(&settings);

    return status;
}

int main(int argc, char **argv) {
    if (argc == 1) {
        print_help(argv[0]);
        return EXIT_SUCCESS;
    }

    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        print_help(argv[0]);
        return EXIT_SUCCESS;
    }

    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
        printf("transcribe %s\n", TRANSCRIBE_VERSION);
        return EXIT_SUCCESS;
    }

    if (argc == 2 && strcmp(argv[1], "--show-config") == 0) {
        return print_config();
    }

    if (argc == 3 && strcmp(argv[1], "--probe-audio") == 0) {
        return probe_audio(argv[2]);
    }

    if (argc == 2 && argv[1][0] != '-') {
        return transcribe(argv[1], NULL);
    }

    if (argc == 4 && argv[1][0] != '-' &&
            (strcmp(argv[2], "-o") == 0 ||
                    strcmp(argv[2], "--output") == 0)) {

        return transcribe(argv[1], argv[3]);
    }

    fprintf(stderr, "Unsupported arguments. Run %s --help.\n", argv[0]);

    return EXIT_FAILURE;
}