"""Exercise the Qt Quick UI and save screenshots in build/."""
import os
from pathlib import Path
os.environ.update(QT_QPA_PLATFORM='offscreen',QT_QUICK_BACKEND='software',QT_SCALE_FACTOR='1')
from PySide6.QtCore import QUrl, Qt, QPoint, qInstallMessageHandler
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView
from PySide6.QtTest import QTest

base = Path(__file__).resolve().parent
out = base/'build'
out.mkdir(exist_ok=True)
app = QGuiApplication([])
view = QQuickView()
view.resize(768,1024)
view.setSource(QUrl.fromLocalFile(str(base/'src/qml/main.qml')))
root = view.rootObject()
assert root, view.errors()
view.show()
def place(full):
    for name,value in [('placeX',10),('placeY',56 if full else 499),('placeWidth',748),('placeHeight',856 if full else 397),('banner',0 if full else 179),('full',int(full))]:
        assert root.setProperty(name,value)
    QTest.qWait(35)
def tap(x,y):
    QTest.mouseClick(view,Qt.LeftButton,Qt.NoModifier,QPoint(x+10,y+56))
    app.processEvents()
def save(name):
    QTest.qWait(40)
    assert view.grabWindow().copy(10,56,748,856).save(str(out/(name+'.png')))
def check(prop,expect):
    got=root.property(prop)
    assert got==expect,(prop,got,expect)
signals=[]
root.wantsFullScreen.connect(lambda:signals.append(1))
place(False)
tap(370,745)
assert signals == [1]
place(True)
save('overview')
check('period',0)
assert abs(root.property('cost')-3.406)<0.000001
tap(450,147)
check('period',2)
tap(295,590)
check('page',1)
tap(639,231)
check('powerRate',25)
save('prices')
tap(590,620)
check('powerRate',24)
tap(612,810)
check('page',2)
tap(335,552)
tap(320,690)
check('valid',False)
tap(590,577)
for x,y in [(100,313),(338,564),(338,564),(325,195),(100,313),(345,485),(105,577),(336,309),(595,191),(340,566)]:
    tap(x,y)
save('manual')
check('valid',True)
tap(320,690)
check('period',3)
check('page',0)
assert abs(root.property('cost')-4.368)<0.000001, root.property('cost')
save('result')
tap(100,148)
check('period',0)
tap(640,148)
check('period',3)
print('OK: tile, overview, prices, manual input, 100 km / 18.2 kWh / 0 L, saved trip')
# Re-enter a petrol-only journey, then adjust prices and return to it.
tap(624,805)
tap(330,195)
for _ in range(4):
    tap(587,566)
tap(335,566)
tap(620,195)
tap(345,316)
tap(324,682)
check('period',3)
assert abs(root.property('cost')-3.10)<0.000001
tap(344,815)
tap(90,441)
check('fuelRate',154)
assert abs(root.property('cost')-3.08)<0.000001
tap(117,805)
tap(625,807)
tap(126,185)
for _ in range(3):
    tap(587,566)
tap(336,566)
tap(330,680)
check('page',2)
check('valid',False)
print('OK: petrol-only journey, price change, rejection of zero distance')
