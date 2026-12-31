"""Experimental MIPSII CE DLL packer. Relocations come from ELF --emit-relocs,
not pointer scanning. Only R_MIPS_32/26/HI16/LO16 are supported; reject all others.
No CE unwind metadata. This is a diagnostic prototype, not an SDK replacement.
"""
from pathlib import Path
import struct as st,subprocess as sp,json,tempfile,hashlib,sys
from build_exe import elf_read,align,EXPORTS,BASE
ROOT=Path(__file__).resolve().parent
NAMES=sorted(['HYTLS_Open','HYTLS_Feed','HYTLS_Drain','HYTLS_Step','HYTLS_Write','HYTLS_Read','HYTLS_HandshakeDone','HYTLS_PeerFlags','HYTLS_LastError','HYTLS_Close','HYTLS_SelfTest'])
def build(names=None,dll='HyundaiTLS15.dll',root=None):
 global NAMES,ROOT
 if names:NAMES=sorted(names)
 if root:ROOT=Path(root)
 import ziglang
 flags=['-isystem',str(Path(ziglang.__file__).parent/'lib/include'),'-target','mipsel-none-elf','-march=mips2','-mabi=32','-mno-abicalls','-fno-pic','-G0','-msoft-float','-fshort-wchar','-ffreestanding','-fno-stack-protector','-fno-unwind-tables','-fno-asynchronous-unwind-tables','-fno-builtin','-O1']
 clang=[sys.executable,'-m','ziglang','clang'];lld=[sys.executable,'-m','ziglang','ld.lld']
 with tempfile.TemporaryDirectory() as td:
  d=Path(td);obj=d/'main.o';asm=d/'tables.s';tab=d/'tables.o';elf=d/'dll.elf';lds=d/'link.ld'
  obj=ROOT/'combined.o'
  _,_,_,syms=elf_read(obj);imports=sorted(n for n,(_,_,ndx) in syms.items() if ndx==0);assert imports and all(n in EXPORTS for n in imports),imports
  lines=['.set noreorder','.set noat','.text']
  for i,n in enumerate(imports):lines += [f'.globl {n}',f'{n}:',f'lui $8,%hi(__iat+{i*4})',f'lw $8,%lo(__iat+{i*4})($8)','jr $8','nop']
  lines+=['.section .idata,"aw",@progbits','.balign 4','.globl __import_desc','__import_desc:', '.word __ilt-0x10000,0,0,__dll-0x10000,__iat-0x10000','.space 20','__ilt:']
  lines += [f'.word {0x80000000|EXPORTS[n]}' for n in imports]+['.word 0','.globl __iat','__iat:']+[f'.word {0x80000000|EXPORTS[n]}' for n in imports]+['.word 0','.globl __iat_end','__iat_end:','__dll:','.asciz "COREDLL.dll"','.globl __import_end','__import_end:']
  lines += ['.section .edata,"a",@progbits','.balign 4','.globl __export_desc','__export_desc:','.word 0,0','.short 0,0','.word __export_dll-0x10000,1',f'.word {len(NAMES)},{len(NAMES)}','.word __functions-0x10000,__names-0x10000,__ordinals-0x10000','__functions:']
  lines += [f'.word {n}-0x10000' for n in NAMES]+['__names:']+[f'.word __name{i}-0x10000' for i in range(len(NAMES))]+['__ordinals:']+[f'.short {i}' for i in range(len(NAMES))]+['__export_dll:',f'.asciz "{dll}"']
  for i,n in enumerate(NAMES):lines += [f'__name{i}:',f'.asciz "{n}"']
  lines += ['.globl __export_end','__export_end:'];asm.write_text('\n'.join(lines)+'\n')
  sp.run(clang+flags+['-c',str(asm),'-o',str(tab)],check=True)
  lds.write_text('ENTRY(DllMain)\nSECTIONS { . = 0x11000; .text : { *(.text .text.*) } . = ALIGN(4096); .rdata : { *(.rodata .rodata.*) } . = ALIGN(4096); .data : { *(.data .data.* .sdata .sdata.*) *(.idata) *(.got) } . = ALIGN(4096); .edata : { *(.edata) } . = ALIGN(4096); .bss (NOLOAD) : { *(.bss .bss.* .sbss .sbss.* COMMON) } /DISCARD/ : { *(.MIPS.abiflags .reginfo .pdr .comment .note* .mdebug* .llvm_addrsig .eh_frame*) } }\n')
  sp.run(lld+['-m','elf32ltsmip','-static','--emit-relocs','-T',str(lds),str(obj),str(tab),'-o',str(elf)],check=True)
  b,entry,sec,syms=elf_read(elf);sections=[]
  for name,flags in [('.text',0x60000020),('.rdata',0x40000040),('.data',0xc0000040),('.edata',0x40000040),('.bss',0xc0000080)]:
   if name not in sec or not sec[name][5]:continue
   s=sec[name];sections.append((name,s[3]-BASE,s[5],b[s[4]:s[4]+s[5]] if s[1]!=8 else b'',flags))
  image_end=align(sections[-1][1]+sections[-1][2],4096)
  def word(va,n=4):
   for name,rva,size,raw,flags in sections:
    if BASE+rva<=va and va+n<=BASE+rva+len(raw):return int.from_bytes(raw[va-BASE-rva:va-BASE-rva+n],'little')
   raise ValueError(hex(va))
  h=st.unpack_from('<16sHHIIIIIHHHHHH',b);sh=[st.unpack_from('<10I',b,h[6]+i*h[11]) for i in range(h[12])]
  reloc=[];details=[]
  for s in sh:
   if s[1]!=9 or not(sh[s[7]][2]&2):continue
   pending={}
   for p in range(s[4],s[4]+s[5],8):
    va,info=st.unpack_from('<II',b,p);typ=info&255;sym=info>>8;rva=va-BASE
    # PE import/export table fields are RVAs, not VAs, by explicit assembly.
    if syms['__import_desc'][0]<=va<syms['__import_end'][0] or syms['__export_desc'][0]<=va<syms['__export_end'][0]:continue
    if typ==0:continue
    if typ==5:pending.setdefault(sym,[]).append(va);continue
    if typ==6:
     lo=word(va,2);reloc.append((rva,2,None));details.append(dict(rva=rva,type=2))
     for hi in pending.pop(sym,[]):
      target=((word(hi,2)<<16)+(lo if lo<32768 else lo-65536))&0xffffffff
      assert BASE<=target<BASE+image_end,(hex(hi),hex(target))
      reloc.append((hi-BASE,4,lo));details.append(dict(rva=hi-BASE,type=4,low=lo,low_rva=rva,target=target))
    elif typ==2:
     target=word(va);assert BASE<=target<BASE+image_end,(hex(va),hex(target))
     reloc.append((rva,3,None));details.append(dict(rva=rva,type=3,target=target))
    elif typ==4:
     target=((va+4)&0xf0000000)|((word(va)&0x3ffffff)<<2);assert BASE<=target<BASE+image_end
     reloc.append((rva,5,None));details.append(dict(rva=rva,type=5,target=target))
    else:raise ValueError(('unsupported ELF relocation',typ,hex(va)))
   assert not pending,pending
  assert len({r for r,t,l in reloc})==len(reloc)
  pages={}
  for r,t,low in sorted(reloc):
   arr=pages.setdefault(r&~4095,[]);arr.append((t<<12)|(r&4095))
   if t==4:arr.append(low)
  data=bytearray()
  for page,arr in sorted(pages.items()):
   if len(arr)&1:arr.append(0)
   data+=st.pack('<II',page,8+len(arr)*2)+st.pack('<'+'H'*len(arr),*arr)
  assert data;sections.append(('.reloc',image_end,len(data),bytes(data),0x42000040))
  hsize=align(0x80+4+20+224+40*len(sections),512);offset=hsize;headers=bytearray();payload=bytearray()
  for name,va,size,raw,flags in sections:
   rs=align(len(raw),512);headers+=st.pack('<8s6I2HI',name.encode(),size,va,rs,offset if rs else 0,0,0,0,0,flags);payload+=raw+bytes(rs-len(raw));offset+=rs
  opt=bytearray(224)
  st.pack_into('<HBB9I6H4I2H6I',opt,0,0x10b,0,1,align(len(sections[0][3]),512),sum(align(len(s[3]),512) for s in sections if s[4]&0x40),sum(s[2] for s in sections if s[4]&0x80),entry-BASE,sections[0][1],sec['.data'][3]-BASE,BASE,4096,512,4,0,0,0,6,0,0,align(sections[-1][1]+sections[-1][2],4096),hsize,0,9,0,0x100000,0x1000,0x100000,0x1000,0,16)
  st.pack_into('<II',opt,96,syms['__export_desc'][0]-BASE,syms['__export_end'][0]-syms['__export_desc'][0]);st.pack_into('<II',opt,104,syms['__import_desc'][0]-BASE,40);st.pack_into('<II',opt,96+5*8,image_end,len(data));st.pack_into('<II',opt,96+12*8,syms['__iat'][0]-BASE,syms['__iat_end'][0]-syms['__iat'][0])
  dos=bytearray(0x80);dos[:2]=b'MZ';st.pack_into('<I',dos,0x3c,0x80)
  hdr=dos+b'PE\0\0'+st.pack('<HHIIIHH',0x166,len(sections),0,0,0,224,0x210e)+opt+headers
  out=ROOT/dll;out.write_bytes(hdr+bytes(hsize-len(hdr))+payload)
  (ROOT/dll).with_suffix('.elf').write_bytes(b);(ROOT/'dll_relocations.json').write_text(json.dumps(details,indent=2));(ROOT/'dll_symbols.json').write_text(json.dumps({n:v[0]-BASE for n,v in syms.items()},indent=2))
  print('Built',out.name,len(out.read_bytes()),'bytes;',len(reloc),'relocations; exports',NAMES);print('SHA256',hashlib.sha256(out.read_bytes()).hexdigest())
if __name__=='__main__':build()
