# YodoPrinceton 0.1

A Princeton-inspired guitar amp for Apple Silicon AU and VST3 hosts. Built on the [YodoVoxAC10](https://github.com/johandoornenbal/YodoVoxAC10/tree/04dfe7d) editor and plug-in framework with a new amp, cabinet voicings and long spring tank.

![YodoPrinceton editor](docs/images/editor.png)

## First listen

Start with **Main clean** on **’68 Custom**. Keep Cabinet on, set Airwindows Mix to zero, leave the Spring switch on Before and try Spring at 3. Play short muted notes to hear the tank, then hold a chord and turn Volume from 4 to 5 to hear the onset of breakup. Use Output to match levels.

- **’68 Custom** offers seven presets from Pure clean through Full drive.
- **’64 Princeton** covers Clean, Sweet spot and Cranked. Treble approximates the single Tone dial with Bass at 5.
- **’62 Brownface** pairs Balanced drive with a larger cabinet. Its preset starts with Spring off.

Input adjusts guitar level. Master adds independent power-stage drive, with 4.5 as the calibration point. Tight edge rolls off lows before the preamp. The header includes an A440 tuner.

**Spring** controls the amp tank. Before mixes its return into the power stage. After moves it behind the cabinet. Below it, **Airwindows** provides a second independent effect with WoodenChest, kWoodRoom, kRockstar2 and kGuitarHall2. Amp presets leave this section and the routing switch alone.

Pair any voice with the 10-inch Jensen-style or 12-inch Stapleton-style cabinet. The ’62 preset selects 12 inches and the others select 10. Alternatively, load a WAV, AIFF or FLAC impulse response and adjust IR Level. Disable Cabinet if a downstream effect handles the speaker.

## Build and install

On an Apple Silicon Mac with Xcode Command Line Tools and CMake installed, close the DAW and run the following from the project directory.

```sh
bash scripts/build-sign-install-mac.sh
```

This builds and tests both formats, signs locally and installs into the current user's plug-in folders. Use `bash scripts/uninstall.sh` to remove them. The [build workflow](../../actions) also archives the two ad-hoc signed bundles on successful runs.

For portable DSP checks without JUCE run

```sh
cmake -S . -B build-dsp -DYODO_BUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-dsp
ctest --test-dir build-dsp --output-on-failure
```

See [DSP design](docs/DSP.md), [capture measurements](docs/NAM_CALIBRATION.md) and [third-party notices](THIRD_PARTY.md). Independent project, unaffiliated with Fender. No captures, third-party IRs or brand artwork are distributed.
