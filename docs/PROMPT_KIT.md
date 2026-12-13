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
- Preferred genres: UK Drill (140–144 BPM), Boom-Bap (88–94 BPM), Dark Trap (132–148 BPM), Techno (128–140 BPM), R&B (80–110 BPM), Afroswing (130–150 BPM), DnB (168–180 BPM)
- Scales: C Minor, F Minor, G Harmonic Minor
- Drums rule: ALWAYS load sampled Drum Kits (.adg) or real WAV samples; never use raw Operator noise snares
- 808 rule: Always set Simpler Voices=1 + Glide Mode=Glide and verify sample fundamental octave
- Mix target: Leave -6 dBFS headroom on Main pre-limiter; keep <120 Hz mono-compatible
```
```

## 9. Techno Beat (130 BPM · A Minor)

```text
Set tempo to 130 BPM and build a 16-bar Techno track in A Minor with intro, build, drop, and breakdown sections.
Load a sampled Drum Rack kit via load_drum_kit (e.g. "Techno Kit" — do NOT use raw Operator noise for kicks).
Program a straight four-on-the-floor kick pattern on beats 0.0, 1.0, 2.0, 3.0 with a tight 808-sub hybrid bassline locked to the kick, sidechained for breathing room.
Write rolling 16th-note hi-hat patterns with subtle velocity variation, and add a clap on beats 1.0 and 3.0 with reverb tail.
Add a Reese-style bass synth or rolling bassline using a wavetable synth, with filter automation for tension building into the drop.
Use `apply_fx_chain("drum-bus-glue")` on the drum track and `apply_fx_chain("sub-bass-carve")` on the bass track.
Score the mix with critique_midi_clip and apply Glue Compressor + Limiter on the master bus.
```
---

## 10. R&B Beat (85 BPM · E Minor)

```text
Create an 85 BPM R&B beat in E Minor with a smooth, laid-back groove.
Load "DECAP DTK 1 Kit" onto a Drums track with subtle Drum Buss warmth and program a drum pattern with swing 60% — laid-back snare on beats 2.0 and 4.0, and swung hi-hat 16ths.
Load "E-Piano Suitcase C3" into Simpler, add Auto Filter dark low-pass + Reverb, and write soulful Emin9 -> F#min9 -> Gmaj9 -> A13 chords.
Add a long, gliding sub bassline locking to the kick, with slide/portamento between chord changes.
Write a call-and-response melody: a sparse vocal-like phrase followed by a piano answer, using contrast in register and velocity.
Score the beat with critique_midi_clip and balance mixer levels + Glue Compressor on Main.
```
---

## 11. Afroswing Loop (138 BPM · G Minor)

```text
Build a 8-bar Afroswing loop at 138 BPM in G Minor blending Afrobeats and UK Garage.
Program a kick on beat 0.0 with syncopated secondary kick on the "and" of 2, add snare on beat 2.0 with clap layered for UKG feel.
Write 16th-note hat patterns with syncopated open hat hits on the off-beats, utilizing swing feel.
Layer percussive elements: congas or tubular bells on syncopated patterns, shaker on straight 16ths.
Add a melodic synth lead with pentatonic G minor motifs, or sampled electric piano chords with bright tone.
Write a rolling bassline with slide/portamento between notes, locking with the kick pattern.
Apply `apply_fx_chain("drum-bus-glue")` on drums and `apply_fx_chain("melodic-space")` on the lead synth.
```
---

## 12. DnB Breaks (174 BPM · C# Minor)

```text
Create a 4-bar DnB break at 174 BPM in C# Minor with amen break amen programming.
Program rapid-fire 16th-note hi-hats with swing, layered clap on beats 2 and 4 with long reverb tail.
Use sliced amen break beats for the drum pattern, with sub-bass fundamental locked to kick on every downbeat.
Write a rolling Reese-style bassline with heavy saturation and frequency modulation, using filter cutoff automation for tension.
Add atmospheric pads with filter automation and reverb/delay tails for space.
Use `apply_fx_chain("drum-bus-glue")` on drums, `apply_fx_chain("sub-bass-carve")` on bass, and `apply_fx_chain("edm-supersaw-pump")` on leads.
Score the MIDI clip with critique_midi_clip and apply Glue Compressor + Limiter on master bus.
```
---
