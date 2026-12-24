#!/usr/bin/env python3
"""Lists the notes of a MIDI file for encode.c: midi.py <file.mid> <notes.txt>

One line per note: start and end in seconds, MIDI pitch, velocity and part
(0 = the part that plays the bass, 1 = the others, 9 = drums)."""
import sys
from pathlib import Path


def read_midi(data):
    if data[:4] != b'MThd' or data[12] & 0x80:
        sys.exit('midi.py: not a MIDI file that I can read')
    division = int.from_bytes(data[12:14], 'big')
    events, pos = [], 8 + int.from_bytes(data[4:8], 'big')
    track = 0
    while pos + 8 <= len(data):
        kind, end = data[pos:pos + 4], pos + 8 + int.from_bytes(data[pos + 4:pos + 8], 'big')
        pos += 8
        if kind != b'MTrk':
            pos = end
            continue

        def number():
            nonlocal pos
            v = 0
            while True:
                b = data[pos]
                pos += 1
                v = v << 7 | b & 0x7F
                if b < 0x80:
                    return v
        tick = status = 0
        while pos < end:
            tick += number()
            if data[pos] >= 0x80:
                status = data[pos]
                pos += 1
            if status == 0xFF:
                meta = data[pos]
                pos += 1
                size = number()
                if meta == 0x51:
                    events.append((tick, 0, None, int.from_bytes(data[pos:pos + size], 'big')))
                pos += size
            elif status >= 0xF0:
                pos += number()
            else:
                what, channel = status >> 4, status & 15
                a = data[pos]
                b = 0 if what in (12, 13) else data[pos + 1]
                pos += 1 if what in (12, 13) else 2
                if what in (8, 9):
                    on = what == 9 and b > 0
                    events.append((tick, 2 if on else 1, (track, channel, a), b))
        pos = end
        track += 1
    events.sort(key=lambda e: e[:2])                       # tempo, then note off, then note on
    seconds, last, tempo, held, notes = 0.0, 0, 500000, {}, []
    for tick, order, key, value in events:
        seconds += (tick - last) * tempo / division / 1e6
        last = tick
        if order == 0:
            tempo = value
        elif order == 2:
            held.setdefault(key, []).append((seconds, value))
        elif held.get(key):
            start, velocity = held[key].pop(0)
            notes.append((start, seconds, key, velocity))
    return sorted(notes)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    notes = read_midi(Path(sys.argv[1]).read_bytes())
    pitches = {}
    for _, _, (track, channel, pitch), _ in notes:
        if channel != 9:
            pitches.setdefault((track, channel), []).append(pitch)
    if not pitches:
        sys.exit('midi.py: the file has no notes')
    # the lowest part that plays through a good part of the song
    most = max(map(len, pitches.values()))
    bass = min((p for p in pitches if len(pitches[p]) > most / 5), key=lambda p: sum(pitches[p]) / len(pitches[p]))
    with open(sys.argv[2], 'w') as f:
        for start, end, (track, channel, pitch), velocity in notes:
            part = 9 if channel == 9 else 0 if (track, channel) == bass else 1
            f.write(f'{start:.4f} {end:.4f} {pitch} {velocity} {part}\n')


if __name__ == '__main__':
    main()
