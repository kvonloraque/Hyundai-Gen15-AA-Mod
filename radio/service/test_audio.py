"""The sound of Android Auto (audio103.c) compiled for this PC, with a sound device on simulated time: what is heard when the phone's data come late.
Half an hour of music takes a second here, so it can be tried with far more kinds of delay than in the emulator of test_service.py.
Usage: test_audio.py [other audio103.c to compare]"""
import random, re, subprocess, sys, tempfile
from pathlib import Path
HERE = Path(__file__).resolve().parent; TMP = Path(tempfile.mkdtemp())


def build(src):
    exe = TMP / (f'{abs(hash(str(src)))}.exe'); r = subprocess.run([sys.executable, '-m', 'ziglang', 'cc', '-target', 'x86_64-windows-gnu', '-O1', '-w', '-DUNICODE', '-D_UNICODE', f'-DAUDIO_FILE="{Path(src).as_posix()}"', f'-I{HERE.as_posix()}', str(HERE / 'test_audio.c'), '-lwinmm', '-o', str(exe)], capture_output=True, text=True)
    assert not r.returncode, r.stderr[-3000:]; return exe


def play(exe, late=(), seconds=60, mode=0, events=(0, 0, 0)):
    w = TMP / f'{random.random()}.txt'; w.write_text(''.join(f'{a} {b}\n' for a, b in late)); r = subprocess.run([str(exe), str(seconds), str(mode), str(w), *map(str, events)], capture_output=True, text=True); assert not r.returncode, (r.returncode, r.stdout[-500:])
    W = [(int(a), float(b), float(c), int(d), int(e), int(f)) for a, b, c, d, e, f in re.findall(r'^W (\d) ([\d.]+) ([\d.]+) (\d) (-?\d+) (\d)$', r.stdout, re.M)]; music = [x for x in W if x[0] == 0 and x[3]]; num = []
    for x in music: num.append(x[4] + 16000 * ((num[-1] - x[4] + 8000) // 16000 if num else 0))            # the number in the samples goes round after 16000
    sent = int(re.search(r'SENT (\d+)', r.stdout)[1])
    gaps = [(b[1] - 1000, b[1] - a[2]) for a, b in zip(music, music[1:]) if b[1] - a[2] > .2]; rep = re.search(r'\n 4: ([\d ]+)', r.stdout)[1].split()
    return dict(music=music, num=num, sent=sent, gaps=gaps, gap=sum(g for _, g in gaps), lost=len(set(range(num[-1])) - set(num)) if num and mode == 0 else 0, short='SHORT START' in r.stdout, order=num == sorted(set(num)), starts=int(rep[2]), dropped=int(rep[3]), longest=int(rep[5]), text=r.stdout, first=music[0][1] - 1000 if music else None)


def main():
    exe = build(HERE / 'audio103.c'); old = build(Path(sys.argv[1]).resolve()) if len(sys.argv) > 1 else None; rnd = random.Random(7)
    r = play(exe); assert r['order'] and not r['lost'] and not r['gaps'] and not r['short'] and 800 < r['first'] < 950 and r['starts'] == 1, {k: v for k, v in r.items() if k not in ('text', 'music', 'num')}; print(f"PASS steady | music heard after {r['first']:.0f} ms")
    for n in (100, 300, 500, 700, 800):
        r = play(exe, [(5000, n), (15000, n)]); assert r['order'] and not r['lost'] and not r['gaps'], (n, r['gaps'], r['lost'])
    print('PASS late up to 0.8 s | nothing to hear')
    for n in (900, 1000, 1100):                                  # longer than the cushion: one gap, only as long as needed, nothing thrown away; the next one is often not heard at all, for what waits is more by then
        r = play(exe, [(5000, n), (15000, n)]); assert r['order'] and not r['lost'] and 1 <= len(r['gaps']) <= 2 and all(g < n - 600 for _, g in r['gaps']) and not r['short'], (n, r['gaps'], r['lost'])
    print('PASS late up to 1.1 s | gaps', [round(g) for _, g in r['gaps']], 'ms, nothing lost')
    r = play(exe, [(5000, 3000), (20000, 10000)]); after = play(exe, [(5000, 3000), (20000, 10000), (45000, 700)]); assert r['order'] and len(r['gaps']) <= 4 and len(after['gaps']) == len(r['gaps']) and not r['short'], (r['gaps'], after['gaps']); assert max(b - a for a, b in zip(r['num'], r['num'][1:])) > 50; print('PASS late for 3 and 10 s | goes on from the newest music, then again 0.7 s without a gap')
    r = play(exe, events=(20000, 24000, 30000)); m = r['music']; end = max(x[2] for x in m if x[1] < 21900) - 21000; duck = min(x[1] for x in m if x[5] == 2) - 31000; full = min(x[1] for x in m if x[5] == 1 and x[1] > 31000 + duck) - max(x[2] for x in m if x[5] == 2)
    assert end < 560 and duck < 560 and full == 0 and not r['short'] and [x for x in re.findall(r'LISA (\w+)', r['text'])] == ['21', '22'], (end, duck, full); back = min(x[1] for x in m if x[1] > 25000) - 25000; print(f'PASS another source, voice | silent after {end:.0f} ms, back after {back:.0f} ms, quieter {duck:.0f} ms after the voice')
    r = play(exe, [(5000, 700), (15000, 1100)], mode=1); assert not r['short'] and len([1 for x in r['music']]) == 0 and r['dropped'] == 0 and r['starts'] == 2, (r['starts'], r['dropped']); print('PASS everything as navigation voice (B)')
    # a quarter of an hour as in issue #7: a map in motion, data late again and again by up to 1.1 s
    ways = [];
    for k in range(6):
        late, t = [], 4000
        while t < 830000: n = rnd.choice((250, 400, 500, 600, 700, 800, 1000, 1100)); late.append((t, n)); t += n + rnd.randrange(3000, 40000)
        ways.append(late)
    for name, e in (('new', exe), ('other', old)):
        if e: R = [play(e, w, 841) for w in ways]; print(f"{name}: a quarter of an hour, six times: gaps {[len(r['gaps']) for r in R]}, s of silence {[round(r['gap'] / 1000, 1) for r in R]}, pieces lost {[r['lost'] for r in R]}, short starts {any(r['short'] for r in R)}")
        if e is exe: assert not any(r['lost'] or r['short'] or not r['order'] for r in R)
    print('PASS a quarter of an hour')


if __name__ == '__main__': main()
