/*
	This file is part of Warzone 2100.
	Copyright (C) 1999-2004  Eidos Interactive
	Copyright (C) 2005-2020  Warzone 2100 Project

	Warzone 2100 is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.

	Warzone 2100 is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with Warzone 2100; if not, write to the Free Software
	Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA
*/
#include "lib/framework/frame.h"

#include "lib/exceptionhandler/dumpinfo.h"
#include "lib/framework/file.h"
#include "lib/framework/physfs_ext.h"
#include "lib/netplay/netplay.h"

#include "modding.h"

#include <unordered_map>
#include "init.h"   // MOD (29.11.): versionedModsPath

#include <string>
#include <vector>
#include <algorithm>

std::vector<std::string> global_mods;
std::vector<std::string> campaign_mods;
std::vector<std::string> multiplay_mods;

std::vector<std::string> override_mods;
std::string override_mod_list;
bool use_override_mods = false;

static std::vector<WzMods::LoadedMod> loaded_mods;
static std::string mod_list;
static std::vector<std::string> mod_names_list;
static std::vector<Sha256> mod_hash_list;


static void addLoadedMod(std::string modname, std::string filename, const std::string& fullRealPath);
static bool hasLoadedModRealPath(const std::string& fullRealPath);


static inline std::vector<std::string> split(std::string const &str, std::string const &sep)
{
	std::vector<std::string> strs;
	if (str.empty())
	{
		return strs;
	}
	std::string::size_type begin = 0;
	std::string::size_type end = str.find(sep);
	while (end != std::string::npos)
	{
		strs.push_back(str.substr(begin, end - begin));
		begin = end + sep.size();
		end = str.find(sep, begin);
	}
	strs.push_back(str.substr(begin));
	return strs;
}

WzString convertToPlatformDependentPath(const char *platformIndependentPath)
{
	WzString path(platformIndependentPath);

	// platform-independent notation uses "/" as the path separator
	if (WzString(PHYSFS_getDirSeparator()) != WzString("/"))
	{
		// replace all "/" with PHYSFS_getDirSeparator()
		path.replace("/", PHYSFS_getDirSeparator());
	}

	return path;
}

/*!
 * Tries to mount a list of directories, found in /basedir/subdir/<list>.
 * \param basedir Base directory (in platform-dependent notation)
 * \param subdir A subdirectory of basedir (in platform-independent notation - i.e. with "/" as the path separator)
 * \param appendToPath Whether to append or prepend
 * \param checkList List of directories to check. NULL means any.
 */
size_t addSubdirs(const char *basedir, const char *subdir, const bool appendToPath, std::vector<std::string> const *checkList, bool addToModList)
{
	size_t numAddedMods = 0;
	const WzString subdir_platformDependent = convertToPlatformDependentPath(subdir);
	std::string tmpFullModRealPath;
	WZ_PHYSFS_enumerateFiles(subdir, [&](const char *i) -> bool {
#ifdef DEBUG
		debug(LOG_NEVER, "Examining subdir: [%s]", i);
#endif // DEBUG
		if (i[0] != '.' && (!checkList || std::find(checkList->begin(), checkList->end(), i) != checkList->end()))
		{
			// platform-dependent notation
			tmpFullModRealPath = basedir;
			tmpFullModRealPath += subdir_platformDependent.toUtf8();
			tmpFullModRealPath += PHYSFS_getDirSeparator();
			tmpFullModRealPath += i;
#ifdef DEBUG
			debug(LOG_NEVER, "Adding [%s] to search path", tmpFullModRealPath.c_str());
#endif // DEBUG
			if (hasLoadedModRealPath(tmpFullModRealPath))
			{
				debug(LOG_INFO, "Already loaded: %s, skipping", tmpFullModRealPath.c_str());
				return true; // continue
			}
			if (WZ_PHYSFS_mountBuffered(tmpFullModRealPath.c_str(), NULL, appendToPath) != 0) // platform-dependent notation (30.11.: archives through a read buffer)
			{
				numAddedMods++;
				if (addToModList)
				{
					std::string filename = astringf("%s/%s", subdir, i); // platform-independent notation
					addLoadedMod(i, std::move(filename), tmpFullModRealPath);
					char buf[256];
					snprintf(buf, sizeof(buf), "mod: %s", i);
					addDumpInfo(buf);
				}
			}
			else
			{
				// failed to mount mod
				code_part log_level = LOG_WZ;
				auto errorCode = PHYSFS_getLastErrorCode();
				switch (errorCode)
				{
				case PHYSFS_ERR_CORRUPT:
					log_level = LOG_ERROR;
					break;
				case PHYSFS_ERR_NOT_FOUND:
				default:
					log_level = LOG_WZ;
					break;
				}
				const char* pErrStr = PHYSFS_getErrorByCode(errorCode);
				if (!pErrStr)
				{
					pErrStr = "<unknown error>";
				}
				debug(log_level, "Failed to load mod from path: %s, %s", tmpFullModRealPath.c_str(), pErrStr);

			}
		}
		return true; // continue
	});
	return numAddedMods;
}

void removeSubdirs(const char *basedir, const char *subdir)
{
	ASSERT(basedir, "basedir is null");
	ASSERT(subdir, "subdir is null");
	const WzString subdir_platformDependent = convertToPlatformDependentPath(subdir);
	char tmpstr[PATH_MAX];
	WZ_PHYSFS_enumerateFiles(subdir, [&](const char *i) -> bool {
#ifdef DEBUG
		debug(LOG_NEVER, "Examining subdir: [%s]", i);
#endif // DEBUG
		snprintf(tmpstr, sizeof(tmpstr), "%s%s%s%s", basedir, subdir_platformDependent.toUtf8().c_str(), PHYSFS_getDirSeparator(), i);
#ifdef DEBUG
		debug(LOG_NEVER, "Removing [%s] from search path", tmpstr);
#endif // DEBUG
		if (!WZ_PHYSFS_unmount(tmpstr)) // platform-dependent notation
		{
#ifdef DEBUG	// spams a ton!
			debug(LOG_NEVER, "Couldn't remove %s from search path because %s", tmpstr, WZ_PHYSFS_getLastError());
#endif // DEBUG
		}
		return true; // continue
	});
}

void printSearchPath()
{
	debug(LOG_WZ, "Search paths:");
	char **searchPath = PHYSFS_getSearchPath();
	for (char **i = searchPath; *i != nullptr; i++)
	{
		debug(LOG_WZ, "    [%s]", *i);
	}
	PHYSFS_freeList(searchPath);
}

void setOverrideMods(char *modlist)
{
	override_mods = split(modlist, ", ");
	// MOD (29.11. "Failed to load a save game"): Mods im Ordner "autoload" laufen immer mit. Ein Spielstand merkt sich seine Mods - einer
	// von vor der Teilung des Mod-Pakets kennt nur "ScavMod.wz", ohne "ScavModAssets.wz" fehlten dann Ordner (audio/mf) und das Laden brach ab.
	WZ_PHYSFS_enumerateFiles(versionedModsPath(MODS_AUTOLOAD), [](const char *i) -> bool {
		const std::string n = i ? i : "";
		const bool isWz = n.size() > 3 && (n.compare(n.size() - 3, 3, ".wz") == 0 || n.compare(n.size() - 3, 3, ".WZ") == 0);
		if (isWz && n[0] != '.' && std::find(override_mods.begin(), override_mods.end(), n) == override_mods.end()) { override_mods.push_back(n); }
		return true;
	});
	std::vector<std::string> sortedMods = override_mods;   // wie getModList(): sortiert, ohne Doppelte
	std::sort(sortedMods.begin(), sortedMods.end());
	sortedMods.erase(std::unique(sortedMods.begin(), sortedMods.end()), sortedMods.end());
	override_mod_list = strJoin(sortedMods, ", ");
	use_override_mods = true;
}

void clearOverrideMods()
{
	override_mods.clear();
	override_mod_list.clear();
	use_override_mods = false;
}

bool hasOverrideMods()
{
	return !override_mods.empty();
}

void clearCampaignMods()
{
	campaign_mods.clear();
}

bool hasCampaignMods()
{
	return !campaign_mods.empty();
}

static void addLoadedMod(std::string modname, std::string filename, const std::string& fullRealPath)
{
	// Note, findHashOfFile won't work right now, since the search paths aren't set up until after all calls to addSubdirs, see rebuildSearchPath in init.cpp.
	loaded_mods.emplace_back(std::move(modname), std::move(filename), fullRealPath);
	mod_list.clear();
	mod_names_list.clear();
	mod_hash_list.clear();
}

static bool hasLoadedModRealPath(const std::string& fullRealPath)
{
	return std::any_of(loaded_mods.begin(), loaded_mods.end(), [fullRealPath](const WzMods::LoadedMod& loadedMod) -> bool {
		return loadedMod.fullRealPath == fullRealPath;
	});
}

void clearLoadedMods()
{
	loaded_mods.clear();
	mod_list.clear();
	mod_names_list.clear();
	mod_hash_list.clear();
}

std::vector<WzMods::LoadedMod> const &getLoadedMods()
{
	return loaded_mods;
}

std::string const &getModList()
{
	if (mod_list.empty())
	{
		// Construct mod list.
		std::vector<std::string> mods;
		for (auto const &mod : loaded_mods)
		{
			mods.push_back(mod.name);
		}
		std::sort(mods.begin(), mods.end());
		mods.erase(std::unique(mods.begin(), mods.end()), mods.end());
		mod_list = strJoin(mods, ", ");
		mod_list.resize(std::min<size_t>(mod_list.size(), modlist_string_size - 1));  // Probably not needed.
	}
	return mod_list;
}

std::vector<std::string> const &getModNamesList()
{
	if (mod_names_list.empty())
	{
		for (auto const &mod : loaded_mods)
		{
			mod_names_list.push_back(mod.name);
		}
		std::sort(mod_names_list.begin(), mod_names_list.end());
		mod_names_list.erase(std::unique(mod_names_list.begin(), mod_names_list.end()), mod_names_list.end());
	}
	return mod_names_list;
}

WzMods::LoadedMod::LoadedMod(const std::string& name, const std::string& filename, const std::string& fullRealPath)
: name(name)
, filename(filename)
, fullRealPath(fullRealPath)
{ }

// MOD (Engine-Umbau Runde 2, Tempo): Pruefsummen der Mod-Pakete ueber Suchpfad-Neuaufbauten hinweg merken (Schluessel: echter Pfad,
// Groesse, Aenderungszeit). Vorher wurde bei JEDEM Neuaufbau (Start, Spielbeginn, Spielende, Beenden) jedes Paket komplett gelesen.
namespace
{
struct CachedModHash
{
	PHYSFS_sint64 size = -1;
	PHYSFS_sint64 mtime = -1;
	Sha256 hash;
};
std::unordered_map<std::string, CachedModHash> s_modHashCache;

// (Runde 5, Tempo) ... und zwischen Programmlaeufen: Datei cache/modhash.txt im Benutzerordner ("Pfad|Groesse|Zeit|Probe|Pruefsumme").
// Ohne sie las jeder Start (Gefecht: Spieloptionen) und das erste Speichern beide Mod-Pakete komplett (420 MB, ~1,7 s). Die Probe
// (je 64 KB am Anfang und Ende) faengt ein ausgetauschtes Paket mit zufaellig gleicher Groesse und Zeit ab.
constexpr const char *MOD_HASH_FILE = "cache/modhash.txt";
bool s_modHashDiskLoaded = false;
std::unordered_map<std::string, uint64_t> s_modHashProbe;   // Pfad -> Probe beim Speichern in der Datei

uint64_t modHashProbe(const char *filename, PHYSFS_sint64 size)
{
	PHYSFS_file *f = PHYSFS_openRead(filename);
	if (f == nullptr) { return 0; }
	uint64_t h = 1469598103934665603ull ^ static_cast<uint64_t>(size);
	std::vector<unsigned char> buf(65536);
	auto eat = [&](PHYSFS_sint64 at) {
		if (at < 0 || !PHYSFS_seek(f, static_cast<PHYSFS_uint64>(at))) { return; }
		const PHYSFS_sint64 n = PHYSFS_readBytes(f, buf.data(), buf.size());
		for (PHYSFS_sint64 i = 0; i < n; ++i) { h ^= buf[static_cast<size_t>(i)]; h *= 1099511628211ull; }
	};
	eat(0);
	if (size > static_cast<PHYSFS_sint64>(buf.size())) { eat(size - static_cast<PHYSFS_sint64>(buf.size())); }
	PHYSFS_close(f);
	return h;
}

void modHashDiskLoad()
{
	if (s_modHashDiskLoaded) { return; }
	s_modHashDiskLoaded = true;
	if (!PHYSFS_exists(MOD_HASH_FILE)) { return; }
	PHYSFS_file *f = PHYSFS_openRead(MOD_HASH_FILE);
	if (f == nullptr) { return; }
	const PHYSFS_sint64 len = PHYSFS_fileLength(f);
	std::string text;
	if (len > 0 && len < (1 << 20))
	{
		text.resize(static_cast<size_t>(len));
		if (PHYSFS_readBytes(f, &text[0], len) != len) { text.clear(); }
	}
	PHYSFS_close(f);
	size_t pos = 0;
	while (pos < text.size())
	{
		size_t nl = text.find('\n', pos);
		if (nl == std::string::npos) { nl = text.size(); }
		const std::string line = text.substr(pos, nl - pos);
		pos = nl + 1;
		// von hinten zerlegen: der Pfad darf '|' enthalten
		const size_t p4 = line.rfind('|');
		if (p4 == std::string::npos) { continue; }
		const size_t p3 = line.rfind('|', p4 - 1);
		if (p3 == std::string::npos || p3 == 0) { continue; }
		const size_t p2 = line.rfind('|', p3 - 1);
		if (p2 == std::string::npos || p2 == 0) { continue; }
		const size_t p1 = line.rfind('|', p2 - 1);
		if (p1 == std::string::npos || p1 == 0) { continue; }
		CachedModHash c;
		try
		{
			c.size = static_cast<PHYSFS_sint64>(std::stoll(line.substr(p1 + 1, p2 - p1 - 1)));
			c.mtime = static_cast<PHYSFS_sint64>(std::stoll(line.substr(p2 + 1, p3 - p2 - 1)));
			const uint64_t probe = std::stoull(line.substr(p3 + 1, p4 - p3 - 1));
			c.hash.fromString(line.substr(p4 + 1));
			if (c.hash.isZero()) { continue; }
			const std::string key = line.substr(0, p1);
			s_modHashCache[key] = c;
			s_modHashProbe[key] = probe;
		}
		catch (...) { continue; }   // kaputte Zeile: neu rechnen
	}
}

void modHashDiskSave()
{
	std::string text;
	for (const auto &kv : s_modHashCache)
	{
		const auto pr = s_modHashProbe.find(kv.first);
		if (pr == s_modHashProbe.end() || kv.first.find('\n') != std::string::npos) { continue; }
		text += kv.first + "|" + std::to_string(kv.second.size) + "|" + std::to_string(kv.second.mtime) + "|" + std::to_string(pr->second) + "|" + kv.second.hash.toString() + "\n";
	}
	PHYSFS_mkdir("cache");
	PHYSFS_file *f = PHYSFS_openWrite(MOD_HASH_FILE);
	if (f == nullptr) { return; }
	PHYSFS_writeBytes(f, text.data(), text.size());
	PHYSFS_close(f);
}
}

Sha256& WzMods::LoadedMod::getHash()
{
	if (fileHash.isZero())
	{
		PHYSFS_Stat st = {};
		const bool haveStat = PHYSFS_stat(filename.c_str(), &st) != 0;
		const std::string key = fullRealPath.empty() ? filename : fullRealPath;
		auto it = s_modHashCache.find(key);
		if (it == s_modHashCache.end() && haveStat)
		{
			// (Runde 5) im gespeicherten Verzeichnis der letzten Laeufe nachsehen; nur mit passender Probe uebernehmen
			modHashDiskLoad();
			it = s_modHashCache.find(key);
			const auto pr = s_modHashProbe.find(key);
			if (it != s_modHashCache.end() && (pr == s_modHashProbe.end() || it->second.size != st.filesize || it->second.mtime != st.modtime
			                                   || pr->second != modHashProbe(filename.c_str(), st.filesize)))
			{
				s_modHashCache.erase(it);
				s_modHashProbe.erase(key);
				it = s_modHashCache.end();
			}
		}
		if (haveStat && it != s_modHashCache.end() && it->second.size == st.filesize && it->second.mtime == st.modtime && !it->second.hash.isZero())
		{
			fileHash = it->second.hash;
		}
		else
		{
			fileHash = findHashOfFile(filename.c_str());
			if (haveStat && !fileHash.isZero())
			{
				s_modHashCache[key] = CachedModHash{st.filesize, st.modtime, fileHash};
				s_modHashProbe[key] = modHashProbe(filename.c_str(), st.filesize);
				modHashDiskSave();
			}
		}
	}
	return fileHash;
}

std::vector<Sha256> const &getModHashList()
{
	if (mod_hash_list.empty())
	{
		for (auto &mod : loaded_mods)
		{
			Sha256& hash = mod.getHash();
			debug(LOG_WZ, "Mod[%s]: %s\n", hash.toString().c_str(), mod.filename.c_str());
			mod_hash_list.push_back(hash);
		}
	}
	return mod_hash_list;
}

std::string getModFilename(Sha256 const &hash)
{
	for (auto const &mod : loaded_mods)
	{
		Sha256 foundHash = findHashOfFile(mod.filename.c_str());
		if (foundHash == hash)
		{
			return mod.filename;
		}
	}
	return {};
}
