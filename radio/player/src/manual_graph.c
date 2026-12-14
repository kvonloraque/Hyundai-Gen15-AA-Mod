/* Explicit graph: never invoke RenderFile, Render or Intelligent Connect. */
static const GUID cls_source={0xe436ebb5,0x524f,0x11ce,{0x9f,0x53,0,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID cls_ts={0x11f9b319,0x551c,0x4a7e,{0xa2,0xf4,0x55,0x28,0xaa,0xab,0xc7,0x16}};
static const GUID cls_ps={0xa2226a0b,0x89fe,0x42ec,{0x82,0x85,0x51,0xea,0xfa,0xdd,0xd6,0x28}};
static const GUID iid_file={0x56a868a6,0x0ad4,0x11ce,{0xb0,0x3a,0,0x20,0xaf,0x0b,0xa7,0x70}};
static const GUID type_stream={0xe436eb83,0x524f,0x11ce,{0x9f,0x53,0,0x20,0xaf,0x0b,0xa7,0x70}};
typedef LONG(*CREATE_FILTER)(const GUID*,COM*,DWORD,const GUID*,COM**);
static void free_type(MEDIA_TYPE*t,BOOL whole){void(*f)(void*)=(void(*)(void*))GetProcAddressW(media_ole,L"CoTaskMemFree");if(!t||!f)return;if(t->formatdata)f(t->formatdata);rel(t->unknown);if(whole)f(t);}
static void type_log(const MEDIA_TYPE*t){hexfield(L"Declared major Data1: ",t->major.a);hexfield(L"Declared subtype Data1: ",t->subtype.a);hexfield(L"Declared subtype Data2/3: ",((DWORD)t->subtype.b<<16)|t->subtype.c);hexfield(L"Declared format Data1: ",t->format.a);}
static BOOL is_stream(const GUID*g){const DWORD*a=(const DWORD*)g,*b=(const DWORD*)&type_stream;return a[0]==b[0]&&a[1]==b[1]&&a[2]==b[2]&&a[3]==b[3];}
static COM*free_pin(COM*f,LONG want){COM*en=0,*pin=0,*peer=0;DWORD i,got;LONG hr,dir;hr=((LONG(*)(COM*,COM**))f->v[10])(f,&en);if(hr<0||!en)return 0;
 for(i=0;i<32;i++){got=0;pin=0;hr=((LONG(*)(COM*,DWORD,COM**,DWORD*))en->v[3])(en,1,&pin,&got);if(hr!=0||got!=1||!pin)break;dir=-1;hr=((LONG(*)(COM*,LONG*))pin->v[9])(pin,&dir);peer=0;if(hr>=0&&dir==want){hr=((LONG(*)(COM*,COM**))pin->v[6])(pin,&peer);rel(peer);if(hr==(LONG)0x80040209){rel(en);return pin;}}rel(pin);}rel(en);return 0;
}
static void declared_types(COM*pin){COM*en=0;MEDIA_TYPE*t=0;DWORD i,got;LONG hr;hr=((LONG(*)(COM*,COM**))pin->v[12])(pin,&en);hexfield(L"EnumMediaTypes: ",(DWORD)hr);flush();if(hr<0||!en)return;for(i=0;i<16;i++){t=0;got=0;hr=((LONG(*)(COM*,DWORD,MEDIA_TYPE**,DWORD*))en->v[3])(en,1,&t,&got);if(hr!=0||got!=1||!t)break;type_log(t);free_type(t,TRUE);flush();}rel(en);}
static BOOL load_file(const WCHAR*file,DWORD index){COM*loader=0,*input=0,*en=0;MEDIA_TYPE*t=0,hint;DWORD i,got;LONG hr;BOOL have=FALSE,loaded=FALSE;
 zero(&hint,sizeof(hint));hint.major=type_stream;hint.fixed=TRUE;hint.samplesize=1;
 /* Prefer the parser's own advertised stream subtype; fall back to generic stream. */
 input=free_pin(demux,0);if(input){hr=((LONG(*)(COM*,COM**))input->v[12])(input,&en);hexfield(L"Demux input EnumMediaTypes: ",(DWORD)hr);flush();if(hr>=0&&en)for(i=0;i<16;i++){t=0;got=0;hr=((LONG(*)(COM*,DWORD,MEDIA_TYPE**,DWORD*))en->v[3])(en,1,&t,&got);if(hr!=0||got!=1||!t)break;type_log(t);flush();if(is_stream(&t->major)){have=TRUE;break;}free_type(t,TRUE);t=0;}}
 field(L"Parser supplied stream type: ",have);field(L"Clip index: ",index);flush();hr=qi(source_filter,&iid_file,&loader);hexfield(L"Source QI IFileSourceFilter: ",(DWORD)hr);flush();if(hr>=0&&loader){add(L"Before source Load(file, stream-type)\r\n");flush();hr=((LONG(*)(COM*,const WCHAR*,const MEDIA_TYPE*))loader->v[3])(loader,file,have?t:&hint);hexfield(L"Source Load HRESULT: ",(DWORD)hr);loaded=hr>=0;flush();}if(t)free_type(t,TRUE);rel(en);rel(input);rel(loader);return loaded;
}
static BOOL connect_pair(COM*up,COM*down,const WCHAR*label){COM*en=0,*pin=0,*in=0,*peer=0;DWORD i,got;LONG hr,dir;BOOL ok=FALSE;
 add(L"[CONNECT] ");add(label);add(L"\r\n");flush();in=free_pin(down,0);if(!in){add(L"No free downstream input\r\n");flush();return FALSE;}declared_types(in);hr=((LONG(*)(COM*,COM**))up->v[10])(up,&en);hexfield(L"Upstream EnumPins: ",(DWORD)hr);flush();if(hr<0||!en){rel(in);return FALSE;}
 for(i=0;i<32;i++){pin=0;got=0;hr=((LONG(*)(COM*,DWORD,COM**,DWORD*))en->v[3])(en,1,&pin,&got);if(hr!=0||got!=1||!pin)break;dir=-1;hr=((LONG(*)(COM*,LONG*))pin->v[9])(pin,&dir);if(hr<0||dir!=1){rel(pin);continue;}peer=0;hr=((LONG(*)(COM*,COM**))pin->v[6])(pin,&peer);rel(peer);if(hr!=(LONG)0x80040209){rel(pin);continue;}
 field(L"Try upstream pin index: ",i);declared_types(pin);add(L"Before ConnectDirect\r\n");flush();hr=((LONG(*)(COM*,COM*,COM*,const MEDIA_TYPE*))graph->v[7])(graph,pin,in,0);hexfield(L"ConnectDirect HRESULT: ",(DWORD)hr);flush();
 if(hr>=0){ok=TRUE;rel(pin);break;}
 /* Both selected pins were free before this attempt; roll back this pair only. */
 hexfield(L"Disconnect attempted output: ",(DWORD)((LONG(*)(COM*,COM*))graph->v[9])(graph,pin));hexfield(L"Disconnect attempted input: ",(DWORD)((LONG(*)(COM*,COM*))graph->v[9])(graph,in));flush();rel(pin);
 }rel(en);rel(in);field(L"Connection established: ",ok);flush();return ok;
}
static BOOL add_filter(COM*f,const WCHAR*name){LONG hr=((LONG(*)(COM*,COM*,const WCHAR*))graph->v[3])(graph,f,name);add(name);hexfield(L" AddFilter: ",(DWORD)hr);flush();return hr>=0;}
static BOOL manual_graph(CREATE_FILTER create,const WCHAR*file,DWORD index){LONG hr;
 if(!GetProcAddressW(media_ole,L"CoTaskMemFree")){add(L"CoTaskMemFree missing; graph skipped\r\n");flush();return FALSE;}
 hr=create(&cls_source,0,1,&iid_basefilter,&source_filter);hexfield(L"Create explicit Async File Source: ",(DWORD)hr);flush();if(hr<0||!source_filter)return FALSE;
 if(index==2||index==3){if(!candidate_filter(index==2?3:2,&media_dlls[2],&demux))return FALSE;}else{hr=create(index<2?&cls_ts:&cls_ps,0,1,&iid_basefilter,&demux);hexfield(L"Create explicit parser: ",(DWORD)hr);flush();if(hr<0||!demux)return FALSE;}
 if(!add_filter(source_filter,L"Diag27 explicit source")||!add_filter(demux,L"Diag27 explicit parser")||!add_filter(decoder,L"Diag27 candidate decoder")||!add_filter(renderer,L"Diag27 candidate renderer"))return FALSE;
 if(!load_file(file,index))return FALSE;
 if(!connect_pair(source_filter,demux,L"source -> parser"))return FALSE;
 if(!connect_pair(demux,decoder,L"parser -> decoder"))return FALSE;
 if(!connect_pair(decoder,renderer,L"decoder -> renderer"))return FALSE;
 hr=((LONG(*)(COM*))graph->v[10])(graph);hexfield(L"SetDefaultSyncSource: ",(DWORD)hr);flush();return hr>=0;
}
