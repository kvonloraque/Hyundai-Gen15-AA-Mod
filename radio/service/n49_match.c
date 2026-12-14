#include "n49_match.h"
/* v23 (Hyundai143): any Android phone, not only the POCO with USB debugging on (exact descriptors until v22).
 * A phone is recognised by its file transfer (MTP/PTP) interface - bulk IN, bulk OUT and interrupt IN - which
 * Android shows in every normal USB mode. We bind to that interface; the requests go to the device (EP0).
 * Never: Apple devices (the radio's own iPod support), a phone already in accessory mode, memory sticks and other
 * devices without such an interface, the short "debugging only" state some phones pass through (POCO: 18D1:4E11). */
uint32_t N49_Match(const uint8_t *dev, uint32_t nd,
 const uint8_t *cfg, uint32_t nc, const uint8_t *iface, uint32_t ni,
 uint32_t firmware_ok, uint32_t direct_root, uint32_t ehci,
 uint32_t packet, uint32_t enabled, uint32_t already_bound){
 uint32_t vid,pid,p,k,n,mine=0,found=0,in=0,out=0,intr=0,ifs=0;
 if(!dev||!cfg||!iface||nd!=18||nc<32||nc>N49_CONFIG_MAX||ni!=9)return 0;
 if(firmware_ok!=1||direct_root!=1||ehci!=1||packet!=64||enabled!=1||already_bound!=0)return 0;
 if(dev[0]!=18||dev[1]!=1||(dev[4]!=0&&dev[4]!=0xef)||dev[7]!=64||!dev[17])return 0;
 vid=dev[8]|((uint32_t)dev[9]<<8);pid=dev[10]|((uint32_t)dev[11]<<8);
 if(!vid||vid==0x05ac||(vid==0x18d1&&pid>=0x2d00&&pid<=0x2d05))return 0;
 if(cfg[0]!=9||cfg[1]!=2||(cfg[2]|((uint32_t)cfg[3]<<8))!=nc||!cfg[4]||cfg[4]>16||cfg[5]!=1)return 0;
 if(iface[0]!=9||iface[1]!=4||iface[3]||iface[4]!=3)return 0;
 if(!((iface[5]==6&&iface[6]==1&&iface[7]==1)||(iface[5]==0xff&&iface[6]==0xff&&iface[7]==0)))return 0;
 for(p=9;p<nc;p+=n){
  n=cfg[p];if(n<2||n>nc-p||nc-p<2)return 0;
  if(cfg[p+1]==4){
   if(n!=9)return 0;
   if(!cfg[p+3])ifs++;
   mine=1;for(k=0;k<9;k++)if(cfg[p+k]!=iface[k])mine=0;
   found+=mine;
  }else if(cfg[p+1]==5&&mine){
   if(n<7)return 0;
   if((cfg[p+3]&3)==2){if(cfg[p+2]&0x80)in++;else out++;}
   else if((cfg[p+3]&3)==3&&(cfg[p+2]&0x80))intr++;
  }
 }
 return found==1&&in==1&&out==1&&intr==1&&ifs==cfg[4];
}
