#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <string>
#include <vector>

#include "lang.h"
#include "lang_data.h"

extern "C" {
#include "xsdk/log.h"
}

// The console's own.
static const char LANG_FOLDER[] = "game:\\lang\\";

struct Text {
	std::string english;
	std::string translation;
};

struct Language {
	std::string code;
	std::string name;
	unsigned console;	// its number as the console's language, or 0
	std::vector<Text> texts;
};

static std::vector<Language> languages;
static int chosen;

// A text's % conversions, one after another. A translation has to have the same, as the text is a format.
static std::string conversions(const std::string &text)
{
	std::string all;
	for (size_t i = text.find('%'); i != std::string::npos; i = text.find('%', i + 1)) {
		size_t end = text.find_first_of("diouxXeEfFgGaAcspn%", i + 1);
		if (end == std::string::npos)
			end = text.size() - 1;
		all += text.substr(i, end - i + 1);
		i = end;
	}
	return all;
}

// The language of that code, adding it if it isn't there yet.
static Language &language_of(const std::string &code)
{
	const int found = lang_find(code.c_str());
	if (found >= 0)
		return languages[found];
	Language language;
	language.code = code;
	language.name = code;
	language.console = 0;
	languages.push_back(language);
	return languages.back();
}

static void add_text(Language &language, const std::string &english, const std::string &translation)
{
	if (english == "@name") {
		language.name = translation;
	} else if (english == "@console") {
		language.console = (unsigned)atoi(translation.c_str());
	} else if (conversions(english) != conversions(translation)) {
		xsdk_log_write("lang: %s, \"%s\" has other %% conversions than its English", language.code.c_str(),
			english.c_str());
	} else {
		// A later one replaces an earlier one.
		for (size_t i = 0; i < language.texts.size(); i++)
			if (language.texts[i].english == english) {
				language.texts[i].translation = translation;
				return;
			}
		Text text = { english, translation };
		language.texts.push_back(text);
	}
}

// Lines of "English" = "Translation". Others, such as comments, are passed over.
static void read_language(const std::string &code, const std::string &file)
{
	Language &language = language_of(code);
	size_t start = file.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
	while (start < file.size()) {
		size_t end = file.find('\n', start);
		if (end == std::string::npos)
			end = file.size();
		std::string line = file.substr(start, end - start);
		start = end + 1;
		line.erase(line.find_last_not_of(" \t\r") + 1);
		const size_t between = line.find("\" = \"");
		if (line.size() < 7 || line[0] != '"' || line[line.size() - 1] != '"' || between == std::string::npos
				|| between + 5 > line.size() - 1)
			continue;
		add_text(language, line.substr(1, between - 1), line.substr(between + 5, line.size() - between - 6));
	}
}

static void read_folder()
{
	DIR *folder = opendir(LANG_FOLDER);
	if (!folder)
		return;
	while (const struct dirent *entry = readdir(folder)) {
		const std::string name = entry->d_name;
		if (name.size() < 5 || strcasecmp(name.c_str() + name.size() - 4, ".txt") != 0)
			continue;
		FILE *from = fopen((LANG_FOLDER + name).c_str(), "rb");
		if (!from)
			continue;
		std::string file;
		char part[1024];
		for (size_t read; (read = fread(part, 1, sizeof part, from)) > 0;)
			file.append(part, read);
		fclose(from);
		read_language(name.substr(0, name.size() - 4), file);
	}
	closedir(folder);
}

void lang_load()
{
	languages.clear();
	chosen = 0;
	language_of("en").name = "English";
	for (unsigned i = 0; i < sizeof built_in / sizeof built_in[0]; i++)
		read_language(built_in[i].code, std::string((const char *)built_in[i].text, built_in[i].size));
	read_folder();
}

int lang_count()
{
	return (int)languages.size();
}

void lang_set(int language)
{
	chosen = language >= 0 && language < lang_count() ? language : 0;
}

int lang_get()
{
	return chosen;
}

const char *lang_name(int language)
{
	return languages[language].name.c_str();
}

const char *lang_code(int language)
{
	return languages[language].code.c_str();
}

int lang_find(const char *code)
{
	for (int i = 0; i < lang_count(); i++)
		if (strcasecmp(languages[i].code.c_str(), code) == 0)
			return i;
	return -1;
}

int lang_for_console(unsigned number)
{
	for (int i = 0; i < lang_count(); i++)
		if (number && languages[i].console == number)
			return i;
	return -1;
}

const char *tr(const char *english)
{
	if (chosen < lang_count()) {
		const std::vector<Text> &texts = languages[chosen].texts;
		for (size_t i = 0; i < texts.size(); i++)
			if (texts[i].english == english)
				return texts[i].translation.c_str();
	}
	return english;
}
