// All endpoint and rendering calls run on the UI thread, initialized by OleInitialize.
static IAudioClient *client;
static IAudioRenderClient *sink;
static UINT32 capacityFrames;
static int started,outputKind; // 0 automatic, 1 endpoint, 2 legacy device
static WCHAR endpointID[1024];
static UINT legacyIndex;
static WCHAR legacyName[MAXPNAMELEN];
static int hasAudio(void){return device||client;}
static void releaseEndpoint(void){
 if(client&&started)IAudioClient_Stop(client);
 started=0;
 if(sink){IAudioRenderClient_Release(sink);sink=NULL;}
 if(client){IAudioClient_Release(client);client=NULL;}
 capacityFrames=0;
}
static HRESULT getEnumerator(IMMDeviceEnumerator **out){
 *out=NULL;
 return CoCreateInstance(&CLSID_MMDeviceEnumerator,NULL,CLSCTX_INPROC_SERVER,&IID_IMMDeviceEnumerator,(void**)out);
}
static void endpointName(IMMDevice *ep,WCHAR *name,int n){
 static const PROPERTYKEY friendly={{0xa45c254e,0xdf1c,0x4efd,{0x80,0x20,0x67,0xd1,0x46,0xa8,0x50,0xe0}},14};
 IPropertyStore *store=NULL;
 if(SUCCEEDED(IMMDevice_OpenPropertyStore(ep,STGM_READ,&store))){
  PROPVARIANT v={0};
  if(SUCCEEDED(IPropertyStore_GetValue(store,&friendly,&v))&&v.vt==VT_LPWSTR&&v.pwszVal)lstrcpynW(name,v.pwszVal,n);
  PropVariantClear(&v);IPropertyStore_Release(store);
 }
}
static void logOutput(const WCHAR *api,const WCHAR *name){
 WCHAR text[500];fmt(text,L"%ls  •  %ls  •  %u Hz",api,name,rate);logline(text);
}
static HRESULT openEndpoint(void){
 IMMDeviceEnumerator *en=NULL;IMMDevice *ep=NULL;
 HRESULT hr=getEnumerator(&en);
 if(FAILED(hr))return hr;
 if(outputKind==1)hr=IMMDeviceEnumerator_GetDevice(en,endpointID,&ep);
 else{
  hr=IMMDeviceEnumerator_GetDefaultAudioEndpoint(en,eRender,eMultimedia,&ep);
  if(FAILED(hr))hr=IMMDeviceEnumerator_GetDefaultAudioEndpoint(en,eRender,eConsole,&ep);
 }
 IMMDeviceEnumerator_Release(en);
 if(FAILED(hr))return hr;
 WCHAR name[256]=L"Windows";endpointName(ep,name,LEN(name));
 unsigned rates[]={48000,44100};
 for(int i=0;i<2;i++){
  rate=rates[i];WAVEFORMATEX f={WAVE_FORMAT_PCM,2,rate,4*rate,4,16,0};
  hr=IMMDevice_Activate(ep,&IID_IAudioClient,CLSCTX_ALL,NULL,(void**)&client);
  if(SUCCEEDED(hr))hr=IAudioClient_Initialize(client,AUDCLNT_SHAREMODE_SHARED,
   AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM|AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,4000000,0,&f,NULL);
  if(SUCCEEDED(hr))hr=IAudioClient_GetBufferSize(client,&capacityFrames);
  if(SUCCEEDED(hr)&&!capacityFrames)hr=E_FAIL;
  if(SUCCEEDED(hr))hr=IAudioClient_GetService(client,&IID_IAudioRenderClient,(void**)&sink);
  if(SUCCEEDED(hr)){logOutput(L"WASAPI",name);break;}
  releaseEndpoint();
 }
 IMMDevice_Release(ep);return hr;
}
static MMRESULT openLegacy(void){
 UINT n=waveOutGetNumDevs();MMRESULT err=MMSYSERR_BADDEVICEID;
 unsigned rates[]={48000,44100};
 for(UINT i=0;i<=n;i++){
  UINT id=i?i-1:WAVE_MAPPER;
  WAVEOUTCAPSW caps={0};
  if(outputKind==2&&id!=legacyIndex)continue;
  if(i){
   if(waveOutGetDevCapsW(id,&caps,sizeof caps)!=MMSYSERR_NOERROR)continue;
   if(outputKind==2&&wcscmp(caps.szPname,legacyName))continue;
  }
  for(int j=0;j<2;j++){
   rate=rates[j];WAVEFORMATEX f={WAVE_FORMAT_PCM,2,rate,4*rate,4,16,0};
   HWAVEOUT dev=NULL;err=waveOutOpen(&dev,id,&f,0,0,CALLBACK_NULL);
   if(!err){device=dev;logOutput(L"waveOut",i?caps.szPname:L"Windows");return 0;}
  }
 }
 return err;
}
enum { OUTPUT_MENU=22, MAX_OUTPUT_ROWS=257 };
typedef struct { int kind; UINT number; WCHAR name[256],id[1024]; } OutputRow;
static OutputRow outputs[MAX_OUTPUT_ROWS];
static int outputRow;
static int enumerateOutputs(void){
 int used=1;outputRow=outputKind?-1:0;
 lstrcpynW(outputs[0].name,T("Выход Windows","Windows output"),256);
 IMMDeviceEnumerator *en=NULL;IMMDeviceCollection *list=NULL;
 if(SUCCEEDED(getEnumerator(&en))&&SUCCEEDED(IMMDeviceEnumerator_EnumAudioEndpoints(en,eRender,DEVICE_STATE_ACTIVE,&list))){
  UINT count=0;IMMDeviceCollection_GetCount(list,&count);
  for(UINT i=0;i<count&&used<MAX_OUTPUT_ROWS;i++){
   IMMDevice *ep=NULL;LPWSTR id=NULL;
   if(FAILED(IMMDeviceCollection_Item(list,i,&ep)))continue;
   if(SUCCEEDED(IMMDevice_GetId(ep,&id))&&id&&wcslen(id)<LEN(endpointID)){
    OutputRow *item=&outputs[used];item->kind=1;wcscpy(item->id,id);
    fmt(item->name,T("Выход %u","Output %u"),i+1);endpointName(ep,item->name,LEN(item->name));
    if(outputKind==1&&!wcscmp(endpointID,id))outputRow=used;
    used++;
   }
   CoTaskMemFree(id);IMMDevice_Release(ep);
  }
 }
 if(list)IMMDeviceCollection_Release(list);
 if(en)IMMDeviceEnumerator_Release(en);
 UINT n=waveOutGetNumDevs();
 for(UINT i=0;i<n&&used<MAX_OUTPUT_ROWS;i++){
  WAVEOUTCAPSW caps={0};if(waveOutGetDevCapsW(i,&caps,sizeof caps))continue;
  OutputRow *item=&outputs[used];item->kind=2;item->number=i;
  lstrcpynW(item->name,caps.szPname,MAXPNAMELEN);
  if(outputKind==2&&legacyIndex==i&&!wcscmp(item->name,legacyName))outputRow=used;
  used++;
 }
 return used;
}
static void chooseOutput(int index){
 if(busy||index==outputRow)return;
 OutputRow *item=&outputs[index];
 closePlayer();outputKind=item->kind;
 if(outputKind==1)wcscpy(endpointID,item->id);
 if(outputKind==2){legacyIndex=item->number;lstrcpynW(legacyName,item->name,MAXPNAMELEN);}
 outputRow=index;
 logline(T("Выход изменён. Нажмите «Слушать».","Output changed. Press Play."));
}
