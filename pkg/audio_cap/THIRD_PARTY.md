# Third-party notices

## miniaudio

`pkg/audio_cap/c/miniaudio.h` is vendored from miniaudio **v0.11.26** (2026-10-31).

- Source: https://github.com/mackron/miniaudio/blob/0.11.26/miniaudio.h
- SHA-256: `6b376c7fbb1352ba1e0e432ab66069b335ea9405e45cb6c30b97ef0f3c9c3e0e`
- License: public domain (Unlicense) OR MIT-0. See `pkg/audio_cap/LICENSE`.
- Author: David Reid (`mackron`)

BloodyWake uses the low-level `ma_device` capture API and `ma_pcm_rb` lock-free
SPSC ring. Playback, decoding, encoding, and the high-level engine are compiled
out (`MA_NO_PLAYBACK`, `MA_NO_DECODING`, `MA_NO_ENCODING`, `MA_NO_GENERATION`,
`MA_NO_RESOURCE_MANAGER`, `MA_NO_NODE_GRAPH`, `MA_NO_ENGINE`).
