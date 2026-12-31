"""Tablica filtru do zmiany czestotliwosci dzwieku (splot.h): 65 faz po 24 probki, liczby w 1/16384. Suma kazdej fazy = 16384, wiec glosnosc nie faluje."""
import math, sys
from pathlib import Path
T, P, FC, BETA = 24, 64, 0.43, 6.2                                  # FC: srodek zbocza w czestotliwosciach wejscia (48 kHz: 20,6 kHz)


def i0(x):
    s = t = 1.0
    for k in range(1, 40): t *= (x / 2 / k) ** 2; s += t
    return s


def row(p):
    r = []
    for t in range(T):
        x = t - (T / 2 - 1) - p / P; w = 1 - (x / (T / 2)) ** 2
        r.append(0.0 if w < 0 else (2 * FC if abs(x) < 1e-9 else math.sin(2 * math.pi * FC * x) / (math.pi * x)) * i0(BETA * math.sqrt(w)) / i0(BETA))
    k = 16384 / sum(r); q = [round(v * k) for v in r]; q[max(range(T), key=lambda i: abs(q[i]))] += 16384 - sum(q); return q


rows = [row(p) for p in range(P + 1)]
assert all(sum(r) == 16384 and sum(map(abs, r)) < 40000 for r in rows) and rows[P][1:] == rows[0][:-1]
Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).with_name('splot.h')).write_text(
    f'/* Z splot_tab.py. {P + 1} faz po {T} probki, 16384 = 1. */\n#define RS_T {T}\n#define RS_P {P}\nstatic const short rs_c[RS_P+1][RS_T]={{\n' + ',\n'.join('{' + ','.join(map(str, r)) + '}' for r in rows) + '};\n', newline='\n')
