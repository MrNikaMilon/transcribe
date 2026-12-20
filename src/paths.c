#include "paths.h"

#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

static int join_path(
        char result[PATH_MAX],
        const char *base,
        const char *suffix
) {
    int length = snprintf(
            result,
            PATH_MAX,
            "%s/%s",
            base,
            suffix
    );

    if (length < 0 || length >= PATH_MAX) {
        fprintf(stderr, "path is too long\n");

        return -1;
    }

    return 0;
}

static int executable_directory(char result[PATH_MAX]) {
    char executable[PATH_MAX];

#ifdef __APPLE__

    uint32_t size = sizeof(executable);

    if (_NSGetExecutablePath(executable, &size) != 0) {
        fprintf(stderr, "executable path is too long\n");

        return -1;
    }

#elif defined(__linux__)

    ssize_t length = readlink(
            "/proc/self/exe",
            executable,
            sizeof(executable) - 1
    );

    if (length < 0 ||
        length >= (ssize_t)sizeof(executable) - 1) {

        fprintf(stderr, "cannot resolve executable path\n");

        return -1;
    }

    executable[length] = '\0';

#else

    fprintf(
            stderr,
            "automatic config discovery is unsupported on this platform\n"
    );

    return -1;

#endif

    if (!realpath(executable, result)) {
        perror("realpath");

        return -1;
    }

    char *separator = strrchr(result, '/');

    if (!separator) {
        return -1;
    }

    if (separator == result) {
        separator[1] = '\0';
    } else {
        *separator = '\0';
    }

    return 0;
}

static int readable_file(const char *path) {
    struct stat status;

    return stat(path, &status) == 0 &&
            S_ISREG(status.st_mode) &&
            access(path, R_OK) == 0;
}

static int create_directory(const char *path) {
    if (mkdir(path, 0700) == 0) {
        return 0;
    }

    if (errno == EEXIST) {
        struct stat status;

        if (stat(path, &status) == 0 &&
                S_ISDIR(status.st_mode)) {

            return 0;
        }
    }

    fprintf(stderr, "cannot create directory: %s\n", path);

    return -1;
}

static int create_directories(const char *path) {
    char buffer[PATH_MAX];

    if (strlen(path) >= sizeof(buffer)) {
        return -1;
    }

    strcpy(buffer, path);

    for (char *p = buffer + 1; *p; ++p) {
        if (*p != '/') {
            continue;
        }

        *p = '\0';

        if (create_directory(buffer)) {
            return -1;
        }

        *p = '/';
    }

    return create_directory(buffer);
}

static int user_directory(char result[PATH_MAX]) {
    const char *custom = getenv("TRANSCRIBE_HOME");

    if (custom && *custom) {
        if (*custom != '/') {
            fprintf(
                    stderr,
                    "TRANSCRIBE_HOME must be an absolute path\n"
            );

            return -1;
        }

        int length = snprintf(
                result,
                PATH_MAX,
                "%s",
                custom
        );

        return length >= 0 && length < PATH_MAX
                ? 0
                : -1;
    }

    const char *xdg = getenv("XDG_DATA_HOME");

    if (xdg && *xdg == '/') {
        return join_path(
                result,
                xdg,
                "transcribe"
        );
    }

    const char *home = getenv("HOME");

    if (!home || home[0] != '/') {
        fprintf(stderr, "HOME is not configured\n");

        return -1;
    }

    return join_path(
            result,
            home,
            ".local/share/transcribe"
    );
}

static int copy_config_exclusive(
        const char *source,
        const char *destination
) {
    FILE *input = fopen(source, "rb");

    if (!input) {
        perror("default config");

        return -1;
    }

    char temporary[PATH_MAX];

    int length = snprintf(
            temporary,
            sizeof(temporary),
            "%s.part.XXXXXX",
            destination
    );

    if (length < 0 ||
            length >= (int)sizeof(temporary)) {

        fclose(input);

        return -1;
    }

    int fd = mkstemp(temporary);

    if (fd < 0) {
        perror("mkstemp");

        fclose(input);

        return -1;
    }

    FILE *output = fdopen(fd, "wb");

    if (!output) {
        perror("fdopen");

        close(fd);
        unlink(temporary);
        fclose(input);

        return -1;
    }

    char buffer[4096];

    size_t size;
    int status = 0;

    while ((size = fread(
            buffer,
            1,
            sizeof(buffer),
            input
    )) > 0) {

        if (fwrite(buffer, 1, size, output) != size) {
            status = -1;

            break;
        }
    }

    if (ferror(input)) {
        status = -1;
    }

    if (fclose(input) == EOF) {
        status = -1;
    }

    if (fflush(output) == EOF) {
        status = -1;
    }

    if (status == 0 && fsync(fd) != 0) {
        status = -1;
    }

    if (fclose(output) == EOF) {
        status = -1;
    }

    if (status == 0 &&
            link(temporary, destination) != 0) {

        if (errno != EEXIST ||
                !readable_file(destination)) {

            perror("publish config");

            status = -1;
        }
    }

    unlink(temporary);

    if (status != 0) {
        fprintf(
                stderr,
                "cannot initialize config: %s\n",
                destination
        );
    }

    return status;
}

const char *paths_default_config(void) {
    static char config_path[PATH_MAX];

    char executable_dir[PATH_MAX];
    char development[PATH_MAX];
    char installed[PATH_MAX];

    if (executable_directory(executable_dir) ||

            join_path(
                    development,
                    executable_dir,
                    "../resources/transcribe.conf"
            ) ||

            join_path(
                    installed,
                    executable_dir,
                    "../share/transcribe/defaults/transcribe.conf"
            )) {

        return NULL;
    }

    int development_build = readable_file(development);

    const char *custom_home = getenv("TRANSCRIBE_HOME");

    if (development_build &&
            (!custom_home || !*custom_home)) {

        if (!realpath(development, config_path)) {
            perror("development config");

            return NULL;
        }

        return config_path;
    }

    char home[PATH_MAX];
    char models[PATH_MAX];

    if (user_directory(home) ||
            join_path(config_path, home, "transcribe.conf") ||
            join_path(models, home, "models")) {

        return NULL;
    }

    if (readable_file(config_path)) {
        return config_path;
    }

    struct stat status;

    if (lstat(config_path, &status) == 0 ||
            errno != ENOENT) {

        fprintf(
                stderr,
                "config exists but is unreadable: %s\n",
                config_path
        );

        return NULL;
    }

    const char *source = development_build
            ? development
            : installed;

    if (!readable_file(source)) {
        fprintf(
                stderr,
                "default config not found: %s\n",
                source
        );

        return NULL;
    }

    if (create_directories(home) ||
            create_directory(models) ||
            copy_config_exclusive(source, config_path)) {

        return NULL;
    }

    return config_path;
}