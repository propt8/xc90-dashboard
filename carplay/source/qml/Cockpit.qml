import QtQuick 2.0
import "Forecast.js" as Forecast

Item {
    id: dash
    property var panel
    property var host: panel.host
    property int tab: 0
    property int hour: 0
    property bool closer: false
    property double clockMs: Date.now()
    property var hours: host.locationState!==1 ? [] : Forecast.read(host.forecastJson,clockMs)
    property var current: hours.length ? hours[Math.min(hour,hours.length-1)] : null
    property string sky: hours.length ? hours[0].temperature : "—"
    property string remaining: host.tripRange<0 ? "—" : ""+host.tripRange
    property var titles: ["Sąnaudos","Kelionė","Orai"]
    property var units: [host.rangeMiles?"Liko, mi":"Liko, km","Trukmė","Nuvažiuota, km"]
    property var trip: [remaining,panel.elapsed,panel.travelled]
    property var menu: ["Rodmenys","Su juostele","Visas ekranas"]
    width: 748; height: 856
    transform: Scale { xScale: dash.parent.width/748; yScale: dash.parent.height/856 }
    Timer { interval: 30000; running: dash.visible; repeat: true; onTriggered: dash.clockMs=Date.now() }
    onVisibleChanged: {
        if(visible) clockMs=Date.now()
        else if(closer) { closer=false; host.probe(19) }
    }
    onTabChanged: hour=0
    MouseArea { width: 748; height: 484; onClicked: panel.select(1) }
    Repeater {
        model: 2
        delegate: Rectangle {
            objectName: "mapButton"+index
            x: 639; y: 20+index*104; width: 90; height: 90; radius: 26
            color: mapTap.pressed?"#27405a":"#101d2d"
            Item {
                visible: index===0; anchors.centerIn: parent; width: 35; height: 35
                Repeater {
                    model: 4
                    delegate: Item {
                        anchors.fill: parent; rotation: index*90
                        Rectangle { width: 14; height: 3; color: "white" }
                        Rectangle { width: 3; height: 14; color: "white" }
                    }
                }
            }
            Rectangle { visible: index===1; anchors.centerIn: parent; color: "white"; width: 35; height: 3 }
            Rectangle { visible: index===1 && !dash.closer; anchors.centerIn: parent; color: "white"; width: 3; height: 35 }
            MouseArea {
                id: mapTap; anchors.fill: parent
                onClicked: {
                    if(!index) panel.select(2)
                    else { dash.closer=!dash.closer; host.probe(dash.closer?18:19) }
                }
            }
        }
    }
    Rectangle {
        y: 484; width: 748; height: 372
        gradient: Gradient { GradientStop { position: 0; color: "#102235" } GradientStop { position: 1; color: "#0a1522" } }
        MouseArea { anchors.fill: parent }
        Repeater {
            model: 3
            delegate: Item {
                objectName: "dashTab"+index
                x: 23+index*234; width: 234; height: 84
                Text { anchors.centerIn: parent; text: dash.titles[index]; font.pixelSize: 27; color: dash.tab===index?"#87e3ff":"#bbcbd9" }
                Rectangle { anchors.bottom: parent.bottom; anchors.horizontalCenter: parent.horizontalCenter; width: 154; height: 4; radius: 2; visible: dash.tab===index; color: "#63d7ff" }
                MouseArea { anchors.fill: parent; onClicked: dash.tab=index }
            }
        }
        Rectangle { y: 84; height: 1; width: parent.width; color: "#314458" }
        Item {
            y: 85; width: parent.width; height: 155
            Repeater {
                model: dash.tab===2 ? dash.hours.length : 3
                delegate: Item {
                    width: dash.tab===2?149:249; height: 150; x: index*width
                    property var reading: dash.tab===2 ? dash.hours[index] : null
                    Rectangle { y: 40; width: 1; height: 73; visible: index!==0; color: "#35495a" }
                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter; y: dash.tab===2?4:24; height: 64; spacing: 12
                        Image { visible: dash.tab===0; source: index<3 ? panel.icons[index] : ""; width: 35; height: 35; anchors.verticalCenter: parent.verticalCenter }
                        Text {
                            objectName: "metric"+index
                            anchors.verticalCenter: parent.verticalCenter
                            font.pixelSize: dash.tab===3?27:dash.tab===1&&index===2?26:dash.tab===2?35:46
                            color: dash.tab===0&&index===2?"#78eabe":dash.tab===2&&index===dash.hour?"#85e2ff":"white"
                            text: dash.tab===0 && index===0 && panel.showRange ? dash.remaining :
                                  dash.tab===0 ? panel.number(index) : dash.tab===1 ? dash.trip[index] :
                                  dash.tab===3 ? dash.menu[index] : reading ? reading.temperature : ""
                        }
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter; y: dash.tab===2?65:94; color: "#bfd0de"; font.pixelSize: 24
                        objectName: "metricUnit"+index
                        text: dash.tab===0 && index===0 && panel.showRange ? dash.units[0] :
                              dash.tab===0 && index===0 && panel.estimating ? (panel.meanFuel>0?"Vid. ":"Pask. ")+panel.units[0] :
                              dash.tab===0 ? (index===2?"kWh grąžinta":panel.units[index]) : dash.tab===1 ? dash.units[index] :
                              dash.tab===3 ? ["Diagnostika","CarPlay","CarPlay"][index] : reading ? reading.hour : ""
                    }
                }
            }
            Text {
                objectName: "forecastStatus"
                visible: dash.tab===2 && !dash.hours.length
                anchors.centerIn: parent; color: "#d0deef"; font.pixelSize: 25
                text: host.locationState<0 ? "GPS nepasiekiamas" : host.locationState===0 ? "Laukiama GPS" :
                      host.locationState===2 ? "Netoliese nėra LHMT vietovės" :
                      host.weatherError===1 ? "Nepavyko prisijungti · patikrink automobilio internetą" :
                      host.weatherError===2 ? "Saugaus ryšio klaida · patikrink automobilio datą" :
                      host.weatherError===3 ? "Nepavyko perskaityti LHMT atsakymo" :
                      host.weatherError===4 ? "„Sensus“ nesuteikė interneto ryšio" :
                      host.locationState===1 ? "Nėra galiojančios LHMT prognozės" : "Laukiama LHMT prognozės"
            }
            Text {
                objectName: "dashFooter"; visible: dash.tab===2 && !!dash.current
                anchors.horizontalCenter: parent.horizontalCenter; y: 110; font.pixelSize: 20; color: "#adc6dc"
                width: 715; elide: Text.ElideRight; horizontalAlignment: Text.AlignHCenter
                text: dash.current ? dash.current.name+"   ·   "+dash.current.wind+"   ·   "+dash.current.rain+"   ·   LHMT meteo.lt" : ""
            }
            MouseArea {
                anchors.fill: parent; preventStealing: true
                property real down: 0
                onPressed: down=mouse.x
                onReleased: {
                    var dx=mouse.x-down
                    if(Math.abs(dx)>55) { dash.tab=(Math.min(2,dash.tab)+(dx<0?1:2))%3; return }
                    if(mouse.y<0 || mouse.y>=height || mouse.x<0 || mouse.x>=width) return
                    var i=Math.min(2,Math.floor(mouse.x/249))
                    if(dash.tab===2) { var h=Math.floor(mouse.x/149); if(h<dash.hours.length) dash.hour=h }
                    else if(dash.tab===3 && i>0) panel.select(i)
                    else panel.select(3)
                }
            }
        }
        Rectangle {
            objectName: "media0"
            x: 20; y: 245; width: 380; height: 109; radius: 30
            gradient: Gradient { GradientStop { position: 0; color: "#412638" } GradientStop { position: 1; color: "#271e33" } }
            Rectangle {
                x: 15; y: 18; width: 73; height: 73; radius: 19
                gradient: Gradient { GradientStop { position: 0; color: "#fa5873" } GradientStop { position: 1; color: "#9b234e" } }
                Text { anchors.centerIn: parent; color: "white"; font.pixelSize: 45; text: "♫" }
            }
            Text { x: 102; y: 19; color: "white"; font.pixelSize: 28; text: "Kas groja" }
            Row {
                x: 104; y: 63; spacing: 4
                Repeater { model: 5; delegate: Rectangle { width: 4; height: dash.host.musicActive ? [10,17,7,23,14][index] : 4; y: (24-height)/2; radius: 2; color: "#ff92ae" } }
                Text { color: "#edc8da"; font.pixelSize: 21; text: " CarPlay" }
            }
            Row {
                anchors.verticalCenter: parent.verticalCenter; x: 302; spacing: 8
                Text { visible: !dash.host.musicActive; text: "▶"; font.pixelSize: 32; color: "white" }
                Rectangle { visible: !!dash.host.musicActive; width: 7; height: 34; radius: 3; color: "white" }
                Rectangle { visible: !!dash.host.musicActive; width: 7; height: 34; radius: 3; color: "white" }
            }
            Rectangle { x: 254; y: 25; width: 1; height: 59; color: "#40ffdcec" }
            opacity: playTap.pressed || playerTap.pressed ? 0.7 : 1
            MouseArea {
                id: playerTap
                width: 255; height: parent.height
                onClicked: { dash.host.probe(16); panel.select(1) }
            }
            MouseArea {
                id: playTap
                x: playerTap.width; width: parent.width-x; height: parent.height
                onClicked: dash.host.probe(15)
            }
        }
        Rectangle {
            x: 413; y: 245; width: 192; height: 109; radius: 30
            gradient: Gradient { GradientStop { position: 0; color: "#244869" } GradientStop { position: 1; color: "#19324c" } }
            Row {
                anchors.centerIn: parent; spacing: 12
                Item {
                    width: 58; height: 56
                    Rectangle { visible: dash.hours.length>0 && dash.hours[0].sun; x: 23; y: 2; width: 34; height: 34; radius: 17; color: "#ffca48" }
                    Item {
                        visible: !dash.hours.length || dash.hours[0].cloud
                        Rectangle { x: 0; y: 27; width: 56; height: 24; radius: 12; color: "#e5f1ff" }
                        Rectangle { x: 8; y: 15; width: 34; height: 34; radius: 17; color: "#e5f1ff" }
                    }
                }
                Text { anchors.verticalCenter: parent.verticalCenter; color: "white"; font.pixelSize: 35; text: dash.sky }
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter; y: 80; color: "#b9d8ed"; font.pixelSize: 17
                visible: !dash.hours.length
                text: host.locationState<=0 ? "GPS" : host.locationState===2 ? "Už LT ribų" :
                      host.weatherError ? "Ryšio klaida" : "LHMT"
            }
            opacity: weatherTap.pressed?0.7:1
            MouseArea { id: weatherTap; anchors.fill: parent; onClicked: dash.tab=2 }
        }
        Rectangle {
            x: 618; y: 245; width: 110; height: 109; radius: 30
            color: menuTap.pressed || dash.tab===3?"#28516c":"#1a3043"
            Grid {
                columns: 3; spacing: 7; anchors.centerIn: parent
                Repeater { model: 9; Rectangle { width: 11; height: 11; radius: 2; color: "#d7eafb" } }
            }
            MouseArea { id: menuTap; anchors.fill: parent; onClicked: dash.tab=dash.tab===3?0:3 }
        }
    }
}
