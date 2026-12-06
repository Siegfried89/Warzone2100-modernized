// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Forschungsfenster auf der Eroberungskarte (siehe modcqresearch.h)
#include "modcqresearch.h"

#include "lib/framework/frame.h"
#include "lib/framework/input.h"
#include "lib/ivis_opengl/pieblitfunc.h"
#include "lib/ivis_opengl/textdraw.h"

#include "../modcqunits.h"

#include <algorithm>
#include <string>
#include <vector>

namespace modcqresearch
{
namespace
{
bool s_open = false;
int s_topScroll = 0;    // erste sichtbare Zeile der Themenliste
int s_unitScroll = 0;   // erste sichtbare Zeile der Einheitenliste
std::string s_msg;
bool s_armed = false;    // erst ein Druck im offenen Fenster zaehlt (das Loslassen des Knopfs, der es geoeffnet hat, nicht)

PIELIGHT rgba(int r, int g, int b, int a)
{
	PIELIGHT p;
	p.byte.r = static_cast<uint8_t>(r); p.byte.g = static_cast<uint8_t>(g); p.byte.b = static_cast<uint8_t>(b); p.byte.a = static_cast<uint8_t>(std::clamp(a, 0, 255));
	return p;
}

// Texte: je Bild in derselben Reihenfolge angefordert -> jeder Platz behaelt seinen WzText (setText nur bei Aenderung)
struct Line { WzText t; std::string s; iV_fonts f = font_regular; };
std::vector<Line> s_lines;
size_t s_lineIdx = 0;
WzText &txt(const std::string &s, iV_fonts f)
{
	if (s_lineIdx >= s_lines.size()) { s_lines.emplace_back(); }
	Line &l = s_lines[s_lineIdx++];
	if (l.s != s || l.f != f) { l.s = s; l.f = f; l.t.setText(WzString::fromUtf8(s), f); }
	return l.t;
}
void text(const std::string &s, iV_fonts f, float x, float yMid, PIELIGHT c)
{
	WzText &t = txt(s, f);
	t.render(x, yMid + static_cast<float>(iV_GetTextLineSize(f)) / 3.f, c);
}
float textW(const std::string &s, iV_fonts f) { return static_cast<float>(txt(s, f).width()); }

struct R { float x0 = 0, y0 = 0, x1 = 0, y1 = 0; bool in(float x, float y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; } };

std::string topicName(const std::string &id)
{
	const modcqunits::Topic *t = modcqunits::topic(id);
	return t ? std::string(gettext(t->name.c_str())) : id;
}

struct Layout
{
	R panel, close, boost;
	std::vector<R> slotBox, slotBuy;
	R topics, units;
	float rowH = 26.f;
	int topicRows = 0, unitRows = 0;
};

Layout layout(float W, float H)
{
	Layout l;
	const float pw = std::min(W - 40.f, std::max(760.f, W * 0.72f)), ph = std::min(H - 40.f, std::max(520.f, H * 0.80f));
	l.panel = {(W - pw) / 2.f, (H - ph) / 2.f, (W + pw) / 2.f, (H + ph) / 2.f};
	l.close = {l.panel.x1 - 120.f, l.panel.y0 + 14.f, l.panel.x1 - 18.f, l.panel.y0 + 44.f};
	l.boost = {l.close.x0 - 230.f, l.close.y0, l.close.x0 - 12.f, l.close.y1};
	const int n = std::max(1, modcqunits::slotCount());
	const float sy0 = l.panel.y0 + 64.f, sh = 64.f, gap = 8.f;
	const float sw = (pw - 36.f - gap * static_cast<float>(n - 1)) / static_cast<float>(n);
	for (int k = 0; k < n; ++k)
	{
		const float x0 = l.panel.x0 + 18.f + static_cast<float>(k) * (sw + gap);
		l.slotBox.push_back({x0, sy0, x0 + sw, sy0 + sh});
		l.slotBuy.push_back({x0 + sw - 128.f, sy0 + sh - 26.f, x0 + sw - 6.f, sy0 + sh - 5.f});
	}
	const float ly0 = sy0 + sh + 46.f, ly1 = l.panel.y1 - 50.f;
	const float split = l.panel.x0 + pw * 0.58f;
	l.topics = {l.panel.x0 + 18.f, ly0, split - 10.f, ly1};
	l.units = {split + 10.f, ly0, l.panel.x1 - 18.f, ly1};
	l.topicRows = std::max(1, static_cast<int>((ly1 - ly0) / l.rowH));
	l.unitRows = std::max(1, static_cast<int>((ly1 - ly0) / (l.rowH * 1.6f)));
	return l;
}

// Kennungen aller Themen (einmal aus der Themenliste von modcqunits; die Reihenfolge ist egal, sortiert wird danach)
const std::vector<std::string> &allIds()
{
	static std::vector<std::string> ids;
	static size_t forCount = 0;
	if (forCount != modcqunits::topicCount())
	{
		ids = modcqunits::topicIds();
		forCount = modcqunits::topicCount();
	}
	return ids;
}

// verfuegbare Themen (Voraussetzungen fertig, noch offen, nicht auf einem Platz), guenstigste zuerst
std::vector<std::string> availableIds()
{
	std::vector<std::string> out;
	for (const std::string &id : allIds())
	{
		// Hilfsthemen der Kampagnen-Skripte und der KI (ohne Forschungspunkte, "*...*", "... Buff AI") gehoeren nicht in die Liste
		const modcqunits::Topic *t = modcqunits::topic(id);
		if (t == nullptr || t->points <= 0 || t->name.empty() || t->name.front() == '*') { continue; }
		if (modcqunits::canStart(id)) { out.push_back(id); }
	}
	std::sort(out.begin(), out.end(), [](const std::string &a, const std::string &b) {
		const modcqunits::Topic *ta = modcqunits::topic(a), *tb = modcqunits::topic(b);
		const int pa = ta ? ta->points : 0, pb = tb ? tb->points : 0;
		return pa != pb ? pa < pb : topicName(a) < topicName(b);
	});
	return out;
}

struct LockedUnit { const modcqunits::Design *d; std::vector<std::string> missing; int steps; };
std::vector<LockedUnit> lockedUnits()
{
	std::vector<LockedUnit> out;
	for (const modcqunits::Design &d : modcqunits::designs())
	{
		if (modcqunits::unlocked(d)) { continue; }
		LockedUnit u{&d, {}, 0};
		u.missing = modcqunits::missingFor(d, &u.steps);
		out.push_back(std::move(u));
	}
	std::sort(out.begin(), out.end(), [](const LockedUnit &a, const LockedUnit &b) { return a.steps != b.steps ? a.steps < b.steps : a.d->name < b.d->name; });
	return out;
}

void button(const R &r, const std::string &label, bool enabled, bool on, float mx, float my)
{
	const bool over = enabled && r.in(mx, my);
	const PIELIGHT fill = !enabled ? rgba(30, 34, 34, 220) : (on ? (over ? rgba(70, 160, 90, 245) : rgba(50, 130, 70, 240)) : (over ? rgba(60, 120, 90, 240) : rgba(34, 70, 56, 235)));
	pie_DrawRoundedBox(r.x0, r.y0, r.x1, r.y1, fill, 3.f, rgba(170, 235, 195, enabled ? 220 : 90), 1.f);
	const float w = textW(label, font_regular_bold);
	text(label, font_regular_bold, (r.x0 + r.x1 - w) / 2.f, (r.y0 + r.y1) / 2.f, enabled ? rgba(240, 255, 240, 255) : rgba(120, 130, 130, 255));
}
} // namespace

bool isOpen() { return s_open; }
void open() { s_open = true; s_armed = false; s_topScroll = 0; s_unitScroll = 0; }
void close() { s_open = false; }

const char *takeMessage()
{
	static std::string s_out;
	s_out.swap(s_msg);
	s_msg.clear();
	return s_out.c_str();
}

bool input(float W, float H)
{
	if (!s_open) { return false; }
	if (keyPressed(KEY_ESC)) { s_open = false; return true; }
	const Layout l = layout(W, H);
	const float mx = static_cast<float>(mouseX()), my = static_cast<float>(mouseY());
	const std::vector<std::string> avail = availableIds();
	const std::vector<LockedUnit> locked = lockedUnits();
	// Mausrad blaettert die Liste unter der Maus
	const int wheel = (mousePressed(MOUSE_WDN) ? 3 : 0) - (mousePressed(MOUSE_WUP) ? 3 : 0);
	if (wheel != 0)
	{
		if (l.topics.in(mx, my)) { s_topScroll = std::clamp(s_topScroll + wheel, 0, std::max(0, static_cast<int>(avail.size()) - l.topicRows)); }
		if (l.units.in(mx, my)) { s_unitScroll = std::clamp(s_unitScroll + wheel, 0, std::max(0, static_cast<int>(locked.size()) - l.unitRows)); }
	}
	if (mousePressed(MOUSE_LMB) || mousePressed(MOUSE_RMB)) { s_armed = true; }
	const bool lmb = s_armed && mouseReleased(MOUSE_LMB), rmb = s_armed && mouseReleased(MOUSE_RMB);
	if (!lmb && !rmb) { return true; }
	if (lmb && (l.close.in(mx, my) || !l.panel.in(mx, my))) { s_open = false; return true; }
	if (lmb && l.boost.in(mx, my)) { modcqunits::setBoost(!modcqunits::boost()); return true; }
	const std::vector<modcqunits::SlotInfo> sl = modcqunits::slots();
	for (size_t k = 0; k < l.slotBuy.size() && k < sl.size(); ++k)
	{
		if (lmb && !sl[k].id.empty() && l.slotBuy[k].in(mx, my))
		{
			const std::string nm = sl[k].name;
			if (modcqunits::finishNow(sl[k].id)) { s_msg = astringf(_("Research complete: %s"), nm.c_str()); }
			else { s_msg = _("Not enough energy to finish it now."); }
			return true;
		}
	}
	// Themen: Links = auf einen freien Platz (sonst als Ziel), Rechts = als Ziel
	if (l.topics.in(mx, my))
	{
		const int row = static_cast<int>((my - (l.topics.y0 + l.rowH)) / l.rowH);
		const int idx = s_topScroll + row;
		if (row >= 0 && idx >= 0 && idx < static_cast<int>(avail.size()))
		{
			const std::string &id = avail[static_cast<size_t>(idx)];
			if (lmb && modcqunits::startTopic(id)) { s_msg = astringf(_("Research started: %s"), topicName(id).c_str()); }
			else { modcqunits::setGoal(id); s_msg = astringf(_("Research goal: %s"), topicName(id).c_str()); }
		}
		return true;
	}
	// gesperrte Einheiten: Klick = das erste fehlende Thema wird Ziel (freie Plaetze holen sich die Schritte dorthin selbst)
	if (l.units.in(mx, my))
	{
		const float uh = l.rowH * 1.6f;
		const int row = static_cast<int>((my - (l.units.y0 + l.rowH)) / uh);
		const int idx = s_unitScroll + row;
		if (row >= 0 && idx >= 0 && idx < static_cast<int>(locked.size()) && !locked[static_cast<size_t>(idx)].missing.empty())
		{
			const LockedUnit &u = locked[static_cast<size_t>(idx)];
			modcqunits::setGoal(u.missing.front());
			s_msg = astringf(_("Research goal for %s: %s"), u.d->name.c_str(), topicName(u.missing.front()).c_str());
		}
		return true;
	}
	return true;
}

void draw(float W, float H)
{
	if (!s_open) { return; }
	s_lineIdx = 0;
	const Layout l = layout(W, H);
	const float mx = static_cast<float>(mouseX()), my = static_cast<float>(mouseY());
	pie_UniTransBoxFill(0.f, 0.f, W, H, rgba(0, 0, 0, 130));
	pie_DrawRoundedBox(l.panel.x0, l.panel.y0, l.panel.x1, l.panel.y1, rgba(10, 30, 32, 248), 4.f, rgba(150, 230, 190, 240), 2.f);
	// Kopf
	text(_("Research"), font_large, l.panel.x0 + 22.f, l.panel.y0 + 30.f, rgba(190, 255, 210, 255));
	const int pw = modcqunits::power();
	const std::vector<modcqunits::SlotInfo> sl = modcqunits::slots();
	const int busy = static_cast<int>(std::count_if(sl.begin(), sl.end(), [](const modcqunits::SlotInfo &si) { return !si.id.empty(); }));
	std::string head = astringf(_("%d of %d slots busy - %zu researched"), busy, modcqunits::slotCount(), modcqunits::researchedCount());
	if (pw >= 0) { head += astringf(_("  -  Energy %d"), pw); }
	text(head, font_regular, l.panel.x0 + 24.f + textW(_("Research"), font_large) + 24.f, l.panel.y0 + 30.f, rgba(200, 230, 210, 255));
	button(l.boost, modcqunits::boost() ? _("Speed-up: on") : _("Speed-up: off"), true, modcqunits::boost(), mx, my);
	button(l.close, _("Close"), true, false, mx, my);
	// Forschungsplaetze
	for (size_t k = 0; k < l.slotBox.size(); ++k)
	{
		const R &b = l.slotBox[k];
		const bool used = k < sl.size() && !sl[k].id.empty();
		pie_DrawRoundedBox(b.x0, b.y0, b.x1, b.y1, used ? rgba(18, 52, 48, 240) : rgba(16, 30, 30, 220), 3.f, rgba(110, 190, 160, 200), 1.f);
		if (!used) { text(_("free slot - pick a topic below"), font_small, b.x0 + 10.f, b.y0 + 18.f, rgba(140, 170, 160, 255)); continue; }
		const modcqunits::SlotInfo &s = sl[k];
		std::string nm = s.name;
		const size_t maxCh = static_cast<size_t>(std::max(8.f, (b.x1 - b.x0 - 20.f) / 7.f));
		if (nm.size() > maxCh) { nm = nm.substr(0, maxCh - 1) + "."; }
		text(nm, font_regular_bold, b.x0 + 10.f, b.y0 + 16.f, rgba(235, 255, 235, 255));
		const float bx0 = b.x0 + 10.f, bx1 = b.x1 - 10.f, by = b.y0 + 30.f;
		pie_UniTransBoxFill(bx0, by, bx1, by + 6.f, rgba(30, 40, 40, 255));
		pie_UniTransBoxFill(bx0, by, bx0 + (bx1 - bx0) * static_cast<float>(std::clamp(s.percent, 0, 100)) / 100.f, by + 6.f, rgba(110, 230, 140, 255));
		text(s.paid ? astringf(_("%d%% - %d days left"), s.percent, s.daysLeft) : std::string(_("starts tomorrow (paid then)")), font_small, b.x0 + 10.f, b.y1 - 15.f, rgba(190, 220, 200, 255));
		const int cost = modcqunits::finishNowCost(s.id);
		if (cost >= 0 && k < l.slotBuy.size()) { button(l.slotBuy[k], astringf(_("Now: %d"), cost), pw < 0 || pw >= cost, false, mx, my); }
	}
	// Ziel
	const std::string goal = modcqunits::goal();
	const float gy = l.slotBox.front().y1 + 22.f;
	if (!goal.empty())
	{
		const size_t steps = modcqunits::missingSteps(goal).size();
		text(astringf(_("Goal: %s (%zu steps left) - free slots take the next step by themselves"), topicName(goal).c_str(), steps), font_regular, l.panel.x0 + 22.f, gy, rgba(255, 230, 150, 255));
	}
	else { text(_("No goal - left click a topic to start it, right click to make it the goal"), font_regular, l.panel.x0 + 22.f, gy, rgba(170, 200, 185, 255)); }
	// Themen
	const std::vector<std::string> avail = availableIds();
	pie_DrawRoundedBox(l.topics.x0, l.topics.y0, l.topics.x1, l.topics.y1, rgba(8, 22, 24, 230), 3.f, rgba(80, 140, 120, 180), 1.f);
	text(astringf(_("Available topics (%zu)"), avail.size()), font_regular_bold, l.topics.x0 + 10.f, l.topics.y0 + l.rowH / 2.f, rgba(190, 255, 210, 255));
	text(_("days"), font_small, l.topics.x1 - 150.f, l.topics.y0 + l.rowH / 2.f, rgba(150, 190, 170, 255));
	text(_("energy"), font_small, l.topics.x1 - 80.f, l.topics.y0 + l.rowH / 2.f, rgba(150, 190, 170, 255));
	for (int r = 0; r + 1 < l.topicRows; ++r)
	{
		const int idx = s_topScroll + r;
		if (idx >= static_cast<int>(avail.size())) { break; }
		const std::string &id = avail[static_cast<size_t>(idx)];
		const modcqunits::Topic *t = modcqunits::topic(id);
		const float y0 = l.topics.y0 + l.rowH * static_cast<float>(r + 1), y1 = y0 + l.rowH;
		const bool over = mx >= l.topics.x0 && mx <= l.topics.x1 && my >= y0 && my < y1;
		if (over) { pie_UniTransBoxFill(l.topics.x0 + 2.f, y0, l.topics.x1 - 2.f, y1, rgba(40, 90, 70, 200)); }
		else if ((r & 1) == 0) { pie_UniTransBoxFill(l.topics.x0 + 2.f, y0, l.topics.x1 - 2.f, y1, rgba(16, 36, 36, 160)); }
		std::string nm = topicName(id);
		const size_t maxCh = static_cast<size_t>(std::max(10.f, (l.topics.x1 - l.topics.x0 - 180.f) / 7.f));
		if (nm.size() > maxCh) { nm = nm.substr(0, maxCh - 1) + "."; }
		text(nm, font_regular, l.topics.x0 + 10.f, (y0 + y1) / 2.f, id == goal ? rgba(255, 230, 150, 255) : rgba(225, 245, 230, 255));
		if (t != nullptr)
		{
			text(astringf("%d", modcqunits::daysFor(*t)), font_regular, l.topics.x1 - 150.f, (y0 + y1) / 2.f, rgba(200, 225, 210, 255));
			text(astringf("%d", t->power), font_regular, l.topics.x1 - 80.f, (y0 + y1) / 2.f, rgba(200, 225, 210, 255));
		}
	}
	// gesperrte Einheiten
	const std::vector<LockedUnit> locked = lockedUnits();
	pie_DrawRoundedBox(l.units.x0, l.units.y0, l.units.x1, l.units.y1, rgba(8, 22, 24, 230), 3.f, rgba(80, 140, 120, 180), 1.f);
	text(astringf(_("Units still locked (%zu) - click: research towards it"), locked.size()), font_regular_bold, l.units.x0 + 10.f, l.units.y0 + l.rowH / 2.f, rgba(190, 255, 210, 255));
	const float uh = l.rowH * 1.6f;
	for (int r = 0; r < l.unitRows; ++r)
	{
		const int idx = s_unitScroll + r;
		if (idx >= static_cast<int>(locked.size())) { break; }
		const LockedUnit &u = locked[static_cast<size_t>(idx)];
		const float y0 = l.units.y0 + l.rowH + uh * static_cast<float>(r), y1 = y0 + uh;
		if (y1 > l.units.y1) { break; }
		const bool over = mx >= l.units.x0 && mx <= l.units.x1 && my >= y0 && my < y1;
		if (over) { pie_UniTransBoxFill(l.units.x0 + 2.f, y0, l.units.x1 - 2.f, y1, rgba(40, 90, 70, 200)); }
		else if ((r & 1) == 0) { pie_UniTransBoxFill(l.units.x0 + 2.f, y0, l.units.x1 - 2.f, y1, rgba(16, 36, 36, 160)); }
		text(astringf(_("%s - %d steps"), u.d->name.c_str(), u.steps), font_regular, l.units.x0 + 10.f, y0 + uh * 0.32f, rgba(225, 245, 230, 255));
		std::string miss;
		for (size_t m = 0; m < u.missing.size() && m < 3; ++m) { miss += (m ? ", " : "") + topicName(u.missing[m]); }
		if (u.missing.size() > 3) { miss += ", ..."; }
		const size_t maxCh = static_cast<size_t>(std::max(10.f, (l.units.x1 - l.units.x0 - 30.f) / 6.f));
		if (miss.size() > maxCh) { miss = miss.substr(0, maxCh - 3) + "..."; }
		text(astringf(_("needs: %s"), miss.c_str()), font_small, l.units.x0 + 22.f, y0 + uh * 0.72f, rgba(170, 200, 185, 255));
	}
	text(_("Mouse wheel scrolls the lists - Esc or Close returns to the map"), font_small, l.panel.x0 + 22.f, l.panel.y1 - 24.f, rgba(140, 170, 160, 255));
}

void shutdown()
{
	s_lines.clear();
	s_lineIdx = 0;
	s_open = false;
}
}
