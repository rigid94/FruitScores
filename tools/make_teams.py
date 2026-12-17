#!/usr/bin/env python3
"""make_teams.py [teams_gen.h] - the table of teams the app searches, from ESPN's team lists (one request a league).
Run it again before a release: leagues promote, relegate and expand."""
import os, sys, unicodedata
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from leagues import LEAGUES, BASE, get

def fold(s):
    s = unicodedata.normalize('NFKD', s.replace('ø', 'o').replace('Ø', 'O').replace('ß', 'ss').replace('ı', 'i'))
    s = ''.join(c if c.isascii() and c.isalnum() else ' ' for c in s if not unicodedata.combining(c) and c not in "'’.")
    return ' '.join(s.lower().split())
def c_str(s): return '"' + ''.join(c if 32 <= ord(c) < 127 and c not in '"\\' else ''.join('\\%03o' % b for b in c.encode()) for c in s) + '"'

def main(out):
    teams = {}
    for i, (key, path, group) in enumerate(LEAGUES):
        rows = [t['team'] for t in get(BASE + path + '/teams?limit=1000')['sports'][0]['leagues'][0]['teams']]
        if not rows: sys.exit('no teams for ' + key)
        for t in rows:
            k = (group, int(t['id']))
            words = []
            for part in (t.get('displayName'), t.get('location'), t.get('name'), t.get('shortDisplayName'), t.get('abbreviation'), t.get('nickname')):
                for w in fold(part or '').split():
                    if w not in words: words.append(w)
            e = teams.setdefault(k, [t['displayName'], t.get('abbreviation') or '', 0, ' '.join(words)])
            e[2] |= 1 << i
        print('%-10s %d' % (key, len(rows)))
    rows = sorted(((k, v) for k, v in teams.items()), key=lambda r: (r[0][0], fold(r[1][0])))
    with open(out, 'w', encoding='utf-8', newline='\n') as f:
        f.write('// teams_gen.h - made by tools/make_teams.py from ESPN\'s team lists: don\'t edit.\n'
                '// group: where the id is unique; leagues: bit i = LEAGUES[i] (source.h); words: what the search looks at\n'
                'struct team { int group, id; unsigned leagues; const char *name, *abbr, *words; };\n'
                'static const struct team TEAMS[] = {\n')
        for (g, i), (name, ab, mask, words) in rows: f.write('{%d,%d,0x%x,%s,%s,%s},\n' % (g, i, mask, c_str(name), c_str(ab), c_str(words)))
        f.write('};\n#define TEAMS_N %d\n' % len(rows))
    print(len(rows), 'teams ->', out)
if __name__ == '__main__': main(sys.argv[1] if len(sys.argv) > 1 else 'teams_gen.h')
