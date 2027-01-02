#ifndef FBA_CHEATS_H
#define FBA_CHEATS_H

// FBA's cheat files, cheats\<driver>.ini next to the program, applied by the core.
#include <string>
#include <vector>

// A cheat, as the pause screen shows it.
struct CheatLine {
	std::string name;
	std::string option;	// the one chosen
};

// Reads the active driver's file, or its parent's, all cheats off. Call it once the game has started: the core forgets
// them as it starts one and as it ends it.
void cheats_load();
// Reads one file for a game with this many CPUs. False if there's no such file.
bool cheats_read(const char *path, int cpus);
std::vector<CheatLine> cheats_list();
// Moves a cheat's option forwards or back.
void cheats_step(int cheat, int by);

#endif
