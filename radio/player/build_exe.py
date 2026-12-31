"""Experimental fixed-base WinCE MIPSII PE builder, Linux Clang + LLD.
No SDK libraries or proprietary compiler required. Integer/pointer ABI only.
"""
from pathlib import Path
import struct as st, subprocess as sp, json, tempfile, argparse, hashlib
ROOT=Path(__file__).resolve().parent
BASE=0x10000
EXPORTS={v:int(k) for k,v in json.loads((ROOT/'coredll_exports.json').read_text()).items()}

def run(*a):return sp.check_output(a,text=True)
def align(n,a):return (n+a-1)&~(a-1)
def elf_read(p):
    b=p.read_bytes();h=st.unpack_from('<16sHHIIIIIHHHHHH',b)
    assert h[0][:6]==b'\x7fELF\x01\x01' and h[2]==8
    sh=[st.unpack_from('<10I',b,h[6]+i*h[11]) for i in range(h[12])];s=sh[h[13]];names=b[s[4]:s[4]+s[5]]
    def cstr(data,i):return data[i:data.index(b'\0',i)].decode()
    secs={cstr(names,s[0]):s for s in sh};symbols={}
    for s in sh:
        if s[1]!=2:continue
        t=sh[s[6]];strings=b[t[4]:t[4]+t[5]]
        for i in range(s[4],s[4]+s[5],16):
            n,v,z,inf,o,ndx=st.unpack_from('<IIIBBH',b,i)
            if n:symbols[cstr(strings,n)]=(v,z,ndx)
    return b,h[4],secs,symbols

def pe_pack(elf,out):
    b,entry,sec,syms=elf_read(elf)
    assert entry==syms['DiagEntry'][0] and 0x11000<=entry
    sections=[]
    for name,flags in [('.text',0x60000020),('.rdata',0x40000040),('.data',0xc0000040),('.bss',0xc0000080)]:
        if name not in sec or not sec[name][5]:continue
        s=sec[name];va=s[3]-BASE;size=s[5];raw=b[s[4]:s[4]+size] if s[1]!=8 else b''
        assert va%4096==0 and va>=4096
        sections.append((name,va,size,raw,flags))
    assert len(sections)>=3
    for a,c in zip(sections,sections[1:]):assert align(a[1]+a[2],4096)<=c[1]
    for s in sec.values():
        if s[2]&2 and s[5] and s not in [sec[n] for n, *_ in sections]:raise ValueError('Unpacked allocated ELF section: '+str(s))
    hsize=align(0x80+4+20+224+40*len(sections),512);offset=hsize;headers=bytearray();payload=bytearray()
    for name,va,size,raw,flags in sections:
        rs=align(len(raw),512);off=offset if rs else 0
        headers+=st.pack('<8s6I2HI',name.encode(),size,va,rs,off,0,0,0,0,flags)
        payload+=raw+b'\0'*(rs-len(raw));offset+=rs
    opt=bytearray(224)
    st.pack_into('<HBB9I6H4I2H6I',opt,0,0x10b,0,1,
      align(len(sections[0][3]),512),sum(align(len(s[3]),512) for s in sections if s[4]&0x40),sum(s[2] for s in sections if s[4]&0x80),entry-BASE,sections[0][1],sec['.data'][3]-BASE,BASE,4096,512,
      4,0,0,0,6,0,0,align(sections[-1][1]+sections[-1][2],4096),hsize,0,9,0,0x100000,0x1000,0x100000,0x1000,0,16)
    st.pack_into('<II',opt,96+8,syms['__import_desc'][0]-BASE,40)
    st.pack_into('<II',opt,96+12*8,syms['__iat'][0]-BASE,syms['__iat_end'][0]-syms['__iat'][0])
    dos=bytearray(0x80);dos[:2]=b'MZ';st.pack_into('<I',dos,0x3c,0x80)
    hdr=dos+b'PE\0\0'+st.pack('<HHIIIHH',0x166,len(sections),0,0,0,224,0x10f)+opt+headers
    out.write_bytes(hdr+b'\0'*(hsize-len(hdr))+payload)
    print('PE:',out,'SHA256',hashlib.sha256(out.read_bytes()).hexdigest())

def build(source,out,extra=None,opt='-O1'):
    import ziglang,sys
    flags=['-isystem',str(Path(ziglang.__file__).parent/'lib/include'),'-target','mipsel-none-elf','-march=mips2','-mabi=32','-mno-abicalls','-fno-pic','-G0','-msoft-float','-fshort-wchar','-ffreestanding','-fno-stack-protector','-fno-unwind-tables','-fno-asynchronous-unwind-tables','-fno-builtin',opt]
    with tempfile.TemporaryDirectory() as td:
        d=Path(td);obj=d/'main.o';asm=d/'imports.s';imp=d/'imports.o';elf=d/'main.elf';lds=d/'link.ld'
        sp.run([sys.executable,'-m','ziglang','clang',*flags,'-std=c11','-Wall','-Wextra','-Wno-unused-function','-I',str(ROOT/'src'),'-c',str(source),'-o',str(obj)],check=True)
        if extra:                                                 # gotowy obiekt (np. TLS) wlaczony do programu zamiast osobnej DLL
            both=d/'both.o';sp.run([sys.executable,'-m','ziglang','ld.lld','-m','elf32ltsmip','-r',str(obj),str(extra),'-o',str(both)],check=True);obj=both
        _,_,_,syms=elf_read(obj);names=sorted(n for n,(_,_,ndx) in syms.items() if ndx==0)
        assert names and all(n in EXPORTS for n in names),names
        lines=['.set noreorder','.set noat','.text']
        for i,n in enumerate(names):lines += [f'.globl {n}',f'{n}:',f'lui $8,%hi(__iat+{i*4})',f'lw $8,%lo(__iat+{i*4})($8)','jr $8','nop']
        lines+=['.section .idata,"aw",@progbits','.balign 4','.globl __import_desc','__import_desc:', '.word __ilt-0x10000,0,0,__dll-0x10000,__iat-0x10000','.space 20','__ilt:']
        lines += [f'.word {0x80000000|EXPORTS[n]}' for n in names]+['.word 0','.globl __iat','__iat:']+[f'.word {0x80000000|EXPORTS[n]}' for n in names]+['.word 0','.globl __iat_end','__iat_end:','__dll:','.asciz "COREDLL.dll"']
        asm.write_text('\n'.join(lines)+'\n')
        sp.run([sys.executable,'-m','ziglang','clang',*flags,'-c',str(asm),'-o',str(imp)],check=True)
        lds.write_text('ENTRY(DiagEntry)\nSECTIONS { . = 0x11000; .text : { *(.text .text.*) } . = ALIGN(4096); .rdata : { *(.rodata .rodata.*) } . = ALIGN(4096); .data : { *(.data .data.* .sdata .sdata.*) *(.idata) *(.got) } . = ALIGN(4096); .bss (NOLOAD) : { *(.bss .bss.* .sbss .sbss.* COMMON) } /DISCARD/ : { *(.MIPS.abiflags .reginfo .pdr .comment .note* .mdebug* .llvm_addrsig .eh_frame*) } }\n')
        sp.run([sys.executable,'-m','ziglang','ld.lld','-m','elf32ltsmip','-static','-T',str(lds),str(obj),str(imp),'-o',str(elf)],check=True)
        print('Imports:',[(n,EXPORTS[n]) for n in names])
        pe_pack(elf,out)
        out.with_suffix('.elf').write_bytes(elf.read_bytes())
        print('Fixed image base; no relocations or WinCE SEH unwind metadata. Not a general-purpose CE linker.')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('source',type=Path);p.add_argument('output',type=Path);p.add_argument('extra',type=Path,nargs='?');p.add_argument('--opt',default='-O1');a=p.parse_args();build(a.source,a.output,a.extra,a.opt)
