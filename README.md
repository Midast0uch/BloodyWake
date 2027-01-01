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
blood build cli.main --release -o out/bloodywake
./out/bloodywake mic --seconds 60 --phrase "Hey Iris" --model models/en-ru-uk.tzf.gz
```

Other phrases work the same way, for example `--phrase "Hey Ace"` or `--phrase "Hey Jarvis"`. `--no-sound` disables the short wake chime.

Offline check:

```bash
./out/bloodywake wav fixtures/wake_positive.wav --phrase "Hey Jarvis" --no-sound
```

## Windows

Windows needs a Blood **0.0.28** Windows build, Clang, and MSVC build tools. Capture uses WASAPI (`ole32`). The C ABI target is a `cdylib` (`.dll` + `.lib` + `.h`); see `app/c_abi/WINDOWS.md`. Windows has not been tested in this repository yet.

## Checks

```bash
blood check --all-errors
blood lint
blood test --release
```
