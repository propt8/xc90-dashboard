# XC90 Dashboard • T8

**0.3.0-beta · IHU 3.2** – lietuviška kelionės sąnaudų skaičiuoklė su atskiru kelionės kompiuterio testu. Šios versijos dar nebandėme automobilyje.

## Kaip atnaujinti ir patikrinti

1. Pastatyk automobilį. „Homebrew“ pasirink **Repositories → ↻**, tada **Apps → XC90 Dashboard → Update**. Automatinį paleidimą palik išjungtą.
2. Atidaryk **XC90 Dashboard → Visas ekranas → Testas → Pradėti testą**. Perjungus programėles „SensusCarPlay“ muzika gali nutrūkti.
3. Sulauk **Baigta 12 / 12** arba klaidos kodo. Skaičius gali palyginti su gamyklinio kelionės kompiuterio rodmenimis. Grįžus į kitą skiltį ar užvėrus langą vykstantis bandymas nutraukiamas.

Tik šio testo metu programa maždaug kas sekundę skaito vietinės [„Sensus“ programėlių sąsajos](https://github.com/Enzo-Amorim/sensus-apps/blob/c2caa65fd00b131f2f39a9b35ae6d936d5221409/dash/host/car.c) pateiktą įrašą. Ji nesiunčia užklausų automobilio valdymo blokams, nekeičia automobilio nustatymų ir neišsaugo rodmenų diske. Nėra tinklo užklausų ar fono tarnybos.

Kuro ir greičio reikšmės rodomos tokios, kokios gautos, šalia pateiktas vieneto kodas. Mastelis nepatvirtintas. „0 ?“ gali reikšti nulį arba trūkstamą reikšmę. Brūkšnys reiškia, kad rodmens nėra arba jis už numatytų ribų. 12 nuskaitymų dar negarantuoja, kad automobilis pateikė 12 naujų matavimų. Likęs nuotolis yra prognozė. Šis įrašas nepateikia nuvažiuoto atstumo, baterijos įkrovos, galios, kWh ar rekuperacijos.

| Kodas | Ką reiškia |
|---|---|
| E1 / E2 | Nepasiekiama biblioteka arba trūksta funkcijos |
| E3 / E4 | Negautas objektas arba neatpažintas įrašo formatas |
| E5 / E6 | Testas nutrauktas arba nėra ryšio su „Sensus“. Kompiuterio peržiūroje įprasta matyti E6 |

**Skaičiuoklė veikia atskirai.** „Kelionė“, „7 dienos“ ir „30 dienų“ rodo pavyzdžius, pažymėtus DEMO. Įvesti skaičiai ir tarifai lieka atmintyje tik tol, kol veikia programėlės procesas.

| Sąnaudos | Kainos | Įvestis | Testas |
|---|---|---|---|
| ![Sąnaudos](images/overview.png) | ![Kainos](images/prices.png) | ![Įvestis](images/manual.png) | ![Testas](images/test.png) |

Ekranai užfiksuoti per „Qt“ testą kompiuteryje. ARM paketas vietiniame „Linux“ simuliatoriuje išbandytas su „Cortex-A9“ ir „Cortex-A15“. Diegimo automobilyje šis bandymas nepatvirtina.

## Diegimas

Neoficiali programinė įranga gali sutrikdyti multimedijos veikimą. Bandyk pastatęs automobilį. Palik automatinį paleidimą išjungtą.

1. Internetą turinčioje [„Homebrew“](https://github.com/aaayd/SPAppstore) programoje pasirink **Repositories → Add repository**.
2. Įrašyk `propt8/xc90-dashboard` ir spausk **Add**. Saugykla vieša, tačiau paslėpta „Discover“ sąraše.
3. **Apps** paieškoje įrašyk `XC90`, pasirink **XC90 Dashboard** ir **Install**. Jei praneš apie konfliktą su kitu paketu arba nepalaikomą įrenginį, diegimą atšauk.
4. Atidaryk **XC90 Dashboard → Visas ekranas**. Pašalinti gali per **Homebrew → Installed**.

## Skaičiavimas

Pasirink **Įvesti**. Paliesk lauką, tada skaičius. Įrašyk vienos kelionės atstumą kilometrais, elektros kiekį kWh ir benzino kiekį litrais. Jei vieno energijos šaltinio nenaudojai, įrašyk 0. Spausk **Skaičiuoti**. Savo rezultatą vėl rasi pasirinkęs **Mano**.

Skiltyje **Kainos** pliusas ir minusas keičia tarifą vienu centu. Pradinės kainos yra pavyzdinės. Elektros ir benzino kiekiai dauginami iš tarifų, sudedami ir perskaičiuojami 100 kilometrų. Rodomos sumos apvalinamos atskirai. Įkrovimo nuostoliai papildomai neskaičiuojami. Įvedus iš tinklo paimtą energiją jie jau įtraukti.

## Peržiūra kompiuteryje

Įdiegus „PySide6-Essentials“, komanda `python preview.py` atidaro tą pačią QML sąsają kaip automobilio pakete. Bakstelėjimus atstoja pelės paspaudimai.

## Build and tests

Use Python 3.13 in a virtual environment. For the ARM simulation use Linux with Xvfb, GLFW and Mesa GLES. See .github/workflows/check.yml. The two build dependencies are external checkouts. Window host derived from [sensus-slint](https://github.com/AYastrebov/sensus-slint/tree/stopwatch-0.1.4-beta/apps/stopwatch-tile) with the timer display and USB log export removed. See [NOTICE.txt](NOTICE.txt). Packaging uses [SPAppstore 1.6.0](https://github.com/aaayd/SPAppstore/tree/1.6.0).

```sh
git clone --branch 1.6.0 --depth 1 https://github.com/aaayd/SPAppstore.git ../SPAppstore
git clone --branch stopwatch-0.1.4-beta --depth 1 https://github.com/AYastrebov/sensus-slint.git ../sensus-slint
python -m pip install ziglang==0.17.1 pillow PySide6-Essentials unicorn==2.1.4 glfw
python build.py ../SPAppstore ../sensus-slint
xvfb-run -a python test_native.py ../sensus-slint
python test_ui.py
python ../SPAppstore/tools/repo-tool.py check .
```

The simulator exercises the ARM host with a simulated window manager. sim_trip.py adds the test signal and synthetic car records. It tests success, missing library, short record and hidden view cases. The UI test uses desktop Qt Quick. Neither proves compatibility with the actual vehicle.
