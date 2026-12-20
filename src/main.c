#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_help(const char *program) {
    printf("Usage: %s [--help | --version]\n", program);
    puts("Local audio and video transcription (C17).");
    puts("Transcription is not implemented yet.");
}

int main(int argc, char **argv) {
    if (argc == 1) {
        print_help(argv[0]);
        return EXIT_SUCCESS;
    }

    if (argc == 2 && strcmp(argv[1], "--help") == 0) {
        print_help(argv[0]);
        return EXIT_SUCCESS;
    }

    if (argc == 2 && strcmp(argv[1], "--version") == 0) {
        printf("transcribe %s\n", TRANSCRIBE_VERSION);
        return EXIT_SUCCESS;
    }

    fprintf(stderr, "Unsupported arguments. Run %s --help.\n", argv[0]);
    return EXIT_FAILURE;
}
