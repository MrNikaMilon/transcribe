#include "output.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

enum output_format {
    INVALID,
    CONSOLE,
    TXT,
    MD,
    SRT,
    JSON
};

static enum output_format resolve_format(const char *path) {
    if (!path) {
        return CONSOLE;
    }

    const char *extension = strrchr(path, '.');

    if (!extension) {
        return INVALID;
    }

    if (strcasecmp(extension, ".txt") == 0) {
        return TXT;
    }

    if (strcasecmp(extension, ".md") == 0) {
        return MD;
    }

    if (strcasecmp(extension, ".srt") == 0) {
        return SRT;
    }

    if (strcasecmp(extension, ".json") == 0) {
        return JSON;
    }

    return INVALID;
}

int output_resolve_path(
        const char *input,
        const char *output,
        char **resolved
) {
    *resolved = NULL;

    if (!output) {
        return 0;
    }

    static const char *formats[] = {
            "md",
            "txt",
            "json",
            "srt"
    };

    const char *candidate =
            output[0] == '.' ? output + 1 : output;

    const char *extension = NULL;

    for (size_t i = 0;
         i < sizeof(formats) / sizeof(formats[0]);
         ++i) {

        if (strcasecmp(candidate, formats[i]) == 0) {
            extension = formats[i];
            break;
        }
    }

    if (!extension) {
        *resolved = strdup(output);

        return *resolved ? 0 : -1;
    }

    if (!input || !*input) {
        return -1;
    }

    const char *name = strrchr(input, '/');

    name = name ? name + 1 : input;

    const char *dot = strrchr(name, '.');

    size_t stem = dot && dot != name
            ? (size_t)(dot - input)
            : strlen(input);

    size_t ext_length = strlen(extension);

    if (stem > SIZE_MAX - ext_length - 2) {
        return -1;
    }

    *resolved = malloc(stem + ext_length + 2);

    if (!*resolved) {
        return -1;
    }

    memcpy(*resolved, input, stem);

    (*resolved)[stem] = '.';

    memcpy(
            *resolved + stem + 1,
            extension,
            ext_length + 1
    );

    return 0;
}

int output_validate(const char *path) {
    if (resolve_format(path) == INVALID) {
        fprintf(stderr, "unsupported output format\n");
        return -1;
    }

    if (!path) {
        return 0;
    }

    struct stat status;

    if (lstat(path, &status) == 0) {
        fprintf(stderr, "output already exists: %s\n", path);
        return -1;
    }

    if (errno != ENOENT) {
        perror("output");
        return -1;
    }

    const char *separator = strrchr(path, '/');

    char *parent = separator
            ? strndup(
                    path,
                    separator == path
                            ? 1
                            : (size_t)(separator - path)
            )
            : strdup(".");

    if (!parent) {
        return -1;
    }

    int valid = stat(parent, &status) == 0 &&
            S_ISDIR(status.st_mode) &&
            access(parent, W_OK | X_OK) == 0;

    if (!valid) {
        fprintf(
                stderr,
                "output directory is inaccessible: %s\n",
                parent
        );
    }

    free(parent);

    return valid ? 0 : -1;
}

static void format_timecode(int64_t cs, char result[48]) {
    uint64_t value = cs < 0 ? 0 : (uint64_t)cs;

    snprintf(
            result,
            48,
            "%02" PRIu64 ":%02" PRIu64 ":%02" PRIu64 ",%03" PRIu64,
            value / 360000,
            (value / 6000) % 60,
            (value / 100) % 60,
            (value % 100) * 10
    );
}

static void write_trimmed(FILE *file, const char *text) {
    while (isspace((unsigned char)*text)) {
        ++text;
    }

    size_t length = strlen(text);

    while (length && isspace((unsigned char)text[length - 1])) {
        --length;
    }

    fwrite(text, 1, length, file);
}

static void write_json_string(FILE *file, const char *text) {
    fputc('"', file);

    for (const unsigned char *p = (const unsigned char *)text;
         *p;
         ++p) {

        if (*p == '"' || *p == '\\') {
            fputc('\\', file);
            fputc(*p, file);
        } else if (*p < 0x20) {
            fprintf(file, "\\u%04x", (unsigned)*p);
        } else {
            fputc(*p, file);
        }
    }

    fputc('"', file);
}

static int write_content(
        FILE *file,
        const struct transcript *transcript,
        enum output_format format
) {
    if (format == INVALID) {
        return -1;
    }

    if (format == JSON) {
        fputs("{\"transcription\":[\n", file);
    }

    for (size_t i = 0; i < transcript->count; ++i) {
        const struct segment *segment =
                &transcript->segments[i];

        char start[48];
        char end[48];

        format_timecode(segment->start_cs, start);

        format_timecode(
                segment->end_cs < segment->start_cs
                        ? segment->start_cs
                        : segment->end_cs,
                end
        );

        switch (format) {
            case CONSOLE:
                fprintf(
                        file,
                        "[%8.2f - %8.2f] ",
                        segment->start_cs / 100.0,
                        segment->end_cs / 100.0
                );

                write_trimmed(file, segment->text);
                fputc('\n', file);

                break;

            case TXT:
                write_trimmed(file, segment->text);
                fputc('\n', file);

                break;

            case MD:
                fprintf(file, "**%s** ", start);
                write_trimmed(file, segment->text);
                fputs("\n\n", file);

                break;

            case SRT:
                fprintf(
                        file,
                        "%zu\n%s --> %s\n",
                        i + 1,
                        start,
                        end
                );

                write_trimmed(file, segment->text);
                fputs("\n\n", file);

                break;

            case JSON:
                if (i > 0) {
                    fputs(",\n", file);
                }

                fprintf(
                        file,
                        "  {\"timestamps\":{\"from\":\"%s\","
                        "\"to\":\"%s\"},\"text\":",
                        start,
                        end
                );

                write_json_string(file, segment->text);
                fputc('}', file);

                break;

            default:
                return -1;
        }
    }

    if (format == JSON) {
        fputs("\n]}\n", file);
    }

    return ferror(file) ? -1 : 0;
}

int output_write(
        const struct transcript *transcript,
        const char *path
) {
    enum output_format format = resolve_format(path);

    if (format == INVALID) {
        return -1;
    }

    if (!path) {
        int status = write_content(
                stdout,
                transcript,
                format
        );

        return fflush(stdout) == EOF ? -1 : status;
    }

    const char suffix[] = ".part.XXXXXX";

    if (strlen(path) > SIZE_MAX - sizeof(suffix)) {
        return -1;
    }

    size_t length = strlen(path) + sizeof(suffix);

    char *temporary = malloc(length);

    if (!temporary) {
        return -1;
    }

    snprintf(
            temporary,
            length,
            "%s%s",
            path,
            suffix
    );

    int fd = mkstemp(temporary);

    if (fd < 0) {
        perror("mkstemp");
        free(temporary);

        return -1;
    }

    FILE *file = fdopen(fd, "w");

    if (!file) {
        perror("fdopen");

        close(fd);
        unlink(temporary);
        free(temporary);

        return -1;
    }

    int status = write_content(
            file,
            transcript,
            format
    );

    if (fflush(file) == EOF) {
        status = -1;
    }

    if (status == 0 && fsync(fd) != 0) {
        status = -1;
    }

    if (fclose(file) == EOF) {
        status = -1;
    }

    if (status == 0 && link(temporary, path) != 0) {
        perror("publish output");

        status = -1;
    }

    if (status == 0) {
        if (unlink(temporary) != 0) {
            fprintf(
                    stderr,
                    "output saved; temporary file remains: %s\n",
                    temporary
            );
        }
    } else {
        fprintf(
                stderr,
                "output failed. temporary file preserved: %s\n",
                temporary
        );
    }

    free(temporary);

    return status;
}