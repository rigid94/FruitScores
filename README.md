# FruitScores

<img src="icon.png" width="96" alt="FruitScores icon">

Live sports scores on the GTA VI in-game phone, for [FruitBasket](https://github.com/hadobedo/FruitBasket) on a PS5. Follow
up to 20 teams. When one of them scores, the game shows a toast and the controller can buzz, with the phone put away too. Any other game can be picked for alerts as well.

**Leagues:** NFL, NBA, MLB, NHL, WNBA, college football, men's college basketball, Premier League, MLS, La Liga, Bundesliga,
Serie A, Ligue 1, Liga MX, Champions League.

## Install

Needs FruitBasket 0.3.0 or newer. With the game closed, send `install-fruitscores.elf` from the releases page to the console's
ELF loader (port 9021). Then open FruitScores on the phone, go to **Teams** and choose **Add a team**.

## Where the scores come from

ESPN's website feed (`site.api.espn.com`). **It is not an official source for apps.** It is undocumented, Disney's terms of
use bar automated access, and it can change or stop at any time. FruitScores isn't made by or connected with ESPN, Disney,
or any league or team; its icon is a parody. The app needs no account and no key. It sends only the league or game it asks about, never your list
of teams, and makes 12 requests a minute at most.

## What you get told

| Sport | Alerts |
|---|---|
| Football, baseball, hockey, soccer | your team scores, the start, the final |
| Basketball | the start, the end of each period, a lead change in the last period or overtime, the final |

- Settings has switches for the other team's scores, for starts and finals, and for the buzz (Off, Light, Medium, Strong).
- Any game's own page has "Alerts for this game". Turn it on for a game between teams you don't follow (up to 10 games,
  both teams' scores), or off for one of your own teams' games.
- Alerts need GTA VI running. With the game closed the app asks for nothing, and what you missed isn't told afterwards.
- While the game hides its own display (watching the in-game TV, for one) it would hold toasts back and play them all
  afterwards. Alerts come as the PS5's own popup then, and also if FruitBasket's game notifications are off. Never both.
- A live game is looked at every 15 seconds, less often when more than two are on.

## The buzz

**The buzz is off until you set it up once** (Settings says "Not set up"); toasts work without it. The app calls the game's own controller shake function, at an address that fits game version 01.002.001 only. It does so
only after the code there was noted once on your console: put an empty file named `probebuzz` in
`/data/fruitbasket/apps/fruitscores/` (over FTP, for one) while the game runs. The controller shakes once and it is ready. If the code or the game version differs later, you get toasts without the buzz.

## Build

In WSL or Linux with clang, the PS5 payload SDK, Python 3 with Pillow and NumPy, and FruitBasket v0.3.0 next to this folder:

```
sh wsl-build.sh test release check     # build/install-fruitscores.elf
sh wsl-build.sh live                   # one request per league to the real server
python3 tools/record.py game.jsonl nfl # record a real game, then
R=game.jsonl TEAMS=0:24 SPEED=30 sh wsl-build.sh replay
```

`tools/make_teams.py` rebuilds the team table (`teams_gen.h`); do that before each release. Test files dropped in the app's
folder: `probe`, `sample`, `replay`, `probetoast`, `probebuzz` (see the top of `app.c`).

## Licence and credits

GPL-3.0 (see `LICENSE`). Made by rigid94 with Claude Code. The controller shake's address and arguments are from FruityMusic by hadobedo (GPL-3.0). The
network code and JSON reader come from FruitTube and FruitFreebies, the popup rule from FruitDabs. TLS is [BearSSL](https://bearssl.org) (MIT), and gzip
uses the inflater in [stb_image](https://github.com/nothings/stb) (public domain).

Not affiliated with ESPN, Disney, Rockstar Games, Take-Two, Sony, or any league or team. Team and league names belong to their
owners and are used only to say which game is which.
