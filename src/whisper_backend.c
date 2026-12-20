#include "inference.h"

#include <whisper.h>
#include <ggml-backend.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void progress_callback(
        struct whisper_context *context,
        struct whisper_state *state,
        int percent,
        void *user_data
) {
    (void)context;
    (void)state;

    int *last = user_data;

    if (percent >= *last + 10) {
        *last = percent;

        fprintf(stderr, "Transcribing: %d%%\n", percent);
    }
}

void transcript_free(struct transcript *transcript) {
    for (size_t i = 0; i < transcript->count; ++i) {
        free(transcript->segments[i].text);
    }

    free(transcript->segments);

    *transcript = (struct transcript){0};
}

int inference_run(
        const struct settings *settings,
        const struct audio_samples *audio,
        struct transcript *result
) {
    *result = (struct transcript){0};

    if (!settings->model_path) {
        fprintf(stderr, "Whisper model is not configured\n");
        return -1;
    }

    ggml_backend_load_all();

    struct whisper_context_params context_params =
            whisper_context_default_params();

    context_params.use_gpu = settings->gpu;

    fprintf(stderr, "Loading model: %s\n", settings->model_path);

    struct whisper_context *context =
            whisper_init_from_file_with_params(
                    settings->model_path,
                    context_params
            );

    if (!context) {
        fprintf(stderr, "Cannot load Whisper model\n");
        return -1;
    }

    struct whisper_full_params params =
            whisper_full_default_params(
                    WHISPER_SAMPLING_BEAM_SEARCH
            );

    params.language = settings->language;
    params.n_threads = settings->threads;
    params.translate = false;

    params.no_context = settings->no_context;

    if (settings->no_context) {
        params.n_max_text_ctx = 0;
    }

    params.no_timestamps = false;
    params.print_progress = false;
    params.print_realtime = false;
    params.print_timestamps = false;

    params.vad = settings->vad_model_path != NULL;
    params.vad_model_path = settings->vad_model_path;

    int last_progress = -10;

    params.progress_callback = progress_callback;
    params.progress_callback_user_data = &last_progress;

    int status = -1;

    if (whisper_full(context, params, audio->data, audio->count) != 0) {
        fprintf(stderr, "Whisper inference failed\n");
        goto cleanup;
    }

    int count = whisper_full_n_segments(context);

    if (count < 0) {
        goto cleanup;
    }

    if (count > 0) {
        result->segments = calloc(
                (size_t)count,
                sizeof(*result->segments)
        );

        if (!result->segments) {
            perror("calloc");
            goto cleanup;
        }
    }

    result->count = (size_t)count;

    for (int i = 0; i < count; ++i) {
        struct segment *segment = &result->segments[i];

        segment->start_cs =
                whisper_full_get_segment_t0(context, i);

        segment->end_cs =
                whisper_full_get_segment_t1(context, i);

        const char *text =
                whisper_full_get_segment_text(context, i);

        segment->text = strdup(text ? text : "");

        if (!segment->text) {
            perror("strdup");
            goto cleanup;
        }
    }

    status = 0;

    cleanup:
    whisper_free(context);

    if (status != 0) {
        transcript_free(result);
    }

    return status;
}