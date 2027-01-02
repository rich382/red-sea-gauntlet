# Synthesised sound effects for the deck fight.
import os, wave
import numpy as np

SR = 32000
rng = np.random.default_rng(77)
def t(d): return np.arange(int(SR * d)) / SR
def noise(d): return rng.standard_normal(int(SR * d))
def band(x, lo, hi):
    F = np.fft.rfft(x); f = np.fft.rfftfreq(len(x), 1 / SR)
    g = 1 / (1 + (lo / np.maximum(f, 1)) ** 4) / (1 + (f / hi) ** 4)
    return np.fft.irfft(F * g, len(x))
def env(d, a, k): T = t(d); return np.minimum(1, T / max(a, 1e-4)) * np.exp(-T * k)
def verb(x, d=.6, amt=.25, lp=3000):
    ir = band(noise(d), 150, lp) * env(d, .01, 7 / d); ir /= np.sqrt((ir ** 2).sum())
    n = len(x) + len(ir); y = np.fft.irfft(np.fft.rfft(x, n) * np.fft.rfft(ir, n), n)
    return np.r_[x, np.zeros(len(ir))] + y * amt
def at(buf, x, s, g=1.0):
    i = int(s * SR); n = min(len(x), len(buf) - i); buf[i:i + n] += x[:n] * g
def click(f=3000, d=.04, k=120):
    T = t(d); return (band(noise(d), f * .5, f * 2) + .5 * np.sin(2 * np.pi * f * .7 * T) + .3 * np.sin(2 * np.pi * f * 1.13 * T)) * env(d, .0005, k)
def shot(d, body, k, crack, thump, tail):
    T = t(d)
    x = band(noise(d), 80, body) * env(d, .001, k) * 2 + band(noise(d), 1500, 9000) * env(d, .0003, 60) * crack
    x += np.sin(2 * np.pi * np.cumsum(thump * (1 + 2 * np.exp(-T * 40))) / SR) * env(d, .001, k * 1.2) * 1.2
    x = np.tanh(x * 1.8)
    return verb(x, tail, .35)
def tone(fs, d, k=6, gap=0):
    out = np.zeros(int(SR * (d + gap * len(fs))))
    for i, f in enumerate(fs): at(out, (np.sin(2 * np.pi * f * t(d)) + .3 * np.sin(4 * np.pi * f * t(d))) * env(d, .005, k), i * gap)
    return out

def sounds():
    S = {}
    S['shot0'] = shot(.5, 2500, 16, 1.0, 90, .7)
    S['shot1'] = shot(.8, 1500, 9, .8, 60, 1.0)
    S['shot2'] = shot(.35, 3200, 24, 1.1, 130, .5)
    S['eshot'] = verb(band(shot(.5, 1800, 16, .6, 80, .3), 120, 3500), .9, .6, 2000)
    b = np.zeros(int(SR * .3)); at(b, click(2500), 0); at(b, click(1400, .08, 60), .08); S['rel0'] = b
    b = np.zeros(int(SR * .4)); at(b, click(1800, .06, 80), 0); at(b, click(3200, .05, 90), .12); at(b, click(2200, .06, 70), .2); S['rel1'] = b
    S['dry'] = click(3500, .05, 150)
    b = band(noise(.25), 400, 3000) * np.sin(np.pi * t(.25) / .25) * .3; at(b, click(2000), .15); S['swap'] = b
    S['hit'] = tone([2400], .05, 80)
    S['kill'] = tone([900, 1350], .15, 25, .05)
    S['hurt'] = band(noise(.25), 60, 500) * env(.25, .002, 18) + np.sin(2 * np.pi * 70 * t(.25)) * env(.25, .002, 20)
    T = t(.3); S['impact'] = (sum(np.sin(2 * np.pi * f * T) for f in (1730, 2610, 3890)) * .3 + band(noise(.3), 1000, 6000)) * env(.3, .0005, 30)
    S['step'] = band(noise(.12), 100, 900) * env(.12, .004, 40)
    S['pick'] = tone([660, 880, 1320], .25, 12, .08)
    S['warn'] = tone([520, 390, 520, 390], .2, 6, .18)
    T = t(2.4); ph = (T % .8) / .8; f = 500 + 400 * np.sin(np.pi * ph)
    S['alarm'] = verb(np.tanh(3 * np.sin(2 * np.pi * np.cumsum(f) / SR)) * np.minimum(1, (2.4 - T) * 4) * .6, .8, .3)
    S['win'] = verb(tone([392, 523, 659, 784], .9, 4, .14), 1, .3)
    S['lose'] = verb(tone([392, 330, 262, 196], 1.0, 3, .25), 1, .3)
    d = 8; T = t(d); w = band(noise(d), 80, 700) * (0.6 + .4 * np.sin(2 * np.pi * T / 4)) + band(noise(d), 500, 3000) * .15 * (.5 + .5 * np.sin(2 * np.pi * T / 8 + 1))
    n = SR; w[:n] = w[:n] * np.linspace(0, 1, n) + w[-n:] * np.linspace(1, 0, n); S['sea'] = w[:-n]
    return S

GAIN = {'step': .3, 'hit': .35, 'kill': .4, 'impact': .3, 'sea': .5, 'dry': .4, 'swap': .4, 'rel0': .5, 'rel1': .5, 'alarm': .5, 'warn': .4, 'pick': .4, 'eshot': .7}

def write(out):
    names = []
    for k, x in sounds().items():
        x = np.asarray(x, float); x = x / (np.abs(x).max() + 1e-9) * GAIN.get(k, .9)
        if k != 'sea': m = min(len(x), 400); x[-m:] *= np.linspace(1, 0, m)
        with wave.open(os.path.join(out, 'S_%s.wav' % k), 'wb') as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x * 32000).astype('<i2').tobytes())
        names.append(k)
    return names
