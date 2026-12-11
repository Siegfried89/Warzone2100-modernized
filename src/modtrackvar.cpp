// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 11.12. 03:54): Kettenvarianten - siehe modtrackvar.h
#include "modtrackvar.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <sstream>
#include "lib/framework/frame.h"
#include "lib/framework/file.h"
#include "lib/ivis_opengl/imd.h"
#include "lib/ivis_opengl/ivisdef.h"

namespace modtrackvar
{
namespace
{
// Masse der Grundform (track_variants_gen.py: XC, W, H, L)
constexpr float BASE_XC = 31.f, BASE_W = 19.f, BASE_H = 24.f, BASE_L = 79.f;
std::map<std::string, std::string> s_text;
std::map<std::string, iIMDBaseShape *> s_fit;

const std::string &baseText(const std::string &pie)
{
	auto it = s_text.find(pie);
	if (it != s_text.end()) { return it->second; }
	std::string txt;
	char *data = nullptr;
	UDWORD size = 0;
	const std::string path = "components/prop/" + pie;
	if (loadFile(path.c_str(), &data, &size, false) && data != nullptr)
	{
		txt.assign(data, size);
		free(data);
	}
	return s_text.emplace(pie, txt).first->second;
}

/// Punkte und Normalen umrechnen: x je Seite (Mitte xc, Breite w), y * kh, z -> zc + z * kl
std::string transform(const std::string &src, float xc, float w, float kh, float kl, float zc)
{
	const float kx = w / BASE_W;
	std::istringstream in(src);
	std::ostringstream out;
	std::string line;
	int pts = 0, nrm = 0;
	char buf[256];
	while (std::getline(in, line))
	{
		if (pts > 0)
		{
			float x = 0, y = 0, z = 0;
			if (std::sscanf(line.c_str(), "%f %f %f", &x, &y, &z) == 3)
			{
				const float side = x >= 0.f ? 1.f : -1.f;
				std::snprintf(buf, sizeof(buf), "\t%.3f %.3f %.3f", static_cast<double>(side * (xc + (std::abs(x) - BASE_XC) * kx)),
				              static_cast<double>(y * kh), static_cast<double>(zc + z * kl));
				out << buf << '\n';
			}
			--pts;
			continue;
		}
		if (nrm > 0)
		{
			std::istringstream ls(line);
			float v[9] = {};
			int n = 0;
			while (n < 9 && (ls >> v[n])) { ++n; }
			out << '\t';
			for (int i = 0; i + 2 < n; i += 3)
			{
				float a = v[i] / kx, b = v[i + 1] / kh, c = v[i + 2] / kl;
				const float l = std::max(1e-6f, std::sqrt(a * a + b * b + c * c));
				std::snprintf(buf, sizeof(buf), "%s%.4f %.4f %.4f", i > 0 ? " " : "", static_cast<double>(a / l), static_cast<double>(b / l), static_cast<double>(c / l));
				out << buf;
			}
			out << '\n';
			--nrm;
			continue;
		}
		if (line.rfind("POINTS", 0) == 0) { pts = std::atoi(line.c_str() + 6); }
		else if (line.rfind("NORMALS", 0) == 0) { nrm = std::atoi(line.c_str() + 7); }
		out << line << '\n';
	}
	return out.str();
}

/// Gondeln: x je Seite ab dem Ausleger-Ende (POD_INNER) an den Rumpfrand, alles mit k skaliert, Hoehe/Laenge auf die Rumpfmitte
std::string transformPods(const std::string &src, float outer, float k, float yc, float zc)
{
	constexpr float POD_INNER = 9.f;
	std::istringstream in(src);
	std::ostringstream out;
	std::string line;
	int pts = 0;
	char buf[256];
	while (std::getline(in, line))
	{
		if (pts > 0)
		{
			float x = 0, y = 0, z = 0;
			if (std::sscanf(line.c_str(), "%f %f %f", &x, &y, &z) == 3)
			{
				const float side = x >= 0.f ? 1.f : -1.f;
				std::snprintf(buf, sizeof(buf), "\t%.3f %.3f %.3f", static_cast<double>(side * (outer + (std::abs(x) - POD_INNER) * k)),
				              static_cast<double>(yc + y * k), static_cast<double>(zc + z * k));
				out << buf << '\n';
			}
			--pts;
			continue;
		}
		if (line.rfind("POINTS", 0) == 0) { pts = std::atoi(line.c_str() + 6); }
		out << line << '\n';   // Normalen bleiben (gleichmaessige Skalierung)
	}
	return out.str();
}
}

iIMDBaseShape *fittedPods(const std::string &basePie, const iIMDBaseShape *body)
{
	if (body == nullptr) { return modelGet(WzString::fromUtf8(basePie)); }
	const int outer = std::max(std::abs(body->min.x), std::abs(body->max.x));
	const int len = body->max.z - body->min.z, hgt = body->max.y - body->min.y;
	if (outer < 4 || len < 8) { return modelGet(WzString::fromUtf8(basePie)); }
	const float k = std::clamp(static_cast<float>(len) / 64.f, 0.5f, 2.2f);
	const float o = static_cast<float>(outer) * 0.92f;
	const float yc = static_cast<float>(body->min.y) + 0.55f * static_cast<float>(hgt);
	const float zc = 0.5f * static_cast<float>(body->max.z + body->min.z);
	const std::string stem = basePie.size() > 4 ? basePie.substr(0, basePie.size() - 4) : basePie;
	const std::string name = stem + "_pods_" + std::to_string(outer) + "_" + std::to_string(len) + "_" + std::to_string(hgt) + "_"
	                         + std::to_string(body->min.y) + "_" + std::to_string(static_cast<int>(zc)) + ".pie";
	static unsigned gen = 0;
	if (modelCacheStale(gen)) { s_fit.clear(); }
	auto it = s_fit.find(name);
	if (it != s_fit.end()) { return it->second; }
	const std::string &src = baseText(basePie);
	iIMDBaseShape *shape = nullptr;
	if (!src.empty()) { shape = modelRegisterFromText(WzString::fromUtf8(name), transformPods(src, o, k, yc, zc)); }
	if (shape == nullptr) { shape = modelGet(WzString::fromUtf8(basePie)); }
	s_fit[name] = shape;
	return shape;
}

iIMDBaseShape *fitted(const std::string &basePie, const iIMDBaseShape *ref)
{
	if (ref == nullptr) { return modelGet(WzString::fromUtf8(basePie)); }
	// Kettenlaufwerk des Rumpfes: aussen = groesstes |x|, Kette etwa halb so breit wie der Abstand zur Mitte (wie die WZ-Laufwerke)
	const int outer = std::max(std::abs(ref->min.x), std::abs(ref->max.x));
	const int len = ref->max.z - ref->min.z, hgt = ref->max.y;
	if (outer < 8 || len < 16 || hgt < 4) { return modelGet(WzString::fromUtf8(basePie)); }
	const float w = static_cast<float>(outer) * 0.48f;
	const float xc = static_cast<float>(outer) - w / 2.f;
	const float zc = 0.5f * static_cast<float>(ref->max.z + ref->min.z);
	const std::string stem = basePie.size() > 4 ? basePie.substr(0, basePie.size() - 4) : basePie;
	const std::string name = stem + "_fit_" + std::to_string(outer) + "_" + std::to_string(len) + "_" + std::to_string(hgt) + "_" + std::to_string(static_cast<int>(zc)) + ".pie";
	static unsigned gen = 0;
	if (modelCacheStale(gen)) { s_fit.clear(); }   // Modelle neu geladen (Spielstart nach dem Menue): alte Zeiger ungueltig
	auto it = s_fit.find(name);
	if (it != s_fit.end()) { return it->second; }
	const std::string &src = baseText(basePie);
	iIMDBaseShape *shape = nullptr;
	if (!src.empty())
	{
		shape = modelRegisterFromText(WzString::fromUtf8(name), transform(src, xc, w, static_cast<float>(hgt) / BASE_H, static_cast<float>(len) / BASE_L, zc));
	}
	if (shape == nullptr) { shape = modelGet(WzString::fromUtf8(basePie)); }
	s_fit[name] = shape;
	return shape;
}
}
