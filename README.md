# transcribe

a native cli tool for local audio and video transcription,
written in c17 and powered by whisper.cpp.

- apple metal acceleration
- silero voice activity detection
- interactive terminal mode
- configurable model and inference parameters
- txt, markdown, json and srt export
- fully local transcription

## installation

### macos

```bash
brew install cmake ffmpeg whisper.cpp
```

build from the project root:

```bash
cmake -S . -B build \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix);$(brew --prefix whisper.cpp);$(brew --prefix ggml)"

cmake --build build -j4
```

## models

the recommended model is whisper large v3 (3.1 gb).

```bash
mkdir -p resources/models

curl -fL https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3.bin \
  -o resources/models/ggml-large-v3.bin

curl -fL https://huggingface.co/ggml-org/whisper-vad/resolve/main/ggml-silero-v6.2.0.bin \
  -o resources/models/ggml-silero-v6.2.0.bin
```

model weights are stored locally and excluded from git.

## usage

```bash
# interactive mode
./build/transcribe --tui

# transcribe to stdout
./build/transcribe recording.mp4

# export using the original filename
./build/transcribe recording.mp4 -o md

# export to a specific file
./build/transcribe recording.mp4 -o result.json

# override inference settings
./build/transcribe recording.mp4 -l ru -t 4

# use a specific model
./build/transcribe recording.mp4 -m /path/to/model.bin

# disable gpu acceleration
./build/transcribe recording.mp4 --no-gpu

# show detailed backend logs
./build/transcribe recording.mp4 --verbose

# inspect configuration
./build/transcribe --show-config

# show available options
./build/transcribe --help
```

supported output formats: `txt`, `md`, `json`, `srt`.

both `md` and `.md` are accepted as format shortcuts.

## configuration

default configuration: `resources/transcribe.conf`

```ini
model = models/ggml-large-v3.bin
vad_model = models/ggml-silero-v6.2.0.bin
language = ru
threads = 4
gpu = true
no_context = true
```

## roadmap

- [ ] automatic model discovery and downloading
- [ ] native ffmpeg integration
- [ ] streaming audio processing
- [ ] background transcription
- [ ] checkpoint recovery
- [ ] job management
- [ ] automated releases
- [ ] linux support

automatic model discovery will recommend whisper large v3
when a lower-priority model is detected, allowing the user
to download the recommended model or continue with existing weights.

## status

early development, tested on apple silicon m1.