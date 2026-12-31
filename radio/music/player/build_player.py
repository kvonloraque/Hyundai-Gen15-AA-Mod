"""Builds a WinCE MIPS II program for the radio with zig clang (same fixed-base PE packer as the
Android Auto player: radio/player/build_exe.py). Adds the player's include folders and -O2.
Usage: python -I build_player.py src/file.c build/File.exe"""
import argparse, sys, tempfile, subprocess as sp
from pathlib import Path
HERE = Path(__file__).resolve().parent
PLAY = HERE.parents[1] / 'player'
sys.path.insert(0, str(PLAY))
import build_exe as B  # noqa: E402

INCLUDES = [HERE / 'src', HERE / 'include_ce', HERE.parent / 'third_party' / 'libmad-0.15.1b',
            HERE.parents[1] / 'launcher', PLAY / 'src']


def build(source, out, opt='-O2'):
    import ziglang
    flags = ['-isystem', str(Path(ziglang.__file__).parent / 'lib/include'), '-target', 'mipsel-none-elf', '-march=mips2',
             '-mabi=32', '-mno-abicalls', '-fno-pic', '-G0', '-msoft-float', '-fshort-wchar', '-ffreestanding',
             '-fno-stack-protector', '-fno-unwind-tables', '-fno-asynchronous-unwind-tables', '-fno-builtin', opt]
    inc = [a for p in INCLUDES for a in ('-I', str(p))]
    with tempfile.TemporaryDirectory() as td:
        d = Path(td); obj = d / 'main.o'; asm = d / 'imports.s'; imp = d / 'imports.o'; elf = d / 'main.elf'; lds = d / 'link.ld'
        sp.run([sys.executable, '-m', 'ziglang', 'clang', *flags, '-std=gnu11', '-Wall', '-Wno-unused-function',
                '-Wno-unused-but-set-variable', *inc, '-c', str(source), '-o', str(obj)], check=True)
        _, _, _, syms = B.elf_read(obj); names = sorted(n for n, (_, _, ndx) in syms.items() if ndx == 0)
        missing = [n for n in names if n not in B.EXPORTS]
        if missing:
            raise SystemExit('Not in the radio coredll: ' + ', '.join(missing))
        lines = ['.set noreorder', '.set noat', '.text']
        for i, n in enumerate(names):
            lines += [f'.globl {n}', f'{n}:', f'lui $8,%hi(__iat+{i*4})', f'lw $8,%lo(__iat+{i*4})($8)', 'jr $8', 'nop']
        lines += ['.section .idata,"aw",@progbits', '.balign 4', '.globl __import_desc', '__import_desc:',
                  '.word __ilt-0x10000,0,0,__dll-0x10000,__iat-0x10000', '.space 20', '__ilt:']
        lines += [f'.word {0x80000000 | B.EXPORTS[n]}' for n in names] + ['.word 0', '.globl __iat', '__iat:']
        lines += [f'.word {0x80000000 | B.EXPORTS[n]}' for n in names] + ['.word 0', '.globl __iat_end', '__iat_end:', '__dll:', '.asciz "COREDLL.dll"']
        asm.write_text('\n'.join(lines) + '\n')
        sp.run([sys.executable, '-m', 'ziglang', 'clang', *flags, '-c', str(asm), '-o', str(imp)], check=True)
        lds.write_text('ENTRY(DiagEntry)\nSECTIONS { . = 0x11000; .text : { *(.text .text.*) } . = ALIGN(4096); .rdata : { *(.rodata .rodata.*) } . = ALIGN(4096); .data : { *(.data .data.* .sdata .sdata.*) *(.idata) *(.got) } . = ALIGN(4096); .bss (NOLOAD) : { *(.bss .bss.* .sbss .sbss.* COMMON) } /DISCARD/ : { *(.MIPS.abiflags .reginfo .pdr .comment .note* .mdebug* .llvm_addrsig .eh_frame*) } }\n')
        sp.run([sys.executable, '-m', 'ziglang', 'ld.lld', '-m', 'elf32ltsmip', '-static', '-T', str(lds), str(obj), str(imp), '-o', str(elf)], check=True)
        print('Imports:', names)
        out.parent.mkdir(parents=True, exist_ok=True)
        B.pe_pack(elf, out)
        out.with_suffix('.elf').write_bytes(elf.read_bytes())


if __name__ == '__main__':
    p = argparse.ArgumentParser(); p.add_argument('source', type=Path); p.add_argument('output', type=Path)
    p.add_argument('--opt', default='-O2'); a = p.parse_args(); build(a.source, a.output, a.opt)
