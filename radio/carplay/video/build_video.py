"""Buduje build/HyundaiCPVideo.exe: odtwarzacz z dekoderem FFmpeg. Zrodla FFmpeg i libavutil sa poza repo (HY_FFMPEG), te same co w VideoLab06 sprawdzonym w radiu.
libavcodec kompilujemy sami dla MIPS32 (procesor Au1300; jadro radia tez uzywa tych instrukcji), ze zmianami z ff_radio.py."""
import hashlib, os, subprocess as sp, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import ziglang
R = Path(__file__).resolve().parent; PL = R.parents[1] / 'player'; sys.path.insert(0, str(PL)); FF = Path(os.environ.get('HY_FFMPEG', r'C:\Hyundai\Tools\ffmpeg2822_mips'))
sys.path.insert(0, str(R)); from build_exe import elf_read, pe_pack, EXPORTS
import ff_radio
Z = [sys.executable, '-m', 'ziglang']; inc = Path(ziglang.__file__).parent / 'lib'
FL = ['-target', 'mipsel-none-elf', '-march=mips32', '-mabi=32', '-msoft-float', '-mno-abicalls', '-fno-pic', '-G0', '-ffreestanding', '-fshort-wchar', '-fno-stack-protector', '-fno-unwind-tables', '-fno-asynchronous-unwind-tables', '-ffunction-sections', '-fdata-sections', '-fno-builtin', '-O2', '-std=gnu11',
      '-Wno-deprecated-declarations', '-I' + str(PL / 'src'), '-I' + str(FF / 'ffmpeg-2.8.22'), '-isystem', str(inc / 'include'), '-isystem', str(R / 'shim'), '-isystem', str(R.parents[1] / 'tls/shim')]
ALIAS = {'__adddf3': '__dpadd', '__subdf3': '__dpsub', '__muldf3': '__dpmul', '__divdf3': '__dpdiv', '__divsf3': '__fpdiv', '__extendsfdf2': '__fptodp', '__truncdfsf2': '__dptofp', '__fixdfsi': '__dptoli', '__fixdfdi': '__d_to_ll', '__fixunsdfdi': '__d_to_ull', '__floatsidf': '__litodp',
         '__floatunsidf': '__ultodp', '__floatunsisf': '__ultofp', '__floatdidf': '__ll_to_d', '__floatundidf': '__ull_to_d', '__isoc99_sscanf': 'sscanf'}
LDS = '''ENTRY(DiagEntry)
SECTIONS { . = 0x11000; .text : { HOT *(.text .text.*) } . = ALIGN(4096); .rdata : { *(.rodata .rodata.*) } . = ALIGN(4096); .data : { *(.data .data.* .sdata .sdata.*) *(.idata) *(.got) } . = ALIGN(4096); .bss (NOLOAD) : { *(.bss .bss.* .sbss .sbss.* COMMON) }
/DISCARD/ : { *(.MIPS.abiflags .reginfo .pdr .comment .note* .mdebug* .llvm_addrsig .eh_frame*) } }'''

# Kolejnosc goracych funkcji (test/layout_video.py): dobrana na nagraniu z auta tak, zeby kod dekodera jak najrzadziej wypadal z 16 KB pamieci podrecznej.
LAYOUT = Path(os.environ.get('HY_LAYOUT', R / 'layout.txt')); HOT = LAYOUT.read_text().split() if LAYOUT.exists() else []
FAST = set(os.environ.get('HY_FAST', 'h264dsp h264idct h264qpel h264chroma').split())      # petle, w ktorych liczy sie liczba instrukcji; reszta -Os, bo liczy sie rozmiar


LC = inc / 'libc/include'; CC = ['-target', 'mipsel-none-elf', '-march=mips32', '-mabi=32', '-msoft-float', '-mno-abicalls', '-fno-pic', '-G0', '-ffreestanding', '-fno-stack-protector', '-fno-unwind-tables', '-fno-asynchronous-unwind-tables', '-ffunction-sections', '-fdata-sections',
      '-Os', '-fno-math-errno', '-fno-signed-zeros', '-std=c99', '-w', '-D_ISOC99_SOURCE', '-DHAVE_AV_CONFIG_H', '-D__linux__', '-D__gnu_linux__']


def members(a):
    """Nazwy plikow w archiwum .a: ta sama lista co w bibliotece sprawdzonej w radiu."""
    i = 8; ext = b''; o = []
    while i < len(a):
        n = a[i:i + 16].decode().strip(); z = int(a[i + 48:i + 58])
        if n == '//': ext = a[i + 60:i + 60 + z]
        elif n != '/': o.append(ext[int(n[1:]):].split(b'/')[0].decode() if n[1:].isdigit() else n.rstrip('/'))
        i += 60 + z + (z & 1)
    return o


def avcodec():
    opt = CC + os.environ.get('HY_FFOPT', '').split(); S = FF / 'ffmpeg-2.8.22'; d = R.parent / 'build/ff' / hashlib.sha1((' '.join(opt + sorted(FAST) + ['cavlc']) + Path(ff_radio.__file__).read_text(encoding='utf-8')).encode()).hexdigest()[:10]; (d / 'libavutil').mkdir(parents=True, exist_ok=True)
    (d / 'config.h').write_text((FF / 'cross/config.h').read_text().replace('#define HAVE_FAST_CLZ 0', '#define HAVE_FAST_CLZ 1')); (d / 'libavutil/ffversion.h').write_text('#define FFMPEG_VERSION "2.8.22"\n')
    for n, f in ff_radio.PATCH.items(): (d / 'libavcodec').mkdir(exist_ok=True); (d / 'libavcodec' / n).write_text(f((S / 'libavcodec' / n).read_text(encoding='latin-1')), encoding='latin-1')
    for q in (S / 'libavcodec').glob('*.[ch]'):                                # kopia, zeby #include "h264.h" trafial w zmieniony plik
        if not (d / 'libavcodec' / q.name).exists(): (d / 'libavcodec' / q.name).write_bytes(q.read_bytes())
    dirs = [x for q in [FF / 'cross/shim', inc / 'include'] + [LC / n for n in ('mipsel-linux-gnueabi', 'generic-glibc', 'mips-linux-any', 'any-linux-any')] for x in ('-isystem', str(q))]; names = members((FF / 'cross/bin/libavcodec_mips.a').read_bytes())
    def one(n):
        if not (d / n).exists(): sp.run([*Z, 'clang', *opt, *(['-O2'] if n[:-2] in FAST else []), *(['-fno-function-sections'] if n == 'h264_cavlc.o' else []), '-I' + str(d), '-I' + str(S), *dirs, '-c', str(d / 'libavcodec' / (n[:-2] + '.c')), '-o', str(d / (n + '.tmp'))], check=True); (d / (n + '.tmp')).replace(d / n)
        return d / n
    with ThreadPoolExecutor(6) as ex: return list(ex.map(one, names))


def main(out=R.parent / 'build/HyundaiCPVideo.exe'):
    with tempfile.TemporaryDirectory() as td:
        d = Path(td); lib = FF / 'cross/bin'; run = lambda *a: sp.run([*Z, *map(str, a)]).returncode and sys.exit('budowa: ' + str(a[0]))
        for n in ('CPVideo32', 'runtime'): run('clang', *FL, '-c', R / (n + '.c'), '-o', d / (n + '.o'))
        (d / 'd.ld').write_text('SECTIONS { /DISCARD/ : { *(.pdr) } }')
        run('ld.lld', '-m', 'elf32ltsmip', '-r', '--gc-sections', '-u', 'DiagEntry', '-T', d / 'd.ld', d / 'CPVideo32.o', d / 'runtime.o', '--start-group', *avcodec(), lib / 'libavutil_mips.a', '--end-group', '-o', d / 'all.o')
        names = sorted(n for n, (_, _, x) in elf_read(d / 'all.o')[3].items() if x == 0 and n != '_gp_disp'); bad = [n for n in names if ALIAS.get(n, n) not in EXPORTS]; assert not bad, bad
        o = [EXPORTS[ALIAS.get(n, n)] for n in names]; a = ['.set noreorder', '.set noat', '.text']
        for i, n in enumerate(names): a += ['.globl ' + n, n + ':', 'lui $25,%%hi(__iat+%d)' % (4 * i), 'lw $25,%%lo(__iat+%d)($25)' % (4 * i), 'nop', 'jr $25', 'nop']
        words = ['.word %d' % (0x80000000 | x) for x in o] + ['.word 0']
        a += ['.section .idata,"aw",@progbits', '.balign 4', '.globl __import_desc', '__import_desc:', '.word __ilt-0x10000,0,0,__dll-0x10000,__iat-0x10000', '.space 20', '__ilt:', *words, '.globl __iat', '__iat:', *words, '.globl __iat_end', '__iat_end:', '__dll:', '.asciz "COREDLL.dll"']
        (d / 'i.s').write_text('\n'.join(a) + '\n'); run('clang', *FL[:9], '-c', d / 'i.s', '-o', d / 'i.o'); (d / 'l.ld').write_text(LDS.replace('HOT', ' '.join('. = ALIGN(32); *(.text.%s)' % x for x in HOT)))
        run('ld.lld', '-m', 'elf32ltsmip', '-static', '-T', d / 'l.ld', d / 'all.o', d / 'i.o', '-o', d / 'x.elf'); pe_pack(d / 'x.elf', out); out.with_suffix('.elf').write_bytes((d / 'x.elf').read_bytes()); print('importy:', ' '.join(names))


if __name__ == '__main__': main(*map(Path, sys.argv[1:]))
