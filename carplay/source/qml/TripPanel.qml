import QtQuick 2.0

Item {
    id: panel
    property var host
    property int stripHeight: 48
    objectName: "xc90Panel"
    property int mode: 1
    property bool expanded: mode===3
    property bool confirmHud: false
    property bool hudReady: host.hudOutput!==7 && (guide.stateCode===2 || guide.stateCode===3 || guide.stateCode===5 ||
                                                  guide.stateCode===8 || (guide.stateCode===6 && guide.verb!==""))
    property bool retryLink: !hudOn && host.hudOutput!==7 && guide.stateCode===7 &&
                             (guide.problem===1 || guide.problem===2)
    property bool hudOn: (host.hudOutput>=1 && host.hudOutput<=3) || host.hudOutput===6
    onExpandedChanged: if(!expanded) confirmHud=false
    property int videoY: stripHeight
    property int videoW: width
    property int videoH: height-videoY
    property string syncLabel: host.tripSync===3 ? "Išsiųsta" : host.tripSync===4 ? "Neišsiųsta" :
                               host.tripSync===5 ? "Kartojama" : host.tripSync===0 ? "Laukiama" : "Siunčiama"
    // Tenths are a hypothesis for this XC90's APS unit 0 only. Keep the
    // estimate separate from confirmed values and reject startup zeroes.
    function apsEstimate(n) { return host.apsUnit===0 && n>0 && n<=999 ? n : -1 }
    property int meanFuel: apsEstimate(host.apsMean)
    property int recentFuel: apsEstimate(host.apsCurrent)
    property int estimatedFuel: meanFuel>0 ? meanFuel : recentFuel
    property bool estimating: host.fuelTenths<0 && estimatedFuel>0
    property bool showRange: host.fuelTenths<0 && !estimating && host.tripRange>=0
    property var values: [estimating ? estimatedFuel : host.fuelTenths, host.useTenths, host.regenTenths]
    property var tripIcons: ["road.png", "fuel.png", "clock.png"]
    property string elapsed: duration(host.tripSeconds)
    property string travelled: host.tripMetres<0 ? "—" : (host.tripMetres/1000).toFixed(1).replace(".",",")
    function two(n) { return (n<10 ? "0" : "") + n }
    function duration(n) {
        if(n<0) return "—"
        var h=Math.floor(n/3600)
        return (h ? h+":" : "")+two(Math.floor(n/60)%60)+":"+two(n%60)
    }
    property var units: ["l/100 km", "kWh/100 km", "kWh"]
    property var icons: ["fuel.png", "power.png", "regen.png"]
    property var labels: [estimating ? (meanFuel>0 ? "Vidutinės sąnaudos (APS)" : "Paskutinės sąnaudos (APS)") : "Kuro sąnaudos", "Elektros sąnaudos", "Rekuperacija"]
    function decimal(n) { return Math.floor(n/10) + "," + n%10 }
    function number(i) {
        var n=values[i]
        if (n<0 || n>9999) return "—"
        return (i===0 && estimating ? "≈" : i===2 && n>0 ? "+" : "") + decimal(n)
    }
    function raw(n) { return n<0 ? "—" : ""+n }
    function select(next) {
        mode=next
        host.probe(expanded ? 11 : 13)
    }
    onVisibleChanged: if(!visible && expanded) select(1)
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
                    x: [0,220,486][index]; width: [220,266,222][index]; height: row.height
                    Rectangle {
                        visible: index!==0; width: 1; height: 23
                        anchors.verticalCenter: parent.verticalCenter; color: "#64707b"
                    }
                    Row {
                        anchors.centerIn: parent; spacing: 10
                        Image { width: 28; height: 28; anchors.verticalCenter: parent.verticalCenter; source: panel.tripIcons[index]; smooth: true }
                        Text {
                            id: value
                            objectName: "value"+index
                            font.pixelSize: index===1 ? 23 : 26; font.bold: true
                            color: index===0 ? "#78efad" : "#f4f7fa"
                            text: index===0 ? panel.travelled : index===1 ?
                                  (host.tripRange<0 ? "—" : "Liko "+host.tripRange) : panel.elapsed
                        }
                        Text {
                            anchors.baseline: value.baseline; color: "#d2dbe2"
                            objectName: "unit"+index
                            text: index===0 ? "km" : index===1 ? (host.rangeMiles ? "mi" : "km") : ""
                            font.pixelSize: 18
                        }
                    }
                }
            }
            Text {
                x: 708; width: 36; anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignHCenter; color: "#dce6ee"
                text: panel.expanded ? "×" : "⌄"; font.pixelSize: 30
            }
            MouseArea { anchors.fill: parent; onClicked: panel.select(panel.expanded ? 1 : 3) }
        }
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
            Rectangle {
                objectName: "autoHudTrip"; x: 468; y: 36; width: 242; height: 74; radius: 22
                color: host.autoHud ? "#133c38" : "#162939"
                Text { x: 20; anchors.verticalCenter: parent.verticalCenter; text: "Auto HUD"; color: "white"; font.pixelSize: 23 }
                Rectangle {
                    x: 150; y: 15; width: 76; height: 44; radius: 22
                    color: host.autoHud ? "#32bb86" : "#526273"
                    Rectangle { x: host.autoHud ? 36 : 4; y: 4; width: 36; height: 36; radius: 18; color: "white" }
                }
                MouseArea { anchors.fill: parent; onClicked: host.toggleAutoHud() }
            }
            Repeater {
                model: 3
                delegate: Item {
                    x: 38; y: 132+index*72; width: 672; height: 72
                    Rectangle { width: parent.width; height: 1; color: "#2b3846" }
                    Image { width: 34; height: 34; source: panel.icons[index]; anchors.verticalCenter: parent.verticalCenter }
                    Text { x: 54; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 26; color: "white"; text: panel.labels[index] }
                    Text { objectName: "detailValue"+index; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 26; color: index===2 ? "#78efad" : "white"; text: panel.number(index)+"  "+panel.units[index] }
                }
            }
            Rectangle { x: 38; y: 348; width: 672; height: 1; color: "#2b3846" }
            Text {
                objectName: "rangeText"; x: 38; y: 365; color: "#eaf3fa"; font.pixelSize: 26
                text: "Liko nuvažiuoti    "+(host.tripRange<0 ? "—" : host.tripRange+(host.rangeMiles ? " mi" : " km"))
            }
            Rectangle {
                objectName: "mirrorButton"; x: 444; y: 354; width: 266; height: 50; radius: 14
                color: host.nativeMap===1 || host.mirroring ? "#087765" : "#233548"
                Text { objectName: "turnLabel"; anchors.centerIn: parent; color: "white"; font.pixelSize: 21
                    text: host.nativeMap===1 ? "Slėpti skydelyje" : host.nativeMap===2 ? "Rodyti skydelyje" : host.mirroring ? "Slėpti posūkį" : "Posūkis skydelyje" }
                MouseArea {
                    anchors.fill: parent
                    onClicked: { var cmd=host.nativeMap===1 ? 33 : host.nativeMap===2 ? 34 : host.mirroring ? 26 : 25; panel.select(1); host.probe(cmd) }
                }
            }
            Text {
                objectName: "fuelNote"; x: 38; y: 409; font.pixelSize: 20; color: "#b1bfcc"
                text: panel.estimating ? "≈ Apytikslės APS sąnaudos" +
                      (panel.meanFuel>0 && panel.recentFuel>0 ? "   ·   Paskutinės ≈"+panel.decimal(panel.recentFuel)+" l/100 km" : "") :
                      host.fuelTenths>=0 ? "Brūkšnys reiškia, kad patikimo rodmens nėra." :
                      host.apsUnit>0 ? "Neatpažintas APS sąnaudų vienetas." : "Laukiama kuro sąnaudų duomenų iš automobilio."
            }
            Text {
                objectName: "rawText"; x: 38; y: 439; font.pixelSize: 19; color: "#b1bfcc"
                text: "APS kodai    Dabar  "+panel.raw(host.apsCurrent)+"      Vidurkis  "+panel.raw(host.apsMean)+"      Vienetas  "+panel.raw(host.apsUnit)
            }
            Rectangle {
                x: 38; y: 482; width: 672; height: 182; radius: 21
                color: "#101f2d"; border.color: "#264250"
                Text { x: 24; y: 17; objectName: "hudStatus"; text: host.autoHud && (host.hudOutput===0 || host.hudOutput===4 || host.hudOutput===8) ?
                    (guide.stateCode===7 ? "Auto HUD   /   Ryšio klaida" : "Auto HUD   /   Laukiama posūkio") : ["HUD   /   Projekcija išjungta","HUD   /   Laukiama posūkio iki 60 s","HUD   /   Ruošiama rodyklė",
                    "HUD   /   Komanda išsiųsta","HUD   /   Išvalymo komanda išsiųsta","HUD   /   Nėra atsako",
                    "HUD   /   Nepavyko išvalyti!","HUD   /   Nepasiekiamas","HUD   /   Laukimo laikas baigėsi"][host.hudOutput] || "HUD"; color: "#79dfde"; font.pixelSize: 20; font.bold: true }
            }
            Text {
                id: guide; objectName: "hudReading"; x: 62; y: 532; width: 540; font.pixelSize: 27
                property int sample: host.hudReading
                property int stateCode: sample & 15
                property int problem: sample >> 8
                property string discovery: (glyph>>2)===2 ? "H01 · Užklausa atmesta" :
                    (glyph&3)===2 ? "H01 · Kanalas be duomenų" :
                    (glyph&3)===1 ? "H01 · Kanalas neprijungtas" :
                    (glyph>>2)===1 ? "H01 · Kanalas neatidarytas" : "H01 · Telefonas neatsakė"
                property string issue: ["Ryšio klaida",discovery,"H02 · Ryšys nesuderintas",
                    "H03 · Sąranka nebaigta","H04 · Netinkamas pranešimas","H05 · Ryšys atmestas",
                    "H06 · Nepavyko išsiųsti","H07 · Duomenų srautas nutrūko","H08 · Klaidingi posūkio duomenys"][problem] || "Ryšio klaida"
                property int glyph: (sample >> 4) & 15
                property string verb: ["Tiesiai","","Šiek tiek dešinėn","","Į dešinę","","Staigiai dešinėn","","","","Staigiai kairėn","","Į kairę","","Šiek tiek kairėn",""][glyph]
                color: stateCode===6 ? "#78efad" : "#b1bfcc"
                text: (stateCode===6 && verb ? verb+"   ·   "+(sample >> 8)+" m" :
                    (["Nėra iAP2 kanalo","Jungiamasi…","Laukiama maršruto","Trūksta posūkio duomenų",
                      "Nepalaikomas manevras","Duomenys paseno","—",issue,"Maršrutas baigtas"][stateCode] || "—"))
            }
            Item {
                objectName: "hudArrow"; x: 617; y: 512; width: 56; height: 56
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
            Rectangle {
                objectName: "hudSwitch"; x: 56; y: 580; width: 636; height: 68; radius: 15
                enabled: panel.retryLink || !!host.autoHud || panel.hudOn || panel.hudReady
                color: !panel.retryLink && (panel.hudOn || host.autoHud) ? "#552d35" : enabled ? "#196050" : "#1d3140"
                Text {
                    anchors.centerIn: parent; font.pixelSize: 23; font.bold: true
                    color: parent.enabled ? "white" : "#8fa6b6"
                    text: panel.retryLink ? "Bandyti prisijungti dar kartą" : host.hudOutput===6 ? "Kartoti išvalymą" : host.autoHud ? "Išjungti Auto HUD" : panel.hudOn ? "Išjungti HUD" : "Rodyti ant stiklo"
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: { if(panel.retryLink) host.probe(24); else if(host.autoHud) host.probe(23); else if(panel.hudOn) host.probe(21); else panel.confirmHud=true }
                }
            }
            Rectangle { x: 38; y: 676; width: 672; height: 1; color: "#2b3846" }
            Text {
                objectName: "syncText"; x: 38; y: 702; font.pixelSize: 21; color: "#d2dbe2"
                text: "Žurnalas    "+panel.syncLabel+"   "+host.tripCount+"/12"
            }
            Text {
                objectName: "hudSyncText"; x: 398; y: 697; font.pixelSize: 18
                visible: host.hudSync>0
                color: host.hudSync===3 ? "#78efad" : host.hudSync===4 ? "#ffb340" : "#d2dbe2"
                text: "HUD    "+["","Eilėje","Siunčiama","Išsiųsta","Neišsiųsta","Kartojama"][host.hudSync] +
                      (host.hudSync===4 ? ([""," · tinklas"," · TLS"," · HTTP"," · leidimas"," · adresas"][host.hudDeliveryError] || "") : "")
            }
            Rectangle {
                objectName: "hudReport"; x: 398; y: 730; width: 312; height: 62; radius: 14
                enabled: host.hudSync===0 || host.hudSync===3 || host.hudSync===4
                color: enabled ? "#233548" : "#182634"
                Text {
                    anchors.centerIn: parent; font.pixelSize: 21; color: parent.enabled ? "white" : "#90a8bc"
                    text: parent.enabled ? "Siųsti HUD klaidą" : "Laukiama siuntimo"
                }
                MouseArea { anchors.fill: parent; onClicked: host.probe(27) }
            }
            Text { x: 38; y: 736; width: 350; wrapMode: Text.WordWrap; font.pixelSize: 17; color: host.autoHudError ? "#ffb340" : "#90a8bc"; text: host.autoHudError ? host.autoHudWarning : "XC90 CarPlay   /   "+host.version }
            Rectangle {
                objectName: "hudDialog"; visible: panel.confirmHud; anchors.fill: parent; color: "#ef0d141e"
                MouseArea { anchors.fill: parent }
                Rectangle {
                    anchors.centerIn: parent; width: 684; height: 464; radius: 30
                    color: "#142635"; border.color: "#38637a"
                    Text { x: 34; y: 34; color: "#80e3ce"; font.pixelSize: 22; font.bold: true; text: "HUD   /   BANDYMAS   •   IHU 3.2" }
                    Text { x: 34; y: 87; color: "white"; font.pixelSize: 34; text: "Projekcija ant stiklo" }
                    Text {
                        x: 34; y: 155; width: 616; wrapMode: Text.WordWrap
                        font.pixelSize: 24; color: "#deebf3"; lineHeight: 1.15
                        text: "Tik stovint, įjungus P. Sustabdyk gamyklinę „Volvo“ navigaciją. Rodyklė gali užstrigti arba sutrikti prietaisų skydelis. Prieš važiuodamas išjunk HUD bandymą ir patikrink, ar rodyklė dingo."
                    }
                    Rectangle {
                        x: 34; y: 353; width: 268; height: 78; radius: 18; color: "#294355"
                        Text { anchors.centerIn: parent; font.pixelSize: 24; color: "white"; text: "Atšaukti" }
                        MouseArea { anchors.fill: parent; onClicked: panel.confirmHud=false }
                    }
                    Rectangle {
                        x: 320; y: 353; width: 330; height: 78; radius: 18
                        enabled: panel.hudReady && !panel.hudOn
                        color: enabled ? "#196050" : "#294355"
                        Text { anchors.centerIn: parent; font.pixelSize: 24; color: "white"; text: parent.enabled?"Stoviu · įjungti":"Nėra duomenų" }
                        MouseArea { anchors.fill: parent; onClicked: { panel.confirmHud=false; host.probe(20) } }
                    }
                }
            }
        }
    }
}
