# XC90 Dashboard • T8

## „XC90 CarPlay“ · 1.0.13-xc90.13 · IHU 3.2

**Eksperimentinis HUD bandymas ant priekinio stiklo, tik stovint ir tik su IHU 3.2.** Ši versija išbandyta kompiuteryje. Pasirinkta [bendruomenės sąsaja](https://github.com/elliotnash/sensus-hud-research) gali palikti seną rodyklę arba sutrikdyti prietaisų skydelio darbą. Programėlė pati netikrina pavaros ir ar įjungta gamyklinė navigacija.

**Diegimas.** Automobiliui stovint atverk **Homebrew → Repositories → propt8/xc90-dashboard → main** ir atnaujink sąrašą. Skiltyje **Apps** į paiešką įrašyk **XC90 CarPlay**. Jei įdiegta .7–.12 versija, rinkis **Update**. Pirmą kartą rinkis diegimo rodyklę. Atskiras ID yra `0x000000CA`. „XC90 Dashboard“ lieka atskira programėlė.

Ankstesnė [versija .6](https://github.com/propt8/xc90-dashboard/tree/v1.0.13-xc90.6) turėjo tą patį ID kaip „SensusCarPlay“. Nauja programėlė jos nepakeičia ir neatkuria originalo. Prieš jungdamas telefoną, senoje programėlėje išjunk „Start with the car“ ir sustabdyk seną imtuvą. Vienu metu paleisk tik vieną imtuvą. Nustatymai, įskaitant „Auto HUD“, atskiri.

**Kuro sąnaudos.** Kortelėje „Sąnaudos“ matysi likusį nuotolį, kol automobilis perduos tinkamą APS rodmenį. Tada rodomas apytikslis vidurkis arba, jei jo nėra, paskutinis rodmuo. Bakstelėjus kortelę galima matyti abu. Ženklas **≈** žymi įvertį. Šiam XC90 darome prielaidą, kad vieneto kodas 0 ir reikšmės 1–999 atitinka l/100 km dešimtąsias dalis. Mastelis ir vidurkio laikotarpis nepatvirtinti. Pradžioje gaunami nuliai, todėl tikrų nulinių sąnaudų atskirti negalime.

**Kelionės juostelė** rodo, kiek dar galima nuvažiuoti su likusiais degalais, kiek laiko praėjo nuo „CarPlay“ prisijungimo ir kiek kilometrų apytiksliai nuvažiuota pagal GPS. Tie patys rodmenys yra skiltyje **Kelionė**. Pakeitus ekraną skaičiavimas tęsiasi, prisijungus iš naujo prasideda kita kelionė. Jei GPS duomenų nėra 10 s, atstumo vietoje rodomas brūkšnys. Atkarpa be signalo praleidžiama.

**Prietaisų skydelis.** Programėlė pašalina savo žemėlapį nutrūkus jo ryšiui, 3 s negavusi vaizdo kadrų arba 8 s nepastebėjusi vaizdo pokyčio. Stovint gali dingti ir nejudantis žemėlapis. Vaizdui pasikeitus jis vėl rodomas. Jei telefonas siunčia judantį vaizdą su sena nuoroda arba užstrigo pats ekranas, programėlė to gali neatpažinti. Skydelio žemėlapis veikia atskirai nuo „Auto HUD“.

**Žemėlapis ir orai.** Skydelio žemėlapiui programa prašo 640 × 480 raiškos, kad nereikėtų mažinti kiekvieno kadro. Jei seniausias kadras eilėje laukia bent 150 ms, programa gali peršokti prie naujesnio atraminio kadro. Tai nėra visos delsos riba. Centrinio ekrano raiška lieka tokia pati. Posūkio juostos dydis priklauso ir nuo telefono. Orų skiltyje rodoma artimiausios vietovės LHMT prognozė. Reikia automobilio interneto ir GPS duomenų. Žurnalo siuntimo pertraukose dabar gali būti gaunami orai. Jei nepavyksta, „Orai“ rodo priežastį.

### Automatiniai HUD klaidų pranešimai

Programėlė siunčia HUD klaidas į tą pačią viešą „webhook.cool“ dėžutę atskirais įrašais su žyma `hud_error`. Kiekvieną klaidos kodą registruoja kartą per „CarPlay“ prisijungimą. Pranešime yra versija, klaidos kodas, laikas nuo prisijungimo, „Auto HUD“ pasirinkimas ir du būsenų numeriai. Prie H01 papildomai pateikiamos dvi ryšio būsenos. `iap_stream` 0 reiškia, kad duomenų kanalo sąranka nepriimta arba negauta, 1 – laukiama prisijungimo, 2 – kanalas prijungtas. `iap_reply` 0 reiškia, kad užklausos atsakymo neužfiksuota, 1 – komanda patvirtinta, 2 – gautas kitas atsakymas. Maršrutas, posūkio kryptis, atstumas ir identifikatoriai neįtraukiami. Ryšio klaidos registruojamos ir išjungus „Auto HUD“.

Prie žurnalo matysi atskirą HUD siuntimo būseną. **HUD Išsiųsta** reiškia, kad serveris priėmė klaidos pranešimą. Nepavykus programėlė bando dar kartą po 4, 10 ir 20 sekundžių. Reikia automobilio interneto ryšio. Neišsiųsti pranešimai saugomi tik veikiančios programėlės atmintyje.

### HUD ryšys su telefonu

Jei telefonas vėluoja atsakyti, programėlė pakartoja pradines užklausas iki penkių kartų. Nuo .12 versijos programa priima ir po 12 sekundžių pavėluotą ryšio atsakymą. Jei telefonas tik tada prijungia duomenų kanalą, programa automatiškai pakartoja ryšio užklausas. Jei lieka **H01** (negautas visas pradinis atsakymas) arba **H02** (ryšys nesuderintas), pasirink **Bandyti prisijungti dar kartą**. Mygtukas pakartoja tik ryšio užklausą. Kad atsirastų rodyklė, reikia įjungto „Auto HUD“ arba vienkartinio bandymo ir naujų posūkio duomenų. Užrašas **Laukiama maršruto** reiškia, kad ryšys jau užmegztas.

Kiti pranešimai padeda nustatyti, kur sustojo ryšys. **H03** reiškia, kad baigėsi sąrankos laikas, **H04** žymi netinkamą pranešimą, **H05** – atmestą ryšį, **H06** – siuntimo klaidą, **H07** – nutrūkusį srautą, **H08** – klaidingus posūkio duomenis. Matomas žemėlapis prietaisų skydelyje negarantuoja, kad telefonas perduoda ir HUD reikalingus duomenis.

### Auto HUD

Įjunk vieną kartą per **Settings → General → Auto HUD → Įjungti ir įsiminti**. Jau prisijungus telefonu, tą patį jungiklį rasi bakstelėjęs sąnaudų rodmenis. Pagal nutylėjimą „Auto HUD“ išjungtas. „Start with the car“ valdo pačios programėlės paleidimą atskirai.

Kai „XC90 CarPlay“ matoma ekrane, „Auto HUD“ laukia šviežių posūkio duomenų be 60 s ribos. Baigus maršrutą ar atjungus telefoną, programėlė prašo rodyklę išvalyti. Pasirinkimas išlieka kitam prisijungimui. Jei HUD neatsako arba nepavyksta išvalyti, automatinis režimas išsijungia. Jei ekrane rodoma įrašymo klaida, po perkrovimo patikrink jungiklį.

### Kaip patikrinti HUD

1. Įjunk P, sustabdyk gamyklinės navigacijos maršrutą ir užverk kitus HUD valdančius įrankius. [„Volvo“ HUD nustatymuose](https://www.volvocars.com/uk/support/car/xc90/2020/article/8d5ce21f8c14b3a6c0a8cc7221c68fd0/16c8c292c7e5c384c0a81f6f7f757087/4282b97a8c1668ecc0a8cc7272bf6b3f/7691b52588b0f7f5c0a801510defd3f7/) turi būti įjungta **Show Navigation**.
2. Prijunk „iPhone“ laidu ir „XC90 CarPlay“ skydelyje bakstelėk sąnaudų rodmenis. Kai įjungtas „Auto HUD“, telefone paleisk maršrutą. Vienkartiniam bandymui su išjungtu „Auto HUD“ pasirink **Rodyti ant stiklo → Stoviu · įjungti** ir pradėk maršrutą per 60 s. Jei nėra iAP2 ryšio, išvestis nepasiekiama. Žemėlapis prietaisų skydelyje gali veikti ir be šių duomenų.
3. Gavusi kryptį ir atstumą, programėlė apie 3 s ruošia rodyklę. **Komanda išsiųsta** reiškia, kad automobilio programa gavo komandą. Patikrink vaizdą ant stiklo. Jei per 4 s negaunamas naujas atstumas, programėlė prašo rodyklę pašalinti. Posūkių ir maršruto į žurnalą nesiunčiame.
4. Spausk **Išjungti Auto HUD** arba **Išjungti HUD**, jei reikia – **Kartoti išvalymą**. Prieš važiuodamas patikrink, ar rodyklė dingo ir prietaisų skydelis reaguoja įprastai. Jei liko sena rodyklė arba skydelis užstrigo, nevažiuok, kol jis vėl veiks tinkamai.

Bakstelėjus **Kas groja** telefonui siunčiama užklausa atverti grotuvą. Dešinėje yra atskiras paleidimo ir pauzės mygtukas. Viršutinė rodmenų juostelė grąžina į skydelį. Programėlė tikrinta kompiuteryje, dar neišbandyta automobilyje. Dainos pavadinimo pačioje kortelėje nėra. Kol sąnaudų vienetai nepatvirtinti, rodomas likęs nuvažiuoti atstumas arba brūkšniai.

**Privatumas.** Ši asmeninė versija automatiškai siunčia kelionės bei kuro rodmenis ir HUD klaidas į viešą „webhook.cool“ dėžutę. Jos adresas yra pakete. Kiti gali skaityti ir siųsti įrašus. Orų prognozei į „meteo.lt“ siunčiamas artimiausios vietovės kodas. GPS koordinatės ir nuvažiuotas atstumas apdorojami tik įrenginio atmintyje, kol prijungtas „CarPlay“. Į žurnalą jie nepatenka.

[Veikimas ir bandymai](carplay/source/XC90.md) · [Šios versijos kodas](carplay/source) · [Pradinis projektas](https://github.com/klusekP/SensusCarPlay)

## Atskira „XC90 Dashboard“ programėlė

**0.9.1-beta · asmeninis paketas · IHU 3.2**

**Privatumas.** Šiam automobiliui paruoštas viešas paketas, matomame lange automatiškai siunčiantis duomenis į iš anksto nurodytą viešą „webhook.cool“ dėžutę. Adresą galima perskaityti pakete. Kiti gali matyti ir siųsti pranešimus. Nenaudok šio paketo svetimame automobilyje. Norėdamas naudoti savo adresą arba visai nesiųsti duomenų, susikompiliuok atskirą kopiją.

## Naudojimas

Automobiliui stovint pasirink **Homebrew → Repositories → ↻ → Apps → XC90 Dashboard → Update**. Saugyklos adresas yra `propt8/xc90-dashboard`. Jei „Homebrew“ rodo ankstesnę versiją, palauk, kol atsinaujins „GitHub“ kopija. Viešoji saugykla paslėpta „Discover“ sąraše.

Atidarius plytelę, rodmenys atsinaujina maždaug kas sekundę. Įvesties laukų nėra. Programėlė naudoja viršutinę navigacijos vietą, kurią gali užimti vietoje „Volvo“ žemėlapio. Apatinė vieta lieka „SensusCarPlay“. Programėlė neprašo garso ir neperjungia medijos šaltinio. Nepertraukiamas muzikos veikimas automobilyje dar nepatvirtintas.

## Žurnalas

- Matomame lange siunčiamas pirmas įrašas, po to visas pirmųjų 12 rodmenų rinkinys. Persijungus tarp mažo ir didelio langų rinkimas tęsiamas. Paslėpus programėlę nauji įrašai neberenkami, pradėta siunta gali pasibaigti. Vėl atidarius prasideda naujas rinkimas.
- **Išsiųsta 12/12** rodoma tik gavus HTTP 2xx už visą siuntą. Jei nepavyksta, kol langas matomas, ta pati siunta kartojama po 4, 10 ir 20 sekundžių nuo atitinkamos klaidos. Jei atsakymas pasimetė, gali būti dublikatų. Paslėpus langą laukiantys pakartojimai atšaukiami. Įrašai gali turėti skaitymo klaidų. **Neišsiųsta** reiškia klaidą. Visame ekrane rodomas siuntos dydis ir klaidos paaiškinimas. Reikalingas automobilio internetas.
- Siunčiami santykinis laikas, būsenos, kelionės, greičio, krypties, salono, ratų ir apšvietimo kodai. [Laukų sąrašas](src/readings.h). Koordinačių, VIN ir telefono duomenų žurnale nėra. Paslauga mato ryšio IP adresą. Ankstesnėse versijose įvestas adresas nenaudojamas.

## Rodmenų ribos

Likęs nuotolis yra automobilio prognozė. Greičio mastelis apytikslis, vidurkis ir maksimumas skaičiuojami iš naujų judėjimo įrašų matomame lange. Kuro laukai paimti iš [„Sensus“ sąsajos](https://github.com/Enzo-Amorim/sensus-apps/blob/main/dash/host/car.c). Nuliniai kodai gali reikšti trūkstamus duomenis, todėl rodomas brūkšnys. Teigiami skaičiai rodomi kaip kodai, jų perskaičiavimas į l/100 km nepatvirtintas. Patikimo elektros sąnaudų ir rekuperacijos skaitymo nėra. `af85_status` ir `af86_status` lieka `no_reader`. Programa nesikreipia į automobilio valdymo blokus.

## Build and tests

The default source build is offline for telemetry. Set `XC90_INBOX` to an explicitly authorised webhook.cool subdomain before packaging to enable automatic uploads. The destination becomes readable in the binary. Never use a secret. The packaged personal version is intended only for its owner.

Set Version and VersionName in app.conf before packaging. The build regenerates src/version.h and src/qml/Version.js from VersionName. Commit both with the package.

Use Python 3.13 in a virtual environment. For the ARM simulation use Linux with Xvfb, GLFW and Mesa GLES. See .github/workflows/check.yml. The two build dependencies are external checkouts. Window host derived from [sensus-slint](https://github.com/AYastrebov/sensus-slint/tree/stopwatch-0.1.4-beta/apps/stopwatch-tile) with the timer display replaced by automatic vehicle readings. See [NOTICE.txt](NOTICE.txt). Packaging uses [SPAppstore 1.6.0](https://github.com/aaayd/SPAppstore/tree/1.6.0).

```sh
git clone --branch 1.6.0 --depth 1 https://github.com/aaayd/SPAppstore.git ../SPAppstore
git clone --branch stopwatch-0.1.4-beta --depth 1 https://github.com/AYastrebov/sensus-slint.git ../sensus-slint
python -m pip install ziglang==0.17.1 pillow PySide6-Essentials unicorn==2.1.4 glfw
python build.py ../SPAppstore ../sensus-slint
xvfb-run -a python test_native.py ../sensus-slint
python test_ui.py
c++ -std=c++17 -I../sensus-slint/apps/slint-showcase/host test_sync.cpp -o build/sync-test && build/sync-test
c++ -std=c++17 test_webhook.cpp -o build/webhook-test && build/webhook-test
python ../SPAppstore/tools/repo-tool.py check .
```
