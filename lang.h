// The interface's language. T("English text") gives it in the chosen one (itself if there is no translation), also
// for snprintf formats. The texts are in lang/strings.txt.
#ifndef LANG_H
#define LANG_H
enum{L_EN,L_IT,L_ES,L_FR,L_DE,L_PT,L_RU,L_ZH,L_JA,LANG_N};
extern int lang;
const char*T(const char*s);
const char*langName(int l);
void langInit(void);   // the saved choice; the first time, the PSP's own language if we have it
void langSet(int l);   // change and save
void fmtDay(char*o,int n,int dow,int day,int mon);  // "Thu 24 Dec" the way each language writes it; dow<0: no weekday
#endif