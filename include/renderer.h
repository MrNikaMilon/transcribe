#ifndef TRANSCRIBE_RENDERER_H
#define TRANSCRIBE_RENDERER_H

#include <stdbool.h>
#include <stddef.h>

void renderer_configure(bool verbose);

void renderer_spinner_start(const char *label);

void renderer_progress_start(const char *label);

void renderer_progress(int percent);

void renderer_finish(bool success);

void renderer_log(const char *text);

void renderer_summary(
        size_t segments,
        const char *output
);

#endif