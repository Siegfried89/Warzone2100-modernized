// SPDX-License-Identifier: GPL-2.0-or-later
// MOD: Farbabstimmung - siehe modcolorgrade.h
#include "modcolorgrade.h"
#include "modbiome.h"
#include "modgfxquality.h"

namespace modcolorgrade
{
void uniform(glm::vec4 &grade)
{
	if (modgfxquality::level(modgfxquality::Category::Effects) <= 0)
	{
		grade = glm::vec4(1.f, 0.f, 0.f, 0.f);
		return;
	}
	switch (modbiome::family(modbiome::active()))
	{
	case modbiome::Biome::Gruen: grade = glm::vec4(1.07f, 0.05f, 0.0f, 1.f); break;          // frisch, kaum getoent
	case modbiome::Biome::MaydayWueste: grade = glm::vec4(1.04f, 0.06f, -0.25f, 1.f); break;  // staubig, leicht kuehl
	case modbiome::Biome::Duenen: grade = glm::vec4(1.05f, 0.05f, 0.35f, 1.f); break;        // gleissend warm
	case modbiome::Biome::Strand: grade = glm::vec4(1.06f, 0.04f, -0.05f, 1.f); break;       // klar, leicht kuehl
	case modbiome::Biome::Wald: grade = glm::vec4(1.03f, 0.07f, -0.15f, 1.f); break;         // dunkelgruen, gedaempft
	case modbiome::Biome::Gebirge: grade = glm::vec4(1.05f, 0.06f, -0.2f, 1.f); break;       // klare Bergluft
	case modbiome::Biome::Eis: grade = glm::vec4(1.02f, 0.05f, -0.45f, 1.f); break;          // kalt
	case modbiome::Biome::SupComGruen: grade = glm::vec4(1.06f, 0.03f, 0.0f, 1.f); break;    // weich, kaum Kontrast
	case modbiome::Biome::SupComRot: grade = glm::vec4(1.05f, 0.03f, 0.3f, 1.f); break;      // warm, weich
	default: grade = glm::vec4(1.05f, 0.05f, 0.25f, 1.f); break;                             // Wueste: warm wie C&C3
	}
}
}
