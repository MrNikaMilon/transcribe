#ifndef TRANSCRIBE_PROMPT_H
#define TRANSCRIBE_PROMPT_H

#include <stdbool.h>

bool prompt_available(void);

void prompt_warning(const char *message);

int prompt_confirm(const char *question);

int prompt_path(
        const char *label,
        bool optional,
        char **path
);

#endif