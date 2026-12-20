# transcribe

a native cli for local audio and video transcription, written in c17 and powered by whisper.cpp.

- apple metal acceleration
- silero voice activity detection
- interactive terminal mode
- txt, markdown, json and srt export
- fully local transcription

## installation

### homebrew

```sh
brew install mrnikamilon/tap/transcribe
```

### build from source

```sh
brew install cmake ffmpeg

git clone https://github.com/MrNikaMilon/transcribe.git
cd transcribe

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 3
```

## models

the recommended model is whisper large v3 (3.1 gb).

```sh
model_dir="$HOME/.local/share/transcribe/models"

mkdir -p "$model_dir"

curl -fL https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3.bin \
  -o "$model_dir/ggml-large-v3.bin"

curl -fL https://huggingface.co/ggml-org/whisper-vad/resolve/main/ggml-silero-v6.2.0.bin \
  -o "$model_dir/ggml-silero-v6.2.0.bin"
```

when running from the project directory, use `resources/models/` instead.

model weights are stored locally and are not included in release packages.

## usage

```sh
transcribe --tui

transcribe recording.mp4

transcribe recording.mp4 -o md

transcribe recording.mp4 -o result.json

transcribe recording.mp4 -l ru -t 4

transcribe --show-config
```

supported formats: `txt`, `md`, `json`, `srt`.

## configuration

run `transcribe --show-config` to locate the active configuration and model directory.

## links

- [website](https://mrnikamilon.github.io/transcribe/)
- [releases](https://github.com/MrNikaMilon/transcribe/releases)
- [homebrew tap](https://github.com/MrNikaMilon/homebrew-tap)