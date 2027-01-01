#ifndef BLOODYWAKE_AUDIO_SHIM_H
#define BLOODYWAKE_AUDIO_SHIM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 0 on success; negative miniaudio/ma_result or shim error. */
enum {
    BW_AUDIO_OK = 0,
    BW_AUDIO_ERR_ARGS = -1,
    BW_AUDIO_ERR_NOMEM = -2,
    BW_AUDIO_ERR_OPEN = -3,
    BW_AUDIO_ERR_DENIED = -6
};

uint64_t bw_audio_open(uint32_t ring_frames, uint32_t period_frames);
uint64_t bw_audio_open_fake(uint32_t ring_frames);
int32_t bw_audio_last_error(void);
uint32_t bw_audio_read_i16(uint64_t handle, int16_t* dst, size_t dst_len);
uint32_t bw_audio_available(uint64_t handle);
uint64_t bw_audio_overruns(uint64_t handle);
uint32_t bw_audio_rerouted(uint64_t handle);
uint64_t bw_audio_frames_captured(uint64_t handle);
uint32_t bw_audio_fake_push_i16(uint64_t handle, const int16_t* src, size_t src_len);
void bw_audio_fake_reroute(uint64_t handle);
void bw_audio_close(uint64_t handle);

#ifdef __cplusplus
}
#endif

#endif
