# OmniForge: instrument plugin (VST3) for FL Studio

156 sounds. Real recorded pianos, electric piano, pipe organ, electric guitars, basses, strings, brass,
woodwinds, harp, mallets and acoustic drums; "Signature Hybrids" that blend them with synth layers;
and synth, 808 and electronic drum sounds.

## 1. Build it (once)
**Easiest, nothing to install:**
1. Make a free account at github.com and create a new **public** repository (the sounds make the
   download about 1 GB, more than private repositories allow for free).
2. "Add file > Upload files", then drag in everything inside the OmniForge folder, including `.github`.
   If `.github` does not upload, use "Add file > Create new file", name it
   `.github/workflows/build.yml` and paste in that file's contents.
3. Open the **Actions** tab and wait for "Build OmniForge" to turn green.
4. Open that run and download **OmniForge-Windows-VST3**.

**Or on your PC:** install Visual Studio Community (with "Desktop development with C++") Git and Python, open
"x64 Native Tools Command Prompt", go to this folder and run:

    cmake -B build -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    python fetch_sounds.py build/OmniForge_artefacts/Release/VST3/OmniForge.vst3/Contents/Resources/Sounds

## 2. Install
1. Unzip, and copy the `OmniForge.vst3` folder to `C:\Program Files\Common Files\VST3`.
2. In FL Studio: Options > Manage plugins > Find installed plugins.
3. Add OmniForge from the Channel rack (+). Star it in the plugin manager to keep it in the menu.

## 3. Use it
- Pick a category on the left, then a sound. Turn knobs to change it.
- **Synth Layer** (bottom row): blends a synth tone under a real instrument. Layer Attack, Tone and
  Octave shape it, and the Wave 1 knob picks its character.
- **Keep Sound**: adds your version to "My Sounds", available in every project.
- **Save FXP**: saves the current sound. **Export Bank**: saves all of My Sounds as FXB.
- **Import FXP/FXB**: loads files made by OmniForge.
- **Load WAV**: play your own sample across the keyboard (original pitch at C5).
  Saved presets point to the WAV file, so keep it in the same place.
- Drum kits: C3 kick, C#3 side stick, D3 snare, F#3 closed hat, A#3 open hat, C#4 crash, D#4 ride.

## Limits
- The recorded instruments use a few recordings per note range. Large commercial libraries have many more,
  and more playing techniques. There is no recorded acoustic (steel or nylon) guitar or choir yet.
- It cannot read Nexus, Sylenth or other plugins' presets: each only makes sense inside its own engine.
  To layer OmniForge with them, put them together in FL Studio's **Patcher**.
- Built with JUCE 8. Check JUCE's licence terms before selling or distributing the plugin.

## Sound credits
See `CREDITS.txt` in the Sounds folder. The piano and electric piano recordings are CC BY: keep the
credits with the plugin if you pass it on.
