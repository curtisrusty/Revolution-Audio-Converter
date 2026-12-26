#define COBJMACROS
#include <math.h>
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <mmsystem.h>
#include <commdlg.h>
#include <shlobj.h>
#include <stdio.h>
#include <wchar.h>
#define N 260
#define LEN(a) (sizeof(a)/sizeof(*(a)))
#define fmt(a,...) swprintf(a,LEN(a),__VA_ARGS__)
#include <commctrl.h>
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <propsys.h>
#define T(a,b) (english?L##b:L##a)
int english,light,idx[16];
#define sel(h) idx[GetDlgCtrlID(h)]
HWND addTail,cutTail;
int tailMode;
HWND aboutBtn,speaker,coffeeBtn;
HWND openBtn,lang,theme,reset,folderTip;
static void updateFolderTip(int first){
 TOOLINFOW t={0};t.cbSize=TTTOOLINFOW_V2_SIZE;t.hwnd=GetParent(reset);
 t.uFlags=TTF_IDISHWND|TTF_SUBCLASS;t.uId=(UINT_PTR)reset;
 t.lpszText=T("Сохранить рядом с исходными файлами","Save next to source files");
 if(folderTip)SendMessage(folderTip,first?TTM_ADDTOOLW:TTM_UPDATETIPTEXTW,0,(LPARAM)&t);
}
void captions(void);

static void syncRail(void);
HWND rail,playBtn,halt,timeline;
static WCHAR previewDir[N],previewFile[N+32];
static void playerUI(void);
static void closePlayer(void);
static void endPreview(void);
HWND win,box,out,loop,point,tracks,logbox,status,start,info,add,addFolder,clear,browse;
HFONT normal,bold,title;
WCHAR *ext[]={L"wav",L"brstm",L"bcstm",L"bfstm",L"bwav",L"bcwav",L"bfwav",L"idsp",L"flac",L"mp3"};
static int beside=1;
static WCHAR selectedDir[N];
WCHAR dir[N],exe[N],args[100];
int count,target,busy,inspect;
LONG stop;
static int checkingInfo(void){return busy==1&&inspect;}
static int cancelInfoButton(int id){return id==4&&checkingInfo();}
typedef WCHAR Path[N];
static Path *paths;
static int *sorted;
static int capacity;
static int reservePaths(void){
 if(count<capacity)return 1;
 if(capacity>INT_MAX/2)return 0;
 int next=capacity?capacity*2:256;
 Path *p=realloc(paths,(size_t)next*sizeof(*paths));
 if(!p)return 0;
 paths=p;
 int *ix=realloc(sorted,(size_t)next*sizeof(*sorted));
 if(!ix)return 0;
 sorted=ix;capacity=next;return 1;
}
static int position(WCHAR *p){
 int lo=0,hi=count;
 while(lo<hi){
  int mid=lo+(hi-lo)/2,cmp=_wcsicmp(p,paths[sorted[mid]]);
  if(!cmp)return -1;
  if(cmp<0)hi=mid;else lo=mid+1;
 }
 return lo;
}
static void appendPath(WCHAR *p,int at){
 memmove(sorted+at+1,sorted+at,(size_t)(count-at)*sizeof(*sorted));
 sorted[at]=count;wcscpy(paths[count++],p);
}

#define APPEND_LOG (WM_APP+6)
static HWND logRail,followBtn,expandBtn;
static int follow=1,expanded,logRow;
static void logTips(int first){
 HWND buttons[]={followBtn,expandBtn};
 WCHAR *names[]={follow?T("Отключить автопрокрутку","Disable auto-scroll"):T("Включить автопрокрутку","Enable auto-scroll"),
 expanded?T("Свернуть журнал (Esc)","Collapse log (Esc)"):T("Развернуть журнал","Expand log")};
 for(int i=0;i<2;i++){
  TOOLINFOW t={0};t.cbSize=TTTOOLINFOW_V2_SIZE;t.hwnd=win;t.uFlags=TTF_IDISHWND|TTF_SUBCLASS;
  t.uId=(UINT_PTR)buttons[i];t.lpszText=names[i];
  SendMessage(folderTip,first?TTM_ADDTOOLW:TTM_UPDATETIPTEXTW,0,(LPARAM)&t);
  SetWindowText(buttons[i],names[i]);InvalidateRect(buttons[i],NULL,FALSE);
 }
}
void logline(const WCHAR *s){SendMessage(win,APPEND_LOG,0,(LPARAM)s);}
HWND item(WCHAR *kind,WCHAR *s,int x,int y,int w,int h,DWORD style,int id,HFONT font){
 HWND a=CreateWindow(kind,s,WS_CHILD|WS_VISIBLE|style,x,y,w,h,win,(HMENU)(INT_PTR)id,GetModuleHandle(NULL),NULL);
 SendMessage(a,WM_SETFONT,(WPARAM)font,TRUE);return a;
}
void refresh(){
 HWND all[]={add,addFolder,clear,out,addTail,cutTail};
 for(int i=0;i<LEN(all);i++)EnableWindow(all[i],!busy);
 EnableWindow(loop,!busy&&sel(out)>0);EnableWindow(tracks,!busy&&sel(out)>0);
 EnableWindow(point,!busy&&sel(out)>0&&sel(loop)==2);
 EnableWindow(info,(!busy&&count)||(checkingInfo()&&!InterlockedCompareExchange(&stop,0,0)));
 EnableWindow(start,!checkingInfo()&&busy!=3&&(count>0||busy==2));
 EnableWindow(clear,!busy&&count);
 EnableWindow(reset,!busy);EnableWindow(browse,!busy&&!beside);
 EnableWindow(openBtn,beside?count>0:dir[0]!=0);
 if(!busy&&!beside&&!*dir)EnableWindow(start,FALSE);
 EnableWindow(lang,!busy);
 if(count&&SendMessage(box,LB_GETCURSEL,0,0)==LB_ERR)SendMessage(box,LB_SETCURSEL,0,0);
 ShowWindow(box,count&&!expanded?SW_SHOWNA:SW_HIDE);syncRail();playerUI();
 captions();
 InvalidateRect(win,NULL,FALSE);

}
int enqueue(WCHAR *p){
 WCHAR *dot=wcsrchr(p,L'.');int i;
 if(!dot||wcslen(p)>=N)goto fail;
 for(i=0;i<LEN(ext);i++)if(!_wcsicmp(dot+1,ext[i]))break;
 if(i==LEN(ext))goto fail;
 int at=position(p);
 if(at<0)return 1;
 if(!reservePaths()||SendMessage(box,LB_ADDSTRING,0,(LPARAM)p)<0){
  logline(T("Не удалось расширить очередь.","Cannot expand queue."));return 0;
 }
 appendPath(p,at);
 if(count==1&&i==0)sel(out)=1;
 if(busy!=2)refresh();
 return 1;
 fail:logline(T("Пропуск. Проверьте расширение, длину пути.","Skipped. Check file extension, path length."));return 1;
}
#define IMPORT_ITEM (WM_APP+2)
static WCHAR selectedFolder[N];
static unsigned skipped;
static int full;
static BOOL importing(void){
 return !full&&!InterlockedCompareExchange(&stop,0,0);
}
static void importPath(WCHAR *path,DWORD attr){
 if(attr==INVALID_FILE_ATTRIBUTES){skipped++;return;}
 if(!(attr&FILE_ATTRIBUTE_DIRECTORY)){
  WCHAR *dot=wcsrchr(path,L'.');
  if(dot)for(int i=0;i<LEN(ext);i++)if(!_wcsicmp(dot+1,ext[i])){
   full=SendMessage(win,IMPORT_ITEM,0,(LPARAM)path)!=0;break;
  }
  return;
 }
 if(attr&FILE_ATTRIBUTE_REPARSE_POINT){skipped++;return;}
 WCHAR child[N+3];size_t base=wcslen(path);
 wcscpy(child,path);
 if(base&&child[base-1]!=L'\\')child[base++]=L'\\';
 wcscpy(child+base,L"*");
 WIN32_FIND_DATA fd;
 HANDLE search=FindFirstFile(child,&fd);
 if(search==INVALID_HANDLE_VALUE){if(GetLastError()!=ERROR_FILE_NOT_FOUND)skipped++;return;}
 while(importing()){
  if(wcscmp(fd.cFileName,L".")&&wcscmp(fd.cFileName,L"..")){
   if(base+wcslen(fd.cFileName)>=N)skipped++;
   else{wcscpy(child+base,fd.cFileName);importPath(child,fd.dwFileAttributes);}
  }
  if(!FindNextFile(search,&fd)){if(GetLastError()!=ERROR_NO_MORE_FILES)skipped++;break;}
 }
 FindClose(search);
}
static DWORD WINAPI importWorker(void *data){
 HDROP drop=(HDROP)data;
 skipped=0;full=0;
 if(drop){
  UINT n=DragQueryFile(drop,0xffffffff,NULL,0);
  for(UINT i=0;i<n&&importing();i++){
   WCHAR p[N];
   if(DragQueryFile(drop,i,NULL,0)>=N||!DragQueryFile(drop,i,p,N)){skipped++;continue;}
   importPath(p,GetFileAttributes(p));
  }
  DragFinish(drop);
 }else importPath(selectedFolder,GetFileAttributes(selectedFolder));
 PostMessage(win,WM_APP+3,skipped,full);
 return 0;
}
static int previousCount;
static void beginImport(HDROP drop){
 if(busy){
  if(drop)DragFinish(drop);
  return;
 }
 closePlayer();previousCount=count;stop=0;busy=2;refresh();
 SetWindowText(status,T("Поиск аудиофайлов…","Looking for audio files…"));
 HANDLE t=CreateThread(NULL,0,importWorker,drop,0,NULL);
 if(t)CloseHandle(t);
 else{if(drop)DragFinish(drop);busy=0;refresh();logline(T("Не удалось начать импорт.","Could not start import."));}
}
// Separate Explorer histories for files, source folders and output folders.
static void choose(int mode){
 IFileOpenDialog *dlg=NULL;
 IShellItemArray *items=NULL;
 DWORD options=0,n=0;
 GUID key={0x6cdf76a0+mode,0x1183,0x4822,{0xab,0xdf,0x29,0x24,0x69,0x32,0x29,0x55}};
 HRESULT hr=CoCreateInstance(&CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,&IID_IFileOpenDialog,(void**)&dlg);
 if(FAILED(hr))goto done;
 IFileOpenDialog_SetClientGuid(dlg,&key);
 hr=IFileOpenDialog_GetOptions(dlg,&options);
 if(FAILED(hr))goto done;
 options|=FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_NOCHANGEDIR;
 options|=mode?FOS_PICKFOLDERS:(FOS_ALLOWMULTISELECT|FOS_FILEMUSTEXIST);
 hr=IFileOpenDialog_SetOptions(dlg,options);
 if(FAILED(hr))goto done;
 IFileOpenDialog_SetTitle(dlg,mode==2?T("Папка результата","Output folder"):mode?T("Добавить папку с подпапками","Add folder including subfolders"):T("Выберите аудиофайлы","Select audio files"));
 if(!mode){
  COMDLG_FILTERSPEC filters[]={{T("Аудиофайлы","Audio files"),L"*.wav;*.brstm;*.bcstm;*.bfstm;*.bwav;*.bcwav;*.bfwav;*.idsp;*.flac;*.mp3"},{L"BWAV",L"*.bwav"},{L"WAV",L"*.wav"},{L"FLAC",L"*.flac"},{L"MP3",L"*.mp3"}};
  hr=IFileOpenDialog_SetFileTypes(dlg,LEN(filters),filters);
  if(FAILED(hr))goto done;
 }else IFileOpenDialog_SetOkButtonLabel(dlg,mode==1?T("Добавить папку","Add folder"):T("Выбрать папку","Select folder"));
 hr=IFileOpenDialog_Show(dlg,win);
 if(FAILED(hr))goto done;
 hr=IFileOpenDialog_GetResults(dlg,&items);
 if(FAILED(hr))goto done;
 hr=IShellItemArray_GetCount(items,&n);
 for(DWORD i=0;i<n;i++){
  IShellItem *file=NULL;PWSTR path=NULL;
  hr=IShellItemArray_GetItemAt(items,i,&file);
  if(FAILED(hr))break;
  hr=IShellItem_GetDisplayName(file,SIGDN_FILESYSPATH,&path);
  IShellItem_Release(file);
  if(FAILED(hr))break;
  if(wcslen(path)>=N)logline(T("Слишком длинный путь.","Path too long."));
  else if(mode==2){wcscpy(selectedDir,path);wcscpy(dir,path);refresh();}
  else if(mode==1){wcscpy(selectedFolder,path);beginImport(NULL);}
  else if(!enqueue(path)){CoTaskMemFree(path);break;}
  CoTaskMemFree(path);
 }
done:
 if(items)IShellItemArray_Release(items);
 if(dlg)IFileOpenDialog_Release(dlg);
 if(FAILED(hr)&&hr!=HRESULT_FROM_WIN32(ERROR_CANCELLED)){
  WCHAR msg[120];fmt(msg,T("Ошибка Проводника (0x%08lX).","Explorer error (0x%08lX)."),(DWORD)hr);logline(msg);}
}
static int missing;
static int bwavID(const WCHAR *p){
 unsigned char hdr[18];FILE *in=_wfopen(p,L"rb");
 if(!in)return -1;
 size_t n=fread(hdr,1,sizeof hdr,in);fclose(in);
 if(n!=sizeof hdr||memcmp(hdr,"BWAV",4))return -1;
 return hdr[4]==0xfe?hdr[16]*256+hdr[17]:hdr[17]*256+hdr[16];
}
#include "bundle.h"
#include "media.h"
int convert(WCHAR *src,int tailMode,int preview){
 WCHAR tmp[N],work[N],input[N+32],output[N+32],report[N+32],cmd[600],dst[600],base[N],msg[900];
 WCHAR *name=wcsrchr(src,L'\\');name=name?name+1:src;
 WCHAR *type=wcsrchr(name,L'.');int ok=0;
 logline(name);
 if(!inspect&&!target&&!tailMode&&!_wcsicmp(type,L".wav")){logline(T("WAV уже выбран в качестве исходного формата.","Source is already WAV."));return 0;}
 DWORD size=GetTempPath(N,tmp);
 if(!size||size>N-50||!GetTempFileName(tmp,L"orr",0,work))return 0;
 DeleteFile(work);if(!CreateDirectory(work,NULL))return 0;
 int flac=!_wcsicmp(type,L".flac"),media=flac||!_wcsicmp(type,L".mp3");
 if(media)type=L".wav";
 fmt(input,L"%ls\\in%ls",work,type);fmt(output,L"%ls\\out.%ls",work,ext[target]);fmt(report,L"%ls\\log.txt",work);
 if(media){
  if(!decodeMedia(src,input,flac))goto done;
  if(inspect){ok=1;goto done;}
  if(!target&&!tailMode){
   if(!MoveFile(input,output))goto done;
   goto outputReady;
  }
 }else if(!CopyFile(src,input,TRUE)){logline(T("Ошибка чтения исходника.","Cannot read source."));goto done;}
 SetFileAttributes(input,FILE_ATTRIBUTE_NORMAL);
 SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
 HANDLE f=CreateFile(report,GENERIC_WRITE,FILE_SHARE_READ,&sa,CREATE_ALWAYS,0,NULL);
 if(f==INVALID_HANDLE_VALUE)goto done;
 HANDLE nul=CreateFile(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,NULL);
 STARTUPINFO si={.cb=sizeof(si),.dwFlags=STARTF_USESTDHANDLES,.hStdOutput=f,.hStdError=f,.hStdInput=nul};
 PROCESS_INFORMATION pi={0};DWORD code=255;
 WCHAR alt[N+48];int bwav=!_wcsicmp(type,L".bwav");
 int codec=bwav?bwavID(input):-1;
 int external=bwav&&(inspect||!target)&&codec>=2;
 if(!external){
  fmt(cmd,L"brstm_converter.exe in%ls %ls",type,inspect?L"":args);
  if(CreateProcess(exe,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,work,&si,&pi)){
   WaitForSingleObject(pi.hProcess,INFINITE);GetExitCodeProcess(pi.hProcess,&code);
   CloseHandle(pi.hProcess);CloseHandle(pi.hThread);
  }else logline(T("Не удалось запустить встроенный конвертер.","Could not start the embedded converter."));
  external=code==220&&bwav&&(inspect||!target);
 }
 if(external){
  if(!ensureDecoder(alt)){
   missing++;
   if(missing==1)logline(T("Не удалось распаковать встроенный vgmstream. Файлы с этим кодеком будут пропущены.","Could not unpack embedded vgmstream. Files requiring it will be skipped."));
   CloseHandle(f);CloseHandle(nul);goto done;
  }
  fmt(msg,T("BWAV • кодек %d → vgmstream","BWAV • codec %d → vgmstream"),codec);logline(msg);
  SetFilePointer(f,0,NULL,FILE_BEGIN);SetEndOfFile(f);
  if(!inspect)DeleteFile(output);
  fmt(cmd,L"vgmstream-cli.exe %ls in%ls",inspect?L"-m":tailMode?L"-i -o decoded.wav":L"-i -o out.wav",type);
  code=255;
  if(CreateProcess(alt,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,work,&si,&pi)){
   WaitForSingleObject(pi.hProcess,INFINITE);GetExitCodeProcess(pi.hProcess,&code);
   CloseHandle(pi.hProcess);CloseHandle(pi.hThread);
  }else logline(T("Ошибка запуска vgmstream.","Cannot launch vgmstream."));
  if(!inspect&&tailMode){
   WCHAR decoded[N+32];fmt(decoded,L"%ls\\decoded.wav",work);
   if(code==0){
    fmt(cmd,L"brstm_converter.exe decoded.wav %ls",args);
    code=255;
    if(CreateProcess(exe,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,work,&si,&pi)){
     WaitForSingleObject(pi.hProcess,INFINITE);GetExitCodeProcess(pi.hProcess,&code);
     CloseHandle(pi.hProcess);CloseHandle(pi.hThread);
    }
   }
   DeleteFile(decoded);
  }
 }
 CloseHandle(f);CloseHandle(nul);
 if(code==42&&tailMode==2&&!inspect){logline(T("Пропуск • запись длится 12 секунд или меньше.","Skipped • duration is 12 seconds or less."));goto done;}
 if(inspect||code){
 FILE *r=_wfopen(report,L"rb");if(r){char a[8192];WCHAR b[8192];int n=fread(a,1,sizeof(a)-1,r);a[n]=0;fclose(r);
 MultiByteToWideChar(CP_ACP,0,a,-1,b,LEN(b));logline(b);}
 if(code){fmt(msg,T("Ошибка конвертера (%lu).","Converter error (%lu)."),code);logline(msg);}else ok=1;
 goto done;
 }
 outputReady:;
 WIN32_FILE_ATTRIBUTE_DATA data;
 if(!GetFileAttributesEx(output,GetFileExInfoStandard,&data)||(!data.nFileSizeHigh&&data.nFileSizeLow<32)){logline(T("Пустой результат.","Empty output."));goto done;}
 if(preview){
  wcscpy(previewFile,output);wcscpy(previewDir,work);
  DeleteFile(input);DeleteFile(report);return 1;
 }
 wcscpy(base,dir[0]?name:src);*wcsrchr(base,L'.')=0;
 for(int k=0;k<10000;k++){
 WCHAR suffix[32]={0};if(k)fmt(suffix,L" (%d)",k);
 fmt(dst,L"%ls%ls%ls%ls.%ls",dir,*dir?L"\\":L"",base,suffix,ext[target]);
 if(wcslen(dst)>=N){logline(T("Слишком длинный путь.","Path too long."));break;}
 if(CopyFile(output,dst,TRUE)){ok=1;fmt(msg,T("Сохранено  →  %ls","Saved  →  %ls"),dst);logline(msg);break;}
 DWORD e=GetLastError();if(e!=ERROR_FILE_EXISTS&&e!=ERROR_ALREADY_EXISTS){fmt(msg,T("Ошибка записи Windows (%lu).","Windows write error (%lu)."),e);logline(msg);break;}
 }
 done:DeleteFile(input);DeleteFile(output);DeleteFile(report);RemoveDirectory(work);return ok;
}
#define PLAYER_READY (WM_APP+5)
#define PLAYER_CLOCK 81
#include "pcm.h"
static HWAVEOUT device;
static DWORD lengthMs,positionMs;
static int playing,activeRow=-1,requestedRow=-1,pendingRow=-1;
static int seekDrag,seekResume;
static PCM source;
static void *view;
static unsigned rate;
static uint64_t nextFrame,baseFrame,completed;
enum { BLOCKS=8, FRAMES=4800 };
static WAVEHDR headers[BLOCKS];
static int16_t samples[BLOCKS][2*FRAMES];
static unsigned first,queued;
#include "endpoints.h"
static void flushAudio(void){
 if(client){if(started)IAudioClient_Stop(client);started=0;IAudioClient_Reset(client);}
 if(device){
  waveOutReset(device);
  for(int i=0;i<BLOCKS;i++)if(headers[i].dwFlags&WHDR_PREPARED)
   waveOutUnprepareHeader(device,&headers[i],sizeof(WAVEHDR));
 }
 first=queued=0;completed=0;
}
static int selection(void){
 int i=(int)SendMessage(box,LB_GETCURSEL,0,0);
 return i>=0&&i<count?i:-1;
}
static void playerUI(void){
 if(!playBtn||!timeline)return;
 EnableWindow(playBtn,count&&!busy);
 EnableWindow(halt,hasAudio()||busy==3);EnableWindow(speaker,!busy);
 SetWindowText(playBtn,playing?T("Пауза","Pause"):T("Слушать","Play"));
 SetWindowText(halt,T("Стоп","Stop"));
 InvalidateRect(playBtn,NULL,FALSE);InvalidateRect(halt,NULL,FALSE);
 InvalidateRect(timeline,NULL,FALSE);
}
static void discardTemp(void){
 if(*previewDir){
  DeleteFile(previewFile);RemoveDirectory(previewDir);
  *previewDir=0;
 }
 *previewFile=0;
}
static void closePlayer(void){
 KillTimer(win,PLAYER_CLOCK);
 seekDrag=seekResume=0;
 if(GetCapture()==timeline)ReleaseCapture();
 if(device){flushAudio();waveOutClose(device);device=NULL;}
 releaseEndpoint();
 if(view){UnmapViewOfFile(view);view=NULL;}
 playing=0;lengthMs=positionMs=0;activeRow=-1;
 if(busy!=3)discardTemp();
 playerUI();
}
static void audioError(MMRESULT e){
 WCHAR error[300]={0},line[420];
 if(!waveOutGetNumDevs())logline(T("Windows не видит аудиовыход. Проверьте устройство вывода в параметрах звука.","No audio output detected. Check Windows sound settings."));
 else{
  waveOutGetErrorTextW(e,error,LEN(error));
  fmt(line,T("Вывод звука • waveOut %u • %ls","Audio output • waveOut %u • %ls"),e,error);logline(line);
 }
 closePlayer();
}
static int endpointError(HRESULT hr){
 WCHAR line[300];fmt(line,T("WASAPI 0x%08lX. Выберите выход кнопкой динамика.","WASAPI 0x%08lX. Pick an output with the speaker button."),(DWORD)hr);
 logline(line);closePlayer();return 0;
}
static int pumpCore(void){
 UINT32 padding=0;HRESULT hr=IAudioClient_GetCurrentPadding(client,&padding);
 if(FAILED(hr))return endpointError(hr);
 if(padding>capacityFrames)return endpointError(E_FAIL);
 UINT32 freeFrames=capacityFrames-padding;
 uint64_t total=outputFrames(&source,rate);
 if(freeFrames&&nextFrame<total){
  UINT32 n=(UINT32)min((uint64_t)freeFrames,total-nextFrame);BYTE *ptr=NULL;
  hr=IAudioRenderClient_GetBuffer(sink,n,&ptr);
  if(FAILED(hr))return endpointError(hr);
  renderPCM(&source,rate,nextFrame,(int16_t*)ptr,n);
  hr=IAudioRenderClient_ReleaseBuffer(sink,n,0);
  if(FAILED(hr))return endpointError(hr);
  nextFrame+=n;padding+=n;
 }
 queued=padding!=0;
 if(queued&&!started){
  hr=IAudioClient_Start(client);
  if(FAILED(hr))return endpointError(hr);
  started=1;
 }
 return 1;
}
static int pumpAudio(void){
 if(client)return pumpCore();
 while(queued&&(headers[first].dwFlags&WHDR_DONE)){
  WAVEHDR *b=&headers[first];
  completed+=b->dwBufferLength/4;
  MMRESULT err=waveOutUnprepareHeader(device,b,sizeof *b);
  if(err){audioError(err);return 0;}
  first=(first+1)%BLOCKS;queued--;
 }
 while(queued<BLOCKS){
  int i=(first+queued)%BLOCKS;
  unsigned n=renderPCM(&source,rate,nextFrame,samples[i],FRAMES);
  if(!n)break;
  WAVEHDR *b=&headers[i];ZeroMemory(b,sizeof *b);
  b->lpData=(LPSTR)samples[i];b->dwBufferLength=n*4;
  MMRESULT err=waveOutPrepareHeader(device,b,sizeof *b);
  if(!err)err=waveOutWrite(device,b,sizeof *b);
  if(err){audioError(err);return 0;}
  queued++;nextFrame+=n;
 }
 return 1;
}
static DWORD elapsedAudio(void){
 if(client){
  UINT32 p=0;
  if(FAILED(IAudioClient_GetCurrentPadding(client,&p))||p>nextFrame)return positionMs;
  return (DWORD)min((uint64_t)lengthMs,(nextFrame-p)*1000/rate);
 }
 MMTIME t={0};t.wType=TIME_SAMPLES;
 uint64_t played=completed;
 if(!waveOutGetPosition(device,&t,sizeof t)){
  if(t.wType==TIME_SAMPLES)played=t.u.sample;
  else if(t.wType==TIME_BYTES)played=t.u.cb/4;
  else if(t.wType==TIME_MS)played=(uint64_t)t.u.ms*rate/1000;
 }
 if(played<completed||played>nextFrame-baseFrame)played=completed;
 uint64_t ms=(baseFrame+played)*1000/rate;
 return ms>lengthMs?lengthMs:(DWORD)ms;
}
static void playFromPosition(void){
 if(!hasAudio())return;
 if(positionMs>=lengthMs)positionMs=0;
 flushAudio();
 nextFrame=baseFrame=(uint64_t)positionMs*rate/1000;
 if(!pumpAudio())return;
 playing=1;SetTimer(win,PLAYER_CLOCK,32,NULL);playerUI();
}
static void pauseAudio(void){
 if(!playing)return;
 positionMs=elapsedAudio();flushAudio();
 KillTimer(win,PLAYER_CLOCK);playing=0;playerUI();
}
static void tickAudio(void){
 if(!playing||!hasAudio()||!pumpAudio())return;
 if(!queued){
  flushAudio();playing=0;positionMs=0;KillTimer(win,PLAYER_CLOCK);playerUI();return;
 }
 positionMs=elapsedAudio();InvalidateRect(timeline,NULL,FALSE);
}
static void openAudio(int row){
 HANDLE file=CreateFileW(previewFile,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 LARGE_INTEGER size={0};
 if(file!=INVALID_HANDLE_VALUE){
  HANDLE mapping=NULL;
  if(GetFileSizeEx(file,&size)&&size.QuadPart>0)mapping=CreateFileMappingW(file,NULL,PAGE_READONLY,0,0,NULL);
  if(mapping){view=MapViewOfFile(mapping,FILE_MAP_READ,0,0,0);CloseHandle(mapping);}
  CloseHandle(file);
 }
 if(!view){logline(T("Не удалось открыть WAV для прослушивания.","Cannot open WAV for preview."));closePlayer();return;}
 if(!parsePCM(&source,view,size.QuadPart)){
  logline(T("Плеер поддерживает WAV PCM 8/16/24/32 бит и Float32. Проверьте файл.","Expected PCM 8/16/24/32 or Float32 WAV."));closePlayer();return;
 }
 if(outputKind!=2){
  HRESULT hr=openEndpoint();
  if(FAILED(hr)){
   if(outputKind==1){endpointError(hr);return;}
   WCHAR reason[128];fmt(reason,L"WASAPI 0x%08lX → waveOut",(DWORD)hr);logline(reason);
  }
 }
 if(!client){
  MMRESULT err=openLegacy();
  if(err){logline(T("Проверьте выход кнопкой динамика рядом с RU/EN.","Check the speaker button next to RU/EN."));audioError(err);return;}
 }
 lengthMs=(DWORD)((source.frames*1000+source.rate-1)/source.rate);
 activeRow=row;positionMs=0;playFromPosition();
}
static DWORD WINAPI prepareAudio(void *arg){
 int row=(int)(INT_PTR)arg;
 int ok=convert(paths[row],0,1);
 PostMessage(win,PLAYER_READY,ok,row);return 0;
}
static void previewRow(int row){
 if(row<0||row>=count)return;
 if(busy==3){pendingRow=row;InterlockedExchange(&stop,1);return;}
 if(busy)return;
 if(hasAudio()&&activeRow==row){
  if(playing)pauseAudio();else playFromPosition();return;
 }
 closePlayer();
 const WCHAR *extn=wcsrchr(paths[row],L'.');
 if(extn&&!_wcsicmp(extn,L".wav")){
  wcscpy(previewFile,paths[row]);openAudio(row);return;
 }
 requestedRow=row;pendingRow=-1;busy=3;inspect=target=stop=missing=0;
 wcscpy(args,L"-o out.wav");refresh();
 SetWindowText(status,T("Подготовка звука…","Preparing audio…"));
 HANDLE t=CreateThread(NULL,0,prepareAudio,(void*)(INT_PTR)row,0,NULL);
 if(t)CloseHandle(t);else{busy=0;refresh();logline(T("Ошибка запуска прослушивания.","Preview could not start."));}
}
static void endPreview(void){
 pendingRow=-1;
 if(busy==3){InterlockedExchange(&stop,1);SetWindowText(status,T("Отмена…","Cancelling…"));return;}
 closePlayer();
}
static void readyAudio(int ok,int row){
 int next=pendingRow;pendingRow=-1;busy=0;
 refresh();
 if(ok&&!stop&&selection()==row)openAudio(row);
 else{
  discardTemp();
  if(!ok&&!stop)logline(T("Не удалось подготовить звук.","Audio preparation failed."));
  if(next>=0&&selection()==next)previewRow(next);
 }
}

DWORD WINAPI worker(void *p){
 int i=0,good=0;WCHAR s[160];missing=0;
 if(!inspect&&tailMode)logline(tailMode==1?T("В конец каждой записи добавляется 12 секунд тишины.","Appending 12 seconds of silence."):T("Удаляются последние 12 секунд каждой записи.","Removing the last 12 seconds."));
 for(;i<count&&!InterlockedCompareExchange(&stop,0,0);i++){
 fmt(s,inspect?T("Сведения  •  %d / %d","File info  •  %d / %d"):T("Обработка  •  %d / %d","Processing   %d / %d"),i+1,count);SetWindowText(status,s);
 good+=convert(paths[i],tailMode,0);}
 if(inspect&&i<count)logline(T("Проверка отменена. Очередь сохранена.","Inspection cancelled. Queue preserved."));
 if(missing){fmt(s,T("Пропущено без vgmstream: %d. Проверьте папку TEMP.","Skipped without vgmstream: %d. Check your TEMP folder."),missing);logline(s);}
 fmt(s,T("Успешно  %d     Ошибок или пропусков  %d     Осталось  %d","Done  %d     Failed or skipped  %d     Remaining  %d"),good,i-good,count-i);logline(s);
 PostMessage(win,WM_APP+1,0,0);return 0;
}
enum { PANEL_ABOUT, PANEL_EXIT, PANEL_LOOP };
static INT_PTR CALLBACK panelDialog(HWND,UINT,WPARAM,LPARAM);
void run(int read){
 if(busy){
  if(read&&!checkingInfo())return;
  InterlockedExchange(&stop,1);
  if(checkingInfo()){
   EnableWindow(info,FALSE);captions();
   SetWindowText(status,T("Отмена проверки…","Cancelling inspection…"));
   InvalidateRect(win,NULL,FALSE);
  }else EnableWindow(start,FALSE);
  return;
 }
 if(!count||(!read&&!beside&&!*dir))return;
 closePlayer();inspect=read;target=sel(out);WCHAR lp[40]={0},ch[16]={0};
 if(!read&&target){
 if(sel(loop)==1)wcscpy(lp,L" -l -1");
 if(sel(loop)==2){WCHAR v[16];GetWindowText(point,v,16);
 if(!*v||wcsspn(v,L"0123456789")!=wcslen(v)||_wtoi64(v)>2147483647){DialogBoxParamW(GetModuleHandle(NULL),MAKEINTRESOURCEW(103),win,panelDialog,PANEL_LOOP);return;}
 fmt(lp,L" -l %ls",v);}
 if(sel(tracks))fmt(ch,L" -c %d",sel(tracks));}
 fmt(args,L"-o out.%ls%ls%ls%ls",ext[target],lp,ch,tailMode==1?L" --pad12":tailMode==2?L" --trim12":L"");
 SetWindowText(logbox,L"");ShowWindow(logbox,SW_SHOWNA);busy=1;stop=0;refresh();
 HANDLE t=CreateThread(NULL,0,worker,NULL,0,NULL);if(t)CloseHandle(t);else{busy=0;refresh();logline(T("Ошибка запуска.","Could not start worker."));}
}
typedef COLORREF Color;
#define C RGB
Color bg,side,field,edge,ink,muted,blue,accent,panel;
HBRUSH paper,editor;
HFONT small,brand,symbol;
int W,H,S,X,R,Q,hot,menuID;
double scale=1;
int px(int n){return (int)(n*scale+.5);}
Color mix(Color a,Color b,int k){
 return C((GetRValue(a)*(100-k)+GetRValue(b)*k)/100,(GetGValue(a)*(100-k)+GetGValue(b)*k)/100,(GetBValue(a)*(100-k)+GetBValue(b)*k)/100);
}
void palette(){
 bg=light?C(246,248,252):C(30,31,33);
 side=bg;
 panel=light?C(255,255,255):C(23,24,26);
 field=light?C(237,241,248):C(48,49,53);
 edge=light?C(213,221,233):C(70,72,78);
 ink=light?C(24,32,49):C(248,248,250);
 muted=light?C(82,98,120):C(184,190,200);
 blue=light?C(0,112,228):C(15,128,248);
 accent=light?C(4,113,202):C(89,184,255);
 if(paper){DeleteObject(paper);DeleteObject(editor);}
 paper=CreateSolidBrush(panel);editor=CreateSolidBrush(field);
 HMODULE dwm=LoadLibrary(L"dwmapi.dll");
 if(dwm){typedef HRESULT(WINAPI *Attr)(HWND,DWORD,LPCVOID,DWORD);
 Attr attr=(Attr)GetProcAddress(dwm,"DwmSetWindowAttribute");BOOL dark=!light;
 if(attr){attr(win,20,&dark,sizeof dark);attr(win,35,&bg,sizeof bg);}FreeLibrary(dwm);}
}
const WCHAR *option(int id,int i){
 static const WCHAR *types[]={L"WAV",L"BRSTM",L"BCSTM",L"BFSTM",L"BWAV",L"BCWAV",L"BFWAV"};
 if(id==9)return types[i];
 if(!i)return T("Авто","Auto");
 if(id==10)return i==1?T("Выключить","Off"):T("С позиции…","From sample…");
 return i==1?T("1   •   Моно","1   •   Mono"):T("2   •   Стерео","2   •   Stereo");
}
void captions(){
 if(coffeeBtn){
  TOOLINFOW tip={0};tip.cbSize=TTTOOLINFOW_V2_SIZE;tip.hwnd=win;tip.uFlags=TTF_IDISHWND|TTF_SUBCLASS;
  tip.uId=(UINT_PTR)coffeeBtn;tip.lpszText=T("Купить мне кофе","Buy me a coffee");
  SetWindowText(coffeeBtn,tip.lpszText);
  SendMessage(folderTip,TTM_UPDATETIPTEXTW,0,(LPARAM)&tip);
 }
 SetWindowText(addTail,T("Добавить 12 сек. тишины","Add 12 sec. of silence"));
 SetWindowText(cutTail,T("Обрезать конец на 12 сек.","Trim last 12 sec."));
 SetWindowText(add,T("Добавить файлы","Add files"));
 SetWindowText(addFolder,T("Добавить папку","Add folder"));
 SetWindowText(clear,T("Очистить","Clear"));
 SetWindowText(info,checkingInfo()?(InterlockedCompareExchange(&stop,0,0)?T("Отмена…","Stopping…"):T("Отменить","Cancel")):T("Сведения","File info"));
 SetWindowText(browse,T("Выбрать","Browse"));
 SetWindowText(openBtn,T("Открыть","Open"));
 SetWindowText(reset,T("Сохранить рядом с исходными файлами","Save next to source files"));updateFolderTip(0);logTips(0);
 SetWindowText(start,!checkingInfo()&&busy&&busy!=3?T("Остановить","Stop"):T("Конвертировать","Convert"));
 SetWindowText(aboutBtn,T("О программе","About"));
 SetWindowText(speaker,T("Аудиовыход","Audio output"));
 SetWindowText(lang,T("RU","EN"));
 SetWindowText(theme,light?L"\xE708":L"\xE706");
 for(int i=9;i<=11;i++)SetWindowText(GetDlgItem(win,i),option(i,idx[i]));
 if(!busy){WCHAR s[64];fmt(s,T("В очереди   %d","Queued   %d"),count);SetWindowText(status,s);}
}
void rect(HDC d,int x,int y,int w,int h,int radius,Color fill,Color border){
 SelectObject(d,GetStockObject(DC_PEN));SelectObject(d,GetStockObject(DC_BRUSH));
 SetDCPenColor(d,border);SetDCBrushColor(d,fill);
 RoundRect(d,x,y,x+w,y+h,radius*2,radius*2);
}
void label(HDC d,HFONT f,Color c,int x,int y,int w,int h,const WCHAR *s,UINT flags){
 RECT r={x,y,x+w,y+h};SelectObject(d,f);SetBkMode(d,TRANSPARENT);SetTextColor(d,c);
 DrawText(d,s,-1,&r,DT_NOPREFIX|DT_VCENTER|DT_SINGLELINE|flags);
}
// Rounded four-corner gradient with a one-pixel bevel and feathered falloff.
void glass(HDC d,int x,int y,int w,int h,int r,Color tl,Color tr,Color bl,Color br,Color rim,Color glow,int spread,int strength){
 if(w<2||h<2)return;
 RECT area={x-spread,y-spread,x+w+spread,y+h+spread};if(!RectVisible(d,&area))return;
 int m=spread,bw=w+2*m,bh=h+2*m;r=min(r,min(w,h)/2);
 BITMAPINFO bi={0};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
 bi.bmiHeader.biWidth=bw;bi.bmiHeader.biHeight=-bh;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
 DWORD *pixels=NULL;HBITMAP bmp=CreateDIBSection(d,&bi,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
 if(!bmp)return;
 HDC src=CreateCompatibleDC(d);HGDIOBJ saved=SelectObject(src,bmp);
 for(int j=-m;j<h+m;j++){
  int v=min(100,max(0,100*j/(h-1)));
  Color left=mix(tl,bl,v),right=mix(tr,br,v),line=mix(rim,bl,v/2);
  for(int i=-m;i<w+m;i++){
   float dx=r-min(i,w-1-i)-.5f,dy=r-min(j,h-1-j)-.5f;
   float dist=(dx>0&&dy>0?sqrtf(dx*dx+dy*dy):max(dx,dy))-r;
   int alpha=255;Color c;
   if(dist>0){
    float k=spread?max(0.f,1.f-dist/spread):0;
    k=k*k*(3.f-2.f*k);
    alpha=(int)(strength*k*k);c=glow;
    if(dist<.5f){int a=(int)(255*(.5f-dist));alpha+=a*(255-alpha)/255;c=mix(glow,line,100*a/max(1,alpha));}
   }else{
    float t=(float)i/(w-1);
    int red=GetRValue(left)+(GetRValue(right)-GetRValue(left))*t+.5f;
    int green=GetGValue(left)+(GetGValue(right)-GetGValue(left))*t+.5f;
    int b=GetBValue(left)+(GetBValue(right)-GetBValue(left))*t+.5f;
    c=C(red,green,b);
    if(dist> -1.5f)c=mix(c,line,min(100,(int)(100*(1.5f+dist))));
    if(dist>-.5f)alpha-=(int)((255-strength)*(.5f+dist));
   }
   pixels[(j+m)*bw+i+m]=((DWORD)alpha<<24)|((GetRValue(c)*alpha/255)<<16)|((GetGValue(c)*alpha/255)<<8)|(GetBValue(c)*alpha/255);
  }
 }
 AlphaBlend(d,x-m,y-m,bw,bh,src,0,0,bw,bh,(BLENDFUNCTION){AC_SRC_OVER,0,255,AC_SRC_ALPHA});
 SelectObject(src,saved);DeleteDC(src);DeleteObject(bmp);
}
void tile(HDC d,int x,int y,int w,int h,int radius,Color top,Color bottom,Color rim,Color shade,int blur,int power){
 glass(d,x,y,w,h,radius,top,top,bottom,bottom,rim,shade,blur,power);
}
void wave(HDC d,int x,int y,int size,Color color){
 int heights[]={32,64,100,50,76,40,22};
 for(int i=0;i<7;i++){int h=size*heights[i]/100,b=max(2,size/11);
 rect(d,x+(i-3)*size/6-b/2,y-h/2,b,h,b/2,color,color);}
}
void emblem(HDC d,int x,int y,int z){
 glass(d,x,y,z,z,z/3,C(115,219,255),C(40,162,255),C(10,132,246),C(0,77,190),C(204,230,243),blue,px(12),70);
 wave(d,x+z/2,y+z/2,z*57/100,C(255,255,255));
}
#include "drag.h"
#include "dropcache.h"
void dropzone(HDC d,int width){
 int y=px(150),height=Q-y,cx=X+width/2,cy=y+height/2;
 Color l=light?C(209,246,250):C(36,56,74),r=light?C(216,233,255):C(36,41,49);
 double phase=dragLevel>0?(frameTime()-dragStart)*.0036:0;
 double pulse=.5-.5*cos(phase);
 int glow=(int)(dragLevel*(72+28*pulse));
 int filled=count&&!dragActive;
 if(filled){l=mix(panel,l,28);r=mix(panel,r,28);}
 drawSurface(d,y,width,height,l,r,filled,glow);
 if(filled)return;
 RECT center={X,y,R,Q};if(!RectVisible(d,&center))return;
 int size=min(px(82),height/3),y0=cy-px(29);
 int baseSize=size;
 size+=2*(int)(size*.032*dragLevel*pulse+.5);
 for(int i=0;i<2;i++){
  int bars=min(46,(width/2-baseSize/2-px(34))/px(6));
  for(int k=0;k<bars;k++){
   double amp=(1.-(double)k/bars)*(.5+.5*cos(.44*k))*(.55+.45*sin(k*2.7));
   double crest=.5+.5*cos(k*.46-1.85*phase);
   double rolling=(1.-(double)k/bars)*(.16+.84*crest)*(.65+.35*sin(2.7*k+phase*2.25));
   amp+=dragLevel*(rolling-amp);
   int bar=px(3)+(int)(baseSize*.77*amp+.5);
   Color c=mix(i?mix(r,panel,30):mix(l,panel,30),i?(light?C(32,135,237):C(56,151,255)):C(96,203,255),72-65*k/bars);
   c=mix(c,light?blue:C(133,231,255),(int)(dragLevel*crest*63));
   rect(d,cx+(i?1:-1)*(baseSize/2+px(17)+k*px(6)),y0-bar/2,px(3),bar,px(2),c,c);
  }
 }
 glass(d,cx-size/2,y0-size/2,size,size,size/2,light?C(255,255,255):C(60,87,116),light?C(221,239,255):C(53,68,86),field,mix(field,blue,15),mix(mix(ink,edge,53),accent,glow),blue,px(17+glow/10),80+glow);
 wave(d,cx,y0,size/2,mix(light?blue:C(126,206,255),light?C(0,75,185):C(245,255,255),glow));
 label(d,brand,ink,X,cy+px(19),width,px(29),dragActive?T("Отпустите, чтобы добавить в очередь","Release to add to the queue"):T("Перетащите файлы или папку сюда","Drop files or folders here"),DT_CENTER);
 label(d,small,muted,X,cy+px(50),width,px(21),L"WAV   BRSTM   BCSTM   BFSTM   BWAV   BCWAV   BFWAV   IDSP   FLAC   MP3",DT_CENTER);
}
#define FADE_TIMER 73
#define ACTION_GLOW 16
enum { ABOUT_CLOSE=24, EXIT_BUTTON, LOG_FOLLOW, LOG_EXPAND, COFFEE, COPY_DETAILS, PAY_LINK, SAVE_PROFILE, FADE_COUNT };
static HWND supportWindow;
static HWND closeButton,exitButton,exitDialog;
static int exitRequested;
static int fade[FADE_COUNT],fadeFrom[FADE_COUNT],fadeTo[FADE_COUNT];
static double fadeStart[FADE_COUNT];
static int eased(int from,int to,double elapsed){
 DWORD duration=to>from?210:270;
 if(elapsed>=duration)return to;
 double t=(double)elapsed/duration;
 return (int)(from+(to-from)*t*t*(3.-2.*t)+.5);
}
static void animate(void){
 double now=frameTime();int active=0;
 for(int id=1;id<FADE_COUNT;id++){
  if(fade[id]==fadeTo[id])continue;
  int value=eased(fadeFrom[id],fadeTo[id],now-fadeStart[id]);
  if(value!=fadeTo[id])active=1;
  if(value==fade[id])continue;
  fade[id]=value;
  HWND t=id==ABOUT_CLOSE?closeButton:id==EXIT_BUTTON?exitButton:GetDlgItem(id>=COPY_DETAILS?supportWindow:win,id);if(!t)continue;
  HWND owner=GetParent(t);
  RECT p;GetWindowRect(t,&p);MapWindowPoints(NULL,owner,(POINT*)&p,2);
  InflateRect(&p,px(17),px(17));InvalidateRect(owner,&p,FALSE);
  InvalidateRect(t,NULL,FALSE);
 }
 if(!active)KillTimer(win,FADE_TIMER);
}
void highlight(int id){
 if(hot==id)return;
 double now=frameTime();
 if(hot){fadeFrom[hot]=fade[hot];fadeTo[hot]=0;fadeStart[hot]=now;}
 hot=id;
 if(id){fadeFrom[id]=fade[id];fadeTo[id]=100;fadeStart[id]=now;}
 if(!SetTimer(win,FADE_TIMER,15,NULL)){
  for(int i=0;i<FADE_COUNT;i++)fadeStart[i]=now-300;
  animate();
 }
}

// Parent and owner-drawn control share one contour, including corner pixels.
static void buttonSurface(HDC d,int id,int x,int y,int w,int h,int off,int down,int focus){
 int hover=off?0:fade[id],primary=id==1||id==5||id==20||id==ABOUT_CLOSE||id==PAY_LINK||id==SAVE_PROFILE||cancelInfoButton(id);
 Color base=(id>=9&&id<=11)||id==5?side:bg;
 Color top=light?C(255,255,255):C(63,64,69),bottom=light?C(223,232,245):C(42,43,47);
 Color rim=light?C(184,199,221):C(92,94,102);
 if(primary){top=light?C(18,138,245):C(29,148,255);bottom=light?C(0,91,202):C(0,99,218);rim=light?C(89,182,255):C(109,196,255);}
 if(id==17){top=mix(top,accent,12);bottom=mix(bottom,accent,6);rim=mix(rim,accent,35);}
 if(off){top=mix(base,top,50);bottom=mix(base,bottom,42);rim=mix(base,rim,45);}
 Color shine=primary?(light?C(139,212,255):C(144,217,255)):accent;
 top=mix(top,shine,hover*27/100);bottom=mix(bottom,primary?blue:accent,hover*18/100);
 if(down){Color t=top;top=bottom;bottom=t;}
 int compact=id==LOG_FOLLOW||id==LOG_EXPAND;
 int blur=off?0:px(compact?5:id==5?ACTION_GLOW:primary?12:10);
 Color halo=primary?blue:mix(C(0,0,0),accent,hover);
 int power=off?0:primary?(light?48:75)+hover/2:(light?21:38)+hover*59/100;
 rim=mix(rim,shine,focus?100:hover);
 tile(d,x,y,w,h,compact?px(5):(id==8||id==12||id==22||id==23)?h/2:px(12),top,bottom,rim,halo,blur,power);
}
void shadeButtons(HDC d){
 int ids[]={1,2,3,4,5,6,7,8,9,10,11,17,20,21,22,23,LOG_FOLLOW,LOG_EXPAND,COFFEE};
 for(int k=0;k<LEN(ids);k++){
  HWND t=GetDlgItem(win,ids[k]);
  if(!t||!(GetWindowLongPtr(t,GWL_STYLE)&WS_VISIBLE))continue;
  RECT p;GetWindowRect(t,&p);MapWindowPoints(NULL,win,(POINT*)&p,2);
  buttonSurface(d,ids[k],p.left,p.top,p.right-p.left,p.bottom-p.top,!IsWindowEnabled(t),0,GetFocus()==t);
 }
}
static void folderGlyph(HDC d,int x,int y,Color color){
 int pen=max(1,px(1));
 HPEN stroke=CreatePen(PS_SOLID,pen,color);
 HGDIOBJ prev=SelectObject(d,stroke);
 POINT pts[]={{x,y+px(2)},{x+px(6),y+px(2)},{x+px(8),y+px(4)},{x+px(15),y+px(4)},
 {x+px(15),y+px(14)},{x,y+px(14)},{x,y+px(2)}};
 Polyline(d,pts,LEN(pts));
 MoveToEx(d,x,y+px(6),NULL);LineTo(d,x+px(15),y+px(6));
 SelectObject(d,prev);DeleteObject(stroke);
}
// Use the list's real top row so keyboard navigation and dragging stay in sync.
typedef struct {int page,limit,travel,thumb,pos;} ScrollMetrics;
static ScrollMetrics metrics(int n,int top,int height,int row,int minimum){
 ScrollMetrics m={0};
 m.page=max(1,height/max(1,row));m.limit=max(0,n-m.page);
 if(!m.limit||height<2)return m;
 m.thumb=min(height-1,max(minimum,(int)((long long)height*m.page/n)));
 m.travel=height-m.thumb;
 m.pos=(int)(((long long)m.travel*min(m.limit,max(0,top))+m.limit/2)/m.limit);
 return m;
}
static int rowAt(ScrollMetrics m,int y){
 if(!m.travel)return 0;
 return (int)(((long long)min(m.travel,max(0,y))*m.limit+m.travel/2)/m.travel);
}
#include "journal.h"
static ScrollMetrics currentScroll(void){
 RECT r;GetClientRect(box,&r);
 return metrics(count,(int)SendMessage(box,LB_GETTOPINDEX,0,0),r.bottom,px(58),px(30));
}
static void scrollToRow(int top){
 ScrollMetrics m=currentScroll();
 SendMessage(box,LB_SETTOPINDEX,min(m.limit,max(0,top)),0);
 InvalidateRect(rail,NULL,FALSE);
}
static void syncRail(void){
 if(dragActive||expanded)return;
 if(timeline&&W&&H){
  int show=count?SW_SHOWNA:SW_HIDE;
  int total=R-X,lh=Q-px(228);
  RECT rc;GetClientRect(box,&rc);
  if(rc.bottom!=lh){
   MoveWindow(box,X+px(12),px(162),total-px(24),lh,TRUE);
   MoveWindow(rail,R-px(28),px(162),px(16),lh,TRUE);
  }
  ShowWindow(playBtn,show);ShowWindow(halt,show);ShowWindow(timeline,show);
 }
 if(!rail||!box||!W||!H)return;
 ScrollMetrics m=currentScroll();int show=m.limit>0;
 int width=R-X-px(24)-(show?px(16):0);
 RECT old;GetClientRect(box,&old);
 if(old.right!=width)MoveWindow(box,X+px(12),px(162),width,Q-px(228),TRUE);
 if(show!=!!(GetWindowLongPtr(rail,GWL_STYLE)&WS_VISIBLE))ShowWindow(rail,show?SW_SHOWNA:SW_HIDE);
 if(show)InvalidateRect(rail,NULL,FALSE);
}
static void wheelList(WPARAM w){
 static int delta;
 delta+=GET_WHEEL_DELTA_WPARAM(w);
 int steps=delta/WHEEL_DELTA;delta%=WHEEL_DELTA;
 if(!steps)return;
 UINT lines=3;SystemParametersInfo(SPI_GETWHEELSCROLLLINES,0,&lines,0);
 ScrollMetrics m=currentScroll();
 int amount=lines==WHEEL_PAGESCROLL?m.page:(int)min(lines,(UINT)m.page);
 scrollToRow((int)SendMessage(box,LB_GETTOPINDEX,0,0)-steps*amount);
}
static LRESULT CALLBACK listEvents(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data){
 if(msg==WM_MOUSEWHEEL){wheelList(w);return 0;}
 LRESULT result=DefSubclassProc(h,msg,w,l);
 if(rail&&(msg==WM_KEYDOWN||msg==WM_VSCROLL||msg==WM_LBUTTONDOWN||msg==WM_TIMER||msg==LB_SETCURSEL||msg==WM_CHAR))
  InvalidateRect(rail,NULL,FALSE);
 return result;
}
static LRESULT CALLBACK railProc(HWND h,UINT msg,WPARAM w,LPARAM l){
 static struct RailState {int grip,drag,over;} states[2];
 int journal=h==logRail;
 struct RailState *state=&states[journal];
 int y=(short)HIWORD(l);
 switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_MOUSEWHEEL:if(journal)wheelLog(w);else wheelList(w);return 0;
 case WM_LBUTTONDOWN:{
  ScrollMetrics m=(journal?logMetrics():currentScroll());
  if(!m.limit)return 0;
  if(y<m.pos||y>=m.pos+m.thumb){
   int top=journal?firstLog():(int)SendMessage(box,LB_GETTOPINDEX,0,0);
   top+=y<m.pos?-m.page:m.page;if(journal)logPosition(top,1);else scrollToRow(top);return 0;
  }
  state->grip=y-m.pos;state->drag=1;SetCapture(h);InvalidateRect(h,NULL,FALSE);return 0;}
 case WM_MOUSEMOVE:
  if(!state->over){TRACKMOUSEEVENT e={sizeof(e),TME_LEAVE,h,0};TrackMouseEvent(&e);state->over=1;InvalidateRect(h,NULL,FALSE);}
  if(state->drag){int row=rowAt(journal?logMetrics():currentScroll(),y-state->grip);if(journal)logPosition(row,1);else scrollToRow(row);}
  return 0;
 case WM_MOUSELEAVE:state->over=0;InvalidateRect(h,NULL,FALSE);return 0;
 case WM_CANCELMODE:case WM_LBUTTONUP:if(GetCapture()==h)ReleaseCapture();return 0;
 case WM_CAPTURECHANGED:state->drag=0;InvalidateRect(h,NULL,FALSE);return 0;
 case WM_PAINT:{
  PAINTSTRUCT ps;HDC dest=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);
  HDC d=CreateCompatibleDC(dest);HBITMAP bmp=CreateCompatibleBitmap(dest,r.right,r.bottom);
  if(d&&bmp){
   HGDIOBJ saved=SelectObject(d,bmp);FillRect(d,&r,paper);
   ScrollMetrics m=(journal?logMetrics():currentScroll());
   if(m.limit){
    int size=px(state->over||state->drag?9:6),x=(r.right-size)/2;
    Color track=mix(panel,edge,light?42:32);
    Color thumb=state->drag?blue:state->over?accent:mix(muted,accent,light?48:38);
    tile(d,x,0,size,r.bottom,size/2,track,track,track,0,0,0);
    tile(d,x,m.pos,size,m.thumb,size/2,mix(thumb,ink,6),thumb,thumb,0,0,0);
   }
   BitBlt(dest,0,0,r.right,r.bottom,d,0,0,SRCCOPY);SelectObject(d,saved);
  }
  if(bmp)DeleteObject(bmp);if(d)DeleteDC(d);EndPaint(h,&ps);return 0;}
 }
 return DefWindowProc(h,msg,w,l);
}

static void stamp(WCHAR *s,DWORD ms){
 swprintf(s,24,L"%02lu:%02lu",ms/60000,(ms/1000)%60);
}
static DWORD timeAt(int x,int width,DWORD total){
 int span=max(1,width-px(12));
 int point=min(span,max(0,x-px(6)));
 return (DWORD)(((ULONGLONG)point*total)/span);
}
static void moveSeek(HWND h,int x){
 RECT r;GetClientRect(h,&r);
 positionMs=timeAt(x,r.right,lengthMs);
 InvalidateRect(h,NULL,FALSE);
}
static LRESULT CALLBACK timeProc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_ERASEBKGND:return 1;
 case WM_SETCURSOR:SetCursor(LoadCursor(NULL,hasAudio()?IDC_HAND:IDC_ARROW));return TRUE;
 case WM_LBUTTONDOWN:
  if(hasAudio()){seekResume=playing;pauseAudio();seekDrag=1;SetCapture(h);moveSeek(h,(short)LOWORD(l));}
  return 0;
 case WM_MOUSEMOVE:if(seekDrag)moveSeek(h,(short)LOWORD(l));return 0;
 case WM_LBUTTONUP:
  if(seekDrag){moveSeek(h,(short)LOWORD(l));seekDrag=0;ReleaseCapture();if(seekResume)playFromPosition();}
  return 0;
 case WM_CAPTURECHANGED:seekDrag=0;return 0;
 case WM_PAINT:{
  PAINTSTRUCT ps;HDC dest=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);
  int width=r.right,height=r.bottom;
  HDC d=CreateCompatibleDC(dest);HBITMAP bitmap=CreateCompatibleBitmap(dest,width,height);
  if(d&&bitmap){
   HGDIOBJ orig=SelectObject(d,bitmap);FillRect(d,&r,paper);
   int i=selection();
   const WCHAR *s=T("Выберите файл","Select a file");
   if(i>=0){const WCHAR *p=wcsrchr(paths[i],L'\\');s=p?p+1:paths[i];}
   if(busy==3)s=T("Подготовка звука…","Preparing audio…");
   WCHAR now[24],total[24],clock[64];stamp(now,positionMs);stamp(total,lengthMs);
   fmt(clock,L"%ls / %ls",now,total);
   label(d,small,ink,px(3),0,width-px(119),px(21),s,DT_END_ELLIPSIS);
   label(d,small,hasAudio()?accent:muted,width-px(116),0,px(113),px(21),clock,DT_RIGHT);
   int y=px(31),size=px(4),span=max(1,width-px(12));
   int done=lengthMs?(int)((ULONGLONG)positionMs*span/lengthMs):0;
   tile(d,px(6),y-size/2,span,size,size/2,edge,edge,edge,0,0,0);
   if(done>1)tile(d,px(6),y-size/2,done,size,size/2,accent,blue,blue,0,0,0);
   if(hasAudio()){int radius=px(5);tile(d,px(6)+done-radius,y-radius,radius*2,radius*2,radius,accent,blue,accent,0,0,0);}
   BitBlt(dest,0,0,width,height,d,0,0,SRCCOPY);SelectObject(d,orig);
  }
  if(bitmap)DeleteObject(bitmap);if(d)DeleteDC(d);EndPaint(h,&ps);return 0;}
 }
 return DefWindowProc(h,m,w,l);
}

void drawRow(DRAWITEMSTRUCT *o){
 if(o->itemID==(UINT)-1)return;
 HDC d=o->hDC;RECT r=o->rcItem;int w=r.right-r.left,h=r.bottom-r.top;
 FillRect(d,&r,paper);WCHAR path[N]={0};
 if(SendMessage(box,LB_GETTEXT,o->itemID,(LPARAM)path)==LB_ERR)return;
 WCHAR *name=wcsrchr(path,L'\\');name=name?name+1:path;
 WCHAR *dot=wcsrchr(name,L'.'),type[12]={0};
 if(dot){lstrcpyn(type,dot+1,12);CharUpperBuff(type,lstrlen(type));}
 int y=r.top,selected=o->itemState&ODS_SELECTED;
 Color body=mix(panel,field,selected?85:44);
 tile(d,1,y+px(3),w-2,h-px(6),px(10),selected?mix(body,accent,22):body,mix(body,panel,25),selected?accent:mix(edge,panel,54),0,0,0);
 Color tint=!wcscmp(type,L"BWAV")?blue:accent;
 int z=px(34);
 tile(d,px(12),y+(h-z)/2,z,z,px(10),mix(body,tint,26),mix(body,tint,10),mix(body,tint,48),0,0,0);
 wave(d,px(12)+z/2,y+h/2,px(18),tint);
 label(d,bold,ink,px(58),y+px(7),w-px(147),px(23),name,DT_END_ELLIPSIS);
 if(name>path)name[-1]=0;
 label(d,small,muted,px(58),y+px(30),w-px(147),px(20),path,DT_PATH_ELLIPSIS);
 label(d,small,tint,w-px(80),y,px(66),h,type,DT_RIGHT);
}
void paint(HDC d){
 RECT r={0,0,W,H};FillRect(d,&r,(HBRUSH)GetStockObject(DC_BRUSH));
 rect(d,0,0,W,H,0,bg,bg);rect(d,S,0,1,H,0,edge,edge);
 int a=px(20),b=S-2*a,u=R-X;

 int z=min(px(48),S/6);
 emblem(d,a,px(26),z);
 label(d,brand,ink,a+z+px(10),px(13),S-a-z-px(12),px(24),L"Revolution",0);
 label(d,bold,accent,a+z+px(10),px(36),b-z,px(21),L"Audio Converter",0);
 label(d,small,muted,a+z+px(10),px(58),b-z,px(19),L"v2.8.8",0);
 rect(d,a,px(90),b,1,0,edge,edge);
 label(d,small,accent,a,px(107),b,px(20),T("ПАРАМЕТРЫ","SETTINGS"),0);
 const WCHAR *labels[]={T("Формат результата","Output format"),T("Зацикливание","Loop mode"),T("Начало цикла в сэмплах","Loop start in samples"),T("Каналов на дорожку","Channels per track")};
 for(int i=0;i<4;i++)label(d,bold,i==0||sel(out)?ink:muted,a,px(145+i*76),b,px(20),labels[i],0);
 tile(d,a,px(321),b,px(38),px(12),field,field,edge,C(0,0,0),px(4),50);
 if(H>=px(655)){
 label(d,small,muted,a,px(452),b,px(22),T("Вход WAV • PCM 16 бит","WAV input • 16-bit PCM"),0);
 label(d,small,muted,a,px(473),b,px(22),T("Вход • IDSP, FLAC, MP3","Input • IDSP, FLAC, MP3"),0);}

 label(d,title,ink,X,px(22),u-px(262)-(u>=px(662)?px(190):px(40)),px(42),T("Конвертер","Converter"),0);
 label(d,normal,muted,X,px(64),u,px(22),T("Аудиофайлы","Audio files"),0);
 if(!expanded)dropzone(d,u);
 // The cached panel includes its shadow margin. Composite all button halos last.
 shadeButtons(d);
 if(!expanded){
 if(count&&!dragActive)rect(d,X+px(14),Q-px(61),u-px(28),1,0,edge,edge);
 label(d,bold,ink,X,Q+px(15),u,px(24),T("Папка результата","Output folder"),0);
 label(d,normal,muted,X,Q+px(43),u-px(222),px(38),beside?T("Папка каждого исходного файла","Each source folder"):*dir?dir:T("Выберите папку результата","Choose an output folder"),DT_PATH_ELLIPSIS);
 }
 int logY=expanded?px(54):Q;
 label(d,bold,ink,X,logY+px(96),u,px(24),T("Журнал","Activity log"),0);
 tile(d,X,logY+px(127),u,H-logY-px(149),px(16),panel,panel,edge,C(0,0,0),px(9),light?25:84);
 if(!IsWindowVisible(logbox))label(d,normal,muted,X+px(16),logY+px(139),u-px(32),px(24),T("Здесь появятся результаты обработки.","Processing results will appear here."),0);
}
#include "cup.h"
void drawButton(DRAWITEMSTRUCT *o){
 int id=o->CtlID,w=o->rcItem.right,h=o->rcItem.bottom;
 if(w<2||h<2)return;
 int off=o->itemState&ODS_DISABLED,down=o->itemState&ODS_SELECTED;
 int pick=id>=9&&id<=11,primary=id==5||id==1||id==20||id==ABOUT_CLOSE||id==PAY_LINK||id==SAVE_PROFILE||cancelInfoButton(id);
 Color base=id>=LOG_FOLLOW||id==EXIT_BUTTON||id==ABOUT_CLOSE||id==23||id==22?bg:id>=20?panel:pick||id==5||id>=18?side:bg;
 Color fg=off?muted:primary?C(255,255,255):ink;
 HDC d=CreateCompatibleDC(o->hDC);
 HBITMAP surface=CreateCompatibleBitmap(o->hDC,w,h);
 if(!surface||!d){if(surface)DeleteObject(surface);if(d)DeleteDC(d);return;}
 HGDIOBJ original=SelectObject(d,surface);
 SetDCBrushColor(d,base);FillRect(d,&o->rcItem,(HBRUSH)GetStockObject(DC_BRUSH));
 if((id==20||id==21)&&count&&!dragActive){
  // Continue the queue gradient through the transparent corners of the player.
  POINT pos={0};MapWindowPoints(o->hwndItem,win,&pos,1);
  int saved=SaveDC(d);
  if(saved){
   SetViewportOrgEx(d,-pos.x,-pos.y,NULL);
   IntersectClipRect(d,pos.x,pos.y,pos.x+w,pos.y+h);
   dropzone(d,R-X);
   RestoreDC(d,saved);
  }
 }
 if(id!=12&&(id<18||id>=20))buttonSurface(d,id,0,0,w,h,off,down,o->itemState&ODS_FOCUS);
 WCHAR s[100];GetWindowText(o->hwndItem,s,100);
 const WCHAR *icon=cancelInfoButton(id)?L"":id==17?L"":id==1?L"\xE710":id==5?L"":id==7?L"\xE774":NULL;
 if(id==SAVE_PROFILE&&w==px(252)){
  HICON mark=LoadImageW(GetModuleHandle(NULL),MAKEINTRESOURCEW(2),IMAGE_ICON,px(24),px(24),LR_SHARED);
  if(mark)DrawIconEx(d,px(14),(h-px(24))/2,mark,px(24),px(24),0,NULL,DI_NORMAL);
  label(d,bold,fg,px(36),0,w-px(44),h,s,DT_CENTER);
 }
 else if(id==COFFEE){
  int full=w>px(100);
  cup(d,full?px(21):w/2,h/2,light?C(169,94,0):C(255,211,94));
  if(full)label(d,bold,fg,px(37),0,w-px(44),h,s,DT_CENTER);
 }
 else if(id==LOG_FOLLOW||id==LOG_EXPAND){
  int cx=w/2,cy=h/2,z=max(3,(w+1)/4),t=max(2,2*z/3);
  Color tint=(id==LOG_FOLLOW?follow:expanded)?accent:muted;
  HPEN pen=CreatePen(PS_SOLID,max(1,(w+5)/12),mix(tint,ink,fade[id]/3));
  HGDIOBJ saved=SelectObject(d,pen);
  if(id==LOG_FOLLOW){
   for(int j=-1;j<=0;j++){
    int y=cy+j*z;
    POINT v[]={{cx-z,y},{cx,y+t},{cx+z,y}};Polyline(d,v,3);
   }
   MoveToEx(d,cx-z,cy+z,NULL);LineTo(d,cx+z+1,cy+z);
  }else for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2){
   int a=expanded?z-t:z,b=expanded?z:z-t;
   POINT v[]={{cx+i*b,cy+j*a},{cx+i*a,cy+j*a},{cx+i*a,cy+j*b}};Polyline(d,v,3);
  }
  SelectObject(d,saved);DeleteObject(pen);
 }
 else if(id==23){
  int cx=w/2,cy=h/2;
  Color tint=mix(accent,ink,fade[23]/2);
  tile(d,cx-px(2),cy-px(8),px(4),px(10),px(2),tint,tint,tint,0,0,0);
  tile(d,cx-px(2),cy+px(4),px(4),px(4),px(2),tint,tint,tint,0,0,0);
 }
 else if(id==22){
  int x=w/2,y=h/2;
  POINT shape[]={{x-px(10),y-px(3)},{x-px(6),y-px(3)},{x-px(1),y-px(8)},{x-px(1),y+px(8)},{x-px(6),y+px(3)},{x-px(10),y+px(3)}};
  Color color=off?muted:accent;
  SelectObject(d,GetStockObject(DC_BRUSH));SelectObject(d,GetStockObject(DC_PEN));
  SetDCBrushColor(d,color);SetDCPenColor(d,color);Polygon(d,shape,6);
  HPEN pen=CreatePen(PS_SOLID,max(1,px(2)),color);HGDIOBJ before=SelectObject(d,pen);
  for(int t=0;t<2;t++){
   int r=px(5+4*t);
   POINT pts[17];for(int j=0;j<17;j++){double a=(j-8)*0.11;pts[j]=(POINT){x+(int)round(r*cos(a)),y+(int)round(r*sin(a))};}
   Polyline(d,pts,17);
  }
  SelectObject(d,before);DeleteObject(pen);
 }
 else if(id==20||id==21){
  int cx=id==20?px(18):w/2,cy=h/2;
  if(id==21)tile(d,cx-px(6),cy-px(6),px(12),px(12),px(2),fg,fg,fg,0,0,0);
  else{
   if(playing){
    rect(d,cx-px(5),cy-px(6),px(4),px(12),1,fg,fg);
    rect(d,cx+px(2),cy-px(6),px(4),px(12),1,fg,fg);
   }else{
    POINT tri[]={{cx-px(4),cy-px(6)},{cx-px(4),cy+px(6)},{cx+px(6),cy}};
    SelectObject(d,GetStockObject(DC_BRUSH));SelectObject(d,GetStockObject(DC_PEN));
    SetDCBrushColor(d,fg);SetDCPenColor(d,fg);Polygon(d,tri,3);
   }
   label(d,bold,fg,px(31),0,w-px(35),h,s,DT_CENTER);
  }
 }
 else if(id==12||id==18||id==19){
  int on=id==12?beside:tailMode==id-17,z=px(18),x=px(3),y=(h-z)/2;
  int hover=off?0:fade[id];
  Color line=off?muted:(on||(o->itemState&ODS_FOCUS))?accent:mix(muted,accent,hover);
  Color fill=on?(off?muted:blue):mix(field,accent,hover/5);
  tile(d,x,y,z,z,px(5),fill,fill,line,accent,px(3),hover/2);
  if(on){
   HPEN pen=CreatePen(PS_SOLID,max(1,px(2)),C(255,255,255));HGDIOBJ old=SelectObject(d,pen);
   POINT tick[]={{x+px(4),y+px(9)},{x+px(8),y+px(13)},{x+px(15),y+px(5)}};
   Polyline(d,tick,3);SelectObject(d,old);DeleteObject(pen);
  }
  SIZE measured;SelectObject(d,bold);GetTextExtentPoint32(d,s,lstrlen(s),&measured);
  HFONT compact=NULL;
  if(measured.cx>w-px(29)){
   LOGFONT font;GetObject(bold,sizeof font,&font);
   font.lfHeight=-max(1,(int)(abs(font.lfHeight)*(w-px(31))/measured.cx));
   compact=CreateFontIndirect(&font);
  }
  label(d,compact?compact:bold,off?muted:mix(ink,accent,hover*3/4),px(29),0,w-px(29),h,s,DT_END_ELLIPSIS);
  if(compact){SelectObject(d,bold);DeleteObject(compact);}
 }
 else if(icon){SIZE size;SelectObject(d,bold);GetTextExtentPoint32(d,s,lstrlen(s),&size);
 int x=(w-size.cx-px(24))/2;
 if(id==17)folderGlyph(d,x+px(2),(h-px(16))/2,off?muted:accent);
 else if(id==5||cancelInfoButton(id)){
  int size=px(12),left=x+(px(20)-size)/2,top=(h-size)/2;
  if(busy&&busy!=3&&! (id==5&&checkingInfo()))tile(d,left,top,size,size,px(2),fg,fg,fg,0,0,0);
  else{
   POINT tri[]={{left+px(1),top},{left+px(1),top+size},{left+size,top+size/2}};
   SelectObject(d,GetStockObject(DC_BRUSH));SelectObject(d,GetStockObject(DC_PEN));
   SetDCBrushColor(d,fg);SetDCPenColor(d,fg);Polygon(d,tri,3);
  }
 }
 else label(d,symbol,fg,x,0,px(20),h,icon,0);
 label(d,bold,fg,x+px(24),0,w-x-px(24),h,s,0);}
 else if(pick){label(d,bold,fg,px(15),0,w-px(47),h,s,0);
 label(d,symbol,menuID==id?accent:muted,w-px(33),0,px(26),h,menuID==id?L"\xE70E":L"\xE70D",DT_CENTER);}
 else label(d,id==8?symbol:bold,fg,0,0,w,h,s,DT_CENTER);
 BitBlt(o->hDC,0,0,w,h,d,0,0,SRCCOPY);
 SelectObject(d,original);DeleteObject(surface);DeleteDC(d);
}
LRESULT CALLBACK hoverProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR sub,DWORD_PTR data){
 int key=h==closeButton?ABOUT_CLOSE:h==exitButton?EXIT_BUTTON:GetDlgCtrlID(h);
 if(m==WM_MOUSEMOVE&&IsWindowEnabled(h)){TRACKMOUSEEVENT ev={sizeof ev,TME_LEAVE,h,0};TrackMouseEvent(&ev);highlight(key);}
 if(m==WM_MOUSELEAVE||m==WM_ENABLE)if(hot==key)highlight(0);
 if(m==WM_SETCURSOR&&IsWindowEnabled(h)){SetCursor(LoadCursor(NULL,IDC_HAND));return TRUE;}
 return DefSubclassProc(h,m,w,l);
}
HWND btn(int id){
 HWND h=item(L"button",L"",0,0,1,1,BS_OWNERDRAW|WS_TABSTOP,id,normal);
 SetWindowSubclass(h,hoverProc,1,0);return h;
}
void place(HWND h,int x,int y,int w,int height){MoveWindow(h,x,y,w,height,TRUE);}
void layout(){
 if(!start)return;
 RECT r;GetClientRect(win,&r);W=r.right;H=r.bottom;
 S=min(px(310),max(px(244),W/4));int pad=min(px(48),max(px(24),W/34));
 X=S+pad;R=W-pad;Q=H-px(244)-max(0,H-px(620))/4;
 int a=px(20),b=S-2*a,u=R-X;
 place(out,a,px(169),b,px(38));place(loop,a,px(245),b,px(38));
 place(point,a+px(14),px(330),b-px(28),px(22));place(tracks,a,px(397),b,px(38));
 // The checkbox windows paint opaque backgrounds. Keep the full halo outside them.
 int bottomMargin=px(H<px(600)?19:24);
 int actionHeight=px(44),actionY=H-bottomMargin-actionHeight;
 int checksEnd=actionY-px(ACTION_GLOW)-px(3);
 int checksStart=px(397)+px(38)+px(10);
 int gap=px(2),checkHeight=min(px(29),(checksEnd-checksStart-gap)/2);
 place(addTail,a,checksEnd-2*checkHeight-gap,b,checkHeight);
 place(cutTail,a,checksEnd-checkHeight,b,checkHeight);
 place(start,a,actionY,b,actionHeight);
 int cw=u>=px(662)?px(190):px(40);
 place(coffeeBtn,R-px(252)-cw,px(19),cw,px(40));
 place(speaker,R-px(240),px(19),px(40),px(40));
 place(lang,R-px(188),px(19),px(84),px(40));
 place(theme,R-px(92),px(19),px(40),px(40));
 place(aboutBtn,R-px(40),px(19),px(40),px(40));
 place(status,X+px(125),px(66),u-px(125),px(20));
 place(add,X,px(96),px(180),px(38));place(addFolder,X+px(188),px(96),px(174),px(38));
 if(u>=px(610))place(info,X+px(370),px(96),px(116),px(38));
 else place(info,R-px(112),expanded?px(146):Q+px(89),px(112),px(32));
 place(clear,R-px(112),px(96),px(112),px(38));
 place(playBtn,X+px(12),Q-px(52),px(115),px(38));
 place(halt,X+px(134),Q-px(52),px(40),px(38));
 place(timeline,X+px(187),Q-px(54),u-px(200),px(42));
 int listH=Q-px(228);
 place(box,X+px(12),px(162),u-px(24)-(count>listH/px(58)?px(16):0),listH);
 place(rail,R-px(28),px(162),px(16),listH);syncRail();
 place(reset,X+px(163),Q+px(12),min(px(367),u-px(163)),px(30));
 place(browse,R-px(208),Q+px(43),px(100),px(38));
 place(openBtn,R-px(100),Q+px(43),px(100),px(38));
 int ly=expanded?px(54):Q,lh=H-ly-px(174),top=firstLog();
 const WCHAR *caption=T("Журнал","Activity log");
 HDC measure=GetDC(win);HGDIOBJ prev=SelectObject(measure,bold);
 SIZE extent={px(80),px(20)};
 GetTextExtentPoint32W(measure,caption,lstrlenW(caption),&extent);
 SelectObject(measure,prev);ReleaseDC(win,measure);
 int size=max(px(18),extent.cy),left=X+extent.cx+px(8);
 int y=ly+px(96)+(px(24)-size)/2;
 place(followBtn,left,y,size,size);
 place(expandBtn,left+size+px(5),y,size,size);
 place(logbox,X+px(15),ly+px(139),u-px(46),lh);
 RECT format;SendMessage(logbox,EM_GETRECT,0,(LPARAM)&format);
 place(logRail,R-px(27),ly+px(139)+format.top,px(16),max(1,format.bottom-format.top));
 logPosition(follow?INT_MAX:top,0);
 InvalidateRect(win,NULL,FALSE);
}
static void expandLog(void){
 expanded=!expanded;
 HWND controls[]={box,rail,playBtn,halt,timeline,reset,browse,openBtn};
 for(int i=0;i<LEN(controls);i++)ShowWindow(controls[i],expanded||(!count&&i<5)?SW_HIDE:SW_SHOWNA);
 logTips(0);layout();
}
HFONT face(int size,int weight,LPCWSTR name){
 return CreateFont(-px(size),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,name);
}
void prefs(int save){
 BYTE flags[2]={(BYTE)english,(BYTE)light};DWORD n=2;
 if(save)RegSetKeyValue(HKEY_CURRENT_USER,L"Software\\OpenRevolution",L"Appearance",REG_BINARY,flags,n);
 else if(RegGetValue(HKEY_CURRENT_USER,L"Software\\OpenRevolution",L"Appearance",RRF_RT_REG_BINARY,NULL,flags,&n)==ERROR_SUCCESS){english=!!flags[0];light=!!flags[1];}
}
static int menuRows,menuRowH,menuPad,menuWidth,menuHeight,cursorRow;
static HWND choices;
static int intensity[MAX_OUTPUT_ROWS],firstChoice,visibleChoices;
static int currentChoice(void){return menuID==OUTPUT_MENU?outputRow:idx[menuID];}
static int choiceOffset(int first,int row,int visible,int total){
 if(row<first)first=row;
 else if(row>=first+visible)first=row-visible+1;
 return max(0,min(first,total-visible));
}
static void closeChoices(int value){
 if(!choices)return;
 HWND old=choices;int id=menuID;choices=NULL;menuID=0;
 DestroyWindow(old);
 if(value>=0&&value<menuRows){if(id==OUTPUT_MENU)chooseOutput(value);else{idx[id]=value;refresh();}}
 InvalidateRect(GetDlgItem(win,id),NULL,FALSE);
}
static void pointChoice(int i){
 if(i==cursorRow)return;
 if(i>=0)firstChoice=choiceOffset(firstChoice,i,visibleChoices,menuRows);
 cursorRow=i;SetTimer(choices,1,15,NULL);
 InvalidateRect(choices,NULL,FALSE);
}
static int hitChoice(int x,int y){
 if(x<menuPad||x>=menuWidth-menuPad||y<menuPad||y>=menuPad+menuRowH*visibleChoices)return -1;
 return firstChoice+(y-menuPad)/menuRowH;
}
static void drawChoices(HDC d){
 int w=menuWidth,h=menuHeight;
 Color base=light?C(255,255,255):C(41,43,47);
 rect(d,0,0,w,h,0,base,base);
 tile(d,0,0,w,h,px(14),base,base,mix(edge,accent,26),0,0,0);
 if(visibleChoices<menuRows){
  int span=h-2*menuPad,thumb=max(px(16),span*visibleChoices/menuRows);
  int y=menuPad+(span-thumb)*firstChoice/(menuRows-visibleChoices);
  tile(d,w-px(6),y,px(3),thumb,px(2),accent,blue,accent,0,0,0);
 }
 for(int i=firstChoice;i<firstChoice+visibleChoices;i++){
  int y=menuPad+(i-firstChoice)*menuRowH,selected=i==currentChoice(),hover=intensity[i];
  int left=menuPad+px(11);
  Color active=light?C(0,96,192):C(111,200,255);
  if(selected||hover){
   Color t=mix(base,blue,(selected?13:0)+hover*12/100);
   Color b=mix(base,blue,(selected?20:0)+hover*14/100);
   tile(d,menuPad,y+px(1),w-2*menuPad,menuRowH-px(2),px(9),t,b,mix(base,accent,(selected?50:0)+hover*28/100),0,0,0);
  }
  if(menuID==9){
   int z=px(26),cy=y+menuRowH/2;
   Color tint=selected?active:mix(muted,accent,60);
   Color chip=mix(base,tint,light?10:18);
   tile(d,left,cy-z/2,z,z,px(7),chip,chip,mix(chip,tint,22),0,0,0);
   if(i==0)wave(d,left+z/2,cy,px(15),tint);
   else if(i<=3){
    for(int j=0;j<3;j++){
     int by=cy+px(4)*j-px(4);
     rect(d,left+px(6),by,px(14-j*2),max(1,px(2)),1,tint,tint);
    }
   }else{
    int stem=left+px(14),thick=max(1,px(2));
    rect(d,stem,cy-px(8),thick,px(13),1,tint,tint);
    rect(d,stem,cy-px(8),px(6),px(3),1,tint,tint);
    rect(d,stem-px(6),cy+px(2),px(8),px(6),px(3),tint,tint);
   }
   left+=z+px(9);
  }
  if(menuID==OUTPUT_MENU){
   OutputRow *item=&outputs[i];
   if(i>firstChoice&&item->kind!=outputs[i-1].kind)rect(d,left,y,w-2*left,1,0,edge,edge);
   WCHAR api[32];
   if(item->kind==2)fmt(api,L"waveOut %u",item->number);
   else wcscpy(api,item->kind?L"WASAPI":T("Авто","Auto"));
   int cy=y+menuRowH/2,z=px(26);
   Color tint=selected?active:mix(muted,accent,65),chip=mix(base,tint,light?10:18);
   tile(d,left,cy-z/2,z,z,px(7),chip,chip,mix(chip,tint,22),0,0,0);
   wave(d,left+z/2,cy,px(15),tint);
   left+=z+px(10);
   label(d,small,tint,left,y,px(90),menuRowH,api,0);
   left+=px(94);
   label(d,selected?bold:normal,selected?active:ink,left,y,w-left-menuPad-px(36),menuRowH,item->name,DT_END_ELLIPSIS);
  }else label(d,bold,selected?active:ink,left,y,w-left-menuPad-px(31),menuRowH,option(menuID,i),DT_END_ELLIPSIS);
  if(selected){
   int cx=w-menuPad-px(19),cy=y+menuRowH/2,z=px(18);
   tile(d,cx-z/2,cy-z/2,z,z,z/2,blue,blue,blue,0,0,0);
   HPEN pen=CreatePen(PS_SOLID,max(1,px(2)),C(255,255,255));
   HGDIOBJ prev=SelectObject(d,pen);
   POINT mark[]={{cx-px(4),cy},{cx-px(1),cy+px(3)},{cx+px(5),cy-px(3)}};
   Polyline(d,mark,3);SelectObject(d,prev);DeleteObject(pen);
  }
 }
}
static LRESULT CALLBACK choiceProc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
 case WM_ERASEBKGND:return 1;
 case WM_MOUSEMOVE:{
  TRACKMOUSEEVENT e={sizeof(e),TME_LEAVE,h,0};TrackMouseEvent(&e);
  pointChoice(hitChoice((short)LOWORD(l),(short)HIWORD(l)));return 0;}
 case WM_MOUSELEAVE:pointChoice(-1);return 0;
 case WM_LBUTTONDOWN:{int row=hitChoice((short)LOWORD(l),(short)HIWORD(l));if(row>=0)closeChoices(row);return 0;}
 case WM_TIMER:{
  int more=0;
  for(int i=0;i<menuRows;i++){
   int goal=i==cursorRow?100:0;
   int delta=goal-intensity[i];
   intensity[i]+=min(19,max(-14,delta));
   more|=intensity[i]!=goal;
  }
  InvalidateRect(h,NULL,FALSE);if(!more)KillTimer(h,1);return 0;}
 case WM_PAINT:{
  PAINTSTRUCT ps;HDC outDC=BeginPaint(h,&ps);
  HDC d=CreateCompatibleDC(outDC);HBITMAP bmp=CreateCompatibleBitmap(outDC,menuWidth,menuHeight);
  if(d&&bmp){HGDIOBJ saved=SelectObject(d,bmp);drawChoices(d);BitBlt(outDC,0,0,menuWidth,menuHeight,d,0,0,SRCCOPY);SelectObject(d,saved);}
  if(bmp)DeleteObject(bmp);if(d)DeleteDC(d);EndPaint(h,&ps);return 0;}
 case WM_CLOSE:closeChoices(-1);return 0;
 case WM_DESTROY:KillTimer(h,1);if(h==choices){choices=NULL;menuID=0;}return 0;
 }
 return DefWindowProc(h,m,w,l);
}
static void selectItem(int id){
 if(choices){closeChoices(-1);return;}
 HWND anchor=GetDlgItem(win,id);RECT r;GetWindowRect(anchor,&r);
 MONITORINFO mi={.cbSize=sizeof(mi)};
 if(!GetMonitorInfo(MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST),&mi))return;
 RECT a=mi.rcWork;int gap=px(5);
 int audio=id==OUTPUT_MENU;
 if(audio&&busy)return;
 menuRows=audio?enumerateOutputs():id==9?7:3;menuPad=px(6);menuWidth=r.right-r.left;
 int available=max(a.bottom-r.bottom,r.top-a.top)-gap;
 if(audio){
  int desired=px(430);
  HDC dc=GetDC(win);HGDIOBJ old=SelectObject(dc,bold);
  for(int i=0;i<menuRows;i++){
   SIZE extent={0};GetTextExtentPoint32W(dc,outputs[i].name,lstrlenW(outputs[i].name),&extent);
   desired=max(desired,extent.cx+px(198));
  }
  SelectObject(dc,old);ReleaseDC(win,dc);
  menuWidth=min(desired,min(px(720),a.right-a.left-2*gap));
  menuRowH=px(43);
  visibleChoices=min(menuRows,max(1,min(11,(available-2*menuPad)/menuRowH)));
 }else{
  visibleChoices=menuRows;
  menuRowH=min(px(41),(a.bottom-a.top-2*menuPad-2*gap)/menuRows);
  if(available>=menuRows*px(30)+2*menuPad)menuRowH=min(menuRowH,(available-2*menuPad)/menuRows);
 }
 firstChoice=choiceOffset(0,audio?outputRow:0,visibleChoices,menuRows);
 menuHeight=menuRowH*visibleChoices+2*menuPad;
 int x=max(a.left,min(audio?r.right-menuWidth:r.left,a.right-menuWidth)),y=r.bottom+gap;
 if(y+menuHeight>a.bottom&&r.top-a.top>a.bottom-r.bottom)y=r.top-gap-menuHeight;
 y=max(a.top,min(y,a.bottom-menuHeight));
 menuID=id;cursorRow=-1;ZeroMemory(intensity,sizeof intensity);
 choices=CreateWindowEx(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"ORChoices",L"",WS_POPUP,x,y,menuWidth,menuHeight,win,NULL,GetModuleHandle(NULL),NULL);
 if(!choices){menuID=0;return;}
 HRGN shape=CreateRoundRectRgn(0,0,menuWidth+1,menuHeight+1,px(28),px(28));
 if(shape&&!SetWindowRgn(choices,shape,FALSE))DeleteObject(shape);
 ShowWindow(choices,SW_SHOWNOACTIVATE);InvalidateRect(anchor,NULL,FALSE);
}
static int choiceMessage(MSG *msg){
 UINT m=msg->message;int key=(int)msg->wParam;
 if(!choices){
  if(m==WM_KEYDOWN&&(key==VK_DOWN||key==VK_UP||key==VK_RETURN||key==VK_F4)){
   HWND t=GetFocus();if(t==out||t==loop||t==tracks||t==speaker){selectItem(GetDlgCtrlID(t));return 1;}
  }
  return 0;
 }
 if(m==WM_KEYDOWN||m==WM_MOUSEWHEEL){
  int now=cursorRow<0?max(0,currentChoice()):cursorRow;
  if(m==WM_MOUSEWHEEL&&menuID==OUTPUT_MENU){
   int delta=(short)HIWORD(msg->wParam)>0?-1:1;
   firstChoice=max(0,min(menuRows-visibleChoices,firstChoice+delta));
   POINT p=msg->pt;ScreenToClient(choices,&p);pointChoice(hitChoice(p.x,p.y));
   InvalidateRect(choices,NULL,FALSE);return 1;
  }
  if(m==WM_MOUSEWHEEL)key=(short)HIWORD(msg->wParam)>0?VK_UP:VK_DOWN;
  switch(key){
  case VK_PRIOR:pointChoice(max(0,now-visibleChoices));break;
  case VK_NEXT:pointChoice(min(menuRows-1,now+visibleChoices));break;
  case VK_DOWN:pointChoice((now+1)%menuRows);break;
  case VK_UP:pointChoice((now+menuRows-1)%menuRows);break;
  case VK_HOME:pointChoice(0);break;
  case VK_END:pointChoice(menuRows-1);break;
  case VK_SPACE:case VK_RETURN:closeChoices(now);break;
  case VK_TAB:closeChoices(-1);return 0;
  case VK_F4:case VK_ESCAPE:closeChoices(-1);break;
  }
  return 1;
 }
 if(m==WM_SYSKEYDOWN||(msg->hwnd!=choices&&(m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN||m==WM_NCLBUTTONDOWN))){
  int same=msg->hwnd==GetDlgItem(win,menuID);closeChoices(-1);return same;
 }
 return 0;
}
static void updateExitDialog(void){
 if(!exitDialog)return;
 if(exitRequested&&!busy)EndDialog(exitDialog,IDOK);
 else InvalidateRect(exitDialog,NULL,FALSE);
}
static INT_PTR CALLBACK panelDialog(HWND h,UINT m,WPARAM w,LPARAM l){
 int mode=m==WM_INITDIALOG?(int)l:(int)GetWindowLongPtr(h,DWLP_USER);
 int waiting=mode==PANEL_EXIT;
 switch(m){
 case WM_INITDIALOG:{
  SetWindowLongPtr(h,DWLP_USER,mode);
  SetWindowText(h,mode==PANEL_ABOUT?T("О программе","About"):L"Revolution Audio Converter");
  if(waiting){exitDialog=h;exitRequested=0;}
  RECT bounds={0,0,px(396),px(274)},parent;
  AdjustWindowRectEx(&bounds,(DWORD)GetWindowLongPtr(h,GWL_STYLE),FALSE,(DWORD)GetWindowLongPtr(h,GWL_EXSTYLE));
  GetWindowRect(win,&parent);
  int width=bounds.right-bounds.left,height=bounds.bottom-bounds.top;
  SetWindowPos(h,NULL,(parent.left+parent.right-width)/2,(parent.top+parent.bottom-height)/2,width,height,SWP_NOZORDER);
  HMODULE dwm=LoadLibrary(L"dwmapi.dll");
  if(dwm){
   typedef HRESULT(WINAPI *Attr)(HWND,DWORD,LPCVOID,DWORD);
   Attr attr=(Attr)GetProcAddress(dwm,"DwmSetWindowAttribute");BOOL dark=!light;
   if(attr){attr(h,20,&dark,sizeof dark);attr(h,35,&bg,sizeof bg);}FreeLibrary(dwm);
  }
  HWND ok=CreateWindow(L"BUTTON",waiting?T("Остаться","Stay"):mode==PANEL_LOOP?T("Понятно","OK"):T("Закрыть","Close"),WS_VISIBLE|WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,
   px(waiting?48:126),px(216),px(144),px(38),h,(HMENU)(INT_PTR)(waiting?IDCANCEL:IDOK),GetModuleHandle(NULL),NULL);
  closeButton=ok;
  if(ok)SetWindowSubclass(ok,hoverProc,1,0);
  if(waiting){
   exitButton=CreateWindow(L"BUTTON",T("Выйти","Exit"),WS_VISIBLE|WS_CHILD|WS_TABSTOP|BS_OWNERDRAW,
    px(204),px(216),px(144),px(38),h,(HMENU)(INT_PTR)IDYES,GetModuleHandle(NULL),NULL);
   if(!exitButton||!ok){EndDialog(h,IDCANCEL);return TRUE;}
   SetWindowSubclass(exitButton,hoverProc,1,0);
   SendMessage(h,DM_SETDEFID,IDCANCEL,0);
  }
  SetFocus(ok);return FALSE;}
 case WM_DESTROY:
  if(hot==ABOUT_CLOSE||hot==EXIT_BUTTON)hot=0;
  for(int id=ABOUT_CLOSE;id<=EXIT_BUTTON;id++)fade[id]=fadeFrom[id]=fadeTo[id]=0;
  closeButton=exitButton=exitDialog=NULL;exitRequested=0;return FALSE;
 case WM_ERASEBKGND:return TRUE;
 case WM_PAINT:{
  PAINTSTRUCT ps;HDC targetDC=BeginPaint(h,&ps);RECT area;GetClientRect(h,&area);
  HDC buffer=CreateCompatibleDC(targetDC);
  HBITMAP bitmap=CreateCompatibleBitmap(targetDC,area.right,area.bottom);
  HDC d=buffer&&bitmap?buffer:targetDC;
  HGDIOBJ old=d==buffer?SelectObject(buffer,bitmap):NULL;
  int size=px(60),width=area.right;
  rect(d,0,0,width,area.bottom,0,bg,bg);
  emblem(d,(width-size)/2,px(20),size);
  if(mode==PANEL_ABOUT){
  label(d,brand,ink,0,px(91),width,px(29),L"Revolution Audio Converter",DT_CENTER);
  label(d,bold,accent,0,px(123),width,px(24),T("Версия 2.8.8","Version 2.8.8"),DT_CENTER);
  rect(d,px(50),px(158),width-px(100),1,0,edge,edge);
  label(d,bold,ink,0,px(171),width,px(28),T("Автор  •  CuriSRustY","Author  •  CuriSRustY"),DT_CENTER);
  }else{
   const WCHAR *heading=waiting?T("Выйти из программы?","Exit the application?"):T("Начало цикла","Loop start");
   const WCHAR *detail=!waiting?T("Введите целое число сэмплов","Enter a whole number of samples"):
     exitRequested?T("Останавливаем текущую операцию…","Stopping the current operation…"):
     busy==2?T("При выходе импорт остановится.","Exiting will stop the import."):
     busy==3?T("При выходе прослушивание остановится.","Exiting will stop the preview."):
     checkingInfo()?T("При выходе проверка остановится.","Exiting will stop the inspection."):
     busy?T("При выходе обработка остановится.","Exiting will stop conversion."):
     count?T("Очередь файлов будет очищена.","The queue will be cleared."):
     T("Закрыть Revolution Audio Converter?","Close Revolution Audio Converter?");
   label(d,brand,ink,0,px(91),width,px(29),heading,DT_CENTER);
   label(d,normal,muted,0,px(132),width,px(24),detail,DT_CENTER);
   label(d,bold,accent,0,px(160),width,px(24),waiting?
     T("Сохранённые файлы останутся на диске.","Saved files will stay on disk."):
     T("от 0 до 2 147 483 647.","from 0 to 2,147,483,647."),DT_CENTER);
  }
  if(exitButton){
   RECT r;GetWindowRect(exitButton,&r);MapWindowPoints(NULL,h,(POINT*)&r,2);
   buttonSurface(d,EXIT_BUTTON,r.left,r.top,r.right-r.left,r.bottom-r.top,exitRequested,0,GetFocus()==exitButton);
  }
  if(closeButton){
   RECT r;GetWindowRect(closeButton,&r);MapWindowPoints(NULL,h,(POINT*)&r,2);
   buttonSurface(d,ABOUT_CLOSE,r.left,r.top,r.right-r.left,r.bottom-r.top,0,0,GetFocus()==closeButton);
  }
  if(d==buffer){
   BitBlt(targetDC,0,0,width,area.bottom,d,0,0,SRCCOPY);
   SelectObject(buffer,old);
  }
  if(bitmap)DeleteObject(bitmap);
  if(buffer)DeleteDC(buffer);
  EndPaint(h,&ps);return TRUE;}
 case WM_DRAWITEM:{
  DRAWITEMSTRUCT item=*(DRAWITEMSTRUCT*)l;
  item.CtlID=item.hwndItem==exitButton?EXIT_BUTTON:ABOUT_CLOSE;
  drawButton(&item);return TRUE;}
 case WM_CLOSE:EndDialog(h,IDCANCEL);return TRUE;
 case WM_COMMAND:
  if(waiting&&LOWORD(w)==IDYES&&HIWORD(w)==BN_CLICKED&&!exitRequested){
   if(!busy){EndDialog(h,IDOK);return TRUE;}
   exitRequested=1;pendingRow=-1;
   if(checkingInfo())run(1);else InterlockedExchange(&stop,1);
   SetFocus(closeButton);EnableWindow(exitButton,FALSE);
   updateExitDialog();return TRUE;
  }
  if(LOWORD(w)==IDOK||LOWORD(w)==IDCANCEL){EndDialog(h,waiting?IDCANCEL:LOWORD(w));return TRUE;}
  break;
 }
 return FALSE;
}

#include "support.h"
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_CREATE:{
 win=h;prefs(0);palette();
 normal=face(15,400,L"Segoe UI");bold=face(15,700,L"Segoe UI");small=face(13,400,L"Segoe UI");
 brand=face(18,700,L"Segoe UI");title=face(33,700,L"Segoe UI");symbol=face(15,400,L"Segoe MDL2 Assets");
 out=btn(9);loop=btn(10);
 point=item(L"edit",L"0",0,0,1,1,WS_TABSTOP|ES_NUMBER|ES_AUTOHSCROLL,13,normal);SendMessage(point,EM_SETLIMITTEXT,10,0);
 tracks=btn(11);speaker=btn(22);lang=btn(7);theme=btn(8);aboutBtn=btn(23);add=btn(1);addFolder=btn(17);info=btn(4);clear=btn(2);
 status=item(L"static",L"",0,0,1,1,SS_RIGHT,14,small);
 box=item(L"listbox",L"",0,0,1,1,LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOINTEGRALHEIGHT|WS_TABSTOP,15,normal);
 rail=CreateWindow(L"RACScroll",L"",WS_CHILD,0,0,1,1,h,NULL,GetModuleHandle(NULL),NULL);
 SetWindowSubclass(box,listEvents,1,0);
 playBtn=btn(20);halt=btn(21);
 timeline=CreateWindow(L"RACTime",L"",WS_CHILD,0,0,1,1,h,NULL,GetModuleHandle(NULL),NULL);
 if(!timeline)return -1;
 browse=btn(3);openBtn=btn(6);reset=btn(12);
 folderTip=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,NULL,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,h,NULL,GetModuleHandle(NULL),NULL);
 updateFolderTip(1);
 coffeeBtn=btn(COFFEE);
 TOOLINFOW tip={0};tip.cbSize=TTTOOLINFOW_V2_SIZE;tip.hwnd=win;
 tip.uFlags=TTF_IDISHWND|TTF_SUBCLASS;tip.uId=(UINT_PTR)coffeeBtn;tip.lpszText=T("Купить мне кофе","Buy me a coffee");
 SendMessage(folderTip,TTM_ADDTOOLW,0,(LPARAM)&tip);
 followBtn=btn(LOG_FOLLOW);expandBtn=btn(LOG_EXPAND);logTips(1);
 logRail=CreateWindow(L"RACScroll",L"",WS_CHILD|WS_VISIBLE,0,0,1,1,h,NULL,GetModuleHandle(NULL),NULL);
 HDC measure=GetDC(h);HGDIOBJ prior=SelectObject(measure,normal);TEXTMETRIC tm;
 GetTextMetrics(measure,&tm);logRow=max(1,tm.tmHeight);SelectObject(measure,prior);ReleaseDC(h,measure);
 logbox=item(L"edit",L"",0,0,1,1,ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_TABSTOP,16,normal);
 SetWindowSubclass(logbox,logEvents,1,0);
 SendMessage(logbox,EM_SETLIMITTEXT,8000000,0);ShowWindow(logbox,SW_HIDE);addTail=btn(18);cutTail=btn(19);start=btn(5);
 refresh();layout();return 0;}
 case WM_GETMINMAXINFO:{RECT r={0,0,px(800),px(574)};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
 ((MINMAXINFO*)l)->ptMinTrackSize=(POINT){r.right-r.left,r.bottom-r.top};return 0;}
 case WM_TIMER:if(w==DROP_CLOCK){dragFrame();return 0;}if(w==PLAYER_CLOCK){tickAudio();return 0;}if(w==FADE_TIMER){animate();return 0;}break;
 case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE)closeChoices(-1);break;
 case WM_MOVE:case WM_CANCELMODE:closeChoices(-1);break;
 case WM_SIZE:closeChoices(-1);if(w!=SIZE_MINIMIZED)layout();return 0;
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps;HDC d=BeginPaint(h,&ps);
 if(W&&H&&!IsRectEmpty(&ps.rcPaint)){HDC mem=CreateCompatibleDC(d);HBITMAP bmp=CreateCompatibleBitmap(d,ps.rcPaint.right-ps.rcPaint.left,ps.rcPaint.bottom-ps.rcPaint.top);HGDIOBJ old=SelectObject(mem,bmp);
 RECT rc=ps.rcPaint;
 SetViewportOrgEx(mem,-rc.left,-rc.top,NULL);IntersectClipRect(mem,rc.left,rc.top,rc.right,rc.bottom);
 paint(mem);BitBlt(d,rc.left,rc.top,rc.right-rc.left,rc.bottom-rc.top,mem,rc.left,rc.top,SRCCOPY);SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);}
 EndPaint(h,&ps);return 0;}
 case WM_MEASUREITEM:if(w==15){((MEASUREITEMSTRUCT*)l)->itemHeight=px(58);return TRUE;}break;
 case WM_DRAWITEM:if(w==15)drawRow((DRAWITEMSTRUCT*)l);else drawButton((DRAWITEMSTRUCT*)l);return TRUE;
 case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:{
 HDC d=(HDC)w;HWND t=(HWND)l;SetTextColor(d,t==status?accent:t==logbox?muted:ink);
 Color c=t==status?bg:t==point?field:panel;SetBkColor(d,c);
 if(t==status){SetDCBrushColor(d,bg);return (LRESULT)GetStockObject(DC_BRUSH);}
 return (LRESULT)(t==point?editor:paper);}
 case WM_DROPFILES:beginImport((HDROP)w);return 0;
 case APPEND_LOG:appendLog((const WCHAR*)l);return 0;
 case IMPORT_ITEM:{
  int oldCount=count;
  if(!enqueue((WCHAR*)l))return 1;
  if(oldCount==count)return 0;
  if(!expanded&&count==previousCount+1){ShowWindow(box,SW_SHOWNA);InvalidateRect(win,NULL,FALSE);}
  if(count%32&&count>previousCount+1)return 0;
  syncRail();
  WCHAR message[100];fmt(message,T("Поиск   •   %d","Importing   •   %d"),count);
  SetWindowText(status,message);return 0;}
 case WM_APP+3:{
  WCHAR message[160];fmt(message,T("Добавлено файлов: %d","Files added: %d"),count-previousCount);logline(message);
  if(w){fmt(message,T("Пропущено путей (длина, доступ или ссылки): %u","Skipped paths (length, access or links): %u"),(unsigned)w);logline(message);}
  if(l)logline(T("Импорт прерван. Недостаточно ресурсов.","Import interrupted. Insufficient resources."));
  else if(stop)logline(T("Импорт остановлен.","Import stopped."));
  busy=0;refresh();updateExitDialog();return 0;}
 case PLAYER_READY:readyAudio((int)w,(int)l);updateExitDialog();return 0;
 case WM_COMMAND:
 if((HWND)l==box){
  if(HIWORD(w)==LBN_SELCHANGE){
   if((busy==3&&requestedRow!=selection())||(hasAudio()&&activeRow!=selection()))endPreview();
   playerUI();
  }
  if(HIWORD(w)==LBN_DBLCLK)previewRow(selection());
  return 0;
 }
 if(!l||!IsWindowEnabled((HWND)l))return 0;
 if(HIWORD(w)!=BN_CLICKED)return 0;
 switch(LOWORD(w)){
 case LOG_FOLLOW:follow=!follow;logTips(0);if(follow)logPosition(INT_MAX,0);break;
 case LOG_EXPAND:expandLog();break;
 case 1:choose(0);break;
 case 17:choose(1);break;
 case 7:english=!english;prefs(1);refresh();layout();break;
 case 8:light=!light;prefs(1);palette();captions();RedrawWindow(h,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);break;
 case 9:case 10:case 11:selectItem(LOWORD(w));break;
 case 12:
  if(!busy){
   beside=!beside;
   wcscpy(dir,beside?L"":selectedDir);
   refresh();InvalidateRect(reset,NULL,FALSE);
  }
  break;
 case 20:previewRow(selection());break;
 case COFFEE:
  if(DialogBoxParamW(GetModuleHandle(NULL),MAKEINTRESOURCEW(103),h,supportProc,0)==IDRETRY)
   DialogBoxParamW(GetModuleHandle(NULL),MAKEINTRESOURCEW(103),h,supportProc,1);
  break;
 case 23:DialogBoxParamW(GetModuleHandle(NULL),MAKEINTRESOURCEW(103),h,panelDialog,0);break;
 case 22:selectItem(OUTPUT_MENU);break;
 case 21:endPreview();break;
 case 2:closePlayer();count=0;SendMessage(box,LB_SETHORIZONTALEXTENT,0,0);SendMessage(box,LB_RESETCONTENT,0,0);refresh();break;
 case 3:if(!beside&&!busy)choose(2);break;
 case 4:run(1);break;
 case 18:case 19:{
  int mode=LOWORD(w)-17;tailMode=tailMode==mode?0:mode;
  InvalidateRect(addTail,NULL,FALSE);InvalidateRect(cutTail,NULL,FALSE);break;}
 case 5:run(0);break;
 case 6:{WCHAR path[N];if(*dir)wcscpy(path,dir);else if(beside&&count){int row=selection();wcscpy(path,paths[row>=0&&row<count?row:0]);WCHAR *slash=wcsrchr(path,L'\\');if(!slash)break;slash[1]=0;}else break;
 ShellExecute(h,L"open",path,NULL,NULL,SW_SHOWNORMAL);break;}
 }return 0;
 case WM_APP+1:busy=inspect=0;refresh();updateExitDialog();return 0;
 case WM_CLOSE:{
  if(!IsWindowEnabled(h)||exitDialog)return 0;
  INT_PTR result=DialogBoxParamW(GetModuleHandle(NULL),MAKEINTRESOURCEW(103),h,panelDialog,PANEL_EXIT);
  if(result==IDOK&&!busy)DestroyWindow(h);
  return 0;}
 case WM_DESTROY:freeSurfaces();KillTimer(h,DROP_CLOCK);if(dropRegistered)RevokeDragDrop(h);closePlayer();KillTimer(win,FADE_TIMER);free(paths);free(sorted);PostQuitMessage(0);return 0;
 }return DefWindowProc(h,m,w,l);
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE prev,LPSTR arg,int show){
 SetProcessDPIAware();OleInitialize(NULL);InitCommonControls();
 if(!strcmp(arg,"--sources"))return exportSources();
 if(!initBundle()){
  MessageBox(NULL,T("Не удалось распаковать конвертер. Проверьте папку TEMP.","Cannot unpack converter. Check the TEMP folder."),L"Revolution Audio Converter",MB_ICONERROR);return 1;
 }
 RECT desk;SystemParametersInfo(SPI_GETWORKAREA,0,&desk,0);
 int width=desk.right-desk.left,height=desk.bottom-desk.top;
 HDC screen=GetDC(NULL);scale=GetDeviceCaps(screen,LOGPIXELSX)/96.;ReleaseDC(NULL,screen);
 scale=min(scale,min((width-24)/800.,(height-68)/574.));scale=max(.65,scale);
 WNDCLASS wc={.lpfnWndProc=proc,.hInstance=inst,.hCursor=LoadCursor(NULL,IDC_ARROW),.hIcon=LoadIcon(inst,MAKEINTRESOURCE(1)),.lpszClassName=L"ORgui"};
 WNDCLASS drop={.lpfnWndProc=choiceProc,.hInstance=inst,.style=CS_DROPSHADOW,.hCursor=LoadCursor(NULL,IDC_HAND),.lpszClassName=L"ORChoices"};
 WNDCLASS scrollbar={.lpfnWndProc=railProc,.hInstance=inst,.hCursor=LoadCursor(NULL,IDC_HAND),.lpszClassName=L"RACScroll"};
 WNDCLASS timeclass={.lpfnWndProc=timeProc,.hInstance=inst,.lpszClassName=L"RACTime"};
 if(!RegisterClass(&timeclass)||!RegisterClass(&scrollbar)||!RegisterClass(&drop))return 1;
 RegisterClass(&wc);DWORD style=WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN;
 RECT r={0,0,min(px(1080),width-24),min(px(730),height-68)};AdjustWindowRect(&r,style,FALSE);
 int w=r.right-r.left,h=r.bottom-r.top;
 HWND app=CreateWindow(wc.lpszClassName,L"Revolution Audio Converter",style,desk.left+(width-w)/2,desk.top+(height-h)/2,w,h,NULL,NULL,inst,NULL);
 if(!app)return 1;
 dropRegistered=SUCCEEDED(RegisterDragDrop(app,&fileDrop));
 if(!dropRegistered)DragAcceptFiles(app,TRUE);
 ShowWindow(app,show);MSG msg;
 while(GetMessage(&msg,NULL,0,0)>0){if(expanded&&!choices&&msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE){expandLog();continue;}if(!choices&&msg.message==WM_KEYDOWN&&msg.wParam==VK_SPACE&&GetFocus()==box){
 if(!(msg.lParam&(1L<<30)))previewRow(selection());
 continue;}
 if(!choiceMessage(&msg)&&!IsDialogMessage(app,&msg)){TranslateMessage(&msg);DispatchMessage(&msg);}}
 OleUninitialize();return 0;
}
