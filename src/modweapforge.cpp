// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Wunsch 07.12. 13:56 "die moeglichkeit auch alle waffen in der Hull forge zu modifizieren. das Modell zum Beispiel unabhaengig
// von der waffenart zu machen. Z.B. man kann eine Raketenbatterie Laser schiessen lassen. (und man koennte sogar die anzahl der
// laserstrahlen einstellen). Diese modularitaet einbauen."): Waffen-Werkstatt (Seite "Weapons" der Hull Forge).
//  links: gespeicherte Varianten | Mitte: Vorschau (Modell mit Muendungen und Strahlen), Name, Wirkung, Modell, Strahlen | rechts: Waffenliste
#include <nlohmann/json.hpp> // Must come before WZ includes

#include "modweapforge.h"
#include "modweapvar.h"
#include "modwzhd.h"

#include "lib/framework/frame.h"
#include "lib/framework/input.h"
#include "lib/framework/physfs_ext.h"
#include "lib/gamelib/gtime.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/piedef.h"
#include "lib/ivis_opengl/piematrix.h"
#include "lib/ivis_opengl/piepalette.h"
#include "lib/ivis_opengl/piestate.h"
#include "lib/ivis_opengl/screen.h"
#include "lib/ivis_opengl/textdraw.h"
#include "lib/framework/frameresource.h"
#include "lib/sound/audio.h"
#include "lib/sound/mixer.h"
#include "lib/widget/button.h"
#include "lib/widget/editbox.h"
#include "lib/widget/form.h"
#include "lib/widget/widget.h"

#include "game.h"
#include "intimage.h"
#include "stats.h"
#include "statsdef.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace modweapforge
{
namespace
{
// ---------------------------------------------------------------- Bereiche (virtuelle Einheiten, 640 x 480 wie die Hull Forge)
constexpr float ROW_H = 16.f;
constexpr float VAR_X = 4, VAR_Y = 26, VAR_W = 160;
constexpr int VAR_ROWS = 23;
constexpr float PREV_X = 172, PREV_Y = 44, PREV_W = 292, PREV_H = 198;
constexpr float LIST_X = 472, LIST_Y = 70, LIST_W = 164;
constexpr int LIST_ROWS = 22;
constexpr float DEPTH = 1200.f;

struct Ctx
{
	float S = 1.f;
	int ox = 0, oy = 0;
	int X(float v) const { return ox + static_cast<int>(std::lround(v * S)); }
	int Y(float v) const { return oy + static_cast<int>(std::lround(v * S)); }
	int L(float v) const { return static_cast<int>(std::lround(v * S)); }
};

Ctx ctx()
{
	Ctx c;
	const float sx = static_cast<float>(screenWidth) / 640.f, sy = static_cast<float>(screenHeight) / 480.f;
	c.S = std::max(0.5f, std::floor(std::min(sx, sy) * 4.f) / 4.f);
	c.ox = (static_cast<int>(screenWidth) - static_cast<int>(std::lround(640.f * c.S))) / 2;
	c.oy = (static_cast<int>(screenHeight) - static_cast<int>(std::lround(480.f * c.S))) / 2;
	return c;
}

// ---------------------------------------------------------------- Schrift
enum TextKind { TK_ROW = 0, TK_HEAD, TK_SMALL };

iV_fonts fontFor(TextKind k, float S)
{
	if (k == TK_SMALL) { return S < 2.25f ? font_small : font_regular; }
	if (S < 1.5f) { return k == TK_HEAD ? font_regular_bold : font_small; }
	if (S < 2.25f) { return k == TK_HEAD ? font_regular_bold : font_regular; }
	return k == TK_HEAD ? font_large : font_medium;
}

std::map<std::string, WzText> s_texts;

WzText &cachedText(const std::string &s, iV_fonts f)
{
	const std::string key = std::to_string(static_cast<int>(f)) + "|" + s;
	auto it = s_texts.find(key);
	if (it != s_texts.end()) { return it->second; }
	if (s_texts.size() > 900) { s_texts.clear(); }
	WzText &t = s_texts[key];
	t.setText(WzString::fromUtf8(s), f);
	return t;
}

int textW(const std::string &s, TextKind k, float S) { return s.empty() ? 0 : cachedText(s, fontFor(k, S)).width(); }

void text(const std::string &s, int x, int top, PIELIGHT col, TextKind k, float S)
{
	if (s.empty()) { return; }
	WzText &t = cachedText(s, fontFor(k, S));
	t.render(static_cast<float>(x), static_cast<float>(top - t.aboveBase()), col);
}

std::string fitW(const std::string &s, int maxW, TextKind k, float S)
{
	if (textW(s, k, S) <= maxW) { return s; }
	std::string t = s;
	while (!t.empty() && textW(t + "...", k, S) > maxW) { t.pop_back(); }
	return t + "...";
}

std::string lower(std::string s)
{
	for (char &ch : s) { ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch))); }
	return s;
}

// ---------------------------------------------------------------- Zustand
struct Btn
{
	float x = 0, y = 0, w = 0, h = 0;
	std::string label;
	std::function<bool()> active;
	std::function<bool()> enabled;
	std::shared_ptr<W_BUTTON> widget;
};

struct Item
{
	bool heading = false;
	std::string label;
	int stat = -1;          // Index im Katalog s_cat
};

/// (Test 07.12.) Waffenkatalog: im Spiel aus den geladenen Werten, im Hauptmenue (dort sind keine Werte geladen) aus stats/weapons.json
struct WInfo
{
	std::string id, name;
	int sub = WSC_NUM_WEAPON_SUBCLASSES;
	const iIMDBaseShape *gun = nullptr, *mount = nullptr;
	bool designable = false;
	unsigned damage = 0, range = 0, pause = 0;
};
std::vector<WInfo> s_cat;

bool s_open = false;
bool s_menu = false;
std::shared_ptr<W_SCREEN> s_screen;
std::shared_ptr<W_FULLSCREENOVERLAY_CLICKFORM> s_root;
std::shared_ptr<W_EDITBOX> s_nameBox, s_filterBox;
std::vector<Btn> s_btns;
int s_lastW = 0, s_lastH = 0;

modweapvar::Def s_def;          // bearbeitete Variante (id leer = neu)
bool s_dirty = false;
int s_mode = 0;                 // rechte Liste: 0 = Wirkung, 1 = Modell
std::vector<Item> s_items;
std::string s_filter;
int s_listScroll = 0;
int s_varScroll = 0;
bool s_showBin = false;
std::string s_status;
bool s_statusBad = false;
std::string s_armed;            // zweiter Klick bestaetigt (Verwerfen, Loeschen)
float s_yaw = 210.f;
int s_hoverItem = -1;

void play(const char *file)
{
	if (resPresent("WAV", file))
	{
		const int id = audio_GetTrackID(file);
		if (id >= 0) { audio_PlayTrack(id); }
		return;
	}
	const std::string path = std::string("audio/mf/") + file;
	if (PHYSFS_exists(path.c_str())) { audio_PlayStream(path.c_str(), sound_GetUIVolume(), nullptr, nullptr); }
}

void setStatus(const std::string &t, bool bad = false)
{
	s_status = t;
	s_statusBad = bad;
}

void buildCatalog()
{
	s_cat.clear();
	if (!asWeaponStats.empty())
	{
		for (const WEAPON_STATS &w : asWeaponStats)
		{
			WInfo c;
			c.id = w.id.toStdString();
			const std::string n = getLocalizedStatsName(&w);
			c.name = n.empty() ? c.id : n;
			c.sub = static_cast<int>(w.weaponSubClass);
			c.gun = w.pIMD; c.mount = w.pMountGraphic; c.designable = w.designable;
			c.damage = w.base.damage; c.range = w.base.maxRange; c.pause = w.base.numRounds > 1 ? w.base.reloadTime : w.base.firePause;
			s_cat.push_back(c);
		}
		return;
	}
	auto j = parseJsonFile("stats/weapons.json");
	if (!j.has_value() || !j->is_object()) { return; }
	auto str = [](const nlohmann::json &e, const char *k) { auto it = e.find(k); return (it != e.end() && it->is_string()) ? it->get<std::string>() : std::string(); };
	auto num = [](const nlohmann::json &e, const char *k) { auto it = e.find(k); return (it != e.end() && it->is_number()) ? static_cast<unsigned>(std::max(0.0, it->get<double>())) : 0u; };
	for (auto it = j->begin(); it != j->end(); ++it)
	{
		const nlohmann::json &e = it.value();
		if (!e.is_object()) { continue; }
		WInfo c;
		c.id = it.key();
		c.name = str(e, "name");
		c.name.erase(std::remove(c.name.begin(), c.name.end(), '*'), c.name.end());
		if (c.name.empty()) { c.name = c.id; }
		WEAPON_SUBCLASS sc = WSC_NUM_WEAPON_SUBCLASSES;
		const std::string subs = str(e, "weaponSubClass");
		if (!subs.empty() && getWeaponSubClass(subs.c_str(), &sc)) { c.sub = static_cast<int>(sc); }
		const std::string m = str(e, "model"), mm = str(e, "mountModel");
		c.gun = m.empty() ? nullptr : modelGet(WzString::fromUtf8(m));
		c.mount = mm.empty() ? nullptr : modelGet(WzString::fromUtf8(mm));
		auto des = e.find("designable");
		c.designable = des != e.end() && ((des->is_number() && des->get<double>() != 0) || (des->is_boolean() && des->get<bool>()));
		c.damage = num(e, "damage"); c.range = num(e, "longRange");
		c.pause = num(e, "numRounds") > 1 ? num(e, "reloadTime") : num(e, "firePause");
		s_cat.push_back(c);
	}
}

const WInfo *weapon(const std::string &id)
{
	if (id.empty()) { return nullptr; }
	for (const WInfo &c : s_cat) { if (c.id == id) { return &c; } }
	return nullptr;
}

std::string weaponName(const WInfo *w) { return w == nullptr ? std::string() : w->name; }

bool isBeam(const WInfo *w) { return w != nullptr && w->sub == WSC_ENERGY; }

/// sichtbare Varianten (links), Nummer = skin
std::vector<unsigned> variantRows()
{
	std::vector<unsigned> out;
	for (unsigned sk = 1; sk <= modweapvar::count(); ++sk)
	{
		const modweapvar::Def *d = modweapvar::get(sk);
		if (d == nullptr || (d->deleted && !s_showBin)) { continue; }
		out.push_back(sk);
	}
	std::stable_sort(out.begin(), out.end(), [](unsigned a, unsigned b) {
		const modweapvar::Def *da = modweapvar::get(a), *db = modweapvar::get(b);
		if (da->deleted != db->deleted) { return !da->deleted; }
		return lower(da->name) < lower(db->name);
	});
	return out;
}

void rebuildItems()
{
	s_items.clear();
	const std::string f = lower(s_filter);
	struct C { int sub; std::string name, id; int idx; };
	std::vector<C> cand;
	std::map<std::string, int> nameCount;
	for (size_t i = 0; i < s_cat.size(); ++i)
	{
		const WInfo &w = s_cat[i];
		const std::string &id = w.id;
		if (id.compare(0, 5, "ZNULL") == 0) { continue; }
		if (s_mode == 0 && !w.designable) { continue; }                 // Wirkung: Waffen fuer Fahrzeuge
		if (w.gun == nullptr || w.gun->displayModel() == nullptr) { continue; }   // ohne Modell nicht waehlbar
		const std::string &name = w.name;
		if (!f.empty() && lower(name).find(f) == std::string::npos && lower(id).find(f) == std::string::npos) { continue; }
		cand.push_back({w.sub, name, id, static_cast<int>(i)});
		++nameCount[name];
	}
	std::sort(cand.begin(), cand.end(), [](const C &a, const C &b) {
		if (a.sub != b.sub) { return a.sub < b.sub; }
		if (a.name != b.name) { return lower(a.name) < lower(b.name); }
		return a.id < b.id;
	});
	int lastSub = -1;
	for (const C &c : cand)
	{
		if (c.sub != lastSub)
		{
			lastSub = c.sub;
			Item h;
			h.heading = true;
			const char *sn = c.sub >= 0 && c.sub < WSC_NUM_WEAPON_SUBCLASSES ? getWeaponSubClassDisplayName(static_cast<WEAPON_SUBCLASS>(c.sub), false) : nullptr;
			h.label = (sn != nullptr && sn[0] != '\0') ? std::string(sn) : std::string("Other");
			s_items.push_back(h);
		}
		Item it;
		it.label = nameCount[c.name] > 1 ? c.name + "  [" + c.id + "]" : c.name;
		it.stat = c.idx;
		s_items.push_back(it);
	}
	s_listScroll = std::clamp(s_listScroll, 0, std::max(0, static_cast<int>(s_items.size()) - LIST_ROWS));
}

void setMode(int m)
{
	if (m == s_mode) { return; }
	s_mode = m;
	s_listScroll = 0;
	rebuildItems();
	// gewaehlte Waffe in der Liste zeigen
	const std::string cur = m == 0 ? s_def.effect : s_def.model;
	for (size_t i = 0; i < s_items.size(); ++i)
	{
		if (!s_items[i].heading && s_cat[static_cast<size_t>(s_items[i].stat)].id == cur)
		{
			s_listScroll = std::clamp(static_cast<int>(i) - LIST_ROWS / 2, 0, std::max(0, static_cast<int>(s_items.size()) - LIST_ROWS));
			break;
		}
	}
}

/// zweiter Klick derselben Aktion? (sonst scharf machen und fragen)
bool confirm(const std::string &key, const std::string &question)
{
	if (s_armed == key) { s_armed.clear(); return true; }
	s_armed = key;
	setStatus(question, true);
	return false;
}

void syncName()
{
	if (s_nameBox)
	{
		const std::string n = s_nameBox->getString().toStdString();
		if (n != s_def.name) { s_def.name = n; s_dirty = true; }
	}
}

void loadDef(const modweapvar::Def &d)
{
	s_def = d;
	s_dirty = false;
	if (s_nameBox) { s_nameBox->setString(WzString::fromUtf8(s_def.name)); }
}

void newDef()
{
	modweapvar::Def d;
	d.name = "New weapon";
	loadDef(d);
	setMode(0);
	setStatus("New variant: choose its effect in the list on the right, then its model.");
}

void pickItem(int row)
{
	const int idx = s_listScroll + row;
	if (idx < 0 || idx >= static_cast<int>(s_items.size()) || s_items[static_cast<size_t>(idx)].heading) { return; }
	const WInfo &w = s_cat[static_cast<size_t>(s_items[static_cast<size_t>(idx)].stat)];
	const std::string id = w.id;
	syncName();
	if (s_mode == 0)
	{
		const bool autoName = s_def.name.empty() || s_def.name == "New weapon";
		s_def.effect = id;
		if (s_def.model.empty()) { s_def.model = id; }
		if (!isBeam(&w)) { s_def.beams = 1; }
		if (autoName && s_nameBox) { s_def.name = weaponName(&w) + " variant"; s_nameBox->setString(WzString::fromUtf8(s_def.name)); }
		setStatus("Effect: " + weaponName(&w) + " - now pick the model (button MODEL or the tab above the list).");
		setMode(1);
	}
	else
	{
		s_def.model = id;
		setStatus("Model: " + weaponName(&w) + ".");
	}
	s_dirty = true;
	play("mfclick_move.ogg");
}

void pickVariant(int row)
{
	const std::vector<unsigned> rows = variantRows();
	const int idx = s_varScroll + row;
	if (idx < 0 || idx >= static_cast<int>(rows.size())) { return; }
	const modweapvar::Def *d = modweapvar::get(rows[static_cast<size_t>(idx)]);
	if (d == nullptr || d->id == s_def.id) { return; }
	syncName();
	if (s_dirty && !confirm("load:" + d->id, "Unsaved changes - click again to discard them and open \"" + d->name + "\".")) { return; }
	loadDef(*d);
	setStatus(d->deleted ? "\"" + d->name + "\" is in the bin - Restore brings it back." : "Opened \"" + d->name + "\".");
	play("mfclick_move.ogg");
}

void doSave()
{
	syncName();
	std::string err;
	if (!modweapvar::save(s_def, err)) { setStatus(err, true); return; }
	s_dirty = false;
	setStatus(err.empty() ? "Saved. In the unit designer it is listed after the weapons (marked VAR)." : err);
	play("mfclick_move.ogg");
}

void doCopy()
{
	syncName();
	if (s_def.effect.empty()) { setStatus("Nothing to copy yet.", true); return; }
	s_def.id.clear();
	s_def.deleted = false;
	s_def.name += " copy";
	if (s_nameBox) { s_nameBox->setString(WzString::fromUtf8(s_def.name)); }
	s_dirty = true;
	setStatus("Copy - Save keeps it as a new variant; the original stays as it was saved.");
}

void doDelete()
{
	if (s_def.id.empty())
	{
		if (!s_dirty) { setStatus("Nothing saved to delete."); return; }
		if (!confirm("discard", "Discard this unsaved variant? Click Delete again.")) { return; }
		newDef();
		return;
	}
	const modweapvar::Def *known = modweapvar::get(static_cast<unsigned>(modweapvar::skinOf(s_def.id)));
	std::string err;
	if (known != nullptr && known->deleted)
	{
		if (!modweapvar::undelete(s_def.id, err)) { setStatus(err, true); return; }
		s_def.deleted = false;
		setStatus("Restored \"" + s_def.name + "\".");
		return;
	}
	if (!confirm("delete:" + s_def.id, "Delete \"" + s_def.name + "\"? Click Delete again - it goes to the bin (button Bin shows it).")) { return; }
	if (!modweapvar::remove(s_def.id, err)) { setStatus(err, true); return; }
	setStatus("Deleted - restore it via Bin.");
	newDef();
}

void requestBack()
{
	syncName();
	if (s_dirty && !confirm("back", "Unsaved changes - click Back again to discard them.")) { return; }
	close();
}

void changeBeams(int d)
{
	if (!isBeam(weapon(s_def.effect))) { setStatus("Beams only apply to beam weapons (lasers and other energy weapons) as the effect.", true); return; }
	const int n = std::clamp(s_def.beams + d, 1, modweapvar::MAX_BEAMS);
	if (n == s_def.beams) { return; }
	s_def.beams = n;
	s_dirty = true;
	setStatus(std::to_string(n) + (n == 1 ? " beam" : " beams") + " per shot (the damage stays that of the weapon - more beams split it).");
}

/// (Wunsch 07.12. 17:47 "genauso wie man in der Hull Forge die Groesse des Rumpfes aendern kann, soll man auch die Waffen so anpassen
/// koennen"): Groesse in 10-%-Schritten (auf 5 % gerundet, wie der Antrieb in der Hull Forge), Form je Achse
std::string pct(float v)
{
	return std::to_string(static_cast<int>(std::lround(v * 100.f))) + "%";
}

void changeSize(float f)
{
	const float n = std::clamp(std::round(s_def.size * f * 20.f) / 20.f, modweapvar::MIN_SIZE, modweapvar::MAX_SIZE);
	if (n == s_def.size) { return; }
	s_def.size = n;
	s_dirty = true;
	setStatus("Size " + pct(n) + " - the whole weapon incl. mount and muzzles (stats stay those of the effect).");
}

void changeStretch(int axis, float f)
{
	static const char *const names[3] = {"Width", "Height", "Length"};
	float &v = s_def.stretch[axis];
	const float n = std::clamp(std::round(v * f * 20.f) / 20.f, modweapvar::MIN_STRETCH, modweapvar::MAX_STRETCH);
	if (n == v) { return; }
	v = n;
	s_dirty = true;
	setStatus(std::string(names[axis]) + " " + pct(n) + " - mount and barrel, aiming stays exact.");
}

// ---------------------------------------------------------------- Zeichnen
void frame(int x, int y, int w, int h)
{
	RenderWindowFrame(FRAME_NORMAL, static_cast<uint32_t>(std::max(0, x)), static_cast<uint32_t>(std::max(0, y)), static_cast<uint32_t>(std::max(1, w)), static_cast<uint32_t>(std::max(1, h)));
}

void groupFrame(const Ctx &c, float x, float y, float w, float h, const std::string &title)
{
	frame(c.X(x), c.Y(y), c.L(w), c.L(h));
	text(title, c.X(x + 6), c.Y(y + 4), pal_RGBA(255, 214, 110, 255), TK_HEAD, c.S);
}

void listFrame(int x, int y, int w, int h)
{
	pie_UniTransBoxFill(x, y, x + w, y + h, pal_RGBA(0, 6, 20, 210));
	iV_Box(x, y, x + w - 1, y + h - 1, WZCOL_FORM_LIGHT);
}

bool project(const glm::mat4 &m, const glm::vec3 &p, Vector2i &out)
{
	const glm::mat4 mm = pie_UIPerspectiveGet() * m * glm::translate(glm::mat4(1.f), p);
	const Vector3i zero(0, 0, 0);
	return pie_RotateProjectWithPerspective(&zero, mm, &out) > 0 && out.x != LONG_WAY;
}

float pxPerUnit()
{
	const glm::mat4 &proj = pie_UIPerspectiveGet();
	auto ndcX = [&](float wx) { const glm::vec4 cc = proj * glm::vec4(wx, 0.f, DEPTH, 1.f); return cc.x / cc.w; };
	return std::max(1e-4f, std::abs(ndcX(100.f) - ndcX(0.f)) * 0.5f * static_cast<float>(pie_GetVideoBufferWidth()) / 100.f);
}

PIELIGHT beamColour(const WInfo *w)
{
	if (w == nullptr) { return pal_RGBA(255, 80, 60, 255); }
	const std::string id = lower(w->id);
	if (id.find("pulse") != std::string::npos || id.find("blue") != std::string::npos) { return pal_RGBA(90, 170, 255, 255); }
	if (id.find("heavy") != std::string::npos) { return pal_RGBA(255, 170, 60, 255); }
	return pal_RGBA(255, 70, 60, 255);
}

/// Vorschau: Halterung + Waffe des Modells, drehend, mit Muendungen und den Strahlen
void drawPreview(const Ctx &c)
{
	const int bx = c.X(PREV_X), by = c.Y(PREV_Y), bw = c.L(PREV_W), bh = c.L(PREV_H);
	pie_UniTransBoxFill(bx, by, bx + bw, by + bh, pal_RGBA(0, 4, 14, 160));
	const WInfo *mdl = weapon(s_def.model);
	const WInfo *eff = weapon(s_def.effect);
	if (mdl == nullptr || mdl->gun == nullptr || mdl->gun->displayModel() == nullptr)
	{
		const std::string t = s_def.effect.empty() ? "Choose an effect on the right" : "Choose a model on the right";
		text(t, bx + (bw - textW(t, TK_ROW, c.S)) / 2, by + bh / 2 - c.L(6), pal_RGBA(150, 180, 210, 220), TK_ROW, c.S);
		return;
	}
	const iIMDShape *gun = mdl->gun->displayModel();
	const iIMDShape *mount = mdl->mount != nullptr ? mdl->mount->displayModel() : nullptr;
	// (10.12.) Groesse und Form wie im Spiel (component.cpp): Groesse ueber alles, Form auf Halterung und Rohr
	const glm::vec3 st(s_def.stretch[0], s_def.stretch[1], s_def.stretch[2]);
	const glm::mat4 stM = glm::scale(glm::mat4(1.f), st);
	glm::vec3 gunOff(0.f);
	if (mount != nullptr && !mount->connectors.empty()) { gunOff = glm::vec3(mount->connectors[0].xzy()) * st; }
	// Ausdehnung beider Teile
	float lo = 0.f, hi = 8.f, ext = 8.f;
	auto acc = [&](const iIMDShape *s, const glm::vec3 &o) {
		if (s == nullptr) { return; }
		lo = std::min(lo, static_cast<float>(s->min.y) + o.y);
		hi = std::max(hi, static_cast<float>(s->max.y) + o.y);
		ext = std::max({ext, std::abs(static_cast<float>(s->min.x) + o.x), std::abs(static_cast<float>(s->max.x) + o.x),
		                std::abs(static_cast<float>(s->min.z) + o.z), std::abs(static_cast<float>(s->max.z) + o.z)});
	};
	acc(mount, glm::vec3(0.f));
	acc(gun, gunOff);
	const float radius = std::max(ext, (hi - lo) * 0.75f);
	// die Groesse soll sichtbar sein: eingepasst wird die 100-%-Fassung, erst ab dem 1,6-Fachen schrumpft die Ansicht mit
	const float grow = s_def.size * std::max({st.x, st.y, st.z});
	const float sc = 0.40f * static_cast<float>(std::min(bw, bh)) / (pxPerUnit() * radius * std::max(1.f, grow / 1.6f)) * s_def.size;
	pie_SetGeometricOffset(bx + bw / 2, by + bh / 2 + c.L(10));
	const glm::mat4 base = glm::translate(glm::mat4(1.f), glm::vec3(0.f, 0.f, DEPTH))
	                       * glm::rotate(glm::mat4(1.f), glm::radians(-20.f), glm::vec3(1.f, 0.f, 0.f))
	                       * glm::rotate(glm::mat4(1.f), glm::radians(s_yaw), glm::vec3(0.f, 1.f, 0.f))
	                       * glm::scale(glm::mat4(1.f), glm::vec3(sc))
	                       * glm::translate(glm::mat4(1.f), glm::vec3(0.f, -(hi + lo) * 0.5f, 0.f));
	if (mount != nullptr) { pie_Draw3DShape(mount, 0, 0, WZCOL_WHITE, pie_BUTTON, 0, base * stM, glm::mat4(1.f)); }
	const glm::mat4 gm = base * glm::translate(glm::mat4(1.f), gunOff);
	pie_Draw3DShape(gun, 0, 0, WZCOL_WHITE, pie_BUTTON, 0, gm * stM, glm::mat4(1.f));
	// Muendungen und Strahlen (wie im Spiel: aus den Muendungen des Modells, sonst nebeneinander)
	const int nM = static_cast<int>(gun->connectors.size());
	const bool beam = isBeam(eff);
	const int nB = beam ? std::clamp(s_def.beams, 1, modweapvar::MAX_BEAMS) : 1;
	const PIELIGHT bc = beam ? beamColour(eff) : pal_RGBA(255, 230, 120, 230);
	const float spacing = nB > 1 ? std::min(6.f, 30.f / static_cast<float>(nB - 1)) : 0.f;
	for (int k = 0; k < nB; ++k)
	{
		glm::vec3 m(0.f, 0.f, 0.f);
		if (nM > 0) { m = glm::vec3(gun->connectors[static_cast<size_t>(k % nM)].xzy()) * st; }
		if (nM <= 1 && nB > 1) { m.x += (static_cast<float>(k) - static_cast<float>(nB - 1) * 0.5f) * spacing; }
		const glm::vec3 tip = m + glm::vec3(0.f, 0.f, -radius * (beam ? 1.6f : 0.7f));
		Vector2i a, b;
		if (project(gm, m, a) && project(gm, tip, b))
		{
			if (beam)
			{
				iV_Line(a.x, a.y, b.x, b.y, bc);
				iV_Line(a.x + 1, a.y, b.x + 1, b.y, pal_RGBA(255, 220, 200, 200));
			}
			else if (k == 0) { iV_Line(a.x, a.y, b.x, b.y, bc); }
			pie_UniTransBoxFill(a.x - 2, a.y - 2, a.x + 3, a.y + 3, pal_RGBA(120, 240, 255, 255));
		}
	}
	for (int k = nB; k < nM; ++k)   // weitere Muendungen ohne Strahl
	{
		Vector2i a;
		if (project(gm, glm::vec3(gun->connectors[static_cast<size_t>(k)].xzy()) * st, a)) { pie_UniTransBoxFill(a.x - 1, a.y - 1, a.x + 2, a.y + 2, pal_RGBA(80, 160, 190, 200)); }
	}
	pie_SetGeometricOffset(static_cast<int>(screenWidth) / 2, static_cast<int>(screenHeight) / 2);
	const std::string info = std::to_string(nM) + (nM == 1 ? " muzzle" : " muzzles") + (mount != nullptr ? "  -  with mount" : "  -  no mount");
	text(info, bx + c.L(6), by + bh - c.L(14), pal_RGBA(150, 195, 225, 230), TK_SMALL, c.S);
}

std::string effectLine(const WInfo *w)
{
	if (w == nullptr) { return "(not chosen)"; }
	char buf[160];
	if (w->pause > 0) { snprintf(buf, sizeof(buf), "dmg %u   range %.1f   every %.1fs", w->damage, static_cast<double>(w->range) / 128.0, static_cast<double>(w->pause) / 1000.0); }
	else { snprintf(buf, sizeof(buf), "dmg %u   range %.1f", w->damage, static_cast<double>(w->range) / 128.0); }
	return buf;
}

void drawScreen(WIDGET *, UDWORD, UDWORD)
{
	const Ctx c = ctx();
	const float S = c.S;
	pie_BoxFill(0, 0, static_cast<int>(screenWidth), static_cast<int>(screenHeight), pal_RGBA(4, 8, 18, 255));
	text("WEAPON FORGE", c.X(6), c.Y(6), pal_RGBA(120, 230, 255, 255), TK_HEAD, S);
	text("Effect of one weapon, look of another - e.g. a rocket battery that fires lasers", c.X(118), c.Y(8), pal_RGBA(160, 190, 220, 230), TK_SMALL, S);

	// ---- links: Varianten
	groupFrame(c, VAR_X, VAR_Y - 4, VAR_W, 410, s_showBin ? "VARIANTS + BIN" : "VARIANTS");
	listFrame(c.X(VAR_X + 2), c.Y(VAR_Y + 16), c.L(VAR_W - 4), c.L(VAR_ROWS * ROW_H + 2));
	{
		const std::vector<unsigned> rows = variantRows();
		s_varScroll = std::clamp(s_varScroll, 0, std::max(0, static_cast<int>(rows.size()) - VAR_ROWS));
		if (rows.empty()) { text("(none yet)", c.X(VAR_X + 8), c.Y(VAR_Y + 21), pal_RGBA(130, 150, 175, 220), TK_ROW, S); }
		for (int i = 0; i < VAR_ROWS; ++i)
		{
			const int idx = s_varScroll + i;
			if (idx >= static_cast<int>(rows.size())) { break; }
			const modweapvar::Def *d = modweapvar::get(rows[static_cast<size_t>(idx)]);
			const int ry = c.Y(VAR_Y + 17 + i * ROW_H);
			if (d->id == s_def.id && !s_def.id.empty()) { pie_UniTransBoxFill(c.X(VAR_X + 3), ry, c.X(VAR_X + VAR_W - 3), ry + c.L(ROW_H) - 1, pal_RGBA(40, 110, 190, 170)); }
			const PIELIGHT col = d->deleted ? pal_RGBA(130, 130, 140, 220) : (weapon(d->effect) == nullptr ? pal_RGBA(230, 140, 120, 230) : WZCOL_TEXT_BRIGHT);
			std::string tail;
			if (d->beams > 1) { tail = "x" + std::to_string(d->beams); }
			if (d->size != 1.f) { tail += (tail.empty() ? "" : " ") + pct(d->size); }
			if (d->deleted) { tail = "bin"; }
			const int tw = textW(tail, TK_SMALL, S);
			text(fitW(d->name, c.L(VAR_W - 14) - tw - c.L(4), TK_ROW, S), c.X(VAR_X + 7), ry + c.L(2), col, TK_ROW, S);
			if (!tail.empty()) { text(tail, c.X(VAR_X + VAR_W - 7) - tw, ry + c.L(3), pal_RGBA(150, 210, 255, 230), TK_SMALL, S); }
		}
	}

	// ---- Mitte: Vorschau und Werte
	groupFrame(c, 168, 22, 300, 226, "PREVIEW");
	drawPreview(c);
	groupFrame(c, 168, 252, 300, 206, s_def.id.empty() ? "NEW VARIANT" : (s_dirty ? "VARIANT (changed)" : "VARIANT"));
	const WInfo *eff = weapon(s_def.effect), *mdl = weapon(s_def.model);
	text("EFFECT  - stats, projectile, damage, research", c.X(174), c.Y(298), pal_RGBA(255, 200, 120, 255), TK_SMALL, S);
	text("MODEL  - only the look (mount, barrel, muzzles)", c.X(174), c.Y(344), pal_RGBA(255, 200, 120, 255), TK_SMALL, S);
	text("BEAMS", c.X(174), c.Y(392), pal_RGBA(255, 200, 120, 255), TK_SMALL, S);
	{
		const std::string n = std::to_string(std::clamp(s_def.beams, 1, modweapvar::MAX_BEAMS));
		const bool beam = isBeam(eff);
		text(n, c.X(240) - textW(n, TK_ROW, S) / 2, c.Y(390), beam ? WZCOL_TEXT_BRIGHT : pal_RGBA(110, 120, 135, 220), TK_ROW, S);
		text("SIZE", c.X(282), c.Y(392), pal_RGBA(255, 200, 120, 255), TK_SMALL, S);
		const std::string sz = pct(s_def.size);
		text(sz, c.X(350) - textW(sz, TK_SMALL, S) / 2, c.Y(392), s_def.size != 1.f ? WZCOL_TEXT_BRIGHT : pal_RGBA(150, 180, 210, 220), TK_SMALL, S);
		static const char *const lbl[3] = {"L", "W", "H"};
		const int order[3] = {2, 0, 1};
		for (int k = 0; k < 3; ++k)
		{
			const int ax = order[k];
			const int x0 = 186 + 96 * k;
			text(lbl[k], c.X(x0 - 11), c.Y(414), pal_RGBA(255, 200, 120, 255), TK_SMALL, S);
			const std::string v = pct(s_def.stretch[ax]);
			text(v, c.X(x0 + 38) - textW(v, TK_SMALL, S) / 2, c.Y(414), s_def.stretch[ax] != 1.f ? WZCOL_TEXT_BRIGHT : pal_RGBA(150, 180, 210, 220), TK_SMALL, S);
		}
	}
	(void)mdl;

	// ---- rechts: Waffenliste
	groupFrame(c, 468, 22, 170, 436, "");
	listFrame(c.X(LIST_X), c.Y(LIST_Y), c.L(LIST_W), c.L(LIST_ROWS * ROW_H + 2));
	s_hoverItem = -1;
	{
		const int mx = mouseX(), my = mouseY();
		const std::string cur = s_mode == 0 ? s_def.effect : s_def.model;
		for (int i = 0; i < LIST_ROWS; ++i)
		{
			const int idx = s_listScroll + i;
			if (idx >= static_cast<int>(s_items.size())) { break; }
			const Item &it = s_items[static_cast<size_t>(idx)];
			const int ry = c.Y(LIST_Y + 1 + i * ROW_H);
			if (it.heading)
			{
				pie_UniTransBoxFill(c.X(LIST_X + 1), ry, c.X(LIST_X + LIST_W - 1), ry + c.L(ROW_H) - 1, pal_RGBA(30, 50, 80, 200));
				text(fitW(it.label, c.L(LIST_W - 8), TK_SMALL, S), c.X(LIST_X + 4), ry + c.L(3), pal_RGBA(255, 214, 110, 255), TK_SMALL, S);
				continue;
			}
			const bool sel = s_cat[static_cast<size_t>(it.stat)].id == cur;
			if (sel) { pie_UniTransBoxFill(c.X(LIST_X + 1), ry, c.X(LIST_X + LIST_W - 1), ry + c.L(ROW_H) - 1, pal_RGBA(40, 110, 190, 170)); }
			if (mx >= c.X(LIST_X) && mx < c.X(LIST_X + LIST_W) && my >= ry && my < ry + c.L(ROW_H)) { s_hoverItem = it.stat; }
			text(fitW(it.label, c.L(LIST_W - 10), TK_ROW, S), c.X(LIST_X + 6), ry + c.L(2), WZCOL_TEXT_BRIGHT, TK_ROW, S);
		}
		if (s_items.empty()) { text(s_cat.empty() ? "(weapon data not loaded)" : "(nothing matches)", c.X(LIST_X + 6), c.Y(LIST_Y + 4), pal_RGBA(130, 150, 175, 220), TK_ROW, S); }
	}

	// ---- Statuszeile
	std::string st = s_status;
	if (s_hoverItem >= 0 && static_cast<size_t>(s_hoverItem) < s_cat.size())
	{
		const WInfo &w = s_cat[static_cast<size_t>(s_hoverItem)];
		st = w.name + "  [" + w.id + "]   " + effectLine(&w);
	}
	text(fitW(st, c.L(630), TK_ROW, S), c.X(6), c.Y(463), s_statusBad && s_hoverItem < 0 ? pal_RGBA(255, 170, 140, 255) : pal_RGBA(190, 215, 240, 255), TK_ROW, S);
}

/// Knopf mit Wort (WZ-HD-Stil)
void btnDisplay(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	const W_BUTTON *b = static_cast<const W_BUTTON *>(psWidget);
	const size_t k = psWidget->UserData;
	if (k >= s_btns.size()) { return; }
	const Btn &bt = s_btns[k];
	const int x0 = static_cast<int>(xOffset) + psWidget->x(), y0 = static_cast<int>(yOffset) + psWidget->y(), w = psWidget->width(), h = psWidget->height();
	const bool active = bt.active ? bt.active() : false;
	const bool en = bt.enabled ? bt.enabled() : true;
	const bool hl = (b->getState() & WBUT_HIGHLIGHT) != 0;
	const bool down = (b->getState() & WBUT_DOWN) != 0;
	modwzhd::textButton(x0, y0, w, h, std::string(), active, hl && en, down && en);
	const float S = ctx().S;
	const TextKind tk = textW(bt.label, TK_ROW, S) > w - 4 ? TK_SMALL : TK_ROW;
	WzText &t = cachedText(fitW(bt.label, w - 4, tk, S), fontFor(tk, S));
	const PIELIGHT tc = !en ? pal_RGBA(110, 118, 135, 255) : (hl || active) ? pal_RGBA(255, 255, 255, 255) : pal_RGBA(196, 202, 238, 255);
	t.render(static_cast<float>(x0 + std::max(1, (w - t.width()) / 2)), static_cast<float>(y0 + (h - t.lineSize()) / 2 - t.aboveBase() + (down ? 1 : 0)), tc);
}

/// Feld "Wirkung"/"Modell": Waffenname und Werte, Klick waehlt die Liste rechts
void fieldDisplay(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	const W_BUTTON *b = static_cast<const W_BUTTON *>(psWidget);
	const int which = static_cast<int>(psWidget->UserData >> 16);
	const int x0 = static_cast<int>(xOffset) + psWidget->x(), y0 = static_cast<int>(yOffset) + psWidget->y(), w = psWidget->width(), h = psWidget->height();
	const bool hl = (b->getState() & WBUT_HIGHLIGHT) != 0;
	const bool on = s_mode == which;
	pie_UniTransBoxFill(x0, y0, x0 + w, y0 + h, on ? pal_RGBA(20, 60, 110, 220) : pal_RGBA(0, 10, 28, 210));
	iV_Box(x0, y0, x0 + w - 1, y0 + h - 1, on ? pal_RGBA(255, 210, 70, 255) : hl ? WZCOL_FORM_HILITE : WZCOL_FORM_LIGHT);
	const float S = ctx().S;
	const WInfo *wp = weapon(which == 0 ? s_def.effect : s_def.model);
	const std::string l1 = wp != nullptr ? weaponName(wp) : std::string(which == 0 ? "(choose an effect)" : "(choose a model)");
	std::string l2;
	if (wp != nullptr)
	{
		if (which == 0)
		{
			const char *sn = wp->sub < WSC_NUM_WEAPON_SUBCLASSES ? getWeaponSubClassDisplayName(static_cast<WEAPON_SUBCLASS>(wp->sub), false) : "";
			l2 = std::string(sn != nullptr ? sn : "") + "   " + effectLine(wp);
		}
		else
		{
			const iIMDShape *g = wp->gun != nullptr ? wp->gun->displayModel() : nullptr;
			const size_t nm = g != nullptr ? g->connectors.size() : 0;
			l2 = std::to_string(nm) + (nm == 1 ? " muzzle" : " muzzles") + "   [" + wp->id + "]";
		}
	}
	text(fitW(l1, w - 8, TK_ROW, S), x0 + 4, y0 + std::max(1, h / 2 - static_cast<int>(13 * S)), wp != nullptr ? WZCOL_TEXT_BRIGHT : pal_RGBA(150, 170, 195, 230), TK_ROW, S);
	if (!l2.empty()) { text(fitW(l2, w - 8, TK_SMALL, S), x0 + 4, y0 + h / 2 + 1, pal_RGBA(160, 195, 225, 230), TK_SMALL, S); }
}

void hotDisplay(WIDGET *psWidget, UDWORD xOffset, UDWORD yOffset)
{
	const W_BUTTON *b = static_cast<const W_BUTTON *>(psWidget);
	const int x0 = static_cast<int>(xOffset) + psWidget->x(), y0 = static_cast<int>(yOffset) + psWidget->y();
	const int x1 = x0 + psWidget->width() - 1, y1 = y0 + psWidget->height() - 1;
	if ((b->getState() & WBUT_HIGHLIGHT) != 0) { iV_Box(x0, y0, x1, y1, WZCOL_FORM_HILITE); }
	if ((b->getState() & WBUT_DOWN) != 0) { pie_UniTransBoxFill(x0, y0, x1, y1, pal_RGBA(255, 255, 255, 50)); }
}

// ---------------------------------------------------------------- Aufbau
std::shared_ptr<W_BUTTON> addBtn(float x, float y, float w, float h, const std::string &label, const char *tip, std::function<void()> onClick,
                                 std::function<bool()> active = nullptr, WIDGET_DISPLAY display = nullptr, std::function<bool()> enabled = nullptr)
{
	Btn b;
	b.x = x; b.y = y; b.w = w; b.h = h; b.label = label; b.active = std::move(active); b.enabled = std::move(enabled);
	b.widget = std::make_shared<W_BUTTON>();
	s_root->attach(b.widget);
	b.widget->displayFunction = display != nullptr ? display : btnDisplay;
	b.widget->UserData = static_cast<UDWORD>(s_btns.size());
	if (tip != nullptr) { b.widget->setTip(tip); }
	b.widget->addOnClickHandler([onClick](W_BUTTON &) {
		widgScheduleTask([onClick]() {
			// eine scharfe Rueckfrage gilt nur fuer den naechsten Klick: jede andere Aktion hebt sie auf
			const std::string before = s_armed;
			onClick();
			if (!before.empty() && s_armed == before) { s_armed.clear(); }
		});
	});
	s_btns.push_back(b);
	return b.widget;
}

void layout()
{
	if (!s_root) { return; }
	const Ctx c = ctx();
	for (Btn &b : s_btns) { b.widget->setGeometry(c.X(b.x), c.Y(b.y), std::max(1, c.L(b.w)), std::max(1, c.L(b.h))); }
	if (s_nameBox) { s_nameBox->setGeometry(c.X(174), c.Y(272), c.L(288), c.L(18)); }
	if (s_filterBox) { s_filterBox->setGeometry(c.X(LIST_X), c.Y(48), c.L(LIST_W), c.L(18)); }
	s_lastW = static_cast<int>(screenWidth);
	s_lastH = static_cast<int>(screenHeight);
}

void buildScreen(const std::shared_ptr<W_SCREEN> &below)
{
	auto screen = W_SCREEN::make();
	screen->psForm->hide();
	auto root = W_FULLSCREENOVERLAY_CLICKFORM::make();
	root->backgroundColor = pal_RGBA(0, 0, 0, 0);
	root->displayFunction = drawScreen;
	root->onClickedFunc = []() {};
	root->onCancelPressed = []() { widgScheduleTask([]() { requestBack(); }); };
	screen->psForm->attach(root);
	s_root = root;
	s_btns.clear();

	// links: Varianten
	for (int i = 0; i < VAR_ROWS; ++i)
	{
		auto b = addBtn(VAR_X + 3, VAR_Y + 17 + i * ROW_H, VAR_W - 6, ROW_H, "var:" + std::to_string(i), "Open this variant", [i]() { pickVariant(i); }, nullptr, hotDisplay);
		(void)b;
	}
	addBtn(VAR_X + 2, 432, 50, 20, "New", "New variant", []() {
		syncName();
		if (s_dirty && !confirm("new", "Unsaved changes - click New again to discard them.")) { return; }
		newDef();
	});
	addBtn(VAR_X + 55, 432, 50, 20, "Copy", "Copy this variant (Save keeps the copy as a new one)", []() { doCopy(); });
	addBtn(VAR_X + 108, 432, 50, 20, "Bin", "Show deleted variants (to restore them)", []() { s_showBin = !s_showBin; s_varScroll = 0; }, []() { return s_showBin; });

	// Mitte: Felder
	auto fe = addBtn(174, 308, 288, 30, "", "Effect: the weapon whose stats, projectile, damage and research this variant uses - click, then pick in the list",
	                 []() { setMode(0); }, nullptr, fieldDisplay);
	fe->UserData |= (0u << 16);
	auto fm = addBtn(174, 354, 288, 30, "", "Model: the weapon whose look (mount, barrel, muzzles) this variant shows - click, then pick in the list",
	                 []() { setMode(1); }, nullptr, fieldDisplay);
	fm->UserData |= (1u << 16);
	addBtn(212, 387, 18, 16, "-", "Fewer beams (beam weapons as effect: per shot, from the model's muzzles)", []() { changeBeams(-1); }, nullptr, nullptr, []() { return isBeam(weapon(s_def.effect)) && s_def.beams > 1; });
	addBtn(250, 387, 18, 16, "+", "More beams (beam weapons as effect: per shot, from the model's muzzles)", []() { changeBeams(1); }, nullptr, nullptr, []() { return isBeam(weapon(s_def.effect)) && s_def.beams < modweapvar::MAX_BEAMS; });
	addBtn(312, 387, 18, 16, "-", "Smaller weapon (like the hull size)", []() { changeSize(1.f / 1.1f); }, nullptr, nullptr, []() { return s_def.size > modweapvar::MIN_SIZE; });
	addBtn(370, 387, 18, 16, "+", "Bigger weapon (like the hull size)", []() { changeSize(1.1f); }, nullptr, nullptr, []() { return s_def.size < modweapvar::MAX_SIZE; });
	addBtn(396, 387, 66, 16, "Reset", "Size and form back to 100%", []() {
		if (s_def.size == 1.f && s_def.stretch[0] == 1.f && s_def.stretch[1] == 1.f && s_def.stretch[2] == 1.f) { return; }
		s_def.size = 1.f; s_def.stretch[0] = s_def.stretch[1] = s_def.stretch[2] = 1.f; s_dirty = true; setStatus("Size and form 100%.");
	});
	{
		static const char *const tipsLess[3] = {"Narrower", "Flatter", "Shorter barrel and mount"};
		static const char *const tipsMore[3] = {"Wider", "Taller", "Longer barrel and mount"};
		const int order[3] = {2, 0, 1};   // Laenge, Breite, Hoehe
		for (int k = 0; k < 3; ++k)
		{
			const int ax = order[k];
			const float x0 = 186.f + 96.f * static_cast<float>(k);
			addBtn(x0, 409, 18, 16, "-", tipsLess[ax], [ax]() { changeStretch(ax, 1.f / 1.1f); }, nullptr, nullptr, [ax]() { return s_def.stretch[ax] > modweapvar::MIN_STRETCH; });
			addBtn(x0 + 58, 409, 18, 16, "+", tipsMore[ax], [ax]() { changeStretch(ax, 1.1f); }, nullptr, nullptr, [ax]() { return s_def.stretch[ax] < modweapvar::MAX_STRETCH; });
		}
	}
	addBtn(174, 430, 90, 22, "Save", "Save this variant (then it is in the unit designer's weapon list)", []() { doSave(); });
	addBtn(268, 430, 90, 22, "Delete", "Delete this variant (asks first; restore via Bin) - in the bin: Restore", []() { doDelete(); });
	addBtn(372, 430, 90, 22, "Back", "Back to the hull forge [Esc]", []() { requestBack(); });

	// rechts: Liste
	addBtn(LIST_X, 26, 80, 18, "Effect", "List of weapons for the effect", []() { setMode(0); }, []() { return s_mode == 0; });
	addBtn(LIST_X + 84, 26, 80, 18, "Model", "List of weapons for the model", []() { setMode(1); }, []() { return s_mode == 1; });
	for (int i = 0; i < LIST_ROWS; ++i)
	{
		addBtn(LIST_X + 1, LIST_Y + 1 + i * ROW_H, LIST_W - 2, ROW_H, "item", nullptr, [i]() { pickItem(i); }, nullptr, hotDisplay);
	}
	addBtn(LIST_X, 432, 80, 20, "Up", "Scroll up", []() { s_listScroll = std::max(0, s_listScroll - LIST_ROWS + 2); });
	addBtn(LIST_X + 84, 432, 80, 20, "Down", "Scroll down", []() {
		s_listScroll = std::min(std::max(0, static_cast<int>(s_items.size()) - LIST_ROWS), s_listScroll + LIST_ROWS - 2);
	});

	s_nameBox = std::make_shared<W_EDITBOX>();
	root->attach(s_nameBox);
	s_nameBox->setBoxColours(WZCOL_FORM_LIGHT, WZCOL_FORM_HILITE, WZCOL_FORM_BACKGROUND);
	s_nameBox->setPlaceholder(WzString::fromUtf8("Variant name"));
	s_nameBox->setMaxStringSize(40);
	s_nameBox->setString(WzString::fromUtf8(s_def.name));
	s_nameBox->setTip("Name of the variant (shown in the unit designer)");
	s_nameBox->setOnEditingStoppedHandler([](W_EDITBOX &) { syncName(); });

	s_filterBox = std::make_shared<W_EDITBOX>();
	root->attach(s_filterBox);
	s_filterBox->setBoxColours(WZCOL_FORM_LIGHT, WZCOL_FORM_HILITE, WZCOL_FORM_BACKGROUND);
	s_filterBox->setPlaceholder(WzString::fromUtf8("Search weapons"));
	s_filterBox->setMaxStringSize(30);
	s_filterBox->setString(WzString::fromUtf8(s_filter));
	s_filterBox->setTip("Filter the list by name or ID");

	widgRegisterOverlayScreenOnTopOfScreen(screen, below);
	s_screen = screen;
	layout();
}

} // namespace

bool isOpen()
{
	return s_open;
}

bool open(const std::shared_ptr<W_SCREEN> &below, bool inMenu)
{
	if (s_open) { return true; }
	s_menu = inMenu;
	modweapvar::refresh();
	buildCatalog();
	if (s_def.effect.empty() && s_def.name.empty()) { s_def.name = "New weapon"; }
	buildScreen(below);
	s_open = true;
	s_armed.clear();
	rebuildItems();
	setStatus(s_def.effect.empty() ? "New variant: choose its effect in the list on the right, then its model." : "Weapon variants: effect + model + beams.");
	return true;
}

void close()
{
	if (!s_open) { return; }
	s_open = false;
	if (s_screen) { widgRemoveOverlayScreen(s_screen); }
	s_screen = nullptr;
	s_root = nullptr;
	s_nameBox = nullptr;
	s_filterBox = nullptr;
	s_btns.clear();
	s_texts.clear();
}

void tick()
{
	if (!s_open || !s_root) { return; }
	if (static_cast<int>(screenWidth) != s_lastW || static_cast<int>(screenHeight) != s_lastH) { layout(); s_texts.clear(); }
	s_yaw = std::fmod(s_yaw + 0.4f, 360.f);
	if (s_filterBox)
	{
		const std::string f = s_filterBox->getString().toStdString();
		if (f != s_filter) { s_filter = f; s_listScroll = 0; rebuildItems(); }
	}
	const Vector2i wheel = getMouseWheelSpeed();
	if (wheel.y != 0)
	{
		const Ctx c = ctx();
		const int mx = mouseX(), my = mouseY();
		const int dir = wheel.y > 0 ? -2 : 2;
		if (mx >= c.X(LIST_X) && mx <= c.X(LIST_X + LIST_W) && my >= c.Y(LIST_Y) && my <= c.Y(LIST_Y + LIST_ROWS * ROW_H))
		{
			s_listScroll = std::clamp(s_listScroll + dir, 0, std::max(0, static_cast<int>(s_items.size()) - LIST_ROWS));
		}
		else if (mx >= c.X(VAR_X) && mx <= c.X(VAR_X + VAR_W) && my >= c.Y(VAR_Y) && my <= c.Y(VAR_Y + 16 + VAR_ROWS * ROW_H))
		{
			s_varScroll = std::max(0, s_varScroll + dir / 2);
		}
	}
}

void shutdown()
{
	close();
	s_items.clear();
}

}
