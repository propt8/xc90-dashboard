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
            busy = false; dataRow = []
            return
        }
        var fresh = [[host.rawFuel,host.fuelUnit],[host.rawMean,host.fuelUnit],
                     [host.rawSpeed,host.speedUnit],[host.rawRange,host.rangeUnit]]
        var str = JSON.stringify(fresh)
        if (count && str !== lastRow) changes++
        lastRow = str
        dataRow = fresh
        count++
        if (count >= 12) busy = false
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
    Rectangle {
        x: 36; y: 451; width: 676; height: 111; radius: 10; color: "#152c3b"
        Label { x: 17; y: 13; text: "Elektra · AF85     /     Rekuperacija · AF86"; color: diag.dim; size: 23 }
        Label { x: 17; y: 58; text: "Rodmenys neprieinami"; size: 23 }
        Label {
            x: 310; y: 58; width: 348; horizontalAlignment: Text.AlignRight; size: 22
            text: host.eventLibrary === 1 ? "NDeviceLib failas rastas" : host.eventLibrary === -1 ? "NDeviceLib failo nematyti" : "Biblioteka netikrinta"
            color: diag.dim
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
        label: busy ? "Stabdyti" : count || error ? "Kartoti testą" : "Pradėti testą"
        onTapped: { if (diag.busy) diag.cancel(); else diag.start() }
    }
    Key {
        x: 382; y: 654; width: 330; height: 84
        enabled: !diag.busy && host.eventLibrary !== 0 && (diag.count > 0 || (diag.error < 0 && diag.error >= -4)) && host.usbStatus <= 0
        label: host.usbStatus > 0 ? "Įrašyta" : "Žurnalas į USB"
        onTapped: { host.usbStatus = -6; host.saveTrip() }
    }
}
