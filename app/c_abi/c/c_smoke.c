/* Tiny C caller for the BloodyWake cdylib. Offline WAV only. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "bloodywake.h"

static uint8_t* read_file(const char* path, size_t* n) {
    FILE* f = fopen(path, "rb");
    uint8_t* buf;
    long sz;
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    sz = ftell(f);
    if (sz < 0) { fclose(f); return NULL; }
    rewind(f);
    buf = (uint8_t*)malloc((size_t)sz);
    if (!buf) { fclose(f); return NULL; }
    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) { free(buf); fclose(f); return NULL; }
    fclose(f);
    *n = (size_t)sz;
    return buf;
}

int main(int argc, char** argv) {
    const char* model = argc > 1 ? argv[1] : "models/en-ru-uk.tzf.gz";
    const char* wav_path = argc > 2 ? argv[2] : "fixtures/wake_positive.wav";
    uint8_t err[256];
    uint8_t out[4096];
    size_t wav_n = 0;
    uint8_t* wav;
    uint64_t handle;
    uint64_t n;
    blood_thread_enter();
    handle = bw_create((const uint8_t*)model, strlen(model), err, sizeof err);
    if (handle == 0) {
        fprintf(stderr, "bw_create failed: %s\n", (char*)err);
        blood_thread_leave();
        return 1;
    }
    wav = read_file(wav_path, &wav_n);
    if (!wav) {
        fprintf(stderr, "wav read failed: %s\n", wav_path);
        bw_destroy(handle);
        blood_thread_leave();
        return 1;
    }
    n = bw_feed_wav(handle, wav, wav_n, out, sizeof out - 1, err, sizeof err);
    free(wav);
    if (n == 0) {
        fprintf(stderr, "bw_feed_wav failed: %s\n", (char*)err);
        bw_destroy(handle);
        blood_thread_leave();
        return 1;
    }
    out[n] = 0;
    printf("%s\n", (char*)out);
    bw_destroy(handle);
    blood_thread_leave();
    return 0;
}
