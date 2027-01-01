/* Manual live-mic smoke: open the default capture device, drain without blocking
 * the producer, and write a 16 kHz mono PCM16 WAV. Not linked by `blood test`. */
#include "audio_shim.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
static void sleep_ms(unsigned ms) { Sleep(ms); }
static unsigned long long now_ms(void) { return GetTickCount64(); }
#else
#include <unistd.h>
#include <time.h>
static void sleep_ms(unsigned ms) { usleep(ms * 1000u); }
static unsigned long long now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000ull + (unsigned long long)ts.tv_nsec / 1000000ull;
}
#endif

static int write_wav(const char* path, const int16_t* samples, uint32_t n) {
    FILE* f = fopen(path, "wb");
    uint32_t data_bytes = n * 2u;
    uint32_t riff_size = 36u + data_bytes;
    uint16_t fmt = 1, ch = 1, bits = 16, align = 2;
    uint32_t sr = 16000, byte_rate = 32000, fmt_size = 16;
    if (f == NULL) return 0;
    fwrite("RIFF", 1, 4, f);
    fwrite(&riff_size, 4, 1, f);
    fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f);
    fwrite(&fmt_size, 4, 1, f);
    fwrite(&fmt, 2, 1, f);
    fwrite(&ch, 2, 1, f);
    fwrite(&sr, 4, 1, f);
    fwrite(&byte_rate, 4, 1, f);
    fwrite(&align, 2, 1, f);
    fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f);
    fwrite(&data_bytes, 4, 1, f);
    fwrite(samples, 2, n, f);
    fclose(f);
    return 1;
}

int main(int argc, char** argv) {
    const char* out_path = argc > 1 ? argv[1] : "out/live_capture.wav";
    unsigned duration_ms = argc > 2 ? (unsigned)atoi(argv[2]) : 4000u;
    uint64_t h = bw_audio_open(64000, 256);
    int16_t frame[512];
    uint32_t filled = 0;
    int16_t* all;
    uint32_t cap_samples;
    uint32_t used = 0;
    unsigned long long start_ms;
    uint64_t drained_frames = 0;
    if (h == 0) {
        fprintf(stderr, "LIVE_MIC open_failed code=%d\n", (int)bw_audio_last_error());
        return bw_audio_last_error() == BW_AUDIO_ERR_DENIED ? 2 : 1;
    }
    cap_samples = (duration_ms + 50u) * 16u;
    all = (int16_t*)calloc(cap_samples, sizeof(int16_t));
    if (all == NULL) {
        bw_audio_close(h);
        return 1;
    }
    start_ms = now_ms();
    while (now_ms() - start_ms < duration_ms) {
        uint32_t n = bw_audio_read_i16(h, frame + filled, 512u - filled);
        if (n == 0) {
            sleep_ms(8);
            continue;
        }
        filled += n;
        if (filled < 512) {
            continue;
        }
        if (used + 512 <= cap_samples) {
            memcpy(all + used, frame, 512 * sizeof(int16_t));
            used += 512;
        }
        drained_frames += 1;
        filled = 0;
    }
    /* Drain anything still in the ring. */
    for (;;) {
        uint32_t n = bw_audio_read_i16(h, frame + filled, 512u - filled);
        if (n == 0) break;
        filled += n;
        if (filled < 512) continue;
        if (used + 512 <= cap_samples) {
            memcpy(all + used, frame, 512 * sizeof(int16_t));
            used += 512;
        }
        drained_frames += 1;
        filled = 0;
    }
    printf("LIVE_MIC frames_captured=%llu frames_drained=%llu samples_written=%u overruns=%llu rerouted=%u\n",
           (unsigned long long)bw_audio_frames_captured(h),
           (unsigned long long)drained_frames,
           used,
           (unsigned long long)bw_audio_overruns(h),
           bw_audio_rerouted(h));
    bw_audio_close(h);
    if (!write_wav(out_path, all, used)) {
        fprintf(stderr, "LIVE_MIC wav_write_failed %s\n", out_path);
        free(all);
        return 1;
    }
    free(all);
    return used == 0 ? 4 : 0;
}
