// MOD (Wunsch 04.12. 14:19): automatische Sicherungen der eigenen Dateien - siehe modbackup.h
#include "modbackup.h"

#include "lib/framework/frame.h"
#include "lib/framework/physfs_ext.h"

#include <algorithm>
#include <ctime>

namespace modbackup
{
namespace
{
constexpr size_t KEEP = 40;

std::string stemOf(const std::string &path)
{
	const size_t s = path.find_last_of('/');
	std::string n = s == std::string::npos ? path : path.substr(s + 1);
	const size_t d = n.find_last_of('.');
	return d == std::string::npos ? n : n.substr(0, d);
}

std::string dirOf(const char *area) { return std::string("userdata/backups/") + area; }

bool readAll(const std::string &path, std::string &out)
{
	PHYSFS_file *f = PHYSFS_openRead(path.c_str());
	if (f == nullptr) { return false; }
	const PHYSFS_sint64 len = PHYSFS_fileLength(f);
	if (len < 0) { PHYSFS_close(f); return false; }
	out.resize(static_cast<size_t>(len));
	const bool ok = len == 0 || WZ_PHYSFS_readBytes(f, &out[0], static_cast<PHYSFS_uint32>(len)) == len;
	PHYSFS_close(f);
	return ok;
}

bool writeAll(const std::string &path, const std::string &data)
{
	PHYSFS_file *f = PHYSFS_openWrite(path.c_str());
	if (f == nullptr) { return false; }
	const bool ok = data.empty() || WZ_PHYSFS_writeBytes(f, data.data(), static_cast<PHYSFS_uint32>(data.size())) == static_cast<PHYSFS_sint64>(data.size());
	PHYSFS_close(f);
	return ok;
}

/// Dateinamen der Sicherungen einer Datei (nur im Schreibordner), aufsteigend = aelteste zuerst (Zeitstempel im Namen)
std::vector<std::string> files(const std::string &path, const char *area)
{
	std::vector<std::string> v;
	const std::string dir = dirOf(area), prefix = stemOf(path) + "@";
	char **list = PHYSFS_enumerateFiles(dir.c_str());
	if (list == nullptr) { return v; }
	for (char **i = list; *i != nullptr; ++i)
	{
		const std::string n = *i;
		if (n.rfind(prefix, 0) == 0 && n.size() > prefix.size() + 5) { v.push_back(n); }
	}
	PHYSFS_freeList(list);
	std::sort(v.begin(), v.end());
	return v;
}
}

void snapshot(const std::string &path, const char *area)
{
	if (!PHYSFS_exists(path.c_str())) { return; }
	std::string cur;
	if (!readAll(path, cur) || cur.empty()) { return; }
	const std::string dir = dirOf(area);
	PHYSFS_mkdir("userdata");
	PHYSFS_mkdir("userdata/backups");
	PHYSFS_mkdir(dir.c_str());
	std::vector<std::string> have = files(path, area);
	if (!have.empty())
	{
		std::string last;
		if (readAll(dir + "/" + have.back(), last) && last == cur) { return; }   // unveraendert: keine doppelte Sicherung
	}
	const std::time_t t = std::time(nullptr);
	std::tm lt {};
#if defined(_WIN32)
	localtime_s(&lt, &t);
#else
	localtime_r(&t, &lt);
#endif
	char stamp[32];
	std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", &lt);
	std::string name = stemOf(path) + "@" + stamp + ".json";
	if (std::find(have.begin(), have.end(), name) != have.end()) { name = stemOf(path) + "@" + stamp + "b.json"; }
	if (!writeAll(dir + "/" + name, cur)) { debug(LOG_WARNING, "Sicherung %s/%s konnte nicht geschrieben werden", dir.c_str(), name.c_str()); return; }
	have.push_back(name);
	std::sort(have.begin(), have.end());
	while (have.size() > KEEP)
	{
		PHYSFS_delete((dir + "/" + have.front()).c_str());
		have.erase(have.begin());
	}
}

namespace
{
Entry entryOf(const std::string &name, const char *area)
{
	// name@2026-12-04_14-31-05.json -> 04.12.2026 14:31:05
	const size_t at = name.find('@');
	const std::string s = name.substr(at + 1);
	Entry e;
	e.file = dirOf(area) + "/" + name;
	e.stem = name.substr(0, at);
	e.label = s.size() >= 19 ? s.substr(8, 2) + "." + s.substr(5, 2) + "." + s.substr(0, 4) + " " + s.substr(11, 2) + ":" + s.substr(14, 2) + ":" + s.substr(17, 2) : s;
	return e;
}
}

std::vector<Entry> list(const std::string &path, const char *area)
{
	std::vector<Entry> out;
	const std::vector<std::string> v = files(path, area);
	for (auto it = v.rbegin(); it != v.rend(); ++it) { out.push_back(entryOf(*it, area)); }
	return out;
}

std::vector<Entry> listAll(const char *area)
{
	std::vector<std::pair<std::string, std::string>> v;   // (Zeitstempel, Dateiname)
	const std::string dir = dirOf(area);
	char **names = PHYSFS_enumerateFiles(dir.c_str());
	if (names != nullptr)
	{
		for (char **i = names; *i != nullptr; ++i)
		{
			const std::string n = *i;
			const size_t at = n.find('@');
			if (at != std::string::npos && at > 0) { v.emplace_back(n.substr(at + 1), n); }
		}
		PHYSFS_freeList(names);
	}
	std::sort(v.begin(), v.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
	std::vector<Entry> out;
	for (const auto &x : v) { out.push_back(entryOf(x.second, area)); }
	return out;
}

std::string nowLabel()
{
	const std::time_t t = std::time(nullptr);
	std::tm lt {};
#if defined(_WIN32)
	localtime_s(&lt, &t);
#else
	localtime_r(&t, &lt);
#endif
	char buf[32];
	std::strftime(buf, sizeof(buf), "%d.%m.%Y %H:%M", &lt);
	return buf;
}

bool restore(const Entry &e, const std::string &path, const char *area)
{
	std::string data;
	if (!readAll(e.file, data) || data.empty()) { return false; }
	snapshot(path, area);
	return writeAll(path, data);
}
}
