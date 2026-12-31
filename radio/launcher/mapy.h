/* The maps of the factory navigation: \\Storage Card4\\LGENavi, folders LIMF and TDP (about 4.6 GB of 5.26 GB). Included into HyundaiNav.c.
 *
 * What was read in the firmware 8.2.6 (2026-12-27, analysis only, none of it tried in a car yet):
 *  - the maps are read by eXpedi_CE.exe, its le_dal.dll and by OBSERVER.exe and WRAITH.exe, which eXpedi_CE.exe starts; our launcher is in its place;
 *  - Lisa looks at start whether the folder LIMF exists and only stores the answer (nothing reads it); the start of the navigation depends on the
 *    program file. Lisa, Snowball and Barney show the version from LIMF\\mapdb_ver.txt and skip it when it is not there;
 *  - the official update (Abraham.exe) with map files on the stick formats the partition Part03 first and unpacks the maps after that, so it needs
 *    nothing of the old ones; a missing version file means "older" to it. The format also takes the music from that card.
 * MapyRadia.exe works in two steps: 1. the folders get another name, nothing is deleted, an empty LIMF stays; the radio is tried without maps and
 * the same program puts them back. 2. only then, asked twice, the renamed folders are deleted. Nothing else is ever touched. */
#define MAP_DIR L"\\Storage Card4\\LGENavi"
#define MAP_VER MAP_DIR L"\\LIMF\\mapdb_ver.txt"
static const WCHAR*const map_on[2]={MAP_DIR L"\\TDP",MAP_DIR L"\\LIMF"},*const map_off[2]={MAP_DIR L"\\TDP_wylaczone",MAP_DIR L"\\LIMF_wylaczone"};      /* LIMF last: it says whether there are maps */
static const WCHAR*const map_del[2]={MAP_DIR L"\\TDP_kasowane",MAP_DIR L"\\LIMF_kasowane"};      /* being deleted: never switched on again, a break only means "go on" */
typedef struct {DWORD lo,hi;} ULI_;BOOL GetDiskFreeSpaceExW(const WCHAR*,ULI_*,ULI_*,ULI_*);
static DWORD map_files,map_kb,map_left;static HANDLE map_list=INVALID_HANDLE_VALUE;
static DWORD map_free(void){ULI_ a,b,c;return GetDiskFreeSpaceExW(L"\\Storage Card4",&a,&b,&c)?a.hi<<12|a.lo>>20:0;}
static void map_put(const WCHAR*s){DWORD w;if(map_list!=INVALID_HANDLE_VALUE)WriteFile(map_list,s,wlen(s)*2,&w,0);}
/* Counts (and lists) or deletes everything below a folder. */
static void map_walk(const WCHAR*dir,BOOL del,DWORD depth){
 static WIN32_FIND_DATAW f;WCHAR p[MAX_PATH],s[MAX_PATH+40];HANDLE h;DWORD n=wlen(dir);BOOL more,sub;
 if(depth>8||n>MAX_PATH-80)return;
 p[0]=0;wcat(p,dir);wcat(p,L"\\*");h=FindFirstFileW(p,&f);if(h==INVALID_HANDLE_VALUE)return;
 do{
  if(f.cFileName[0]==L'.'||n+wlen(f.cFileName)+2>=MAX_PATH){more=FindNextFileW(h,&f);continue;}
  p[n+1]=0;wcat(p,f.cFileName);sub=(f.dwFileAttributes&0x10)!=0;
  if(sub){map_walk(p,del,depth+1);if(del&&!RemoveDirectoryW(p))map_left++;}
  else if(del){if(!DeleteFileW(p))map_left++;}
  else{map_files++;map_kb+=f.nFileSizeHigh*4194304UL+(f.nFileSizeLow+1023)/1024;s[0]=0;wcat(s,p+wlen(MAP_DIR)+1);wcat(s,L" ");wdec(s,f.nFileSizeLow);wcat(s,L"\r\n");map_put(s);}
  more=FindNextFileW(h,&f);
 }while(more);
 FindClose(h);
}
static void map_count(const WCHAR*const*d){map_files=map_kb=0;map_walk(d[0],FALSE,0);map_walk(d[1],FALSE,0);}
