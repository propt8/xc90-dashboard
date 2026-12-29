import QtQuick 2.0
Item {
    id: diag
    property var host
    property bool busy: false
    property int count: 0
    property int changes: 0
    property int error: 0
    property var dataRow: []
    property int group: 0
    property var extra: []
    property var names: ['light0_raw', 'light4_raw', 'tyre1_raw', 'tyre2_raw', 'tyre3_raw', 'tyre4_raw', 'door1_raw', 'door2_raw', 'door3_raw', 'door4_raw', 'tailgate_raw', 'window1_raw', 'window2_raw', 'window3_raw', 'window4_raw', 'roof_raw', 'climate1_raw', 'climate2_raw', 'air_raw', 'temp_unit', 'clock_format', 'locale_speed_unit', 'speed_raw', 'heading_raw']
    property var titles: [["Kuras dabar","Kuro vidurkis","Testo greičio vid.","Likęs nuotolis"],
                          ["Greitis  /  kryptis","Padangos 1–4","Apšvietimas","Temp. / laikas / greitis"],
                          ["Durys 1–4","Bagažinė  /  stogas","Langai 1–4","Klimatas  /  oras"]]
    property var groups: [[[22,23],[2,3,4,5],[0,1],[19,20,21]],[[6,7,8,9],[10,15],[11,12,13,14],[16,17,18]]]
    function codes(i) {
        if (!group || !hasData) return "–"
        var fields = groups[group-1][i], parts = []
        for (var j=0; j<fields.length; j++) parts.push(extra[fields[j]])
        return parts.join("   ")
    }
    function motionText() {
        if (!hasData) return "–"
        var speed = host.extraMask & (1<<24) ? "≈"+host.speed_kmh_est+" km/h" : "–"
        var angle = host.heading_raw
        var valid = host.motionStatus === 1 && (host.extraMask & (1<<23)) && angle >= 0 && angle <= 3600
        return speed+"   "+(valid ? host.fmt((angle%3600)/10,1)+"°" : "–")
    }
    function tripText(i) {
        if (!hasData) return "–"
        if (i < 2) {
            var n = dataRow[i][0]
            if (n === 0) return "Nepatvirtinta"
            return n > 0 && n < 10000 ? "Kodas "+n : "–"
        }
        if (i === 2) return host.extraMask & (1<<25) ? "≈"+host.fmt(host.test_avg_kmh_x10_est/10,1)+" km/h" : "–"
        return value(i)
    }
    function motionSummary() {
        if (!(host.extraMask & (1<<26))) return "Laukiama greičio duomenų"
        return "Greičio įrašai  "+host.test_speed_samples+"    ·    Maks. ≈"+host.test_peak_kmh_est+" km/h"
    }
    function displayCodes(i) {
        if (!hasData) return "–"
        if (group === 1 && i === 0) return motionText()
        if (group === 1 && i === 1) {
            var tyres = []
            for (var k=2; k<6; ++k) tyres.push(extra[k] === "255" ? "–" : extra[k])
            return tyres.join("   ")
        }
        return codes(i)
    }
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
        if (busy) { busy = false; host.endTrip(); error = -5; dataRow = [] }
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
                     [host.extraMask & (1<<24) ? host.speed_kmh_est : -1,host.speedUnit],[host.rawRange,host.rangeUnit]]
        var values = []
        for (var i=0; i<names.length; ++i)
            values.push((host.extraMask & (1<<i)) ? String(host[names[i]]) : "–")
        extra = values
        var str = JSON.stringify([fresh,values])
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
        return n === 0 ? "–" : String(n)
    }
    onVisibleChanged: if (!visible) cancel()
    Timer { interval: 1000; repeat: true; running: diag.busy; onTriggered: diag.sample() }
    Row {
        x: 36; y: 99; spacing: 6
        Repeater {
            model: ["Kelionė","Signalai","Salonas"]
            Key {
                width: 151; height: 59; size: 23; label: modelData
                selected: diag.group === index
                onTapped: diag.group=index
            }
        }
    }
    Label {
        x: 507; width: 205; y: 115; horizontalAlignment: Text.AlignRight; size: 22
        text: error ? "Klaida E"+(-error) : busy ? "Skaitoma  "+count+" / 12" : hasData ? "Baigta  12 / 12" : "IHU 3.2"
        color: error ? yellow : green
    }
    Label { x: 36; y: 174; text: "Rodmuo"; size: 20; color: dim }
    Label { x: 315; width: 397; horizontalAlignment: Text.AlignRight; y: 174; text: group === 2 ? "„Sensus“ kodai" : "Reikšmė"; size: 20; color: dim }
    Repeater {
        model: 4
        Item {
            y: 205+index*59; width: 748; height: 59
            Rectangle { x: 36; width: 676; height: 1; color: "#405569" }
            Label { x: 36; height: 59; text: diag.titles[diag.group][index]; size: text.length>18 ? 23 : 26 }
            Label {
                x: 328; width: 384; height: 59
                horizontalAlignment: Text.AlignRight
                text: diag.group ? diag.displayCodes(index) : diag.tripText(index)
                size: text.length > 21 ? 19 : text.length > 14 ? 24 : 30
                color: text === "Nepatvirtinta" || text.indexOf("Kodas ") === 0 ? diag.yellow : diag.green
            }
        }
    }
    Label {
        width: 748; y: 450; size: 20; color: dim
        text: !hasData ? "AF85 / AF86 neskaitomi  ·  " + (host.eventLibrary === 1 ? "NDeviceLib failas rastas" : host.eventLibrary === -1 ? "NDeviceLib failo nematyti" : "Biblioteka netikrinta") :
              group === 0 ? motionSummary() :
              group === 1 ? (host.motionStatus === 1 ? "Gautas judėjimo įrašas" : host.motionStatus === 0 ? "Naujo judėjimo įrašo nėra" : "Judėjimo duomenys neprieinami") :
              host.extensionStatus === 1 ? "Gauti visi salono laukai" : host.extensionStatus === 2 ? "Gauta dalis salono laukų" : "Salono duomenys neprieinami"
    }
    Rectangle {
        x: 36; y: 489; width: 676; height: 80; radius: 10; color: "#152c3b"
        Label {
            x: 14; y: 9; size: 23
            text: ["Siuntimas išjungtas",host.syncPreference === 1 ? "Adresas įsimintas" : "Siuntimas įjungtas","Siunčiama…","Žurnalas išsiųstas","Nepavyko išsiųsti"][host.syncState]
            color: diag.online && !host.syncError ? diag.green : "#ecf6ff"
        }
        Label {
            x: 14; y: 44; width: 329; horizontalAlignment: Text.AlignLeft; size: 19
            text: host.syncError ? ["","Patikrink interneto ryšį","TLS klaida. Patikrink laikrodį","Serveris nepriėmė","Ryšys neleidžiamas","Patikrink adresą"][host.syncError] :
                  diag.online ? diag.prefix+".webhook.cool" : "Testas be siuntimo"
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
        x: 27; width: 694; y: 576; size: 22; color: error || host.syncPreference > 1 ? yellow : "#e4f2ff"
        text: error ? ["","Biblioteka nepasiekiama","Sąsaja nepalaikoma","Nėra atsako","Neatpažintas duomenų formatas","Bandymas nutrauktas","Nėra ryšio su „Sensus“"][-error] :
              host.syncPreference === 3 ? "Nepavyko ištrinti adreso. Jis gali likti po paleidimo." :
              host.syncPreference === 4 ? "Adreso nuskaityti nepavyko. Siuntimas išjungtas." :
              host.syncPreference === 2 ? "Adresas neišsaugotas. Siųsime tik šį seansą." :
              hasData ? (group === 0 ? "Kuro nulio patvirtinti negalime. Kuro kodai be mastelio." : "Pasikeitusių įrašų skaičius  "+changes) : "Bandyk tik pastatęs automobilį"
    }
    Label {
        width: 748; y: 611; size: 22; color: host.usbStatus < 0 ? yellow : host.usbStatus > 0 ? green : dim
        text: host.usbStatus > 0 ? "Įrašyta į USB · XC90-test-"+host.usbStatus+".csv" :
              host.usbStatus < 0 ? ["","Prijunk USB atmintuką ir bandyk dar kartą","Palik prijungtą vieną USB atmintuką","USB įrašymo klaida. Patikrink atmintuką.","Nėra įrašų","USB jau yra 99 žurnalai","Nepavyko išsaugoti. Pakartok."][-host.usbStatus] :
              diag.group === 2 ? "Salono kodai pateikti be perskaičiavimo" : "≈ Greičio mastelis dar nepatvirtintas šiame XC90"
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
        Label { y: 558; width: 748; size: 22; text: "Po kiekvieno testo siųsime rodmenis be VIN ir GPS." }
        Label { y: 596; width: 748; size: 21; text: "Automobilis įsimins adresą. „Išjungti“ jį ištrins."; color: diag.dim }
        Key { x: 36; y: 651; width: 330; height: 84; label: "Atšaukti"; onTapped: { diag.pairing=false; diag.prefix="" } }
        Key { x: 382; y: 651; width: 330; height: 84; label: "Įjungti ir įsiminti"; enabled: diag.validPrefix; selected: true; onTapped: diag.connectHook() }
    }
}
