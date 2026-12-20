#ifndef TRANSCRIBE_OUTPUT_H
#define TRANSCRIBE_OUTPUT_H

#include "inference.h"

int output_validate(const char *path);

int output_resolve_path(
        const char *input,
        const char *output,
        char **resolved
);

int output_write(
        const struct transcript *transcript,
        const char *path
);

#endif