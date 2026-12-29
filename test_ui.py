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
check('entered',False)
check('priced',False)
check('remaining','–')
root.setProperty('distanceUnit',0)
root.setProperty('distanceLeft',337)
check('remaining','337 km')
tap(290,810)
check('page',1)
check('powerRate',-1)
check('fuelRate',-1)
for x,y in [(340,566),(112,567),(339,312),(115,394),(545,196),(108,312),(116,566),(339,397),(339,397)]:
    tap(x,y)
check('powerRate',24)
check('fuelRate',155)
save('prices')
tap(460,810)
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
check('entered',True)
check('page',0)
assert abs(root.property('cost')-4.368)<0.000001, root.property('cost')
save('result')
check('priced',True)
print('OK: tile, overview, prices, manual input, 100 km / 18.2 kWh / 0 L, saved trip')
# Re-enter a petrol-only journey, then adjust prices and return to it.
tap(460,805)
tap(330,195)
for _ in range(4):
    tap(587,566)
tap(335,566)
tap(620,195)
tap(345,316)
tap(324,682)
check('entered',True)
assert abs(root.property('cost')-3.10)<0.000001
tap(344,815)
tap(555,194)
tap(590,567)
tap(115,398)
check('fuelRate',154)
assert abs(root.property('cost')-3.08)<0.000001
tap(117,805)
tap(460,807)
tap(126,185)
for _ in range(3):
    tap(587,566)
tap(336,566)
tap(330,680)
check('page',2)
check('valid',False)
print('OK: petrol-only journey, price change, rejection of zero distance')

# Diagnostics must never fall back to demo readings. Test with and without a host.
from PySide6.QtCore import QObject
tap(633,806)
check('page',3)
diag = root.findChild(QObject,'diagnostics')
assert diag and not diag.property('busy') and not diag.property('hasData')
save('test')
tap(300,697)
assert diag.property('error') == -6 and not diag.property('hasData')
responses=[]
def mock():
    responses.append(1)
    for k,v in dict(rawFuel=0 if len(responses)<3 else 32,rawMean=45,rawSpeed=53,rawRange=329,
                    fuelUnit=0,rangeUnit=0,speedUnit=0,tripStatus=1).items():
        assert root.setProperty(k,v)

def begin():
    root.setProperty('eventLibrary',1)
exports=[]
def export():
    exports.append(1)
    root.setProperty('usbStatus',-1 if len(exports)==1 else 2)
root.saveTrip.connect(export)
root.beginTrip.connect(begin)
root.readTrip.connect(mock)
tap(305,702)
assert diag.property('count')==1 and diag.property('busy')
assert diag.tripText(0)=='Nepatvirtinta'
tap(570,689)
assert exports==[]
tap(116,806)
assert not diag.property('busy') and not diag.property('hasData')
tap(633,806)
tap(305,702)
place(False)
assert not diag.property('busy') and not diag.property('hasData')
place(True)
responses.clear()
tap(305,702)
for _ in range(125):
    QTest.qWait(100)
    if not diag.property('busy'): break
assert diag.property('count') == 12 and len(responses)==12
assert diag.property('changes') == 1 and not diag.property('busy')
assert diag.value(0)=='32' and diag.value(3)=='329 km'
tap(570,689)
check('usbStatus',-1)
tap(570,689)
check('usbStatus',2)
tap(570,689)
assert len(exports)==2
save('test-fixture')
tap(241,126)
assert diag.property('group')==1 and diag.codes(0)=='–   –'
tap(385,126)
assert diag.property('group')==2
tap(96,126)
root.beginTrip.disconnect(begin)
root.readTrip.disconnect(mock)
tap(300,697)
assert not diag.property('hasData') and diag.value(0)=='–'
print('OK: 12 timed samples, changes, missing host, no stale data, interrupted and hidden views')
# Optional webhook target. Key presses reach the native int slot in order.
uploads=[]
keys=[]
def key(c):
    keys.append(c)
    if c in [0,1]: root.setProperty('syncState',c)
root.hookKey.connect(key)
root.uploadTrip.connect(lambda: uploads.append(1))
root.beginTrip.connect(begin)
root.readTrip.connect(mock)
tap(630,522)
assert diag.property('pairing')
tap(550,692)
assert not keys
for x,y in [(340,343),(220,348),(150,418),(339,349),(694,420),(118,266),(190,267)]:
    tap(x,y)
assert diag.property('prefix')=='test-23',diag.property('prefix')
save('hook-demo')
tap(550,692)
assert keys==[0,*b'test-23',1]
check('syncState',1)
tap(170,684)
tap(170,684)
assert uploads==[]
tap(170,684)
for i in range(11): diag.sample()
assert uploads==[1]
tap(624,525)
check('syncState',0)
tap(170,684)
for i in range(11): diag.sample()
assert uploads==[1]
print('OK: webhook enabled, automatic send on completion only, disable')

import json, subprocess
subprocess.run(['c++','-std=c++17',str(base/'test_webhook.cpp'),'-o',str(out/'webhook-test')],check=True)
synthetic=json.loads(subprocess.check_output([out/'webhook-test'],timeout=5))
assert len(synthetic['samples'])==12
assert set(synthetic['samples'][-1])=={'elapsed_ms','status'}
assert set(synthetic)=={'version','ndevicelib_file','af85_status','af86_status','samples'}
print('OK: webhook transport formatting, field selection, valid JSON and error response checks')

assert synthetic['samples'][0]['tyre1_raw']==2
assert 'door1_raw' not in synthetic['samples'][1]
assert synthetic['samples'][0]['heading_raw']==23
assert len(synthetic['samples'][0])==41
root.setProperty('extraMask',(1<<24)-1)
for k,name in enumerate(['light0_raw','light4_raw','tyre1_raw','tyre2_raw','tyre3_raw','tyre4_raw','door1_raw','door2_raw','door3_raw','door4_raw','tailgate_raw','window1_raw','window2_raw','window3_raw','window4_raw','roof_raw','climate1_raw','climate2_raw','air_raw','temp_unit','clock_format','locale_speed_unit','speed_raw','heading_raw']):
    assert root.setProperty(name,k)
root.setProperty('motionStatus',1)
root.setProperty('extensionStatus',1)
ends=[]
root.endTrip.connect(lambda: ends.append(1))
tap(175,697)
tap(240,128)
assert diag.codes(1)=='2   3   4   5' and diag.codes(0)=='22   23'
save('signals-test')
tap(408,126)
assert diag.codes(1)=='10   15' and diag.codes(3)=='16   17   18'
save('cabin-test')
root.setProperty('extraMask',0)
diag.sample()
assert diag.codes(1)=='–   –'
tap(177,692)
assert ends==[1]
print('OK: fresh and missing motion, cabin and tyre codes, cancel')
