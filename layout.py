#!/usr/bin/env python3
"""FruitScores: live scores on the phone, with a toast and a shake of the controller when a followed team scores.

Pages: 0 Scores, 1 Teams, 2 Settings (the tabs), 3 Find a team (the search's results), 4 Game.
Pages 0, 1 and 3 show the same list (an app has one): app.c fills it for the page on screen.
Texts: 0 the line over the scores, 1 whose games, 2 the line over the teams and the results. 4 to 9 are the page's own:
Game: 4 the teams and the score, 5 where the game is at, 6 the score by period, 7 place, TV and last play, 8 its alerts.
Settings: 4 alerts, 5 shake, 6 the other team's scores, 7 starts and finals, 8 the clock, 9 the time zone.
Int 2 = 1 while the board has more games than the list shows."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
# FruitBasket's layout tools: from the clone the Makefile names (FRUITBASKET), by default next to this folder
sys.path.insert(0, os.path.join(os.environ.get('FRUITBASKET') or os.path.join(HERE, '..', 'FruitBasket'), 'sdk', 'layout'))
from phonekit import App, look
from phonekit.look import pt
from phonekit.ui import *

TABS = [('Scores', 'home'), ('Teams', 'apps'), ('Settings', 'sliders')]
app = App(name='FruitScores', slug='fruitscores', glyph='APP_ICON_MAP_SMALL', icon=os.path.join(HERE, 'icon.png'), version='0.4', author='rigid94',
          description='Live scores, with a toast and a buzz when your team scores. Unofficial.',
          parents={3: 1, 4: 0}, **look.app_args(len(TABS)))

# ---- the list's icons (our own drawings; no league or team marks)
def mark(kind, star=False):
    from PIL import Image, ImageDraw
    import math
    S = 256; im = Image.new('RGBA', (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    red, gray, gold, green, w = (255, 69, 58, 255), (120, 122, 130, 255), (255, 204, 0, 255), (48, 209, 88, 255), (255, 255, 255, 255)
    def st(cx, cy, r, c): d.polygon([(cx + (r if i % 2 == 0 else r * .42) * math.sin(math.pi * i / 5), cy - (r if i % 2 == 0 else r * .42) * math.cos(math.pi * i / 5)) for i in range(10)], fill=c)
    if kind == 'live': d.ellipse((28, 28, 228, 228), outline=red, width=18); d.ellipse((78, 78, 178, 178), fill=red)
    elif kind == 'soon': d.ellipse((28, 28, 228, 228), outline=gray, width=18); d.line([(128, 72), (128, 132), (170, 158)], fill=gray, width=18, joint='curve')
    elif kind == 'over': d.ellipse((28, 28, 228, 228), fill=(58, 60, 68, 255)); d.line([(80, 132), (114, 166), (178, 96)], fill=(190, 192, 200, 255), width=20, joint='curve')
    elif kind == 'star': st(128, 136, 116, gold)
    elif kind == 'plus': d.ellipse((28, 28, 228, 228), fill=green); d.rectangle((116, 72, 140, 184), fill=w); d.rectangle((72, 116, 184, 140), fill=w)
    if star: d.ellipse((140, 0, 256, 116), fill=(20, 21, 24, 255)); st(198, 62, 54, gold)
    return im
ICONS = [app.picture(mark(*k), 128) for k in (('live',), ('soon',), ('over',), ('live', True), ('soon', True), ('over', True), ('star',), ('plus',))]

look.use(app, {0: 'Scores', 1: 'Teams', 2: 'Settings', 3: 'Find a team', 4: 'Game'}, TABS)
X = pt(15)
def line(name, i, **k): return label(name, ' ', 'WIDGET_SUBHEADER_TEXT', LP(m=(X, pt(14), X, pt(8))), color=look.GRAY, size=pt(15), binding=bind_text(TEXT(i)), wrap=True, **k)
def rows(): return list_view('LIST_Rows', rows=32, icons=ICONS, empty='Nothing here yet')

@app.screen
def scores():
    actions = look.group('Show', [
        look.cell('ROW_Show', 'Show', value_binding=bind_text(TEXT(1)), ev='FS_SHOW', adjust=True),
        look.cell('ROW_Refresh', 'Refresh', text_color=look.LINK, ev='FS_REFRESH'),
        look.cell('ROW_More', 'More games', text_color=look.LINK, ev='FS_MORE', enabled=(INT(2), 1), sep=False)])
    return stack('STACK_Scores', [line('TXT_Status', 0), actions, rows()], LP(), padding=0)

@app.page(1)
def teams():
    actions = look.group('Add', [look.cell('ROW_Add', 'Add a team', text_color=look.LINK, ev='FS_ADD', sep=False)])
    return stack('STACK_Teams', [line('TXT_Teams', 2), actions, rows()], LP(), padding=0)

@app.page(2)
def settings():
    alerts = look.group('Alerts', [
        look.cell('ROW_Alerts', 'Alerts', value_binding=bind_text(TEXT(4)), ev='FS_ALERTS', adjust=True),
        look.cell('ROW_Buzz', 'Controller buzz', value_binding=bind_text(TEXT(5)), ev='FS_BUZZ', adjust=True),
        look.cell('ROW_Opp', "Other team's scores", value_binding=bind_text(TEXT(6)), ev='FS_OPP', adjust=True),
        look.cell('ROW_Edges', 'Starts and finals', value_binding=bind_text(TEXT(7)), ev='FS_EDGES', adjust=True, sep=False)])
    clock = look.group('Clock', [
        look.cell('ROW_Clock', 'Clock', value_binding=bind_text(TEXT(8)), ev='FS_CLOCK', adjust=True),
        look.cell('ROW_Zone', 'Time zone', value_binding=bind_text(TEXT(9)), ev='FS_ZONE', adjust=True, sep=False)])
    note = label('TXT_Note', "Alerts come while you play, with the phone put away too, for your teams and for any game you turn on in its own page. Basketball teams score too often for an alert each: "
                 "they get the end of each period and late lead changes. Scores come from ESPN's website feed, which isn't an official "
                 "source for apps and can stop working. FruitScores isn't made by or connected with ESPN or any league.",
                 'WIDGET_SUBHEADER_TEXT', LP(m=(X, pt(16), X, pt(16))), color=look.GRAY, size=pt(13), wrap=True)
    return stack('STACK_Settings', [look.section('TXT_AlertsTitle', 'Alerts'), alerts, look.section('TXT_ClockTitle', 'Game times'), clock, note], LP(), padding=0)

@app.page(3)
def find():
    actions = look.group('Again', [look.cell('ROW_Again', 'Search again', text_color=look.LINK, ev='FS_ADD', sep=False)])
    return stack('STACK_Find', [line('TXT_Found', 2), actions, rows()], LP(), padding=0)

@app.page(4)
def game():
    score = label('TXT_Score', ' ', 'WIDGET_HEADER_TEXT', LP(m=(X, pt(18), X, pt(4))), color=look.INK, size=pt(22), binding=bind_text(TEXT(4)), wrap=True, rich=True)
    at = label('TXT_At', ' ', 'WIDGET_SUBHEADER_TEXT', LP(m=(X, pt(4), X, pt(12))), color=look.LINK, size=pt(17), binding=bind_text(TEXT(5)), wrap=True)
    actions = look.group('GameActions', [
        look.cell('ROW_GameAlerts', 'Alerts for this game', value_binding=bind_text(TEXT(8)), ev='FS_MUTE', adjust=True),
        look.cell('ROW_Page', 'Open on ESPN (browser)', text_color=look.LINK, ev='FS_PAGE', sep=False)])
    by = label('TXT_By', ' ', 'WIDGET_SUBHEADER_TEXT', LP(m=(X, pt(14), X, 0)), color=look.INK, size=pt(15), binding=bind_text(TEXT(6)), wrap=True, rich=True)
    info = label('TXT_Info', ' ', 'WIDGET_SUBHEADER_TEXT', LP(m=(X, pt(12), X, pt(16))), color=look.GRAY, size=pt(14), binding=bind_text(TEXT(7)), wrap=True, rich=True)
    return stack('STACK_Game', [score, at, actions, by, info], LP(), padding=0)

PREVIEW_STATES = {   # tools/preview.py
    'scores': {'rows': 4, 'ints': {INT(2): 1}, 'texts': {TEXT(0): "2 of your teams' games are on now.", TEXT(1): 'My teams'}},
    'teams': {'rows': 3, 'texts': {TEXT(2): 'You follow 3 of 20 teams. Choose one to stop following it.'}},
    'settings': {'texts': {TEXT(4): 'On', TEXT(5): 'Medium', TEXT(6): 'Off', TEXT(7): 'On', TEXT(8): '12-hour', TEXT(9): 'Eastern'}},
    'find': {'rows': 4, 'texts': {TEXT(2): 'Choose a team to follow it, again to stop.'}},
    'game': {'texts': {TEXT(4): '49ers  10~n~Chargers  17', TEXT(5): '3:44 - 3rd', TEXT(6): 'SF - LAC by period:~n~1st  7 - 0~n~2nd  3 - 14~n~3rd  0 - 3',
                       TEXT(7): 'San Francisco 49ers at Los Angeles Chargers~n~NFL~n~SoFi Stadium, Inglewood~n~On Prime Video~n~B.Purdy pass short left to G.Kittle for 8 yards', TEXT(8): 'On'}},
}

if __name__ == '__main__': app.main()
