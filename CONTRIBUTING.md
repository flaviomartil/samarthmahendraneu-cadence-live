# Contributing to Cadence

Thank you for helping make **Cadence (`cadence-live`)** better for Ableton Live 12 producers and developers!

New to the codebase? Start with:
- **[Architecture & Contributor Map](docs/ARCHITECTURE.md)** — Exact files to edit for MCP tools, FX chains, skills, providers, audio capture, or Web Studio UI.
- **[Good First Issues](https://github.com/samarthmahendraneu/cadence-live/labels/good%20first%20issue)** — Curated starter tasks ready to claim.
- **[Installation & Live Listening Guide](docs/INSTALL.md)** — Full setup for Ableton Live 12, `CadenceOSC`, and macOS `CadenceAudioTap.app`.

---

## Honest Model & Live-Testing Baseline

> **Important for contributors & testers:** End-to-end live Ableton Live 12 Beta sessions (building sampled Drum Kits, 11 range-safe FX chains + Master bus, Arrangement automation, and live audio listening + stem-solo mix refinement) have been verified live with **`gpt-6.2-sol`** and **`gpt-6.3-astra`**.
>
> OpenAI-compatible, Anthropic, Gemini, OpenRouter, and Ollama providers are all implemented in `src/providers/` and covered by offline unit/mock tests, but **have not yet been exhaustively live-tested inside Ableton Live**. If you test another model, please submit a [Model Compatibility Report](.github/ISSUE_TEMPLATE/model_compatibility.yml)!

---

## Development Setup (No Ableton Live Required)

You can develop and test almost every layer headlessly against `InMemoryLiveHost`:

1. Requires **Node.js 22+** (tested on Node v24.10.0).
2. Install dependencies:
   ```bash
   npm install
   ```
3. Run the full verification suite before opening a PR:
   ```bash
   npm run typecheck
   npm run lint
   npm test
   npm run package
   bash scripts/bench_and_chaos.sh
   ```
4. Try Web Studio or Terminal Chat offline without Ableton:
   ```bash
   node dist/cli.mjs chat --demo
   node dist/cli.mjs bridge start --demo
   ```

---

## Architecture Guidelines

- **`src/core/`** must remain 100% independent of `@ableton-extensions/sdk` so every music validator, WAV DSP algorithm, live audio capture orchestrator, FX chain store, SMF MIDI codec, library indexer, snapshot store, and security guard is cleanly unit-tested without Live running.
- **`src/live/`** wraps Ableton SDK handles behind `LiveHost` (`RealLiveHost` + `InMemoryLiveHost`). Never pass `async` functions into `withinTransaction()`.
- **`src/bridge/`** must keep loopback-only defaults (`127.0.0.1`), constant-time Bearer token checks, Host/Origin validation, and read-only scope enforcement.
- **`src/ui/`** must never contain embedded secrets/tokens (use browser `sessionStorage`) or `TODO`/`FIXME`/`PLACEHOLDER` markers.
- **No silent errors:** every Live command must run inside `withErrorUI` and redact secrets before displaying or logging.

## Community Documents

- [Documentation Index](docs/README.md)
- [Architecture & Contributor Map](docs/ARCHITECTURE.md)
- [Code of Conduct](CODE_OF_CONDUCT.md)
- [Public Roadmap](ROADMAP.md)
- [Sample Prompt Kit](docs/PROMPT_KIT.md)
- [Security Policy](SECURITY.md)
