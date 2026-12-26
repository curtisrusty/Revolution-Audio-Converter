static int firstLog(void){return (int)SendMessage(logbox,EM_GETFIRSTVISIBLELINE,0,0);}
static ScrollMetrics logMetrics(void){
 RECT r={0};SendMessage(logbox,EM_GETRECT,0,(LPARAM)&r);
 int height=max(1,r.bottom-r.top);
 return metrics((int)SendMessage(logbox,EM_GETLINECOUNT,0,0),firstLog(),height,logRow,px(20));
}
static void logPosition(int top,int manual){
 ScrollMetrics m=logMetrics();
 int next=max(0,min(top,m.limit));
 if(manual&&next<m.limit&&follow){follow=0;logTips(0);}
 SendMessage(logbox,EM_LINESCROLL,0,next-firstLog());
 InvalidateRect(logRail,NULL,FALSE);
}
static void appendLog(const WCHAR *s){
 if(!(GetWindowLongPtr(logbox,GWL_STYLE)&WS_VISIBLE))ShowWindow(logbox,SW_SHOWNA);
 int top=firstLog(),end=GetWindowTextLength(logbox);
 DWORD a,b;SendMessage(logbox,EM_GETSEL,(WPARAM)&a,(LPARAM)&b);
 SendMessage(logbox,WM_SETREDRAW,FALSE,0);
 SendMessage(logbox,EM_SETSEL,end,end);
 SendMessage(logbox,EM_REPLACESEL,0,(LPARAM)s);
 SendMessage(logbox,EM_REPLACESEL,0,(LPARAM)L"\r\n");
 if(!follow||a!=b)SendMessage(logbox,EM_SETSEL,a,b);
 logPosition(follow?INT_MAX:top,0);
 SendMessage(logbox,WM_SETREDRAW,TRUE,0);
 InvalidateRect(logbox,NULL,FALSE);
}
static void wheelLog(WPARAM w){
 static int delta;
 delta+=GET_WHEEL_DELTA_WPARAM(w);
 int steps=delta/WHEEL_DELTA;delta%=WHEEL_DELTA;
 if(!steps)return;
 UINT lines=3;SystemParametersInfo(SPI_GETWHEELSCROLLLINES,0,&lines,0);
 ScrollMetrics m=logMetrics();
 int amount=lines==WHEEL_PAGESCROLL?m.page:(int)min(lines,(UINT)m.page);
 logPosition(firstLog()-steps*amount,1);
}
static LRESULT CALLBACK logEvents(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data){
 if(msg==WM_MOUSEWHEEL){wheelLog(w);return 0;}
 int monitor=msg==WM_KEYDOWN||msg==WM_VSCROLL||msg==WM_TIMER||msg==WM_LBUTTONUP;
 int old=monitor?firstLog():0;
 LRESULT result=DefSubclassProc(h,msg,w,l);
 if(monitor&&firstLog()!=old){
  if(follow&&firstLog()<logMetrics().limit){follow=0;logTips(0);}
  InvalidateRect(logRail,NULL,FALSE);
 }
 if(msg==WM_SETTEXT)InvalidateRect(logRail,NULL,FALSE);
 return result;
}
