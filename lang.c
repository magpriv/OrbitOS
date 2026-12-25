#include <psputility.h>
#include <stdio.h>
#include <string.h>
#include "lang.h"
#include "state.h"
#include "build/lang.h"

int lang;
const char*T(const char*s){
 if(!lang||!s)return s;
 int a=0,b=LANG_ROWS-1;
 while(a<=b){int m=(a+b)/2,c=strcmp(s,langTab[m][0]);if(!c)return langTab[m][lang];if(c<0)b=m-1;else a=m+1;}
 return s;
}
const char*langName(int l){return langNames[l];}
void langInit(void){
 int l=stateGet("lang",-1);
 if(l<0||l>=LANG_N){
  static const signed char map[]={L_JA,L_EN,L_FR,L_ES,L_DE,L_IT,L_EN,L_PT,L_RU,L_EN,L_ZH,L_ZH};  // as Sony numbers them
  int s=PSP_SYSTEMPARAM_LANGUAGE_ENGLISH;sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE,&s);
  l=s>=0&&s<(int)sizeof map?map[s]:L_EN;stateSet("lang",l);
 }
 lang=l;
}
void langSet(int l){lang=l;stateSet("lang",l);}
void fmtDay(char*o,int n,int dow,int day,int mon){
 static const char*const wd[]={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
 static const char*const mo[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
 const char*w=dow<0?"":T(wd[dow%7]),*m=T(mo[(mon+11)%12]);
 if(lang==L_ZH)snprintf(o,n,"%s%d\xe6\x97\xa5%s%s",m,day,dow<0?"":" ",w);
 else if(lang==L_JA)snprintf(o,n,dow<0?"%s%d\xe6\x97\xa5%s":"%s%d\xe6\x97\xa5(%s)",m,day,w);
 else if(lang==L_DE)snprintf(o,n,"%s%s%d. %s",w,dow<0?"":" ",day,m);
 else snprintf(o,n,"%s%s%d %s",w,dow<0?"":" ",day,m);
}