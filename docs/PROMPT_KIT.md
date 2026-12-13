# Cadence Sample Prompt Kit

Ready-to-paste prompts for **`/studio`**, **`cadence chat`**, or MCP clients (**Claude Desktop**, **Cursor**, **Claude Code**).

> **Note:** End-to-end live Ableton Live 12 Beta generation and audio listening for these prompts have been tested with **`gpt-6.2-sol`** and **`gpt-6.3-astra`**. If you test them on Claude, Gemini, OpenAI, OpenRouter, or Ollama, please share your results using the [Model Compatibility Issue Form](../.github/ISSUE_TEMPLATE/model_compatibility.yml).

---

## Before You Start

Index your local Core Library kits, Splice/User samples, and installed VST3/AU plugins once:

```bash
node dist/cli.mjs library scan
```

---

## 1. Full 32-Bar UK Drill Beat (142 BPM · C Minor)

```text
Set tempo to 142 BPM and build a complete 32-bar UK Drill beat in C Minor (Intro, Hook 1, Verse, Hook 2) with cue markers.
Load a real sampled drum kit via load_drum_kit (e.g. "DECAP DTK 1 Kit" or "Control Kit" — do NOT use Operator for drums).
Program a UK Drill 3-3-2 hi-hat bounce with 32nd-note hat rolls, shifted snares across bars, and syncopated kicks.
Search 808 samples, load a clean C 808 into Simpler on a bass track, set Voices=1, Glide Mode=Glide, Retrigger=Off, and write overlapping octave/fifth 808 slides with Saturator soft clipping.
Add Dark E-Piano chords + top melody (auto-filtered warm, EQ Eight HPF ~180 Hz), Pizzicato counter-melody, Dark Choir Pad, and Vocal Chant turnaround hits.
Score Hook 1 with critique_midi_clip and balance mixer levels + Glue Compressor / Limiter on Main.
```

---

## 2. 90s Dusty Boom-Bap Beat (92 BPM · G Minor)

```text
Create a 92 BPM 90s Boom-Bap hip-hop beat in G Minor.
Load "DECAP DTK 1 Kit" onto a Drums track with Drum Buss warmth and program an 8-bar drum pattern with 58% MPC swing and subtle rimshot ghosts.
Load "E-Piano Suitcase C3" into Simpler, add Auto Filter dark low-pass + Reverb, and write soulful Gmin9 -> Ebmaj7 -> Cmin9 -> D7#9 chords.
Add a mono sub bassline locking to the kick, carve <180 Hz mud off the keys, and set mixer headroom around -6 dBFS peak.
```

---

## 3. Search & Configure Sliding 808 + Kick Separation

```text
Use search_samples to find a clean C-tuned 808 sample, load it into Simpler on a new MIDI track called "808 Sub", and set Voices=1, Glide Mode=Glide, Glide Time=0.42, Retrigger=0.
Add Saturator (Bass Shaper, Post Clip Soft Clip) and EQ Eight, then add EQ Eight high-pass cuts around 180 Hz on melodic/pad tracks so the kick and 808 hit cleanly without sub mud.
```

---

## 4. Plan-Only Arrangement Expansion (Zero Risk)

```text
Switch mentally to planning first (do not mutate clips yet): inspect my current 8-bar loop via get_session_overview and get_clip_notes, then propose a 32-bar Intro -> Hook 1 -> Verse -> Hook 2 arrangement with exact cue points, subtractive drum drops (muting kick/hat roles in Verse A), and turnaround fills. Wait for my approval before writing clips.
```

---

## 5. Broadcast LUFS, True Peak & Masking Mix Audit

```text
Run batch_analyze_audio across my audio tracks to inspect integrated LUFS, True Peak dBTP, <120 Hz stereo phase correlation, and cross-track frequency masking. Give me a track-by-track EQ Eight, panning, and Drum Buss / Glue Compressor checklist, save a Mix A/B snapshot, and apply only gentle corrective cuts.
```

---

## 6. Transient WAV Chopping into Sampled Drum Rack

```text
Analyze the audio clip on my vocal/break audio track, chop it cleanly at transients into a playable sampled Drum Rack via slice_audio_clip (max_slices=12), and write a syncopated 4-bar MPC-style chopped groove from those slices.
```

---

## 7. 3rd-Party VST3 / AU Plugin Loading (`CadenceOSC`)

```text
Check osc_status and list_installed_plugins to see which VST3 and AU instruments/effects are installed on this machine.
Load my chosen plugin onto a new track via load_plugin_or_preset, add EQ Eight after it, and save the effect chain as a reusable preset with save_fx_chain.
```

---

## 8. `PRODUCER.md` Starter Template (Paste in `/studio` → `PRODUCER.md`)

```markdown
# Producer Studio Memory
- Preferred genres: UK Drill (140–144 BPM), Boom-Bap (88–94 BPM), Dark Trap (132–148 BPM)
- Scales: C Minor, F Minor, G Harmonic Minor
- Drums rule: ALWAYS load sampled Drum Kits (.adg) or real WAV samples; never use raw Operator noise snares
- 808 rule: Always set Simpler Voices=1 + Glide Mode=Glide and verify sample fundamental octave
- Mix target: Leave -6 dBFS headroom on Main pre-limiter; keep <120 Hz mono-compatible
```

---

## 9. MIDI Octave Comparison (Keep Rhythm and Voicing)

```text
Compare octave placements for a MIDI bass or melody line while preserving the original rhythm and voicing.

1. Inspect the existing MIDI clip notes via `get_clip_notes` (track_id and clip_id).
2. Use `compareMidiRegisters` with role="bass" (or "melody") to get recommended octave shifts and cost-ranked candidates (up to 3).
3. For each candidate octave shift, apply it with `edit_midi_clip` using `fit_register: true` or `octave_shift` to transpose the notes.
4. Listen via `audition_instrument_candidates` (or `audition_samples` for raw samples) to compare the octave options side-by-side.
5. Keep the candidate that best fits the mix while maintaining the original rhythmic feel and chord voicing.
```

---

## 10. Instrument Preset Audition (Same MIDI Phrase)

```text
Audit two or three instrument presets on one existing MIDI phrase and explain the choice.

1. Find the MIDI clip to audition via `get_clip_notes` (track_id and clip_id).
2. Use `list_browser_presets` (or `list_installed_plugins`) to get exact names of 2–3 alternative instruments.
3. Use `audition_instrument_candidates` with the same `track_id`, the same `clip_id`, and `candidates` array containing the 2–3 preset names (set category to "native" or omit for native devices, or specify exact browser names).
4. The tool returns level-matched A/B/C audio preview (one combined WAV) plus DSP measurements (LUFS, RMS, peak, spectral energy) for each candidate.
5. Read the `comparisonRanges` and `candidates` output to compare timing, dynamics, and tonal character.
6. Commit the winning preset with `edit_midi_clip` or `insert_device` + `load_sample_to_simpler` as appropriate.
```

---

## 11. Sample Comparison (Preview-Only, No Live Set Changes)

```text
Compare two or three samples before loading one, with a preview-only option.

1. Use `search_samples` to find 2–3 candidate samples (set `auditionable_only: true` to ensure they are WAV/AIFF).
2. Use `audition_samples` with the `sample_paths` of the candidates and a `question` describing the musical role (e.g., "Which 808 sample has the cleanest sub fundamental and shortest tail for a trap beat?").
3. The tool returns:
   - `candidates`: each with label (A/B/C), name, path, and DSP measurements (duration, peak, RMS, LUFS, crest factor, six-band energy, stereo correlation).
   - `comparisonBasis`: "audio" if an LLM listener was available, otherwise "dsp".
   - `comparisonRanges`: timing ranges for each candidate in the combined preview WAV.
   - An optional `perceptualCritique` from the audio model if available.
4. No clips, tracks, or devices are modified — this is purely a preview comparison.
5. Load the winning sample with `load_sample_to_simpler` or `load_drum_kit` as appropriate.
```

---

## 12. Native Capture and Sample Previewability

```text
When are native audio capture and the OSX/macOS Audio Tap (or Windows WASAPI loopback) needed?

- Native capture is required for any prompt that captures live Ableton audio output (e.g., `listen_to_audio`, `audition_instrument_candidates`, `audition_samples` with audio model feedback). The tool will throw an error if the Audio Tap is not installed and no `_captureOverride` is provided.
- A sample is previewable (compatible with `audition_samples` and `prepareSampleAudition`) if it is a WAV or AIFF file. The file must have a valid RIFF/WAV or AIFF header. MP3, FLAC, and other formats are not directly previewable without conversion.
- Sample preview duration is limited to ~4 seconds (`SAMPLE_PREVIEW_SECONDS`) and 100 MB file size limit.
- If a sample is silent or near-silent in its opening excerpt, `audition_samples` will mark it as `status: "silent"` and suggest choosing another candidate.
- For full Ableton audio capture (not just sample preview), ensure CadenceOSC is connected and the Ableton transport is stopped before running the prompt.
```
```
