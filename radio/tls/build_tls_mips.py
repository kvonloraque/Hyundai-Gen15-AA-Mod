"""USB103: build ONLY the MIPS/CE target of HyundaiTLS15 (verify-none variant).

Same flags as the original build_tls.py, but skips the Linux-only host .so step
(getrandom/-shared) so it runs on Windows. Produces combined.o, then the DLL
via the unchanged pack_dll.py."""
from pathlib import Path
import subprocess as sp, sys, concurrent.futures
import ziglang
R = Path(__file__).resolve().parent
V = R.parent / 'mbedtls_reference'
OUT = R / 'build'
OUT.mkdir(exist_ok=True)
assert sp.check_output(['git', '-C', str(V), 'rev-parse', 'HEAD'], text=True).strip() == '82e69999f91126589a28b70dd75b69fbcabe2711'
inc = str(Path(ziglang.__file__).parent / 'lib/include')
base = [sys.executable, '-m', 'ziglang', 'clang']
common = ['-isystem', inc, '-std=c11', '-O1', '-ffunction-sections', '-fdata-sections',
          '-DMBEDTLS_CONFIG_FILE="hy_mbed_config.h"', '-I' + str(R / 'src'), '-I' + str(V / 'include'), '-I' + str(V / 'library')]
mips = ['-isystem', inc, '-target', 'mipsel-none-elf', '-march=mips2', '-mabi=32', '-mno-abicalls', '-fno-pic', '-G0',
        '-msoft-float', '-fshort-wchar', '-ffreestanding', '-nostdlibinc', '-fno-stack-protector', '-fno-unwind-tables',
        '-fno-asynchronous-unwind-tables', '-fno-builtin', '-I' + str(R / 'shim')]
sources = list((V / 'library').glob('*.c')) + [R / 'src/hy_tls.c', R / 'src/hy_runtime.c']


def compile_one(p):
    obj = OUT / (p.stem + '.o')
    r = sp.run(base + common + mips + ['-c', str(p), '-o', str(obj)], capture_output=True, text=True)
    return p.name, r.returncode, r.stdout + r.stderr


if __name__ == '__main__':
    errs = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as ex:
        for n, rc, out in ex.map(compile_one, sources):
            if rc:
                print(n, out); errs += 1
    print('Objects compiled', len(sources), 'errors', errs)
    if errs:
        sys.exit(1)
    exports = ['HYTLS_Open', 'HYTLS_Feed', 'HYTLS_Drain', 'HYTLS_Step', 'HYTLS_Write', 'HYTLS_Read',
               'HYTLS_HandshakeDone', 'HYTLS_PeerFlags', 'HYTLS_LastError', 'HYTLS_Close', 'HYTLS_SelfTest']
    (R / 'discard.ld').write_text('SECTIONS { /DISCARD/ : { *(.pdr .reginfo .MIPS.abiflags .comment .note* .mdebug* .llvm_addrsig) } }')
    sp.run([sys.executable, '-m', 'ziglang', 'ld.lld', '-T', str(R / 'discard.ld'), '-m', 'elf32ltsmip', '-r',
            '--gc-sections', '--entry=DllMain'] + ['--undefined=' + n for n in exports] +
           [str(p) for p in OUT.glob('*.o')] + ['-o', str(R / 'combined.o')], check=True)
    print('MIPS combined.o built')
    import pack_dll
    pack_dll.build()
