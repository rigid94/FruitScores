#!/usr/bin/env python3
"""trim.py DIR_WITH_SAVED_ANSWERS - rewrites testdata/ from ESPN's answers saved on 2026-12-17: a few games each, only the
fields the app reads and a few it must skip. No game was being played then, so the *_live.json files are MADE from those
games (state, clock, scores and a last play put in by hand); what a live answer really holds is yet to be recorded."""
import copy, gzip, json, os, sys
SRC, OUT = sys.argv[1], os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'testdata')
def load(n): return json.load(open(os.path.join(SRC, n + '.json'), encoding='utf-8'))['events']
def pick(d, *ks): return {k: d[k] for k in ks if k in d}
def trim(e):
    c = e['competitions'][0]; o = pick(e, 'id', 'uid', 'date', 'name', 'shortName'); o['season'] = e.get('season')
    k = pick(c, 'id', 'date', 'timeValid', 'neutralSite', 'broadcasts', 'format', 'situation')
    k['venue'] = pick(c.get('venue', {}), 'id', 'fullName', 'address')
    k['competitors'] = [dict(pick(x, 'id', 'homeAway', 'winner', 'score', 'linescores', 'shootoutScore'), team=pick(x['team'], 'id', 'abbreviation', 'displayName', 'shortDisplayName', 'name')) for x in c['competitors']]
    if 'details' in c: k['details'] = [dict(pick(x, 'type', 'clock', 'scoringPlay', 'shootout', 'ownGoal', 'penaltyKick', 'redCard'), team=pick(x.get('team', {}), 'id'), athletesInvolved=[pick(a, 'id', 'displayName') for a in x.get('athletesInvolved', [])]) for x in c['details']]
    o['competitions'] = [k]; o['status'] = e['status']; return o
def save(n, ev): json.dump({'leagues': [{'id': '0'}], 'events': ev} if isinstance(ev, list) else ev, open(os.path.join(OUT, n + '.json'), 'w', encoding='utf-8', newline='\n'), ensure_ascii=False, indent=1)
def live(e, name, period, clock, detail, away, home, last=None):
    e = copy.deepcopy(e); s = e['status']; s.update(period=period, displayClock=clock); s['type'] = {'id': '2', 'name': name, 'state': 'in', 'completed': False, 'description': 'In Progress', 'detail': detail, 'shortDetail': detail}
    for x in e['competitions'][0]['competitors']: v = away if x['homeAway'] == 'away' else home; x['score'] = str(sum(v)); x['linescores'] = [{'value': float(n), 'period': i + 1} for i, n in enumerate(v)]
    if last: e['competitions'][0]['situation'] = {'lastPlay': {'id': '1', 'text': last}}
    return e
nfl, nba, nhl, soc, cfb, cbb, m, m2, wnba = (load(n) for n in ('nfl', 'nba', 'nhle', 'all', 'cfb', 'cbbd1', 'm', 'm2', 'wnba'))
save('nfl', [trim(e) for e in nfl[:3]]); save('nba', [trim(e) for e in nba[:2]]); save('nhl', [trim(nhl[0]), trim(nhl[3])])
save('soccer', [trim(soc[i]) for i in (0, 19, 48)]); save('ncaaf', [trim(cfb[0]), trim(cfb[4])]); save('ncaab', [trim(cbb[i]) for i in (0, 40, 51)])
save('mlb', [trim(m2[0]), trim(m[0])]); save('wnba', [trim(wnba[0])]); save('nba_game', trim(nba[0]))
save('nfl_live', [live(trim(nfl[0]), 'STATUS_IN_PROGRESS', 3, '3:44', '3:44 - 3rd', [7, 3, 0], [0, 14, 3], 'B.Purdy pass "short" left to G.Kittle\nfor 8 yards'), live(trim(nfl[1]), 'STATUS_HALFTIME', 2, '0:00', 'Halftime', [0, 10], [7, 0])])
save('nba_live', [live(trim(nba[0]), 'STATUS_END_PERIOD', 3, '0.0', 'End of 3rd', [30, 28, 25], [31, 20, 33])])
save('mlb_live', [live(trim(m2[0]), 'STATUS_IN_PROGRESS', 5, '0:00', 'Top 5th', [0, 2, 0, 0, 1], [1, 0, 0, 0])])
save('soccer_live', [live(trim(soc[0]), 'STATUS_SECOND_HALF', 2, "71'", "71'", [0], [1])])
raw = open(os.path.join(OUT, 'nba_game.json'), 'rb').read(); open(os.path.join(OUT, 'nba_game.json.gz'), 'wb').write(gzip.compress(raw, mtime=0))
