#!/usr/bin/env python3
"""record.py OUT.jsonl LEAGUE [LEAGUE ...] [--minutes 240] [--every 15] [--games 3]
Records ESPN's answers while games are played, for replay.py and the tests. LEAGUE: a key from leagues.py (nfl, nba...).
Each league's board is asked for every 5 minutes, up to --games live games every --every seconds; one request at a time,
12 a minute at most. One line for each answer that changed: {"t": unix seconds, "path": "/apis/...", "body": {...}}.
It stops after --minutes, or once games it saw live are all over."""
import argparse, json, os, sys, time
from urllib.parse import urlsplit
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from leagues import LEAGUES, BASE, EXTRA, get

def main():
    a = argparse.ArgumentParser(); a.add_argument('out'); a.add_argument('leagues', nargs='+')
    a.add_argument('--minutes', type=float, default=240); a.add_argument('--every', type=float, default=15); a.add_argument('--games', type=int, default=3); a.add_argument('--per', type=int, default=99, help='live games of one league at most')
    a = a.parse_args(); paths = {k: p for k, p, _ in LEAGUES}
    bad = [k for k in a.leagues if k not in paths]
    if bad: sys.exit('no such league: ' + ', '.join(bad))
    end = time.time() + a.minutes * 60; last = {}; games = {}; board_due = {k: 0 for k in a.leagues}; seen_live = False
    with open(a.out, 'a', encoding='utf-8', newline='\n') as f:
        def ask(url):
            t = time.time()
            try: body = get(url)
            except Exception as e: print(time.strftime('%H:%M:%S'), 'failed:', e, flush=True); time.sleep(30); return None
            p = urlsplit(url); path = p.path + ('?' + p.query if p.query else ''); s = json.dumps(body, ensure_ascii=False, sort_keys=True)
            if last.get(path) != s: last[path] = s; f.write(json.dumps({'t': round(t, 1), 'path': path, 'body': body}, ensure_ascii=False) + '\n'); f.flush()
            time.sleep(max(0, 5 - (time.time() - t)))
            return body
        while time.time() < end:
            now = time.time(); did = False
            for k in a.leagues:
                if now >= board_due[k]:
                    board_due[k] = now + 300; did = True; b = ask(BASE + paths[k] + '/scoreboard' + EXTRA.get(k, ''))
                    for e in (b or {}).get('events', []):
                        st = e['status']['type']['state']
                        if st == 'in' and (k, e['id']) not in games and len(games) < a.games and sum(g[0] == k for g in games) < a.per: games[(k, e['id'])] = 0; seen_live = True; print('recording', e['name'], flush=True)
            for (k, i), due in list(games.items()):
                if now < due: continue
                did = True; games[(k, i)] = now + a.every; e = ask(BASE + paths[k] + '/scoreboard/' + i)
                if e:
                    s = e['status']; print(time.strftime('%H:%M:%S'), e.get('shortName'), [c.get('score') for c in e['competitions'][0]['competitors']], s['type'].get('name'), s['type'].get('shortDetail'), flush=True)
                    if s['type']['state'] == 'post': del games[(k, i)]
            if seen_live and not games: print('all over'); break
            if not did: time.sleep(1)
if __name__ == '__main__': main()
