// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (30.11., Engine-Umbau "keine Abstuerze, Fehler elegant ueberspringen"): ein Fehler (Ausnahme) in einem Mod-Modul bricht nicht
// mehr das ganze Spiel ab - der Spielschritt dieses Moduls wird uebersprungen, der Fehler einmal (dann seltener) ins Log geschrieben.
#pragma once

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"

#include <exception>
#include <string>
#include <unordered_map>

namespace modguard
{
/// Fehler eines Moduls melden (gedrosselt: die ersten 3, dann jeder 500.)
inline void report(const char *module, const char *what) noexcept
{
	try
	{
		static std::unordered_map<std::string, unsigned> s_count;
		const unsigned n = ++s_count[module ? module : "?"];
		if (n <= 3 || n % 500 == 0)
		{
			debug(LOG_ERROR, "MOD-Modul %s: Fehler abgefangen (%s) bei gameTime %u - Schritt uebersprungen, das Spiel laeuft weiter (%u. Mal)",
			      module ? module : "?", what ? what : "?", gameTime, n);
		}
	}
	catch (...)
	{
		// nicht einmal melden ging - weiter
	}
}

/// fn() ausfuehren; eine Ausnahme daraus wird gemeldet und verschluckt
template <typename Fn>
inline void run(const char *module, Fn &&fn) noexcept
{
	try
	{
		fn();
	}
	catch (const std::exception &e)
	{
		report(module, e.what());
	}
	catch (...)
	{
		report(module, "unbekannte Ausnahme");
	}
}
}
