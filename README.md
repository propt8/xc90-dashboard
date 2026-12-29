# XC90 Dashboard • T8

**0.8.0-beta · IHU 3.2** – kelionės sąnaudų skaičiuoklė su testo greičio suvestine, pasirenkamu JSON siuntimu į „webhook.cool“ ir CSV eksportu į USB. Ši versija išleista be programėlės testų.

Įdiegtos versijos numerį rasi viršuje dešinėje. Jis matomas ir kituose skirtukuose bei mažajame lange.

## Kaip atnaujinti ir patikrinti

1. Pastatyk automobilį. „Homebrew“ pasirink **Repositories → ↻**, tada **Apps → XC90 Dashboard → Update**. Automatinį paleidimą palik išjungtą.
2. Atidaryk **XC90 Dashboard → Visas ekranas → Testas**. Nuo 0.8.0 naudojama viršutinė navigacijos plytelė. Ji gali užimti „Volvo“ žemėlapio vietą. Ankstesnės versijos ir „SensusCarPlay“ 1.0.12 naudojo tą pačią apatinę plytelę. Ar jas atskyrus muzika lieka groti, automobilyje dar nepatvirtinta.
3. Jei nori siųsti internetu, telefone atverk [webhook.cool](https://webhook.cool/) ir palik tą puslapį atidarytą. Pirmą kartą automobilyje spausk **Nustatyti**, įvesk adreso dalį iki `.webhook.cool`, patikrink adresą ir spausk **Įjungti ir įsiminti**. Kai matai **Adresas įsimintas**, kitą kartą iškart spausk **Pradėti testą**. 0.7.1 ir senesnės versijos adreso nesaugojo. Ryšio su internetu reikia pačiam automobiliui. Įvedus adresą ankstesnis testas automatiškai neišsiunčiamas.
4. Spausk **Pradėti testą**. Sulauk **Baigta 12 / 12** arba klaidos kodo. Skaičius gali palyginti su gamyklinio kelionės kompiuterio rodmenimis. Išėjus iš „Testas“ arba užvėrus langą vykstantis bandymas nutraukiamas.
5. Įjungus siuntimą, po 12 nuskaitymų arba E1–E4 klaidos programa vieną kartą išsiunčia JSON į tavo pasirinktą adresą. Sustabdžius testą ranka ar paslėpus langą iki testo pabaigos, automatiškai nesiunčia. Mygtuku **Siųsti** gali nusiųsti turimus įrašus arba pakartoti nepavykusį siuntimą. **Išjungti** sustabdo automatinį siuntimą ir pašalina išsaugotą adresą. Jei adreso nepavyksta įrašyti, nuskaityti ar pašalinti, ekrane matysi įspėjimą.
6. Norėdamas išsaugoti rezultatą, prieš kartodamas testą prijunk vieną USB atmintuką ir spausk **Žurnalas į USB**. Tinka ir sustabdytas bandymas, jei gautas bent vienas įrašas. Net jei pirmas nuskaitymas nepavyko (E1–E4), gali išsaugoti klaidą. Palauk, kol bus parodytas failo pavadinimas. Jei nepavyko, gali bandyti išsaugoti dar kartą.
7. Atmintuko pagrindiniame kataloge ieškok **XC90-test-1.csv** arba kito ekrane parodyto numerio. Programa naudoja pirmą laisvą numerį nuo 1 iki 99. Esamų failų neperrašo. Jeigu atmintuke paliktas „Homebrew“ diegimo failas, nekartok diegimo.

### Siuntimas ir privatumas

Pirmą kartą siuntimas išjungtas. Pasirinkus **Įjungti ir įsiminti**, programėlės aplanke `data/webhook-v1.txt` saugoma tik adreso pradžia atviru tekstu. Paleidus programėlę vėl, galiojantis įrašas atkuria siuntimo nustatymą. Duomenys nesiunčiami vien dėl paleidimo. Prieš bandymą patikrink gavėją, ypač po ilgos pertraukos. Prieš perduodant automobilį kitam naudotojui spausk **Išjungti**. Įjungus siuntimą, gavėjas yra trečiosios šalies paslauga [webhook.cool](https://webhook.cool/). Naudok tik savo adresą ir neskelbk jo viešai. Paslauga nurodo, kad po 7 dienų neaktyvumo duomenys pašalinami. Gavėjas matys ryšio IP adresą. Ši paslauga tinka trumpam bandymui. Automobilio VIN, GPS koordinačių, telefono ir naudotojo įvestų duomenų į JSON nededame.

JSON yra versija, bibliotekos ir skaitiklių būsenos bei iki 12 įrašų masyvas `samples`. Laukai atitinka CSV reikšmes. Kai nuskaityti nepavyksta, įraše yra tik nuo bandymo pradžios praėjusios milisekundės ir klaidos kodas.

Programa prašo „Sensus“ leidimo prisijungti prie vieno HTTPS adreso. Ji nekeičia ugniasienės taisyklių, tikrina TLS sertifikatą ir neperadresuoja užklausos. „Žurnalas išsiųstas“ reiškia HTTP 2xx atsakymą. Pranešimą pasitikrink telefone. Kol vyksta siuntimas, jo atšaukti negalima. Jei „Sensus“ neleidžia ryšio, išlieka galimybė įrašyti į USB.

### Ką tikrina 0.7.0

Testo viršuje galima perjungti tris vaizdus. Programa visus laukus renka tuo pačiu metu.

- **Kelionė** rodo kuro laukų būsenas, testo greičio vidurkį, maksimalų greitį ir likusį nuotolį. Pirminis kelionės kompiuterio vidurkis svyravo net stovint, todėl jis paliktas tik žurnale kaip `avg_speed_raw`.
- **Signalai** rodo greitį ir kryptį, keturis padangų kodus, du apšvietimo laukus bei [temperatūros ir greičio vienetų ir laikrodžio formato kodus](https://github.com/ionut-raveica/car-test/blob/main/view/live.cpp). Kodas 255 ekrane žymimas brūkšniu ir lieka žurnale. Padangų kodų tvarka ir reikšmės šiame XC90 dar nepatvirtintos. Pagal juos negalima spręsti apie slėgį barais.
- **Salonas** rodo ketverių durų ir bagažinės, keturių langų, stogo, klimato ir oro sistemos kodus. Tiksliai nustatyti jų reikšmes padės palyginimas. Pavyzdžiui, pastatęs automobilį testo viduryje atidaryk ir uždaryk vienas duris.

Jeigu lauko negavome arba jo nepavyko atskirti nuo nepaliestos atminties, ekrane matysi brūkšnį, CSV langelis bus tuščias, o JSON raktas praleistas. Visus laukų pavadinimus rasi [readings.h](src/readings.h).

| Laukas | Kodai |
|---|---|
| `extension_status` | 1 gauti visi 13 salono laukų, 2 gauta dalis, −1 funkcijos nėra, −4 įrašo nėra arba netinka formatas |
| `motion_status` | 1 gautas naujas greičio ir krypties įrašas, 0 naujo įrašo nėra, −1 funkcija neprieinama, −2 nepavyko užsiregistruoti |

### Kaip skaitomi 0.7.0 rodmenys

Greičio ir krypties masteliai parinkti pagal [„Dash“ judėjimo duomenų apdorojimą](https://github.com/Enzo-Amorim/sensus-apps/blob/main/dash/host/glue.c). Kol konkretus automobilis nesukalibruotas, greitis apytikslis. Krypties kodas dalijamas iš dešimties, 360° atitinka 0°. Stovint gali išlikti paskutinė kryptis.

| Papildomi JSON ir CSV laukai | Reikšmė |
|---|---|
| `speed_kmh_est` | Naujas greičio įrašas, jei kodas nuo 0 iki 359. Vienas vienetas laikomas 1 km/h |
| `test_speed_samples`, `test_peak_kmh_est` | Šio bandymo greičio įrašų skaičius ir iki šiol didžiausias greitis |
| `test_avg_kmh_x10_est` | Bent dviejų naujų įrašų aritmetinis vidurkis dešimtosiomis km/h, įskaitant stovėjimą. Praleisti įrašai neįtraukiami |
| `current_fuel_state`, `avg_fuel_state` | 0 reiškia nepatvirtintą nulį, 1 žymi teigiamą neapdorotą kodą, −1 žymi reikšmę už rodymo ribų |

### Ką rodo energijos patikra

Programa vieną kartą patikrina, ar matomas failas `\Windows\NDeviceLib.dll`. Ji jo neįkelia. Failo buvimas nepatvirtina prieigos prie elektros sąnaudų ir rekuperacijos. Jei failo nematyti, jis gali būti kitoje vietoje arba neprieinamas programėlei.

[IHU 3.2 žinučių sąraše](https://github.com/Enzo-Amorim/sensus-apps/blob/main/docs/ihu32-messages.csv#L156-L157) AF85 ir AF86 yra vieno baito skaitikliai. Jų mastelis nepatvirtintas. [Įvykių sąsajos apraše](https://github.com/pengee/sensus-ihu-architecture/blob/HEAD/docs/vehicle-data.md#community-message-table) dar nepatvirtinta, ar įvykių numeriai sutampa su šiais kodais. Ši versija jų neskaito. CSV abiejuose būsenų stulpeliuose visada bus `no_reader`.

### Žurnalas

CSV faile yra versija, eilės numeris, nuo testo pradžios praėjusios milisekundės, nuskaitymo būsena (1 reiškia sėkmę, neigiamas kodas atitinka klaidą), keturi kelionės rodmenys, trys jų vienetų kodai, iki 30 papildomų laukų ir bibliotekos, energijos, salono bei judėjimo duomenų būsenos. Jei nuskaitymas nepavyko, reikšmių ir vienetų laukeliai tušti. Nutraukus testą CSV liks tik atlikti nuskaitymai. VIN ir telefono duomenys nerenkami. Iš judėjimo pranešimo paimami tik greitis ir kryptis. Koordinatės neišsaugomos ir nesiunčiamos. Naujas testas arba proceso uždarymas išvalo ankstesnį rezultatą iš programėlės atminties.

Kai matomas programėlės langas, apžvalga atnaujina likusį nuotolį maždaug kas 5 sekundes. Šis rodmuo automatiškai nesiunčiamas. Diagnostikos testo metu programa maždaug kas sekundę skaito vietinės [„Sensus“ programėlių sąsajos](https://github.com/Enzo-Amorim/sensus-apps/blob/c2caa65fd00b131f2f39a9b35ae6d936d5221409/dash/host/car.c) pateiktą įrašą. Ji nesiunčia užklausų automobilio valdymo blokams, nekeičia automobilio nustatymų ir neįrašo rodmenų į automobilio diską. Fono tarnybos nėra.

Abu kuro laukai gali likti nuliniai net naudojant benziną. Tokiu atveju rodoma „Nepatvirtinta“. Neapdoroti kodai ir vienetai paliekami žurnale. Tikros sąnaudos l/100 km dar nenustatytos. Brūkšnys reiškia, kad rodmens nėra arba jis už numatytų ribų. 12 nuskaitymų dar negarantuoja, kad automobilis pateikė 12 naujų matavimų. Likęs nuotolis yra prognozė. Šis įrašas nepateikia nuvažiuoto atstumo, baterijos įkrovos, galios, kWh ar rekuperacijos.

| Kodas | Ką reiškia |
|---|---|
| E1 / E2 | Nepasiekiama biblioteka arba trūksta funkcijos |
| E3 / E4 | Negautas objektas arba neatpažintas įrašo formatas |
| E5 / E6 | Testas nutrauktas arba nėra ryšio su „Sensus“. Kompiuterio peržiūroje įprasta matyti E6 |

**Skaičiuoklė veikia atskirai.** Kol neįvesta kelionė, sąnaudų vietoje matomi brūkšniai. Mažajame lange rodomas automobilio pateikiamas likęs nuotolis arba tavo įvestos kelionės sąnaudos. Kelionė ir tarifai saugomi tik veikiančios programėlės atmintyje.

## Diegimas

Neoficiali programinė įranga gali sutrikdyti multimedijos veikimą. Bandyk pastatęs automobilį. Palik automatinį paleidimą išjungtą.

1. Internetą turinčioje [„Homebrew“](https://github.com/aaayd/SPAppstore) programoje pasirink **Repositories → Add repository**.
2. Įrašyk `propt8/xc90-dashboard` ir spausk **Add**. Saugykla vieša, tačiau paslėpta „Discover“ sąraše.
3. **Apps** paieškoje įrašyk `XC90`, pasirink **XC90 Dashboard** ir **Install**. Jei praneš apie konfliktą su kitu paketu arba nepalaikomą įrenginį, diegimą atšauk.
4. Atidaryk **XC90 Dashboard → Visas ekranas**. Pašalinti gali per **Homebrew → Installed**.

## Skaičiavimas

Pasirink **Įvesti**. Paliesk lauką, tada skaičius. Įrašyk vienos kelionės atstumą kilometrais, elektros kiekį kWh ir benzino kiekį litrais. Jei vieno energijos šaltinio nenaudojai, įrašyk 0. Spausk **Skaičiuoti**. Savo rezultatą vėl rasi pasirinkęs **Sąnaudos**.

Skiltyje **Kainos** įrašyk naudotų energijos šaltinių tarifus. Neįvedus tarifo kaina nerodoma. Elektros ir benzino kiekiai dauginami iš tarifų, sudedami ir perskaičiuojami 100 kilometrų. Rodomos sumos apvalinamos atskirai. Įkrovimo nuostoliai papildomai neskaičiuojami. Įvedus iš tinklo paimtą energiją jie jau įtraukti.

## Peržiūra kompiuteryje

Įdiegus „PySide6-Essentials“, komanda `python preview.py` atidaro tą pačią QML sąsają kaip automobilio pakete. Bakstelėjimus atstoja pelės paspaudimai.

## Build and tests

Set Version and VersionName in app.conf before packaging. The build regenerates src/version.h and src/qml/Version.js from VersionName. Commit both with the package.

Use Python 3.13 in a virtual environment. For the ARM simulation use Linux with Xvfb, GLFW and Mesa GLES. See .github/workflows/check.yml. The two build dependencies are external checkouts. Window host derived from [sensus-slint](https://github.com/AYastrebov/sensus-slint/tree/stopwatch-0.1.4-beta/apps/stopwatch-tile) with the timer display removed and a manual CSV export instead of automatic USB log copying. See [NOTICE.txt](NOTICE.txt). Packaging uses [SPAppstore 1.6.0](https://github.com/aaayd/SPAppstore/tree/1.6.0).

```sh
git clone --branch 1.6.0 --depth 1 https://github.com/aaayd/SPAppstore.git ../SPAppstore
git clone --branch stopwatch-0.1.4-beta --depth 1 https://github.com/AYastrebov/sensus-slint.git ../sensus-slint
python -m pip install ziglang==0.17.1 pillow PySide6-Essentials unicorn==2.1.4 glfw
python build.py ../SPAppstore ../sensus-slint
xvfb-run -a python test_native.py ../sensus-slint
python test_ui.py
c++ -std=c++17 test_webhook.cpp -o build/webhook-test && build/webhook-test
python ../SPAppstore/tools/repo-tool.py check .
```

The simulator exercises the ARM host with a simulated window manager. sim_trip.py adds the test signal and synthetic car records. It tests success, missing library, short record and hidden view cases. It checks listener cleanup, stale speed suppression, partial and malformed cabin records, manual CSV export, missing or multiple drives, short writes, file collisions and a complete second test. The UI test uses desktop Qt Quick. Neither proves compatibility with the actual vehicle.
