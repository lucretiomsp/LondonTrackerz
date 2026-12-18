
"demo source: a drum loop, swap in any UnitGenerator"
src :=  (PhLoopSpeedLevel new  pathToFolder: '/Users/domenicocipriani/Documents/Pharo/images/Pharo 14.0 - JUGGLER/TurboSamples/breaks' ).

"how hard you push into the compressor, 1 = off"
squash := PhHSlider new label: 'Squash' values: #(4 1 16 0.1).

"ratio / threshold / attack / release (seconds)"
comp := PhCompressorMono new.
comp input: src * squash.
comp ratio: 12; threshold: -16; attack: 0.3; release: 0.145.

"brickwall-ish squashing limiter, then a safety hard clip"
lim := PhLimiter1176Mono new.
lim input: comp.

dsp := (comp => Hardclip new) stereo asDsp.
dsp init.
dsp start.
dsp stop.
dsp displayUI.

