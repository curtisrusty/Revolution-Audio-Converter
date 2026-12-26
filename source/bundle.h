static WCHAR runtimeDir[N];
static const WCHAR *const decoderNames[]={L"vgmstream-cli.exe",L"avcodec-vgmstream-63.dll",L"avformat-vgmstream-63.dll",L"avutil-vgmstream-61.dll",L"libcelt-0061.dll",L"libcelt-0110.dll",L"libmpg123-0.dll",L"libspeex-1.dll",L"libvorbis.dll",L"swresample-vgmstream-7.dll"};
static WCHAR decoderFiles[LEN(decoderNames)][N];
static int saveResource(int id,const WCHAR *path,DWORD mode){
 HRSRC info=FindResourceW(NULL,MAKEINTRESOURCEW(id),RT_RCDATA);
 if(!info)return 0;
 DWORD size=SizeofResource(NULL,info),written=0;
 const void *bytes=LockResource(LoadResource(NULL,info));
 if(!bytes||!size)return 0;
 HANDLE f=CreateFileW(path,GENERIC_WRITE,0,NULL,mode,FILE_ATTRIBUTE_NORMAL,NULL);
 if(f==INVALID_HANDLE_VALUE)return 0;
 int ok=WriteFile(f,bytes,size,&written,NULL)&&written==size;
 CloseHandle(f);
 if(!ok&&mode==CREATE_NEW)DeleteFileW(path);
 return ok;
}
static void cleanupBundle(void){
 for(int i=0;i<LEN(decoderNames);i++)if(*decoderFiles[i])DeleteFileW(decoderFiles[i]);
 if(*exe)DeleteFileW(exe);
 if(*runtimeDir)RemoveDirectoryW(runtimeDir);
}
static int initBundle(void){
 WCHAR tmp[N],id[41];GUID guid;
 DWORD len=GetTempPathW(N,tmp);
 if(!len||len>N-80||FAILED(CoCreateGuid(&guid))||!StringFromGUID2(&guid,id,41))return 0;
 fmt(runtimeDir,L"%lsRAC-%ls",tmp,id);
 if(!CreateDirectoryW(runtimeDir,NULL))return 0;
 atexit(cleanupBundle);
 fmt(exe,L"%ls\\brstm_converter.exe",runtimeDir);
 if(!saveResource(201,exe,CREATE_NEW)){*exe=0;return 0;}
 return 1;
}
// The conversion and preview share a single worker. Extract only on first use.
static int ensureDecoder(WCHAR *alt){
 for(int i=0;i<LEN(decoderNames);i++){
  if(*decoderFiles[i])continue;
  WCHAR dst[N];
  fmt(dst,L"%ls\\%ls",runtimeDir,decoderNames[i]);
  if(!saveResource(210+i,dst,CREATE_NEW))return 0;
  wcscpy(decoderFiles[i],dst);
 }
 wcscpy(alt,decoderFiles[0]);
 return 1;
}
static int exportSources(void){
 WCHAR dest[N]=L"Revolution-2.8.8-source.zip";
 OPENFILENAMEW dialog={.lStructSize=sizeof(dialog),.lpstrFile=dest,.nMaxFile=N,
  .lpstrFilter=L"ZIP\0*.zip\0",.lpstrDefExt=L"zip",.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST};
 if(!GetSaveFileNameW(&dialog))return 0;
 if(saveResource(203,dest,CREATE_ALWAYS))return 0;
 MessageBoxW(NULL,L"Could not write source archive.",L"Revolution Audio Converter",MB_ICONERROR);
 return 1;
}
