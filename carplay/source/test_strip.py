"""Run with PySide6. Exercise the same QML as the head unit, offline."""
import os
os.environ.update(QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software")
from pathlib import Path
from PySide6.QtCore import QUrl, QPoint, QPointF, Qt
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView, QQuickItem
from PySide6.QtTest import QTest

here=Path(__file__).resolve().parent
app=QGuiApplication([])
view=QQuickView()
errors=[]
view.engine().warnings.connect(lambda w:errors.extend(x.toString() for x in w))
view.setSource(QUrl.fromLocalFile(str(here/'qml/main.qml')))
root=view.rootObject()
calls=[]
root.probe.connect(calls.append)
view.show()
def update(**items):
    for k,v in items.items():
        assert root.setProperty(k,v),k
    QTest.qWait(25)
def item(name):
    def lookup(o):
        if o.objectName()==name: return o
        for c in o.childItems():
            match=lookup(c)
            if match: return match
    result=lookup(root)
    assert result,name
    return result
def click(x,y):
    QTest.mouseClick(view,Qt.LeftButton,Qt.NoModifier,QPoint(x,y))
    QTest.qWait(20)
def check_phone(x,y,u,v):
    calls.clear()
    click(x,y)
    assert calls==[0x1100000+u+1024*v,0x1000000+u+1024*v],calls
def snap(name):
    (here/'out').mkdir(exist_ok=True)
    assert view.grabWindow().save(str(here/'out'/name))
update(nativeHost=1, activePane=1, full=1, placeX=10, placeY=56, placeWidth=748, placeHeight=856,
       now=1, running=1, playing=1)
video=item('carplay')
def bounds():
    return (video.x(),video.y(),video.width(),video.height())
assert bounds()==(0,48,748,808),bounds()
assert item('tripStrip').isVisible()
assert not root.findChild(QQuickItem,'cockpit')
# Real inputs from the collector. No synthetic scaled properties here.
def fuel(value, label, details):
    assert item("detailValue0").property("text")==details
    assert item("fuelNote").width() <= 672
update(apsCurrent=0, apsMean=0, apsUnit=0, tripRange=320)
fuel("320","Liko, km","—  l/100 km")
assert "Laukiama" in item("fuelNote").property("text")
update(apsCurrent=165, apsMean=65)
fuel("≈6,5","Vid. l/100 km","≈6,5  l/100 km")
assert "16,5" in item("fuelNote").property("text")
update(apsCurrent=26)
assert "2,6" in item("fuelNote").property("text")
update(apsMean=-1)
fuel("≈2,6","Pask. l/100 km","≈2,6  l/100 km")
update(apsCurrent=999, apsMean=65535)
fuel("≈99,9","Pask. l/100 km","≈99,9  l/100 km")
update(apsCurrent=2147483647)
fuel("320","Liko, km","—  l/100 km")
update(apsUnit=1,apsCurrent=165,apsMean=65,rangeMiles=1)
fuel("320","Liko, mi","—  l/100 km")
update(apsCurrent=-1,apsMean=-1,apsUnit=-1,tripRange=-1,rangeMiles=0)
fuel("—","l/100 km","—  l/100 km")
# Optional desktop-only image source in place of the phone's decoded texture.
if os.environ.get("TEST_MAP_PHOTO"):
    from PySide6.QtQml import QQmlComponent
    component=QQmlComponent(view.engine())
    component.setData(b"""import QtQuick 2.0
Item { anchors.fill: parent; clip: true; property alias photo: image.source
    Image { id: image; width: 1680; height: 2240; x: -502; y: -629 }
}""",QUrl())
    layer=component.create()
    layer.setParentItem(video)
    layer.setProperty('photo',QUrl.fromLocalFile(os.environ['TEST_MAP_PHOTO']))
    update(musicActive=1)
calls.clear()
click(388,90)
assert calls==[11] and item("mirrorButton").isVisible()
assert item("turnLabel").property("text")=="Posūkis skydelyje"
assert item("turnLabel").property("paintedWidth")<=item("mirrorButton").width()-16
click(605,482)
assert calls==[11,13,25] and video.isVisible(),calls
update(mirroring=1)
click(388,90)
click(605,482)
assert calls==[11,13,25,11,13,26] and video.isVisible(),calls
update(mirroring=0,nativeMap=1)
click(388,90); click(605,482)
assert calls[-3:]==[11,13,33] and video.isVisible()
update(nativeMap=2)
click(388,90); click(605,482)
assert calls[-3:]==[11,13,34] and video.isVisible()
update(nativeMap=0)
assert item('tripStrip').isVisible() and not item('tripDetails').isVisible()
check_phone(10,104,0,0)
check_phone(384,508,374,404)
check_phone(757,911,747,807)
def shown():
    return [item('value'+str(i)).property('text') for i in range(3)]
assert shown()==['—']*3
update(apsCurrent=32, apsMean=28, apsUnit=0, tripSync=3, tripCount=1, tripRange=340)
assert shown()[1]!='3,2', 'raw fuel must not be interpreted as litres'
assert item("unit1").property("text")=="km" and shown()[1]=="Liko 340"
update(rangeMiles=1)
assert item("unit1").property("text")=="mi"
update(rangeMiles=0,tripRange=-1)
assert shown()[1]=="—" and item("unit1").property("text")=="km"
update(tripRange=340)
snap('no-units.png')
update(fuelTenths=32, useTenths=184, regenTenths=21)
assert shown()==['—','Liko 340','—']
update(tripSeconds=0,tripMetres=0)
assert shown()==['0,0','Liko 340','00:00']
update(tripSeconds=502,tripMetres=12340)
assert shown()==['12,3','Liko 340','08:22']
update(tripSeconds=3765,tripMetres=3560)
assert shown()==['3,6','Liko 340','1:02:45']
assert [item('unit'+str(i)).property('text') for i in range(3)]==['km','km','']
assert view.grabWindow().copy(10,56,748,48).save(str(here/'out/strip-fixture.png'))
calls.clear()
click(388,90)
assert item('tripDetails').isVisible() and calls==[11],calls
assert not video.isVisible() and root.property('playing')==1
click(300,600)
assert calls==[11],calls
assert '340' in item('rangeText').property('text')
assert '32' in item('rawText').property('text')
assert '1/12' in item('syncText').property('text')
assert not item('hudSyncText').isVisible()
click(560,865)
assert calls.pop()==27 and calls==[11],calls
update(hudSync=2)
click(560,865)
assert calls==[11]
update(hudSync=4,hudDeliveryError=1)
assert "tinklas" in item("hudSyncText").property("text")
assert item("hudSyncText").x()+item("hudSyncText").property("paintedWidth")<=710
update(hudDeliveryError=0)
for state,label in [(1,'Eilėje'),(2,'Siunčiama'),(3,'Išsiųsta'),(4,'Neišsiųsta'),(5,'Kartojama')]:
    update(hudSync=state)
    assert item('hudSyncText').isVisible() and label in item('hudSyncText').property('text')
    assert item('syncText').x()+item('syncText').property('paintedWidth')<item('hudSyncText').x()
update(hudReading=263,hudSync=3,tripSync=4)
snap('hud-report61.png')
for nibble,note in [(4,"neatidarytas"),(5,"neprijungtas"),(6,"be duomenų"),(8,"atmesta")]:
    update(hudReading=263+(nibble<<4))
    assert note in item("hudReading").property("text")
    assert item("hudReading").property("paintedWidth")<=item("hudReading").width()
    assert not item("hudArrow").isVisible() and item("xc90Panel").property("retryLink")
update(hudReading=0,hudSync=0,tripSync=3)
assert 'Nėra iAP2' in item('hudReading').property('text')
for reason in range(1,9):
    update(hudReading=7+(reason<<8))
    assert item('hudReading').property('text').startswith('H0'+str(reason))
    assert not item('hudArrow').isVisible()
    assert item('hudSwitch').isEnabled()==(reason in (1,2))
    if reason==1:
        click(334,710)
        assert calls.pop()==24 and not item('hudDialog').isVisible()
        snap('hud-timeout60.png')
    assert item('hudReading').property('paintedWidth')<=item('hudReading').width()
update(hudReading=0)
assert not root.property('autoHud')
click(586,173)
assert item('autoHudDialog').isVisible() and calls==[11]
snap('auto-hud-question.png')
click(158,665)
assert not item('autoHudDialog').isVisible() and calls==[11]
click(586,173)
click(525,665)
assert calls==[11,22] and not item('autoHudDialog').isVisible(),calls
update(autoHud=1)
assert 'Laukiama' in item('hudStatus').property('text')
snap('auto-hud-trip.png')
click(334,710)
assert calls==[11,22,23]
update(autoHud=0)
calls[:]=[11]
click(334,710)
assert calls==[11] and not item('hudDialog').isVisible()
update(hudReading=(400<<8)|(12<<4)|6)
assert 'Į kairę' in item('hudReading').property('text') and '400 m' in item('hudReading').property('text')
assert item('hudArrow').isVisible() and item('hudArrow').rotation()==270
update(fuelTenths=-1,useTenths=-1,regenTenths=-1)
assert view.grabWindow().copy(10,56,748,856).save(str(here/'out/hud-fixture.png'))
click(334,710)
assert item('hudDialog').isVisible() and calls==[11]
assert view.grabWindow().copy(10,56,748,856).save(str(here/'out/hud-confirm.png'))
click(185,673)
assert not item('hudDialog').isVisible() and calls==[11]
click(334,710)
update(hudReading=0)
click(546,673)
assert item('hudDialog').isVisible() and calls==[11]
click(185,673)
update(hudReading=(75<<8)|(4<<4)|6)
click(334,710)
click(546,673)
assert calls==[11,20] and not item('hudDialog').isVisible(),calls
update(hudOutput=3)
assert 'išsiųsta' in item('hudStatus').property('text')
click(334,710)
assert calls==[11,20,21]
update(hudOutput=6,hudReading=5)
click(334,710)
assert calls==[11,20,21,21]
update(hudOutput=0,hudReading=2)
click(334,710)
click(546,673)
assert calls==[11,20,21,21,20]
update(hudOutput=1)
assert '60 s' in item('hudStatus').property('text')
calls[:]=[11]
update(hudOutput=0,hudReading=(75<<8)|(4<<4)|6)
assert item('hudArrow').rotation()==90 and '75 m' in item('hudReading').property('text')
update(fuelTenths=32,useTenths=184,regenTenths=21)
update(hudReading=5)
assert not item('hudArrow').isVisible() and 'paseno' in item('hudReading').property('text') and '400 m' not in item('hudReading').property('text')
update(hudReading=0)
snap('details-fixture.png')
click(720,80)
assert calls==[11,13] and video.isVisible()
update(fuelTenths=0, useTenths=0, regenTenths=0)
assert shown()==['3,6','Liko 340','1:02:45']
update(tripSeconds=-1,tripMetres=-1)
update(fuelTenths=-1,useTenths=-1,regenTenths=-1,tripRange=-1)
assert shown()==['—']*3
click(388,90)
assert item('tripDetails').isVisible()
update(playing=0, now=0)
assert not item('tripStrip').isVisible() and not item('tripDetails').isVisible()
update(page=1)
assert item("autoHudSetting").isVisible()
def tap(name):
    obj=item(name)
    assert obj.isVisible(),name
    pt=obj.mapToItem(root,QPointF(obj.width()/2,obj.height()/2))
    click(round(pt.x()),round(pt.y()))
calls.clear()
snap("hud-settings68.png")
tap("testHudButton")
snap("hud-confirm68.png")
assert item("trialInstructions").height()<=215
assert item("testHudDialog").isVisible() and not calls
tap("testHudCancel")
assert not item("testHudDialog").isVisible() and not calls
tap("testHudButton")
tap("testHudStart")
assert calls==[30],calls
update(hudTrial=2)
tap("testHudCancel")
assert calls==[30,31]
update(hudTrial=4)
snap("test-hud-result.png")
tap("testHudStart")
assert calls==[30,31,32] and not item("testHudStart").isVisible()
tap("testHudCancel")
tap("testHudButton")
tap("testHudStart")
update(hudTrial=3)
update(now=1)
assert calls[-2:]==[30,31] and not item("testHudDialog").isVisible()
update(now=0,page=1)
update(hudTrial=0)
tap("testHudButton")
update(full=0)
assert not item("testHudDialog").isVisible()
update(full=1)
assert not item("testHudDialog").isVisible()

calls.clear()
click(648,500)
assert item('autoHudDialog').isVisible()
click(525,665)
assert calls==[22]
update(autoHud=1)
snap('auto-hud-general.png')
click(648,500)
assert calls==[22,23]
update(page=0,autoHud=0)
update(now=1, playing=1,placeHeight=452,placeWidth=374)
assert video.height()==404 and video.y()==48
check_phone(197,306,374,404)
update(full=0)
assert not item('tripStrip').isVisible()
assert not errors,errors
print('PASS: geometry, boundaries, scaled touch, toggles, disconnect, unavailable data, units and status')
