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
    signal hookKey(int c)
    signal uploadTrip()
    property int syncState: 0
    property int syncError: 0
    property int syncPreference: 0
    property int restoredChar: 0
    onRestoredCharChanged: diagnosticsPage.prefix += String.fromCharCode(restoredChar & 255)
    signal beginTrip()
    signal endTrip()
    signal readTrip()
    property int extraMask: 0
    property int extensionStatus: 0
    property int motionStatus: 0
    property int light0_raw: 0
    property int light4_raw: 0
    property int tyre1_raw: 0
    property int tyre2_raw: 0
    property int tyre3_raw: 0
    property int tyre4_raw: 0
    property int door1_raw: 0
    property int door2_raw: 0
    property int door3_raw: 0
    property int door4_raw: 0
    property int tailgate_raw: 0
    property int window1_raw: 0
    property int window2_raw: 0
    property int window3_raw: 0
    property int window4_raw: 0
    property int roof_raw: 0
    property int climate1_raw: 0
    property int climate2_raw: 0
    property int air_raw: 0
    property int temp_unit: 0
    property int clock_format: 0
    property int locale_speed_unit: 0
    property int speed_raw: 0
    property int heading_raw: 0
    property int speed_kmh_est: 0
    property int test_avg_kmh_x10_est: 0
    property int test_peak_kmh_est: 0
    property int test_speed_samples: 0
    property int current_fuel_state: 0
    property int avg_fuel_state: 0
    signal saveTrip()
    property int eventLibrary: 0
    property int usbStatus: 0
    property int tripStatus: 0
    property int rawFuel: -1
    property int rawMean: -1
    property int rawSpeed: -1
    property int rawRange: -1
    property int fuelUnit: -1
    property int speedUnit: -1
    property int rangeUnit: -1

    property color electric: "#72e5ce"
    property color petrol: "#85d5ff"
    property color muted: "#adbed0"
    property int distanceLeft: -1
    property int distanceUnit: -1
    property string remaining: distanceLeft < 0 ? "–" : distanceLeft+(distanceUnit===0 ? " km" : " mi")
    property int page: 0
    property var trip: [0,0,0]
    property bool entered: trip[0] > 0
    property int powerRate: -1
    property int fuelRate: -1
    property bool priced: entered && (!trip[1] || powerRate>=0) && (!trip[2] || fuelRate>=0)
    property real powerCost: trip[1]*Math.max(0,powerRate)/100
    property real fuelCost: trip[2]*Math.max(0,fuelRate)/100
    property real cost: powerCost+fuelCost
    property var rates: ["",""]
    property int rateField: 0
    function editRate(k) {
        var a = rates.slice(0), v = a[rateField]
        if (k === 11) v = v.slice(0,-1)
        else if (k === 9) { if (v.indexOf(".") < 0) v = (v || "0")+"." }
        else {
            var digit = k === 10 ? "0" : String(k+1)
            v = v === "0" ? digit : v+digit
        }
        if (/^[0-9]{0,3}([.][0-9]{0,2})?$/.test(v)) {
            a[rateField] = v; rates = a
            var cents = v === "" ? -1 : Math.round(Number(v)*100)
            if (rateField === 0) powerRate = cents
            else fuelRate = cents
        }
    }
    property var draft: ["","",""]
    property int field: 0
    property bool valid: Number(draft[0]) > 0 && draft[1] !== "" && draft[2] !== ""
    function fmt(n, digits) { return n.toFixed(digits).replace(".",",") }
    function per(n, digits) { return trip[0] > 0 ? fmt(100*n/trip[0],digits) : "–" }
    function edit(k) {
        var a = draft.slice(0), v = a[field]
        if (k === 11) v = v.slice(0,-1)
        else if (k === 9) { if (v.indexOf(".") < 0) v = (v || "0")+"." }
        else {
            var digit = k === 10 ? "0" : String(k+1)
            v = v === "0" ? digit : v+digit
        }
        if (/^[0-9]{0,5}([.][0-9]{0,2})?$/.test(v)) { a[field] = v; draft = a }
    }
    function applyTrip() {
        if (!valid) return
        trip = [Number(draft[0]),Number(draft[1]),Number(draft[2])]
        page = 0
    }

    Rectangle {
        x: root.placeX; y: root.placeY-root.banner
        width: root.placeWidth; height: root.banner; visible: height > 0
        color: "#0d1826"
        Label { anchors.centerIn: parent; size: 34; text: "XC90 Dashboard   /   T8" }
    }
    Rectangle {
        x: root.placeX; y: root.placeY
        width: root.placeWidth; height: root.placeHeight; clip: true
        gradient: Gradient {
            GradientStop { position: 0; color: "#182e43" }
            GradientStop { position: 1; color: "#09111d" }
        }
        Item {
            visible: !root.full
            anchors.centerIn: parent
            width: 748; height: 340
            scale: Math.min(parent.width/width,parent.height/height)
            Label { width: 748; y: 18; text: (entered ? "Mano kelionė" : "Likęs nuotolis") + "   ·   v" + Version.name; color: muted; size: 24 }
            Label { y: 72; width: 748; visible: !entered; text: remaining; size: 74; color: electric }
            Label { y: 170; width: 748; visible: !entered; text: distanceLeft < 0 ? "Nuotolio duomenų nėra" : "„Volvo“ kelionės kompiuteris"; color: muted; size: 24 }
            Repeater {
                model: ["kWh/100 km","l/100 km"]
                Item {
                    visible: entered; x: index*374; y: 75; width: 374
                    Label { width: 374; text: per(trip[index+1],1); size: text.length>7 ? 40 : 68; color: index ? petrol : electric }
                    Label { y: 89; width: 374; text: modelData }
                }
            }
            Key { x: 36; y: 230; width: 676; height: 92; selected: true; label: "Visas ekranas    ›"; onTapped: root.wantsFullScreen() }
        }
        Item {
            visible: root.full === 1
            width: 748; height: 856; anchors.centerIn: parent
            scale: Math.min(parent.width/width,parent.height/height)
            Label { x: 36; y: 24; text: "XC90"; size: 36; font.bold: true }
            Label { x: 160; y: 24; text: "T8"; size: 36; color: petrol }
            Label { x: 224; y: 36; text: "T W I N   E N G I N E"; color: muted; size: 18 }
            Label {
                x: 420; width: 292; y: 13; size: 21; horizontalAlignment: Text.AlignRight
                text: page === 3 ? "DIAGNOSTIKA" : page === 2 ? "RANKINĖ ĮVESTIS" : page === 1 ? "MANO KAINOS" : entered ? "MANO KELIONĖ" : "AUTOMOBILIS"
                color: electric
            }
            Label {
                x: 420; width: 292; y: 44; size: 20; horizontalAlignment: Text.AlignRight
                text: "v" + Version.name; color: muted
            }
            Rectangle { x: 36; y: 86; width: 676; height: 1; color: "#405569" }
            Item {
                visible: page === 0
                Rectangle {
                    x: 36; y: 110; width: 676; height: 82; radius: 10; color: "#152c3b"
                    Label { x: 21; height: 82; text: "Likęs nuotolis"; color: muted }
                    Label { x: 307; width: 345; height: 82; horizontalAlignment: Text.AlignRight; text: remaining; size: 37; color: electric }
                }
                Repeater {
                    model: ["Elektra","Benzinas"]
                    Item {
                        x: 20 + index*354; y: 220; width: 354
                        Label { width: 354; text: modelData; color: index ? petrol : electric; size: 30 }
                        Label { width: 354; y: 43; text: per(trip[index+1],1); size: text.length > 6 ? 48 : text.length > 4 ? 72 : 102 }
                        Label { width: 354; y: 177; text: index ? "l/100 km" : "kWh/100 km"; color: muted }
                    }
                }
                Rectangle { x: 373; y: 226; width: 1; height: 198; color: "#405569" }
                Rectangle { x: 36; y: 463; width: 676; height: 1; color: "#405569" }
                Label { visible: !entered; y: 496; width: 748; text: "Automatinių sąnaudų duomenų nėra"; size: 29 }
                Label { visible: !entered; y: 551; width: 748; text: "Įvesk atstumą, sunaudotas kWh ir litrus."; color: muted; size: 24 }
                Key { visible: !entered; x: 36; y: 622; width: 676; height: 90; label: "Įvesti kelionę"; selected: true; onTapped: page = 2 }
                Repeater {
                    model: [" km"," kWh"," l"]
                    Label { visible: entered; width: 234; x: 23+234*index; y: 485; text: fmt(trip[index],2)+modelData; size: text.length > 11 ? 24 : 28 }
                }
                Rectangle { visible: entered; x: 36; y: 540; width: 676; height: 1; color: "#405569" }
                Key { visible: entered && !priced; x: 36; y: 608; width: 676; height: 90; label: "Įvesti kainas"; onTapped: page=1 }
                Item {
                    visible: priced
                    Label { x: 36; y: 564; text: "Kaina už 100 km"; color: muted }
                    Label { x: 36; y: 602; text: per(cost,2)+" €"; size: text.length > 10 ? 32 : 46 }
                    Label { x: 412; y: 564; width: 300; horizontalAlignment: Text.AlignRight; text: "Iš viso"; color: muted }
                    Label { x: 382; y: 602; width: 330; horizontalAlignment: Text.AlignRight; text: fmt(cost,2)+" €"; size: text.length > 10 ? 32 : 46 }
                    Rectangle {
                        x: 36; y: 680; width: 676; height: 9; radius: 4; color: cost > 0 ? petrol : "#405569"
                        Rectangle { height: 9; radius: 4; width: cost > 0 ? parent.width*powerCost/cost : 0; color: electric }
                    }
                    Label { x: 36; y: 706; text: "Elektra  "+fmt(powerCost,2)+" €"; size: 23; color: electric }
                    Label { x: 376; width: 336; horizontalAlignment: Text.AlignRight; y: 706; text: "Benzinas  "+fmt(fuelCost,2)+" €"; size: 23; color: petrol }
                    MouseArea { x: 24; y: 544; width: 700; height: 205; onClicked: page = 1 }
                }
            }
            Item {
                visible: page === 1 || page === 2
                Repeater {
                    model: ["Elektra, €/kWh","Benzinas, €/l"]
                    Item {
                        visible: page === 1; x: 36+342*index; y: 113
                        Label { width: 334; text: modelData; color: muted; size: 24 }
                        Key {
                            width: 334; height: 86; y: 44; selected: rateField === index
                            label: rates[index].replace(".",",") || "–"; size: 36
                            onTapped: rateField = index
                        }
                    }
                }
                Repeater {
                    model: ["Atstumas, km","Elektra, kWh","Benzinas, l"]
                    Item {
                        visible: page === 2; x: 36+228*index; y: 113
                        Label { width: 220; text: modelData; color: muted; size: 24 }
                        Key {
                            width: 220; height: 86; y: 44; selected: field === index
                            label: draft[index].replace(".",",") || "–"; size: 36
                            onTapped: field = index
                        }
                    }
                }
                Grid {
                    x: 36; y: 270; columns: 3; spacing: 8
                    Repeater {
                        model: ["1","2","3","4","5","6","7","8","9",",","0","Trinti"]
                        Key { width: 220; height: 82; label: modelData; size: 35; onTapped: { if (page===1) root.editRate(index); else root.edit(index) } }
                    }
                }
                Key { visible: page === 1; x: 36; y: 647; width: 676; height: 90; selected: true; label: "Grįžti į sąnaudas"; onTapped: page = 0 }
                Key { visible: page === 2; x: 36; y: 647; width: 676; height: 90; enabled: valid; selected: true; label: valid ? "Skaičiuoti" : "Įvesk km, kWh ir litrus"; onTapped: root.applyTrip() }
            }
            Diagnostics { id: diagnosticsPage; host: root; objectName: "diagnostics"; visible: page === 3; width: 748; height: 748 }
            Row {
                x: 24; y: 764; spacing: 8
                Repeater {
                    model: ["Sąnaudos","Kainos","Įvesti","Testas"]
                    Key { width: 169; height: 80; label: modelData; selected: page === index; ink: selected ? "#93dcff" : "#d3dfe9"; onTapped: page = index }
                }
            }
        }
    }
}
