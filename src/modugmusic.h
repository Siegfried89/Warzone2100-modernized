// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (Nutzer 10.12. 22:26 "Guten relaxenden Untergrund soundtrack (Mischung aus mysterioes, gefaehrlich, aber auch relaxend beruhigend und
// ganz leicht verspielt, im sinne von Core Keeper). Lieber lange sehr wenige dafuer hochwertige tracks als viele kurze."; Wunsch 06.12.
// "unten ... still, keine Sounds von der Oberflaeche"): Blick im Untergrund -> die normale Musik blendet aus, der Untergrund-Soundtrack
// (audio/mod/music/ugtrack1..2.ogg, tools/collapse/ug_music_gen.py) blendet ein; die Stuecke wechseln sich ab, dazwischen etwas Stille.
// Zurueck an der Oberflaeche blendet er aus und die normale Musik kommt wieder. Lautstaerke = Musik-Regler. Nur Anzeige/Klang.
#pragma once

namespace modugmusic
{
/// jedes Bild (Echtzeit)
void tick();
void reset();
}
