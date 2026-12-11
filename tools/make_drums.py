"""Synthesizes HyperFlux's 808-style drum sounds and writes them as firmware sample arrays.

Writes src/assets/drums.h   signed 8-bit arrays at 22050 Hz + DRUMS[ROWS][SOUND_ALTS]
       assets_src/drums-preview.wav   every sound in order, then 2 bars of the Hip-Hop preset
                                       (8-bit quantized, so it sounds like the board will)

Plain Python only (no numpy), so it runs anywhere. Same output every run (fixed noise seed).

Run from the hyperflux-cyd code folder:  python tools/make_drums.py
"""
import math
import random
import struct
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT_H = ROOT / "src" / "assets" / "drums.h"
OUT_WAV = ROOT / "assets_src" / "drums-preview.wav"

RATE = 22050      # must match SAMPLE_RATE in src/board.h
PEAK = 0.89       # about -1 dB
rng = random.Random(808)


def n_samples(seconds):
    return int(seconds * RATE)


def noise(n):
    return [rng.uniform(-1.0, 1.0) for _ in range(n)]


def highpass(x, passes=1):
    """Crude high-pass: first difference, repeated. Brightens noise for hats and claps."""
    for _ in range(passes):
        x = [x[0]] + [x[i] - x[i - 1] for i in range(1, len(x))]
    return x


def lowpass(x, a):
    """One-pole low-pass, a in (0, 1]: smaller = darker."""
    y, out = 0.0, []
    for v in x:
        y += a * (v - y)
        out.append(y)
    return out


def env(n, tau, attack=0.0):
    """Exponential decay with time constant tau (s), optional linear attack (s)."""
    na = n_samples(attack)
    out = []
    for i in range(n):
        t = i / RATE
        a = (i / na) if na and i < na else 1.0
        out.append(a * math.exp(-t / tau))
    return out


def fade_tail(x, seconds=0.01):
    """Short fade at the end so a sound never stops with a click."""
    nf = min(len(x), n_samples(seconds))
    for i in range(nf):
        x[len(x) - nf + i] *= 1.0 - (i + 1) / nf
    return x


def sweep_sine(n, f_start, f_end, pitch_tau):
    """Sine whose pitch falls exponentially from f_start to f_end (the 808 kick 'boom')."""
    phase, out = 0.0, []
    for i in range(n):
        t = i / RATE
        f = f_end + (f_start - f_end) * math.exp(-t / pitch_tau)
        phase += 2 * math.pi * f / RATE
        out.append(math.sin(phase))
    return out


def square(n, f):
    return [1.0 if math.sin(2 * math.pi * f * i / RATE) >= 0 else -1.0 for i in range(n)]


def mul(a, b):
    return [x * y for x, y in zip(a, b)]


def mix(*parts):
    """Weighted sum of (gain, signal) pairs, padded to the longest."""
    n = max(len(s) for _, s in parts)
    out = [0.0] * n
    for g, s in parts:
        for i, v in enumerate(s):
            out[i] += g * v
    return out


def drive(x, amount):
    """Soft saturation: adds harmonics so low drums are audible on a small speaker."""
    k = math.tanh(amount)
    return [math.tanh(amount * v) / k for v in x]


def normalize(x):
    peak = max(abs(v) for v in x) or 1.0
    return [v * PEAK / peak for v in x]


# ---------------- the sounds ----------------

def kick():  # deep 808: long boom, mild drive
    n = n_samples(0.45)
    body = mul(sweep_sine(n, 160, 52, 0.035), env(n, 0.20))
    click = mul(highpass(noise(n_samples(0.004))), env(n_samples(0.004), 0.001))
    return fade_tail(drive(mix((1.0, body), (0.3, click)), 1.8))


def punchy_kick():  # tighter, harder, more drive
    n = n_samples(0.28)
    body = mul(sweep_sine(n, 230, 62, 0.022), env(n, 0.10))
    click = mul(highpass(noise(n_samples(0.006))), env(n_samples(0.006), 0.0015))
    return fade_tail(drive(mix((1.0, body), (0.45, click)), 3.0))


def snare():  # two detuned tones + bright noise
    n = n_samples(0.28)
    tone = mul(mix((1.0, sweep_sine(n, 240, 185, 0.02)), (0.5, sweep_sine(n, 400, 330, 0.02))), env(n, 0.05))
    snap = mul(lowpass(highpass(noise(n), 1), 0.6), env(n, 0.09))
    return fade_tail(mix((0.55, tone), (1.0, snap)))


def rim():  # short wooden click
    n = n_samples(0.07)
    t = mix((1.0, sweep_sine(n, 1750, 1700, 0.01)), (0.7, sweep_sine(n, 830, 820, 0.01)))
    return fade_tail(mul(t, env(n, 0.012)), 0.005)


def metal(n):
    """The 808 cymbal trick: six detuned square waves, high-passed into a metallic hiss."""
    freqs = [205.3, 304.4, 369.6, 522.7, 540.0, 800.0]
    m = mix(*[(1.0, square(n, f * 2.0)) for f in freqs])
    return highpass(m, 2)


def closed_hat():
    n = n_samples(0.07)
    s = mix((0.6, metal(n)), (0.5, highpass(noise(n), 2)))
    return fade_tail(mul(s, env(n, 0.018)), 0.005)


def open_hat():
    n = n_samples(0.42)
    s = mix((0.6, metal(n)), (0.5, highpass(noise(n), 2)))
    return fade_tail(mul(s, env(n, 0.13)))


def clap():  # three quick bursts, then a short tail
    n = n_samples(0.28)
    src = lowpass(highpass(noise(n), 1), 0.7)
    shape = [0.0] * n
    for start in (0.0, 0.011, 0.022):
        s0 = n_samples(start)
        for i in range(s0, min(n, s0 + n_samples(0.012))):
            shape[i] = max(shape[i], math.exp(-(i - s0) / RATE / 0.004))
    s0 = n_samples(0.033)
    for i in range(s0, n):
        shape[i] = max(shape[i], 0.8 * math.exp(-(i - s0) / RATE / 0.06))
    return fade_tail(mul(src, shape))


def cowbell():  # two square waves (the classic 808 pair), slightly darkened
    n = n_samples(0.32)
    s = lowpass(mix((1.0, square(n, 540)), (0.8, square(n, 800))), 0.5)
    e = mix((0.6, env(n, 0.015)), (0.4, env(n, 0.10)))
    return fade_tail(mul(s, e))


# Row order matches the firmware: kick, snare, closed hat, clap; alternate sound second.
SOUNDS = [
    [("KICK", kick), ("KICK_PUNCHY", punchy_kick)],
    [("SNARE", snare), ("RIM", rim)],
    [("HAT_CLOSED", closed_hat), ("HAT_OPEN", open_hat)],
    [("CLAP", clap), ("COWBELL", cowbell)],
]


def to_int8(x):
    return [max(-128, min(127, round(v * 127))) for v in x]


def write_header(rendered):
    lines = [
        "// Generated by tools/make_drums.py - do not edit by hand.",
        f"// 808-style drums, signed 8-bit PCM at {RATE} Hz (must match SAMPLE_RATE in board.h).",
        "#pragma once",
        "#include <stdint.h>",
        "",
        '#include "mixer.h"',
        '#include "pattern.h"',
        "",
    ]
    for row in rendered:
        for name, data in row:
            lines.append(f"const int8_t DRUM_{name}[{len(data)}] = {{")
            for i in range(0, len(data), 24):
                lines.append("  " + ", ".join(str(v) for v in data[i:i + 24]) + ",")
            lines.append("};")
            lines.append("")
    lines.append("const Sample DRUMS[ROWS][SOUND_ALTS] = {")
    for row in rendered:
        cells = ", ".join(f"{{DRUM_{name}, {len(data)}}}" for name, data in row)
        lines.append(f"    {{{cells}}},")
    lines.append("};")
    OUT_H.parent.mkdir(parents=True, exist_ok=True)
    OUT_H.write_text("\n".join(lines) + "\n")


def write_preview(rendered):
    out = []
    gap = [0] * n_samples(0.25)
    for row in rendered:
        for _, data in row:
            out += [v * 256 for v in data] + gap
    out += [0] * n_samples(0.5)
    # 2 bars of the Hip-Hop preset at 90 BPM, light swing (same as lib/core/presets.cpp).
    pattern = ["x..x....x.x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", "............x..."]
    step = RATE * 60 / 90 / 4
    bar_len = int(step * 16)
    loop = [0] * (bar_len * 2 + RATE)
    for bar in range(2):
        for s in range(16):
            start = bar * bar_len + int(s * step + (0.05 * 2 * step if s % 2 else 0))
            for row in range(4):
                if pattern[row][s] == "x":
                    for i, v in enumerate(rendered[row][0][1]):
                        loop[start + i] += v * 256
    out += [max(-32768, min(32767, v)) for v in loop]
    with wave.open(str(OUT_WAV), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", v) for v in out))


def main():
    rendered, total = [], 0
    for row in SOUNDS:
        r = []
        for name, fn in row:
            data = to_int8(normalize(fn()))
            r.append((name, data))
            total += len(data)
            print(f"{name:12s} {len(data) / RATE * 1000:5.0f} ms  {len(data):6d} bytes")
        rendered.append(r)
    write_header(rendered)
    write_preview(rendered)
    print(f"total {total} bytes -> src/assets/drums.h; preview -> assets_src/drums-preview.wav")


if __name__ == "__main__":
    main()
