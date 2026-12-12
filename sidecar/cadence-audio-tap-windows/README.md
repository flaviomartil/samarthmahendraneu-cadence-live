# Cadence WASAPI Loopback Helper (Windows)

Windows parity for the macOS CoreAudio Process Tap helper in
`../cadence-audio-tap/main.swift`. Both helpers implement the same CLI
contract so `src/core/audio/live-capture.ts` can drive either platform:

```
cadence-audio-tap --out <output.wav> [--meta <result.json>]
                  [--duration 8] [--pid 1234] [--process Live]
                  [--no-global] [--global-only]
```

- `--out` is required (usage error exits with code 2, like the macOS helper).
- `--duration` is clamped to 0.5-30 seconds.
- `--meta` receives a JSON result document; the same JSON is printed to
  stdout on success. Failures write `{"ok":false,"error":"..."}` to the meta
  file, print the error to stderr, and exit with code 1.
- `--pid` targets a specific process; `--process` is an executable-name hint
  used to resolve the PID when `--pid` is omitted (Ableton Live is preferred).

## Capture modes

| Mode (meta `mode` field) | Meaning |
|---|---|
| `wasapi_process_loopback(pid=N)` | Per-process WASAPI loopback: only audio rendered by process `N` (and children) is captured. Requires Windows 10 build 20348 or later (Windows 11). Uses `ActivateAudioInterfaceAsync` with `AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK`. |
| `wasapi_loopback(global_fallback,pid=N)` | Per-process activation failed; fell back to the default render endpoint, so the whole system mix is captured. Reported honestly in the meta so callers know the capture is not isolated. |
| `wasapi_loopback(global)` | No PID resolved; whole system mix from the default render endpoint. |
| `wasapi_loopback(global_only)` | `--global-only` was passed. |

Pass `--no-global` to make a failed per-process activation an error instead
of falling back to the system mix. Streams are initialized in shared mode
with `AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM` requesting 16-bit PCM stereo at
44.1 kHz, and silent packets are written as zero samples, matching the WAV
layout produced by the macOS helper.

## Build

`cadence audio tap-install` compiles this file with MSVC (`cl.exe`) into
`<storage>/bin/cadence-audio-tap.exe`. Building manually requires the Visual
Studio Build Tools (C++ workload) from a Developer Command Prompt:

```bat
cl /nologo /O2 /std:c++17 /EHsc main.cpp /Fe:cadence-audio-tap.exe ole32.lib
```

No virtual audio drivers, WASAPI loopback-from-endpoint permissions are not
required, and no elevated privileges are needed for loopback capture.
