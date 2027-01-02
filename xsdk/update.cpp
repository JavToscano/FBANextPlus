#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include <curl/curl.h>
#include <mbedtls/sha256.h>
#ifdef XSDK
#include <sys/socket.h>
#include "xsdk/net.h"
#endif

#include "cJSON.h"
#include "update.h"

#ifdef XSDK
// XAM's own buffers hold a download to well under 1 MB/s (xSDK's docs/GUIDE.md, "Sockets").
const XsdkNetworkLimits xsdk_network_limits = { 0, 0, 63, 63 };
#endif

static const char LATEST[] = "https://api.github.com/repos/JavToscano/FBANextPlus/releases/latest";
// The release's file that is the program.
static const char ASSET[] = "FBANextPlus.xex";

enum {
	CONNECT_SECONDS = 20,
	// Given up on after this long below a byte a second.
	STALL_SECONDS = 30,
	MOST_ANSWER = 256 * 1024,
	MOST_PROGRAM = 64 * 1024 * 1024,
};

static const void *trusted;
static size_t trusted_size;

void update_trust(const void *certificates, size_t size)
{
	trusted = certificates;
	trusted_size = size;
}

struct Transfer {
	UpdateCancel cancel;
	std::string answer;
	FILE *file;
	mbedtls_sha256_context sha256;
	uint32_t received;
	bool too_long;
	bool unwritten;
};

static size_t receive(char *data, size_t size, size_t count, void *context)
{
	Transfer *const transfer = (Transfer *)context;
	const size_t bytes = size * count;
	if (transfer->file) {
		if (transfer->received + bytes > MOST_PROGRAM) {
			transfer->too_long = true;
			return 0;
		}
		if (fwrite(data, 1, bytes, transfer->file) != bytes) {
			transfer->unwritten = true;
			return 0;
		}
		mbedtls_sha256_update(&transfer->sha256, (const unsigned char *)data, bytes);
	} else {
		if (transfer->answer.size() + bytes > MOST_ANSWER) {
			transfer->too_long = true;
			return 0;
		}
		transfer->answer.append(data, bytes);
	}
	transfer->received += (uint32_t)bytes;
	return bytes;
}

static int progress(void *context, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
	const Transfer *const transfer = (const Transfer *)context;
	return transfer->cancel && transfer->cancel(transfer->received) ? 1 : 0;
}

#ifdef XSDK
static int enlarge(void *, curl_socket_t socket, curlsocktype)
{
	const int bytes = 255 * 1024;
	setsockopt(socket, SOL_SOCKET, SO_RCVBUF, &bytes, sizeof bytes);
	return CURL_SOCKOPT_OK;
}
#endif

static UpdateResult fetch(const char *url, const char *program_version, Transfer *transfer)
{
	static bool started;
	if (!started) {
		if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
			return UPDATE_OFFLINE;
		started = true;
	}
	CURL *const curl = curl_easy_init();
	if (!curl)
		return UPDATE_OFFLINE;
	// GitHub turns away requests that don't say what they're from.
	const std::string agent = std::string("FBANextPlus/") + program_version;
	struct curl_blob certificates;
	certificates.data = (void *)trusted;
	certificates.len = trusted_size;
	certificates.flags = CURL_BLOB_NOCOPY;
	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_USERAGENT, agent.c_str());
	curl_easy_setopt(curl, CURLOPT_CAINFO_BLOB, &certificates);
	curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https");
	curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "https");
	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
	curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
	curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, (long)CONNECT_SECONDS);
	curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
	curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, (long)STALL_SECONDS);
	curl_easy_setopt(curl, CURLOPT_BUFFERSIZE, 64L * 1024);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, receive);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, transfer);
	curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, progress);
	curl_easy_setopt(curl, CURLOPT_XFERINFODATA, transfer);
#ifdef XSDK
	curl_easy_setopt(curl, CURLOPT_SOCKOPTFUNCTION, enlarge);
#endif
	const CURLcode code = curl_easy_perform(curl);
	curl_easy_cleanup(curl);
	if (code == CURLE_OK)
		return UPDATE_OK;
	if (code == CURLE_ABORTED_BY_CALLBACK)
		return UPDATE_CANCELLED;
	if (code == CURLE_PEER_FAILED_VERIFICATION)
		return UPDATE_UNTRUSTED;
	if (transfer->unwritten)
		return UPDATE_NO_ROOM;
	if (transfer->too_long || code == CURLE_HTTP_RETURNED_ERROR)
		return UPDATE_BAD_ANSWER;
	return UPDATE_OFFLINE;
}

static const char *text_in(const cJSON *object, const char *name)
{
	const cJSON *const item = cJSON_GetObjectItemCaseSensitive(object, name);
	return cJSON_IsString(item) ? item->valuestring : "";
}

// Copies the whole of a text, or nothing.
static bool copy(char *to, size_t size, const char *from)
{
	if (!*from || strlen(from) >= size)
		return false;
	strcpy(to, from);
	return true;
}

static bool read_release(const char *answer, Release *release)
{
	cJSON *const root = cJSON_Parse(answer);
	const char *tag = text_in(root, "tag_name");
	if (*tag == 'v')
		tag++;
	bool found = false;
	const cJSON *asset;
	cJSON_ArrayForEach(asset, cJSON_GetObjectItemCaseSensitive(root, "assets")) {
		if (strcmp(text_in(asset, "name"), ASSET) != 0)
			continue;
		const cJSON *const size = cJSON_GetObjectItemCaseSensitive(asset, "size");
		const char *digest = text_in(asset, "digest");
		if (cJSON_IsNumber(size) && size->valuedouble > 0 && size->valuedouble <= MOST_PROGRAM
				&& strncmp(digest, "sha256:", 7) == 0 && strlen(digest) == 7 + 64
				&& copy(release->version, sizeof release->version, tag)
				&& copy(release->url, sizeof release->url, text_in(asset, "browser_download_url"))) {
			strcpy(release->sha256, digest + 7);
			release->size = (uint32_t)size->valuedouble;
			found = true;
		}
	}
	cJSON_Delete(root);
	return found;
}

UpdateResult update_latest(const char *program_version, Release *release, UpdateCancel cancel)
{
	Transfer transfer = Transfer();
	transfer.cancel = cancel;
	const UpdateResult result = fetch(LATEST, program_version, &transfer);
	if (result != UPDATE_OK)
		return result;
	return read_release(transfer.answer.c_str(), release) ? UPDATE_OK : UPDATE_BAD_ANSWER;
}

bool update_is_newer(const char *version, const char *than)
{
	while (*version || *than) {
		char *after_version, *after_than;
		const unsigned long a = strtoul(version, &after_version, 10);
		const unsigned long b = strtoul(than, &after_than, 10);
		if (a != b)
			return a > b;
		version = *after_version == '.' ? after_version + 1 : "";
		than = *after_than == '.' ? after_than + 1 : "";
	}
	return false;
}

UpdateResult update_download(const char *program_version, const Release &release, const char *path, UpdateCancel cancel)
{
	Transfer transfer = Transfer();
	transfer.cancel = cancel;
	transfer.file = fopen(path, "wb");
	if (!transfer.file)
		return UPDATE_NO_ROOM;
	mbedtls_sha256_init(&transfer.sha256);
	mbedtls_sha256_starts(&transfer.sha256, 0);
	UpdateResult result = fetch(release.url, program_version, &transfer);
	unsigned char digest[32];
	mbedtls_sha256_finish(&transfer.sha256, digest);
	mbedtls_sha256_free(&transfer.sha256);
	// What's still buffered may not fit.
	if (fclose(transfer.file) != 0 && result == UPDATE_OK)
		result = UPDATE_NO_ROOM;
	if (result == UPDATE_OK) {
		char hex[65];
		for (int i = 0; i < 32; i++)
			snprintf(hex + i * 2, 3, "%02x", digest[i]);
		if (transfer.received != release.size || strcmp(hex, release.sha256) != 0)
			result = UPDATE_BAD_FILE;
	}
	if (result != UPDATE_OK)
		remove(path);
	return result;
}
