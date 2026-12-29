# „Sensus“ skaitikliai be OBD

Ši kūrimo šaka skirta IHU 3.2. Ankstesnė „Homebrew“ versija 0.9.1 šios sąsajos neturi.

## Kuras

„QtVictoriaIF“ grąžina kelionės struktūrą, kurioje abu ankstesnio XC90 bandymo kuro laukai buvo nuliai. [Atskira „AppSettingLib“ klasė](https://github.com/pengee/sensus-ihu-architecture/blob/main/docs/modules/aps-layout.md) turi tris skaitymo funkcijas. [IHU 3.2 pavyzdys](https://github.com/nis057489/volvo-remote-access/blob/main/car/view/signals.cpp) pateikia jų vardus. [„Car to HA“ bandyme su IHU 3.0](https://github.com/Didziulis-1/car-to-ha/blob/main/docs/ihu-3.0.md) reikšmė kito maždaug kas kilometrą, o vidurkis nesutapo su prietaisų skydeliu.

| Funkcija | Žurnalo laukas | Ribos |
|---|---|---|
| GetCurrentFuelConsumption | aps_current_raw | Atnaujinimo dažnis ir mastelis nepatvirtinti |
| GetAvgFuelConsumption | aps_average_raw | Nežinoma, kokį laikotarpį apima |
| GetFuelConsumptionUnit | aps_unit_raw | Vieneto kodas saugomas kartu su reikšmėmis |

Skaitymas vyksta matomame lange kartą per sekundę. Naudojamos bibliotekos funkcijos be tiesioginio kitų procesų atminties skaitymo, be rašymo į automobilio nuostatas ir be diagnostikos užklausų. Objekto dydis gamintojo nedokumentuotas. Jam skiriama 2048 baitų, kaip [„sensus-slint“](https://github.com/AYastrebov/sensus-slint/blob/stopwatch-0.1.4-beta/apps/slint-showcase/host/car/car.c) pavyzdyje.

Žurnale kiekvienam įrašui pateikiama atskira APS būsena, net jei nepavyko perskaityti „Qt“ duomenų. Trūkstamos reikšmės praleidžiamos. Gauti nuliai išlaikomi žurnale. Ekrane vienu metu pateikiami tik vieno šaltinio kodai.

| aps_status | Reikšmė |
|---|---|
| 1 | Atlikta bent viena kuro skaitymo užklausa |
| −1 | Biblioteka neįkelta |
| −2 | Trūksta abiejų kuro funkcijų arba objekto sukūrimo ar uždarymo funkcijos |
| −3 | Konstruktorius negrąžino laukto objekto |
| −4 | Ankstesnis pirmas bandymas nutrūko, APS šioje versijoje praleidžiamas |
| −5 | Nepavyko sukurti pirmo bandymo apsaugos failo |

Pirmas įrašas ir 12 įrašų siunta lieka atskiri. Jei matomame lange per pirmas 10 minučių po atidarymo užfiksuojamas vėlesnis APS kuro reikšmės pokytis, po visos pirminės siuntos patvirtinimo dar siunčiamas vienas aps_change pranešimas. Jame yra versija, tipas, santykinis laikas ir APS kuro laukai. Ryšio klaidos atveju galimi tų pačių duomenų pakartojimai. Paslėpus langą laukiantys pakartojimai atšaukiami.

## Energija ir rekuperacija

[IHU signalų lentelė](https://github.com/Enzo-Amorim/sensus-apps/blob/main/docs/ihu32-messages.csv) nurodo AF85 ir AF86 kaip atskirus vieno baito skaitiklius. [IHU duomenų aprašyme](https://github.com/pengee/sensus-ihu-architecture/blob/main/docs/vehicle-data.md) atitiktis programėlės gaunamiems įvykių numeriams dar nepatvirtinta. Nežinoma ir tiksli vieno žingsnio energija. „AppSettingLib“ kuro reikšmės šios informacijos neteikia.

Kompiuterinis dekoderis src/counters.h priima jau atpažintus rodmenis. Pirmas rodmuo nustato atskaitą. Esant ištisiniam srautui ir mažesniam nei 256 žingsnių prieaugiui per intervalą, skirtumas skaičiuojamas moduliu 256. Po pranešimo apie nutrūkusį srautą ar naują kelionę atskaita nustatoma iš naujo. Be žinomos dažnio ribos saugaus intervalo parinkti negalima. Šis dekoderis nenaudojamas automobilyje. Kol nėra patvirtintos įvykių sąsajos ir matavimo skalės, programa neskaičiuoja kWh.
