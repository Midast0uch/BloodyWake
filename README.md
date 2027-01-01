# BloodyWake

Local wake-phrase detector written in Blood **0.0.28**. It runs Silero VAD, a short-utterance endpointer, Telegram TinyASR, and a phrase matcher. The CLI prints one JSON line per wake or transcript event.

## Model

Weights are not committed. Download the TinyASR pack into `models/`:

```bash
mkdir -p models
curl -L -o models/en-ru-uk.tzf.gz \
  https://huggingface.co/TelegramMessenger/TinyASR/resolve/main/models/en-ru-uk.tzf.gz
```

## macOS

Requires Blood 0.0.28 on `PATH` from this workspace (`workspace.blood` pins that toolchain).

```bash
blood build cli.main --release --opt z -o out/bloodywake
strip out/bloodywake
./out/bloodywake mic --seconds 60 --phrase "Hey Iris" --model models/en-ru-uk.tzf.gz
```

Other phrases work the same way, for example `--phrase "Hey Ace"` or `--phrase "Hey Jarvis"`. A short wake chime plays on wake. When dictation stops, a different two-note beep plays. `--no-sound` mutes both.

After a wake, BloodyWake keeps listening with the same TinyASR model and collects speech across short pauses. It prints one `dictation` JSON event only after a longer silence, default 1800 ms. Set that pause with `dictate_pause_ms 1500` in `bloodywake.conf` or `--config`, or with `--dictate-pause-ms`. The CLI flag overrides the file. The wake phrase is left out of that transcript. `--no-dictate` turns this off. The two-note end beep plays only when dictation actually stops.

```bash
./out/bloodywake wav fixtures/dictate_hey_jarvis_lights.wav --phrase "Hey Jarvis" --no-sound
./out/bloodywake wav fixtures/dictate_short_pause.wav --phrase "Hey Jarvis" --no-sound
./out/bloodywake mic --seconds 60 --phrase "Hey Jarvis" --dictate-pause-ms 1800
./out/bloodywake mic --seconds 60 --phrase "Hey Jarvis" --no-dictate
```

`--opt z` plus `strip` is the small release build. Wake fixtures still fire. Decode is a few milliseconds slower than `--release` without `--opt z`.

Offline check:

```bash
./out/bloodywake wav fixtures/wake_positive.wav --phrase "Hey Jarvis" --no-sound
./out/bloodywake bench-wav --phrase "Hey Jarvis"
```

## Windows

Windows needs a Blood **0.0.28** Windows build, Clang, and MSVC build tools. Capture uses WASAPI (`ole32`). The C ABI target is a `cdylib` (`.dll` + `.lib` + `.h`); see `app/c_abi/WINDOWS.md`. Windows has not been tested in this repository yet.

## Checks

```bash
blood check --all-errors
blood lint
blood test --release
```
