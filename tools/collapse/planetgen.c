/* planetgen.c - Collapse Protocol: Planeten-Texturen in AAA-Qualitaet (alles selbst erzeugt, keine fremden Vorlagen)
 *
 * Nutzer 11.12. 03:54: "die saturnringe und alle Planeten unbedingt auf AAA Qualitaet bringen."
 *
 * Gasriesen: Stroemungs-Simulation statt bloßer Streifen - Zonalwinde (Jets), Wirbel (Grosser Roter Fleck, weisse Ovale, dunkler
 *   Fleck), Wirbelrauschen (Curl-Noise) in den Scherzonen. Es wird nicht die Farbe verschoben (das verwischt), sondern eine
 *   Rueckwaerts-Karte "woher kommt dieser Punkt" ueber viele Schritte mitgefuehrt; die Farbe wird am Ende an der Herkunft scharf
 *   ausgewertet -> feine Filamente, Spiralen und Kelvin-Helmholtz-Wellen ohne Unschaerfe.
 * Felskoerper (Mars, Mond): Hoehenfeld mit Kratern (Potenzgesetz, Wall, Auswurf, Zentralberg), Mars mit Tharsis-Vulkanen, Grabenbruch,
 *   Hellas-Becken, Polkappen mit Spiraltaelern; Mond mit Maria und Strahlenkratern. Alpha = Hoehe (der Planeten-Shader rechnet daraus
 *   Normalen: Relief an der Tag-Nacht-Grenze).
 * Sonne: Granulation (Zellrauschen), Sonnenflecken mit Penumbra, Fackeln.
 * Ringe: radiales Profil (C-Ring, B-Ring, Cassini-Teilung, A-Ring mit Encke-Luecke) mit hunderten feiner Ringlein.
 *
 * Aufruf: planetgen KIND OUT.raw W H   (KIND: jupiter saturn neptune uranus mars moon sun rings)
 * Ausgabe: rohe 8-Bit-Bildpunkte (RGB bzw. RGBA), planets_aaa_gen.py macht PNGs daraus.
 * Uebersetzen: gcc -O3 -march=native -ffast-math -fopenmp planetgen.c -o planetgen -lm
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265358979f
#define TAU 6.28318530717959f

/* ------------------------------------------------------------------ Zufall, Rauschen */
static uint64_t rng_s = 88172645463325252ull;
static void rng_seed(uint64_t s) { rng_s = s * 2654435761ull + 1442695040888963407ull; if (!rng_s) rng_s = 1; }
static uint32_t rng_u32(void) { rng_s ^= rng_s << 13; rng_s ^= rng_s >> 7; rng_s ^= rng_s << 17; return (uint32_t)(rng_s >> 11); }
static float frand(void) { return (rng_u32() & 0xFFFFFF) / 16777216.0f; }
static float frange(float a, float b) { return a + (b - a) * frand(); }

static int perm[512];
static float grd[256][3];
static void noise_seed(uint64_t s)
{
	rng_seed(s);
	for (int i = 0; i < 256; ++i) perm[i] = i;
	for (int i = 255; i > 0; --i) { int j = rng_u32() % (i + 1); int t = perm[i]; perm[i] = perm[j]; perm[j] = t; }
	for (int i = 0; i < 256; ++i) perm[256 + i] = perm[i];
	for (int i = 0; i < 256; ++i)
	{
		float x, y, z, l;
		do { x = frange(-1, 1); y = frange(-1, 1); z = frange(-1, 1); l = x * x + y * y + z * z; } while (l > 1 || l < 0.01f);
		l = 1.0f / sqrtf(l); grd[i][0] = x * l; grd[i][1] = y * l; grd[i][2] = z * l;
	}
}
static inline float fade(float t) { return t * t * t * (t * (t * 6 - 15) + 10); }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline float dotg(int h, float x, float y, float z) { const float *g = grd[h & 255]; return g[0] * x + g[1] * y + g[2] * z; }
/* Gradientenrauschen, etwa -1..1 */
static float noise3(float x, float y, float z)
{
	float fx = floorf(x), fy = floorf(y), fz = floorf(z);
	int X = ((int)fx) & 255, Y = ((int)fy) & 255, Z = ((int)fz) & 255;
	x -= fx; y -= fy; z -= fz;
	float u = fade(x), v = fade(y), w = fade(z);
	int A = perm[X] + Y, AA = perm[A] + Z, AB = perm[A + 1] + Z, B = perm[X + 1] + Y, BA = perm[B] + Z, BB = perm[B + 1] + Z;
	float r = lerpf(lerpf(lerpf(dotg(perm[AA], x, y, z), dotg(perm[BA], x - 1, y, z), u),
	                      lerpf(dotg(perm[AB], x, y - 1, z), dotg(perm[BB], x - 1, y - 1, z), u), v),
	                lerpf(lerpf(dotg(perm[AA + 1], x, y, z - 1), dotg(perm[BA + 1], x - 1, y, z - 1), u),
	                      lerpf(dotg(perm[AB + 1], x, y - 1, z - 1), dotg(perm[BB + 1], x - 1, y - 1, z - 1), u), v), w);
	return r * 1.4f;
}
static float fbm(float x, float y, float z, int oct, float gain)
{
	float s = 0, a = 1, n = 0;
	for (int i = 0; i < oct; ++i) { s += a * noise3(x, y, z); n += a; a *= gain; x = x * 2.03f + 17.1f; y = y * 2.03f + 3.7f; z = z * 2.03f + 9.3f; }
	return s / n;
}
static float ridged(float x, float y, float z, int oct)
{
	float s = 0, a = 1, n = 0;
	for (int i = 0; i < oct; ++i) { float v = 1 - fabsf(noise3(x, y, z)); s += a * v * v; n += a; a *= 0.5f; x = x * 2.1f + 5.3f; y = y * 2.1f + 1.1f; z = z * 2.1f + 7.7f; }
	return s / n;
}
static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline float smooth(float a, float b, float v) { float t = clampf((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }

/* ------------------------------------------------------------------ Kugel <-> Bild (wie die Kugel in der Engine: u = Laenge, v = von Nord) */
static int W, H;
static inline void pix_dir(int x, int y, float *p)
{
	float lon = (x + 0.5f) / W * TAU, lat = PI * 0.5f - (y + 0.5f) / H * PI;
	p[0] = cosf(lat) * cosf(lon); p[1] = sinf(lat); p[2] = cosf(lat) * sinf(lon);
}
static inline void dir_of(float lonDeg, float latDeg, float *p)
{
	float lon = lonDeg * PI / 180, lat = latDeg * PI / 180;
	p[0] = cosf(lat) * cosf(lon); p[1] = sinf(lat); p[2] = cosf(lat) * sinf(lon);
}

/* ------------------------------------------------------------------ Gasriesen */
typedef struct { float lat, r, g, b; } Band;
typedef struct { float lon, lat, rx, ry, spin, r, g, b, collar; } Vortex;   /* Grad; rx/ry Halbachsen in Grad; collar = heller Saum */
typedef struct
{
	const Band *bands; int nb;
	const Vortex *vort; int nv;
	float jetFreq, jetPhase, jetAmp;   /* Zonalwind u(lat) = jetAmp * sin(jetFreq*lat + phase) */
	float curlAmp, curlFreq, curlStretch;
	float warp, detail, detailFreq, fiber;
	int steps;
	float polarLat; float pr, pg, pb;   /* ab hier Polardunst */
	int hexagon;                         /* Saturn: Sechseck am Nordpol */
	uint64_t seed;
} Giant;

static void band_col(const Giant *g, float latDeg, float *c)
{
	if (latDeg <= g->bands[0].lat) { c[0] = g->bands[0].r; c[1] = g->bands[0].g; c[2] = g->bands[0].b; return; }
	for (int i = 1; i < g->nb; ++i)
	{
		if (latDeg <= g->bands[i].lat)
		{
			float t = (latDeg - g->bands[i - 1].lat) / (g->bands[i].lat - g->bands[i - 1].lat);
			t = t * t * (3 - 2 * t);
			c[0] = lerpf(g->bands[i - 1].r, g->bands[i].r, t); c[1] = lerpf(g->bands[i - 1].g, g->bands[i].g, t); c[2] = lerpf(g->bands[i - 1].b, g->bands[i].b, t);
			return;
		}
	}
	c[0] = g->bands[g->nb - 1].r; c[1] = g->bands[g->nb - 1].g; c[2] = g->bands[g->nb - 1].b;
}

/* elliptischer Abstand zum Wirbelzentrum (1 = Rand), auf der Kugel lokal genaehert */
static inline float vort_dist(const Vortex *v, const float *p, float *de, float *dn)
{
	float lat = asinf(clampf(p[1], -1, 1)), lon = atan2f(p[2], p[0]);
	float dl = lon - v->lon * PI / 180; while (dl > PI) dl -= TAU; while (dl < -PI) dl += TAU;
	float e = dl * cosf(v->lat * PI / 180) * 180 / PI, n = (lat * 180 / PI - v->lat);
	if (de) { *de = e; *dn = n; }
	return sqrtf((e / v->rx) * (e / v->rx) + (n / v->ry) * (n / v->ry));
}

static void giant(const Giant *g, uint8_t *out)
{
	noise_seed(g->seed);
	const size_t N = (size_t)W * H;
	float *vx = malloc(N * 4), *vy = malloc(N * 4), *psi = malloc(N * 4);
	float *m0 = malloc(N * 12), *m1 = malloc(N * 12);
	/* Stromfunktion fuer das Wirbelrauschen (in Laengsrichtung gestreckt) */
	#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < H; ++y)
		for (int x = 0; x < W; ++x)
		{
			float p[3]; pix_dir(x, y, p);
			float f = g->curlFreq;
			psi[(size_t)y * W + x] = fbm(p[0] * f, p[1] * f * g->curlStretch, p[2] * f, 5, 0.55f)
			                       + 0.22f * fbm(p[0] * f * 3.3f + 5, p[1] * f * 3.3f * g->curlStretch, p[2] * f * 3.3f, 4, 0.5f);
		}
	const float dLon = TAU / W, dLat = PI / H;
	/* 1) Wirbelrauschen aus der Stromfunktion, auf mittlere Geschwindigkeit 1 normiert */
	double rms = 0;
	#pragma omp parallel for schedule(dynamic, 8) reduction(+:rms)
	for (int y = 0; y < H; ++y)
	{
		float lat = PI * 0.5f - (y + 0.5f) * dLat, cl = cosf(lat);
		for (int x = 0; x < W; ++x)
		{
			size_t i = (size_t)y * W + x;
			int xl = (x + W - 1) % W, xr = (x + 1) % W, yu = y > 0 ? y - 1 : y, yd = y < H - 1 ? y + 1 : y;
			float dpe = (psi[(size_t)y * W + xr] - psi[(size_t)y * W + xl]) / (2 * dLon * fmaxf(cl, 0.05f));
			float dpn = (psi[(size_t)yu * W + x] - psi[(size_t)yd * W + x]) / ((yd - yu) * dLat);
			vx[i] = -dpn; vy[i] = dpe;
			if (y > H / 8 && y < H - H / 8) rms += (double)(dpn * dpn + dpe * dpe) * cl;
		}
	}
	{
		double wsum = 0; for (int y = H / 8; y < H - H / 8; ++y) wsum += cosf(PI * 0.5f - (y + 0.5f) * dLat) * W;
		rms = sqrt(rms / wsum);
	}
	const float cn = (float)(1.0 / (rms + 1e-9));
	/* 2) Zonalwind (Maximum 1) + Wirbelrauschen (staerker in den Scherzonen) + Einzelwirbel; Einheit: Jet-Maximum */
	#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < H; ++y)
	{
		float lat = PI * 0.5f - (y + 0.5f) * dLat, cl = cosf(lat);
		float u = sinf(g->jetFreq * lat + g->jetPhase) * powf(cl, 0.5f);
		float shear = fabsf(cosf(g->jetFreq * lat + g->jetPhase));
		for (int x = 0; x < W; ++x)
		{
			size_t i = (size_t)y * W + x;
			float hl = smooth(45.0f, 70.0f, fabsf(lat) * 180 / PI);
			float amp = g->curlAmp * (0.3f + 0.7f * shear + 0.8f * hl) * cn;
			float ve = g->jetAmp * u + amp * vx[i], vn = amp * vy[i];
			float p[3]; pix_dir(x, y, p);
			for (int k = 0; k < g->nv; ++k)
			{
				const Vortex *vt = &g->vort[k];
				float de, dn, d = vort_dist(vt, p, &de, &dn);
				if (d > 3.0f) continue;
				/* tangential: Geschwindigkeit ~ spin * d * exp(-d^2), entlang der Ellipse */
				float sp = vt->spin * expf(-d * d * 0.7f);
				float te = -dn / vt->ry * vt->rx, tn = de / vt->rx * vt->ry;
				float tl = sqrtf(te * te + tn * tn) + 1e-6f;
				float vtan = sp * fminf(d, 1.2f);
				float bg = smooth(0.7f, 1.5f, d);
				ve = ve * bg + vtan * te / tl * (d > 1e-4f ? 1 : 0);
				vn = vn * bg + vtan * tn / tl * (d > 1e-4f ? 1 : 0);
			}
			/* in Bildpunkte je Schritt (Jet-Maximum = 2 Bildpunkte bei 2048 Breite) */
			float pxs = 2.0f * W / 2048.0f;
			vx[i] = ve * pxs / fmaxf(cl, 0.12f);
			vy[i] = -vn * pxs;
		}
	}
	/* Rueckwaerts-Karte: Herkunft je Bildpunkt (als Richtung) */
	#pragma omp parallel for
	for (int y = 0; y < H; ++y)
		for (int x = 0; x < W; ++x) pix_dir(x, y, &m0[((size_t)y * W + x) * 3]);
	for (int st = 0; st < g->steps; ++st)
	{
		#pragma omp parallel for schedule(static)
		for (int y = 0; y < H; ++y)
			for (int x = 0; x < W; ++x)
			{
				size_t i = (size_t)y * W + x;
				/* Mittelpunkt-Verfahren (RK2): sonst driften Punkte in Wirbeln nach aussen und die Wirbel verlieren ihre Farbe */
				float mx = x - 0.5f * vx[i], my = clampf(y - 0.5f * vy[i], 0, H - 1.001f);
				float fmx = floorf(mx); int a0 = ((int)fmx % W + W) % W, a1 = (a0 + 1) % W; float ax = mx - fmx;
				int b0 = (int)my; float by = my - b0; int b1 = b0 + 1 < H ? b0 + 1 : b0;
				float uvx = (vx[(size_t)b0 * W + a0] * (1 - ax) + vx[(size_t)b0 * W + a1] * ax) * (1 - by) + (vx[(size_t)b1 * W + a0] * (1 - ax) + vx[(size_t)b1 * W + a1] * ax) * by;
				float uvy = (vy[(size_t)b0 * W + a0] * (1 - ax) + vy[(size_t)b0 * W + a1] * ax) * (1 - by) + (vy[(size_t)b1 * W + a0] * (1 - ax) + vy[(size_t)b1 * W + a1] * ax) * by;
				float sx = x - uvx, sy = clampf(y - uvy, 0, H - 1.001f);
				float fx = floorf(sx); int x0 = ((int)fx % W + W) % W, x1 = (x0 + 1) % W; float tx = sx - fx;
				int y0 = (int)sy; float ty = sy - y0; int y1 = y0 + 1 < H ? y0 + 1 : y0;
				const float *a = &m0[((size_t)y0 * W + x0) * 3], *b = &m0[((size_t)y0 * W + x1) * 3];
				const float *c = &m0[((size_t)y1 * W + x0) * 3], *d = &m0[((size_t)y1 * W + x1) * 3];
				float *o = &m1[i * 3];
				for (int k = 0; k < 3; ++k) o[k] = (a[k] * (1 - tx) + b[k] * tx) * (1 - ty) + (c[k] * (1 - tx) + d[k] * tx) * ty;
			}
		float *t = m0; m0 = m1; m1 = t;
	}
	/* Farbe an der Herkunft */
	#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < H; ++y)
		for (int x = 0; x < W; ++x)
		{
			size_t i = (size_t)y * W + x;
			float *s = &m0[i * 3];
			float l = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]); float S[3] = { s[0] / l, s[1] / l, s[2] / l };
			float latS = asinf(clampf(S[1], -1, 1)) * 180 / PI;
			float w = g->warp * fbm(S[0] * 3.1f, S[1] * 9.0f, S[2] * 3.1f, 4, 0.5f);
			float c[3]; band_col(g, latS + w, c);
			/* feine Wolkenfasern (laengs gestreckt) - durch die Stroemung zu Filamenten gezogen */
			float f = g->detailFreq;
			float det = fbm(S[0] * f, S[1] * f * g->fiber, S[2] * f, 6, 0.6f);
			float k = 1 + g->detail * det;
			c[0] *= k; c[1] *= k; c[2] *= k;
			/* Wirbel: Kern- und Saumfarbe, gemessen an der Herkunft (dreht mit) */
			for (int v = 0; v < g->nv; ++v)
			{
				const Vortex *vt = &g->vort[v];
				float d = vort_dist(vt, S, NULL, NULL);
				if (d > 1.6f) continue;
				float n = fbm(S[0] * 40, S[1] * 40, S[2] * 40, 4, 0.55f);
				float core = 1 - smooth(0.75f, 1.0f, d + 0.08f * n);
				float rim = expf(-powf((d - 1.1f) / 0.13f, 2)) * vt->collar;
				float shade = 0.92f + 0.16f * n + 0.06f * smooth(0.2f, 0.9f, d);
				c[0] = lerpf(c[0], vt->r * shade, core); c[1] = lerpf(c[1], vt->g * shade, core); c[2] = lerpf(c[2], vt->b * shade, core);
				if (rim >= 0) { c[0] = lerpf(c[0], 240, rim * 0.6f); c[1] = lerpf(c[1], 230, rim * 0.6f); c[2] = lerpf(c[2], 212, rim * 0.6f); }
				else { c[0] = lerpf(c[0], 120, -rim * 0.6f); c[1] = lerpf(c[1], 84, -rim * 0.6f); c[2] = lerpf(c[2], 64, -rim * 0.6f); }
			}
			/* Polardunst (die Karte ist dort nicht sinnvoll): weich in eine dunstige, leicht gemusterte Kappe */
			float P[3]; pix_dir(x, y, P);
			float latD = fabsf(asinf(P[1])) * 180 / PI;
			float pm = smooth(g->polarLat - 8, g->polarLat + 10, latD);
			if (pm > 0)
			{
				float pn = fbm(P[0] * 14, P[1] * 14, P[2] * 14, 5, 0.55f);
				float pk = 1 + 0.10f * pn - 0.10f * smooth(g->polarLat + 5, 90, latD);
				float pc[3] = { g->pr * pk, g->pg * pk, g->pb * pk };
				/* Saturn: Sechseck-Jetstream um den Nordpol (~78 Grad), Polwirbel in der Mitte */
				if (g->hexagon && P[1] > 0)
				{
					float colat = 90 - latD, th = atan2f(P[2], P[0]);
					float seg = fmodf(th + 7 * PI + 0.3f, PI / 3) - PI / 6;
					float rh = 12.0f * cosf(PI / 6) / cosf(seg);
					float e = fabsf(colat - rh);
					float hexLine = expf(-e * e / 2.2f);
					float inside = 1 - smooth(rh - 1.5f, rh + 1.5f, colat);
					pc[0] = lerpf(pc[0], pc[0] * 0.82f, inside); pc[1] = lerpf(pc[1], pc[1] * 0.88f, inside); pc[2] = lerpf(pc[2], pc[2] * 1.02f, inside);
					pc[0] = lerpf(pc[0], 214, hexLine * 0.55f); pc[1] = lerpf(pc[1], 196, hexLine * 0.55f); pc[2] = lerpf(pc[2], 150, hexLine * 0.55f);
					float eye = expf(-colat * colat / 3.0f);
					float spiral = 0.5f + 0.5f * sinf(th * 2 + logf(colat + 0.3f) * 9);
					float ew = 1 - smooth(0.0f, 4.5f, colat);
					pc[0] = lerpf(pc[0], 95 + 40 * spiral, ew * 0.7f); pc[1] = lerpf(pc[1], 92 + 34 * spiral, ew * 0.7f); pc[2] = lerpf(pc[2], 98 + 28 * spiral, ew * 0.7f);
					pc[0] *= 1 - 0.25f * eye; pc[1] *= 1 - 0.25f * eye; pc[2] *= 1 - 0.2f * eye;
				}
				c[0] = lerpf(c[0], pc[0], pm); c[1] = lerpf(c[1], pc[1], pm); c[2] = lerpf(c[2], pc[2], pm);
			}
			for (int k2 = 0; k2 < 3; ++k2) out[i * 3 + k2] = (uint8_t)clampf(c[k2] + 0.5f, 0, 255);
		}
	free(vx); free(vy); free(psi); free(m0); free(m1);
}

/* helle, hoch liegende Wolkenstreifen (Neptun/Uranus): gestreckte Flecken mit einem Hauch Schatten darunter */
static void cirrus(uint8_t *out, uint64_t seed, int count, float latMax, float br, float bg, float bb, float strength, float shadow)
{
	rng_seed(seed);
	noise_seed(seed + 7);
	for (int k = 0; k < count; ++k)
	{
		float lon0 = frange(0, 360), lat0 = frange(-latMax, latMax), len = 4 + 30 * powf(frand(), 1.6f), wid = frange(0.4f, 1.6f);
		float a = frange(0.4f, 1.0f) * strength;
		int y0 = (int)((90 - (lat0 + 4 * wid)) / 180 * H), y1 = (int)((90 - (lat0 - 4 * wid)) / 180 * H);
		if (y0 < 0) { y0 = 0; }
		if (y1 >= H) { y1 = H - 1; }
		for (int y = y0; y <= y1; ++y)
		{
			float lat = 90 - (y + 0.5f) / H * 180;
			float cl = cosf(lat * PI / 180);
			int span = (int)((len * 1.6f / fmaxf(cl, 0.2f)) / 360 * W);
			int xc = (int)(lon0 / 360 * W);
			for (int xx = xc - span; xx <= xc + span; ++xx)
			{
				int x = (xx % W + W) % W;
				float dl = (xx - xc) * 360.0f / W * cl;
				float dn = lat - lat0 - 0.08f * dl * sinf(k * 1.7f);
				float p[3]; pix_dir(x, y, p);
				float n = fbm(p[0] * 40 + k, p[1] * 120, p[2] * 40, 5, 0.6f);
				float v = expf(-(dl / len) * (dl / len) * 2.5f) * expf(-(dn / wid) * (dn / wid)) * clampf(0.45f + 1.2f * n, 0, 1);
				float sh = expf(-(dl / len) * (dl / len) * 2.5f) * expf(-((dn + 1.6f * wid) / wid) * ((dn + 1.6f * wid) / wid)) * shadow;
				size_t i = ((size_t)y * W + x) * 3;
				float c0 = out[i] * (1 - sh * a), c1 = out[i + 1] * (1 - sh * a), c2 = out[i + 2] * (1 - sh * a * 0.6f);
				c0 = lerpf(c0, br, v * a); c1 = lerpf(c1, bg, v * a); c2 = lerpf(c2, bb, v * a);
				out[i] = (uint8_t)clampf(c0, 0, 255); out[i + 1] = (uint8_t)clampf(c1, 0, 255); out[i + 2] = (uint8_t)clampf(c2, 0, 255);
			}
		}
	}
}

static void make_jupiter(uint8_t *out)
{
	static const Band b[] = {
		{ -90, 108, 100, 98 }, { -76, 124, 112, 104 }, { -64, 150, 128, 106 }, { -54, 186, 160, 128 }, { -46, 152, 116, 88 },
		{ -38, 222, 204, 172 }, { -31, 176, 124, 86 }, { -25, 234, 220, 192 }, { -19, 198, 136, 92 }, { -11, 168, 104, 70 },
		{ -6, 236, 222, 196 }, { 2, 240, 226, 200 }, { 6, 222, 196, 160 }, { 9, 178, 112, 72 }, { 16, 150, 92, 62 },
		{ 20, 232, 218, 190 }, { 27, 188, 134, 94 }, { 33, 226, 208, 176 }, { 40, 164, 124, 94 }, { 47, 206, 184, 150 },
		{ 55, 152, 124, 102 }, { 64, 172, 150, 124 }, { 76, 126, 114, 106 }, { 90, 104, 98, 98 } };
	static Vortex v[64];
	int nv = 0;
	v[nv++] = (Vortex){ 60, -22, 11, 6.0f, 1.6f, 194, 92, 56, 1.0f };            /* Grosser Roter Fleck mit hellem Saum */
	v[nv++] = (Vortex){ 150, -33.5f, 3.6f, 2.4f, -1.8f, 250, 246, 238, -0.6f };  /* weisse Ovale mit dunklem Hof */
	v[nv++] = (Vortex){ 178, -33.5f, 3.3f, 2.2f, -1.8f, 250, 246, 238, -0.6f };
	v[nv++] = (Vortex){ 207, -34, 3.1f, 2.1f, -1.8f, 248, 244, 236, -0.6f };
	v[nv++] = (Vortex){ 300, -40.5f, 2.0f, 1.4f, -1.8f, 246, 240, 230, -0.5f };
	v[nv++] = (Vortex){ 250, 17.5f, 3.4f, 1.3f, 1.6f, 112, 64, 48, 0.0f };      /* braune "Barges" im Nordguertel */
	v[nv++] = (Vortex){ 330, 17.0f, 3.0f, 1.2f, 1.6f, 116, 68, 50, 0.0f };
	v[nv++] = (Vortex){ 100, 41, 2.4f, 1.6f, -1.8f, 244, 236, 222, -0.4f };
	v[nv++] = (Vortex){ 25, -12, 2.0f, 1.2f, 1.4f, 214, 146, 104, 0.0f };
	v[nv++] = (Vortex){ 230, -45, 1.6f, 1.1f, -1.6f, 242, 236, 226, -0.4f };
	/* Girlanden: dunkle blaugraue "Hot Spots" am Suedrand des Nordaequatorguertels */
	for (int k = 0; k < 11; ++k) v[nv++] = (Vortex){ k * 32.7f + 7, 7.2f, 2.2f, 0.9f, -1.3f, 98, 96, 108, 0.0f };
	/* kleine Wirbel in hohen Breiten */
	rng_seed(0x4a8u);
	for (int k = 0; k < 26; ++k)
	{
		float lat = (k & 1 ? 1 : -1) * frange(50, 72);
		int light = frand() < 0.6f;
		v[nv++] = (Vortex){ frange(0, 360), lat, frange(1.0f, 2.2f), frange(0.8f, 1.4f), (light ? -1 : 1) * frange(1.2f, 2.0f),
		                    light ? 222 : 132, light ? 214 : 112, light ? 200 : 96, light ? -0.3f : 0.0f };
	}
	Giant g = { b, (int)(sizeof b / sizeof b[0]), v, nv, 13.0f, 0.4f, 1.0f, 0.6f, 9.0f, 2.5f,
	            1.5f, 0.15f, 30.0f, 4.0f, 260, 77, 118, 110, 106, 0, 0x4a7u };
	giant(&g, out);
}
static void make_saturn(uint8_t *out)
{
	static const Band b[] = {
		{ -90, 150, 140, 120 }, { -70, 176, 160, 128 }, { -58, 198, 178, 136 }, { -46, 214, 190, 142 }, { -36, 222, 200, 152 },
		{ -26, 208, 184, 136 }, { -18, 228, 206, 156 }, { -10, 236, 214, 164 }, { -3, 240, 222, 176 }, { 5, 234, 212, 160 },
		{ 12, 222, 196, 146 }, { 20, 230, 208, 156 }, { 30, 212, 188, 140 }, { 40, 220, 200, 154 }, { 50, 196, 180, 146 },
		{ 60, 178, 168, 144 }, { 70, 150, 150, 140 }, { 90, 130, 134, 132 } };
	static const Vortex v[] = {
		{ 120, 42, 2.0f, 1.4f, -1.6f, 236, 228, 206, 0.2f },
		{ 290, -38, 1.6f, 1.1f, -1.6f, 232, 220, 194, 0.15f },
		{ 40, 33, 1.4f, 0.9f, 1.4f, 186, 160, 120, 0.0f },
	};
	Giant g = { b, (int)(sizeof b / sizeof b[0]), v, (int)(sizeof v / sizeof v[0]), 9.0f, 0.9f, 1.0f, 0.35f, 6.0f, 3.6f,
	            1.2f, 0.07f, 24.0f, 5.0f, 220, 74, 150, 148, 136, 1, 0x5a7u };
	giant(&g, out);
}
static void make_neptune(uint8_t *out)
{
	static const Band b[] = {
		{ -90, 62, 92, 172 }, { -70, 54, 84, 168 }, { -55, 44, 72, 160 }, { -42, 58, 96, 190 }, { -28, 52, 88, 184 },
		{ -15, 66, 108, 204 }, { 0, 70, 114, 210 }, { 15, 64, 106, 204 }, { 30, 56, 96, 192 }, { 50, 50, 86, 180 },
		{ 70, 58, 92, 176 }, { 90, 66, 98, 178 } };
	static const Vortex v[] = {
		{ 200, -22, 9.5f, 5.0f, 1.3f, 28, 44, 126, 0.0f },     /* Grosser Dunkler Fleck */
		{ 40, -55, 2.6f, 1.6f, 1.2f, 40, 62, 150, 0.0f },
	};
	Giant g = { b, (int)(sizeof b / sizeof b[0]), v, (int)(sizeof v / sizeof v[0]), 5.0f, 0.2f, 1.0f, 0.5f, 6.0f, 3.0f,
	            2.0f, 0.10f, 20.0f, 5.0f, 200, 72, 60, 92, 174, 0, 0x6a7u };
	giant(&g, out);
	/* weisse Begleitwolken am dunklen Fleck (Suedrand) und helle Streifen */
	cirrus(out, 0x6a8u, 38, 62, 236, 242, 255, 0.85f, 0.30f);
	{
		float c[3]; dir_of(200, -22, c);
		for (int y = 0; y < H; ++y)
			for (int x = 0; x < W; ++x)
			{
				float lat = 90 - (y + 0.5f) / H * 180, lon = (x + 0.5f) / W * 360;
				float dl = lon - 200; while (dl > 180) dl -= 360; while (dl < -180) dl += 360;
				float e = dl * cosf(-22 * PI / 180), n = lat + 22 + 4.6f;
				float v2 = expf(-(e / 8.5f) * (e / 8.5f) - (n / 1.1f) * (n / 1.1f));
				size_t i = ((size_t)y * W + x) * 3;
				out[i] = (uint8_t)lerpf(out[i], 240, v2 * 0.9f); out[i + 1] = (uint8_t)lerpf(out[i + 1], 244, v2 * 0.9f); out[i + 2] = (uint8_t)lerpf(out[i + 2], 255, v2 * 0.9f);
			}
	}
}
static void make_uranus(uint8_t *out)
{
	static const Band b[] = {
		{ -90, 196, 230, 232 }, { -60, 178, 222, 228 }, { -40, 166, 214, 224 }, { -20, 160, 210, 222 }, { 0, 156, 208, 222 },
		{ 20, 158, 210, 222 }, { 40, 164, 214, 224 }, { 55, 176, 222, 228 }, { 70, 196, 232, 234 }, { 90, 208, 238, 238 } };
	static const Vortex v[] = { { 80, 28, 1.6f, 1.0f, 1.0f, 150, 196, 214, 0.0f } };
	Giant g = { b, (int)(sizeof b / sizeof b[0]), v, 1, 7.0f, 0.0f, 1.0f, 0.25f, 5.0f, 3.0f,
	            1.0f, 0.035f, 16.0f, 6.0f, 160, 66, 204, 236, 238, 0, 0x7a7u };
	giant(&g, out);
	cirrus(out, 0x7a8u, 9, 50, 232, 250, 250, 0.6f, 0.05f);
}

/* ------------------------------------------------------------------ Felskoerper */
typedef struct { float *h, *r, *g, *b; } Rock;

static void crater(Rock *k, const float *c, float R, float depth, float fresh, float floorDark, float rays, float rimMul)
{
	float lat0 = asinf(c[1]);
	float ext = R * (rays > 0 ? 9.0f : 3.0f);
	int y0 = (int)((PI * 0.5f - (lat0 + ext)) / PI * H) - 1, y1 = (int)((PI * 0.5f - (lat0 - ext)) / PI * H) + 1;
	if (y0 < 0) { y0 = 0; }
	if (y1 > H - 1) { y1 = H - 1; }
	float lon0 = atan2f(c[2], c[0]);
	float rimH = depth * 0.35f * rimMul;
	float peak = R > 0.045f ? depth * 0.35f : 0;
	float flat = clampf((R - 0.02f) / 0.12f, 0, 1);
	/* Tangentenbasis fuer Strahlen */
	float e1[3] = { -sinf(lon0), 0, cosf(lon0) }, e2[3] = { c[1] * e1[2] - c[2] * e1[1], c[2] * e1[0] - c[0] * e1[2], c[0] * e1[1] - c[1] * e1[0] };
	float rayPh[7]; for (int j = 0; j < 7; ++j) rayPh[j] = frange(0, TAU);
	float rayF[7] = { 7, 11, 17, 23, 31, 43, 59 };
	float wob = frange(0, 100);
	for (int y = y0; y <= y1; ++y)
	{
		float lat = PI * 0.5f - (y + 0.5f) / H * PI, cl = cosf(lat);
		float span = (cl > 1e-3f) ? ext / cl : PI;
		int xs, xe;
		if (span >= PI) { xs = 0; xe = W - 1; }
		else { float lc = lon0 < 0 ? lon0 + TAU : lon0; xs = (int)((lc - span) / TAU * W) - 1; xe = (int)((lc + span) / TAU * W) + 1; }
		for (int xx = xs; xx <= xe; ++xx)
		{
			int x = (xx % W + W) % W;
			float p[3]; pix_dir(x, y, p);
			float d = acosf(clampf(p[0] * c[0] + p[1] * c[1] + p[2] * c[2], -1, 1));
			if (d > ext) continue;
			float ang = atan2f(p[0] * e2[0] + p[1] * e2[1] + p[2] * e2[2], p[0] * e1[0] + p[1] * e1[1] + p[2] * e1[2]);
			/* leicht unrunder Rand */
			float rr = d / (R * (1 + 0.06f * sinf(ang * 3 + wob) + 0.04f * sinf(ang * 5 + wob * 1.3f)));
			size_t i = (size_t)y * W + x;
			float hh;
			if (rr < 1)
			{
				float ex = 2.0f + flat * 5.0f;
				hh = -depth + (depth + rimH) * powf(rr, ex);
				if (peak > 0) hh += peak * expf(-(rr / 0.16f) * (rr / 0.16f));
				/* Terrassen an den Innenwaenden grosser Krater */
				if (flat > 0.3f) hh += depth * 0.04f * flat * sinf(rr * 40) * smooth(0.6f, 0.95f, rr);
			}
			else
			{
				hh = rimH * powf(rr, -3.2f) * (1 - smooth(2.2f, 3.0f, rr));
			}
			/* alter Untergrund wird im Krater weitgehend ersetzt */
			float rep = rr < 1 ? (1 - smooth(0.85f, 1.05f, rr)) * 0.7f : 0;
			k->h[i] = k->h[i] * (1 - rep) + hh;
			float alb = 1;
			if (fresh > 0) alb += fresh * (0.35f * expf(-powf((rr - 1) / 0.45f, 2)) + 0.18f * (rr > 1 ? powf(rr, -2.0f) : 1));
			if (floorDark > 0 && rr < 0.9f) alb *= 1 - floorDark * (1 - smooth(0.35f, 0.9f, rr));
			if (rays > 0 && rr > 1)
			{
				float s = 0;
				for (int j = 0; j < 7; ++j) s += sinf(ang * rayF[j] + rayPh[j]);
				float ray = powf(clampf(s / 4.0f, 0, 1), 2.0f);
				alb += rays * ray * powf(rr, -1.3f) * (1 - smooth(5.0f, 9.0f, rr));
			}
			k->r[i] *= alb; k->g[i] *= alb; k->b[i] *= alb;
		}
	}
}

static float randR(float rmin, float rmax, float slope)
{
	/* Potenzgesetz N(>R) ~ R^-slope */
	float u = frand();
	float a = powf(rmin, -slope), b = powf(rmax, -slope);
	return powf(a - u * (a - b), -1.0f / slope);
}
static void rand_dir(float *p) { float z = frange(-1, 1), t = frange(0, TAU), r = sqrtf(1 - z * z); p[0] = r * cosf(t); p[1] = z; p[2] = r * sinf(t); }

static void box_blur_h(const float *src, float *dst, int rad)
{
	#pragma omp parallel for
	for (int y = 0; y < H; ++y)
	{
		const float *s = src + (size_t)y * W; float *d = dst + (size_t)y * W;
		double acc = 0; for (int k = -rad; k <= rad; ++k) acc += s[(k + W) % W];
		for (int x = 0; x < W; ++x) { d[x] = (float)(acc / (2 * rad + 1)); acc += s[(x + rad + 1) % W] - s[(x - rad + W) % W]; }
	}
	float *tmp = malloc((size_t)W * H * 4); memcpy(tmp, dst, (size_t)W * H * 4);
	#pragma omp parallel for
	for (int x = 0; x < W; ++x)
	{
		for (int y = 0; y < H; ++y)
		{
			double acc = 0; int n = 0;
			for (int k = -rad; k <= rad; ++k) { int yy = y + k; if (yy < 0 || yy >= H) continue; acc += tmp[(size_t)yy * W + x]; ++n; }
			dst[(size_t)y * W + x] = (float)(acc / n);
		}
	}
	free(tmp);
}

static void rock_finish(Rock *k, uint8_t *out, float aoStrength, float hScale)
{
	const size_t N = (size_t)W * H;
	float *bl = malloc(N * 4);
	box_blur_h(k->h, bl, W / 512 + 2);
	float hmin = 1e9f, hmax = -1e9f;
	for (size_t i = 0; i < N; ++i) { if (k->h[i] < hmin) hmin = k->h[i]; if (k->h[i] > hmax) hmax = k->h[i]; }
	/* Hoehe fuer den Alpha-Kanal: sanft komprimiert, damit grosse Becken nicht alles flach machen */
	for (size_t i = 0; i < N; ++i)
	{
		float cav = bl[i] - k->h[i];
		float ao = clampf(1 - aoStrength * cav, 0.72f, 1.03f);
		float hn = (k->h[i] - hmin) / (hmax - hmin + 1e-9f);
		out[i * 4 + 0] = (uint8_t)clampf(k->r[i] * ao, 0, 255);
		out[i * 4 + 1] = (uint8_t)clampf(k->g[i] * ao, 0, 255);
		out[i * 4 + 2] = (uint8_t)clampf(k->b[i] * ao, 0, 255);
		out[i * 4 + 3] = (uint8_t)clampf(hn * 255 + 0.5f, 0, 255);
	}
	(void)hScale;
	free(bl);
}

static Rock rock_alloc(void)
{
	const size_t N = (size_t)W * H;
	Rock k = { calloc(N, 4), calloc(N, 4), calloc(N, 4), calloc(N, 4) };
	return k;
}

/* Abstand eines Punktes zu einem Grosskreisbogen a->b (Bogenmass) */
static float arc_dist(const float *p, const float *a, const float *b, float *tOut)
{
	float n[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
	float nl = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); n[0] /= nl; n[1] /= nl; n[2] /= nl;
	float off = asinf(clampf(p[0] * n[0] + p[1] * n[1] + p[2] * n[2], -1, 1));
	float ab = acosf(clampf(a[0] * b[0] + a[1] * b[1] + a[2] * b[2], -1, 1));
	float pa = acosf(clampf(p[0] * a[0] + p[1] * a[1] + p[2] * a[2], -1, 1));
	float pb = acosf(clampf(p[0] * b[0] + p[1] * b[1] + p[2] * b[2], -1, 1));
	float t = clampf((pa * pa - pb * pb + ab * ab) / (2 * ab * ab), 0, 1);
	if (tOut) *tOut = t;
	if (t <= 0 || t >= 1) return fminf(pa, pb);
	return fabsf(off);
}

static void make_mars(uint8_t *out)
{
	noise_seed(0x3a75u); rng_seed(0x3a76u);
	Rock k = rock_alloc();
	/* Grundrelief + Zweiteilung (Nord-Tiefland), Albedo */
	#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < H; ++y)
		for (int x = 0; x < W; ++x)
		{
			size_t i = (size_t)y * W + x;
			float p[3]; pix_dir(x, y, p);
			float n = fbm(p[0] * 2.2f, p[1] * 2.2f, p[2] * 2.2f, 8, 0.52f);
			float rd = ridged(p[0] * 5, p[1] * 5, p[2] * 5, 6);
			float dich = smooth(-0.15f, 0.25f, p[1] + 0.32f * fbm(p[0] * 1.4f + 4, p[1] * 1.4f, p[2] * 1.4f, 4, 0.5f));
			float hh = 0.10f * n + 0.03f * rd - 0.22f * dich;
			/* Tharsis-Aufwoelbung */
			float t[3]; dir_of(-105, 2, t);
			float dt = acosf(clampf(p[0] * t[0] + p[1] * t[1] + p[2] * t[2], -1, 1));
			hh += 0.24f * expf(-(dt / 0.55f) * (dt / 0.55f));
			k.h[i] = hh;
			/* Albedo: Rost-Orange, dunkle Regionen (Basalt/Duenen), helle Staubgebiete */
			float dark = smooth(0.05f, 0.30f, fbm(p[0] * 2.6f + 11, p[1] * 2.6f, p[2] * 2.6f, 6, 0.55f) + 0.10f * (1 - dich) * 0 - 0.08f * p[1]);
			float bright = smooth(0.08f, 0.35f, fbm(p[0] * 3.1f + 31, p[1] * 3.1f, p[2] * 3.1f, 5, 0.5f));
			float fine = fbm(p[0] * 40, p[1] * 40, p[2] * 40, 4, 0.55f);
			float r = 192, g = 112, b = 70;
			r = lerpf(r, 118, dark * 0.75f); g = lerpf(g, 76, dark * 0.75f); b = lerpf(b, 56, dark * 0.75f);
			r = lerpf(r, 222, bright * 0.5f); g = lerpf(g, 150, bright * 0.5f); b = lerpf(b, 100, bright * 0.5f);
			float f = 1 + 0.07f * fine;
			k.r[i] = r * f; k.g[i] = g * f; k.b[i] = b * f;
		}
	/* Vulkane: Olympus Mons + drei Tharsis-Schildvulkane + Elysium */
	struct { float lon, lat, R, Hh; } vol[] = { { -134, 18, 0.165f, 0.62f }, { -121, -9, 0.085f, 0.36f }, { -113, 1, 0.08f, 0.34f },
	                                           { -104, 11, 0.08f, 0.35f }, { 147, 25, 0.07f, 0.22f } };
	for (int v = 0; v < 5; ++v)
	{
		float c[3]; dir_of(vol[v].lon, vol[v].lat, c);
		#pragma omp parallel for schedule(dynamic, 8)
		for (int y = 0; y < H; ++y)
			for (int x = 0; x < W; ++x)
			{
				float p[3]; pix_dir(x, y, p);
				float d = acosf(clampf(p[0] * c[0] + p[1] * c[1] + p[2] * c[2], -1, 1));
				float r = d / vol[v].R;
				if (r > 1.6f) continue;
				size_t i = (size_t)y * W + x;
				float sh = r < 1 ? powf(1 - r, 1.25f) : 0;
				float scarp = v == 0 ? (1 - smooth(0.96f, 1.04f, r)) * 0.15f : 0;   /* Steilrand des Olympus */
				float cal = (1 - smooth(0.06f, 0.12f, r)) * 0.18f;                     /* Caldera */
				float lava = 0.012f * noise3(p[0] * 300, p[1] * 300, p[2] * 300) * sh;
				k.h[i] += vol[v].Hh * (sh + scarp) - vol[v].Hh * cal + lava;
				float a = 1 + 0.10f * sh;
				k.r[i] *= a; k.g[i] *= a; k.b[i] *= a;
			}
	}
	/* Valles Marineris: Grabenbruch ostwaerts von Tharsis, mit Seitencanyons */
	{
		float pts[][2] = { { -98, -6 }, { -88, -8 }, { -78, -10 }, { -68, -9 }, { -58, -12 }, { -48, -10 }, { -40, -6 } };
		int np = 7;
		float P[7][3]; for (int j = 0; j < np; ++j) dir_of(pts[j][0], pts[j][1], P[j]);
		#pragma omp parallel for schedule(dynamic, 8)
		for (int y = 0; y < H; ++y)
			for (int x = 0; x < W; ++x)
			{
				float p[3]; pix_dir(x, y, p);
				if (p[1] > 0.15f || p[1] < -0.45f) continue;
				float best = 9, tpos = 0;
				for (int j = 0; j + 1 < np; ++j) { float tt; float d = arc_dist(p, P[j], P[j + 1], &tt); if (d < best) { best = d; tpos = (j + tt) / (np - 1); } }
				float wid = 0.022f + 0.02f * sinf(tpos * 9.0f) * sinf(tpos * 3.0f) + 0.012f * noise3(p[0] * 30, p[1] * 30, p[2] * 30);
				wid *= smooth(0.0f, 0.12f, tpos) * (1 - smooth(0.88f, 1.0f, tpos)) * 0.7f + 0.3f;
				float side = 0.008f * (1 + ridged(p[0] * 60, p[1] * 60, p[2] * 60, 3));
				float d = best - side * 0.6f;
				if (d > wid * 2.2f) continue;
				size_t i = (size_t)y * W + x;
				float depth = 0.32f * (1 - smooth(wid * 0.55f, wid, d));
				depth += 0.03f * smooth(wid * 2.2f, wid, d);   /* Abbruchkante */
				float terr = 0.02f * sinf(d / wid * 18) * smooth(wid * 0.5f, wid, d) * (1 - smooth(wid, wid * 1.1f, d));
				k.h[i] -= depth - terr;
				float a = 1 - 0.14f * (1 - smooth(wid * 0.4f, wid, d));
				k.r[i] *= a; k.g[i] *= a * 0.97f; k.b[i] *= a * 0.95f;
			}
	}
	/* Krater: Hellas, Argyre, dann Potenzgesetz (im Nord-Tiefland seltener) */
	{
		float c[3];
		dir_of(70, -42, c); crater(&k, c, 0.34f, 0.30f, 0, 0.0f, 0, 0.6f);
		dir_of(-43, -50, c); crater(&k, c, 0.18f, 0.20f, 0, 0.0f, 0, 0.7f);
		dir_of(155, -5, c); crater(&k, c, 0.10f, 0.12f, 0, 0.05f, 0, 0.8f);
		for (int j = 0; j < 26000; ++j)
		{
			float R = randR(0.0045f, 0.09f, 1.9f);
			rand_dir(c);
			float nlow = smooth(-0.15f, 0.25f, c[1]);
			if (frand() < nlow * 0.7f) continue;
			float fresh = frand() < 0.06f ? frange(0.04f, 0.14f) : 0;
			crater(&k, c, R, 0.9f * R * (0.6f + 0.4f * frand()), fresh, 0.10f * frand(), 0, 1);
		}
	}
	/* Polkappen mit Spiraltaelern, weicher Reifsaum */
	#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < H; ++y)
		for (int x = 0; x < W; ++x)
		{
			float p[3]; pix_dir(x, y, p);
			float latD = asinf(p[1]) * 180 / PI;
			float alat = fabsf(latD);
			if (alat < 68) continue;
			size_t i = (size_t)y * W + x;
			int north = latD > 0;
			float colat = 90 - alat, th = atan2f(p[2], p[0]);
			float edge = (north ? 9.5f : 6.5f) + 2.2f * fbm(p[0] * 9, p[1] * 9, p[2] * 9, 5, 0.6f);
			float cap = 1 - smooth(edge - 0.8f, edge + 0.8f, colat + (north ? 0 : 1.5f * cosf(th)));
			float spiral = sinf(th * 1.0f * (north ? 1 : -1) * 3 + logf(colat + 0.5f) * 7.5f + 0.7f * noise3(p[0] * 20, p[1] * 20, p[2] * 20));
			float trough = smooth(0.72f, 0.95f, spiral) * smooth(1.0f, 3.0f, colat);
			float frost = (1 - smooth(edge, edge + 6, colat)) * 0.35f;
			float ice = clampf(cap * (1 - 0.65f * trough) + frost * (1 - cap), 0, 1);
			k.r[i] = lerpf(k.r[i], 238, ice); k.g[i] = lerpf(k.g[i], 234, ice); k.b[i] = lerpf(k.b[i], 228, ice);
			k.h[i] += 0.03f * cap - 0.015f * trough * cap;
		}
	rock_finish(&k, out, 2.2f, 1.0f);
	free(k.h); free(k.r); free(k.g); free(k.b);
}

static void make_moon(uint8_t *out)
{
	noise_seed(0x30a5u); rng_seed(0x30a6u);
	Rock k = rock_alloc();
	#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < H; ++y)
		for (int x = 0; x < W; ++x)
		{
			size_t i = (size_t)y * W + x;
			float p[3]; pix_dir(x, y, p);
			float n = fbm(p[0] * 2.5f, p[1] * 2.5f, p[2] * 2.5f, 8, 0.55f);
			k.h[i] = 0.08f * n;
			float f = 1 + 0.06f * fbm(p[0] * 50, p[1] * 50, p[2] * 50, 4, 0.55f) + 0.05f * n;
			k.r[i] = 172 * f; k.g[i] = 168 * f; k.b[i] = 162 * f;
		}
	/* alte Grosskrater (Hochland), dann Maria fluten, dann junge Krater */
	float c[3];
	for (int j = 0; j < 30000; ++j)
	{
		float R = randR(0.004f, 0.16f, 1.8f);
		rand_dir(c);
		crater(&k, c, R, 0.85f * R * (0.6f + 0.4f * frand()), 0, 0, 0, 1);
	}
	struct { float lon, lat, R; } mare[] = { { -16, 33, 0.21f }, { 17, 28, 0.12f }, { 31, 8, 0.15f }, { 59, 17, 0.085f }, { 51, -8, 0.11f },
	                                       { -17, -21, 0.13f }, { -50, 12, 0.30f }, { -40, -24, 0.10f }, { 4, 43, 0.09f }, { 87, -2, 0.07f } };
	const int nm = 10;
	float md[10][3]; for (int j = 0; j < nm; ++j) dir_of(mare[j].lon, mare[j].lat, md[j]);
	float *mask = calloc((size_t)W * H, 4);
	#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < H; ++y)
		for (int x = 0; x < W; ++x)
		{
			size_t i = (size_t)y * W + x;
			float p[3]; pix_dir(x, y, p);
			float m = 0, tintSel = 0;
			for (int j = 0; j < nm; ++j)
			{
				float d = acosf(clampf(p[0] * md[j][0] + p[1] * md[j][1] + p[2] * md[j][2], -1, 1)) / (mare[j].R * 1.5f);
				if (d > 2.2f) continue;
				/* unregelmaessiger Rand: grobe und feine Lappen, Buchten */
				float fq = 0.9f / mare[j].R;
				float wn = 0.95f * fbm(p[0] * fq + j * 3.1f, p[1] * fq, p[2] * fq, 5, 0.55f) + 0.25f * fbm(p[0] * fq * 4 + j, p[1] * fq * 4, p[2] * fq * 4, 4, 0.55f);
				float mj = 1 - smooth(0.78f, 1.12f, d + wn);
				if (mj > m) { m = mj; tintSel = (float)j; }
			}
			mask[i] = m;
			if (m <= 0) continue;
			float flood = -0.12f + 0.006f * noise3(p[0] * 120, p[1] * 120, p[2] * 120) + 0.01f * ridged(p[0] * 25, p[1] * 25, p[2] * 25, 3) * 0.6f;
			k.h[i] = lerpf(k.h[i], fminf(k.h[i], flood), m);
			float tint = fbm(p[0] * 8 + 3, p[1] * 8, p[2] * 8, 4, 0.5f);
			int ts = (int)tintSel;
			float warm = (ts == 1 || ts == 4 || ts == 8) ? 1.0f : 0.0f;   /* manche Maria braeunlich, andere blaeulich */
			float mott = 0.10f * ridged(p[0] * 18, p[1] * 18, p[2] * 18, 4) + 0.06f * fbm(p[0] * 60, p[1] * 60, p[2] * 60, 3, 0.5f);
			float mr = (116 + 12 * tint + 8 * warm) * (1 + mott), mg = (117 + 10 * tint + 3 * warm) * (1 + mott), mb = (124 + 5 * tint - 6 * warm) * (1 + mott);
			float edge = smooth(0.0f, 0.85f, m);
			k.r[i] = lerpf(k.r[i], mr, edge * 0.9f); k.g[i] = lerpf(k.g[i], mg, edge * 0.9f); k.b[i] = lerpf(k.b[i], mb, edge * 0.9f);
		}
	for (int j = 0; j < 9000; ++j)
	{
		float R = randR(0.003f, 0.05f, 2.0f);
		rand_dir(c);
		int x = (int)((atan2f(c[2], c[0]) < 0 ? atan2f(c[2], c[0]) + TAU : atan2f(c[2], c[0])) / TAU * W) % W;
		int y = (int)((PI * 0.5f - asinf(c[1])) / PI * H); if (y >= H) y = H - 1;
		float m = mask[(size_t)y * W + x];
		if (frand() < m * 0.6f) continue;
		crater(&k, c, R, 0.9f * R, frand() < 0.15f ? 0.14f : 0.03f, 0, 0, 1);
	}
	/* junge Strahlenkrater (Tycho, Copernicus, Kepler ...) */
	struct { float lon, lat, R, ray; } yc[] = { { -11, -43, 0.024f, 0.55f }, { -20, 10, 0.027f, 0.4f }, { -38, 8, 0.009f, 0.35f },
	                                          { 100, 30, 0.018f, 0.45f }, { -160, -20, 0.02f, 0.5f }, { 140, -50, 0.014f, 0.35f } };
	for (int j = 0; j < 6; ++j) { dir_of(yc[j].lon, yc[j].lat, c); crater(&k, c, yc[j].R, 0.9f * yc[j].R, 0.6f, 0, yc[j].ray, 1.2f); }
	free(mask);
	rock_finish(&k, out, 2.0f, 1.0f);
	free(k.h); free(k.r); free(k.g); free(k.b);
}

/* ------------------------------------------------------------------ Sonne */
static float worley(float x, float y, float z, float *second)
{
	int xi = (int)floorf(x), yi = (int)floorf(y), zi = (int)floorf(z);
	float d1 = 9, d2 = 9;
	for (int dz = -1; dz <= 1; ++dz)
		for (int dy = -1; dy <= 1; ++dy)
			for (int dx = -1; dx <= 1; ++dx)
			{
				int cx = xi + dx, cy = yi + dy, cz = zi + dz;
				uint32_t h = (uint32_t)(cx * 73856093) ^ (uint32_t)(cy * 19349663) ^ (uint32_t)(cz * 83492791);
				h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
				float fx = cx + (h & 1023) / 1023.0f, fy = cy + ((h >> 10) & 1023) / 1023.0f, fz = cz + ((h >> 20) & 1023) / 1023.0f;
				float d = (fx - x) * (fx - x) + (fy - y) * (fy - y) + (fz - z) * (fz - z);
				if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d;
			}
	*second = sqrtf(d2);
	return sqrtf(d1);
}
static void make_sun(uint8_t *out)
{
	noise_seed(0x5a1u); rng_seed(0x5f1u);
	struct { float lon, lat, R; } spots[12];
	for (int j = 0; j < 12; ++j)
	{
		if (j % 3 == 0) { spots[j].lon = frange(0, 360); spots[j].lat = (frand() < 0.5f ? -1 : 1) * frange(8, 28); spots[j].R = frange(1.6f, 3.4f); }
		else { spots[j].lon = spots[j - j % 3].lon + frange(3, 9); spots[j].lat = spots[j - j % 3].lat + frange(-2, 2); spots[j].R = frange(0.7f, 1.8f); }
	}
	#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < H; ++y)
		for (int x = 0; x < W; ++x)
		{
			size_t i = (size_t)y * W + x;
			float p[3]; pix_dir(x, y, p);
			float s2, d1 = worley(p[0] * 90, p[1] * 90, p[2] * 90, &s2);
			float gran = smooth(0.0f, 0.55f, s2 - d1);                /* helle Zellen, dunkle Fugen */
			float s3, e1 = worley(p[0] * 14, p[1] * 14, p[2] * 14, &s3);
			float sup = smooth(0.0f, 0.35f, s3 - e1);
			float n = fbm(p[0] * 6, p[1] * 6, p[2] * 6, 5, 0.55f);
			float v = 0.80f + 0.16f * gran + 0.05f * sup + 0.05f * n;
			float r = 255 * v, g = 214 * v, b = 150 * v;
			float lat = asinf(p[1]) * 180 / PI, lon = atan2f(p[2], p[0]) * 180 / PI; if (lon < 0) lon += 360;
			for (int j = 0; j < 12; ++j)
			{
				float dl = lon - spots[j].lon; while (dl > 180) dl -= 360; while (dl < -180) dl += 360;
				float e = dl * cosf(spots[j].lat * PI / 180), nn = lat - spots[j].lat;
				float d = sqrtf(e * e + nn * nn) / spots[j].R;
				if (d > 4) continue;
				float um = 1 - smooth(0.35f, 0.5f, d), pen = 1 - smooth(0.85f, 1.1f, d);
				float fil = 0.75f + 0.25f * sinf(atan2f(nn, e) * 40 + d * 6);
				float fac = expf(-powf((d - 1.8f) / 0.9f, 2)) * 0.10f;   /* Fackeln */
				float k = (1 - pen * 0.45f * fil) * (1 - um * 0.75f) + fac;
				r *= k; g *= k * (1 - 0.1f * pen); b *= k * (1 - 0.2f * pen);
			}
			out[i * 3] = (uint8_t)clampf(r, 0, 255); out[i * 3 + 1] = (uint8_t)clampf(g, 0, 255); out[i * 3 + 2] = (uint8_t)clampf(b, 0, 255);
		}
}

/* ------------------------------------------------------------------ Ringe (W x H, u = innen 1,24 .. aussen 2,25 Planetenradien) */
float ring_base(float r)   /* Grund-Deckkraft, passend zum Shader (mod_planet.glsl) */
{
	float o = 0;
	o += 0.16f * smooth(1.235f, 1.26f, r) * (1 - smooth(1.51f, 1.53f, r));                  /* C-Ring */
	o += 0.86f * smooth(1.515f, 1.545f, r) * (1 - smooth(1.935f, 1.955f, r));               /* B-Ring */
	o += 0.09f * smooth(1.95f, 1.97f, r) * (1 - smooth(2.015f, 2.03f, r));                   /* Cassini-Teilung */
	o += 0.58f * smooth(2.02f, 2.035f, r) * (1 - smooth(2.235f, 2.25f, r));                  /* A-Ring */
	return o;
}
static void make_rings(uint8_t *out)
{
	noise_seed(0x2a1u); rng_seed(0x2a2u);
	/* viele schmale Ringlein: zufaellige Kanten im radialen Profil */
	const int NR = 420;
	float rc[420], rw[420], ra[420];
	for (int j = 0; j < NR; ++j) { rc[j] = frange(1.24f, 2.25f); rw[j] = powf(frand(), 2.5f) * 0.012f + 0.0006f; ra[j] = frange(-0.35f, 0.35f); }
	for (int x = 0; x < W; ++x)
	{
		float r = 1.24f + (2.25f - 1.24f) * (x + 0.5f) / W;
		float o = ring_base(r);
		float mod = 0;
		for (int j = 0; j < NR; ++j) { float d = (r - rc[j]) / rw[j]; if (fabsf(d) < 1) mod += ra[j] * (1 - d * d * d * d); }
		float n1 = fbm(r * 120, 0.3f, 0.7f, 5, 0.6f), n2 = fbm(r * 900, 1.3f, 0.2f, 3, 0.6f);
		float k = 1 + mod + 0.30f * n1 + 0.18f * n2;
		/* B-Ring innen dichter, aussen sehr dicht; C-Ring mit Plateaus */
		if (r > 1.53f && r < 1.95f) k *= 0.85f + 0.3f * smooth(1.55f, 1.80f, r);
		if (r < 1.52f) k *= 0.8f + 0.6f * smooth(0.6f, 0.9f, 0.5f + 0.5f * sinf(r * 210));
		/* Luecken: Huygens, Encke, Keeler-nah; Maxwell im C-Ring */
		float gap = 1;
		gap *= smooth(0.0007f, 0.0022f, fabsf(r - 1.957f));
		gap *= smooth(0.0010f, 0.0030f, fabsf(r - 2.214f));
		gap *= smooth(0.0004f, 0.0012f, fabsf(r - 2.245f));
		gap *= smooth(0.0010f, 0.0025f, fabsf(r - 1.452f));
		o = clampf(o * k * gap, 0, 0.98f);
		/* Farbe: B warmes Creme, A etwas grauer, C/Cassini grau-braun */
		float cr, cg, cb;
		if (r < 1.53f) { cr = 150; cg = 138; cb = 122; }
		else if (r < 1.95f) { float t = smooth(1.55f, 1.9f, r); cr = lerpf(214, 230, t); cg = lerpf(192, 208, t); cb = lerpf(156, 170, t); }
		else if (r < 2.03f) { cr = 160; cg = 150; cb = 136; }
		else { cr = 206; cg = 192; cb = 166; }
		float v = 1 + 0.10f * n2;
		for (int y = 0; y < H; ++y)
		{
			size_t i = ((size_t)y * W + x) * 4;
			out[i] = (uint8_t)clampf(cr * v, 0, 255); out[i + 1] = (uint8_t)clampf(cg * v, 0, 255); out[i + 2] = (uint8_t)clampf(cb * v, 0, 255);
			out[i + 3] = (uint8_t)clampf(o * 255 + 0.5f, 0, 255);
		}
	}
}

/* ------------------------------------------------------------------ Erde (Heimat): Kontinente, Klimazonen, Eis, Staedte bei Nacht, Wolken */
static float land_height(const float *p)
{
	float q[3] = { p[0] + 0.35f * fbm(p[0] * 1.6f + 7, p[1] * 1.6f, p[2] * 1.6f, 4, 0.5f), p[1] + 0.35f * fbm(p[0] * 1.6f, p[1] * 1.6f + 3, p[2] * 1.6f, 4, 0.5f),
	               p[2] + 0.35f * fbm(p[0] * 1.6f, p[1] * 1.6f, p[2] * 1.6f + 5, 4, 0.5f) };
	return fbm(q[0] * 1.9f, q[1] * 1.9f, q[2] * 1.9f, 9, 0.55f) - 0.09f;
}
static void make_earth(uint8_t *out)
{
	noise_seed(0xE4u);
	#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < H; ++y)
		for (int x = 0; x < W; ++x)
		{
			size_t i = (size_t)y * W + x;
			float p[3]; pix_dir(x, y, p);
			float lat = asinf(p[1]) * 180 / PI, al = fabsf(lat);
			float h = land_height(p);
			float r, g, b, lights = 0, seaIce = 0;
			if (h < 0)
			{
				/* Meer: Flachwasser an den Kuesten tuerkis, tief dunkelblau */
				float dpt = smooth(0.0f, 0.07f, -h);
				r = lerpf(34, 6, dpt); g = lerpf(104, 26, dpt); b = lerpf(140, 68, dpt);
				float n = fbm(p[0] * 30, p[1] * 30, p[2] * 30, 3, 0.5f);
				r *= 1 + 0.05f * n; g *= 1 + 0.05f * n; b *= 1 + 0.04f * n;
				/* Meereis in hohen Breiten */
				float ice = smooth(68, 78, al + 6 * fbm(p[0] * 8, p[1] * 8, p[2] * 8, 4, 0.5f));
				r = lerpf(r, 226, ice); g = lerpf(g, 234, ice); b = lerpf(b, 240, ice);
				seaIce = ice;
			}
			else
			{
				/* Klimazonen nach Breite + Rauschen: Tropen gruen, Wuestengurtel ~25 Grad, gemaessigt, Taiga, Tundra, Eis */
				float n1 = fbm(p[0] * 5 + 11, p[1] * 5, p[2] * 5, 5, 0.5f), n2 = fbm(p[0] * 22, p[1] * 22, p[2] * 22, 4, 0.55f);
				float alj = al + 9 * n1;
				float desert = expf(-powf((alj - 24) / 9.0f, 2)) * smooth(0.0f, 0.25f, n1 + 0.15f);
				float trop = 1 - smooth(8, 20, alj);
				float boreal = smooth(48, 58, alj) * (1 - smooth(64, 70, alj));
				float tundra = smooth(62, 70, alj);
				float ice = smooth(72, 80, alj) + smooth(0.30f, 0.42f, h) * 0.8f;   /* Polkappen, Gletscher im Hochgebirge */
				r = 96; g = 120; b = 62;                                    /* gemaessigt */
				r = lerpf(r, 40, trop); g = lerpf(g, 92, trop); b = lerpf(b, 38, trop);
				r = lerpf(r, 32, boreal); g = lerpf(g, 66, boreal); b = lerpf(b, 40, boreal);
				r = lerpf(r, 128, tundra); g = lerpf(g, 122, tundra); b = lerpf(b, 102, tundra);
				r = lerpf(r, 206, desert); g = lerpf(g, 170, desert); b = lerpf(b, 118, desert);
				float mount = smooth(0.18f, 0.34f, h + 0.06f * ridged(p[0] * 9, p[1] * 9, p[2] * 9, 5));
				r = lerpf(r, 112, mount * 0.7f); g = lerpf(g, 98, mount * 0.7f); b = lerpf(b, 84, mount * 0.7f);
				ice = clampf(ice, 0, 1);
				r = lerpf(r, 236, ice); g = lerpf(g, 240, ice); b = lerpf(b, 244, ice);
				float f = 1 + 0.10f * n2;
				r *= f; g *= f; b *= f;
				/* Staedte: Kuestennaehe, gemaessigte/subtropische Breiten, Ballungen + Verbindungslinien */
				float coast = 1 - smooth(0.0f, 0.12f, h);
				float clim = (1 - smooth(55, 65, al)) * (1 - 0.7f * desert) * (1 - ice);
				float cl = fbm(p[0] * 26 + 5, p[1] * 26, p[2] * 26, 5, 0.6f);
				float dots = powf(clampf(fbm(p[0] * 140, p[1] * 140, p[2] * 140, 3, 0.5f) + 0.35f, 0, 1), 2.5f);
				float roads = expf(-powf(fbm(p[0] * 40 + 1, p[1] * 40, p[2] * 40, 4, 0.5f) / 0.025f, 2)) * 0.35f;
				lights = clampf((smooth(0.0f, 0.30f, cl) * (0.4f + 0.6f * coast) * 2.4f) * (dots * 1.6f + roads), 0, 1) * clim;
			}
			out[i * 4] = (uint8_t)clampf(r, 0, 255); out[i * 4 + 1] = (uint8_t)clampf(g, 0, 255); out[i * 4 + 2] = (uint8_t)clampf(b, 0, 255);
			/* Alpha: Meer 0 (spiegelt), Land/Meereis 0,25 .. 1 = Lichter der Staedte bei Nacht (mod_planet.glsl Art 9) */
			float a = (h < 0) ? 0.25f * smooth(0.3f, 0.7f, seaIce) : 0.25f + 0.75f * lights;
			out[i * 4 + 3] = (uint8_t)clampf(a * 255 + 0.5f, 0, 255);
		}
}
static void make_clouds(uint8_t *out)
{
	noise_seed(0xC10u);
	#pragma omp parallel for schedule(dynamic, 8)
	for (int y = 0; y < H; ++y)
		for (int x = 0; x < W; ++x)
		{
			size_t i = (size_t)y * W + x;
			float p[3]; pix_dir(x, y, p);
			float lat = asinf(p[1]) * 180 / PI, al = fabsf(lat);
			/* Wirbel: Drehung der Abtastung um Tiefdruckzentren in den mittleren Breiten (Spiralen) */
			float q[3] = { p[0], p[1], p[2] };
			for (int k = 0; k < 9; ++k)
			{
				float clon = (k * 41.0f + 13) * PI / 180, clat = ((k & 1) ? 1 : -1) * (38 + (k * 7) % 20) * PI / 180;
				float c[3] = { cosf(clat) * cosf(clon), sinf(clat), cosf(clat) * sinf(clon) };
				float d = acosf(clampf(p[0] * c[0] + p[1] * c[1] + p[2] * c[2], -1, 1));
				float ang = ((k & 1) ? 1 : -1) * 1.5f * expf(-d * d / 0.045f);
				if (fabsf(ang) < 1e-3f) continue;
				/* Drehung von q um die Achse c (Rodrigues) */
				float cs = cosf(ang), sn = sinf(ang), dt = q[0] * c[0] + q[1] * c[1] + q[2] * c[2];
				float cr[3] = { c[1] * q[2] - c[2] * q[1], c[2] * q[0] - c[0] * q[2], c[0] * q[1] - c[1] * q[0] };
				for (int j = 0; j < 3; ++j) q[j] = q[j] * cs + cr[j] * sn + c[j] * dt * (1 - cs);
			}
			float n = fbm(q[0] * 3.2f, q[1] * 6.5f, q[2] * 3.2f, 8, 0.55f);
			float fine = fbm(q[0] * 30, q[1] * 50, q[2] * 30, 4, 0.55f);
			/* Bewoelkung nach Breite: Tropen-Band (ITCZ), Subtropen klarer, Sturmbahnen 45-65 Grad */
			float band = 0.10f * expf(-powf(lat / 7.0f, 2)) - 0.10f * expf(-powf((al - 24) / 8.0f, 2)) + 0.12f * expf(-powf((al - 55) / 10.0f, 2));
			float c = smooth(-0.04f, 0.30f, n + band + 0.10f * fine);
			c *= 0.85f + 0.15f * fine;
			out[i * 4] = 255; out[i * 4 + 1] = 255; out[i * 4 + 2] = 255;
			out[i * 4 + 3] = (uint8_t)clampf(c * 235, 0, 255);
		}
}

int main(int argc, char **argv)
{
	if (argc < 5) { fprintf(stderr, "planetgen KIND OUT.raw W H\n"); return 1; }
	const char *kind = argv[1];
	W = atoi(argv[3]); H = atoi(argv[4]);
	int ch = (!strcmp(kind, "mars") || !strcmp(kind, "moon") || !strcmp(kind, "rings") || !strcmp(kind, "earth") || !strcmp(kind, "clouds")) ? 4 : 3;
	uint8_t *out = calloc((size_t)W * H * ch, 1);
	if (!strcmp(kind, "jupiter")) make_jupiter(out);
	else if (!strcmp(kind, "saturn")) make_saturn(out);
	else if (!strcmp(kind, "neptune")) make_neptune(out);
	else if (!strcmp(kind, "uranus")) make_uranus(out);
	else if (!strcmp(kind, "mars")) make_mars(out);
	else if (!strcmp(kind, "moon")) make_moon(out);
	else if (!strcmp(kind, "sun")) make_sun(out);
	else if (!strcmp(kind, "rings")) make_rings(out);
	else if (!strcmp(kind, "earth")) make_earth(out);
	else if (!strcmp(kind, "clouds")) make_clouds(out);
	else { fprintf(stderr, "unbekannt: %s\n", kind); return 1; }
	FILE *f = fopen(argv[2], "wb"); fwrite(out, 1, (size_t)W * H * ch, f); fclose(f);
	free(out);
	return 0;
}
