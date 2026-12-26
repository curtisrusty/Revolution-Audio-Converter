// Load Windows Media Foundation only for MP3/FLAC, keeping the other
// decoders usable on Windows editions without the media components.
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
static int decodeMedia(const WCHAR *src,const WCHAR *wav,int flac){
 HRESULT hr=CoInitializeEx(NULL,COINIT_MULTITHREADED);
 if(FAILED(hr))return 0;
 HMODULE platform=LoadLibraryExW(L"mfplat.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
 HMODULE readers=LoadLibraryExW(L"mfreadwrite.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
 IMFSourceReader *reader=NULL;IMFMediaType *type=NULL,*actual=NULL;
 IMFSample *sample=NULL;IMFMediaBuffer *buffer=NULL;
 HRESULT (WINAPI *startup)(ULONG,DWORD)=NULL;
 HRESULT (WINAPI *shutdownMF)(void)=NULL;
 HRESULT (WINAPI *newType)(IMFMediaType**)=NULL;
 HRESULT (WINAPI *openFile)(LPCWSTR,IMFAttributes*,IMFSourceReader**)=NULL;
 int started=0,ok=0;
 FILE *out=NULL;UINT32 rate=0,ch=0,bits=0;DWORD bytes=0;
 DWORD stream=MF_SOURCE_READER_FIRST_AUDIO_STREAM;
 BYTE header[44]={0};
 #define TRYMF(call) do{hr=(call);if(FAILED(hr))goto cleanup;}while(0)
 hr=HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
 if(!platform||!readers)goto cleanup;
 startup=(void*)GetProcAddress(platform,"MFStartup");
 shutdownMF=(void*)GetProcAddress(platform,"MFShutdown");
 newType=(void*)GetProcAddress(platform,"MFCreateMediaType");
 openFile=(void*)GetProcAddress(readers,"MFCreateSourceReaderFromURL");
 if(!startup||!shutdownMF||!newType||!openFile)goto cleanup;
 TRYMF(startup(MF_VERSION,MFSTARTUP_FULL));started=1;
 TRYMF(openFile(src,NULL,&reader));
 TRYMF(IMFSourceReader_SetStreamSelection(reader,MF_SOURCE_READER_ALL_STREAMS,FALSE));
 TRYMF(IMFSourceReader_SetStreamSelection(reader,stream,TRUE));
 TRYMF(newType(&type));
 TRYMF(IMFMediaType_SetGUID(type,&MF_MT_MAJOR_TYPE,&MFMediaType_Audio));
 TRYMF(IMFMediaType_SetGUID(type,&MF_MT_SUBTYPE,&MFAudioFormat_PCM));

 TRYMF(IMFSourceReader_SetCurrentMediaType(reader,stream,NULL,type));
 TRYMF(IMFSourceReader_GetCurrentMediaType(reader,stream,&actual));
 TRYMF(IMFMediaType_GetUINT32(actual,&MF_MT_AUDIO_SAMPLES_PER_SECOND,&rate));
 TRYMF(IMFMediaType_GetUINT32(actual,&MF_MT_AUDIO_NUM_CHANNELS,&ch));
 TRYMF(IMFMediaType_GetUINT32(actual,&MF_MT_AUDIO_BITS_PER_SAMPLE,&bits));
 if(!rate||rate>768000||!ch||ch>32||(bits!=8&&bits!=16&&bits!=24&&bits!=32)){hr=E_INVALIDARG;goto cleanup;}
 out=_wfopen(wav,L"wb");
 if(!out||fwrite(header,1,44,out)!=44){hr=STG_E_WRITEFAULT;goto cleanup;}
 for(;;){
  DWORD flags=0;LONGLONG stamp=0;
  TRYMF(IMFSourceReader_ReadSample(reader,stream,0,NULL,&flags,&stamp,&sample));
  if(flags&(MF_SOURCE_READERF_ERROR|MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)){hr=E_FAIL;goto cleanup;}
  if(sample){
   BYTE *data=NULL;DWORD n=0;
   TRYMF(IMFSample_ConvertToContiguousBuffer(sample,&buffer));
   TRYMF(IMFMediaBuffer_Lock(buffer,&data,NULL,&n));
   DWORD step=bits/8,framesize=step*ch;
   DWORD samples=n/step;
   int wrote=n%framesize==0&&samples<=(0x7fffffff-44-bytes)/2;
   if(wrote&&bits==16)wrote=fwrite(data,1,n,out)==n;
   else if(wrote){
    BYTE block[8192];
    for(DWORD at=0;at<samples&&wrote;){
     DWORD batch=min(samples-at,4096);
     for(DWORD i=0;i<batch;i++){
      const BYTE *q=data+(at+i)*step;
      block[2*i]=bits==8?0:q[step-2];
      block[2*i+1]=bits==8?(*q^128):q[step-1];
     }
     wrote=fwrite(block,2,batch,out)==batch;
     at+=batch;
    }
   }
   IMFMediaBuffer_Unlock(buffer);IMFMediaBuffer_Release(buffer);buffer=NULL;
   IMFSample_Release(sample);sample=NULL;
   if(!wrote){hr=STG_E_WRITEFAULT;goto cleanup;}
   bytes+=samples*2;
  }
  if(flags&MF_SOURCE_READERF_ENDOFSTREAM)break;
 }
 if(!bytes||bytes%(ch*2)){hr=E_FAIL;goto cleanup;}
 DWORD riff=bytes+36,avg=rate*ch*2;WORD align=ch*2;
 memcpy(header,"RIFF",4);memcpy(header+4,&riff,4);memcpy(header+8,"WAVEfmt ",8);
 header[16]=16;header[20]=1;header[22]=(BYTE)ch;
 memcpy(header+24,&rate,4);memcpy(header+28,&avg,4);memcpy(header+32,&align,2);
 header[34]=16;memcpy(header+36,"data",4);memcpy(header+40,&bytes,4);
 ok=!fseek(out,0,SEEK_SET)&&fwrite(header,1,44,out)==44;
 if(fclose(out))ok=0;
 out=NULL;if(!ok)hr=STG_E_WRITEFAULT;
cleanup:
 if(out)fclose(out);
 if(buffer)IMFMediaBuffer_Release(buffer);
 if(sample)IMFSample_Release(sample);
 if(actual)IMFMediaType_Release(actual);
 if(type)IMFMediaType_Release(type);
 if(reader)IMFSourceReader_Release(reader);
 if(started)shutdownMF();
 if(readers)FreeLibrary(readers);
 if(platform)FreeLibrary(platform);
 CoUninitialize();
 WCHAR line[256];
 if(ok)fmt(line,T("%ls • %u Гц • каналов %u • %.2f сек. → PCM 16 бит","%ls • %u Hz • channels %u • %.2f sec. → PCM 16-bit"),flac?L"FLAC":L"MP3",rate,ch,bytes/(2.*ch*rate));
 else fmt(line,T("Ошибка чтения %ls (0x%08lX). Проверьте файл, компоненты мультимедиа Windows и место в TEMP.","Cannot decode %ls (0x%08lX). Check file, Windows media components and free space in TEMP."),flac?L"FLAC":L"MP3",(DWORD)hr);
 logline(line);
 #undef TRYMF
 return ok;
}
