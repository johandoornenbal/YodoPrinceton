# Signal path

The native C++ amp runs at 4× with a 16-sample filter delay. Input trim and optional bass tightening precede a biased triode approximation. Tone shaping, the measured volume taper and recovery saturation feed a simplified cathodyne and push-pull stage with envelope-driven supply sag. The two older voices share a resonant, scooped EQ with different drive and headroom curves. This is a behavioral design. No model weights run in the plug-in.

## Spring

The reference design is a Type 4 long-decay, two-spring tank. Each path has its own travel time, 36 dispersive allpass sections, frequency-dependent loss and four scattering sections. The two ends couple through a rotation with sign reversal. The pickup taps the first transit halfway along each round trip. The high-pass driver and band-limited return keep low notes from overwhelming the springs.

Before takes the driven preamp send and interpolates the return back into the oversampled power stage. After has its own tank behind the speaker so routing changes let old reflections die away. This second route is an effect option. Both channels use slightly different lengths for stereo width. Spring at zero removes the wet return.

At 48 kHz a unit impulse into the left tank first exceeded 0.0001 at 32.6 ms. Reverse-integrated energy reached −60 dB after 3.38, 2.93 and 2.10 seconds in bands centered on 500, 1500 and 3500 Hz respectively (third-order Butterworth bandpass, 0.8–1.2 times center). The automated tests check onset, tail energy and reset across 44.1–192 kHz. These numbers characterize the simulation. No isolated hardware spring response was supplied.

## Cabinets and room

The 10-inch path combines a low-mid dip with peaks around 2.7 and 4.9 kHz and a steep roll-off. The 12-inch path has a lower bass resonance and gentler presence. Both filters stay warm while the speaker selection crossfades. A loaded IR replaces the built-in response. Cabinet bypass removes both. The independent Airwindows bank follows amp output and has its own mix per algorithm.
