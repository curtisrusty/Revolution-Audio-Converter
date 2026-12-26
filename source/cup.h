static void cup(HDC d,int x,int y,Color tint){
 int old=SaveDC(d);
 HPEN pen=CreatePen(PS_SOLID,max(1,px(2)),tint);
 SelectObject(d,pen);SelectObject(d,GetStockObject(HOLLOW_BRUSH));
 RoundRect(d,x+px(3),y-px(3),x+px(10),y+px(4),px(5),px(5));
 SelectObject(d,GetStockObject(DC_BRUSH));SetDCBrushColor(d,tint);
 RoundRect(d,x-px(8),y-px(3),x+px(6),y+px(7),px(6),px(6));
 MoveToEx(d,x-px(9),y+px(9),NULL);LineTo(d,x+px(8),y+px(9));
 for(int j=-1;j<2;j++){
  int a=x+px(j*4)-px(1);
  POINT steam[]={{a,y-px(6)},{a+px(1),y-px(8)},{a,y-px(10)}};
  Polyline(d,steam,3);
 }
 RestoreDC(d,old);DeleteObject(pen);
}
