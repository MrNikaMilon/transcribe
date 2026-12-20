#include "inference.h"
#include "renderer.h"

#include <whisper.h>
#include <ggml-backend.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool verbose_logging = false;

static void backend_log(
        enum ggml_log_level level,
        const char *text,
        void *user_data
) {
    (void)user_data;

    static bool visible = false;

    flockfile(stderr);

    if (level != GGML_LOG_LEVEL_CONT) {
        visible = verbose_logging ||
                level == GGML_LOG_LEVEL_WARN ||
                level == GGML_LOG_LEVEL_ERROR;
    }

    if (visible && text) {
        renderer_log(text);
    }

    funlockfile(stderr);
}

void inference_configure_logging(bool verbose) {
    verbose_logging = verbose;

    whisper_log_set(backend_log, NULL);
}

static void progress_callback(
        struct whisper_context *context,
        struct whisper_state *state,
        int percent,
        void *user_data
) {
    (void)context;
    (void)state;
    (void)user_data;

    renderer_progress(percent);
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
        fprintf(stderr, "whisper model is not configured\n");

        return -1;
    }

    renderer_spinner_start("loading model");

    ggml_backend_load_all();

    struct whisper_context_params context_params =
            whisper_context_default_params();

    context_params.use_gpu = settings->gpu;

    struct whisper_context *context =
            whisper_init_from_file_with_params(
                    settings->model_path,
                    context_params
            );

    renderer_finish(context != NULL);

    if (!context) {
        fprintf(stderr, "cannot load whisper model\n");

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

    params.progress_callback = progress_callback;
    params.progress_callback_user_data = NULL;

    int status = -1;

    renderer_progress_start("transcribing");

    int inference_status = whisper_full(
            context,
            params,
            audio->data,
            audio->count
    );

    renderer_finish(inference_status == 0);

    if (inference_status != 0) {
        fprintf(
                stderr,
                "whisper inference failed: %d\n",
                inference_status
        );

        goto cleanup;
    }

    int count = whisper_full_n_segments(context);

    if (count < 0) {
        fprintf(stderr, "cannot read whisper segments\n");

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
        struct segment *segment =
                &result->segments[i];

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
    renderer_finish(false);

    whisper_free(context);

    if (status != 0) {
        transcript_free(result);
    }

    return status;
}