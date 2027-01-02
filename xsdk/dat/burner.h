// What src/burn/dat.cpp takes from the removed interface's headers.
#include <stdio.h>
#include <string.h>

#include "burnint.h"

#define APP_TITLE "FBANextPlus"
typedef char TCHAR;
#define _T(text) text
#define _tfopen fopen
#define _ftprintf fprintf

extern TCHAR szAppBurnVer[16];
char *DecorateGameName(unsigned int driver);
