import QtQuick 2.0
Item {
    id: diag
    property var host
    property bool busy: false
    property int count: 0
    property int changes: 0
    property int error: 0
    property var dataRow: []
    property string lastRow: ""
    property bool hasData: dataRow.length === 4
    property color dim: "#adbed0"
    property color green: "#72e5ce"
    property color yellow: "#ffda8c"
    property bool online: host.syncState !== 0
    property bool canSave: !busy && host.eventLibrary !== 0 && (count > 0 || (error < 0 && error >= -4))
    property bool pairing: false
    property string prefix: ""
    property bool validPrefix: /^[a-z0-9]([a-z0-9-]{0,61}[a-z0-9])?$/.test(prefix)
    function connectHook() {
        if (!validPrefix) return
        host.hookKey(0)
        for (var i=0; i<prefix.length; ++i) host.hookKey(prefix.charCodeAt(i))
        host.hookKey(1)
        if (host.syncState === 1) pairing=false
    }
    function finish() {
        busy = false
        if (host.syncState === 1 && (count === 12 || (error <= -1 && error >= -4))) host.uploadTrip()
    }
    function cancel() {
        if (busy) { busy = false; error = -5; dataRow = [] }
    }
    function start() {
        count = 0; error = 0; changes = 0; lastRow = ""; dataRow = []
        host.usbStatus = 0
        host.eventLibrary = 0
        host.beginTrip()
        if (!host.eventLibrary) { error = -6; return }
        busy = true
        sample()
    }
    function sample() {
        if (!busy) return
        if (!visible || !host.full) { cancel(); return }
        host.tripStatus = 0
        host.readTrip()
        if (host.tripStatus !== 1) {
            error = host.tripStatus || -6
            dataRow = []; finish()
            return
        }
        var fresh = [[host.rawFuel,host.fuelUnit],[host.rawMean,host.fuelUnit],
                     [host.rawSpeed,host.speedUnit],[host.rawRange,host.rangeUnit]]
        var str = JSON.stringify(fresh)
        if (count && str !== lastRow) changes++
        lastRow = str
        dataRow = fresh
        count++
        if (count >= 12) finish()
    }
    function value(i) {
        if (!hasData) return "–"
        var n = dataRow[i][0]
        if (n < 0 || n >= 10000) return "–"
        if (i === 3 && n > 0) {
            if (dataRow[i][1] === 0) return n+" km"
            if (dataRow[i][1] === 1) return n+" mi"
        }
        return n === 0 ? "0 ?" : String(n)
    }
    function unitCode(i) {
        if (!hasData) return "–"
        var n = dataRow[i][1]
        return n < 0 || n > (i < 2 ? 3 : 1) ? "?" : String(n)
    }
    onVisibleChanged: if (!visible) cancel()
    Timer { interval: 1000; repeat: true; running: diag.busy; onTriggered: diag.sample() }
    Label { x: 36; y: 112; text: "Kelionės kompiuteris"; size: 33 }
    Label {
        x: 435; width: 277; y: 118; horizontalAlignment: Text.AlignRight; size: 23
        text: error ? "Klaida E"+(-error) : busy ? "Skaitoma   "+count+" / 12" : hasData ? "Baigta   12 / 12" : "IHU 3.2"
        color: error ? yellow : green
    }
    Label { x: 36; y: 165; text: "Rodmuo"; size: 21; color: dim }
    Label { x: 370; width: 205; y: 165; text: "Reikšmė"; size: 21; color: dim }
    Label { x: 566; width: 163; y: 165; text: "Vieneto kodas"; size: 21; color: dim }
    Repeater {
        model: ["Kuras dabar","Kuro vidurkis","Vidutinis greitis","Likęs nuotolis"]
        Item {
            y: 200+index*61; width: 748; height: 61
            Rectangle { x: 36; width: 676; height: 1; color: "#405569" }
            Label { x: 36; height: 61; text: modelData; size: 28 }
            Label { x: 370; width: 205; height: 61; text: diag.value(index); size: 33; color: text === "0 ?" ? diag.yellow : diag.green }
            Label { x: 566; width: 163; height: 61; text: diag.unitCode(index); size: 25; color: diag.dim }
        }
    }
    Label {
        width: 748; y: 451; size: 20; color: dim
        text: "AF85 / AF86 neskaitomi  ·  " + (host.eventLibrary === 1 ? "NDeviceLib failas rastas" : host.eventLibrary === -1 ? "NDeviceLib failo nematyti" : "Biblioteka netikrinta")
    }
    Rectangle {
        x: 36; y: 489; width: 676; height: 80; radius: 10; color: "#152c3b"
        Label {
            x: 14; y: 9; size: 23
            text: ["webhook.cool","Siuntimas įjungtas","Siunčiama…","Žurnalas išsiųstas","Nepavyko išsiųsti"][host.syncState]
            color: diag.online && !host.syncError ? diag.green : "#ecf6ff"
        }
        Label {
            x: 14; y: 44; width: 329; horizontalAlignment: Text.AlignLeft; size: 19
            text: host.syncError ? ["","Patikrink interneto ryšį","TLS klaida. Patikrink laikrodį","Serveris nepriėmė","Ryšys neleidžiamas","Patikrink adresą"][host.syncError] :
                  diag.online ? diag.prefix+".webhook.cool" : "Automatiškai po testo"
            color: host.syncError ? diag.yellow : diag.dim
        }
        Key {
            x: 348; y: 7; height: 66; width: 144; size: 21
            label: "Siųsti"
            enabled: diag.canSave && (host.syncState === 1 || host.syncState === 4)
            onTapped: host.uploadTrip()
        }
        Key {
            x: 502; y: 7; height: 66; width: 165; size: 21
            enabled: !diag.busy && host.syncState !== 2
            label: diag.online ? "Išjungti" : "Nustatyti"
            onTapped: {
                if (diag.online) { host.hookKey(0); diag.prefix="" }
                else diag.pairing=true
            }
        }
    }
    Label {
        x: 27; width: 694; y: 576; size: 22; color: error ? yellow : "#e4f2ff"
        text: error ? ["","Biblioteka nepasiekiama","Sąsaja nepalaikoma","Nėra atsako","Neatpažintas duomenų formatas","Bandymas nutrauktas","Nėra ryšio su „Sensus“"][-error] :
              hasData ? "Pokyčių: "+changes+"    ·    0 ? – nulis arba nėra duomenų" : "Bandyk tik pastatęs automobilį"
    }
    Label {
        width: 748; y: 611; size: 22; color: host.usbStatus < 0 ? yellow : host.usbStatus > 0 ? green : dim
        text: host.usbStatus > 0 ? "Įrašyta į USB · XC90-test-"+host.usbStatus+".csv" :
              host.usbStatus < 0 ? ["","Prijunk USB atmintuką ir bandyk dar kartą","Palik prijungtą vieną USB atmintuką","USB įrašymo klaida. Patikrink atmintuką.","Nėra įrašų","USB jau yra 99 žurnalai","Nepavyko išsaugoti. Pakartok."][-host.usbStatus] :
              "Kuro ir greičio reikšmės neperskaičiuotos"
    }
    Key {
        x: 36; y: 654; width: 330; height: 84; selected: true
        enabled: host.syncState !== 2 && !diag.pairing
        label: busy ? "Stabdyti" : count || error ? "Kartoti testą" : "Pradėti testą"
        onTapped: { if (diag.busy) diag.cancel(); else diag.start() }
    }
    Key {
        x: 382; y: 654; width: 330; height: 84
        enabled: diag.canSave && host.usbStatus <= 0
        label: host.usbStatus > 0 ? "Įrašyta" : "Žurnalas į USB"
        onTapped: { host.usbStatus = -6; host.saveTrip() }
    }
    Rectangle {
        anchors.fill: parent; visible: diag.pairing; color: "#0d1826"
        MouseArea { anchors.fill: parent }
        Label { y: 26; width: 748; size: 34; text: "Siųsti į webhook.cool" }
        Label { y: 85; width: 748; size: 23; color: diag.dim; text: "Telefone atverk webhook.cool ir įvesk dalį iki pirmo taško." }
        Rectangle {
            x: 30; y: 138; width: 688; height: 75; radius: 10; color: "#152c3b"
            Label {
                x: 15; width: 460; height: 75; horizontalAlignment: Text.AlignRight; size: 28
                elide: Text.ElideLeft; color: diag.green; text: diag.prefix || "…"
            }
            Label { x: 475; height: 75; size: 28; text: ".webhook.cool" }
        }
        Grid {
            x: 22; y: 236; columns: 10; spacing: 5
            Repeater {
                model: "1234567890qwertyuiopasdfghjkl-zxcvbnm".split("")
                Key {
                    width: 66; height: 70; size: 30; label: modelData
                    onTapped: if (diag.prefix.length < 63) diag.prefix+=modelData
                }
            }
        }
        Key { x: 519; y: 461; width: 208; height: 70; label: "Trinti"; onTapped: diag.prefix=diag.prefix.slice(0,-1) }
        Label { y: 558; width: 748; size: 22; text: "Po testo rodmenys ir klaidos bus siunčiami šiuo adresu." }
        Label { y: 596; width: 748; size: 21; text: "Adresas galios tik šį seansą. VIN ir GPS nesiunčiami."; color: diag.dim }
        Key { x: 36; y: 651; width: 330; height: 84; label: "Atšaukti"; onTapped: { diag.pairing=false; diag.prefix="" } }
        Key { x: 382; y: 651; width: 330; height: 84; label: "Įjungti"; enabled: diag.validPrefix; selected: true; onTapped: diag.connectHook() }
    }
}
