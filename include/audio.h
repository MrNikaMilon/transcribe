#ifndef TRANSCRIBE_AUDIO_H
#define TRANSCRIBE_AUDIO_H

#define AUDIO_SAMPLE_RATE 16000

struct audio_samples {
    float *data;
    int count;
};

int audio_decode(
        const char *input,
        struct audio_samples *result
);

void audio_free(struct audio_samples *audio);

#endif