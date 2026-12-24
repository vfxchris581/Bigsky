# User guide

## Where to put it
After your amp simulator and cabinet, or on an effects send. On a send, set **Shape > Routing > Mix Mode** to **Kill Dry**. For a direct signal with no cabinet, use **Cabinet Filter**.

## Controls
Drag a knob up or down. Hold Shift for fine moves, Alt-click to reset, double-click to type a value (`2.5 s`, `300 ms`, `4k`), right-click for MIDI learn and more. Decay and the two knobs on the right change name and range with the engine.

**Input Level** feeds the reverb only; the dry guitar is never altered by it. At Mix 0% or in bypass the dry signal passes bit for bit.

| Engine | Decay knob | First knob | Second knob |
|---|---|---|---|
| Room | Decay | Room Size | Absorption |
| Hall | Decay | Hall Size | Distance |
| Plate | Decay | Plate Size | Metal |
| Spring | Decay | Dwell | Tension |
| Swell | Decay | Rise Time | Sensitivity |
| Bloom | Decay | Bloom Length | Feedback |
| Cloud | Decay | Texture | Haze |
| Chorale | Decay | Vowel | Resonance |
| Shimmer | Decay | Shimmer | Regeneration |
| Magneto | Repeats | Tape Time | Diffusion |
| Nonlinear | Length | Contour | Diffusion |
| Reflections | Tail Decay | Space Size | Distance |

![Shape page](shape.png)

**Shape** shows only what the current engine uses. For high gain, start with **Guitar Voicing > High Gain** (or Extended Range for 7 and 8 strings): it keeps palm mutes from flooding the reverb. **Reverb Envelope (Duck)** lowers the reverb while you play and lets it bloom in the gaps.

## Freeze and Infinite sustain
**Freeze** holds what is ringing. New playing stays dry on top. **Infinite sustain** never fades, and everything you play joins it. **Hold Release** sets how gradually either lets go.

## Presets
Click the preset name. Selecting a preset plays it at once; **Revert** returns to the sound you had. **Lock mix** keeps your Mix setting while browsing. Levels, routing, spillover and cabinet settings belong to the session, not the preset.

Presets are stored in `~/Library/Application Support/Gravewake/Presets` (macOS) or `%APPDATA%\Gravewake\Presets` (Windows), shared by the plugin and the app.

## MIDI
On the MIDI page choose **Learn**, pick a control, move your pedal. Map one pedal to several controls for morphing. A heel value above the toe value inverts the move. Program changes 0-127 load presets in list order; bank select (CC 0) reaches the rest. Some VST3 hosts do not pass program changes to plugins: map a CC to *Next Preset* or *Select Preset By Value* instead.

## Standalone app
**Audio setup** chooses the device, channels, sample rate, buffer size and MIDI inputs. Input starts muted to prevent speaker feedback; unmute it there once you are on headphones or your interface.
