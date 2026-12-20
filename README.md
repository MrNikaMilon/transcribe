# transcribe

a native cli tool for local audio and video transcription,
written in c17 and powered by whisper.cpp.

supports apple metal acceleration, silero vad, and export
to txt, markdown, json, and srt.

all transcription runs locally. no audio data is sent to external services.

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

download the model weights:

```bash
mkdir -p resources/models

curl -fL https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3.bin \
  -o resources/models/ggml-large-v3.bin

curl -fL https://huggingface.co/ggml-org/whisper-vad/resolve/main/ggml-silero-v6.2.0.bin \
  -o resources/models/ggml-silero-v6.2.0.bin
```

model weights are stored locally and excluded from git.

### automatic model discovery (planned)

the application searches for compatible local models before transcription.
if a model with a lower quality priority is found, the application recommends
downloading whisper large v3:

```text
found model: whisper-large-v3-q5_0

warning: for higher transcription accuracy, we recommend
whisper large v3 (3.1 gb).

download recommended model? [y/N]:
```

if accepted, the recommended model is downloaded and verified.
otherwise, transcription proceeds using the existing model.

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

use a custom configuration:

```bash
TRANSCRIBE_CONFIG=/path/to/transcribe.conf \
  ./build/transcribe recording.mp4
```

## usage

```bash
# show help
./build/transcribe --help

# transcribe to stdout
./build/transcribe recording.mp4

# export transcription
./build/transcribe recording.mp4 -o result.md
./build/transcribe recording.mp4 -o result.txt
./build/transcribe recording.mp4 -o result.json
./build/transcribe recording.mp4 -o result.srt

# inspect configuration
./build/transcribe --show-config

# inspect audio
./build/transcribe --probe-audio recording.mp4
```

## status

early development, tested on apple silicon m1.

planned features:

- [ ] automatic model discovery and downloading
- [ ] native ffmpeg integration
- [ ] streaming audio processing
- [ ] background transcription
- [ ] checkpoint recovery
- [ ] job management
- [ ] linux support