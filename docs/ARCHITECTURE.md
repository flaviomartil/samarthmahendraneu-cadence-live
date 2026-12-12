# Cadence Architecture & Contributor Map

Welcome! You do **not** need Ableton Live 12 installed to contribute to Cadence. The entire core, MCP/REST bridge, Web Studio UI, DSP engine, SMF MIDI codec, OSC codec, and test suite run headlessly in Node.js 22+ against `InMemoryLiveHost`.

---

## Where to Make Changes

| Goal | Primary Files | Where to Add Tests |
|---|---|---|
| **Add or update an MCP tool** | `src/bridge/mcp-handler.ts` | `tests/bridge/bridge.test.ts` |
| **Add or tune a built-in FX chain** | `src/core/chains/store.ts` | `tests/bridge/bridge.test.ts` |
| **Add a built-in genre or artist skill pack** | `src/skills/*.md` or `docs/skills/*.md` | `tests/skills/skills.test.ts` |
| **Add or fix an AI model provider** | `src/providers/` (`openai-compat.ts`, `anthropic.ts`, `gemini.ts`, `agent.ts`) | `tests/providers/providers.test.ts` |
| **Improve Web Studio UI (`/studio`)** | `src/ui/studio.html`, `src/bridge/rest-handler.ts`, `src/bridge/server.ts` | `tests/agent/studio_and_chat.test.ts` |
| **Improve in-Ableton dialogs / commands** | `src/commands/`, `src/ui/prompt.html`, `src/ui/settings.html` | `tests/commands/commands.test.ts` |
| **Improve live audio capture & stem listening** | `src/core/audio/live-capture.ts`, `sidecar/cadence-audio-tap/main.swift`, `sidecar/cadence-audio-tap-windows/main.cpp` | `tests/audio/multimodal_listen.test.ts` and the Windows audio helper CI job |
| **Improve stereo DSP / LUFS / WAV slicing** | `src/core/audio/wav-analyzer.ts`, `src/core/audio/slicer.ts` | `tests/audio/dsp_and_slicer.test.ts` |
| **Improve MIDI theory, drums, swing, or Critic** | `src/core/music/` (`theory.ts`, `validators.ts`, `drums.ts`, `critic.ts`) | `tests/music/` |
| **Improve `CadenceOSC` transport / automation / Browser** | `sidecar/CadenceOSC/cadence_osc.py`, `src/sidecar/osc-client.ts` | `tests/sidecar/osc.test.ts` |
| **Improve Ableton SDK adapter / Flip stability** | `src/live/adapter.ts`, `src/extension.ts` | `tests/live/live.test.ts` |
| **Improve CLI commands (`cadence ...`)** | `src/cli/index.ts`, `src/cli/chat.ts` | `tests/regressions/phase3_regressions.test.ts` |

---

## Core Architectural Invariants

1. **Zero Ableton SDK imports in `src/core/`:** Everything under `src/core/` must remain pure Node/TypeScript so music theory, DSP, audio capture orchestration, FX chains, library indexing, snapshots, and security guards can be unit-tested cleanly without Ableton Live.
2. **Never pass `async` functions into `withinTransaction()`:** Ableton Live's `ExtensionHost` transaction API expects synchronous callbacks. Use `enqueueFlipMutation` in `src/live/adapter.ts` for serialized Flip mutations.
3. **Fail-closed loopback security in `src/bridge/`:**
   - Default bind is strictly `127.0.0.1` (`bridgeAllowRemote: false`).
   - All `/mcp` and `/api/v1/*` routes (except `/studio` and `/api/v1/health`) enforce constant-time Bearer token auth (`cad_adm_*` vs `cad_ro_*`), `Host`/`Origin` CSRF checks, and bounded rate limiting.
   - Read-only tokens (`cad_ro_*`) must never mutate session state or trigger write tools.
4. **Ableton `ExtensionHost` VM sandbox compatibility:** `dist/extension.cjs` runs in an isolated VM context without global `URL` or `TextEncoder`. Always verify `npm test` passes the sandbox regression test in `tests/regressions/phase3_regressions.test.ts`.
5. **No silent errors or secret leaks:** Never embed API keys or tokens in HTML (`src/ui/`), redact secrets before logging/UI display, and never leave `TODO`/`FIXME`/`PLACEHOLDER` markers in `src/` (checked by `npm run lint`).
6. **Windows Live capture scope.** Verify that the helper reports a per-process capture before returning audio for `listen_to_audio(source="ableton_live")`. Keep explicit system-mix capture in the standalone helper.

---

## Headless Local Development Loop (No Ableton Required)

```bash
npm install
npm run typecheck
npm run lint
npm test                         # Auto-builds dist/ via pretest and runs all 63 tests
node dist/cli.mjs chat --demo    # Interactive TUI against InMemoryLiveHost
node dist/cli.mjs bridge start --demo  # Standalone /studio Web App + MCP on 127.0.0.1:38421
```
