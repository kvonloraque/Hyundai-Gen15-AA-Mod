/* Minimal PNG: reads 8-bit RGBA, not interlaced (the radio's icons); writes the same with stored (uncompressed) data. */
#define PNG_RAW (756UL*4*60+110)               /* the largest icon of the radio, with the filter bytes */
static DWORD crc_tab[256];
__attribute__((noinline)) static void crc_init(void){DWORD i,k,c;for(i=0;i<256;i++){c=i;for(k=0;k<8;k++)c=(c&1)?(c>>1)^0xEDB88320UL:c>>1;crc_tab[i]=c;}}
__attribute__((noinline)) static DWORD crc_add(DWORD c,const BYTE*p,DWORD n){while(n--)c=crc_tab[(c^*p++)&255]^(c>>8);return c;}      /* start ~0, finish ~ */
static DWORD be32(const BYTE*p){return ((DWORD)p[0]<<24)|((DWORD)p[1]<<16)|((DWORD)p[2]<<8)|p[3];}
static void pbe(BYTE*p,DWORD v){p[0]=(BYTE)(v>>24);p[1]=(BYTE)(v>>16);p[2]=(BYTE)(v>>8);p[3]=(BYTE)v;}
static const BYTE*z_in;static DWORD z_n,z_at,z_buf,z_bits;static BOOL z_bad;
static DWORD z_get(DWORD n){DWORD v;while(z_bits<n){if(z_at>=z_n){z_bad=TRUE;return 0;}z_buf|=(DWORD)z_in[z_at++]<<z_bits;z_bits+=8;}v=z_buf&((1UL<<n)-1);z_buf>>=n;z_bits-=n;return v;}
typedef struct {WORD count[16],sym[288];} HUFF;
static void z_tree(HUFF*h,const BYTE*len,DWORD n){DWORD i,o[16];for(i=0;i<16;i++)h->count[i]=0;for(i=0;i<n;i++)h->count[len[i]]++;o[1]=0;for(i=1;i<15;i++)o[i+1]=o[i]+h->count[i];for(i=0;i<n;i++)if(len[i])h->sym[o[len[i]]++]=(WORD)i;}
static DWORD z_sym(const HUFF*h){LONG code=0,first=0,index=0,c;DWORD k;for(k=1;k<16;k++){code|=(LONG)z_get(1);if(z_bad)return 0;c=h->count[k];if(code-c<first)return h->sym[index+(code-first)];index+=c;first=(first+c)<<1;code<<=1;}z_bad=TRUE;return 0;}
/* zlib stream -> exactly size bytes */
static BOOL z_unpack(const BYTE*in,DWORD n,BYTE*out,DWORD size){
 static const WORD lb[29]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258},db[30]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
 static const BYTE le[29]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0},de[30]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13},ord[19]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
 static HUFF l,d;static BYTE len[320];DWORD o=0,last,type,i,s,nl,nd,nc,k,v;
 if(n<6||(in[0]&15)!=8||(in[1]&32))return FALSE;
 z_in=in+2;z_n=n-2;z_at=z_buf=z_bits=0;z_bad=FALSE;
 do{
  last=z_get(1);type=z_get(2);if(z_bad)return FALSE;
  if(type==0){
   z_buf=z_bits=0;if(z_at+4>z_n)return FALSE;k=z_in[z_at]|((DWORD)z_in[z_at+1]<<8);z_at+=4;if(z_at+k>z_n||o+k>size)return FALSE;
   while(k--)out[o++]=z_in[z_at++];
   continue;}
  if(type==3)return FALSE;
  if(type==1){for(i=0;i<144;i++)len[i]=8;for(;i<256;i++)len[i]=9;for(;i<280;i++)len[i]=7;for(;i<288;i++)len[i]=8;z_tree(&l,len,288);for(i=0;i<30;i++)len[i]=5;z_tree(&d,len,30);}
  else{
   nl=z_get(5)+257;nd=z_get(5)+1;nc=z_get(4)+4;if(nl>286||nd>30)return FALSE;
   for(i=0;i<19;i++)len[i]=0;
   for(i=0;i<nc;i++)len[ord[i]]=(BYTE)z_get(3);
   z_tree(&l,len,19);
   for(i=0;i<nl+nd;){s=z_sym(&l);if(z_bad)return FALSE;if(s<16){len[i++]=(BYTE)s;continue;}
    v=0;if(s==16){if(!i)return FALSE;v=len[i-1];k=3+z_get(2);}else if(s==17)k=3+z_get(3);else k=11+z_get(7);
    if(i+k>nl+nd)return FALSE;
    while(k--)len[i++]=(BYTE)v;}
   {static HUFF t;z_tree(&t,len,nl);z_tree(&d,len+nl,nd);for(i=0;i<16;i++)l.count[i]=t.count[i];for(i=0;i<288;i++)l.sym[i]=t.sym[i];}
  }
  for(;;){s=z_sym(&l);if(z_bad)return FALSE;
   if(s<256){if(o>=size)return FALSE;out[o++]=(BYTE)s;continue;}
   if(s==256)break;
   s-=257;if(s>=29)return FALSE;k=lb[s]+z_get(le[s]);s=z_sym(&d);if(z_bad||s>=30)return FALSE;v=db[s]+z_get(de[s]);
   if(z_bad||v>o||o+k>size)return FALSE;
   while(k--){out[o]=out[o-v];o++;}}
 }while(!last);
 return o==size;
}
static BYTE paeth(LONG a,LONG b,LONG c){LONG p=a+b-c,x=p>a?p-a:a-p,y=p>b?p-b:b-p,z=p>c?p-c:c-p;return (BYTE)(x<=y&&x<=z?a:y<=z?b:c);}
static BYTE png_idat[16384],png_raw[PNG_RAW];
/* Recolours a PNG (colours as in the palettes, alpha kept). Returns the new length, 0 = not a PNG this code knows. */
static DWORD png_recolor(const BYTE*p,DWORD n,BYTE*out,DWORD room,DWORD(*color)(DWORD)){
 static const BYTE sig[8]={137,80,78,71,13,10,26,10};DWORD at=8,k,w,h,z=0,i,y,x,st,raw,o,c,a=1,b=0;BYTE*q,*u;
 for(i=0;i<8;i++)if(n<57||p[i]!=sig[i])return 0;
 w=be32(p+16);h=be32(p+20);if(p[24]!=8||p[25]!=6||p[28]||!w||!h||w>756||h>110)return 0;
 st=w*4+1;raw=st*h;if(raw>sizeof(png_raw))return 0;
 while(at+12<=n){k=be32(p+at);if(k>n||at+12+k>n)return 0;if(be32(p+at+4)==0x49444154UL){if(z+k>sizeof(png_idat))return 0;for(i=0;i<k;i++)png_idat[z++]=p[at+8+i];}at+=12+k;}
 if(!z_unpack(png_idat,z,png_raw,raw))return 0;
 for(y=0;y<h;y++){q=png_raw+y*st+1;u=y?q-st:0;
  for(x=0;x<w*4;x++){LONG l=x>3?q[x-4]:0,t=u?u[x]:0,tl=u&&x>3?u[x-4]:0;
   switch(q[-1]){case 0:break;case 1:q[x]+=(BYTE)l;break;case 2:q[x]+=(BYTE)t;break;case 3:q[x]+=(BYTE)((l+t)>>1);break;case 4:q[x]+=paeth(l,t,tl);break;default:return 0;}}}
 for(y=0;y<h;y++){q=png_raw+y*st;q[0]=0;q++;for(x=0;x<w;x++,q+=4)if(q[3]){c=color(((DWORD)q[0]<<16)|((DWORD)q[1]<<8)|q[2]);q[0]=(BYTE)(c>>16);q[1]=(BYTE)(c>>8);q[2]=(BYTE)c;}}
 /* signature, IHDR as it was, one IDAT of stored blocks, IEND */
 z=2+raw+5*((raw+65534)/65535)+4;if(33+12+z+12>room)return 0;
 for(i=0;i<33;i++)out[i]=p[i];
 o=33;pbe(out+o,z);o+=4;q=out+o;out[o++]='I';out[o++]='D';out[o++]='A';out[o++]='T';out[o++]=0x78;out[o++]=1;
 for(at=0;at<raw;){k=raw-at;if(k>65535)k=65535;out[o++]=at+k==raw;out[o++]=(BYTE)k;out[o++]=(BYTE)(k>>8);out[o++]=(BYTE)~k;out[o++]=(BYTE)(~k>>8);
  for(i=0;i<k;i++){BYTE v=png_raw[at+i];out[o++]=v;a+=v;if(a>=65521)a-=65521;b+=a;if(b>=65521)b-=65521;}
  at+=k;}
 pbe(out+o,(b<<16)|a);o+=4;pbe(out+o,~crc_add(~0UL,q,z+4));o+=4;
 {static const BYTE end[12]={0,0,0,0,'I','E','N','D',0xAE,0x42,0x60,0x82};for(i=0;i<12;i++)out[o++]=end[i];}
 return o;
}
