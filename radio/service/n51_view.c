#include "n51_view.h"
#define HEAD 0xc0980be8u
static uint32_t address(uint32_t p,uint32_t n){return p>=0xc0000000u && p<0xf0000000u && !(p&3) && n<=0x1000 && n<=0xf0000000u-p;}
static uint32_t read_words(const N51_Input *i,uint32_t p,uint32_t *out,uint32_t n){return address(p,n*4)&&i->read(i->ctx,p,out,n*4)==1;}
static uint32_t eq(const uint32_t*a,const uint32_t*b,uint32_t n){while(n--)if(*a++!=*b++)return 0;return 1;}
uint32_t N51_View(const N51_Input*i,N50_View*out){
 uint32_t p,prev=HEAD,h[2],again[2],row[8],saved[8],nrow[4],nagain[4],seen[16],count=0,k,found=0;
 N50_View v={0,0,0,0,0};
 if(!out)return 0;
 *out=v;
 if(!i||!i->read||!address(i->registration,32)||!address(i->ops,36)||!address(i->name,1)||i->active_callbacks)return 0;
 if(!read_words(i,HEAD,h,2))return 0;
 p=h[0];
 while(p){
  if(count==16)return 0;
  for(k=0;k<count;k++)if(seen[k]==p)return 0;
  seen[count++]=p;
  if(!read_words(i,p,row,8)||row[5]!=prev)return 0;
  if(p==i->registration){
   if(row[0]!=i->ops||row[1]!=1||row[2]!=i->name)return 0;
   if((row[3]&255u)>1u)return 0;
   for(k=0;k<8;k++)saved[k]=row[k];
   found=1;
  }
  prev=p+16;p=row[4];
 }
 if(!found||h[1]!=prev)return 0;
 v.nodes=saved[3]&255u;v.node=saved[6];
 if(v.nodes==0){if(v.node||saved[7]!=i->registration+24)return 0;}
 else{
  if(!read_words(i,v.node,nrow,4)||nrow[0]!=i->registration||nrow[2]!=0||nrow[3]!=i->registration+24||saved[7]!=v.node+8)return 0;
  if(!read_words(i,v.node,nagain,4)||!eq(nrow,nagain,4))return 0;
 }
 if(!read_words(i,i->registration,row,8)||!eq(saved,row,8)||!read_words(i,HEAD,again,2)||!eq(h,again,2))return 0;
 v.coherent=1;v.registration_owned=1;*out=v;return 1;
}
