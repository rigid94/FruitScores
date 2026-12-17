"""The leagues FruitScores knows, in the order of LEAGUES in source.h (tests/test_source.c checks that they agree).
(key, ESPN path, team group): team ids are only unique inside a group, and a soccer club has one id in every league."""
LEAGUES = [
    ('nfl', 'football/nfl', 0), ('nba', 'basketball/nba', 1), ('mlb', 'baseball/mlb', 2), ('nhl', 'hockey/nhl', 3),
    ('wnba', 'basketball/wnba', 4), ('ncaaf', 'football/college-football', 5),
    ('ncaab', 'basketball/mens-college-basketball', 6),
    ('epl', 'soccer/eng.1', 7), ('mls', 'soccer/usa.1', 7), ('laliga', 'soccer/esp.1', 7), ('bundesliga', 'soccer/ger.1', 7),
    ('seriea', 'soccer/ita.1', 7), ('ligue1', 'soccer/fra.1', 7), ('ligamx', 'soccer/mex.1', 7), ('ucl', 'soccer/uefa.champions', 7),
]
BASE = 'https://site.api.espn.com/apis/site/v2/sports/'
EXTRA = {'ncaaf': '?groups=90&limit=400', 'ncaab': '?groups=50&limit=400'}

def get(url):
    import gzip, json, urllib.request
    q = urllib.request.Request(url, headers={'User-Agent': 'FruitScores/0.4.1 (FruitBasket phone app)', 'Accept-Encoding': 'gzip'})
    with urllib.request.urlopen(q, timeout=20) as r:
        b = r.read()
        if r.headers.get('Content-Encoding') == 'gzip': b = gzip.decompress(b)
    return json.loads(b.decode('utf-8'))
