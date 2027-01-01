# Windows `cdylib` layout

Blood `0.0.28` does not support `--emit staticlib` on `x86_64-pc-windows-msvc`. The Windows C ABI target is therefore:

```text
blood build c_abi --release --emit cdylib --emit-header bloodywake.h -o bloodywake.dll
```

Expected outputs:

| File | Role |
|---|---|
| `bloodywake.dll` | Shared library exporting `bw_create`, `bw_feed_wav`, `bw_destroy` |
| `bloodywake.lib` | Import library for MSVC/`lld-link` callers |
| `bloodywake.h` | Generated C header (`blood_thread_enter` / `blood_thread_leave`, trap helpers, exports) |

This Mac cannot link a Windows PE binary. Build and smoke-test the DLL on Windows x64 with the MSVC toolchain. Capture still needs `pkg/audio_cap` (`ole32` / WASAPI) when a host feeds live frames; the Phase 3 C smoke path is offline WAV only.

On Windows, `PoolTasks` may import `WS2_32.dll` for the loopback waker even with no `.Net` capability. Treat that as a runtime artifact, not network use.
