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
check('sent','Jungiamasi…')
check('remaining','–')
tap(370,790)
assert signals == [1]
place(True)
for k,v in dict(distanceLeft=337,distanceUnit=0,reading=1,speed=0,rawFuel=-1,rawMean=-1,syncState=3,sendingCount=1).items():
    assert root.setProperty(k,v)
check('remaining','337 km')
root.setProperty('readings',1)
check('sent','Renkama 1/12')
root.setProperty('readings',12)
check('complete',False)
root.setProperty('sendingCount',12)
root.setProperty('syncState',5)
check('sent','Bus kartojama')
root.setProperty('syncState',3)
check('sent','Išsiųsta 12/12')
check('complete',True)
check('fuelSource','')
root.setProperty('rawFuel',45)
check('fuelSource','Qt')
check('currentText','Kodas 45')
root.setProperty('apsStatus',1)
root.setProperty('apsCurrent',0)
root.setProperty('apsAverage',97)
check('fuelSource','APS')
check('currentText','–')
check('averageText','Kodas 97')
root.setProperty('apsCurrent',90)
check('currentText','Kodas 90')
root.setProperty('syncState',4)
check('sent','Neišsiųsta')
root.setProperty('reading',-4)
check('remaining','–')
check('currentText','Kodas 90')
save('aps')
root.setProperty('apsStatus',-1)
check('currentText','–')
check('fuelSource','')
print('OK: tile, full screen, missing readings, delivery outcome')

import json, subprocess
subprocess.run(['c++','-std=c++17',str(base/'test_webhook.cpp'),'-o',str(out/'webhook-test')],check=True)
synthetic=json.loads(subprocess.check_output([out/'webhook-test'],timeout=5))
assert len(synthetic['samples'])==12
assert synthetic['samples'][-1]==dict(elapsed_ms=11000,status=-4,aps_status=1,
    aps_current_raw=90,aps_average_raw=97,aps_unit_raw=0)
assert 'aps_current_raw' not in synthetic['samples'][1]
assert set(synthetic)=={'version','ndevicelib_file','af85_status','af86_status','samples'}
print('OK: webhook transport formatting, field selection, valid JSON and error response checks')

assert synthetic['samples'][0]['tyre1_raw']==2
assert 'door1_raw' not in synthetic['samples'][1]
assert synthetic['samples'][0]['heading_raw']==23
assert len(synthetic['samples'][0])==45
