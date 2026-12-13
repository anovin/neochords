# NoviChords

A one-key-per-chord MIDI plugin for gospel, soul and neo-soul. It plays your other instruments (Keyscape, Kontakt, Serum, FL's own synths and so on): you press one key and NoviChords sends a fully voiced chord out over MIDI. It also suggests the next chord and shows each style's signature moves.

## How the keys work

The mapping repeats in every octave. The octave you play in sets the register.

| Keys | What you get |
|---|---|
| **White keys** C D E F G A B | The 7 chords of your chosen key and scale (I ii iii IV V vi vii in major) |
| **Black keys** C♯ D♯ F♯ G♯ A♯ | 5 "colour" chords picked for the current style |

Change the key or scale and every chord follows. All 12 keys work with all 7 modes (Ionian, Dorian, Phrygian, Lydian, Mixolydian, Aeolian, Locrian) plus harmonic and melodic minor.

| Style | Major-key colour chords | Minor-key colour chords |
|---|---|---|
| Gospel | ♯I°7, III7♯9, ♯IV°7, VI13♭9, IV/V | ♭IImaj7, V7♭9, ♯ivø, IV9, II9 |
| Soul | II9, ♭IIImaj7, iv m7, ♭VI9, ♭VII9 | ♭IImaj7, IV9, V7♯9, ♭VI9, II9 |
| Neo-Soul | ♭IImaj9, ♭IIImaj9, iv m9, ♭VImaj9, ♭VII13 | ♭IImaj9, IV9, v m9, ♭VI9, V7♯9 |

The style also changes the diatonic chords. For example, Gospel's tonic is a 6/9, Soul uses 9th chords, and Neo-Soul uses 13sus dominants and maj9♯11 colours.

## Controls

- **Key / Scale**: any of the 12 keys, 9 scales
- **Style**: Gospel, Soul, Neo-Soul
- **Complexity**: Triads, 7ths, 9ths, or Lush (11ths and 13ths)
- **Voicing**: Spread (LH + RH), Rootless + bass, Close, Drop 2
- **Smooth voice leading**: off by default, so a key plays the identical chord every time. Turn it on to have inversions follow the previous chord.
- **Octave**, **Strum** (0–120 ms), **Humanize** (velocity variation, off by default)

**Try Next** ranks five follow-up chords and says why each fits.

**Chord Map page** (the **Chord Map** tab at the top) is a full-window chord pad laid out like the ChordMaps 2 screen. Everything on it plays through your instrument and records into the Chord Recorder.
- **Key grid** (top left): each major key sits beside its relative minors. Tap one to change key; a minor key uses its relative major's map.
- **Chord blocks:** I, ii, iii, IV, V and VI (VI is major, the secondary dominant that leads to ii). The big numeral plays the plain chord. The cells next to it play its variations: sus2, sus4, 6, M7, M9, 6/9, m7, m9, m7♭5, 7♭5, 7♯5, 7♭9♯5, 9♭5, 9♯5, 13sus4, 13♭9 and more. IV also has the borrowed m6 and mM7. Chords use your Voicing, Octave, Strum and Humanize settings.
- **Four strips per chord:** every chord cell is split into four vertical strips, as on the ChordMaps screen. The left strip plays the chord as voiced. Each strip to the right keeps the bass and moves the upper notes up one inversion (inv 1, inv 2, inv 3), so you can climb a progression or keep chords close together by choosing a strip.
- **Interval pads** (top right): two-note intervals in the key, a 3rd, 4th, 5th or 6th, labelled by scale degree (for example 1 - 3). Higher rows play higher.
- **Repeat pads:** replay the last chord you played. ♩ gives one hit, ♩♩ two hits and ♩♩♩ three hits, spread across a beat at the project tempo.
- **Repeat modes:** **CHORD** plays the whole chord, **ARP** plays the next note each hit, **BASS** plays the bass note and **STR** plays a strum.
- **Rec**, **Stop**, **Clear** and **⇣ Drag MIDI into FL** are in the control row, so you can capture a progression without leaving the page.

**Producer Recipes (Neptunes / Sade tabs)**: the patterns and loops from the Neptunes + Sade chord field guide, ready to play. The 8 Neptunes patterns, 6 Sade patterns and their original loops are all written relative to the tonic, so they play in whatever key NoviChords is set to.
- **▶** loads the recipe onto your keys (its chords sit on C, D, E… in order) and plays it at the project tempo. **⟳ Loop** repeats it.
- **⇩ MIDI** writes the recipe straight into the Chord Recorder (at least 4 bars), ready to drag into FL Studio. No playing in is needed.
- **✦ Write me a section** follows the guide's rule that verses stay and bridges travel. It builds an 8-bar verse vamp, a 4-bar bridge lift and a 4-bar verse return, puts all of it on your keys and in the recorder, and plays it. Press it again for a new combination.
- Neptunes recipes use the **Extension on top** voicing: the root alone in the left hand, colour in the right hand, and the 9th, 11th or 13th as the top note, doubled when the chord is thin. The p. 11 recipes come out exactly as written, for example Dsus7(9) as D | E–G–C–E. Sade recipes use open major-7th spreads.
- Slash chords, pedal bass and walking bass are supported (for example Dm7/C, F/G and Dm9 → Dm9/C♯).
- **✕ Clear** returns the keys to your key and style. Playing a Style move also clears it.
- **Extension on top** is also available as a global Voicing option.

**Signature Moves**: each of the style's signature progressions can be played, not just read.
- Press **▶** (or click the progression's name) to play it through your instrument at the project tempo. Press **■** to stop.
- Choose how long each chord lasts: **½ bar**, **1 bar** or **2 bars**. Turn on **⟳ Loop** to keep it going.
- The chord that's sounding lights up as the progression plays. Click any chord on its own to hear it.
- If **● Rec** is armed, the progression is captured, so you can drag it straight into FL Studio.

**Now Playing** shows the chord name, its numeral, the notes being sent, and a mini keyboard with those notes lit.

**Harmony map**: the panel on the right has three views. Switch between them with the Circle / Grid / Flow tabs.
- **Circle**: the circle of fifths. Majors are on the outer ring and relative minors on the inner ring. Click a segment to change key. Your key's chords are lit, the style's colour chords are outlined, the chord you're playing is highlighted and the numbered suggestions are marked. The centre shows the relative key and the neighbouring keys.
- **Grid**: a harmonic grid (Tonnetz). Moving right is a fifth, up-right is a major third and down-right is a minor third. Upward triangles are major chords and downward triangles are minor. Chords whose triangles touch share two notes, so chromatic-mediant moves like I → ♭III → ♭VI show up as neighbours. Click a lit triangle to play it.
- **Flow**: the key's chords grouped by job: Home (I, vi, iii), Away (IV, ii) and Tension (V, vii). The colour chords sit underneath, with arrows from the chord you're playing to its suggestions. Click any chord to play it.

**Chord recorder**:
1. Press **● Rec**, play your chords, then **Stop**. The panel shows "MIDI captured" with a mini piano roll.
2. Pick a **Snap** grid (or No snap).
3. Drag the **Drag MIDI into FL Studio** strip onto a channel, the piano roll or the playlist. **Save .mid** writes the file to `Music/NoviChords` and shows it in Finder.

The recorder captures the full voiced chords at the project tempo.

## Install (Mac)

1. Download `NoviChords-mac.zip` from the repo's **Releases** page ("latest") and unzip it.
2. Right-click `Install-NoviChords.command` and choose **Open**. You only need to right-click the first time, because the build isn't notarised by Apple.
3. In FL Studio, go to **Options → Manage plugins → Find installed plugins**.

## Wire it to an instrument in FL Studio

1. Add **NoviChords** (VST3) to the Channel Rack and select that channel when you play.
2. Open NoviChords and click the **gear icon** in the plugin window's top bar to open the wrapper settings. Under **MIDI**, set **Output port** to a free number, for example **1**.
3. Open your instrument's wrapper settings (gear icon) and set its MIDI **Input port** to the same number.
4. Play keys on the NoviChords channel. Your instrument plays the chords.

**Recording:** record your one-finger part into a pattern on the NoviChords channel. NoviChords turns it into chords on playback, so you can change the key, style or voicing later without re-recording anything.

## Notes

- **Pitch bend** is not forwarded. FL Studio mishandles pitch bend sent from VST3 plugins, so bend on the instrument directly. Sustain pedal, mod wheel and other CCs are forwarded.
- **Use the VST3 version** in FL Studio. The AU build is there for other Mac hosts such as Logic.

## Building from source

The GitHub Actions workflow builds a universal (Apple Silicon + Intel) VST3 and AU on every push to `main`. To build locally you need CMake 3.22+ and Xcode command line tools:

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target NoviChords_VST3 NoviChords_AU
```

The engine has a standalone test: `cmake --build build --target EngineTest && ./build/EngineTest`.

The plugin is built with JUCE 8, which is free for personal use under its licence terms (AGPLv3, or JUCE's free personal licence).
