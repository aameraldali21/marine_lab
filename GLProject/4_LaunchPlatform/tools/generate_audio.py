"""
Generates every WAV file used by the LaunchPlatform audio system.
Pure Python standard library, so the result is reproducible on any machine.

Usage:
    python tools/generate_audio.py [output_directory]
"""
import math
import os
import random
import struct
import sys
import wave

SR = 22050
TWO_PI = 2.0 * math.pi


def silence(seconds):
    return [0.0] * int(SR * seconds)


def normalize(samples, peak=0.8):
    m = max(1e-9, max(abs(v) for v in samples))
    k = peak / m
    return [v * k for v in samples]


def fade_edges(samples, fade_in=0.02, fade_out=0.08):
    n = len(samples)
    ni = min(n // 2, int(SR * fade_in))
    no = min(n // 2, int(SR * fade_out))
    for i in range(ni):
        samples[i] *= i / max(1, ni)
    for i in range(no):
        samples[n - 1 - i] *= i / max(1, no)
    return samples


def write_wav(folder, name, samples, peak=0.82, fade=True):
    if fade:
        samples = fade_edges(samples, 0.015, 0.08)
    samples = normalize(samples, peak)
    path = os.path.join(folder, name)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        frames = bytearray()
        for s in samples:
            v = int(max(-1.0, min(1.0, s)) * 32767)
            frames += struct.pack("<h", v)
        w.writeframes(bytes(frames))
    print("wrote", name, f"({len(samples) / SR:.2f}s)")


def low_noise(n, cutoff, rng):
    """One-pole low-pass filtered white noise, zero mean."""
    out = []
    y = 0.0
    for _ in range(n):
        y += cutoff * ((rng.random() * 2.0 - 1.0) - y)
        out.append(y)
    return out


def add_bubble(buf, start, freq0, dur, amp, rng):
    i0 = int(start * SR)
    n = int(dur * SR)
    phase = 0.0
    for i in range(n):
        if i0 + i >= len(buf):
            break
        t = i / SR
        k = i / n
        f = freq0 * (1.0 + 0.55 * k) + 25.0 * math.sin(TWO_PI * 7.0 * t)
        phase += TWO_PI * f / SR
        env = (1.0 - k) ** 1.5 * min(1.0, i / (0.008 * SR))
        buf[i0 + i] += amp * env * math.sin(phase)


def make_ambient(folder, name, duration, kind):
    rng = random.Random(1000 + sum(ord(c) for c in name))
    n = int(duration * SR)
    out = [0.0] * n
    # Continuous components use integer numbers of cycles over the loop so
    # that the loop point stays musically and electrically smooth.
    if kind == "general":
        for i in range(n):
            t = i / SR
            out[i] = (0.17 * math.sin(TWO_PI * 43.0 * t)
                      + 0.08 * math.sin(TWO_PI * 65.0 * t + 0.6 * math.sin(TWO_PI * 0.25 * t))
                      + 0.04 * math.sin(TWO_PI * 129.0 * t))
        noise = low_noise(n, 0.035, rng)
        for i in range(n):
            out[i] += 1.4 * noise[i]
        for k in range(7):
            add_bubble(out, 0.3 + k * 0.8 + rng.random() * 0.25, 620 + rng.random() * 520,
                       0.10 + rng.random() * 0.08, 0.055, rng)
    elif kind == "pad":
        for i in range(n):
            t = i / SR
            out[i] = (0.20 * math.sin(TWO_PI * 36.0 * t)
                      + 0.10 * math.sin(TWO_PI * 72.0 * t)
                      + 0.035 * math.sin(TWO_PI * 108.0 * t) * (0.6 + 0.4 * math.sin(TWO_PI * 0.5 * t)))
        noise = low_noise(n, 0.05, rng)
        for i in range(n):
            out[i] += 1.1 * noise[i]
        # Distant metallic groans.
        for k in range(3):
            t0 = 0.6 + k * 1.9
            add_bubble(out, t0, 170 + 30 * k, 0.5, 0.045, rng)
    elif kind == "dive":
        for i in range(n):
            t = i / SR
            swell = 0.55 + 0.45 * math.sin(TWO_PI * 0.25 * t)
            out[i] = (0.16 * math.sin(TWO_PI * 49.0 * t) * swell
                      + 0.06 * math.sin(TWO_PI * 98.0 * t + 1.2 * math.sin(TWO_PI * 0.25 * t)))
        noise = low_noise(n, 0.06, rng)
        for i in range(n):
            out[i] += 1.3 * noise[i] * (0.65 + 0.35 * math.sin(TWO_PI * 0.25 * i / SR))
        for k in range(18):
            add_bubble(out, 0.1 + k * 0.32 + rng.random() * 0.16, 480 + rng.random() * 700,
                       0.07 + rng.random() * 0.1, 0.05, rng)
    elif kind == "oxygen":
        for i in range(n):
            t = i / SR
            pulse = 0.4 + 0.6 * (0.5 + 0.5 * math.sin(TWO_PI * 0.5 * t - 1.0))
            out[i] = 0.10 * math.sin(TWO_PI * 55.0 * t) + 0.03 * math.sin(TWO_PI * 110.0 * t)
        noise = low_noise(n, 0.32, rng)
        low = low_noise(n, 0.03, rng)
        for i in range(n):
            t = i / SR
            pulse = 0.22 + 0.78 * (0.5 + 0.5 * math.sin(TWO_PI * 0.5 * t - 1.0))
            out[i] += 0.55 * noise[i] * pulse + 0.9 * low[i]
        for k in range(5):
            add_bubble(out, 0.5 + k * 1.1 + rng.random() * 0.2, 900 + rng.random() * 400, 0.07, 0.035, rng)
    else:  # control
        for i in range(n):
            t = i / SR
            out[i] = (0.10 * math.sin(TWO_PI * 60.0 * t)
                      + 0.05 * math.sin(TWO_PI * 120.0 * t)
                      + 0.025 * math.sin(TWO_PI * 180.0 * t + 0.4 * math.sin(TWO_PI * 1.0 * t)))
        noise = low_noise(n, 0.04, rng)
        for i in range(n):
            out[i] += 0.9 * noise[i]
        for k in range(4):
            t0 = 0.55 + k * 1.5
            n2 = int(0.06 * SR)
            i0 = int(t0 * SR)
            for j in range(n2):
                if i0 + j < n:
                    out[i0 + j] += 0.07 * math.exp(-j / (0.02 * SR)) * math.sin(TWO_PI * 1320 * j / SR)
    write_wav(folder, name, out, peak=0.55, fade=True)


def make_events(folder):
    # Console confirmation chirp: two rising soft tones.
    buf = silence(0.28)
    for i in range(len(buf)):
        t = i / SR
        f = 660 if t < 0.13 else 990
        env = math.exp(-((t if t < 0.13 else t - 0.13)) * 14.0)
        buf[i] = 0.55 * env * math.sin(TWO_PI * f * t)
    write_wav(folder, "event_console.wav", buf)

    # Denied / busy buzz.
    buf = silence(0.30)
    for i in range(len(buf)):
        t = i / SR
        env = min(1.0, t * 80) * (1.0 - t / 0.30)
        buf[i] = 0.4 * env * (1.0 if math.sin(TWO_PI * 160 * t) > 0 else -1.0)
    write_wav(folder, "event_denied.wav", buf)

    # Oxygen hiss, 1.6 s.
    n = int(1.6 * SR)
    rng = random.Random(77)
    hiss = low_noise(n, 0.45, rng)
    low = low_noise(n, 0.05, rng)
    buf = []
    for i in range(n):
        t = i / SR
        env = min(1.0, t / 0.08) * (0.65 + 0.35 * math.sin(TWO_PI * 6 * t)) * max(0.0, 1.0 - max(0.0, (t - 1.25) / 0.35))
        buf.append(env * (0.75 * hiss[i] + 0.25 * low[i]))
    write_wav(folder, "event_oxygen.wav", buf, peak=0.65)

    # Warning claxon, 1.8 s.
    n = int(1.8 * SR)
    buf = []
    for i in range(n):
        t = i / SR
        gate = 0.5 + 0.5 * math.sin(TWO_PI * 2.0 * t - math.pi / 2)
        env = min(1.0, t / 0.02) * max(0.0, 1.0 - max(0.0, (t - 1.55) / 0.25))
        wave = math.sin(TWO_PI * 440 * t) + 0.45 * math.sin(TWO_PI * 880 * t) + 0.2 * math.sin(TWO_PI * 1320 * t)
        buf.append(0.38 * env * gate * wave)
    write_wav(folder, "event_claxon.wav", buf, peak=0.7)

    # Countdown tick.
    buf = silence(0.13)
    for i in range(len(buf)):
        t = i / SR
        buf[i] = 0.7 * math.exp(-t * 45.0) * (math.sin(TWO_PI * 1040 * t) + 0.3 * math.sin(TWO_PI * 2080 * t))
    write_wav(folder, "event_tick.wav", buf, peak=0.6)

    # Liftoff rumble with bubbles, 4 s.
    n = int(4.0 * SR)
    rng = random.Random(2027)
    low = low_noise(n, 0.018, rng)
    mid = low_noise(n, 0.10, rng)
    hi = low_noise(n, 0.38, rng)
    buf = []
    for i in range(n):
        t = i / SR
        env = min(1.0, t / 0.25) * max(0.0, 1.0 - max(0.0, (t - 2.9) / 1.1))
        rumble = 0.95 * low[i] + 0.34 * mid[i] + 0.10 * hi[i] * (0.7 + 0.3 * math.sin(TWO_PI * 13 * t))
        tone = 0.34 * math.sin(TWO_PI * (48 + 10 * math.exp(-t)) * t) + 0.12 * math.sin(TWO_PI * 96 * t)
        buf.append(env * (rumble * 2.4 + tone))
    for k in range(26):
        add_bubble(buf, 0.15 + rng.random() * 3.3, 420 + rng.random() * 900, 0.07 + rng.random() * 0.08, 0.085, rng)
    write_wav(folder, "event_liftoff.wav", buf, peak=0.85)

    # Metal ladder clank.
    n = int(0.45 * SR)
    buf = []
    partials = [(310, 0.9, 14), (523, 0.5, 18), (811, 0.28, 24), (1240, 0.14, 32)]
    for i in range(n):
        t = i / SR
        s = 0.0
        for f, a, d in partials:
            s += a * math.exp(-t * d) * math.sin(TWO_PI * f * t)
        s += 0.25 * math.sin(TWO_PI * 190 * t) * math.exp(-t * 36.0)
        buf.append(s)
    write_wav(folder, "event_ladder.wav", buf, peak=0.55)

    # Reset confirmation: descending three-note motif.
    buf = silence(0.62)
    notes = [(880, 0.0, 0.17), (660, 0.17, 0.17), (440, 0.34, 0.28)]
    for f, start, dur in notes:
        i0 = int(start * SR)
        n2 = min(int(dur * SR), len(buf) - i0)
        for j in range(n2):
            t = j / SR
            env = min(1.0, t / 0.01) * math.exp(-t * 9.0)
            buf[i0 + j] += 0.45 * env * (math.sin(TWO_PI * f * t) + 0.3 * math.sin(TWO_PI * 2 * f * t))
    write_wav(folder, "event_reset.wav", buf, peak=0.6)


def main():
    base = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(base, "assets", "audio")
    os.makedirs(out, exist_ok=True)
    make_ambient(out, "ambient_general.wav", 6.0, "general")
    make_ambient(out, "ambient_pad.wav", 6.0, "pad")
    make_ambient(out, "ambient_dive.wav", 6.0, "dive")
    make_ambient(out, "ambient_oxygen.wav", 6.0, "oxygen")
    make_ambient(out, "ambient_control.wav", 6.0, "control")
    make_events(out)
    print("Done. Generated", len(os.listdir(out)), "WAV files.")


if __name__ == "__main__":
    main()
