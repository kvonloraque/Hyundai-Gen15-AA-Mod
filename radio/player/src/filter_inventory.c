static void filter_inventory(void){COM*en=0,*filter=0;DWORD i,got;LONG hr;struct {WCHAR name[128];COM*graph;} info;GUID id;
 hr=((LONG(*)(COM*,COM**))graph->v[5])(graph,&en);hexfield(L"EnumFilters HRESULT: ",(DWORD)hr);flush();if(hr<0||!en)return;
 for(i=0;i<32;i++){
  got=0;filter=0;hr=((LONG(*)(COM*,DWORD,COM**,DWORD*))en->v[3])(en,1,&filter,&got);if(hr!=0||got!=1||!filter)break;
  zero(&info,sizeof(info));hr=((LONG(*)(COM*,void*))filter->v[12])(filter,&info);info.name[127]=0;field(L"Filter index: ",i);hexfield(L"QueryFilterInfo HRESULT: ",(DWORD)hr);if(hr>=0){add(L"Filter name: ");add(info.name);add(L"\r\n");rel(info.graph);}
  zero(&id,sizeof(id));hr=((LONG(*)(COM*,GUID*))filter->v[3])(filter,&id);hexfield(L"Filter GetClassID HRESULT: ",(DWORD)hr);if(hr>=0){hexfield(L"Filter CLSID Data1: ",id.a);hexfield(L"Filter CLSID Data2/3: ",((DWORD)id.b<<16)|id.c);hexfield(L"Filter CLSID Data4 0..3: ",((DWORD)id.d[0]<<24)|((DWORD)id.d[1]<<16)|((DWORD)id.d[2]<<8)|id.d[3]);hexfield(L"Filter CLSID Data4 4..7: ",((DWORD)id.d[4]<<24)|((DWORD)id.d[5]<<16)|((DWORD)id.d[6]<<8)|id.d[7]);}rel(filter);flush();
 }rel(en);
}
