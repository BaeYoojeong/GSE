"""Author the original Gemdoka prototype soundtrack. Offline only; never run by the game/build.

Requires Python 3 + NumPy. Output: Assets/Audio/{Music,Sfx}/*.wav and MANIFEST.json.
No sampled recordings, downloaded audio, or existing melodies are used.
"""
from pathlib import Path
import argparse
import hashlib
import json
import math
import wave

import numpy as np

RATE = 24000
MAJOR = (0, 2, 4, 5, 7, 9, 11)
MINOR = (0, 2, 3, 5, 7, 8, 10)
DORIAN = (0, 2, 3, 5, 7, 9, 10)
HARMONIC = (0, 2, 3, 5, 7, 8, 11)
LYDIAN = (0, 2, 4, 6, 7, 9, 11)
MIXOLYDIAN = (0, 2, 4, 5, 7, 9, 10)

# file, Korean title, root MIDI, scale, BPM, beats/bar, lead, eight-note motif, bass/drum identity
TRACKS = [
    ('title', '반짝이는 첫 약속', 62, MAJOR, 82, 4, 'bell', (0, 2, 4, 6, 4, 2, 1, 4), 'gentle'),
    ('field', '마법소녀의 먼 길', 57, DORIAN, 96, 4, 'flute', (0, 4, 2, 1, 5, 4, 6, 2), 'gentle'),
    ('town', '은방울이 쉬어 가는 곳', 55, MAJOR, 104, 3, 'pluck', (2, 4, 1, 3, 5, 4, 2, 0), 'town'),
    ('boss_00_star_lion', '별갈기의 추격', 52, MINOR, 144, 4, 'brass', (0, 0, 4, 2, 6, 4, 1, 2), 'gallop'),
    ('boss_01_rose_queen', '가시 왕좌의 왈츠', 57, HARMONIC, 132, 3, 'pluck', (0, 6, 4, 5, 3, 4, 2, 1), 'waltz'),
    ('boss_02_tide_serpent', '월류의 소용돌이', 50, DORIAN, 116, 4, 'marimba', (0, 2, 5, 4, 1, 3, 6, 4), 'tide'),
    ('boss_03_forest_stag', '깨어나는 고목', 55, DORIAN, 108, 4, 'flute', (0, 3, 2, 5, 4, 1, 4, 0), 'forest'),
    ('boss_04_sanctuary_guardian', '균열 속의 성휘', 62, MAJOR, 120, 4, 'bell', (0, 4, 6, 5, 2, 4, 1, 6), 'sacred'),
    ('boss_05_amethyst_golem', '수정 심장의 맥박', 48, MINOR, 96, 4, 'brass', (0, 2, 0, 5, 4, 1, 3, 0), 'heavy'),
    ('boss_06_meadow_gryphon', '천둥날개의 비상', 52, MINOR, 156, 4, 'pulse', (0, 4, 2, 6, 5, 3, 4, 7), 'storm'),
    ('boss_07_frost_moth', '서리꽃의 원무', 53, MINOR, 128, 4, 'bell', (6, 4, 2, 5, 3, 1, 4, 0), 'frost'),
    ('boss_08_lunar_turtle', '달등껍질의 공명', 58, MAJOR, 100, 4, 'marimba', (0, 2, 4, 1, 3, 5, 2, 4), 'heavy'),
    ('boss_09_sun_scorpion', '붉은 모래의 기습', 48, HARMONIC, 140, 4, 'pluck', (0, 1, 4, 3, 6, 5, 1, 4), 'sand'),
    ('boss_10_wind_owl', '회오리 둥지의 춤', 55, LYDIAN, 148, 4, 'flute', (0, 3, 6, 4, 2, 5, 7, 4), 'wind'),
    ('boss_11_dawn_dragon', '여명을 가르는 숨결', 50, MIXOLYDIAN, 136, 4, 'brass', (0, 4, 5, 7, 6, 4, 2, 5), 'dawn'),
]


def midi(root, scale, degree, octave=0):
    return root + scale[degree % 7] + 12 * (degree // 7 + octave)


def voice(pitch, seconds, patch, velocity=1):
    size = max(2, round(seconds * RATE))
    t = np.arange(size, dtype=np.float64) / RATE
    frequency = 440 * 2 ** ((pitch - 69) / 12)
    phase = 2 * np.pi * frequency * t
    if patch in ('bell', 'marimba'):
        decay = 4.5 if patch == 'bell' else 7.0
        signal = (np.sin(phase) * np.exp(-decay * t) +
                  .28 * np.sin(phase * 2.76) * np.exp(-13 * t) +
                  .11 * np.sin(phase * 4.08) * np.exp(-20 * t))
    elif patch == 'pad':
        signal = (np.sin(phase) + .22 * np.sin(phase * 2) + .10 * np.sin(phase * 3))
        signal *= np.minimum(t / .20, 1) * .72
    elif patch == 'bass':
        signal = (np.sin(phase) + .20 * np.sin(2 * phase)) * np.exp(-2.2 * t)
    elif patch == 'pluck':
        signal = sum(np.sin(phase * harmonic) / harmonic ** 1.6
                     for harmonic in range(1, 8) if frequency * harmonic < RATE * .43)
        signal *= np.exp(-5.0 * t)
    elif patch in ('brass', 'pulse'):
        harmonics = range(1, 8) if patch == 'brass' else (1, 3, 5, 7)
        signal = sum(np.sin(phase * harmonic) / harmonic ** 1.4
                     for harmonic in harmonics if frequency * harmonic < RATE * .43)
        signal *= (.82 + .18 * np.sin(np.minimum(t * 20, np.pi / 2))) * np.exp(-1.2 * t)
    else:
        signal = (np.sin(phase + .018 * np.sin(t * 2 * np.pi * 5)) +
                  .13 * np.sin(phase * 2) + .04 * np.sin(phase * 3)) * np.exp(-1.4 * t)
    attack = .008 if patch != 'pad' else .02
    release = min(.13 if patch == 'pad' else .055, seconds / 3)
    envelope = np.minimum(t / attack, 1) * np.minimum((seconds - t) / release, 1)
    return (signal * envelope * velocity).astype(np.float32)


def place(mix, signal, start, pan=0, circular=True):
    index = round(start * RATE)
    gains = (math.sqrt((1 - pan) / 2), math.sqrt((1 + pan) / 2))
    for channel, gain in enumerate(gains):
        offset = 0
        while offset < len(signal):
            at = (index + offset) % len(mix) if circular else index + offset
            if at >= len(mix):
                break
            count = min(len(signal) - offset, len(mix) - at)
            mix[at:at + count, channel] += signal[offset:offset + count] * gain
            offset += count


def drum(kind, rng):
    length = .24 if kind == 'kick' else .16 if kind == 'snare' else .07
    t = np.arange(round(length * RATE)) / RATE
    if kind == 'kick':
        signal = np.sin(2 * np.pi * (48 * t + 7 * (1 - np.exp(-35 * t)))) * np.exp(-18 * t)
    else:
        noise = rng.uniform(-1, 1, len(t))
        if kind == 'hat':
            noise = np.diff(noise, prepend=0) * .45
        else:
            noise = .6 * noise + .25 * np.sin(2 * np.pi * 170 * t)
        signal = noise * np.exp(-t * (55 if kind == 'hat' else 26))
    signal *= np.minimum(t / .002, 1) * np.minimum((length - t) / .008, 1)
    return signal.astype(np.float32)


def song(spec, number):
    name, title, root, scale, bpm, meter, lead, motif, style = spec
    beat = 60 / bpm
    bars = 16
    mix = np.zeros((round(bars * meter * beat * RATE), 2), dtype=np.float32)
    rng = np.random.default_rng(7001 + number)
    calm = style in ('gentle', 'town')
    progression = (0, 5, 3, 4, 0, 2, 5, 4) if scale in (MAJOR, LYDIAN, MIXOLYDIAN) else (0, 5, 3, 6, 0, 2, 5, 4)
    for bar in range(bars):
        chord = progression[bar % len(progression)]
        start = bar * meter * beat
        # Slow harmonic bed, with a different voicing in the second eight-bar phrase.
        for degree, pan in zip((chord, chord + 2, chord + 4), (-.65, .12, .65)):
            place(mix, voice(midi(root, scale, degree, -1), meter * beat + .28, 'pad', .065 if calm else .085), start, pan)
        bass_pattern = (0, 1.5, 2, 3.5) if style in ('tide', 'wind', 'sand') else tuple(range(meter))
        for tick in bass_pattern:
            if tick >= meter:
                continue
            degree = chord + (4 if int(tick) % 2 else 0)
            place(mix, voice(midi(root, scale, degree, -2), beat * .85, 'bass', .17 if calm else .24), start + tick * beat, -.08)
        # Melody is authored as scale-degree motifs with answer phrases, rests and octave changes.
        for step in range(meter * 2):
            if (bar + step + number) % (7 if calm else 9) == 0:
                continue
            degree = motif[(step + bar % 4 * 2) % len(motif)]
            degree += (2 if bar % 8 in (4, 5) else 0) + (7 if bar >= 12 and step % 3 == 0 else 0)
            duration = beat * (.85 if step % 3 == 0 else .46)
            place(mix, voice(midi(root, scale, degree, 1), duration, lead, .17 if calm else .19),
                  start + step * beat / 2, .15 + .13 * math.sin(bar))
        arp_patch = 'bell' if lead != 'bell' else 'pluck'
        arp_steps = meter * (2 if calm or style == 'heavy' else 4)
        for step in range(arp_steps):
            degree = chord + (0, 2, 4, 6)[(step + bar) % 4]
            place(mix, voice(midi(root, scale, degree, 0), beat * .46, arp_patch, .06 if calm else .085),
                  start + meter * beat * step / arp_steps, -.50 if step % 2 else .50)
        if name != 'title':
            kick_beats = (0, 2) if meter == 4 else (0,)
            if style in ('gallop', 'storm'):
                kick_beats = (0, 1.5, 2, 2.75, 3.5)
            elif style == 'sand':
                kick_beats = (0, .75, 2.5, 3.25)
            elif style == 'heavy':
                kick_beats = (0, 2.5)
            for tick in kick_beats:
                place(mix, drum('kick', rng) * (.10 if calm else .19), start + tick * beat)
            for tick in ((1, 3) if meter == 4 else (2,)):
                place(mix, drum('snare', rng) * (.027 if calm else .07), start + tick * beat, .14)
            for step in range(meter * 2):
                place(mix, drum('hat', rng) * (.022 if calm else .040), start + (step + .5) * beat / 2, -.35)
    # Circular, pre-rendered stereo echoes remain cheap at runtime and wrap across the loop boundary.
    dry = mix.copy()
    for seconds, gain in ((.127, .13), (.231, .09), (.377, .055)):
        mix += np.roll(dry[:, ::-1], round(seconds * RATE), axis=0) * gain
    return mix, dict(title=title, bpm=bpm, meter=meter, bars=bars, lead=lead, style=style, loop=True)


def effect(name):
    notes, patch = {
        'click': ((86, 93), 'pluck'), 'confirm': ((74, 81, 86), 'bell'),
        'open': ((69, 76, 81), 'marimba'), 'close': ((81, 76, 69), 'marimba'),
        'purchase': ((81, 86, 93, 98), 'bell'), 'error': ((55, 54), 'flute'),
        'victory': ((74, 78, 81, 86, 90, 93, 98), 'brass'),
        'defeat': ((69, 65, 62, 57), 'bell'),
    }[name]
    interval = .035 if name == 'click' else .12 if name not in ('victory', 'defeat') else .22
    tail = .12 if name == 'click' else .35 if name != 'victory' else .9
    mix = np.zeros((round((len(notes) * interval + tail) * RATE), 2), dtype=np.float32)
    for i, pitch in enumerate(notes):
        place(mix, voice(pitch, tail + interval, patch, .42), interval * i, (i % 3 - 1) * .12, False)
    return mix


def write(path, samples, loop):
    samples -= samples.mean(axis=0)
    # A tiny endpoint envelope guarantees zero-valued loop and one-shot boundaries.
    edge = min(round(RATE * .004), len(samples) // 3)
    samples[:edge] *= np.linspace(0, 1, edge, dtype=np.float32)[:, None]
    samples[-edge:] *= np.linspace(1, 0, edge, dtype=np.float32)[:, None]
    samples *= (.72 if loop else .60) / max(float(np.max(np.abs(samples))), .00001)
    pcm = np.rint(samples * 32767).astype('<i2')
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), 'wb') as output:
        output.setnchannels(2)
        output.setsampwidth(2)
        output.setframerate(RATE)
        output.writeframes(pcm.tobytes())
    return dict(file=path.name, seconds=round(len(samples) / RATE, 5), frames=len(samples),
                peak=round(float(np.max(np.abs(samples))), 5),
                rms=round(float(np.sqrt(np.mean(samples ** 2))), 5),
                sha256=hashlib.sha256(path.read_bytes()).hexdigest(), loop=loop)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--output', type=Path, default=Path(__file__).resolve().parents[1] / 'Assets' / 'Audio')
    args = parser.parse_args()
    root = args.output.resolve()
    entries = []
    for index, spec in enumerate(TRACKS):
        mix, description = song(spec, index)
        path = root / 'Music' / (spec[0] + '.wav')
        entry = write(path, mix, True)
        entry.update(description)
        entry['file'] = path.relative_to(root).as_posix()
        entry['boss_town'] = index - 3 if index >= 3 else None
        entries.append(entry)
        print(entry['file'], entry['seconds'], flush=True)
    for name in ('click', 'confirm', 'open', 'close', 'purchase', 'error', 'victory', 'defeat'):
        path = root / 'Sfx' / (name + '.wav')
        entry = write(path, effect(name), False)
        entry['file'] = path.relative_to(root).as_posix()
        entries.append(entry)
    manifest = dict(schema='GEMDOKA_ORIGINAL_AUDIO_V1', authored='2026-11-30', sample_rate=RATE,
                    channels=2, bits=16, source='Tools/generate_audio.py; deterministic original synthesis',
                    rights='Original project-authored instrument synthesis and musical motifs. No third-party audio.',
                    entries=entries)
    (root / 'MANIFEST.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(dict(wav_files=len(entries), total_bytes=sum(p.stat().st_size for p in root.rglob('*.wav')))))


if __name__ == '__main__':
    main()
