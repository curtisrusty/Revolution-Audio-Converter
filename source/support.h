typedef struct {WCHAR recipient[65],card[20],url[513];} SupportProfile;
static SupportProfile profile;
static int editing,configured;
#define PAYPAL_DEFAULT L"https://www.paypal.com/paypalme/CurtiSRustYx"
static WCHAR feedback[150];
static int paymentHost(const WCHAR *url,WCHAR *host){
 if(_wcsnicmp(url,L"https://",8))return 0;
 const WCHAR *start=url+8,*end=start;
 while(*end&&*end!=L'/'&&*end!=L'?'&&*end!=L'#'){
  WCHAR c=*end++;
  if(!((c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z')||(c>=L'0'&&c<=L'9')||c==L'.'||c==L'-'))return 0;
 }
 if(end-start<4||end-start>60||*start==L'.'||end[-1]==L'.')return 0;
 for(const WCHAR *p=end;*p;p++)if(*p<=32||*p>=127||*p==L'\\'||*p==L'"'||*p==L'<'||*p==L'>')return 0;
 wmemcpy(host,start,end-start);host[end-start]=0;
 return wcschr(host,L'.')!=NULL&&!wcsstr(host,L"..");
}
static int validProfile(const SupportProfile *p){
 WCHAR host[64];
 if(p->recipient[64]||p->card[19]||p->url[512])return 0;
 size_t n=wcslen(p->card);
 if(n&&(n<12||n>19||wcsspn(p->card,L"0123456789")!=n))return 0;
 return (*p->card||*p->url)&&(!*p->url||paymentHost(p->url,host));
}
static int loadSupport(void){
 HRSRC r=FindResourceW(NULL,MAKEINTRESOURCEW(250),RT_RCDATA);
 if(!r||SizeofResource(NULL,r)!=sizeof profile)return 0;
 const void *bytes=LockResource(LoadResource(NULL,r));if(!bytes)return 0;
 memcpy(&profile,bytes,sizeof profile);return validProfile(&profile);
}
static int copyText(HWND h,const WCHAR *s){
 if(!*s)return 0;
 SIZE_T n=(wcslen(s)+1)*sizeof(WCHAR);HGLOBAL data=GlobalAlloc(GMEM_MOVEABLE,n);
 if(!data)return 0;
 void *p=GlobalLock(data);if(!p){GlobalFree(data);return 0;}
 memcpy(p,s,n);GlobalUnlock(data);
 int ok=0;
 if(OpenClipboard(h)){
  if(EmptyClipboard())ok=SetClipboardData(CF_UNICODETEXT,data)!=NULL;
  CloseClipboard();
 }
 if(!ok)GlobalFree(data);
 return ok;
}
static void supportStatus(HWND h,const WCHAR *s){
 lstrcpynW(feedback,s,LEN(feedback));InvalidateRect(h,NULL,FALSE);
}
static void exportProfile(HWND h){
 SupportProfile data={0};WCHAR digits[32];
 GetDlgItemText(h,51,data.recipient,LEN(data.recipient));
 GetDlgItemText(h,52,digits,LEN(digits));
 GetDlgItemText(h,53,data.url,LEN(data.url));
 int j=0;
 for(int i=0;digits[i];i++){
  if(digits[i]==L' '||digits[i]==L'-')continue;
  if(j>=19){supportStatus(h,T("Проверьте номер карты.","Check the card number."));return;}
  data.card[j++]=digits[i];
 }
 if(!validProfile(&data)){
  supportStatus(h,T("Проверьте номер карты или HTTPS-ссылку.","Check the card number or HTTPS link."));return;
 }
 WCHAR path[N]=L"Revolution-Audio-Converter-2.8.8-Support-x64.exe",src[N];
 OPENFILENAMEW dlg={.lStructSize=sizeof(dlg),.hwndOwner=h,.lpstrFile=path,.nMaxFile=N,.lpstrDefExt=L"exe",
 .lpstrFilter=L"EXE\0*.exe\0",.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR};
 if(!GetSaveFileNameW(&dlg))return;
 DWORD len=GetModuleFileNameW(NULL,src,N);
 if(!len||len>=N||wcslen(path)<5||_wcsicmp(path+wcslen(path)-4,L".exe")||!CopyFileW(src,path,TRUE)){
  supportStatus(h,T("Выберите новое имя EXE в доступной папке.","Choose a new EXE name in a writable folder."));return;
 }
 SetFileAttributesW(path,FILE_ATTRIBUTE_NORMAL);
 HANDLE update=BeginUpdateResourceW(path,FALSE);
 int ok=0;
 if(update){
  BOOL added=UpdateResourceW(update,RT_RCDATA,MAKEINTRESOURCEW(250),0,&data,sizeof data);
  ok=EndUpdateResourceW(update,!added)&&added;
 }
 if(!ok){DeleteFileW(path);supportStatus(h,T("Не удалось сохранить копию.","Could not save the copy."));return;}
 profile=data;configured=1;EndDialog(h,IDOK);
}
static HWND supportControl(HWND h,int id,WCHAR *text,int x,int y,int w,int edit){
 HWND ctrl=CreateWindow(edit?L"EDIT":L"BUTTON",text,WS_VISIBLE|WS_CHILD|WS_TABSTOP|(edit?ES_AUTOHSCROLL:BS_OWNERDRAW),
  px(x),px(y),px(w),px(edit?24:40),h,(HMENU)(INT_PTR)id,GetModuleHandle(NULL),NULL);
 SendMessage(ctrl,WM_SETFONT,(WPARAM)normal,TRUE);
 if(edit)SendMessage(ctrl,EM_SETLIMITTEXT,id==51?64:id==52?31:512,0);
 else SetWindowSubclass(ctrl,hoverProc,1,0);
 return ctrl;
}
static INT_PTR CALLBACK supportProc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_INITDIALOG:{
  supportWindow=h;feedback[0]=0;
  if(!configured)configured=loadSupport();
  editing=(l!=0&&!configured);
  if(!configured){
   ZeroMemory(&profile,sizeof profile);
   wcscpy(profile.recipient,L"PayPal");
   wcscpy(profile.url,PAYPAL_DEFAULT);
  }
  SetWindowText(h,T("Купить мне кофе","Buy me a coffee"));
  RECT r={0,0,px(464),px(editing?452:configured?338:402)},parent;
  AdjustWindowRectEx(&r,GetWindowLong(h,GWL_STYLE),FALSE,GetWindowLong(h,GWL_EXSTYLE));
  GetWindowRect(win,&parent);
  int width=r.right-r.left,height=r.bottom-r.top;
  SetWindowPos(h,NULL,(parent.left+parent.right-width)/2,(parent.top+parent.bottom-height)/2,width,height,SWP_NOZORDER);
  HMODULE dwm=LoadLibraryW(L"dwmapi.dll");
  if(dwm){
   typedef HRESULT(WINAPI *Attr)(HWND,DWORD,LPCVOID,DWORD);
   Attr attr=(Attr)GetProcAddress(dwm,"DwmSetWindowAttribute");BOOL dark=!light;
   if(attr){attr(h,20,&dark,sizeof dark);attr(h,35,&bg,sizeof bg);}FreeLibrary(dwm);
  }
  if(editing){
   supportControl(h,51,L"Kaspi Bank",42,118,380,1);
   supportControl(h,52,L"",42,186,380,1);
   supportControl(h,53,PAYPAL_DEFAULT,42,254,380,1);
   supportControl(h,SAVE_PROFILE,T("Сохранить новый EXE","Save new EXE"),100,389,264,0);
   SetFocus(GetDlgItem(h,52));
  }else{
   supportControl(h,COPY_DETAILS,*profile.card?T("Копировать номер","Copy number"):T("Копировать ссылку","Copy link"),*profile.url?30:104,268,*profile.url?196:256,0);
   if(*profile.url)supportControl(h,PAY_LINK,!_wcsnicmp(profile.url,L"https://www.paypal.com/",23)?T("Оплатить • PayPal","Pay via PayPal"):T("Оплатить","Pay"),238,268,196,0);
   if(!configured)supportControl(h,SAVE_PROFILE,T("Добавить карту Kaspi","Add Kaspi card"),106,338,252,0);
   SetFocus(GetDlgItem(h,COPY_DETAILS));
  }
  return FALSE;}
 case WM_CTLCOLOREDIT:SetTextColor((HDC)w,ink);SetBkColor((HDC)w,field);return (INT_PTR)editor;
 case WM_ERASEBKGND:return TRUE;
 case WM_PAINT:{
  PAINTSTRUCT ps;HDC dst=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);
  int width=r.right,height=r.bottom;
  HDC d=CreateCompatibleDC(dst);HBITMAP image=CreateCompatibleBitmap(dst,width,height);
  if(!d||!image){if(d)DeleteDC(d);if(image)DeleteObject(image);EndPaint(h,&ps);return TRUE;}
  HGDIOBJ old=SelectObject(d,image);
  rect(d,0,0,width,height,0,bg,bg);
  const WCHAR *caption=T("Купить мне кофе","Buy me a coffee");
  SIZE titleSize;SelectObject(d,brand);GetTextExtentPoint32W(d,caption,lstrlenW(caption),&titleSize);
  int titleX=(width-titleSize.cx-px(34))/2;
  cup(d,titleX+px(10),px(35),light?C(168,98,3):C(255,211,94));
  label(d,brand,ink,titleX+px(34),px(19),titleSize.cx+px(3),px(32),caption,0);
  label(d,small,accent,0,px(51),width,px(22),editing?T("Настройка поддержки автора","Creator setup"):L"CuriSRustY",DT_CENTER);
  if(editing){
   WCHAR *labels[]={T("Банк и получатель (например, Kaspi Gold)","Bank and recipient"),T("Карта для переводов (необязательно)","Recipient card number (optional)"),T("Ссылка на оплату (HTTPS, необязательно)","Payment link (HTTPS, optional)")};
   for(int i=0;i<3;i++){
    label(d,bold,ink,px(30),px(82+i*68),px(404),px(22),labels[i],0);
    tile(d,px(30),px(110+i*68),px(404),px(39),px(10),field,field,edge,blue,0,0);
   }
   label(d,small,muted,0,px(295),width,px(22),T("Укажите карту или ссылку. Не вводите CVV и срок действия.","Provide a card or link. Never enter CVV or expiration date."),DT_CENTER);
   label(d,bold,accent,0,px(319),width,px(24),T("Данные будут доступны всем получателям EXE.","Details will be public in the exported EXE."),DT_CENTER);
  }else{
   tile(d,px(30),px(88),px(404),px(104),px(16),mix(field,accent,15),field,mix(edge,accent,45),blue,px(11),55);
   const WCHAR *bank=*profile.recipient?profile.recipient:L"CuriSRustY";
   HICON kaspi=(!_wcsnicmp(bank,L"kaspi",5)||!_wcsnicmp(bank,L"каспи",5))?
    (HICON)LoadImageW(GetModuleHandle(NULL),MAKEINTRESOURCEW(2),IMAGE_ICON,px(26),px(26),LR_SHARED):NULL;
   SIZE bs;SelectObject(d,bold);GetTextExtentPoint32W(d,bank,lstrlenW(bank),&bs);
   int offset=kaspi?px(34):0,tw=min(px(370)-offset,bs.cx+px(3)),bx=(width-offset-tw)/2;
   if(kaspi)DrawIconEx(d,bx,px(100),kaspi,px(26),px(26),0,NULL,DI_NORMAL);
   label(d,bold,ink,bx+offset,px(99),tw,px(28),bank,DT_CENTER|DT_END_ELLIPSIS);
   WCHAR host[64]={0},display[100]={0};paymentHost(profile.url,host);
   if(*profile.card){
    int n=0;
    for(int j=0;profile.card[j];j++){if(j&&!(j%4))display[n++]=L' ';display[n++]=profile.card[j];}
   }else wcscpy(display,!wcscmp(profile.url,PAYPAL_DEFAULT)?L"@CurtiSRustYx":host);
   label(d,brand,accent,px(42),px(134),px(380),px(36),display,DT_CENTER|DT_END_ELLIPSIS);
   label(d,normal,muted,px(12),px(202),px(440),px(24),*host?(*profile.card?host:T("Оплата откроется в браузере.","Payment opens in your browser.")):T("Скопируйте номер для перевода в приложении банка.","Copy the number to use in your banking app."),DT_CENTER|DT_END_ELLIPSIS);
  }
  label(d,small,accent,px(10),px(editing?350:231),width-px(20),px(22),feedback,DT_CENTER|DT_END_ELLIPSIS);
  for(int id=COPY_DETAILS;id<=SAVE_PROFILE;id++){
   HWND ctrl=GetDlgItem(h,id);if(!ctrl)continue;
   RECT b;GetWindowRect(ctrl,&b);MapWindowPoints(NULL,h,(POINT*)&b,2);
   buttonSurface(d,id,b.left,b.top,b.right-b.left,b.bottom-b.top,!IsWindowEnabled(ctrl),0,GetFocus()==ctrl);
  }
  BitBlt(dst,0,0,width,height,d,0,0,SRCCOPY);SelectObject(d,old);DeleteObject(image);DeleteDC(d);
  EndPaint(h,&ps);return TRUE;}
 case WM_DRAWITEM:drawButton((DRAWITEMSTRUCT*)l);return TRUE;
 case WM_COMMAND:
  if(LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
  if(HIWORD(w)!=BN_CLICKED)break;
  if(!editing&&!configured&&LOWORD(w)==SAVE_PROFILE){EndDialog(h,IDRETRY);return TRUE;}
  if(editing&&LOWORD(w)==SAVE_PROFILE){exportProfile(h);return TRUE;}
  if(!editing&&LOWORD(w)==COPY_DETAILS){
   int copied=copyText(h,*profile.card?profile.card:profile.url);
   supportStatus(h,copied?T("Скопировано","Copied"):T("Буфер обмена недоступен","Clipboard unavailable"));return TRUE;}
  if(!editing&&LOWORD(w)==PAY_LINK&&*profile.url&&l==(LPARAM)GetDlgItem(h,PAY_LINK)){
   INT_PTR result=(INT_PTR)ShellExecuteW(h,L"open",profile.url,NULL,NULL,SW_SHOWNORMAL);
   supportStatus(h,result>32?T("Завершите оплату на странице банка или сервиса.","Complete payment on the provider’s page."):T("Не удалось открыть ссылку.","Could not open the link."));return TRUE;}
  break;
 case WM_CLOSE:EndDialog(h,IDCANCEL);return TRUE;
 case WM_DESTROY:
  if(hot>=COPY_DETAILS)hot=0;
  for(int i=COPY_DETAILS;i<=SAVE_PROFILE;i++)fade[i]=fadeFrom[i]=fadeTo[i]=0;
  supportWindow=NULL;return FALSE;
 }
 return FALSE;
}
