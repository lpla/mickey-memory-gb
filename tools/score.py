"""Compile the Spanish AdLib driver's changes into Game Boy register events.

cues.tsv is a sparse log at 120 Hz. The six rightmost columns are
(block << 10) | F-number, or zero during a rest. Key edges are separate
from pitch, so a staccato repeat and a pitch bend cannot be confused.
The two level columns preserve the carrier attenuation of the effects.
No recorded samples, external sound fonts or floating point on the GB.
"""
import csv
import math
from pathlib import Path
from typing import NamedTuple


class Frame(NamedTuple):
    attack: int
    rhythm: int
    level: tuple
    notes: tuple


def timeline(cue):
    rows = {}
    with Path("native/cues.tsv").open() as source:
        reader = csv.reader(source, delimiter="\t")
        next(reader)
        for row in reader:
            number, tick, attack, rhythm, a, b, *notes = map(int, row)
            if number != cue:
                continue
            if len(notes) != 6 or tick in rows or rhythm > 31 or bin(rhythm).count("1") > 4:
                raise ValueError(f"Bad event at {cue}/{tick}")
            rows[tick] = Frame(attack, rhythm, (a, b), tuple(notes))
    if 0 not in rows or any(rows[max(rows)].notes):
        raise ValueError(f"Missing start or end marker in cue {cue}")
    # Between changes only levels and pitch persist, never the key edges.
    for tick in range(max(rows)):
        if tick in rows:
            frame = rows[tick]
        yield frame
        frame = Frame(0, 0, frame.level, frame.notes)


def period(note, wave=False):
    """CH3 plays 32 steps per cycle. Pulse channels use eight longer steps."""
    if not note:
        return 0
    hz = (note & 1023) * 49716 / (1 << (20 - (note >> 10)))
    register = 2048 - round((65536 if wave else 131072) / hz)
    if not 0 < register < 2048:
        raise ValueError(f"Pitch {hz} Hz is outside the oscillator range")
    return register


def oscillator(partials):
    """One periodic shape from harmonic weights, packed high nibble first."""
    shape = [
        sum(a * math.sin(math.tau * (k + 1) * i / 32) for k, a in enumerate(partials))
        for i in range(32)
    ]
    peak = max(map(abs, shape))
    samples = [round(7.5 + 7.5 * y / peak) for y in shape]
    return bytes(16 * a + b for a, b in zip(samples[::2], samples[1::2]))


# A rounded triangle for sustained harmony. The shorter effects have the
# stronger second and fourth harmonics of the original FM instrument.
MUSIC_WAVE = oscillator([1, 0.12, -0.10, 0.03])
EFFECT_WAVE = oscillator([1, -0.64, 0.43, -0.32, 0.16, -0.07])


def music(frames, finale):
    """Keep the melody and lowest moving part continuous.

    The closing tune needs only three pitches. The title occasionally
    needs six. When the bass moves to another DOS voice, follow it.
    Rotate the remaining pitches on CH3 in three-tick slices. Start
    new parts first, then return to sustained ones without a key-on.
    """
    wheel = []
    left = pending = 0
    heard = set()
    previous = set()
    for frame in frames:
        notes = frame.notes
        live = {i for i, note in enumerate(notes) if note}
        attacks = {i for i in live if frame.attack & (1 << i)}
        ended = (previous - live) | (previous & attacks)
        if ended - heard:
            raise ValueError("A harmony ended before its first slice")
        heard -= ended
        previous = live
        lead = 0 if 0 in live else None
        bass = min(live - {0}, key=notes.__getitem__, default=None)
        chord = sorted(live - {lead, bass})
        if set(wheel) != set(chord) or attacks.intersection(chord):
            wheel = sorted(chord, key=lambda i: (i not in attacks, i))
            # Spread simultaneous entries across consecutive driver ticks
            # before settling into the slower three-tick chord rotation.
            pending = len(attacks.intersection(chord))
            left = 0
        elif wheel and not left:
            wheel.append(wheel.pop(0))
        if not left:
            left = 1 if pending > 1 else 3
            pending = max(0, pending - 1)
        if wheel:
            left -= 1
        harmony = wheel[0] if wheel else None
        channels = (lead, bass, harmony)
        heard.update(i for i in channels if i is not None)
        pitches = tuple(notes[i] if i is not None else 0 for i in channels)
        # Longer than the original GB envelope so the bass remains audible
        # through a held chord. The DOS finale has a louder lead.
        envelope = (0x76 if finale else 0x66, 0x66)
        start = tuple(i in attacks for i in channels)
        yield pitches, envelope, start, 2 if harmony is not None else 0, frame.rhythm
    if previous - heard:
        raise ValueError("The last chord was cut short")


def effects(frames, match):
    """The flip has two staggered sweeps. The match has three swells.

    CH3 plays the first operator pair. CH2 follows the second, including
    its slight detuning. Only a rebound in level begins a new envelope.
    The driver sometimes keys on *before* setting a nonzero frequency.
    """
    last = 0
    for frame in frames:
        first, second = frame.notes[:2]
        a, b = frame.level
        # NR32 selects full, half or quarter volume. Retain the fade
        # at the end of the glide instead of chopping off its tail.
        if not first or a >= 39:
            level = 0
        elif match:
            level = 1 + (a >= 7) + (a >= 15)
        else:
            level = 2 + (a >= 19)
        rebound = second and b < last
        last = b
        if b >= (18 if match else 24):
            second = 0
        yield (0, second, first), (0, 0x61 if match else 0x30), (False, rebound, False), level, 0


def score(cue):
    frames = list(timeline(cue))
    stream = list(music(frames, cue == 5) if cue >= 5 else effects(frames, cue == 3))
    # Articulate a new wave note with a brief reduction in the previous
    # one. Resetting the running wave channel can corrupt its RAM on DMG.
    previous = (0, 0, 0)
    old_level = 0
    output = bytearray()
    last_row = 0
    for tick, (notes, env, attack, level, drums) in enumerate(stream):
        if level and cue >= 5 and tick + 1 < len(stream) and stream[tick + 1][2][2]:
            level = 3
        flags = 0
        fields = bytearray()
        for i in range(2):
            note = notes[i]
            if note == previous[i] and not attack[i]:
                continue
            flags |= 1 << i
            f = period(note)
            # Effect glides update the period only. Preserve phase and
            # envelope on every step. $08 is zero volume with DAC power.
            start = not note or not previous[i] or attack[i] or cue >= 5
            fields.extend((f & 255, (f >> 8) | (128 if start else 0)))
            if start:
                fields.append(env[i] if note else 8)
        if notes[2] != previous[2] or level != old_level or attack[2]:
            flags |= 4
            f = period(notes[2], wave=True)
            fields.extend((f & 255, (f >> 8) | (level << 5)))
        if drums:
            flags |= 8
            fields.append(drums)
        if flags or not tick or tick - last_row == 255:
            output.extend((tick - last_row, flags))
            output.extend(fields)
            last_row = tick
        previous, old_level = notes, level
    # First byte is always zero (start immediately). Each event reads
    # the distance to the next event. A zero distance ends the cue.
    output.extend((len(stream) - last_row, 0, 0))
    return bytes(output[1:])


def table(banks, offsets):
    def array(name, data, kind="uint8_t"):
        return f"static const {kind} {name}[] = {{" + ", ".join(map(str, data)) + "};\n"

    return (
        array("cue_bank", banks)
        + array("cue_address", offsets, "uint16_t")
        + array("effect_wave", EFFECT_WAVE)
        + array("music_wave", MUSIC_WAVE)
    )


def compile_all():
    streams = [score(i) for i in range(7)]
    offsets = []
    data = bytearray()
    for stream in streams:
        offsets.append(0x4000 + 8902 + len(data))
        data.extend(stream)
    if 8902 + len(data) > 16384:
        raise ValueError("The score overflows bank 4")
    Path("build/score.bin").write_bytes(data)
    Path("build/score.h").write_text(table([4] * 7, offsets))


if __name__ == "__main__":
    compile_all()
