"""Buduje build/tls/combined.o (MIPS): Mbed TLS i serwer AirPlay do wlaczenia w HyundaiCarPlay.exe. Zrodla Mbed TLS poza repo, zmienna HY_MBEDTLS.
Bez osobnej DLL: biblioteki w Windows CE 6 maja adresy wspolne dla calego systemu, a nasza (4,1 MB) wypychala dekoder Android Auto z jego stalego adresu."""
from pathlib import Path
import concurrent.futures, os, subprocess as sp, sys
import ziglang
R = Path(__file__).resolve().parent; AA = R.parents[1] / 'tls'; V = Path(os.environ.get('HY_MBEDTLS', r'C:\Hyundai\USB103\tls_src\mbedtls_reference'))
OUT = R.parent / 'build' / 'tls'; OUT.mkdir(parents=True, exist_ok=True)
assert sp.check_output(['git', '-C', str(V), 'rev-parse', 'HEAD'], text=True).strip() == '82e69999f91126589a28b70dd75b69fbcabe2711'
inc = str(Path(ziglang.__file__).parent / 'lib/include'); clang = [sys.executable, '-m', 'ziglang', 'clang']
FLAGS = ['-w', '-isystem', inc, '-std=c11', '-O2', '-ffunction-sections', '-fdata-sections', '-DMBEDTLS_CONFIG_FILE="cp_config.h"', '-I' + str(R), '-I' + str(V / 'include'), '-I' + str(V / 'library'),
         '-target', 'mipsel-none-elf', '-march=mips2', '-mabi=32', '-mno-abicalls', '-fno-pic', '-G0', '-msoft-float', '-fshort-wchar', '-ffreestanding', '-nostdlibinc', '-fno-stack-protector',
         '-fno-unwind-tables', '-fno-asynchronous-unwind-tables', '-fno-builtin', '-I' + str(AA / 'shim')]
SRC = list((V / 'library').glob('*.c')) + [R / 'cp_tls.c', R / 'cp_ed.c', R / 'cp_air.c', AA / 'src/hy_runtime.c']
NAMES = sorted('CPT_' + n for n in ('KeyGen KeyLoad KeySave Random SetPhone Cert Open Close Feed Drain Step Write Read AirInit AirReset AirMac AirId AirSave AirKey AirCert AirHole AirRx AirTx AirTick AirNeed AirSigned AirVideo AirTouch AirKeyFrame AirMode AirAudio AirMic AirPing AirLog AirStat').split())


NEW = max(p.stat().st_mtime for p in (R / 'cp_config.h', AA / 'src/hy_mbed_config.h', Path(__file__)))


def one(p):
    o = OUT / (p.stem + '.o')
    if o.exists() and o.stat().st_mtime > max(NEW, p.stat().st_mtime): return p.name, 0, ''
    r = sp.run(clang + FLAGS + ['-c', str(p), '-o', str(o)], capture_output=True, text=True); return p.name, r.returncode, r.stderr


with concurrent.futures.ThreadPoolExecutor(6) as ex: bad = [x for x in ex.map(one, SRC) if x[1]]
for n, _, e in bad: print(n, e[-1500:])
if bad: sys.exit(1)
sp.run([sys.executable, '-m', 'ziglang', 'ld.lld', '-T', str(AA / 'discard.ld'), '-m', 'elf32ltsmip', '-r', '--gc-sections', '--entry=DllMain'] + ['--undefined=' + n for n in NAMES] +
       [str(OUT / (p.stem + '.o')) for p in SRC] + ['-o', str(OUT / 'combined.o')], check=True)
