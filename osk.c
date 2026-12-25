#include <pspkernel.h>
#include <psputility.h>
#include <string.h>
#include "osk.h"
#include "gfx.h"

static unsigned short inT[128],outT[128],desc[64];
static SceUtilityOskData data;static SceUtilityOskParams params;
static volatile int busy,done,seen;

static void after(void){
 switch(sceUtilityOskGetStatus()){
  case PSP_UTILITY_DIALOG_VISIBLE:seen=1;sceUtilityOskUpdate(1);break;
  case PSP_UTILITY_DIALOG_QUIT:sceUtilityOskShutdownStart();break;
  case PSP_UTILITY_DIALOG_NONE:case PSP_UTILITY_DIALOG_FINISHED:if(busy&&seen){busy=0;done=1;gfxAfterDraw=0;}break;
 }
}
static void toU16(unsigned short*o,int n,const char*s){int i=0;for(;s[i]&&i<n-1;i++)o[i]=(unsigned char)s[i];o[i]=0;}
int oskStart(const char*title,const char*initial){
 if(busy)return -1;
 toU16(desc,64,title);toU16(inT,128,initial);memset(outT,0,sizeof outT);
 memset(&data,0,sizeof data);
 data.language=PSP_UTILITY_OSK_LANGUAGE_DEFAULT;data.lines=1;data.unk_24=1;data.inputtype=PSP_UTILITY_OSK_INPUTTYPE_ALL;
 data.desc=desc;data.intext=inT;data.outtextlength=128;data.outtextlimit=100;data.outtext=outT;
 memset(&params,0,sizeof params);
 params.base.size=sizeof params;
 sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE,&params.base.language);
 sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_UNKNOWN,&params.base.buttonSwap);
 params.base.graphicsThread=17;params.base.accessThread=19;params.base.fontThread=18;params.base.soundThread=16;
 params.datacount=1;params.data=&data;
 int r=sceUtilityOskInitStart(&params);
 if(r<0)return r;
 busy=1;done=0;seen=0;gfxAfterDraw=after;return 0;
}
int oskBusy(void){return busy;}
int oskResult(char*o,int n){
 if(!done)return 0;done=0;
 if(data.result!=PSP_UTILITY_OSK_RESULT_CHANGED)return 0;
 int k=0;for(int i=0;outT[i]&&k<n-1;i++)o[k++]=outT[i]<128?outT[i]:'_';o[k]=0;
 while(k>0&&o[k-1]==' ')o[--k]=0;
 return k>0;
}
