"""seqbuild.py [video|audio|mux|pack|all] - Zwischensequenzen (sequences.wz) fuer das Spiel des Nutzers bauen (Wunsch 18.11. 17:30:
"oder du erlaubst mir, die offiziellen Videos herunterzuladen - ja erlaube ich"; Sourceforge ist von hier gesperrt, die verlustfreien
Original-Dekodierungen samt Schnittlisten liegen aber im Projekt wz-sequences).

Nur DATEN aus wz-sequences werden gelesen (stage_b-Videos/Ton/Schnittlisten, recipes/keyframes.json) - kein Code von dort.
Wie die Stufe "standard" der offiziellen Pakete (Pegel auf TV-Bereich, 2x spline36 + leichtes Entbanden, VP9 + Opus, Sprachspuren
eng/fre/ger, Schnittlisten), aber schneller: 1 Durchgang, -cpu-used 4, CRF 30 (2 Prozessorkerne hier). Ausgabe /home/claude/w/seqpack/."""
import os, sys, json, glob, shutil, subprocess, zipfile
from concurrent.futures import ThreadPoolExecutor

R = '/home/claude/warzone2100/wz-sequences'
STAGE_B = R + '/stage_b'
OUT = '/home/claude/w/seqpack'
CRF = 30
PACK_EXCLUDE = {'c001'}          # das obere c001 benutzt das Spiel nicht (das Intro ist cam1/c001)
LANGS = {'eng': 'English', 'fre': 'Français', 'ger': 'Deutsch'}
LEVELS = 'format=yuv420p10le,scale=in_range=pc:out_range=tv,setparams=range=tv'
TAGS = 'setparams=range=tv:colorspace=smpte170m:color_primaries=smpte170m:color_trc=smpte170m'
BITEXACT = ['-fflags', '+bitexact', '-flags', '+bitexact']
VP9 = ['-c:v', 'libvpx-vp9', '-b:v', '0', '-deadline', 'good', '-cpu-used', '4', '-row-mt', '1', '-tile-columns', '0',
       '-auto-alt-ref', '1', '-lag-in-frames', '25', '-g', '250',
       '-color_range', 'tv', '-colorspace', 'smpte170m', '-color_primaries', 'smpte170m', '-color_trc', 'smpte170m']
# Videos mit Vollbild-Rauschen: Bitrate begrenzt (wie im offiziellen Paket)
RC = {'cam3/cam3bg': ['-b:v', '3000k'], 'cam1/c001end': ['-b:v', '3226k', '-maxrate', '3000k'], 'cam2/cam2int1': ['-b:v', '2132k', '-maxrate', '3000k']}
OPUS = ['-c:a', 'libopus', '-vbr', 'on', '-compression_level', '10', '-frame_duration', '20', '-application', 'lowdelay', '-cutoff', '12000']
AF = 'aresample=48000:resampler=soxr:precision=28'
KEYS = json.load(open(R + '/recipes/keyframes.json'))


def run(cmd):
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode:
        raise RuntimeError(' '.join(cmd[:8]) + ': ' + p.stderr[-600:])
    return p.stdout


def probe(path, entries, sel='v'):
    return json.loads(run(['ffprobe', '-v', 'error', '-select_streams', sel, '-show_entries', entries, '-of', 'json', path]))


def split(name):
    base, _, ext = os.path.basename(name).partition('.')
    return os.path.join(os.path.dirname(name), base), (ext or None)


def videos():
    d = STAGE_B + '/video'
    names = (os.path.relpath(os.path.join(r, f), d)[:-4] for r, _, fs in os.walk(d) for f in fs if f.endswith('.mkv'))
    return sorted(n for n in names if split(n)[0] not in PACK_EXCLUDE)


def edit_list(seq):
    p = f'{STAGE_B}/edits/{seq}.edits.json'
    return json.load(open(p)) if os.path.exists(p) else None


def audio_langs(name):
    seq, v = split(name); tracks = (edit_list(seq) or {}).get('tracks', {})
    webm = os.path.basename(name) + '.webm'
    if v is None:
        langs = ['eng'] + [l for l in ('fre', 'ger') if 'video' not in tracks.get(l, {})]
    else:
        langs = [l for l in ('eng', 'fre', 'ger') if tracks.get(l, {}).get('video') == webm]
    return [(l, f'{STAGE_B}/audio/{seq}.{l}.flac') for l in langs if os.path.exists(f'{STAGE_B}/audio/{seq}.{l}.flac')]


def keyframes(name):
    seq, v = split(name)
    if v is None:
        return sorted(set([0.0] + KEYS.get(seq, [])))
    return [0.0]


def video_one(name):
    out = f'{OUT}/_video/{name}.webm'
    if os.path.exists(out):
        return name + ' (schon da)'
    os.makedirs(os.path.dirname(out), exist_ok=True)
    src = f'{STAGE_B}/video/{name}.mkv'
    s = probe(src, 'stream=width,height')['streams'][0]; w, h = s['width'], s['height']
    vf = (f"{LEVELS},format=yuv420p10le,zscale=w={2 * w}:h={2 * h}:filter=spline36,"
          f"deband=1thr=0.010:2thr=0.012:3thr=0.012:range=8:blur=1,zscale=dither=error_diffusion,format=yuv420p,{TAGS}")
    kf = ','.join(f'{x:.3f}' for x in keyframes(name))
    vp9 = list(VP9)
    if name in RC:
        i = vp9.index('-b:v'); vp9[i:i + 2] = RC[name]
    run(['ffmpeg', '-v', 'error', '-y', '-i', src, '-vf', vf, *vp9, '-crf', str(CRF), '-threads', '1', '-force_key_frames', kf,
         '-an', *BITEXACT, out + '.tmp.webm'])
    os.replace(out + '.tmp.webm', out)
    return '%s %.2f MB' % (name, os.path.getsize(out) / 1e6)


def channels(path):
    return probe(path, 'stream=channels', 'a')['streams'][0]['channels']


def audio_one(seq_lang):
    out = f'{OUT}/_audio/{seq_lang}.webm'
    if os.path.exists(out):
        return
    os.makedirs(os.path.dirname(out), exist_ok=True)
    fl = f'{STAGE_B}/audio/{seq_lang}.flac'
    br = 48 if channels(fl) == 1 else 80
    run(['ffmpeg', '-v', 'error', '-y', '-i', fl, '-af', AF, *OPUS, '-b:a', f'{br}k', *BITEXACT, out + '.tmp.webm'])
    os.replace(out + '.tmp.webm', out)


def mux_one(name):
    out = f'{OUT}/sequences/{name}.webm'; os.makedirs(os.path.dirname(out), exist_ok=True)
    seq, _ = split(name); tracks = audio_langs(name)
    cmd = ['ffmpeg', '-v', 'error', '-y', '-i', f'{OUT}/_video/{name}.webm']
    for l, _ in tracks:
        cmd += ['-i', f'{OUT}/_audio/{seq}.{l}.webm']
    cmd += ['-map', '0:v'] + sum((['-map', f'{k + 1}:a'] for k in range(len(tracks))), []) + ['-c', 'copy']
    for k, (l, _) in enumerate(tracks):
        cmd += [f'-metadata:s:a:{k}', f'language={l}', f'-metadata:s:a:{k}', f'title={LANGS[l]}', f'-disposition:a:{k}', 'default' if k == 0 else '0']
    run(cmd + ['-metadata:s:v:0', 'language=und', '-disposition:v:0', 'default', *BITEXACT, out + '.tmp.webm'])
    os.replace(out + '.tmp.webm', out)


def zip_entry(name, is_dir=False):
    zi = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
    zi.create_system = 3
    zi.external_attr = (0o40755 << 16) | 0x10 if is_dir else 0o100644 << 16
    zi.compress_type = zipfile.ZIP_STORED
    return zi


def main(step):
    names = videos()
    if step in ('video', 'all'):
        order = sorted(names, key=lambda n: -os.path.getsize(f'{STAGE_B}/video/{n}.mkv'))
        with ThreadPoolExecutor(2) as ex:
            for k, r in enumerate(ex.map(video_one, order), 1):
                print('[%d/%d] %s' % (k, len(names), r), flush=True)
    if step in ('audio', 'all'):
        need = sorted({f'{split(n)[0]}.{l}' for n in names for l, _ in audio_langs(n)})
        with ThreadPoolExecutor(2) as ex:
            list(ex.map(audio_one, need))
        print(len(need), 'Tonspuren', flush=True)
    if step in ('mux', 'all'):
        for n in names:
            mux_one(n)
        seqs = {split(n)[0] for n in names}
        for p in glob.glob(f'{STAGE_B}/edits/**/*.edits.json', recursive=True):
            rel = os.path.relpath(p, f'{STAGE_B}/edits')
            if rel[:-len('.edits.json')] in seqs:
                dst = f'{OUT}/sequences/{rel}'; os.makedirs(os.path.dirname(dst), exist_ok=True); shutil.copyfile(p, dst)
        print('gemuxt', len(names), flush=True)
    if step in ('pack', 'all'):
        z = f'{OUT}/sequences.wz'
        ents = sorted(os.path.relpath(p, OUT) for p in glob.glob(f'{OUT}/sequences/**/*', recursive=True))
        with zipfile.ZipFile(z + '.tmp', 'w', zipfile.ZIP_STORED) as zf:
            zf.writestr(zip_entry('sequences/', True), b'')
            for rel in ents:
                if os.path.isdir(f'{OUT}/{rel}'):
                    zf.writestr(zip_entry(rel + '/', True), b'')
                else:
                    zf.writestr(zip_entry(rel), open(f'{OUT}/{rel}', 'rb').read())
            for f in ('COPYING', 'COPYING.README'):
                zf.writestr(zip_entry(f), open(f'{R}/{f}', 'rb').read())
        os.replace(z + '.tmp', z)
        print(z, '%.1f MB' % (os.path.getsize(z) / 1e6))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'all')
