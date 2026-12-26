// Crossfade the resting and illuminated surfaces without rasterizing the
// large rounded rectangle for every frame of the wave.
static HBITMAP surfaces[2];
static void freeSurfaces(void){
 for(int i=0;i<2;i++){if(surfaces[i])DeleteObject(surfaces[i]);surfaces[i]=NULL;}
}
static void dropSurface(HDC d,int x,int y,int w,int h,Color l,Color r,int glow){
 l=mix(l,accent,glow/4);r=mix(r,blue,glow/5);
 glass(d,x,y,w,h,px(18),l,r,mix(l,panel,67),mix(r,panel,69),
       mix(mix(edge,accent,38),light?blue:C(121,224,255),min(100,glow*13/10)),
       mix(C(6,11,25),blue,min(100,glow*14/10)),px(12+glow/25),(light?32:106)+glow);
}
static void drawSurface(HDC d,int y,int width,int height,Color l,Color r,int filled,int glow){
 static int cw,ch,theme,queue;
 int pad=px(16),w=width+2*pad,h=height+2*pad;
 RECT bounds={X-pad,y-pad,X+width+pad,y+height+pad};
 if(!RectVisible(d,&bounds))return;
 if(w!=cw||h!=ch||theme!=light||queue!=filled){
  freeSurfaces();cw=w;ch=h;theme=light;queue=filled;
 }
 HDC mem=CreateCompatibleDC(d);
 if(!mem){dropSurface(d,X,y,width,height,l,r,glow);return;}
 for(int i=0;i<2;i++){
  if(i&&!glow)break;
  int build=!surfaces[i];
  if(build)surfaces[i]=CreateCompatibleBitmap(d,w,h);
  if(!surfaces[i]){dropSurface(d,X,y,width,height,l,r,glow);break;}
  HGDIOBJ old=SelectObject(mem,surfaces[i]);
  if(build){
   RECT b={0,0,w,h};SetDCBrushColor(mem,bg);FillRect(mem,&b,GetStockObject(DC_BRUSH));
   dropSurface(mem,pad,pad,width,height,l,r,i*100);
  }
  if(!i)BitBlt(d,X-pad,y-pad,w,h,mem,0,0,SRCCOPY);
  else AlphaBlend(d,X-pad,y-pad,w,h,mem,0,0,w,h,(BLENDFUNCTION){AC_SRC_OVER,0,(BYTE)(glow*255/100),0});
  SelectObject(mem,old);
 }
 DeleteDC(mem);
}
