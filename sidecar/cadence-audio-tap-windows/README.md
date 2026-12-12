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
- `--pid` targets a specific process. With no PID, the helper uses
  `--process` to find a running executable. It looks for Ableton Live by default.
- `--no-global` explicitly requires process isolation, which is also the default.
- `--global-only` explicitly records the current default output device's system mix.

## Capture modes

| Mode (meta `mode` field) | Meaning |
|---|---|
| `wasapi_process_loopback(pid=N)` | Per-process WASAPI loopback: only audio rendered by process `N` (and children) is captured. Requires Windows 10 build 20348 or later (Windows 11). Uses `ActivateAudioInterfaceAsync` with `AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK`. |
| `wasapi_loopback(global_only)` | Whole system mix from the default render endpoint, requested with `--global-only`. |

If process lookup or activation fails, the helper exits with an error without
switching to system capture. Cadence's Live listening path accepts only verified
process captures. The helper writes 16-bit stereo PCM WAVs at 44.1 kHz.
Use a shared Windows audio output for the source application. Native ASIO and
exclusive-mode routes may bypass the audio engine. [Microsoft documents the
shared-mode requirement](https://learn.microsoft.com/en-us/windows/win32/coreaudio/loopback-recording).

## Build

`cadence audio tap-install` compiles this file with MSVC (`cl.exe`) into
`<storage>/bin/cadence-audio-tap.exe`. Building manually requires Visual
Studio Build Tools (Desktop development with C++ and a current Windows SDK)
and a Developer Command Prompt.

```bat
cl /nologo /O2 /std:c++17 /EHsc main.cpp /Fe:cadence-audio-tap.exe ole32.lib Mmdevapi.lib
```

The Windows CI job runs the installer and verifies that a missing process
produces an error without writing a WAV. To verify playback isolation on a
Windows machine, play distinct sounds in Live and a separate application
through shared Windows audio outputs. Run the helper against Live's PID
and check that `capture.json` reports `wasapi_process_loopback(pid=N)`
and that `capture.wav` contains only Live.

```bat
cadence-audio-tap.exe --pid 1234 --duration 3 --out capture.wav --meta capture.json
```
