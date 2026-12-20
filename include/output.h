#ifndef TRANSCRIBE_OUTPUT_H
#define TRANSCRIBE_OUTPUT_H

#include "inference.h"

int output_validate(const char *path);

int output_write(
        const struct transcript *transcript,
        const char *path
);

#endif