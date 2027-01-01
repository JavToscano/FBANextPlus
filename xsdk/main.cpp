// A first title on xSDK: it starts the emulation core and logs what it holds. It runs no game yet.
#include "burnint.h"

extern "C" {
#include "xsdk/log.h"
}

int main()
{
	BurnLibInit();
	UINT32 working = 0;
	for (nBurnDrvActive = 0; nBurnDrvActive < nBurnDrvCount; nBurnDrvActive++)
		working += BurnDrvIsWorking();
	xsdk_log_write("core: version %X, %u drivers, %u working", nBurnVer, nBurnDrvCount, working);
	BurnLibExit();
	return 0;
}
