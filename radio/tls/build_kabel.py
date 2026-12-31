"""HyundaiTLSK.dll: TLS for Android Auto straight over the cable, without the phone app (AES-CBC, hy_tls.c with HY_KABEL). HyundaiTLS15.dll, used with the
app, is not touched. The program loads one of the two, never both: libraries share one address space in Windows CE 6.
  python build_kabel.py         build/kabel/HyundaiTLSK.dll for the radio
  python build_kabel.py host    build/kabel_host/hytlsk.dll for the tests on the PC, the same sources
Mbed TLS (outside the repo, with mbedtls_x509_tz.patch): HY_MBEDTLS."""
from pathlib import Path
import concurrent.futures, os, subprocess as sp, sys
import ziglang
R = Path(__file__).resolve().parent; V = Path(os.environ.get('HY_MBEDTLS', r'C:\Hyundai\USB103\tls_src\mbedtls_reference')); HOST = 'host' in sys.argv[1:]
OUT = R / 'build' / ('kabel_host' if HOST else 'kabel'); OUT.mkdir(parents=True, exist_ok=True)
assert sp.check_output(['git', '-C', str(V), 'rev-parse', 'HEAD'], text=True).strip() == '82e69999f91126589a28b70dd75b69fbcabe2711'
NAMES = ['HYTLS_' + n for n in 'Open Feed Drain Step Write Read Record Mended HandshakeDone PeerFlags LastError Close SelfTest'.split()]
COMMON = ['-w', '-O2', '-DHY_KABEL', '-DMBEDTLS_CONFIG_FILE="hy_mbed_config.h"', '-I' + str(R / 'src'), '-I' + str(V / 'include'), '-I' + str(V / 'library')]
MIPS = ['-isystem', str(Path(ziglang.__file__).parent / 'lib/include'), '-std=c11', '-ffunction-sections', '-fdata-sections', '-target', 'mipsel-none-elf', '-march=mips2', '-mabi=32', '-mno-abicalls', '-fno-pic', '-G0', '-msoft-float',
        '-fshort-wchar', '-ffreestanding', '-nostdlibinc', '-fno-stack-protector', '-fno-unwind-tables', '-fno-asynchronous-unwind-tables', '-fno-builtin', '-I' + str(R / 'shim')]
SRC = list((V / 'library').glob('*.c')) + [R / 'hy_tls.c', R / 'src/hy_runtime.c']
if HOST:
    (OUT / 'host.c').write_text('#include <time.h>\nunsigned int __stdcall GetTickCount(void);unsigned char __stdcall SystemFunction036(void*,unsigned long);\nint HYHOST_Random(unsigned char*p,unsigned int n){return SystemFunction036(p,n);}\ntime_t HYHOST_Time(void){return time(0);}\nunsigned int HYHOST_Tick(void){return GetTickCount();}\n')
    (OUT / 'sec.h').write_text('#include <stdarg.h>\n#include <stddef.h>\n#include <stdio.h>\nint vsnprintf_s(char*,size_t,size_t,const char*,va_list);\n#ifndef _TRUNCATE\n#define _TRUNCATE ((size_t)-1)\n#endif\n')
    SRC += [OUT / 'host.c']; CC = ['cc', '-target', 'x86_64-windows-gnu', '-std=gnu11', '-include', str(OUT / 'sec.h'), '-DHY_TLS_HOST', '-fsanitize=undefined', '-fsanitize-trap=undefined', '-fno-sanitize=alignment'] + COMMON
else: CC = ['clang'] + MIPS + COMMON
NEW = max(p.stat().st_mtime for p in (R / 'src/hy_mbed_config.h', R / 'src/hy_tls.h', Path(__file__)))


def one(p):
    o = OUT / (p.stem + '.o')
    if o.exists() and o.stat().st_mtime > max(NEW, p.stat().st_mtime): return p.name, 0, ''
    r = sp.run([sys.executable, '-m', 'ziglang', *CC, '-c', str(p), '-o', str(o)], capture_output=True, text=True); return p.name, r.returncode, r.stderr


if __name__ == '__main__':
    with concurrent.futures.ThreadPoolExecutor(6) as ex: bad = [x for x in ex.map(one, SRC) if x[1]]
    for n, _, e in bad: print(n, e[-1500:])
    if bad: sys.exit(1)
    objs = [str(OUT / (p.stem + '.o')) for p in SRC]
    if HOST:
        (OUT / 'e.def').write_text('EXPORTS\n' + '\n'.join(NAMES) + '\n'); sp.run([sys.executable, '-m', 'ziglang', 'cc', '-target', 'x86_64-windows-gnu', '-shared', '-o', str(OUT / 'hytlsk.dll'), *objs, str(OUT / 'e.def'), '-ladvapi32', '-lws2_32'], check=True); print(OUT / 'hytlsk.dll')
    else:
        sp.run([sys.executable, '-m', 'ziglang', 'ld.lld', '-T', str(R / 'discard.ld'), '-m', 'elf32ltsmip', '-r', '--gc-sections', '--entry=DllMain'] + ['--undefined=' + n for n in NAMES] + objs + ['-o', str(OUT / 'combined.o')], check=True)
        sys.path[:0] = [str(R), str(R.parent / 'player')]; import pack_dll; pack_dll.build(NAMES, 'HyundaiTLSK.dll', OUT)
