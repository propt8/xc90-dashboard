import QtQuick 2.0

Item {
    id: panel
    property var host
    property int stripHeight: 48
    objectName: "xc90Panel"
    property int mode: 0
    property bool expanded: mode===3
    property int videoY: mode===1 ? stripHeight : 0
    property int videoW: width
    property int videoH: mode===0 ? Math.round(height*484/856) : height-videoY-(mode===2?24:0)
    property string syncLabel: host.tripSync===3 ? "Išsiųsta" : host.tripSync===4 ? "Neišsiųsta" :
                               host.tripSync===5 ? "Kartojama" : host.tripSync===0 ? "Laukiama" : "Siunčiama"
    property var values: [host.fuelTenths, host.useTenths, host.regenTenths]
    property bool useRange: host.fuelTenths<0 && host.tripRange>=0
    property var units: ["l/100 km", "kWh/100 km", "kWh"]
    property var icons: ["fuel.png", "power.png", "regen.png"]
    property var labels: ["Kuro sąnaudos", "Elektros sąnaudos", "Rekuperacija"]
    function number(i) {
        var n=values[i]
        if (n<0 || n>9999) return "—"
        return (i===2 && n>0 ? "+" : "") + Math.floor(n/10) + "," + n%10
    }
    function raw(n) { return n<0 ? "—" : ""+n }
    function select(next) {
        mode=next
        host.probe([12,13,14,11][mode])
    }
    onVisibleChanged: if(!visible && mode!==0) select(0)
    Cockpit { id: cockpit; objectName: "cockpit"; panel: parent; visible: panel.mode===0 }
    Rectangle {
        objectName: "wideReturn"
        visible: panel.mode===2
        anchors.bottom: parent.bottom; width: parent.width; height: 24
        color: "#0c1826"
        Rectangle { anchors.centerIn: parent; width: 120; radius: 4; height: 7; color: "#add6ed" }
        MouseArea { anchors.fill: parent; onClicked: panel.select(0) }
    }
    Rectangle {
        objectName: "tripStrip"
        visible: panel.mode===1 || panel.expanded
        width: parent.width; height: panel.stripHeight
        color: "#101419"
        Item {
            id: row
            width: 748; height: parent.height
            scale: parent.width/width
            transformOrigin: Item.Center
            anchors.centerIn: parent
            Repeater {
                model: 3
                delegate: Item {
                    x: [0,240,516][index]; width: [240,276,190][index]; height: row.height
                    Rectangle {
                        visible: index!==0; width: 1; height: 23
                        anchors.verticalCenter: parent.verticalCenter; color: "#64707b"
                    }
                    Row {
                        anchors.centerIn: parent; spacing: 10
                        Image { width: 28; height: 28; anchors.verticalCenter: parent.verticalCenter; source: panel.icons[index]; smooth: true }
                        Text {
                            id: value
                            objectName: "value"+index
                            font.pixelSize: panel.useRange && index===0 ? 23 : 26; font.bold: true
                            color: index===2 ? "#78efad" : "#f4f7fa"
                            text: index===0 && panel.useRange ? "Liko "+host.tripRange : panel.number(index)
                        }
                        Text {
                            anchors.baseline: value.baseline; color: "#d2dbe2"
                            objectName: "unit"+index
                            text: index===0 && panel.useRange ? (host.rangeMiles ? "mi" : "km") : panel.units[index]
                            font.pixelSize: 18
                        }
                    }
                }
            }
            Text {
                anchors.right: parent.right; anchors.rightMargin: 15
                anchors.verticalCenter: parent.verticalCenter; color: "#dce6ee"
                text: panel.expanded ? "×" : "⌄"; font.pixelSize: 32
            }
        }
        MouseArea { anchors.fill: parent; onClicked: panel.select(0) }
    }
    Rectangle {
        objectName: "tripDetails"
        y: panel.stripHeight; width: parent.width; height: parent.height-y
        visible: panel.expanded; color: "#0d141e"
        MouseArea { anchors.fill: parent }
        Item {
            width: 748; height: 808; anchors.centerIn: parent
            scale: Math.min(parent.width/width,parent.height/height)
            Text { x: 38; y: 32; text: "XC90   /   T8"; font.pixelSize: 22; font.bold: true; color: "#79dfde" }
            Text { x: 38; y: 69; text: "Kelionės duomenys"; font.pixelSize: 39; color: "white" }
            Repeater {
                model: 3
                delegate: Item {
                    x: 38; y: 140+index*82; width: 672; height: 82
                    Rectangle { width: parent.width; height: 1; color: "#2b3846" }
                    Image { width: 34; height: 34; source: panel.icons[index]; anchors.verticalCenter: parent.verticalCenter }
                    Text { x: 54; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 26; color: "white"; text: panel.labels[index] }
                    Text { anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 26; color: index===2 ? "#78efad" : "white"; text: panel.number(index)+"  "+panel.units[index] }
                }
            }
            Rectangle { x: 38; y: 386; width: 672; height: 1; color: "#2b3846" }
            Text {
                objectName: "rangeText"; x: 38; y: 409; color: "#eaf3fa"; font.pixelSize: 26
                text: "Liko nuvažiuoti    "+(host.tripRange<0 ? "—" : host.tripRange+(host.rangeMiles ? " mi" : " km"))
            }
            Text {
                x: 38; y: 459; font.pixelSize: 20; color: "#b1bfcc"
                text: "Brūkšnys reiškia, kad patikimo rodmens nėra."
            }
            Text {
                objectName: "rawText"; x: 38; y: 496; font.pixelSize: 19; color: "#b1bfcc"
                text: "APS kodai    Dabar  "+panel.raw(host.apsCurrent)+"      Vidurkis  "+panel.raw(host.apsMean)+"      Vienetas  "+panel.raw(host.apsUnit)
            }
            Rectangle {
                x: 38; y: 545; width: 672; height: 118; radius: 21
                color: "#101f2d"; border.color: "#264250"
                Text { x: 24; y: 17; text: "HUD   /   Duomenų patikra"; color: "#79dfde"; font.pixelSize: 20; font.bold: true }
            }
            Text {
                id: guide; objectName: "hudReading"; x: 62; y: 600; width: 540; font.pixelSize: 29
                property int sample: host.hudReading
                property int stateCode: sample & 15
                property int glyph: (sample >> 4) & 15
                property string verb: ["Tiesiai","","Šiek tiek dešinėn","","Į dešinę","","Staigiai dešinėn","","","","Staigiai kairėn","","Į kairę","","Šiek tiek kairėn",""][glyph]
                color: stateCode===6 ? "#78efad" : "#b1bfcc"
                text: (stateCode===6 && verb ? verb+"   ·   "+(sample >> 8)+" m" :
                    (["Nėra iAP2 kanalo","Jungiamasi…","Laukiama maršruto","Trūksta posūkio duomenų",
                      "Nepalaikomas manevras","Duomenys paseno","—","Nėra ryšio","Maršrutas baigtas"][stateCode] || "—"))
            }
            Item {
                objectName: "hudArrow"; x: 617; y: 575; width: 56; height: 56
                visible: guide.stateCode===6 && guide.verb!==""; rotation: guide.glyph*22.5
                Repeater {
                    model: 3
                    Rectangle {
                        width: 7; height: index===0 ? 49 : 29; radius: 3
                        x: 25; y: 4; color: "#79dfde"
                        transformOrigin: Item.Top; rotation: [0,-45,45][index]
                    }
                }
            }
            Rectangle { x: 38; y: 668; width: 672; height: 1; color: "#2b3846" }
            Text {
                objectName: "syncText"; x: 38; y: 702; font.pixelSize: 21; color: "#d2dbe2"
                text: "Žurnalas    "+panel.syncLabel+"   "+host.tripCount+"/12"
            }
            Text { x: 38; y: 748; font.pixelSize: 17; color: "#90a8bc"; text: "SensusCarPlay   /   "+host.version }
        }
    }
}
