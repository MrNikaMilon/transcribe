# transcribe

Минимальный CLI на C17. Этап 1: инициализация проекта, сборка, обработка служебных аргументов.

## Сборка

Требования: CMake 3.20+, компилятор C17. На macOS можно установить CMake через Homebrew: `brew install cmake`.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
./build/transcribe --version
./build/transcribe --help
```

Первая версия не включает inference, FFmpeg или веса моделей. Бинарник находится в `build/` и не подменяет ранее установленный Python CLI.

Следующий этап: подключить публичный C API whisper.cpp через CMake.
