# BloodyWake benchmarks

All trials used the committed `en-ru-uk.tzf.gz` TinyASR pack, Blood 0.0.28, and the Mac CLI. The dictation pause stayed 1800 ms. No live mic listen.

Wake and dictation fixtures:

- `fixtures/wake_positive.wav` with `Hey Jarvis` must wake
- `fixtures/wake_hey_iris.wav` with `Hey Iris` must wake
- `fixtures/wake_hey_ace.wav` with `Hey Ace` must wake
- `fixtures/wake_negative.wav` with `Hey Jarvis` must stay silent
- `fixtures/dictate_hey_jarvis_lights.wav` must wake and emit dictation
- `fixtures/dictate_short_pause.wav` must wake and emit dictation

`bench-wav` reports wake decode ms (`pos_decode_ms`), dictation decode ms (`dictate_decode_ms`), and model load ms. Idle CPU is offline: process a 20 s 16 kHz silence WAV with `--no-sound --no-dictate` and record `/usr/bin/time` user+sys seconds. That is silence-path CPU, not a live microphone.

A change was kept only when those fixtures still passed and size or speed improved.

## Earlier baselines

| Trial | What changed | Binary bytes | Wake decode ms | Dictation decode ms | Load ms | Idle CPU | Fixtures | Kept |
|---|---|---|---|---|---|---|---|---|
| First dictation release | TinyASR dictation, beam 1, default `--release` | 2,098,567 | ~17 | not recorded | not recorded | not measured | pass | superseded |
| Size build | `--release --opt z` + `strip` | 1,765,224 | 21 | 33–46 | ~114 | not measured | pass | superseded |
| Same-load `--opt z` rebuild | `--release --opt z` + `strip`, pad 8000 | 1,765,208 | 21–23 | 33–37 | 115–151 | not measured | pass | superseded |
| Mac finish | `--opt z --lto full` + `strip`, trailing pad 5120 | 1,698,104 | 15–17 | 31–32 | 112–134 | not measured | pass | yes, until this round |

## Current baseline for this round

`--release --opt z --lto full` + `strip`, greedy beam 1, `en-ru-uk` pack, pad 5120.

Five `bench-wav` runs: wake 15–16 ms, dictation 32–34 ms, load 114–117 ms. Binary 1,698,104 bytes. Fixtures passed. Idle: 0.13–0.14 s user + 0.01 s sys to process 20 s of silence.

| Trial | What changed | Binary bytes | Wake decode ms | Dictation decode ms | Load ms | Idle CPU | Fixtures | Kept |
|---|---|---|---|---|---|---|---|---|
| Current baseline | No change from Mac finish | 1,698,104 | 15–16 | 32–34 | 114–117 | 0.14–0.15 s / 20 s silence | pass | starting point |

## Trials

Each trial started from the current baseline and was measured on its own.

| Trial | What changed | Binary bytes | Wake decode ms | Dictation decode ms | Load ms | Idle CPU | Fixtures | Kept |
|---|---|---|---|---|---|---|---|---|
| Profile-guided optimization | `--pgo generate`, train on bench and fixtures, merge with `xcrun llvm-profdata`, `--pgo use` | 1,698,056 | 16–17 | 31 | 107–143 | 0.13 s / 20 s silence | pass | yes |
| Beam 4 versus greedy | CLI load beam 4 instead of greedy beam 1 | 1,698,104 | 19–21 | 41–43 | 113–129 | not measured | pass | no: slower, same size |
| Fewer audio copies | WAV PCM slice instead of a copied `Vec`, bulk `copy_from` into ASR pad and endpointer buffers, reused i16-to-f32 frame | 1,698,120 | 16–17 | 32–34 | 114–125 | not measured | pass | no: 16 bytes larger, no speed win |
| Idle CPU measurement | Measure silence-path CPU only; no behavior change | 1,698,104 | 15–16 | 32–34 | 114–117 | 0.14–0.15 s / 20 s silence | pass | no code change: idle already ~0.7% of one core at realtime |

Greedy decode is already the CLI and C ABI default (`beam` 1). Beam 4 matched upstream TinyASR and still passed fixtures, but wake and dictation decode were slower.

PGO left 326 live functions unprofiled. It was still kept because the stripped binary was 48 bytes smaller, dictation decode and load were faster, idle silence CPU was slightly lower, and the fixtures passed.

## Final kept build

PGO on top of the Mac finish flags. Sources otherwise unchanged. Dictation pause still 1800 ms. Model still `en-ru-uk`.

Five `bench-wav` runs after the documented PGO rebuild:

| | Final |
|---|---|
| Binary bytes | 1,698,056 |
| Wake decode ms | 15–17, typical 16 |
| Dictation decode ms | 31–32 |
| Load ms | 105–117, typical 106–107 |
| Idle CPU | 0.13 s / 20 s silence |
| Fixtures | pass |

Build:

```bash
blood build cli.main --release --opt z --lto full --pgo generate=out/pgo-prof -o out/pgo-gen
./out/pgo-gen bench-wav --phrase "Hey Jarvis" --bin out/pgo-gen
./out/pgo-gen wav fixtures/wake_positive.wav --phrase "Hey Jarvis" --no-sound
./out/pgo-gen wav fixtures/wake_hey_iris.wav --phrase "Hey Iris" --no-sound
./out/pgo-gen wav fixtures/wake_hey_ace.wav --phrase "Hey Ace" --no-sound
./out/pgo-gen wav fixtures/wake_negative.wav --phrase "Hey Jarvis" --no-sound
./out/pgo-gen wav fixtures/dictate_hey_jarvis_lights.wav --phrase "Hey Jarvis" --no-sound
./out/pgo-gen wav fixtures/dictate_short_pause.wav --phrase "Hey Jarvis" --no-sound
xcrun llvm-profdata merge -o out/pgo.profdata out/pgo-prof/*.profraw
blood build cli.main --release --opt z --lto full --pgo use=out/pgo.profdata -o out/bloodywake
strip out/bloodywake
```
