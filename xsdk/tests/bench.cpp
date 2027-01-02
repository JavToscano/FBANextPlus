// Runs games without a screen and writes a line about each one: bench [options] [game...]. report.py reads them.
//
//   -f <frames>   how long each runs
//   -j <jobs>     how many run at once
//   -g            guards each block of the game's memory, and fills what malloc gives with garbage
//   -p <folder>   writes a picture every PICTURE_FRAMES there
//   -l            saves a state after the frames, runs on, and checks that the game goes on the same after starting it again
//                 and loading it
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <malloc.h>
#include <signal.h>
#include <stdarg.h>
#include <string>
#include <sys/wait.h>
#include <ucontext.h>
#include <unistd.h>
#include <vector>
#include "burnint.h"
#include "lang.h"
#include "memory.h"
#include "roms.h"
#include "states.h"

enum {
	SAMPLE_FRAMES = 20,
	// With -s, how long the game runs on from the state.
	STATE_FRAMES = 300,
	PICTURE_FRAMES = 300,
	SOUND_RATE = 48000,
	DEFAULT_RATE = 6000,
	// A sample no driver is likely to write, to tell whether it writes any.
	UNTOUCHED = 0x5555,
};

// roms.cpp's messages stay in English here.
const char *tr(const char *english)
{
	return english;
}

// A game's line. It's written at once as the game ends, so that lines of games running together don't mix.
static char line[16384];
static size_t line_length;
static const char *stage = "roms";
static volatile int frame;
static UINT32 frames = 600;
// Draws only one frame in four, as the program does when it falls behind.
static bool skipping;
static bool saving;
static const char *picture_folder;
static int results;	// where the lines go: the bench's own output

static void add(const char *format, ...)
{
	va_list arguments;
	va_start(arguments, format);
	const int length = vsnprintf(line + line_length, sizeof line - line_length, format, arguments);
	va_end(arguments);
	line_length += length;
	if (line_length > sizeof line - 1)
		line_length = sizeof line - 1;
}

static void finish()
{
	line[line_length < sizeof line - 1 ? line_length++ : line_length - 1] = '\n';
	if (write(results, line, line_length) < 0)
		_exit(2);
	_exit(0);
}

// The same moment for every game, as some set their clock by it.
extern "C" time_t time(time_t *result) throw()
{
	if (result)
		*result = 1000000000;
	return 1000000000;
}

// The console's game:\roms is /roms here. Nothing else of game: exists, as on a console with only the program and the
// ROMs.
static std::string local_path(const char *path)
{
	static const char ROMS[] = "game:\\roms\\";
	std::string local = path;
	if (local.compare(0, sizeof ROMS - 1, ROMS) == 0)
		local = "/roms/" + local.substr(sizeof ROMS - 1);
	else if (local.compare(0, 5, "game:") == 0)
		return "/nowhere/";
	for (size_t i = 0; i < local.size(); i++) {
		if (local[i] == '\\')
			local[i] = '/';
	}
	return local;
}

extern "C" FILE *__real_fopen(const char *path, const char *mode);
extern "C" FILE *__wrap_fopen(const char *path, const char *mode)
{
	return __real_fopen(local_path(path).c_str(), mode);
}

// What the .zip reader calls where file sizes have 32 bits.
extern "C" FILE *__real_fopen64(const char *path, const char *mode);
extern "C" FILE *__wrap_fopen64(const char *path, const char *mode)
{
	return __real_fopen64(local_path(path).c_str(), mode);
}

extern "C" DIR *__real_opendir(const char *path);
extern "C" DIR *__wrap_opendir(const char *path)
{
	return __real_opendir(local_path(path).c_str());
}

static UINT32 __cdecl to_rgb565(INT32 r, INT32 g, INT32 b, INT32)
{
	return ((r << 8) & 0xF800) | ((g << 3) & 0x07E0) | (b >> 3);
}

// Writes where the program was, and the functions that called it there.
static void add_trace(const ucontext_t *state)
{
	enum { CALLERS = 12 };
#if defined(__powerpc__)
	const unsigned long at = state->uc_mcontext.uc_regs->gregs[32];
	const unsigned long caller = state->uc_mcontext.uc_regs->gregs[36];
	const unsigned long *link = *(const unsigned long **)state->uc_mcontext.uc_regs->gregs[1];
#elif defined(__aarch64__)
	const unsigned long at = state->uc_mcontext.pc;
	const unsigned long caller = state->uc_mcontext.regs[30];
	const unsigned long *link = (const unsigned long *)state->uc_mcontext.regs[29];
#elif defined(__x86_64__)
	const unsigned long at = state->uc_mcontext.gregs[REG_RIP];
	const unsigned long caller = 0;
	const unsigned long *link = (const unsigned long *)state->uc_mcontext.gregs[REG_RBP];
#endif
	add(" trace=%lx", at);
	if (caller)
		add(",%lx", caller);
	// Each frame starts with the address of its caller's, and then the one to return to.
	for (int i = 0; i < CALLERS && link; i++) {
		const unsigned long *next = (const unsigned long *)link[0];
		add(",%lx", link[1]);
		if (next <= link)
			break;
		link = next;
	}
}

static void stopped(int signal_number, siginfo_t *info, void *context)
{
	static bool tracing;
	if (tracing)	// the stack is spoiled: what there is will do
		finish();
	add(" state=%s signal=%d stage=%s frame=%d", signal_number == SIGALRM ? "timeout" : "crash", signal_number, stage,
		frame);
	if (signal_number == SIGSEGV || signal_number == SIGBUS) {
		char where[64];
		describe_address((const char *)info->si_addr, where, sizeof where);
		add(" address=%lx%s", (unsigned long)info->si_addr, where);
	}
	tracing = true;
	add_trace((const ucontext_t *)context);
	finish();
}

static double now()
{
	struct timespec moment;
	clock_gettime(CLOCK_MONOTONIC, &moment);
	return moment.tv_sec * 1000.0 + moment.tv_nsec / 1e6;
}

// Of 16-bit values and not of bytes, so that both byte orders agree.
static UINT32 hash(UINT32 value, const void *data, size_t count)
{
	const UINT16 *words = (const UINT16 *)data;
	for (size_t i = 0; i < count; i++)
		value = (value ^ words[i]) * 16777619u;
	return value;
}

static const UINT32 HASH_START = 2166136261u;

static void write_picture(const UINT16 *image, INT32 width, INT32 height)
{
	char path[512];
	snprintf(path, sizeof path, "%s/%s-%d.ppm", picture_folder, BurnDrvGetTextA(DRV_NAME), frame + 1);
	FILE *file = fopen(path, "wb");
	if (!file)
		return;
	fprintf(file, "P6 %d %d 255\n", (int)width, (int)height);
	for (INT32 i = 0; i < width * height; i++) {
		fputc((image[i] >> 11) << 3, file);
		fputc(((image[i] >> 5) & 63) << 2, file);
		fputc((image[i] & 31) << 3, file);
	}
	fclose(file);
}

struct Button {
	UINT8 *value;
	std::string name;
};

struct Switch {
	UINT8 *value;
	UINT8 mask;
	UINT8 setting;
};

// The DIP switches, as the driver says they come.
static std::vector<Switch> find_switches()
{
	std::vector<Switch> switches;
	BurnDIPInfo dip;
	BurnInputInfo input;
	INT32 first = 0;
	for (UINT32 i = 0; BurnDrvGetDIPInfo(&dip, i) == 0; i++) {
		if (dip.nFlags == 0xF0) {
			first = dip.nInput;
			break;
		}
	}
	for (UINT32 i = 0; BurnDrvGetDIPInfo(&dip, i) == 0; i++) {
		if (dip.nFlags == 0xFF && BurnDrvGetInputInfo(&input, dip.nInput + first) == 0 && input.pVal) {
			const Switch found = { input.pVal, dip.nMask, dip.nSetting };
			switches.push_back(found);
		}
	}
	return switches;
}

// Coins and starts now and then, and from a couple of seconds on, moves and fires.
static bool pressed(const std::string &name)
{
	if (name == "p1 coin")
		return frame % 200 >= 60 && frame % 200 < 68;
	if (name == "p1 start")
		return frame % 200 >= 90 && frame % 200 < 98;
	if (frame <= 130)
		return false;
	if (name == "p1 fire 1")
		return frame / 5 % 2 == 1;
	if (name == "p1 right")
		return frame / 40 % 2 == 1;
	return name == "p1 up" && frame / 25 % 4 == 1;
}

static INT32 start_driver()
{
	nBurnFPS = DEFAULT_RATE;
	nBurnSoundLen = SOUND_RATE * 100 / DEFAULT_RATE;
	stage = "start";
	INT32 result = BurnDrvInit();
	if (result == 0 && nBurnFPS != DEFAULT_RATE) {
		// As the program does: sound chips are set up for the length of a frame, known only now.
		nBurnSoundLen = (SOUND_RATE * 100 + nBurnFPS / 2) / nBurnFPS;
		stage = "first-end";
		BurnDrvExit();
		stage = "second-start";
		result = BurnDrvInit();
	}
	return result;
}

static void set_inputs(const std::vector<Button> &buttons, const std::vector<Switch> &switches)
{
	for (size_t i = 0; i < buttons.size(); i++)
		*buttons[i].value = pressed(buttons[i].name);
	for (size_t i = 0; i < switches.size(); i++)
		*switches[i].value = (*switches[i].value & ~switches[i].mask) | (switches[i].setting & switches[i].mask);
}

struct Run {
	std::vector<UINT32> images;
	std::vector<UINT32> sounds;
	// How loud each sample's sound is: the sum of how far its values are from their mean.
	std::vector<double> levels;
};

// STATE_FRAMES from `first`, with what they show and sound like every SAMPLE_FRAMES.
static Run run_on(int first, const std::vector<Button> &buttons, const std::vector<Switch> &switches, UINT16 *image,
	size_t pixels, INT16 *sound, size_t samples)
{
	Run run;
	UINT32 sound_hash = HASH_START;
	double level = 0;
	for (frame = first; frame < first + STATE_FRAMES; frame++) {
		set_inputs(buttons, switches);
		pBurnDraw = (UINT8 *)image;
		pBurnSoundOut = sound;
		BurnDrvFrame();
		sound_hash = hash(sound_hash, sound, samples);
		double mean = 0;
		for (size_t i = 0; i < samples; i++)
			mean += sound[i];
		mean /= samples;
		for (size_t i = 0; i < samples; i++)
			level += sound[i] > mean ? sound[i] - mean : mean - sound[i];
		if ((frame - first) % SAMPLE_FRAMES == SAMPLE_FRAMES - 1) {
			run.images.push_back(hash(HASH_START, image, pixels));
			run.sounds.push_back(sound_hash);
			run.levels.push_back(level / (SAMPLE_FRAMES * samples));
			sound_hash = HASH_START;
			level = 0;
		}
	}
	return run;
}

// How many samples differ, and the first that does.
static void add_differences(const char *what, const std::vector<UINT32> &before, const std::vector<UINT32> &after)
{
	int count = 0;
	int first = -1;
	for (size_t i = 0; i < before.size(); i++) {
		if (before[i] != after[i]) {
			count++;
			if (first < 0)
				first = (int)i;
		}
	}
	add(" %s=%d:%d", what, count, first);
}

static void check_state(const std::vector<Button> &buttons, const std::vector<Switch> &switches, UINT16 *image,
	size_t pixels, INT16 *sound, size_t samples)
{
	const int saved_at = frame;
	std::string state;
	stage = "save";
	if (!state_write(state)) {
		add(" saved=nothing");
		return;
	}
	add(" saved=%u", (unsigned)state.size());
	stage = "run-on";
	const Run before = run_on(saved_at, buttons, switches, image, pixels, sound, samples);
	stage = "restart";
	BurnDrvExit();
	if (start_driver() != 0) {
		add(" loaded=no-restart");
		return;
	}
	BurnRecalcPal();
	stage = "load";
	if (!state_read(state)) {
		add(" loaded=no");
		return;
	}
	add(" loaded=yes");
	stage = "run-loaded";
	const Run after = run_on(saved_at, buttons, switches, image, pixels, sound, samples);
	add_differences("image-differs", before.images, after.images);
	add_differences("sound-differs", before.sounds, after.sounds);
	// Samples where the sound is at least a third quieter or louder: something is missing, and not just shifted.
	int count = 0;
	for (size_t i = 0; i < before.levels.size(); i++) {
		const double high = before.levels[i] > after.levels[i] ? before.levels[i] : after.levels[i];
		const double low = before.levels[i] + after.levels[i] - high;
		count += high > 100 && low < high * 2 / 3;
	}
	add(" level-differs=%d", count);
}

static void run_game()
{
	if (!roms_open()) {
		add(" state=no-roms");
		return;
	}
	INT32 width;
	INT32 height;
	BurnDrvGetFullSize(&width, &height);
	const size_t pixels = width * height;
	UINT16 *image = (UINT16 *)guarded_memory(pixels * 2);
	BurnHighCol = to_rgb565;
	nBurnBpp = 2;
	nBurnPitch = width * 2;
	nBurnSoundRate = SOUND_RATE;
	nFMInterpolation = 3;
	nBurnLayer = nSpriteEnable = 0xFF;
	if (start_driver() != 0) {
		add(" state=no-start");
		return;
	}
	const size_t samples = nBurnSoundLen * 2;
	INT16 *sound = (INT16 *)guarded_memory(samples * 2);
	for (size_t i = 0; i < samples; i++)
		sound[i] = UNTOUCHED;
	BurnRecalcPal();

	std::vector<Button> buttons;
	BurnInputInfo input;
	for (UINT32 i = 0; BurnDrvGetInputInfo(&input, i) == 0; i++) {
		if (input.pVal && input.nType == BIT_DIGITAL && input.szInfo) {
			const Button button = { input.pVal, input.szInfo };
			buttons.push_back(button);
		}
	}
	const std::vector<Switch> switches = find_switches();

	stage = "run";
	UINT32 sound_hash = HASH_START;
	bool has_sound = false;
	double total = 0;
	double longest = 0;
	add(" image=");
	for (frame = 0; frame < (int)frames; frame++) {
		set_inputs(buttons, switches);
		pBurnDraw = skipping && frame % 4 != 3 ? NULL : (UINT8 *)image;
		pBurnSoundOut = sound;
		const double start = now();
		BurnDrvFrame();
		const double spent = now() - start;
		total += spent;
		if (spent > longest)
			longest = spent;
		for (size_t i = 0; i < samples && !has_sound; i++)
			has_sound = sound[i] != UNTOUCHED;
		sound_hash = hash(sound_hash, sound, samples);
		if (frame % SAMPLE_FRAMES == SAMPLE_FRAMES - 1)
			add("%s%08x", frame < SAMPLE_FRAMES ? "" : ",", (unsigned)hash(HASH_START, image, pixels));
		if (picture_folder && frame % PICTURE_FRAMES == PICTURE_FRAMES - 1)
			write_picture(image, width, height);
	}

	static bool seen[0x10000];
	int colors = 0;
	for (size_t i = 0; i < pixels; i++) {
		colors += !seen[image[i]];
		seen[image[i]] = true;
	}
	if (has_sound)
		add(" sound=%08x", (unsigned)sound_hash);
	else
		add(" sound=none");
	add(" ms=%.2f longest=%.1f colors=%d rate=%d", total / frames, longest, colors, (int)nBurnFPS);
	if (saving)
		check_state(buttons, switches, image, pixels, sound, samples);
	stage = "end";
	BurnDrvExit();
	roms_close();
	add(" state=ok");
}

static void start_game()
{
	// Some of the core prints messages.
	const int nowhere = open("/dev/null", O_WRONLY);
	dup2(nowhere, STDOUT_FILENO);
	dup2(nowhere, STDERR_FILENO);
	static const int SIGNALS[] = { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT, SIGALRM };
	struct sigaction action;
	memset(&action, 0, sizeof action);
	action.sa_sigaction = stopped;
	action.sa_flags = SA_SIGINFO | SA_NODEFER;
	for (size_t i = 0; i < sizeof SIGNALS / sizeof SIGNALS[0]; i++)
		sigaction(SIGNALS[i], &action, NULL);
	alarm(60 + frames / 10);
	run_game();
	finish();
}

int main(int argc, char **argv)
{
	int jobs = 1;
	bool guarding = false;
	int option;
	while ((option = getopt(argc, argv, "f:j:gp:sl")) != -1) {
		switch (option) {
			case 'f': frames = atoi(optarg); break;
			case 'j': jobs = atoi(optarg); break;
			case 'g': guarding = true; guard_blocks(); break;
			case 'p': picture_folder = optarg; break;
			case 's': skipping = true; break;
			case 'l': saving = true; break;
			default: return 2;
		}
	}
	if (frames < 1 || jobs < 1)
		return 2;

	// malloc's memory holds the opposite of these bits. By default that's zeros, so that two runs agree even where the
	// core reads what it never wrote.
	mallopt(M_PERTURB, guarding ? 0x5A : 0xFF);
	results = dup(STDOUT_FILENO);
	BurnLibInit();
	roms_scan();
	int running = 0;
	for (nBurnDrvActive = 0; nBurnDrvActive < nBurnDrvCount; nBurnDrvActive++) {
		const char *name = BurnDrvGetTextA(DRV_NAME);
		if ((BurnDrvGetFlags() & BDF_BOARDROM) || !roms_has(name))
			continue;
		bool wanted = optind == argc;
		for (int i = optind; i < argc && !wanted; i++)
			wanted = strcmp(argv[i], name) == 0;
		if (!wanted)
			continue;
		if (running == jobs) {
			wait(NULL);
			running--;
		}
		const pid_t child = fork();
		if (child < 0) {
			perror("fork");
			return 1;
		}
		if (child == 0) {
			add("%s working=%d", name, BurnDrvIsWorking());
			start_game();
		}
		running++;
	}
	while (wait(NULL) > 0) {
	}
	return 0;
}
