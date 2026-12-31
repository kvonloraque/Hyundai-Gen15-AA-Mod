/* USB103 v3: several attempts with one driver load, a verdict per attempt,
 * and an optional copy of the reports to a USB stick at the end.
 * Included into HyundaiDiag103.c after aa103.c. gen0 and round_no are
 * declared before bound_sample(). */
static DWORD reg,pin,node,t0,aoa_version,steps_sent,steps_ok;
static BOOL attempted,stable,idle,saved,fetchok,accessory,acc_bound,acc_sent,aa_reply;
static DWORD aa_major,aa_minor,aa_status;
static DWORD summarized=0xffffffffUL,best_rank,best_steps,best_round;

/* Same order as the USB100 verdict chain: higher is further. */
static DWORD verdict_rank(void){
 if(aa_verdict_code)return 20+aa_verdict_code;
 if(tls_verdict_code)return 10+tls_verdict_code;
 if(aa_reply&&tls_hello)return 9;
 if(aa_reply)return 8;
 if(acc_sent)return 7;
 if(accessory&&!acc_bound)return 6;
 if(accessory)return 5;
 if(steps_sent==S98_STEPS)return 4;
 if(steps_sent)return 3;
 return 1;
}
static void verdict_line(const WCHAR*prefix,DWORD rank,DWORD steps){
 static const WCHAR*const aa[]={L"",L"AA_SESSION_NO_DISCOVERY",L"AA_SERVICE_DISCOVERY_DONE",L"AA_CHANNELS_OPEN",
  L"AA_VIDEO_STARTED_NOT_CAPTURED",L"AA_VIDEO_CAPTURED",L"AA_VIDEO_PLAYED",L"AA_LIVE_VIDEO",L"AA_LIVE_VIDEO_AND_TOUCH"};
 static const WCHAR*const tl[]={L"",L"TLS_SERVER_HELLO",L"TLS_PHONE_CERTIFICATE_CAPTURED",L"TLS_HANDSHAKE_DONE",L"AA_AUTH_COMPLETE_SENT"};
 add(prefix);
 if(rank>20&&rank<=28)add(aa[rank-20]);
 else if(rank>10&&rank<=14)add(tl[rank-10]);
 else if(rank==9)add(L"TLS_CLIENT_HELLO_NO_REPLY");
 else if(rank==8)add(L"AA_VERSION_RESPONSE");
 else if(rank==7)add(L"AA_REQUEST_NO_RESPONSE");
 else if(rank==6)add(L"ACCESSORY_NOT_BOUND");
 else if(rank==5)add(L"ACCESSORY_MODE");
 else if(rank==4)add(L"START_SENT_NO_ACCESSORY");
 else if(rank==3){add(L"HANDSHAKE_STOPPED_AT_STEP_");dec(steps?steps-1:0);}
 else add(L"AOA_NOT_SENT");
 nl();
}
static void attempt_summary(void){
 DWORD rank=verdict_rank();
 summarized=round_no;
 add(L"\r\n--- ATTEMPT ");dec(round_no);add(L" SUMMARY ---\r\n");
 field(L"Stable samples: ",stable);
 field(L"AOA protocol version: ",aoa_version);field(L"Steps sent: ",steps_sent);field(L"Steps completed OK: ",steps_ok);
 hf(L"Accessory VID: ",packet.aoa.other_vid);hf(L"Accessory PID: ",packet.aoa.other_pid);
 field(L"ACC bound: ",acc_bound);field(L"AA request sent: ",acc_sent);field(L"AA reply valid: ",aa_reply);
 field(L"AA phone major: ",aa_major);field(L"AA phone minor: ",aa_minor);hf(L"AA version status: ",aa_status);
 add(L"Attempt ");dec(round_no);verdict_line(L" verdict: ",rank,steps_sent);
 if(rank>best_rank){best_rank=rank;best_steps=steps_sent;best_round=round_no;}
 checkpoint();
}

/* ---- copy to a USB stick --------------------------------------------------
 * The stick goes into the same USB socket after the phone is unplugged and
 * after CAP_STOP (our clients no longer accept devices; the radio's own
 * mass-storage driver mounts it). On this radio the stick is \MD (Stage27),
 * a folder that exists even without a stick (v3 waited for a NEW folder and
 * missed it). v4: a root folder that is new, or a known USB mount name (MD,
 * USB Disk, Hard Disk) that was empty at start and has entries now; after
 * 20 s also a known USB name with entries. Files go to <stick>\
 * <folder>_raporty\proba_NN (first free NN); nothing is overwritten. The
 * detection is written into the report before the report is copied. */
#define VOL_MAX 24
#define VOL_NAME 48
static WCHAR vol_start[VOL_MAX][VOL_NAME];static DWORD vol_start_n,vol_start_full[VOL_MAX];
static void wcat(WCHAR*d,const WCHAR*s);
static BOOL dir_has_entries(const WCHAR*name){WCHAR p[MAX_PATH];WIN32_FIND_DATAW fd;HANDLE h;p[0]=0;wcat(p,L"\\");wcat(p,name);wcat(p,L"\\*");
 h=FindFirstFileW(p,&fd);if(h==INVALID_HANDLE_VALUE)return FALSE;FindClose(h);return TRUE;}
static BOOL usb_name(const WCHAR*n){return same(n,L"MD")||same(n,L"USB Disk")||same(n,L"Hard Disk")||same(n,L"USB Storage");}
static DWORD list_root(WCHAR (*names)[VOL_NAME],DWORD max){
 WIN32_FIND_DATAW fd;HANDLE h;DWORD n=0,i;
 h=FindFirstFileW(L"\\*",&fd);if(h==INVALID_HANDLE_VALUE)return 0;
 do{
  if((fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&n<max){
   for(i=0;i<VOL_NAME-1&&fd.cFileName[i];i++)names[n][i]=fd.cFileName[i];names[n][i]=0;n++;
  }
 }while(FindNextFileW(h,&fd));
 FindClose(h);return n;
}
static void volumes_at_start(void){DWORD i;vol_start_n=list_root(vol_start,VOL_MAX);for(i=0;i<vol_start_n;i++)vol_start_full[i]=dir_has_entries(vol_start[i]);}
static int stick_pick(WCHAR (*now)[VOL_NAME],DWORD n,BOOL fallback){
 DWORD i,j;
 for(i=0;i<n;i++){
  if(same(now[i],L"Storage Card"))continue;
  for(j=0;j<vol_start_n;j++)if(same(now[i],vol_start[j]))break;
  if(j==vol_start_n)return (int)i;                                         /* new folder */
  if(usb_name(now[i])&&dir_has_entries(now[i])&&(fallback||!vol_start_full[j]))return (int)i;
 }
 return -1;
}
static void report_reopen(void){
 logh=CreateFileW(outpath,GENERIC_WRITE,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 if(logh!=INVALID_HANDLE_VALUE){SetFilePointer(logh,0,NULL,FILE_END);logok=TRUE;}
}
static void report_close(void){if(logh!=INVALID_HANDLE_VALUE){checkpoint();CloseHandle(logh);logh=INVALID_HANDLE_VALUE;}}
static void wcat(WCHAR*d,const WCHAR*s){while(*d)d++;while((*d++=*s++)!=0){}}
static void wnum(WCHAR*d,DWORD v,DWORD digits){WCHAR t[12];DWORD n=0;do{t[n++]=(WCHAR)(L'0'+v%10);v/=10;}while(v||n<digits);while(*d)d++;while(n)*d++=t[--n];*d=0;}
static BOOL copy_one(const WCHAR*dstdir,const WCHAR*name){
 WCHAR src[MAX_PATH],dst[MAX_PATH];
 sibling(src,name);dst[0]=0;wcat(dst,dstdir);wcat(dst,L"\\");wcat(dst,name);
 return CopyFileW(src,dst,TRUE);
}
static void copy_reports(void){
 WCHAR now[VOL_MAX][VOL_NAME],dir[MAX_PATH],pat[MAX_PATH],msg[400];WIN32_FIND_DATAW fd;HANDLE h;
 DWORD n=0,i,k,tries,copied=0,failed=0;int found=-1;
 if(MessageBoxW(NULL,L"Skopiowac raporty na pendrive?\r\nTAK: upewnij sie, ze telefon jest odlaczony, wloz pendrive do gniazda USB, odczekaj 10 s i nacisnij TAK.\r\nNIE: pomin (raporty zostaja w \\Storage Card\\" HY_FOLDER L").",L"Diag103 - kopia na pendrive",MB_YESNO)!=IDYES)return;
 for(;;){
  for(tries=0;tries<20&&found<0;tries++){
   n=list_root(now,VOL_MAX);found=stick_pick(now,n,FALSE);
   if(found<0)Sleep(1000);
  }
  if(found<0){n=list_root(now,VOL_MAX);found=stick_pick(now,n,TRUE);}
  if(found>=0)break;
  if(MessageBoxW(NULL,L"Nie widze pendrive'a. Wyjmij go, wloz ponownie, odczekaj 10 s i nacisnij Ponow.\r\nAnuluj = bez kopii.",L"Diag103 - kopia na pendrive",MB_RETRYCANCEL)!=IDRETRY){
   report_reopen();add(L"\r\n=== COPY TO USB STICK ===\r\nNo stick found. Root folders at start (name, had entries):\r\n");
   for(i=0;i<vol_start_n;i++){add(L" ");add(vol_start[i]);field(L" ",vol_start_full[i]);}
   add(L"Root folders now:\r\n");for(i=0;i<n;i++){add(L" ");add(now[i]);field(L" ",dir_has_entries(now[i]));}
   report_close();return;
  }
 }
 report_reopen();
 add(L"\r\n=== COPY TO USB STICK ===\r\nRoot folders at start (name, had entries):\r\n");
 for(i=0;i<vol_start_n;i++){add(L" ");add(vol_start[i]);field(L" ",vol_start_full[i]);}
 add(L"Root folders now:\r\n");for(i=0;i<n;i++){add(L" ");add(now[i]);field(L" ",dir_has_entries(now[i]));}
 add(L"Chosen: ");add(now[found]);nl();report_close();
 dir[0]=0;wcat(dir,L"\\");wcat(dir,now[found]);wcat(dir,L"\\" HY_FOLDER L"_raporty");CreateDirectoryW(dir,NULL);
 n=slen(dir);
 for(k=1;k<100;k++){dir[n]=0;wcat(dir,L"\\proba_");wnum(dir,k,2);if(GetFileAttributesW(dir)==0xffffffffUL)break;}
 if(k==100||!CreateDirectoryW(dir,NULL)){
  msg[0]=0;wcat(msg,L"Nie moge utworzyc folderu na pendrivie:\r\n");wcat(msg,dir);
  MessageBoxW(NULL,msg,L"Diag103 - kopia na pendrive",MB_OK);return;
 }
 sibling(pat,L"HyundaiDiag103-report*.txt");
 h=FindFirstFileW(pat,&fd);
 if(h!=INVALID_HANDLE_VALUE){do{if(!(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)){if(copy_one(dir,fd.cFileName))copied++;else failed++;}}while(FindNextFileW(h,&fd));FindClose(h);}
 {static const WCHAR*const extra[]={L"phone_video.haa",L"HyundaiPlay103-report.txt"};
  for(i=0;i<2;i++){sibling(pat,extra[i]);if(GetFileAttributesW(pat)!=0xffffffffUL){if(copy_one(dir,extra[i]))copied++;else failed++;}}}
 msg[0]=0;wcat(msg,L"Skopiowano plikow: ");wnum(msg,copied,1);wcat(msg,L", bledow: ");wnum(msg,failed,1);
 wcat(msg,L"\r\nFolder: ");wcat(msg,dir);wcat(msg,L"\r\nMozesz wyjac pendrive.");
 MessageBoxW(NULL,msg,L"Diag103 - kopia na pendrive",MB_OK);
}
