cmake_minimum_required(VERSION 3.20)

project(transcribe
        VERSION 0.2.0
        LANGUAGES C CXX
)

find_package(whisper CONFIG REQUIRED)

add_executable(transcribe
        src/main.c
        src/config.c
        src/audio.c
        src/whisper_backend.c
        src/output.c
        src/cli.c
        src/tui.c
)

set_target_properties(transcribe PROPERTIES
        C_STANDARD 17
        C_STANDARD_REQUIRED ON
        C_EXTENSIONS OFF
        LINKER_LANGUAGE CXX
)

target_include_directories(transcribe PRIVATE include)

target_compile_definitions(transcribe PRIVATE
        _POSIX_C_SOURCE=200809L
        TRANSCRIBE_VERSION="${PROJECT_VERSION}"
        TRANSCRIBE_DEFAULT_CONFIG="${CMAKE_CURRENT_SOURCE_DIR}/resources/transcribe.conf"
)

target_link_libraries(transcribe PRIVATE whisper)

if (CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(transcribe PRIVATE
            -Wall
            -Wextra
            -Wpedantic
    )
endif()