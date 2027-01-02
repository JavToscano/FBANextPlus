// Writes the DAT of the arcade games the core knows, for ROM managers: dat <file>.
#include <string>

#include "burner.h"
#include "version.h"

TCHAR szAppBurnVer[16];

int write_datfile(int bIncMegadrive, FILE *fDat);

char *DecorateGameName(unsigned int driver)
{
	const unsigned int old = nBurnDrvActive;
	nBurnDrvActive = driver;
	char *const name = BurnDrvGetTextA(DRV_FULLNAME);
	nBurnDrvActive = old;
	return name;
}

int main(int argc, char **argv)
{
	if (argc != 2)
		return 2;
	snprintf(szAppBurnVer, sizeof szAppBurnVer, "%d.%d.%d.%d", VER_MAJOR, VER_MINOR, VER_BETA, VER_ALPHA);
	BurnLibInit();

	FILE *const written = tmpfile();
	if (!written)
		return 1;
	fprintf(written, "<?xml version=\"1.0\"?>\n<!DOCTYPE datafile PUBLIC \"-//FB Alpha//DTD ROM Management Datafile//EN\" "
		"\"http://www.logiqx.com/Dats/datafile.dtd\">\n\n<datafile>\n\t<header>\n\t\t<name>" APP_TITLE " - Arcade</name>\n"
		"\t\t<description>" APP_TITLE " (FB Alpha v%s) Arcade Games</description>\n\t\t<version>%s</version>\n"
		"\t\t<author>FB Alpha</author>\n\t\t<clrmamepro forcenodump=\"ignore\"/>\n\t</header>\n", szAppBurnVer, szAppBurnVer);
	write_datfile(0, written);
	fprintf(written, "\n");

	// The core's names are in Latin-1, and the file has to be UTF-8.
	std::string text;
	rewind(written);
	for (int byte; (byte = fgetc(written)) != EOF;) {
		if (byte < 0x80) {
			text += (char)byte;
		} else {
			text += (char)(0xC0 | byte >> 6);
			text += (char)(0x80 | (byte & 0x3F));
		}
	}
	fclose(written);

	FILE *const file = fopen(argv[1], "wb");
	if (!file)
		return 1;
	const bool wrote = fwrite(text.data(), 1, text.size(), file) == text.size();
	return fclose(file) == 0 && wrote ? 0 : 1;
}
