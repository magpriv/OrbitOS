// The few ARK-4 SystemControl calls the launcher uses, copied from ARK-4's SDK headers
// (systemctrl.h, systemctrl_se.h, ark.h; ARK-4 v4.20.69 r206, GPL-3.0-or-later, from PRO CFW).
// Only these prototypes and the ARKConfig struct are taken, because the full systemctrl.h clashes
// with the current pspsdk (sceKernelQuerySystemCall). The import stubs are lib/libpspsystemctrl_user.a.
#ifndef ARK_API_H
#define ARK_API_H
#include <psptypes.h>
#include <psploadexec_kernel.h>

#define ARK_PATH_SIZE 128
#define ARK_CONFIG_MAGIC 0xB00B1E55
typedef struct ARKConfig{
    u32 magic;
    char arkpath[ARK_PATH_SIZE-20];
    char exploit_id[12];
    char launcher[20];
    unsigned char exec_mode;
    unsigned char recovery;
} ARKConfig;
#define PSP_ORIG 0b0100
#define DEV_MASK 0b1100
#define IS_PSP(c) (((c)->exec_mode&DEV_MASK)==PSP_ORIG)

// systemctrl_se.h enum SEUmdModes
enum { MODE_UMD = 0, MODE_MARCH33 = 1, MODE_NP9660 = 2, MODE_INFERNO = 3, MODE_VSHUMD = 4, MODE_UPDATERUMD = 5 };

void* sctrlArkGetConfig(ARKConfig* conf);
int sctrlHENGetVersion(void);
int sctrlKernelLoadExecVSHWithApitype(int apitype, const char *file, struct SceKernelLoadExecVSHParam *param);
void sctrlSESetUmdFile(char *file);
void sctrlSESetBootConfFileIndex(int index);
void sctrlSESetDiscType(int type);
#endif
