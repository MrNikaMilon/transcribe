#include "audio.h"

#include <errno.h>
#include <limits.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

_Static_assert(sizeof(float) == 4, "32-bit float required");

static int run_ffmpeg(
        const char *input,
        const char *destination
) {
    char *const command[] = {
            "ffmpeg",
            "-nostdin",
            "-v", "error",
            "-y",
            "-i", (char *)input,
            "-map", "0:a:0",
            "-vn",
            "-ac", "1",
            "-ar", "16000",
            "-c:a", "pcm_f32le",
            "-f", "f32le",
            (char *)destination,
            NULL
    };

    pid_t pid;

    int rc = posix_spawnp(
            &pid,
            "ffmpeg",
            NULL,
            NULL,
            command,
            environ
    );

    if (rc != 0) {
        fprintf(
                stderr,
                "Cannot start ffmpeg: %s\n",
                strerror(rc)
        );

        return -1;
    }

    int status;
    pid_t waited;

    do {
        waited = waitpid(pid, &status, 0);
    } while (waited == -1 && errno == EINTR);

    if (waited == -1) {
        perror("waitpid");
        return -1;
    }

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "FFmpeg failed\n");
        return -1;
    }

    return 0;
}

static int read_pcm(
        const char *path,
        struct audio_samples *result
) {
    FILE *file = fopen(path, "rb");

    if (!file) {
        perror("PCM");
        return -1;
    }

    struct stat status;

    if (fstat(fileno(file), &status)
            || status.st_size <= 0
            || status.st_size % 4 != 0
            || status.st_size / 4 > INT_MAX
            || (uintmax_t)status.st_size > SIZE_MAX) {

        fprintf(stderr, "Invalid or excessively large PCM input\n");

        fclose(file);
        return -1;
    }

    int count = (int)(status.st_size / 4);

    float *samples = malloc(
            (size_t)count * sizeof(*samples)
    );

    if (!samples) {
        perror("PCM allocation");

        fclose(file);
        return -1;
    }

    size_t read = fread(
            samples,
            sizeof(*samples),
            (size_t)count,
            file
    );

    int close_status = fclose(file);

    if (read != (size_t)count || close_status == EOF) {
        fprintf(stderr, "Cannot read complete PCM file\n");

        free(samples);
        return -1;
    }

    const uint16_t endian = 1;

    if (*(const unsigned char *)&endian == 0) {
        for (int i = 0; i < count; ++i) {
            unsigned char *p = (unsigned char *)&samples[i];

            unsigned char a = p[0];
            unsigned char b = p[1];

            p[0] = p[3];
            p[1] = p[2];
            p[2] = b;
            p[3] = a;
        }
    }

    result->data = samples;
    result->count = count;

    return 0;
}

int audio_decode(
        const char *input,
        struct audio_samples *result
) {
    *result = (struct audio_samples){0};

    const char *directory = getenv("TMPDIR");

    if (!directory || !*directory) {
        directory = "/tmp";
    }

    const char suffix[] = "/transcribe-pcm.XXXXXX";

    if (strlen(directory) > SIZE_MAX - sizeof(suffix)) {
        return -1;
    }

    size_t length = strlen(directory) + sizeof(suffix);

    char *path = malloc(length);

    if (!path) {
        return -1;
    }

    snprintf(path, length, "%s%s", directory, suffix);

    int fd = mkstemp(path);

    if (fd < 0) {
        perror("mkstemp");

        free(path);
        return -1;
    }

    if (close(fd) != 0) {
        perror("close");

        unlink(path);
        free(path);

        return -1;
    }

    int rc = run_ffmpeg(input, path);

    if (rc == 0) {
        rc = read_pcm(path, result);
    }

    unlink(path);
    free(path);

    return rc;
}

void audio_free(struct audio_samples *audio) {
    free(audio->data);

    *audio = (struct audio_samples){0};
}