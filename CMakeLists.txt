cmake_minimum_required(VERSION 3.28)

project(transcribe
        VERSION 0.2.0
        LANGUAGES C CXX
)

include(FetchContent)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

set(WHISPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(WHISPER_USE_SYSTEM_GGML OFF CACHE BOOL "" FORCE)

set(GGML_BACKEND_DL OFF CACHE BOOL "" FORCE)
set(GGML_NATIVE OFF CACHE BOOL "" FORCE)
set(GGML_OPENMP OFF CACHE BOOL "" FORCE)

if (APPLE)
    set(GGML_METAL ON CACHE BOOL "" FORCE)
    set(GGML_METAL_EMBED_LIBRARY ON CACHE BOOL "" FORCE)
    set(GGML_BLAS ON CACHE BOOL "" FORCE)
    set(GGML_BLAS_VENDOR Apple CACHE STRING "" FORCE)
endif ()

FetchContent_Declare(
        whisper_cpp
        GIT_REPOSITORY https://github.com/ggml-org/whisper.cpp.git
        GIT_TAG v1.9.2
        GIT_SHALLOW TRUE
        EXCLUDE_FROM_ALL
)

FetchContent_MakeAvailable(whisper_cpp)

find_package(Threads REQUIRED)

add_executable(transcribe
        src/main.c
        src/cli.c
        src/prompt.c
        src/renderer.c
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

target_link_libraries(transcribe PRIVATE
        whisper
        ggml
        Threads::Threads
)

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

install(
        FILES "${whisper_cpp_SOURCE_DIR}/LICENSE"
        DESTINATION share/transcribe/licenses
        RENAME whisper.cpp.LICENSE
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