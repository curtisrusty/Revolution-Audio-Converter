#include <stdint.h>
#include <string.h>
#include <math.h>
typedef struct {
 const uint8_t *data;
 uint32_t rate,channels,bits,align,format;
 uint64_t frames;
} PCM;
static uint32_t word16(const uint8_t *p){return p[0]|(p[1]<<8);}
static uint32_t word32(const uint8_t *p){return word16(p)|(word16(p+2)<<16);}
static int parsePCM(PCM *a,const uint8_t *p,uint64_t len){
 memset(a,0,sizeof *a);
 if(len<12||memcmp(p,"RIFF",4)||memcmp(p+8,"WAVE",4))return 0;
 uint64_t bytes=0;
 for(uint64_t k=12;k+8<=len;){
  uint32_t size=word32(p+k+4);
  const uint8_t *chunk=p+k,*q=chunk+8;
  if(size>len-k-8)return 0;
  if(!memcmp(chunk,"fmt ",4)&&size>=16){
   a->format=word16(q);a->channels=word16(q+2);a->rate=word32(q+4);
   a->align=word16(q+12);a->bits=word16(q+14);
   if(a->format==65534&&size>=40)a->format=word32(q+24);
  }else if(!memcmp(chunk,"data",4)){a->data=q;bytes=size;}
  if(a->format&&bytes)break;
  k+=8ULL+size+(size&1);
 }
 if(!bytes||!a->channels||a->channels>32||a->rate<1000||a->rate>768000)return 0;
 if(a->format==3){if(a->bits!=32)return 0;}
 else if(a->format!=1||(a->bits!=8&&a->bits!=16&&a->bits!=24&&a->bits!=32))return 0;
 if(a->align!=a->channels*(a->bits/8)||bytes%a->align)return 0;
 a->frames=bytes/a->align;return a->frames>0;
}
static int readValue(const PCM *a,const uint8_t *p){
 if(a->format==3){
  float f;memcpy(&f,p,4);if(!isfinite(f))return 0;
  if(f>=1)return 32767;if(f<=-1)return -32768;return (int)(f*32768);
 }
 if(a->bits==8)return (p[0]-128)*256;
 return (int16_t)word16(p+a->bits/8-2);
}
static int sideSample(const PCM *a,uint64_t frame,int side){
 const uint8_t *p=a->data+frame*a->align;
 if(a->channels==1)return readValue(a,p);
 int sum=0,n=0;
 for(unsigned i=side;i<a->channels;i+=2){sum+=readValue(a,p+i*(a->bits/8));n++;}
 return sum/n;
}
static uint64_t outputFrames(const PCM *a,unsigned hz){return (a->frames*hz+a->rate-1)/a->rate;}
static unsigned renderPCM(const PCM *a,unsigned hz,uint64_t offset,int16_t *dst,unsigned cap){
 uint64_t total=outputFrames(a,hz);unsigned n=0;
 while(n<cap&&offset<total){
  uint64_t scaled=offset*a->rate,frame=scaled/hz;
  int fraction=(int)(scaled%hz);
  for(int c=0;c<2;c++){
   int s=sideSample(a,frame,c);
   if(fraction&&frame+1<a->frames)s+=(int)(((int64_t)sideSample(a,frame+1,c)-s)*fraction/hz);
   *dst++=(int16_t)s;
  }
  n++;offset++;
 }
 return n;
}
