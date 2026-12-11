#!/usr/bin/env python3
# sensor_pip_sound.py - dumpfer Pip bei neuem Sensor-Kontakt (modsensorblips; Nutzer 11.12. 03:54 "ab und zu mal einen dumpfen Pip ... nur
# wenn ein neues erscheint"). Ausgabe: data/base/audio/mod/modsensor_pip.ogg - weicher, tiefer Sonar-Ton (520 Hz mit Unterton), kurzer
# Anschlag, gedaempft, mit leisem Nachhall; nicht schrill.
import os, subprocess, sys, tempfile
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt

SR = 44100
ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'data/base/audio/mod')

T = 0.9
t = np.arange(int(SR * T)) / SR
f = 520 * (1 - 0.04 * np.clip(t / 0.08, 0, 1))
ph = 2 * np.pi * np.cumsum(f) / SR
tone = np.sin(ph) + 0.35 * np.sin(0.5 * ph) + 0.12 * np.sin(2 * ph)
env = np.clip(t / 0.006, 0, 1) * np.exp(-t / 0.11)
x = tone * env
x = sosfilt(butter(2, 1400, btype='low', fs=SR, output='sos'), x)
# Nachhall: zwei leise Echos
for d, a in ((0.16, 0.25), (0.33, 0.1)):
    n = int(d * SR)
    x[n:] += x[:-n] * a
x = x / np.max(np.abs(x)) * 0.8 * np.clip((T - t) / 0.1, 0, 1)
os.makedirs(OUT, exist_ok=True)
with tempfile.TemporaryDirectory() as dd:
    wav = os.path.join(dd, 'p.wav')
    wavfile.write(wav, SR, (x * 32767).astype(np.int16))
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', wav, '-c:a', 'libvorbis', '-q:a', '6', os.path.join(OUT, 'modsensor_pip.ogg')], check=True)
print('modsensor_pip')
