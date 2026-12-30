#!/bin/sh
# Tests that only need a C compiler and Python. With --emulator also compares the examples on
# the emulated Atari (needs "tools/accel setup emulator").
# After an intended change of picture or sound: tests/run.sh --update
set -eu
cd "$(dirname "$0")/.."
T=build/tests
rm -rf "$T"
mkdir -p "$T"
CC=${CC:-cc}
FLAGS="-std=gnu11 -O1 -g -Wall -Wextra -Werror -Wno-missing-field-initializers -fsanitize=address,undefined -Icore -Ilib -Ihost"
MOVES="10:F:3,40:R:30,100:L:60,200:R:50,300:L:30,420:UF:20,500:DR:60"
SKY="40:S:5,120:R:28,146:RF:4,176:E:4,190:R:17,212:F:5,250:DF:5,285:O:3,310:RF:5"

# each job writes its output to a log; they do not depend on each other
job() {
    name=$1; shift
    ( if "$@" > "$T/$name.log" 2>&1; then echo ok > "$T/$name.status"; else echo FAILED > "$T/$name.status"; fi ) &
}
unit() { $CC $FLAGS -o $T/unit tests/test_lib.c lib/*.c -lm && $T/unit; }
hash() { $CC $FLAGS -o $T/hash_$1 tests/hash.c lib/*.c examples/$1/*.c -lm && $T/hash_$1 "$MOVES" > $T/$1.hash; }
tutorial() {                    # every complete listing ("// step N...") must run
    python3 - docs/tutorial.md $T/tutorial <<'PY' || return 1
import re, sys
from pathlib import Path
blocks = re.findall(r'^```c\n(// step (\d+).*?)^```', Path(sys.argv[1]).read_text(), re.M | re.S)
assert blocks, 'the tutorial has no listings'
for code, n in blocks:
    d = Path(sys.argv[2]) / f'step{n}'
    d.mkdir(parents=True, exist_ok=True)
    (d / 'main.c').write_text(code)
PY
    for step in $T/tutorial/*/; do tools/accel shot "$step" -i "$MOVES" -f 600 || return 1; done
}
manual() {                      # docs/manual.html is up to date
    if ! command -v pandoc > /dev/null; then echo "no pandoc: skipped"; return 0; fi
    tools/build_manual.py $T/manual.html && cmp $T/manual.html docs/manual.html || { echo "run tools/build_manual.py"; return 1; }
}
movie() {                       # convert a movie and compare every picture
    $CC $FLAGS -o $T/encode tools/video/encode.c -lm && $CC $FLAGS -o $T/make_movie tests/test_video.c examples/video/clip.c lib/*.c -lm &&
    $T/make_movie make $T/movie.gray $T/movie.pcm && $T/encode $T/movie.gray $T/movie.pcm $T/clip.c &&
    $CC $FLAGS -o $T/play_movie tests/test_video.c $T/clip.c lib/*.c -lm && $T/play_movie play
}
sound() {                       # .wav files of every kind become a header that compiles
    python3 - $T <<'PY' || return 1
import math, sys, wave
for name, ch, size, hz in (('8bit', 1, 1, 11025), ('two', 2, 2, 44100), ('deep', 1, 3, 4000)):
    with wave.open(f'{sys.argv[1]}/{name}.wav', 'wb') as w:
        w.setnchannels(ch); w.setsampwidth(size); w.setframerate(hz)
        for i in range(hz // 4):
            v = int(math.sin(i * 440 * 2 * math.pi / hz) * 0.5 * (1 << 8 * size - 1))
            w.writeframes((bytes([v + 128]) if size == 1 else v.to_bytes(size, 'little', signed=True)) * ch)
PY
    tools/accel sound $T/8bit.wav $T/two.wav $T/deep.wav -o $T/sounds.h &&
    printf '#include "sounds.h"\nint main(void) { return !(s_8bit.length == 1962 && two.length == 1962 && deep.length == 1962 && sizeof two_data == 981); }\n' > $T/sounds.c &&
    $CC $FLAGS -I$T -o $T/sounds $T/sounds.c && $T/sounds
}
new_game() { tools/accel new "$T/my game" && tools/accel shot "$T/my game" -f 30; }

job unit unit
job hello hash hello
job catch hash catch
job video hash video
job movie movie
job sky_clash tools/accel shot examples/sky_clash -i "$SKY" -f 700
job accelerando tools/accel shot examples/accelerando -f 11000     # all the parts, to the end of the credits
job features tools/accel shot tests/features -f 779
job sound sound
job tutorial tutorial
job new new_game
job manual manual
wait
if [ "${1:-}" = --emulator ]; then
    job emu_hello tools/accel check examples/hello -s 10 -i "$MOVES"
    job emu_catch tools/accel check examples/catch -s 10 -i "$MOVES"
    job emu_sky tools/accel check examples/sky_clash -s 10 -i "$SKY"
    job emu_video tools/accel check examples/video -s 21
    job emu_features tools/accel check tests/features -s 13
    job emu_accelerando tools/accel check examples/accelerando -s 190
    wait
fi

[ "${1:-}" = --update ] && cat $T/*.hash > tests/golden.txt
if cat $T/*.hash | cmp -s - tests/golden.txt; then echo ok > $T/golden.status
else echo FAILED > $T/golden.status; cat $T/*.hash | diff tests/golden.txt - > $T/golden.log || true; fi

bad=0
for s in "$T"/*.status; do
    n=$(basename "$s" .status)
    printf '%-16s %s\n' "$n" "$(cat "$s")"
    if [ "$(cat "$s")" != ok ]; then bad=1; cat "$T/$n.log"; fi
done
exit $bad
