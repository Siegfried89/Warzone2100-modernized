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
	switch (modbiome::active())
	{
	case modbiome::Biome::Gruen: grade = glm::vec4(1.07f, 0.05f, 0.0f, 1.f); break;          // frisch, kaum getoent
	case modbiome::Biome::MaydayWueste: grade = glm::vec4(1.04f, 0.06f, -0.25f, 1.f); break;  // staubig, leicht kuehl
	default: grade = glm::vec4(1.05f, 0.05f, 0.25f, 1.f); break;                             // Wueste: warm wie C&C3
	}
}
}
