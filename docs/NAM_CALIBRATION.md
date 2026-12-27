# Princeton measurements

NAM Core (98e6836) rendered the supplied local captures at full width, 48 kHz. Each dry amp comparison used 100, 220, 440, 880, 1760 and 3520 Hz sine probes at −32, −20 and −12 dBFS peak. The analytic model used Input and Output at unity, Master 4.5, Spring off and Cabinet off.

Mean absolute fundamental-level difference over 378 calibration points was approximately 0.77 dB. The fourteen ’68 Custom files (seven settings, two training versions) averaged 0.65 dB. The other references were six ’64 settings with Volume 4/7/10, Bass 5 and Treble 4/7, plus the ’62 balanced-drive file mapped to Volume 6, Bass and Treble 5. These are in-sample level comparisons. Harmonics, transients and playing feel can differ, particularly at high drive.

Cabinet comparisons used a separate 19-tone sweep from 60 Hz to 8 kHz at −36 dBFS, normalized at 440 Hz. The Jensen P10R bright and dirty captures informed the 10-inch voicing. Stapleton EDGE informed the 12-inch voicing. These are combined amplifier and speaker responses, so the speaker curves are approximations. Pedal captures were excluded.

## Repeat a comparison

Build amp_render and the external [NAM Core](https://github.com/sdatkinson/NeuralAmpModelerCore) render tool. Install tools/requirements.txt into a Python environment. For example, run

```sh
python3 tools/compare_capture.py --model "/path/to/main-clean.nam" \
  --nam-render /path/to/render --amp-render build/amp_render \
  --preset main --cabinet off --output measurements/main.json
```

The report includes harmonic levels and a weighted error that also scores harmonics. For the fundamental-only metric average the absolute differences between matching fundamental_dbfs entries in reference and candidate. Use --help for the other settings. Keep reference files and generated reports local.
