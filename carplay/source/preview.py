"""Desktop Qt 6 preview. With --test: presses the buttons and saves pictures of each state in out/."""
import os, sys
from pathlib import Path
testing = '--test' in sys.argv
if testing:
    os.environ['QT_QPA_PLATFORM'] = 'offscreen'
from PySide6.QtCore import QUrl, QPoint, Qt, QPointF
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView, QQuickItem
from PySide6.QtTest import QTest
base = Path(__file__).resolve().parent
if testing:
    (base/'out').mkdir(exist_ok=True)
app = QGuiApplication([])
view = QQuickView()
view.setColor('#03090f')
problems = []
view.engine().warnings.connect(lambda w: problems.extend(x.toString() for x in w))
view.setSource(QUrl.fromLocalFile(str(base/'qml/main.qml')))
root = view.rootObject()
if not root:
    sys.exit(1)
calls = []
root.probe.connect(calls.append)
view.show()
if not testing:
    sys.exit(app.exec())
good = dict(running=2, ms=70000, step=6, problem=0, wall=1, shownToPhone=1, phone=1, asked=200, joined=2, paired=1, verified=1, chip=1, session=1, offers=1, live=1,
            mainPictures=1234, mainWidth=748, mainHeight=808, mapPictures=456, mapWidth=640, mapHeight=480, exported=1, now=0, playing=0, mainError=0, mapDecoder=0, mapDrawn=450, mapDisplay=0, soundKind=1, sounded=99, soundError=0)
states = {
    'start': dict(),
    'plug': dict(running=1, ms=9000, step=2, wall=1, shownToPhone=1),
    'call': dict(running=1, ms=19000, step=3, wall=1, shownToPhone=1, phone=1, asked=1),
    'good': good,
    'bad': dict(running=2, ms=180000, step=6, wall=5, shownToPhone=65536+100, phone=1, asked=404, joined=1, verified=2, chip=65536, offers=2, exported=2, mainError=130, mapDecoder=65666),
    'play': dict(running=1, ms=20000, step=5, wall=1, shownToPhone=1, phone=1, asked=200, joined=1, verified=1, chip=1, session=1, offers=1, live=1, now=1, playing=1),
}
def find(item, name):
    for child in item.childItems():
        if child.objectName() == name:
            return child
        hit = find(child, name)
        if hit:
            return hit
def check_layout():
    words, button = find(root, 'words'), find(root, 'connect')
    assert words.y()+words.height() <= button.y()-20, words.property('text')
    guide = find(root, 'testGuide')
    assert guide.property('paintedHeight') <= guide.height(), guide.property('text')

def press(name):
    b = find(root, name)
    p = b.mapToItem(root, QPointF(b.width()/2, b.height()/2)).toPoint()
    QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, p)
root.setProperty('nativeHost', 1); root.setProperty('activePane', 1)
for full, box in ((1, (10, 56, 748, 856)), (0, (10, 200, 748, 397))):
    for key, value in zip(('full', 'placeX', 'placeY', 'placeWidth', 'placeHeight'), (full, *box)):
        root.setProperty(key, value)
    for name, state in states.items():
        for key in good:
            root.setProperty(key, state.get(key, 0))
        QTest.qWait(60)
        assert view.grabWindow().save(str(base/f'out/{name}-{"full" if full else "tile"}.png'))
        if full:
            check_layout()
            calls.clear()
            if name == 'play':
                assert find(root,"tripStrip").isVisible() and not calls, calls
                calls.clear()
                a, b = QPoint(10+100, 104+200), QPoint(10+300, 104+500)
                QTest.mousePress(view, Qt.LeftButton, Qt.NoModifier, a); QTest.mouseMove(view, b); QTest.qWait(30); QTest.mouseRelease(view, Qt.LeftButton, Qt.NoModifier, b)
                told = [((c & 1023), c >> 10 & 1023, c >> 20) for c in calls]
                assert told[0] == (100, 200, 17) and told[-1] == (300, 500, 16) and (300, 500, 19) in told, told
                continue
            # The first screen: one button, and the settings while no phone is connected
            press('connect'); assert calls == {'start': [1], 'plug': [3], 'call': [3], 'good': [1], 'bad': [1]}[name], (name, calls)
            words = find(root, 'words'); assert words.property('text') and words.y()+words.height() < 800, name
            assert not find(root, 'button0').isVisible() and not find(root, 'switch').isVisible() and find(root, 'gear').isVisible()
            press('gear'); assert root.property('page') == 1 and find(root, 'switch').isVisible() and not find(root, 'connect').isVisible()
            for on, bad in ((0, 0), (1, 0), (0, 1), (0, 2)):
                root.setProperty('autoStart', on); root.setProperty('autoFailed', bad); QTest.qWait(20)
                helpText = find(root, 'hudHelp')
                assert helpText.y()+helpText.height() <= find(root, 'resizeSwitch').y(), (on, bad)
                calls.clear(); press('switch'); assert calls == [8 if on else 7], calls
                if name == 'start': view.grabWindow().save(str(base/f'out/settings-{on}{bad}.png'))
            root.setProperty('autoFailed', 0)
            for enabled in (0, 1):
                root.setProperty('resizeEnabled', enabled)
                calls.clear(); press('resizeSwitch')
                if name == 'start' and enabled: view.grabWindow().copy(8, 56, 752, 856).save(str(base/'out/settings-live.png'))      # docs/live-tile-setting.png
                assert calls == ([] if state.get('running') == 1 else [29 if enabled else 28]), (name, calls)
            # The driver display: each choice tells its setting and number, and what goes with the directions only rests without them
            press('tab2'); assert root.property('page') == 3 and find(root, 'mapEta').isVisible() and not find(root, 'switch').isVisible(); QTest.qWait(20)
            words = find(root, 'mapWords'); assert words.mapToItem(root, QPointF(0, words.height())).y() <= 56+856-12, words.mapToItem(root, QPointF(0, words.height()))
            if name == 'start': view.grabWindow().copy(8, 56, 752, 856).save(str(base/'out/settings-map.png'))      # docs/driver-display-settings.png
            calls.clear()
            assert root.property('mapView')==3
            root.setProperty('mapView',0); QTest.qWait(20)
            for setting, many in ((0, 4), (1, 4), (3, 3)):
                for k in range(many):
                    b = find(root, f'map{setting}{k}'); assert b.childItems()[0].property('paintedWidth') < b.width()-8, (setting, k); press(f'map{setting}{k}')
            press('zoom0'); press('zoom1'); press('mapEta')
            assert calls == [256, 257, 258, 259, 272, 273, 274, 275, 304, 305, 306, 324, 326, 288], calls
            for key, value in dict(mapView=1, mapSide=3, mapEta=0, mapSize=2, mapZoom=0).items(): root.setProperty(key, value)
            QTest.qWait(20); calls.clear(); press('map12'); press('zoom0'); press('zoom1'); press('mapEta'); assert calls == [321, 289], calls
            root.setProperty('mapView', 0); QTest.qWait(20)
            if name == 'start': view.grabWindow().copy(8, 56, 752, 856).save(str(base/'out/settings-map-chosen.png'))      # docs/driver-display-chosen.png
            for key, value in dict(mapView=0, mapSide=0, mapEta=1, mapSize=0, mapZoom=10).items(): root.setProperty(key, value)
            QTest.qWait(20); calls.clear(); press('zoom1'); assert not calls; root.setProperty('mapZoom', 5); root.setProperty('mapView', 3)
            press('tab1'); assert root.property('page') == 2; press('tab0'); assert root.property('page') == 1; press('tab1'); QTest.qWait(20)
            view.grabWindow().save(str(base/f'out/{name}-test.png')); calls.clear()
            press('button0'); press('button1')
            assert calls == {'start': [1], 'plug': [3], 'call': [3], 'good': [1, 2], 'bad': [1, 2]}[name], (name, calls)
            calls.clear(); press('button2'); first = list(calls); view.grabWindow().save(str(base/f'out/{name}-sure.png'))
            press('button2'); assert not first and calls == ([] if state.get('running') == 1 else [4]), (name, first, calls)
            calls.clear(); press('button3'); assert calls == ([] if state.get('running') == 1 else [5]), (name, calls)
            calls.clear(); press('button4'); assert calls == ([] if state.get('running') == 1 else [6]), (name, calls)
            for old in (1, 0):
                root.setProperty('oldMusic', old); QTest.qWait(20); calls.clear(); press('button5'); assert calls == [9 if old else 10], (name, calls)
            for step in range(1, 5):
                root.setProperty('libraryCount', 61); root.setProperty('libraryDone', 12); root.setProperty('libraryKept', 60); root.setProperty('libraries', step); QTest.qWait(20)
                check_layout()
                if name == 'good': view.grabWindow().save(str(base/f'out/libraries-{step}.png'))
                if step == 1: calls.clear(); [press(f'button{i}') for i in range(6)]; assert not calls, (name, calls)
            root.setProperty('libraries', 0)
            for blue, step in [(1, 1), (1, 2), (1, 4)]+[(1, i) for i in (7, 8, 9)]+[(2, i) for i in range(1, 10)]+[(3, 2)] if name == 'start' else []:
                root.setProperty('blue', blue); root.setProperty('blueStep', step); root.setProperty('far', 0 if blue == 2 and step < 9 else (0, 2, 7)[step % 3]); QTest.qWait(20)
                check_layout()
                calls.clear(); press('button0'); press('button1'); press('button3'); assert calls == ([5] if blue == 1 else [1, 2, 5]), (blue, step, calls)
                if step in (2, 7, 8, 9): view.grabWindow().save(str(base/f'out/bluetooth-{blue}-{step}.png'))
            if name in ('call', 'good'):    # without a cable: the receiver works at the same time
                root.setProperty('blueStep', 9); root.setProperty('knocks', 1); root.setProperty('blue', 1 if name == 'call' else 2); QTest.qWait(20)
                calls.clear(); press('button0'); press('button3'); assert calls == ([5] if name == 'call' else [1, 5]), (name, calls)
                view.grabWindow().save(str(base/f'out/air-{name}.png'))
            root.setProperty('blue', 0)
            root.setProperty('wiped', 2); QTest.qWait(20)
            for b in ('button0', 'button1', 'button2', 'button3', 'button4', 'button5'):
                for t in find(root, b).childItems():
                    assert not t.property('text') or t.width() < find(root, b).width()-8, (name, t.property('text'), t.width())
            root.setProperty('wiped', 0)
            for i in range(9):
                row = find(root, f'row{i}')
                assert row.property('text') and row.width() < 470, (name, i, row.property('text'), row.width())
            press('gear'); assert root.property('page') == 0 and find(root, 'connect').isVisible()
            # The phone comes while the settings are open: afterwards the first screen is there
            press('gear'); root.setProperty('now', 1); QTest.qWait(20); assert root.property('page') == 0 and find(root, 'gear').isVisible() == bool(state.get('mainError')); root.setProperty('now', state.get('now', 0))
view.grabWindow().save(str(base/'out/live-tile.png'))
# The open tile as the car gives it: the radio takes the touches in the upper 179
for key, value in dict(placeX=8, placeY=499, placeWidth=748, placeHeight=397, banner=179).items():
    root.setProperty(key, value)
QTest.qWait(60)
header, logo = find(root, 'header'), find(root, 'logo')
assert header.isVisible() and (header.y(), header.height()) == (320, 173) and logo.width() == 106 and find(root, 'logoField').width() == 160
assert abs(logo.y()+logo.height()/2-173/2) < 1
view.grabWindow().save(str(base/'out/header-tile.png'))
# With live video: the same title, and the picture in all of the rest
for key, value in dict(videoWidth=748, videoHeight=397, videoY=0, touchWide=912, tileVideo=1, playing=1).items():
    root.setProperty(key, value)
QTest.qWait(40); video, name_ = find(root, 'carplay'), find(root, 'headerText')
assert (header.y(), header.height()) == (320, 173) and name_.mapToItem(root, QPointF(0, 0)).x() == 180 and abs(name_.y()+name_.height()/2-173/2) < 1 and abs(logo.mapToItem(root, QPointF(logo.width()/2, logo.height()/2)).x()-88) < 1
assert (video.mapToItem(root, QPointF(0, 0)).x(), video.mapToItem(root, QPointF(0, 0)).y(), video.width(), video.height()) == (8, 499, 748, 397)
calls.clear(); QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(708, 500)); QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(8, 895))
assert [(c & 1023, c >> 10 & 1023) for c in calls] == [(853, 1)]*2 + [(0, 482)]*2, calls
view.grabWindow().save(str(base/'out/header-live.png')); calls.clear()
for key in ('tileVideo', 'playing'): root.setProperty(key, 0)
QTest.qWait(20)
# Whatever it says, the words stay above the button, all of it below the title, and the button where touches arrive
for name, state in states.items():
    for key in good:
        root.setProperty(key, state.get(key, 0))
    QTest.qWait(20)
    words, wide = find(root, 'tileWords'), find(root, 'wide')
    assert words.mapToItem(root, QPointF(0, 0)).y() >= 392 and words.y()+words.height() <= wide.y(), (name, words.property('text'))
    assert wide.mapToItem(root, QPointF(0, 0)).y() >= 499 and wide.mapToItem(root, QPointF(0, wide.height())).y() <= 499+397-12, name
    if name in ('plug', 'bad'): view.grabWindow().save(str(base/f'out/panel-{name}.png'))
for key in good:
    root.setProperty(key, states['play'].get(key, 0))
QTest.qWait(20)
root.setProperty('banner', 0); assert not header.isVisible()
for key, value in dict(placeX=10, placeY=200, placeWidth=748, placeHeight=397).items():
    root.setProperty(key, value)
QTest.qWait(60)
asked = []
root.wantsFullScreen.connect(lambda: asked.append(1))
# The tile: a touch opens the whole screen, with a picture and without. The phone hears nothing of it.
calls.clear(); assert root.property('playing') == 1; QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(300, 240))
assert asked == [1] and not calls, (asked, calls)
asked.clear(); QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(400, 398)); assert asked == [1] and not calls; asked.clear()
b, w, t = (find(root, n) for n in ('wide', 'tileWords', 'wideText'))
def middle(o): return o.mapToItem(root, QPointF(o.width()/2, o.height()/2))
assert b.isVisible() and not find(root, 'carplay').isVisible() and abs(middle(b).x()-384) < 2 and middle(w).y() < middle(b).y() and t.property('lineCount') == 1 and t.width() < b.width()-40
press('wide'); assert asked == [1] and not calls; asked.clear()
# In the live tile only the margins open the whole screen. Both ends of the video
# must reach the phone, even when the banner leaves just 397 pixels.
for key, value in dict(videoWidth=589, videoHeight=397, videoY=0, tileVideo=1).items():
    root.setProperty(key, value)
QTest.qWait(20)
assert find(root, 'carplay').isVisible() and not b.isVisible()
calls.clear()
QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(89, 200))
QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(677, 596))
points = [(c & 1023, c >> 10 & 1023) for c in calls]
assert points == [(0, 0)]*2 + [(910, 482)]*2 and not asked, (points, asked)
QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(30, 240))
assert asked == [1] and len(calls) == 4
asked.clear(); calls.clear()
QTest.mousePress(view, Qt.LeftButton, Qt.NoModifier, QPoint(384, 399))
QTest.mouseMove(view, QPoint(550, 500)); QTest.qWait(30)
QTest.mouseRelease(view, Qt.LeftButton, Qt.NoModifier, QPoint(550, 500))
gesture = [(c & 1023, c >> 10 & 1023, c >> 20) for c in calls]
assert gesture[0] == (456, 242, 17) and (713, 365, 19) in gesture and gesture[-1] == (713, 365, 16) and not asked, gesture
root.setProperty('tileVideo', 0)
root.setProperty('playing', 0)
QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(300, 240))
assert asked == [1] and not problems, (asked, problems)
print('OK')
