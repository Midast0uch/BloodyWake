/* Thin miniaudio capture shim. The OS callback only copies PCM into a lock-free
 * SPSC ring and bumps atomics. No Blood calls, no heap, no locks, no blocking. */
#include "audio_shim.h"

#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#define MA_NO_PLAYBACK
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

enum { BW_DEFAULT_RING = 64000, BW_DEFAULT_PERIOD = 256 }; /* 4 s @ 16 kHz */

typedef struct bw_cap {
    ma_pcm_rb rb;
    ma_device device;
    atomic_ullong overruns;
    atomic_ullong frames_captured;
    atomic_uint rerouted;
    int fake;
    int started;
} bw_cap;

static atomic_int g_last_error;

static bw_cap* cap_of(uint64_t handle) {
    return (bw_cap*)(uintptr_t)handle;
}

static void ring_write(bw_cap* c, const int16_t* src, ma_uint32 frames) {
    ma_uint32 left = frames;
    const int16_t* p = src;
    while (left > 0) {
        ma_uint32 n = left;
        void* dst = NULL;
        if (ma_pcm_rb_acquire_write(&c->rb, &n, &dst) != MA_SUCCESS || n == 0) {
            atomic_fetch_add_explicit(&c->overruns, (unsigned long long)left, memory_order_relaxed);
            return;
        }
        memcpy(dst, p, (size_t)n * sizeof(int16_t));
        ma_pcm_rb_commit_write(&c->rb, n);
        p += n;
        left -= n;
    }
}

static void data_callback(ma_device* dev, void* output, const void* input, ma_uint32 frame_count) {
    bw_cap* c = (bw_cap*)dev->pUserData;
    (void)output;
    if (c == NULL || input == NULL || frame_count == 0) {
        return;
    }
    ring_write(c, (const int16_t*)input, frame_count);
    atomic_fetch_add_explicit(&c->frames_captured, (unsigned long long)frame_count, memory_order_relaxed);
}

static void notify_callback(const ma_device_notification* n) {
    bw_cap* c;
    if (n == NULL || n->pDevice == NULL) {
        return;
    }
    c = (bw_cap*)n->pDevice->pUserData;
    if (c == NULL) {
        return;
    }
    if (n->type == ma_device_notification_type_rerouted ||
        n->type == ma_device_notification_type_stopped ||
        n->type == ma_device_notification_type_interruption_began) {
        atomic_store_explicit(&c->rerouted, 1u, memory_order_relaxed);
    }
}

static uint64_t cap_alloc(uint32_t ring_frames, int fake) {
    bw_cap* c;
    ma_uint32 frames = ring_frames == 0 ? (ma_uint32)BW_DEFAULT_RING : ring_frames;
    c = (bw_cap*)calloc(1, sizeof(bw_cap));
    if (c == NULL) {
        atomic_store(&g_last_error, BW_AUDIO_ERR_NOMEM);
        return 0;
    }
    if (ma_pcm_rb_init(ma_format_s16, 1, frames, NULL, NULL, &c->rb) != MA_SUCCESS) {
        free(c);
        atomic_store(&g_last_error, BW_AUDIO_ERR_NOMEM);
        return 0;
    }
    atomic_init(&c->overruns, 0);
    atomic_init(&c->frames_captured, 0);
    atomic_init(&c->rerouted, 0);
    c->fake = fake;
    atomic_store(&g_last_error, BW_AUDIO_OK);
    return (uint64_t)(uintptr_t)c;
}

uint64_t bw_audio_open_fake(uint32_t ring_frames) {
    return cap_alloc(ring_frames, 1);
}

uint64_t bw_audio_open(uint32_t ring_frames, uint32_t period_frames) {
    uint64_t handle = cap_alloc(ring_frames, 0);
    bw_cap* c = cap_of(handle);
    ma_device_config cfg;
    ma_result r;
    if (c == NULL) {
        return 0;
    }
    cfg = ma_device_config_init(ma_device_type_capture);
    cfg.capture.format = ma_format_s16;
    cfg.capture.channels = 1;
    cfg.sampleRate = 16000;
    cfg.periodSizeInFrames = period_frames == 0 ? (ma_uint32)BW_DEFAULT_PERIOD : period_frames;
    cfg.dataCallback = data_callback;
    cfg.notificationCallback = notify_callback;
    cfg.pUserData = c;
    /* Backend fields exist on every platform; unused ones are ignored. */
    cfg.coreaudio.allowNominalSampleRateChange = MA_TRUE;
    cfg.wasapi.noAutoConvertSRC = MA_FALSE;
    cfg.wasapi.noAutoStreamRouting = MA_FALSE;
    r = ma_device_init(NULL, &cfg, &c->device);
    if (r != MA_SUCCESS) {
        ma_pcm_rb_uninit(&c->rb);
        free(c);
        atomic_store(&g_last_error, r == MA_ACCESS_DENIED ? BW_AUDIO_ERR_DENIED : (int)r);
        return 0;
    }
    r = ma_device_start(&c->device);
    if (r != MA_SUCCESS) {
        ma_device_uninit(&c->device);
        ma_pcm_rb_uninit(&c->rb);
        free(c);
        atomic_store(&g_last_error, r == MA_ACCESS_DENIED ? BW_AUDIO_ERR_DENIED : (int)r);
        return 0;
    }
    c->started = 1;
    return handle;
}

int32_t bw_audio_last_error(void) {
    return (int32_t)atomic_load(&g_last_error);
}

uint32_t bw_audio_read_i16(uint64_t handle, int16_t* dst, size_t dst_len) {
    bw_cap* c = cap_of(handle);
    ma_uint32 want;
    ma_uint32 got = 0;
    if (c == NULL || dst == NULL || dst_len == 0) {
        return 0;
    }
    want = dst_len > 0xffffffffu ? 0xffffffffu : (ma_uint32)dst_len;
    while (got < want) {
        ma_uint32 n = want - got;
        void* src = NULL;
        if (ma_pcm_rb_acquire_read(&c->rb, &n, &src) != MA_SUCCESS || n == 0) {
            break;
        }
        memcpy(dst + got, src, (size_t)n * sizeof(int16_t));
        ma_pcm_rb_commit_read(&c->rb, n);
        got += n;
    }
    return got;
}

uint32_t bw_audio_available(uint64_t handle) {
    bw_cap* c = cap_of(handle);
    return c == NULL ? 0 : ma_pcm_rb_available_read(&c->rb);
}

uint64_t bw_audio_overruns(uint64_t handle) {
    bw_cap* c = cap_of(handle);
    return c == NULL ? 0 : atomic_load_explicit(&c->overruns, memory_order_relaxed);
}

uint32_t bw_audio_rerouted(uint64_t handle) {
    bw_cap* c = cap_of(handle);
    return c == NULL ? 0 : atomic_load_explicit(&c->rerouted, memory_order_relaxed);
}

uint64_t bw_audio_frames_captured(uint64_t handle) {
    bw_cap* c = cap_of(handle);
    return c == NULL ? 0 : atomic_load_explicit(&c->frames_captured, memory_order_relaxed);
}

uint32_t bw_audio_fake_push_i16(uint64_t handle, const int16_t* src, size_t src_len) {
    bw_cap* c = cap_of(handle);
    ma_uint32 frames;
    if (c == NULL || !c->fake || src == NULL || src_len == 0) {
        return 0;
    }
    frames = src_len > 0xffffffffu ? 0xffffffffu : (ma_uint32)src_len;
    ring_write(c, src, frames);
    atomic_fetch_add_explicit(&c->frames_captured, (unsigned long long)frames, memory_order_relaxed);
    return frames;
}

void bw_audio_fake_reroute(uint64_t handle) {
    bw_cap* c = cap_of(handle);
    if (c != NULL) {
        atomic_store_explicit(&c->rerouted, 1u, memory_order_relaxed);
    }
}

void bw_audio_close(uint64_t handle) {
    bw_cap* c = cap_of(handle);
    if (c == NULL) {
        return;
    }
    if (!c->fake && c->started) {
        ma_device_stop(&c->device);
        ma_device_uninit(&c->device);
    }
    ma_pcm_rb_uninit(&c->rb);
    free(c);
}
