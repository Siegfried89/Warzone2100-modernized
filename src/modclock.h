#pragma once

// MOD (30.11.): Takt fuer Mod-Systeme, die nur alle paar Spielschritte arbeiten.
// Frueher merkte sich jedes System "naechster Lauf = jetzt + Abstand". Dieser Zeitpunkt hing davon ab, wann das System zum ersten Mal lief,
// und fehlte im Spielstand - nach dem Laden (und im naechsten Spiel) liefen die Systeme zu anderen Zeiten als im durchgehenden Spiel.
// every() braucht keinen gemerkten Zeitpunkt: es ist genau in dem Spielschritt wahr, in dem die Spielzeit die Marke k * Abstand + Versatz
// ueberschreitet. Verschiedene Versaetze verteilen die Systeme auf verschiedene Spielschritte (weniger Arbeit auf einmal).
// Nur aus dem Spielschritt (gameStateUpdate) aufrufen - dort waechst die Spielzeit je Aufruf um genau GAME_TICKS_PER_UPDATE.

#include "lib/gamelib/gtime.h"

#include <cstdint>

namespace modclock
{
inline bool every(unsigned periodMs, unsigned phaseMs = 0)
{
	if (periodMs <= GAME_TICKS_PER_UPDATE) { return true; }
	const uint64_t t = static_cast<uint64_t>(gameTime) + 2u * periodMs - phaseMs % periodMs;
	return t / periodMs != (t - GAME_TICKS_PER_UPDATE) / periodMs;
}
}
