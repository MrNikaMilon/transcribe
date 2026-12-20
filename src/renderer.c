#include "renderer.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

enum render_mode {
    RENDER_NONE,
    RENDER_SPINNER,
    RENDER_PROGRESS
};

struct render_state {
    enum render_mode mode;

    pthread_t thread;

    const char *label;

    double started;
    double task_started;

    int percent;
    int last_reported;

    size_t frame;

    bool terminal;
    bool verbose;
    bool running;
    bool worker_started;
    bool line_drawn;
    bool log_pending;
};

static struct render_state state;

static double monotonic_time(void) {
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now)) {
        return 0.0;
    }

    return (double)now.tv_sec +
            (double)now.tv_nsec / 1000000000.0;
}

static double elapsed_time(double started) {
    double elapsed = monotonic_time() - started;

    return elapsed > 0.0 ? elapsed : 0.0;
}

static void format_duration(
        double seconds,
        char result[32]
) {
    unsigned long long value =
            (unsigned long long)(seconds > 0 ? seconds : 0);

    unsigned long long hours = value / 3600;
    unsigned long long minutes = (value / 60) % 60;
    unsigned long long remaining = value % 60;

    if (hours) {
        snprintf(
                result,
                32,
                "%02llu:%02llu:%02llu",
                hours,
                minutes,
                remaining
        );
    } else {
        snprintf(
                result,
                32,
                "%02llu:%02llu",
                minutes,
                remaining
        );
    }
}

static int terminal_width(void) {
    struct winsize size = {0};

    if (ioctl(STDERR_FILENO, TIOCGWINSZ, &size) == 0 &&
            size.ws_col > 0) {

        return size.ws_col;
    }

    return 80;
}

static void clear_line(void) {
    if (state.line_drawn) {
        fputs("\r\033[2K", stderr);
        state.line_drawn = false;
    }
}

static void draw_spinner(void) {
    static const char *frames[] = {
            "⠋", "⠙", "⠹", "⠸", "⠼",
            "⠴", "⠦", "⠧", "⠇", "⠏"
    };

    size_t count = sizeof(frames) / sizeof(frames[0]);

    char elapsed[32];

    format_duration(
            elapsed_time(state.started),
            elapsed
    );

    fprintf(
            stderr,
            "\r\033[2K%s %s... %s",
            frames[state.frame++ % count],
            state.label,
            elapsed
    );

    state.line_drawn = true;
}

static void draw_progress(void) {
    double elapsed = elapsed_time(state.started);

    char elapsed_text[32];
    char eta_text[32] = "--:--";

    format_duration(elapsed, elapsed_text);

    if (state.percent >= 5 && state.percent < 100) {
        double remaining =
                elapsed * (100 - state.percent) / state.percent;

        format_duration(remaining, eta_text);
    } else if (state.percent == 100) {
        strcpy(eta_text, "00:00");
    }

    int columns = terminal_width();
    int width = columns - 57;

    if (width > 28) {
        width = 28;
    }

    if (width < 8) {
        fprintf(
                stderr,
                "\r\033[2K%s %3d%%  %s",
                state.label,
                state.percent,
                elapsed_text
        );

        state.line_drawn = true;

        return;
    }

    int filled = state.percent * width / 100;

    fprintf(stderr, "\r\033[2K%s ", state.label);

    for (int i = 0; i < width; ++i) {
        fputs(i < filled ? "━" : "─", stderr);
    }

    fprintf(
            stderr,
            " %3d%%  %s  eta ~%s",
            state.percent,
            elapsed_text,
            eta_text
    );

    state.line_drawn = true;
}

static void *render_loop(void *unused) {
    (void)unused;

    const struct timespec interval = {
            .tv_sec = 0,
            .tv_nsec = 100000000
    };

    for (;;) {
        flockfile(stderr);

        if (!state.running) {
            funlockfile(stderr);
            break;
        }

        if (!state.log_pending) {
            if (state.mode == RENDER_SPINNER) {
                draw_spinner();
            } else if (state.mode == RENDER_PROGRESS) {
                draw_progress();
            }

            fflush(stderr);
        }

        funlockfile(stderr);

        nanosleep(&interval, NULL);
    }

    return NULL;
}

void renderer_configure(bool verbose) {
    const char *term = getenv("TERM");

    flockfile(stderr);

    state.verbose = verbose;

    state.terminal =
            isatty(STDERR_FILENO) &&
                    term &&
                    strcmp(term, "dumb") != 0;

    state.task_started = monotonic_time();

    funlockfile(stderr);
}

static void renderer_start(
        enum render_mode mode,
        const char *label
) {
    renderer_finish(false);

    flockfile(stderr);

    if (state.log_pending) {
        fputc('\n', stderr);
        state.log_pending = false;
    }

    state.mode = mode;
    state.label = label;

    state.started = monotonic_time();

    state.percent = 0;
    state.last_reported = 0;

    state.frame = 0;
    state.running = true;

    state.worker_started =
            state.terminal &&
                    !state.verbose &&
                    pthread_create(
                            &state.thread,
                            NULL,
                            render_loop,
                            NULL
                    ) == 0;

    if (!state.worker_started) {
        fprintf(stderr, "%s...\n", label);
    }

    fflush(stderr);

    funlockfile(stderr);
}

void renderer_spinner_start(const char *label) {
    renderer_start(RENDER_SPINNER, label);
}

void renderer_progress_start(const char *label) {
    renderer_start(RENDER_PROGRESS, label);
}

void renderer_progress(int percent) {
    if (percent < 0) {
        percent = 0;
    }

    if (percent > 100) {
        percent = 100;
    }

    flockfile(stderr);

    if (state.mode != RENDER_PROGRESS ||
            !state.running ||
            percent < state.percent) {

        funlockfile(stderr);
        return;
    }

    state.percent = percent;

    if (!state.worker_started &&
            !state.verbose &&
            percent < 100 &&
            percent >= state.last_reported + 25) {

        if (state.log_pending) {
            fputc('\n', stderr);
            state.log_pending = false;
        }

        fprintf(
                stderr,
                "%s: %d%%\n",
                state.label,
                percent
        );

        state.last_reported = percent;

        fflush(stderr);
    }

    funlockfile(stderr);
}

void renderer_finish(bool success) {
    flockfile(stderr);

    if (state.mode == RENDER_NONE) {
        funlockfile(stderr);
        return;
    }

    state.running = false;

    bool join_worker = state.worker_started;

    funlockfile(stderr);

    if (join_worker) {
        pthread_join(state.thread, NULL);
    }

    flockfile(stderr);

    if (state.log_pending) {
        fputc('\n', stderr);
        state.log_pending = false;
    }

    char elapsed[32];

    format_duration(
            elapsed_time(state.started),
            elapsed
    );

    if (join_worker) {
        clear_line();

        if (state.mode == RENDER_PROGRESS && success) {
            state.percent = 100;

            draw_progress();

            fputc('\n', stderr);
            state.line_drawn = false;

        } else {
            fprintf(
                    stderr,
                    "%s %s · %s\n",
                    success ? "✓" : "✗",
                    state.label,
                    elapsed
            );
        }

    } else if (state.mode == RENDER_PROGRESS && success) {
        fprintf(
                stderr,
                "%s: 100%% (%s)\n",
                state.label,
                elapsed
        );

    } else if (!success) {
        fprintf(stderr, "%s failed\n", state.label);
    }

    state.mode = RENDER_NONE;
    state.worker_started = false;
    state.line_drawn = false;

    fflush(stderr);

    funlockfile(stderr);
}

void renderer_log(const char *text) {
    if (!text || !*text) {
        return;
    }

    flockfile(stderr);

    clear_line();

    fputs(text, stderr);

    size_t length = strlen(text);

    state.log_pending = text[length - 1] != '\n';

    fflush(stderr);

    funlockfile(stderr);
}

void renderer_summary(
        size_t segments,
        const char *output
) {
    char elapsed[32];

    format_duration(
            elapsed_time(state.task_started),
            elapsed
    );

    flockfile(stderr);

    if (state.log_pending) {
        fputc('\n', stderr);
        state.log_pending = false;
    }

    fprintf(
            stderr,
            "\n%scompleted in %s\n",
            state.terminal && !state.verbose ? "✓ " : "",
            elapsed
    );

    fprintf(stderr, "  %zu segments\n", segments);

    if (output) {
        fprintf(stderr, "  saved to %s\n", output);
    }

    fflush(stderr);

    funlockfile(stderr);
}