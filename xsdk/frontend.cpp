// What the core asks of its frontend. Paths are beside the .xex; the rest isn't supported yet, and says so to the core.
#include "burnint.h"
#include "cd_interface.h"

TCHAR szAppHiscorePath[MAX_PATH] = "game:\\scores\\";
TCHAR szAppSamplesPath[MAX_PATH] = "game:\\samples\\";
int bRunPause = 0;

char *TCHARToANSI(const TCHAR *in, char *out, int out_size)
{
	if (!out)
		return const_cast<char *>(in);
	snprintf(out, out_size, "%s", in);
	return out;
}

// The game's resolution changed while it ran: the display code will have to follow it.
void Reinitialise()
{
}

// IPS patches.
bool bDoIpsPatch = false;

void IpsApplyPatches(UINT8 *, char *)
{
}

// Sound samples from zip files: none is found.
INT32 ZipLoadOneFile(char *, const char *, void **dest, INT32 *written)
{
	*dest = NULL;
	if (written)
		*written = 0;
	return 1;
}

// Neo Geo CD: there is no disc.
CDEmuStatusValue CDEmuStatus = idle;

INT32 CDEmuStop()
{
	return 1;
}

INT32 CDEmuPlay(UINT8, UINT8, UINT8)
{
	return 1;
}

INT32 CDEmuLoadSector(INT32, char *)
{
	return 0;
}

UINT8 *CDEmuReadTOC(INT32)
{
	static UINT8 entry[4];
	return entry;
}

UINT8 *CDEmuReadQChannel()
{
	static UINT8 position[8];
	return position;
}

// Mixes the disc's music into the buffer, which already holds the game's sound, on cartridges too.
INT32 CDEmuGetSoundBuffer(INT16 *, INT32)
{
	return 0;
}

void NeoCDInfo_Exit()
{
}
