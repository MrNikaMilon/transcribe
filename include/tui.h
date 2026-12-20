#ifndef TRANSCRIBE_TUI_H
#define TRANSCRIBE_TUI_H

#include <stdbool.h>

bool tui_available(void);

void tui_warning(const char *message);

int tui_confirm(const char *question);

int tui_prompt_path(
        const char *prompt,
        bool optional,
        char **path
);

void tui_progress(int percent);

void tui_progress_finish(void);

#endif