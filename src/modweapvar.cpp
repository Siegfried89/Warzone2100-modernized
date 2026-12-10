// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 07.12. 13:56): Waffen-Varianten - siehe modweapvar.h
#include <nlohmann/json.hpp> // Must come before WZ includes

#include "modweapvar.h"
#include "modbackup.h"

#include "lib/framework/frame.h"
#include "lib/framework/file.h"
#include "lib/framework/physfs_ext.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/netplay/netplay.h"

#include "droid.h"
#include "game.h"
#include "stats.h"
#include "statsdef.h"

#include <algorithm>
#include <cctype>
#include <vector>

namespace modweapvar
{
namespace
{
constexpr const char *USER_DIR = "userdata/weapvariants";
constexpr const char *PACK_DIR = "weapvariants";
constexpr size_t MAX_DEFS = 250;   // ModSlots::weapSkin ist ein Byte

std::vector<Def> s_defs;
bool s_loaded = false;

// aufgeloeste Waffen-Indizes (neu, sobald sich die Waffenliste aendert - anderes Datenpaket, neues Spiel)
std::vector<int> s_eff, s_mdl;
const void *s_resData = nullptr;
size_t s_resSize = 0;
size_t s_resDefs = 0;

void resolve()
{
	if (s_resData == asWeaponStats.data() && s_resSize == asWeaponStats.size() && s_resDefs == s_defs.size()) { return; }
	s_resData = asWeaponStats.data();
	s_resSize = asWeaponStats.size();
	s_resDefs = s_defs.size();
	s_eff.assign(s_defs.size(), -1);
	s_mdl.assign(s_defs.size(), -1);
	if (asWeaponStats.empty()) { return; }
	for (size_t i = 0; i < s_defs.size(); ++i)
	{
		s_eff[i] = s_defs[i].effect.empty() ? -1 : findCompFromID(COMP_WEAPON, WzString::fromUtf8(s_defs[i].effect));
		s_mdl[i] = s_defs[i].model.empty() ? -1 : findCompFromID(COMP_WEAPON, WzString::fromUtf8(s_defs[i].model));
	}
}

void invalidate() { s_resDefs = static_cast<size_t>(-1); }

std::string slug(const std::string &s)
{
	std::string o;
	for (char ch : s)
	{
		const unsigned char c = static_cast<unsigned char>(ch);
		if (std::isalnum(c)) { o += static_cast<char>(c); }
		else if ((c == ' ' || c == '-' || c == '_') && !o.empty() && o.back() != '_') { o += '_'; }
	}
	while (!o.empty() && o.back() == '_') { o.pop_back(); }
	if (o.size() > 40) { o.resize(40); }
	return o.empty() ? std::string("Variant") : o;
}

nlohmann::json toJson(const Def &d)
{
	nlohmann::json j = nlohmann::json::object();
	j["id"] = d.id;
	j["name"] = d.name;
	j["effect"] = d.effect;
	j["model"] = d.model;
	j["beams"] = d.beams;
	auto r2 = [](float v) { return std::round(static_cast<double>(v) * 100.0) / 100.0; };   // 1.3 statt 1.2999999523
	if (d.size != 1.f) { j["size"] = r2(d.size); }
	if (d.stretch[0] != 1.f || d.stretch[1] != 1.f || d.stretch[2] != 1.f) { j["stretch"] = {r2(d.stretch[0]), r2(d.stretch[1]), r2(d.stretch[2])}; }
	if (d.deleted) { j["deleted"] = true; }
	return j;
}

bool fromJson(const nlohmann::json &j, Def &d)
{
	if (!j.is_object()) { return false; }
	d.id = j.value("id", std::string());
	d.name = j.value("name", std::string());
	d.effect = j.value("effect", std::string());
	d.model = j.value("model", std::string());
	d.beams = std::clamp(j.value("beams", 1), 1, MAX_BEAMS);
	d.size = std::clamp(j.value("size", 1.f), MIN_SIZE, MAX_SIZE);
	d.stretch[0] = d.stretch[1] = d.stretch[2] = 1.f;
	const auto st = j.find("stretch");
	if (st != j.end() && st->is_array() && st->size() == 3)
	{
		for (size_t k = 0; k < 3; ++k) { d.stretch[k] = (*st)[k].is_number() ? std::clamp((*st)[k].get<float>(), MIN_STRETCH, MAX_STRETCH) : 1.f; }
	}
	d.deleted = j.value("deleted", false);
	return !d.id.empty() && !d.effect.empty();
}

void readDir(const char *dir, bool preset, std::vector<Def> &out)
{
	if (!PHYSFS_exists(dir)) { return; }
	std::vector<std::string> files;
	WZ_PHYSFS_enumerateFiles(dir, [&](const char *f) -> bool {
		const std::string n(f);
		if (n.size() > 5 && n.compare(n.size() - 5, 5, ".json") == 0) { files.push_back(n); }
		return true;
	});
	std::sort(files.begin(), files.end());
	for (const std::string &f : files)
	{
		const std::string path = std::string(dir) + "/" + f;
		std::vector<char> buf;
		if (!loadFileToBufferVector(path.c_str(), buf, false, true)) { continue; }
		try
		{
			Def d;
			if (!fromJson(nlohmann::json::parse(buf.begin(), buf.end()), d)) { debug(LOG_ERROR, "Waffen-Variante %s: ungueltig", path.c_str()); continue; }
			d.preset = preset;
			auto it = std::find_if(out.begin(), out.end(), [&](const Def &x) { return x.id == d.id; });
			if (it != out.end()) { *it = d; } else { out.push_back(d); }   // Benutzerordner nach dem Paket -> hat Vorrang
		}
		catch (const std::exception &e)
		{
			debug(LOG_ERROR, "Waffen-Variante %s ist kein gueltiges JSON (%s)", path.c_str(), e.what());
		}
	}
}

void ensureLoaded()
{
	if (!s_loaded) { refresh(); }
}

Def *findMutable(const std::string &id)
{
	for (Def &d : s_defs) { if (d.id == id) { return &d; } }
	return nullptr;
}

bool writeDef(const Def &d, std::string &err)
{
	PHYSFS_mkdir("userdata");
	PHYSFS_mkdir(USER_DIR);
	const std::string path = std::string(USER_DIR) + "/" + slug(d.id) + ".json";
	modbackup::snapshot(path, "weapons");
	if (!saveJSONToFile(toJson(d), path.c_str())) { err = "Could not write " + path; return false; }
	return true;
}

/// Variante der Waffe slot, wenn sie zur getragenen Waffe passt (sonst -1)
int validIndex(const DROID *psDroid, int slot)
{
	if (psDroid == nullptr || slot < 0 || slot >= static_cast<int>(MAX_WEAPONS) || slot >= psDroid->numWeaps) { return -1; }
	const unsigned sk = psDroid->modSlots.weapSkin[slot];
	if (sk == 0 || sk > s_defs.size()) { return -1; }
	resolve();
	const size_t i = sk - 1;
	if (s_eff[i] < 0 || static_cast<uint32_t>(s_eff[i]) != psDroid->asWeaps[slot].nStat) { return -1; }
	if (s_mdl[i] < 0 || static_cast<size_t>(s_mdl[i]) >= asWeaponStats.size()) { return -1; }
	return static_cast<int>(i);
}

}

void refresh()
{
	s_loaded = true;
	std::vector<Def> fresh;
	readDir(PACK_DIR, true, fresh);
	readDir(USER_DIR, false, fresh);
	// vorhandene Nummern behalten: bekannte aktualisieren, neue anhaengen, verschwundene als geloescht behalten
	for (Def &d : s_defs)
	{
		if (std::none_of(fresh.begin(), fresh.end(), [&](const Def &x) { return x.id == d.id; })) { d.deleted = true; }
	}
	for (const Def &d : fresh)
	{
		Def *known = findMutable(d.id);
		if (known != nullptr) { *known = d; }
		else if (s_defs.size() < MAX_DEFS) { s_defs.push_back(d); }
	}
	invalidate();
}

size_t count()
{
	ensureLoaded();
	return s_defs.size();
}

const Def *get(unsigned skin)
{
	ensureLoaded();
	return (skin >= 1 && skin <= s_defs.size()) ? &s_defs[skin - 1] : nullptr;
}

int skinOf(const std::string &id)
{
	ensureLoaded();
	if (id.empty()) { return 0; }
	for (size_t i = 0; i < s_defs.size(); ++i) { if (s_defs[i].id == id) { return static_cast<int>(i + 1); } }
	return 0;
}

int effectIndex(unsigned skin)
{
	ensureLoaded();
	if (skin < 1 || skin > s_defs.size()) { return -1; }
	resolve();
	return s_eff[skin - 1];
}

int modelIndex(unsigned skin)
{
	ensureLoaded();
	if (skin < 1 || skin > s_defs.size()) { return -1; }
	resolve();
	return s_mdl[skin - 1];
}

bool save(Def &d, std::string &err)
{
	ensureLoaded();
	if (d.effect.empty()) { err = "Choose the weapon effect first."; return false; }
	if (d.model.empty()) { d.model = d.effect; }
	if (d.name.empty()) { d.name = "New weapon"; }
	d.beams = std::clamp(d.beams, 1, MAX_BEAMS);
	d.size = std::clamp(d.size, MIN_SIZE, MAX_SIZE);
	for (float &v : d.stretch) { v = std::clamp(v, MIN_STRETCH, MAX_STRETCH); }
	if (d.id.empty())
	{
		const std::string base = "WeapVar_" + slug(d.name);
		std::string id = base;
		for (int n = 2; findMutable(id) != nullptr; ++n) { id = base + "_" + std::to_string(n); }
		d.id = id;
	}
	if (findMutable(d.id) == nullptr && s_defs.size() >= MAX_DEFS) { err = "Too many weapon variants (250)."; return false; }
	d.deleted = false;
	if (!writeDef(d, err)) { return false; }
	d.preset = false;
	Def *known = findMutable(d.id);
	if (known != nullptr) { *known = d; } else { s_defs.push_back(d); }
	invalidate();
	return true;
}

bool remove(const std::string &id, std::string &err)
{
	ensureLoaded();
	Def *d = findMutable(id);
	if (d == nullptr) { err = "Unknown weapon variant."; return false; }
	d->deleted = true;
	return writeDef(*d, err);
}

bool undelete(const std::string &id, std::string &err)
{
	ensureLoaded();
	Def *d = findMutable(id);
	if (d == nullptr) { err = "Unknown weapon variant."; return false; }
	d->deleted = false;
	return writeDef(*d, err);
}

unsigned skin(const DROID *psDroid, int slot)
{
	const int i = validIndex(psDroid, slot);
	return i >= 0 ? static_cast<unsigned>(i + 1) : 0;
}

const iIMDBaseShape *gunImd(const DROID *psDroid, int slot)
{
	const int i = validIndex(psDroid, slot);
	if (i >= 0)
	{
		const WEAPON_STATS &m = asWeaponStats[static_cast<size_t>(s_mdl[static_cast<size_t>(i)])];
		if (m.pIMD != nullptr) { return m.pIMD; }
	}
	return psDroid->getWeaponStats(slot)->pIMD;
}

const iIMDBaseShape *mountImd(const DROID *psDroid, int slot)
{
	const int i = validIndex(psDroid, slot);
	if (i >= 0)
	{
		const WEAPON_STATS &m = asWeaponStats[static_cast<size_t>(s_mdl[static_cast<size_t>(i)])];
		if (m.pIMD != nullptr) { return m.pMountGraphic; }   // Modell ohne Halterung: auch keine
	}
	return psDroid->getWeaponStats(slot)->pMountGraphic;
}

const iIMDBaseShape *gunImdSync(const DROID *psDroid, int slot)
{
	return NetPlay.bComms ? psDroid->getWeaponStats(slot)->pIMD : gunImd(psDroid, slot);
}

const iIMDBaseShape *mountImdSync(const DROID *psDroid, int slot)
{
	return NetPlay.bComms ? psDroid->getWeaponStats(slot)->pMountGraphic : mountImd(psDroid, slot);
}

int beams(const DROID *psDroid, int slot)
{
	const int i = validIndex(psDroid, slot);
	return i >= 0 ? std::clamp(s_defs[static_cast<size_t>(i)].beams, 1, MAX_BEAMS) : 1;
}

Shape shape(const DROID *psDroid, int slot)
{
	Shape r;
	const int i = validIndex(psDroid, slot);
	if (i < 0) { return r; }
	const Def &d = s_defs[static_cast<size_t>(i)];
	r.size = d.size; r.sx = d.stretch[0]; r.sy = d.stretch[1]; r.sz = d.stretch[2];
	return r;
}

Shape shapeSync(const DROID *psDroid, int slot)
{
	return NetPlay.bComms ? Shape() : shape(psDroid, slot);
}

}
