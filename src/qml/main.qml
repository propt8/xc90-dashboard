import QtQuick 2.0
import "Version.js" as Version

Item {
    id: root
    width: 768; height: 1024
    property int placeX: 0
    property int placeY: 0
    property int placeWidth: 0
    property int placeHeight: 0
    property int banner: 0
    property int full: 0
    signal wantsFullScreen()
    property int syncState: 0
    property int syncError: 0
    property int reading: 0
    property int sendingCount: 0
    property int readings: 0
    property int distanceLeft: -1
    property int distanceUnit: -1
    property int rawFuel: -1
    property int rawMean: -1
    property int fuelUnit: -1
    property int speed: -1
    property int meanSpeed: -1
    property int peak: -1
    property color aqua: "#75ead3"
    property color ice: "#99d6ff"
    property color muted: "#afc3d6"
    property color rule: "#344b60"
    property bool received: reading === 1
    property string remaining: received && distanceLeft>=0 ? distanceLeft+(distanceUnit===0 ? " km" : " mi") : "–"
    property bool complete: sendingCount===12 && syncState===3
    property string sent: complete ? "Išsiųsta 12/12" : readings>0 && readings<12 ? "Renkama "+readings+"/12" :
        syncState===5 ? "Bus kartojama" : syncState===4 ? "Neišsiųsta" : syncState===2 ? "Siunčiama…" : "Jungiamasi…"
    property color sentColor: complete ? aqua : (syncState===4 || syncState===5) ? "#ffc77a" : ice
    property string issue: ["","Nėra ryšio","TLS klaida","Serverio atsakymo klaida","Ryšys neleidžiamas","Nėra adreso"][syncError] || ""
    function kmh(v) { return received && v>=0 ? "≈"+v+" km/h" : "–" }
    function code(v) { return received && v>0 ? "Kodas "+v : "–" }
    Rectangle {
        x: root.placeX; y: root.placeY-root.banner
        width: root.placeWidth; height: root.banner; visible: height > 0
        color: "#0d1826"
        Label { anchors.centerIn: parent; size: 33; text: "XC90 Dashboard   /   T8" }
    }
    Rectangle {
        x: root.placeX; y: root.placeY; width: root.placeWidth; height: root.placeHeight; clip: true
        gradient: Gradient {
            GradientStop { position: 0; color: "#192f44" }
            GradientStop { position: 1; color: "#09111d" }
        }
        Item {
            visible: !root.full
            width: 748; height: 340; anchors.centerIn: parent
            scale: Math.min(parent.width/width,parent.height/height)
            Label { x: 34; y: 12; text: "XC90 T8   ·   v"+Version.name; color: muted; size: 23 }
            Label { x: 364; width: 350; y: 12; horizontalAlignment: Text.AlignRight; text: sent; color: sentColor; size: 24 }
            Rectangle { x: 34; y: 58; width: 680; height: 1; color: rule }
            Label { x: 30; y: 90; width: 338; text: remaining; color: aqua; size: 54 }
            Label { x: 30; y: 162; width: 338; text: "Likęs nuotolis"; color: muted; size: 24 }
            Rectangle { x: 374; y: 90; width: 1; height: 98; color: rule }
            Label { x: 380; y: 90; width: 338; text: kmh(speed); color: ice; size: 48 }
            Label { x: 380; y: 162; width: 338; text: "Greitis"; color: muted; size: 24 }
            Label { width: 748; y: 213; size: 21; color: muted
                text: !received ? "Nėra duomenų" : (rawFuel>0 || rawMean>0) ?
                    "Kuro kodai    "+code(rawFuel)+"   /   "+code(rawMean) : "Patikimų l/100 km ir kWh duomenų nėra" }
            Key { x: 34; y: 254; width: 680; height: 76; label: "Visas ekranas    ›"; selected: true; onTapped: root.wantsFullScreen() }
        }
        Item {
            visible: root.full===1
            width: 748; height: 856; anchors.centerIn: parent
            scale: Math.min(parent.width/width,parent.height/height)
            Label { x: 36; y: 24; text: "XC90"; size: 36; font.bold: true }
            Label { x: 160; y: 24; text: "T8"; size: 36; color: ice }
            Label { x: 300; width: 412; y: 33; horizontalAlignment: Text.AlignRight; text: "SENSUS    /    v" + Version.name; color: muted; size: 22 }
            Rectangle { x: 36; width: 676; y: 90; height: 1; color: rule }
            Label { width: 748; y: 119; text: "Likęs nuotolis"; color: muted; size: 25 }
            Label { width: 748; y: 151; text: remaining; color: aqua; size: 78 }
            Row {
                x: 32; y: 275; spacing: 6
                Repeater {
                    model: ["Greitis","Vidurkis","Didžiausias"]
                    Rectangle {
                        width: 224; height: 122; radius: 10; color: "#172d40"
                        Label { width: 224; y: 18; text: modelData; size: 22; color: muted }
                        Label {
                            width: 224; y: 56; size: 28; color: ice
                            text: index===0 ? kmh(speed) : index===2 ? kmh(peak) :
                                received && meanSpeed>=0 ? "≈"+(meanSpeed/10).toFixed(1).replace(".",",")+" km/h" : "–"
                        }
                    }
                }
            }
            Label { width: 748; y: 413; size: 20; color: muted; text: "Greičio suvestinė nuo lango atidarymo" }
            Repeater {
                model: ["Benzinas dabar","Benzino vidurkis","Elektra ir rekuperacija"]
                Item {
                    x: 36; y: 469+index*59; width: 676; height: 59
                    Rectangle { width: 676; height: 1; color: rule }
                    Label { height: 59; size: 25; text: modelData }
                    Label { x: 368; width: 308; horizontalAlignment: Text.AlignRight; height: 59; size: 25; color: muted
                        text: index===0 ? code(rawFuel) : index===1 ? code(rawMean) : "–" }
                }
            }
            Label { width: 748; y: 666; text: reading<0 ? "„Sensus“ klaida E"+(-reading) : !received ? "Laukiama automobilio" :
                    rawFuel>0 || rawMean>0 ? "Kuro kodų mastelis nežinomas. kWh nepasiekiamos." : "Patikimų l/100 km ir kWh duomenų nėra."
                color: muted; size: 22 }
            Rectangle {
                x: 36; y: 727; width: 676; height: 102; radius: 10; color: "#142839"
                Rectangle { x: 21; y: 26; width: 13; height: 13; radius: 7; color: sentColor }
                Label { x: 50; y: 15; size: 26; color: sentColor; text: sent }
                Label { x: 310; y: 19; width: 340; horizontalAlignment: Text.AlignRight; size: 22; color: muted; text: "Surinkta   "+readings+"/12" }
                Label { x: 50; y: 58; color: muted; size: 21; text: syncState===4 || syncState===5 ? issue : syncState===3 && sendingCount===1 ? "Pirmas įrašas išsiųstas" : "webhook.cool   ·   Viešas žurnalas" }
            }
        }
    }
}
