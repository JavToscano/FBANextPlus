#ifndef FBA_UPDATE_H
#define FBA_UPDATE_H

// The program's releases on GitHub: asking for the latest, and downloading it. Both block until done, so run them away
// from the thread that shows the screen.
#include <stddef.h>
#include <stdint.h>

struct Release {
	char version[24];	// without the tag's "v"
	char url[512];
	char sha256[65];	// in lower case
	uint32_t size;
};

enum UpdateResult {
	UPDATE_OK,
	UPDATE_CANCELLED,
	UPDATE_OFFLINE,		// no network, or GitHub didn't answer
	UPDATE_UNTRUSTED,	// the server's certificate didn't check out
	UPDATE_BAD_ANSWER,	// not what a release looks like
	UPDATE_BAD_FILE,	// the download isn't the release's file
	UPDATE_NO_ROOM,		// it couldn't be written
};

// Both stop early once cancel() says so. It's called often, with what has arrived of a download.
typedef bool (*UpdateCancel)(uint32_t received);

// The certificates to trust, in PEM, which stay valid while these are used.
void update_trust(const void *certificates, size_t size);
UpdateResult update_latest(const char *program_version, Release *release, UpdateCancel cancel);
// Whether a version is later than another, both as numbers with dots.
bool update_is_newer(const char *version, const char *than);
// Downloads the release to `path`, and checks its size and SHA-256. Anything else leaves no file there.
UpdateResult update_download(const char *program_version, const Release &release, const char *path, UpdateCancel cancel);

#endif
