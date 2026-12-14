/* Only this process's known reconstructed renderer IAT. No code-page patching. */
int ExtEscape(HDC,int,int,const void*,int,void*);LONG InterlockedIncrement(volatile LONG*);void SetLastError(DWORD);
typedef int(*ESCAPE_FN)(HDC,int,int,const void*,int,void*);
typedef BOOL(*DIO_FN)(HANDLE,DWORD,void*,DWORD,void*,DWORD,DWORD*,void*);
typedef struct{DWORD code,size,words[8],result,error;} ESC_RECORD;
static ESC_RECORD escape_records[128];static volatile LONG escape_count,ite_count,ite_failures,present_count;
static ESCAPE_FN original_escape;static DIO_FN original_dio;static DWORD*escape_iat,*dio_iat;
static DWORD ite_last_error;static DWORD renderer_plane=0xffffffffU,last_frame_physical;static BOOL renderer_created,overlay_enabled;static DWORD display_mode;static HDC overlay_dc;
static int trace_escape(HDC dc,int code,int bytes,const void*input,int outbytes,void*output){LONG n;DWORD j;int ret;DWORD error;ESC_RECORD*r=0;
 n=InterlockedIncrement(&escape_count);if(n>0&&n<=128){r=&escape_records[n-1];r->code=(DWORD)code;r->size=(DWORD)bytes;for(j=0;j<8;j++)r->words[j]=(input&&bytes>=(int)((j+1)*4))?((const DWORD*)input)[j]:0;}
 ret=original_escape(dc,code,bytes,input,outbytes,output);error=GetLastError();if(r){r->result=(DWORD)ret;r->error=error;}
 if(code==0x00229c4c&&bytes==32&&input&&ret>0){renderer_plane=*(const DWORD*)input;renderer_created=TRUE;}
 if(code==0x00229c54&&bytes==12&&input&&ret>0&&*(const DWORD*)input==renderer_plane){last_frame_physical=((const DWORD*)input)[2];InterlockedIncrement(&present_count);}
 SetLastError(error);return ret;
}
static BOOL trace_dio(HANDLE h,DWORD code,void*in,DWORD inbytes,void*out,DWORD outbytes,DWORD*returned,void*ov){BOOL ok=original_dio(h,code,in,inbytes,out,outbytes,returned,ov);DWORD error=GetLastError();if(code==0x00232008){InterlockedIncrement(&ite_count);if(!ok){ite_last_error=error;InterlockedIncrement(&ite_failures);}}SetLastError(error);return ok;}
static __attribute__((noinline)) BOOL install_trace(HMODULE h){DWORD base;DWORD*gc;HMODULE core;FARPROC e,d;
 gc=(DWORD*)GetProcAddressW(h,L"DllGetClassObject");core=GetModuleHandleW(L"coredll.dll");if(!gc||!core)return FALSE;
 if(gc[0]!=0x27bdffd8U||gc[1]!=0xafbf0024U||gc[2]!=0xafb40010U||gc[3]!=0xafb30014U)return FALSE;
 base=(DWORD)gc-0x10e80U;escape_iat=(DWORD*)(base+0x1e03cU);dio_iat=(DWORD*)(base+0x1e02cU);
 e=GetProcAddressW(core,L"ExtEscape");d=GetProcAddressW(core,L"DeviceIoControl");if(!e||!d||*escape_iat!=(DWORD)e||*dio_iat!=(DWORD)d){escape_iat=dio_iat=0;return FALSE;}
 original_escape=(ESCAPE_FN)e;original_dio=(DIO_FN)d;*escape_iat=(DWORD)trace_escape;*dio_iat=(DWORD)trace_dio;return TRUE;
}
static __attribute__((noinline)) void try_enable_overlay(void){HDC dc;DWORD plane=1;int result;
 if(display_mode==0||overlay_enabled||!renderer_created||renderer_plane!=1||present_count<=0||!last_frame_physical)return;
 dc=GetDC(0);if(!dc)return;
 /* GEN15 handler refuses plane 1 changes while REAR ON. Never address plane 0/3. */
 result=ExtEscape(dc,0x00229c44,4,&plane,0,0);if(result>0)overlay_dc=dc;else ReleaseDC(0,dc);field(L"Controlled plane 1 enable result: ",(DWORD)result);flush();overlay_enabled=result>0;
}
static __attribute__((noinline)) void hide_owned_overlay(void){HDC dc;DWORD plane=1;if(!overlay_enabled)return;dc=overlay_dc;if(dc){field(L"Controlled plane 1 hide result: ",(DWORD)ExtEscape(dc,0x00229c48,4,&plane,0,0));ReleaseDC(0,dc);flush();}overlay_enabled=FALSE;overlay_dc=0;}
static __attribute__((noinline)) void remove_trace(void){if(escape_iat&&*escape_iat==(DWORD)trace_escape)*escape_iat=(DWORD)original_escape;if(dio_iat&&*dio_iat==(DWORD)trace_dio)*dio_iat=(DWORD)original_dio;escape_iat=dio_iat=0;}
static void report_trace(void){DWORD i,j,n=escape_count>128?128:(DWORD)escape_count;
 field(L"Display mode (case index + 1, all controlled enable): ",display_mode);field(L"Renderer ExtEscape calls: ",(DWORD)escape_count);field(L"Captured overlay creation: ",renderer_created);field(L"Captured plane: ",renderer_plane);field(L"Accepted frame address submissions: ",(DWORD)present_count);hexfield(L"Last frame physical address: ",last_frame_physical);field(L"ITE submit calls: ",(DWORD)ite_count);field(L"ITE submit BOOL failures: ",(DWORD)ite_failures);field(L"Last failed ITE error: ",ite_last_error);flush();
 for(i=0;i<n;i++){field(L"Escape record: ",i);hexfield(L"Escape code: ",escape_records[i].code);field(L"Input bytes: ",escape_records[i].size);for(j=0;j<8&&j*4<escape_records[i].size;j++)hexfield(L"Input DWORD: ",escape_records[i].words[j]);hexfield(L"Escape result: ",escape_records[i].result);field(L"Escape last error (not authoritative on success): ",escape_records[i].error);flush();}
}
