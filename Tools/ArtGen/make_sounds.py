"""Synthesise the placeholder horror sounds for the hunt slice (16-bit mono WAV, 44.1 kHz).

Everything is made from noise, filters and oscillators, so there are no licensing questions.
Usage: python make_sounds.py <outdir>
"""
import os
import sys
import wave

import numpy as np
from scipy import signal

SR = 44100
rng = np.random.default_rng(3)
out = sys.argv[1]
os.makedirs(out, exist_ok=True)


def t(sec):
    return np.arange(int(SR * sec)) / SR


def noise(sec):
    return rng.standard_normal(int(SR * sec))


def lp(x, hz, order=2):
    b, a = signal.butter(order, hz / (SR / 2), 'low')
    return signal.lfilter(b, a, x)


def hp(x, hz, order=2):
    b, a = signal.butter(order, hz / (SR / 2), 'high')
    return signal.lfilter(b, a, x)


def bp(x, lo, hi, order=2):
    b, a = signal.butter(order, [lo / (SR / 2), hi / (SR / 2)], 'band')
    return signal.lfilter(b, a, x)


def env(n, attack, release, sustain=None):
    """Attack/release envelope in seconds over n samples."""
    e = np.ones(n)
    a = max(1, int(attack * SR)); r = max(1, int(release * SR))
    e[:a] = np.linspace(0, 1, a)
    e[-r:] *= np.linspace(1, 0, r) ** 2
    return e


def loopable(x, fade=0.5):
    """Crossfade the tail into the head so the sound loops without a click."""
    f = int(fade * SR)
    head, tail = x[:f], x[-f:]
    w = np.linspace(0, 1, f)
    x = x[:-f].copy()
    x[:f] = head * w + tail * (1 - w)
    return x


def save(name, x, peak=0.89):
    x = np.asarray(x, dtype=np.float64)
    x = x / (np.max(np.abs(x)) + 1e-9) * peak
    data = (x * 32767).astype(np.int16)
    with wave.open(os.path.join(out, name + '.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes(data.tobytes())
    print(name, f'{len(x) / SR:.2f}s')


# --- Cave ambience: low rumble + slow wind + occasional drips (loop, 24 s)
d = 24.5
tt = t(d)
rumble = lp(noise(d), 70, 3) * (0.7 + 0.3 * np.sin(2 * np.pi * 0.05 * tt))
wind = bp(noise(d), 200, 700) * (0.25 + 0.2 * np.sin(2 * np.pi * 0.11 * tt + 1) ** 2)
drone = 0.15 * np.sin(2 * np.pi * 43 * tt) * (0.5 + 0.5 * np.sin(2 * np.pi * 0.07 * tt))
amb = rumble * 1.2 + wind * 0.6 + drone
for _ in range(9):
    at = rng.uniform(0.5, d - 1.5)
    freq = rng.uniform(900, 1700)
    dt = t(0.35)
    drip = np.sin(2 * np.pi * (freq + 900 * np.exp(-dt * 30)) * dt) * np.exp(-dt * 18)
    i = int(at * SR)
    amb[i:i + len(drip)] += drip * rng.uniform(0.15, 0.35)
save('S_CaveAmbience', loopable(amb), 0.6)

# --- Slap: hand hitting rock (short, punchy)
d = 0.25
tt = t(d)
slap = hp(noise(d), 300) * np.exp(-tt * 45) + 0.8 * np.sin(2 * np.pi * 110 * tt) * np.exp(-tt * 30)
save('S_Slap', bp(slap, 80, 6000))

# --- Glowstone pickup: glassy chime with a shimmer
d = 1.6
tt = t(d)
chime = sum(a * np.sin(2 * np.pi * f * tt) * np.exp(-tt * k)
            for f, a, k in ((880, 1, 3), (1320, 0.6, 4), (1760, 0.4, 5), (2637, 0.25, 7)))
chime *= 1 + 0.2 * np.sin(2 * np.pi * 7 * tt)
save('S_OrePickup', chime * env(len(tt), 0.005, 0.3), 0.7)

# --- Hollow breathing: slow, wet, ragged in/out (loop, 6 s)
d = 6.5
tt = t(d)
breath_env = np.clip(np.sin(2 * np.pi * tt / 3.25), 0, None) ** 1.5 + 0.6 * np.clip(-np.sin(2 * np.pi * tt / 3.25), 0, None) ** 2
rasp = bp(noise(d), 150, 1200) * breath_env
growl_f = 55 + 8 * np.sin(2 * np.pi * 0.7 * tt)
growl = np.sign(np.sin(2 * np.pi * np.cumsum(growl_f) / SR)) * 0.25 * breath_env
growl = lp(growl, 400)
save('S_HollowBreath', loopable(rasp + growl * (0.6 + 0.4 * lp(noise(d), 8)), 0.4), 0.7)

# --- Hollow footstep: heavy thud with knuckle crunch
d = 0.45
tt = t(d)
thud = np.sin(2 * np.pi * (60 + 40 * np.exp(-tt * 20)) * tt) * np.exp(-tt * 12)
crunch = bp(noise(d), 500, 3000) * np.exp(-tt * 35) * 0.4
save('S_HollowStep', thud + crunch)

# --- Hollow howl: rising, wavering ape screech layered with a low roar
d = 2.6
tt = t(d)
f0 = 320 + 380 * np.clip(tt / 0.7, 0, 1) ** 0.7 - 120 * np.clip((tt - 1.6) / 1.0, 0, 1)
f0 *= 1 + 0.04 * np.sin(2 * np.pi * 9 * tt)
ph = 2 * np.pi * np.cumsum(f0) / SR
voice = sum(np.sin(k * ph) / k ** 1.2 for k in range(1, 9))
voice = bp(voice, 250, 4500) + bp(noise(d), 1500, 5000) * 0.25
roar = lp(np.sign(np.sin(2 * np.pi * np.cumsum(70 + 10 * np.sin(2 * np.pi * 3 * tt)) / SR)), 300) * 0.5
howl = (voice + roar) * env(len(tt), 0.08, 0.9)
# cave echo
echo = np.zeros(len(howl) + int(1.2 * SR))
for delay, g in ((0, 1), (0.21, 0.4), (0.47, 0.25), (0.83, 0.14)):
    i = int(delay * SR); echo[i:i + len(howl)] += howl * g
save('S_HollowHowl', echo)

# --- Jumpscare: harsh broadband scream
d = 1.8
tt = t(d)
f0 = 700 + 500 * np.sin(2 * np.pi * 13 * tt) * np.exp(-tt)
ph = 2 * np.pi * np.cumsum(f0) / SR
scream = np.tanh(3 * sum(np.sin(k * ph) / k for k in range(1, 12))) + hp(noise(d), 1200) * 0.7
scream += lp(noise(d), 120) * 1.5
save('S_Jumpscare', scream * env(len(tt), 0.01, 0.6), 0.95)

# --- Heartbeat: lub-dub at ~70 bpm (loop, 0.86 s)
beat = 0.857
tt = t(beat)
def thump(at, amp):
    x = np.zeros(len(tt)); i = int(at * SR); dt = t(0.18)
    s = np.sin(2 * np.pi * (48 + 30 * np.exp(-dt * 25)) * dt) * np.exp(-dt * 22) * amp
    x[i:i + len(s)] += s[:len(x) - i]
    return x
hb = thump(0.0, 1.0) + thump(0.22, 0.7)
save('S_Heartbeat', lp(hb, 200))

# --- Win: warm rising chord
d = 3.0
tt = t(d)
win = sum(np.sin(2 * np.pi * f * tt) * np.clip((tt - i * 0.18) * 4, 0, 1) for i, f in enumerate((261.6, 329.6, 392.0, 523.3)))
save('S_Win', win * env(len(tt), 0.02, 1.2), 0.6)
