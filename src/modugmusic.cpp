// SPDX-License-Identifier: GPL-2.0-or-later
// MOD (11.12.): Untergrund-Soundtrack - siehe modugmusic.h
#include "modugmusic.h"

#include <algorithm>

#include "lib/framework/frame.h"
#include "lib/gamelib/gtime.h"
#include "lib/sound/audio.h"
#include "lib/sound/cdaudio.h"
#include "lib/sound/mixer.h"
#include "lib/sound/track.h"

#include "modlayer.h"
#include "modlayermap.h"

namespace modugmusic
{
namespace
{
constexpr int TRACKS = 2;
constexpr float FADE_IN_S = 4.f, FADE_OUT_S = 2.5f;
constexpr unsigned PAUSE_MIN_MS = 25000, PAUSE_SPREAD_MS = 30000;   // Stille zwischen zwei Stuecken
AUDIO_STREAM *s_stream = nullptr;
float s_vol = 0.f;        // 0..1 eigener Anteil
float s_duck = 1.f;       // normale Musik
int s_next = 0;
unsigned s_last = 0;
unsigned s_pauseUntil = 0;
bool s_waiting = false;   // Stueck zu Ende, Pause laeuft

void stopStream()
{
	if (s_stream != nullptr)
	{
		AUDIO_STREAM *st = s_stream;
		s_stream = nullptr;
		sound_StopStream(st);
	}
}
}

void tick()
{
	const bool want = modlayermap::worldsExist() && modlayer::current() == modlayer::UNDERGROUND && sound_GetMusicVolume() > 0.001f;
	const unsigned now = realTime;
	const float dt = s_last == 0 ? 0.f : std::min(0.25f, static_cast<float>(now - s_last) / 1000.f);
	s_last = now;

	// normale Musik: unten ausgeblendet
	s_duck = want ? std::max(0.f, s_duck - dt / FADE_OUT_S) : std::min(1.f, s_duck + dt / FADE_IN_S);
	cdAudio_SetDuck(s_duck);

	if (want)
	{
		if (s_stream == nullptr && (!s_waiting || now >= s_pauseUntil))
		{
			s_waiting = false;
			char name[64];
			snprintf(name, sizeof(name), "audio/mod/music/ugtrack%d.ogg", s_next % TRACKS + 1);
			s_next++;
			s_vol = 0.f;
			s_stream = audio_PlayStream(name, 0.f, [](const AUDIO_STREAM *st, const void *) {
				if (s_stream == st)
				{
					s_stream = nullptr;
					s_waiting = true;
					s_pauseUntil = realTime + PAUSE_MIN_MS + static_cast<unsigned>(realTime * 7919u) % PAUSE_SPREAD_MS;
				}
			}, nullptr);
		}
		s_vol = std::min(1.f, s_vol + dt / FADE_IN_S);
	}
	else
	{
		s_vol = std::max(0.f, s_vol - dt / FADE_OUT_S);
		s_waiting = false;
		if (s_vol <= 0.f) { stopStream(); }
	}
	if (s_stream != nullptr)
	{
		sound_SetStreamVolume(s_stream, s_vol * sound_GetMusicVolume());
	}
}

void reset()
{
	stopStream();
	s_vol = 0.f;
	s_duck = 1.f;
	s_waiting = false;
	s_last = 0;
	cdAudio_SetDuck(1.f);
}
}
