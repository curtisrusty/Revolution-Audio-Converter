// A process-lifetime OLE target. The worker owns only a copy of the file list.
#define DROP_CLOCK 92
static int dropRegistered,dragFiles,dragActive;
static double frameTime(void){
 static LARGE_INTEGER freq;
 LARGE_INTEGER now;
 if(!freq.QuadPart)QueryPerformanceFrequency(&freq);
 QueryPerformanceCounter(&now);
 return now.QuadPart*1000.0/freq.QuadPart;
}
static double dragStart,dragTransition;
static double dragLevel,dragFrom;
static LONG dragRefs=1;
static FORMATETC fileFormat={CF_HDROP,NULL,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
static double transitionValue(double from,int on,double elapsed){
 double t=elapsed/(on?265.0:340.0);
 if(t>=1)return on;
 return from+(on-from)*t*t*(3-2*t);
}
static void dragFrame(void){
 double elapsed=frameTime()-dragTransition;
 dragLevel=transitionValue(dragFrom,dragActive,elapsed);
 if(!dragActive&&dragLevel==0)KillTimer(win,DROP_CLOCK);
 RECT area={X-px(17),px(133),R+px(17),Q+px(17)};
 InvalidateRect(win,&area,FALSE);
}
static void dragState(int on){
 if(on==dragActive)return;
 double now=frameTime();
 if(on&&dragLevel==0)dragStart=now;
 dragFrom=dragLevel;dragTransition=now;dragActive=on;
 if(count){
  if(on){
   HWND children[]={box,rail,playBtn,halt,timeline};
   for(int i=0;i<LEN(children);i++)ShowWindow(children[i],SW_HIDE);
  }else{ShowWindow(box,SW_SHOWNA);syncRail();}
 }
 if(!SetTimer(win,DROP_CLOCK,15,NULL))dragTransition=now-350;
 dragFrame();
}
static ULONG STDMETHODCALLTYPE dragAdd(IDropTarget *self){return InterlockedIncrement(&dragRefs);}
static ULONG STDMETHODCALLTYPE dragRelease(IDropTarget *self){return InterlockedDecrement(&dragRefs);}
static HRESULT STDMETHODCALLTYPE dragQuery(IDropTarget *self,REFIID iid,void **obj){
 if(!obj)return E_POINTER;
 *obj=NULL;
 if(!IsEqualIID(iid,&IID_IUnknown)&&!IsEqualIID(iid,&IID_IDropTarget))return E_NOINTERFACE;
 *obj=self;dragAdd(self);return S_OK;
}
static HRESULT STDMETHODCALLTYPE dragOver(IDropTarget *self,DWORD keys,POINTL point,DWORD *effect){
 int accept=dragFiles&&!expanded&&!busy&&(*effect&DROPEFFECT_COPY);
 *effect=accept?DROPEFFECT_COPY:DROPEFFECT_NONE;
 dragState(accept);return S_OK;
}
static HRESULT STDMETHODCALLTYPE dragEnter(IDropTarget *self,IDataObject *data,DWORD keys,POINTL point,DWORD *effect){
 dragFiles=data&&IDataObject_QueryGetData(data,&fileFormat)==S_OK;
 return dragOver(self,keys,point,effect);
}
static HRESULT STDMETHODCALLTYPE dragLeave(IDropTarget *self){
 dragFiles=0;dragState(0);return S_OK;
}
static HRESULT STDMETHODCALLTYPE dragDrop(IDropTarget *self,IDataObject *data,DWORD keys,POINTL point,DWORD *effect){
 int accept=dragFiles&&!expanded&&!busy&&(*effect&DROPEFFECT_COPY);
 *effect=DROPEFFECT_NONE;dragLeave(self);
 if(!accept||!data)return S_OK;
 STGMEDIUM medium={0};
 HRESULT hr=IDataObject_GetData(data,&fileFormat,&medium);
 if(FAILED(hr))return hr;
 HDROP copy=NULL;
 if(medium.tymed==TYMED_HGLOBAL&&medium.hGlobal)
  copy=(HDROP)OleDuplicateData(medium.hGlobal,CF_HDROP,GMEM_MOVEABLE|GMEM_ZEROINIT);
 ReleaseStgMedium(&medium);
 if(!copy)return E_OUTOFMEMORY;
 if(busy){DragFinish(copy);return S_OK;}
 beginImport(copy);
 if(busy==2)*effect=DROPEFFECT_COPY;
 return S_OK;
}
static IDropTargetVtbl dropMethods={dragQuery,dragAdd,dragRelease,dragEnter,dragOver,dragLeave,dragDrop};
static IDropTarget fileDrop={&dropMethods};
