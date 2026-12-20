#ifndef TRANSCRIBE_INFERENCE_H
#define TRANSCRIBE_INFERENCE_H

#include "audio.h"
#include "config.h"

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

struct segment {
    int64_t start_cs;
    int64_t end_cs;

    char *text;
};

struct transcript {
    struct segment *segments;

    size_t count;
};

void inference_configure_logging(bool verbose);

int inference_run(
        const struct settings *settings,
        const struct audio_samples *audio,
        struct transcript *result
);

void transcript_free(struct transcript *transcript);

#endif