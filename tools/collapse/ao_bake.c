/* Umgebungsverdeckung fuer die Modell-Generatoren (Collapse Protocol, tools/collapse): Strahlen gegen die eigenen Dreiecke
 * (Hierarchie aus Begrenzungsquadern) und optional eine Bodenebene. Ersatz fuer die numpy-Schleife bei grossen Modellen
 * (Gebaeude mit einigen tausend Dreiecken).
 * Aufruf: ao_bake <tris.f32> <samples.f32> <out.f32> <maxd> <dirs> <groundY|nan>
 *   tris.f32: n * 9 float (drei Ecken), samples.f32: m * 6 float (Lage, Normale), out.f32: m float (1 = frei, 0 = verdeckt)
 * Bauen: gcc -O3 -march=native -ffast-math -o ao_bake ao_bake.c -lm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { float v0[3], e1[3], e2[3]; float lo[3], hi[3], c[3]; } Tri;
typedef struct { float lo[3], hi[3]; int left, right, first, count; } Node;

static Tri *T; static int nT;
static Node *N; static int nN;
static int *idx;

static void bounds(int first, int count, float *lo, float *hi)
{
	for (int k = 0; k < 3; ++k) { lo[k] = 1e30f; hi[k] = -1e30f; }
	for (int i = first; i < first + count; ++i)
	{
		const Tri *t = &T[idx[i]];
		for (int k = 0; k < 3; ++k) { if (t->lo[k] < lo[k]) lo[k] = t->lo[k]; if (t->hi[k] > hi[k]) hi[k] = t->hi[k]; }
	}
}

static int axisK;
static int cmpTri(const void *a, const void *b)
{
	const float ca = T[*(const int *)a].c[axisK], cb = T[*(const int *)b].c[axisK];
	return (ca < cb) ? -1 : (ca > cb);
}

static int build(int first, int count)
{
	const int me = nN++;
	Node *n = &N[me];
	bounds(first, count, n->lo, n->hi);
	n->first = first; n->count = count; n->left = n->right = -1;
	if (count <= 4) { return me; }
	int ax = 0;
	float ext = n->hi[0] - n->lo[0];
	for (int k = 1; k < 3; ++k) { if (n->hi[k] - n->lo[k] > ext) { ext = n->hi[k] - n->lo[k]; ax = k; } }
	axisK = ax;
	qsort(idx + first, (size_t)count, sizeof(int), cmpTri);
	const int half = count / 2;
	const int l = build(first, half);
	const int r = build(first + half, count - half);
	N[me].left = l; N[me].right = r; N[me].count = 0;
	return me;
}

static int hitBox(const float *lo, const float *hi, const float *o, const float *inv, float tmax)
{
	float t0 = 0.f, t1 = tmax;
	for (int k = 0; k < 3; ++k)
	{
		float a = (lo[k] - o[k]) * inv[k], b = (hi[k] - o[k]) * inv[k];
		if (a > b) { float s = a; a = b; b = s; }
		if (a > t0) t0 = a;
		if (b < t1) t1 = b;
		if (t0 > t1) return 0;
	}
	return 1;
}

static float trace(const float *o, const float *d, float tmax)
{
	float inv[3];
	for (int k = 0; k < 3; ++k) { inv[k] = 1.f / (fabsf(d[k]) > 1e-12f ? d[k] : (d[k] < 0 ? -1e-12f : 1e-12f)); }
	int stack[128]; int sp = 0; stack[sp++] = 0;
	float best = tmax;
	while (sp)
	{
		const Node *n = &N[stack[--sp]];
		if (!hitBox(n->lo, n->hi, o, inv, best)) continue;
		if (n->left < 0)
		{
			for (int i = n->first; i < n->first + n->count; ++i)
			{
				const Tri *t = &T[idx[i]];
				const float pv[3] = { d[1] * t->e2[2] - d[2] * t->e2[1], d[2] * t->e2[0] - d[0] * t->e2[2], d[0] * t->e2[1] - d[1] * t->e2[0] };
				const float det = t->e1[0] * pv[0] + t->e1[1] * pv[1] + t->e1[2] * pv[2];
				if (fabsf(det) < 1e-12f) continue;
				const float id = 1.f / det;
				const float tv[3] = { o[0] - t->v0[0], o[1] - t->v0[1], o[2] - t->v0[2] };
				const float u = (tv[0] * pv[0] + tv[1] * pv[1] + tv[2] * pv[2]) * id;
				if (u < 0.f || u > 1.f) continue;
				const float qv[3] = { tv[1] * t->e1[2] - tv[2] * t->e1[1], tv[2] * t->e1[0] - tv[0] * t->e1[2], tv[0] * t->e1[1] - tv[1] * t->e1[0] };
				const float v = (d[0] * qv[0] + d[1] * qv[1] + d[2] * qv[2]) * id;
				if (v < 0.f || u + v > 1.f) continue;
				const float tt = (t->e2[0] * qv[0] + t->e2[1] * qv[1] + t->e2[2] * qv[2]) * id;
				if (tt > 1e-3f && tt < best) best = tt;
			}
		}
		else if (sp < 126)
		{
			stack[sp++] = n->left; stack[sp++] = n->right;
		}
	}
	return best;
}

static float *readAll(const char *path, long *count)
{
	FILE *f = fopen(path, "rb");
	if (!f) { perror(path); exit(1); }
	fseek(f, 0, SEEK_END); const long sz = ftell(f); fseek(f, 0, SEEK_SET);
	float *p = (float *)malloc((size_t)sz + 16);
	if (fread(p, 1, (size_t)sz, f) != (size_t)sz) { perror(path); exit(1); }
	fclose(f);
	*count = sz / 4;
	return p;
}

int main(int argc, char **argv)
{
	if (argc < 7) { fprintf(stderr, "ao_bake tris samples out maxd dirs groundY\n"); return 1; }
	long nt, ns;
	float *tri = readAll(argv[1], &nt);
	float *smp = readAll(argv[2], &ns);
	const float maxd = (float)atof(argv[4]);
	const int dirs = atoi(argv[5]);
	const int useGround = strcmp(argv[6], "nan") != 0;
	const float gy = useGround ? (float)atof(argv[6]) : 0.f;
	nT = (int)(nt / 9);
	T = (Tri *)malloc(sizeof(Tri) * (size_t)(nT + 1));
	idx = (int *)malloc(sizeof(int) * (size_t)(nT + 1));
	for (int i = 0; i < nT; ++i)
	{
		const float *p = tri + 9 * i;
		Tri *t = &T[i];
		for (int k = 0; k < 3; ++k)
		{
			t->v0[k] = p[k]; t->e1[k] = p[3 + k] - p[k]; t->e2[k] = p[6 + k] - p[k];
			float lo = p[k], hi = p[k];
			lo = fminf(lo, fminf(p[3 + k], p[6 + k]));
			hi = fmaxf(hi, fmaxf(p[3 + k], p[6 + k]));
			t->lo[k] = lo; t->hi[k] = hi; t->c[k] = (lo + hi) * 0.5f;
		}
		idx[i] = i;
	}
	N = (Node *)malloc(sizeof(Node) * (size_t)(2 * nT + 2));
	nN = 0;
	if (nT > 0) build(0, nT);
	const int m = (int)(ns / 6);
	float *out = (float *)malloc(sizeof(float) * (size_t)(m + 1));
	/* Halbkugel-Richtungen (kosinusgewichtet, geschichtet) */
	float (*H)[3] = malloc(sizeof(float) * 3 * (size_t)dirs);
	unsigned s = 12345u;
	for (int i = 0; i < dirs; ++i)
	{
		s = s * 1664525u + 1013904223u; const float r1 = (float)(s >> 8) / 16777216.f;
		s = s * 1664525u + 1013904223u; const float r2 = (float)(s >> 8) / 16777216.f;
		const float u1 = (i + r1) / dirs, ph = 6.2831853f * r2, r = sqrtf(u1);
		H[i][0] = r * cosf(ph); H[i][1] = r * sinf(ph); H[i][2] = sqrtf(fmaxf(0.f, 1.f - u1));
	}
	for (int j = 0; j < m; ++j)
	{
		const float *q = smp + 6 * j;
		float n[3] = { q[3], q[4], q[5] };
		float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
		if (l < 1e-9f) { out[j] = 1.f; continue; }
		n[0] /= l; n[1] /= l; n[2] /= l;
		float up[3] = { 0.f, 1.f, 0.f };
		if (fabsf(n[1]) > 0.9f) { up[0] = 1.f; up[1] = 0.f; }
		float a[3] = { n[1] * up[2] - n[2] * up[1], n[2] * up[0] - n[0] * up[2], n[0] * up[1] - n[1] * up[0] };
		l = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); a[0] /= l; a[1] /= l; a[2] /= l;
		const float b[3] = { n[1] * a[2] - n[2] * a[1], n[2] * a[0] - n[0] * a[2], n[0] * a[1] - n[1] * a[0] };
		const float o[3] = { q[0] + n[0] * 0.05f, q[1] + n[1] * 0.05f, q[2] + n[2] * 0.05f };
		float occ = 0.f;
		/* je Messpunkt gedreht (kein gleiches Muster auf Nachbartexeln) */
		const float rot = (float)((j * 2654435761u) >> 8) / 16777216.f * 6.2831853f, cr = cosf(rot), sr = sinf(rot);
		for (int i = 0; i < dirs; ++i)
		{
			const float hx = H[i][0] * cr - H[i][1] * sr, hy = H[i][0] * sr + H[i][1] * cr;
			const float d[3] = { a[0] * hx + b[0] * hy + n[0] * H[i][2], a[1] * hx + b[1] * hy + n[1] * H[i][2], a[2] * hx + b[2] * hy + n[2] * H[i][2] };
			float t = trace(o, d, maxd);
			if (useGround && d[1] < -1e-4f)
			{
				const float g = (gy - o[1]) / d[1];
				if (g > 0.f && g < t) t = g;
			}
			if (t < maxd) occ += 1.f - (t / maxd) * (t / maxd);
		}
		out[j] = 1.f - occ / dirs;
	}
	FILE *f = fopen(argv[3], "wb");
	fwrite(out, sizeof(float), (size_t)m, f);
	fclose(f);
	return 0;
}
