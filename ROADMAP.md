# Cadence Roadmap

Inspired by persistent agentic workspaces like [KiroCrew](https://github.com/kirodotdev/KiroCrew), Cadence brings non-blocking session awareness, live audio listening, taste memory, safe rollback, and real audio/MIDI tooling to **Ableton Live 12**.

> **Live Testing Disclosure:** End-to-end live Ableton Live 12 Beta sessions (sampled Drum Kits, 11 FX chains + Master bus, Arrangement automation, and live multimodal audio listening + stem soloing) have been verified live with **`gpt-6.2-sol`** and **`gpt-6.3-astra`**. Multi-model live verification across Claude, Gemini, OpenRouter, and Ollama is our top v2.1 priority.

---

## v2.0 — Shipped (`main` / `v2.0.0`)

- [x] **Live Multimodal Audio Listening & Stem Soloing** — macOS 14.2+ CoreAudio Process Tap (`CadenceAudioTap.app`), `listen_to_audio` autonomous bar/section targeting, OSC auto-play/loop/restore, non-destructive `solo_tracks`, and bounded 2-clip cross-turn audio memory
- [x] **11 Range-Safe FX Chains & Master Bus** — Master track alias (`"master"`/`"main"`), normalized ratio-scaled FX chains with device fallbacks, live `insert_device` param ranges, and substring `delete_device`
- [x] **Loopback MCP (`2025-03-26`) & REST Bridge (`127.0.0.1:38421`)** — 59 MCP tools (22 read-only, 37 admin), fail-closed Bearer auth (`cad_adm_*` vs `cad_ro_*`) & CSRF protection
- [x] **Side-by-Side Web Studio (`http://127.0.0.1:38421/studio`)** — Warm minimal studio UI, live Ableton Live 12 connection indicator & diagnostics popover, live SSE reasoning timeline, Arrangement preview, `⌘K` Command Palette, Plan vs. Execute mode, Prompt Kit & `PRODUCER.md` editor
- [x] **`cadence chat` Interactive Terminal TUI & Full CLI** (`doctor`, `library`, `audio`, `midi`, `snapshot`, `sidecar`, `config`)
- [x] **Unified Local Library Indexer** (`cadence library scan`) indexing Ableton Core `.adg` Drum Kits, User/Splice WAV/AIF/FLAC samples, and VST3/AU plugins
- [x] **Broadcast Stereo DSP & Expressive MIDI** — ITU-R BS.1770 LUFS, 4x True Peak dBTP, `<120 Hz` phase correlation, Goertzel harmony, masking audit, transient WAV slicer, MPC swing, Dilla micro-timing, `slideMode`, and Symbolic Music Critic
- [x] **Bundled `CadenceOSC` Python Remote Script** — Transport, stem soloing, Session clip/scene fire, ranked Browser loading, and Session-slot Arrangement automation bridge
- [x] **Ableton 12.4 Beta Flip Crash Hardening & `docs/INSTALL.md`** — 63/63 automated tests passing on CI

---

## v2.1 — Cross-Platform Audio & Multi-Model Live Verification (`help wanted`)

- [ ] **Windows Live Audio Capture (WASAPI Loopback)** — Helper implemented in `sidecar/cadence-audio-tap-windows/` and wired into `live-capture.ts` with the same `--pid`/`--duration`/`--out`/`--meta` contract; Windows 11 / Live 12 hardware validation still pending (see below)
- [ ] **Community Model Compatibility Matrix** — Live-test and document tool-calling accuracy inside Ableton Live 12 for Claude Sonnet/Opus, Gemini 2.5 Pro/Flash, GPT-4.1/5, OpenRouter models, and Ollama (`qwen`, `llama`, `mistral`) — [open a compatibility report](https://github.com/samarthmahendraneu/cadence-live/issues/new?template=model_compatibility.yml)
- [ ] **Windows Ableton Live 12 Validation** — Verify `Cadence-2.0.0.ablx`, `cadence library scan`, VST3 scanning, and `CadenceOSC` paths on Windows 11 Live 12 (`good first issue`)
- [ ] **Smart Sample Root Pitch Detection** — Automatically calibrate `Simpler` `Transpose` when loading one-shot basses/keys whose root pitch differs from C3 (`good first issue`)
- [ ] **Community Genre Skill Packs** — Expand `docs/skills/` for Techno, House, R&B, Afroswing, DnB, and Mastering (`good first issue`)

---

## v2.2 — Reference Mastering & Deeper DAW Automation

- [ ] Reference WAV EQ curve suggestions translated directly into `EQ Eight` band adjustments (`compare_reference_wav`)
- [ ] Sidechain ducking macro templates & return track FX chain presets (`save_fx_chain` / `apply_fx_chain`)
- [ ] Multi-section full-song loudness & transition audit workflow

---

## v3.0 — Multi-Agent Studio Crew

- [ ] Specialized **Beatmaker**, **Sound Designer**, **Arrangement Producer**, and **Mix Engineer** sub-roles sharing `PRODUCER.md` memory and snapshot guardrails
- [ ] Background mix health checks (LUFS drift, clipping detection, masking radar) while you record takes inside Ableton Live

Want to claim an item or propose an idea? Browse [`good first issues`](https://github.com/samarthmahendraneu/cadence-live/labels/good%20first%20issue), start a thread in [GitHub Discussions](https://github.com/samarthmahendraneu/cadence-live/discussions), or open a [Feature Request](https://github.com/samarthmahendraneu/cadence-live/issues/new?template=feature_request.yml).
