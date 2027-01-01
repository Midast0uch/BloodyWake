# BloodyWake

BloodyWake is a local wake-phrase detector and dictation tool written in Blood. It listens to 16 kHz mono audio, spots a chosen wake phrase, then keeps listening and prints the speech that follows. Everything after the microphone or WAV file stays on the machine: Silero voice activity detection, a short-utterance endpointer, Telegram TinyASR, and a phrase matcher. The CLI prints one JSON line per event.

There is no Python runtime and no cloud speech service. Model weights are downloaded once into `models/` and are not committed.

## Layout

| Path | Contents |
|---|---|
| `pkg/` | Blood packages: Silero VAD, endpointer, matcher, ASR service, TinyASR, audio capture, detector |
| `app/cli/` | Command-line program |
| `app/c_abi/` | C ABI (`bw_create`, `bw_feed_wav`, `bw_destroy`) |
| `config/` | Default phrase file `bloodywake.conf` |
| `fixtures/` | Offline WAV clips and the two short beep files |
| `models/` | Downloaded TinyASR pack (gitignored except `.gitkeep`) |
| `docs/` | Benchmark notes |
| `out/` | Build output (gitignored) |

`.mcm/`, `.blood/`, `models/` weights, and `out/` stay out of git.

## Mac setup

This workspace pins Blood **0.0.28** in `workspace.blood`. Put that toolchain on `PATH`:

```bash
export PATH="$HOME/.blood/bin:$PATH"
blood --version
```

`blood --version` should report `0.0.28`.

Download the TinyASR pack:

```bash
mkdir -p models
curl -L -o models/en-ru-uk.tzf.gz \
  https://huggingface.co/TelegramMessenger/TinyASR/resolve/main/models/en-ru-uk.tzf.gz
```

Build the small release binary with profile-guided optimization, then strip it. Train the profile on the offline fixtures, merge it with Apple `llvm-profdata`, and rebuild. Numbers for each trial are in `docs/benchmarks.md`.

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

Offline checks:

```bash
./out/bloodywake wav fixtures/wake_positive.wav --phrase "Hey Jarvis" --no-sound
./out/bloodywake bench-wav --phrase "Hey Jarvis"
```

Live listen from the Mac microphone (grant microphone access if macOS asks):

```bash
./out/bloodywake mic --seconds 60 --phrase "Hey Jarvis"
```

## Wake phrases

The default phrase is `Hey Jarvis`. Pass `--phrase` one or more times to use others, for example `"Hey Iris"` or `"Hey Ace"`.

`config/bloodywake.conf` holds the default phrase list, aliases, and dictation pause. The CLI still reads a `bloodywake.conf` in the current directory if `config/bloodywake.conf` is missing. `--config PATH` loads another file. `--phrase` and `--alias` override the file for that run.

```bash
./out/bloodywake mic --seconds 60 --phrase "Hey Iris"
./out/bloodywake wav fixtures/wake_hey_ace.wav --phrase "Hey Ace" --no-sound
```

Matching normalizes the transcript, accepts configured aliases, and allows a small edit distance. Extra words after the wake phrase still count as a wake when dictation is on, so `Hey Jarvis, turn off the lights` wakes and then dictation keeps `turn off the lights`.

## Dictation

After a wake, BloodyWake keeps listening with the same TinyASR model. It collects speech across short pauses and prints one `dictation` JSON event only after a longer silence. The wake phrase is left out of that transcript.

`--no-dictate` turns dictation off. Combined utterances then follow the stricter wake matcher, so extra words after the phrase may not wake.

```bash
./out/bloodywake wav fixtures/dictate_hey_jarvis_lights.wav --phrase "Hey Jarvis" --no-sound
./out/bloodywake wav fixtures/dictate_short_pause.wav --phrase "Hey Jarvis" --no-sound
./out/bloodywake mic --seconds 60 --phrase "Hey Jarvis" --no-dictate
```

### `dictate_pause_ms`

The dictation pause is the silence that ends a dictation turn. The default is **1800** milliseconds. Wake hangover stays 400 ms; only the dictation collector uses the longer pause.

Set it in `config/bloodywake.conf`:

```text
dictate_pause_ms 1800
```

Or pass `--dictate-pause-ms 1500`. The CLI flag overrides the file.

```bash
./out/bloodywake mic --seconds 60 --phrase "Hey Jarvis" --dictate-pause-ms 1800
```

## Two beeps

On macOS the CLI plays two short WAV files with `/usr/bin/afplay`:

- `fixtures/wake_chime.wav` when a wake phrase matches
- `fixtures/dictate_end.wav` when dictation actually stops

The end beep is a different two-note sound. It does not play if dictation never started. `--no-sound` mutes both.

## Windows

Windows is untested in this repository. A Windows build would need Blood **0.0.28** for Windows, Clang, and MSVC tools. Capture would use WASAPI. The C ABI target is a `cdylib` (`.dll` + `.lib` + `.h`); see `app/c_abi/WINDOWS.md`. This Mac cannot link a Windows PE binary.

## Checks

```bash
blood check --all-errors
blood lint
blood test --release
```

## Licenses

TinyASR sources in `pkg/tinyasr` keep their MIT and Apache notices in `pkg/tinyasr/LICENSE` and `pkg/tinyasr/THIRD_PARTY.md`. Silero VAD weights and the miniaudio capture header keep their notices under `pkg/silero` and `pkg/audio_cap`. The TinyASR model pack is downloaded separately and is not part of this repository.
