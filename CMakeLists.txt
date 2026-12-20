cmake_minimum_required(VERSION 3.20)

project(transcribe
        VERSION 0.2.0
        LANGUAGES C CXX
)

find_package(whisper CONFIG REQUIRED)

add_executable(transcribe
        src/main.c
        src/cli.c
        src/tui.c
        src/config.c
        src/paths.c
        src/audio.c
        src/whisper_backend.c
        src/output.c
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
        _XOPEN_SOURCE=700
        TRANSCRIBE_VERSION="${PROJECT_VERSION}"
)

if (TARGET whisper)
    target_link_libraries(transcribe PRIVATE whisper)
elseif (TARGET whisper::whisper)
    target_link_libraries(transcribe PRIVATE whisper::whisper)
else ()
    message(FATAL_ERROR "no supported libwhisper target found")
endif ()

if (CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(transcribe PRIVATE
            -Wall
            -Wextra
            -Wpedantic
    )
endif ()

install(
        TARGETS transcribe
        RUNTIME DESTINATION bin
)

install(
        FILES resources/transcribe.conf
        DESTINATION share/transcribe/defaults
)

include(CTest)

if (BUILD_TESTING)
    add_test(
            NAME cli_help
            COMMAND transcribe --help
    )

    add_test(
            NAME cli_version
            COMMAND transcribe --version
    )

    add_test(
            NAME cli_unknown_option
            COMMAND transcribe --unknown
    )

    set_tests_properties(
            cli_unknown_option
            PROPERTIES WILL_FAIL TRUE
    )
endif ()