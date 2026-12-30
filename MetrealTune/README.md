# Metreal Tune
Derleme: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` ve `cmake --build build --config Release`.
Windows VST3 konumu: `C:\Program Files\Common Files\VST3`.

## Doğrulama
- `pluginval --strictness-level 8 "Metreal Tune.vst3"`
- macOS: `auval -v aufx Mtun Mtrl`

## DSP test notları
- PitchDetector: 220 Hz sinüs -> 220 Hz ±0.5; sessizlik -> 0.
- ScaleEngine: mask(1,0) = 0xAB5; nearest(61.2, C majör) = 62.
- PitchShifter: voiced=false iken çıkış = girişin `latency` kadar gecikmiş hali.

## Kontroller
Göstergeler ve Pitch Reference sürüklenir. Menü (üç çizgi): HQ, formant, MIDI, ses aralığı, tracking, oktav, detune.
Speed: +10 anında (hard tune), -10 yaklaşık 200 ms.
