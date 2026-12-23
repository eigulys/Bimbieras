# Bimbieras

Native FL Studio **internal controller** įskiepis (tylus generatorius): Macro rankenėlės → priskyrimai (laužtinė perdavimo kreivė) → 60 assignment point išėjimų (**A1–A60**, nuoseklus aktyvavimas) → FL pusės link'ai į bet kuriuos VST/native pluginų parametrus. Snapshotai (25, laisvas X/Y arba 5×5 matrica) + A/B scenos, natų triggeris su velocity→morph, morph paviršius, kreivių redaktorius. Lango dydis keičiamas **proporcingai** (vienodas scale); RMB kontekstinis meniu parametrams. Standby ~0% CPU.

- Projekto aplankas: „Žirnis“; DLL: `Bimbieras_x64.dll`; diegimo aplankas: `Bimbieras`.
- Licencija: **GPL v3** (JUCE naudojama GPLv3 opcija).
- **Šaltinis GitHub'e: <https://github.com/eigulys/Bimbieras>** (`origin`, šaka `main`). Darbo sesijos pabaigoje pakeitimai commit'inami ir push'inami į `origin/main` kartu su `HANDOFF.md` atnaujinimu — tvarka `HANDOFF.md` „Sesijos pabaiga“.
- Sprendimų istorija: `GRILLING.md`; architektūra: `ARCHITECTURE.md`; SDK faktai: `SDK-RESEARCH.md`, `SDK-RESEARCH-GENERATOR.md`.

## Reikalavimai

- Windows 10/11 x64, **Visual Studio 2022** (MSVC v143, „Desktop development with C++“), Windows SDK.
- CMake ≥ 3.22, Git (JUCE 7.0.12 parsiunčiama per FetchContent; arba `-DJUCE_LOCAL_PATH=<kelias į JUCE>`).
- FL Studio 2026 (testuota su šia versija; native DLL kelią įrodo ModulatorX).
- **Tik Release build** — FL nekrauna Debug DLL (MSVC Debug CRT).

## Build

Šioje mašinoje toolset'ai yra `C:\Users\eigulys\Documents\AlchemyBridge\tools\` (MSVC, CMake 4.4.5, **oficialus Ninja 1.13.2** `tools\ninja-official\v1.13.2\`, ne w64devkit portas):

```bat
build.bat
```

`build.bat` = vcvars64 + `chcp 65001` + `cmake --build build`. **UTF-8 kodų puslapis (`chcp 65001`) būtinas**: projekto kelyje yra ne ASCII raidžių (`Žirnis`), o CMake `build.ninja` rašo konsolės koduote. Su cp1257 ninja antraščių deps'ų sekimas sulūžta ir kiekvienas build'as tampa pilnu rebuild. Perkonfigūracijai irgi paleisk su `chcp 65001`:

```bat
call "C:\Users\eigulys\Documents\AlchemyBridge\tools\MSVC\VC\Auxiliary\Build\vcvars64.bat"
chcp 65001
"C:\Users\eigulys\Documents\AlchemyBridge\tools\cmake-4.4.5-windows-x86_64\bin\cmake.exe" -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_MAKE_PROGRAM=C:\Users\eigulys\Documents\AlchemyBridge\tools\ninja-official\v1.13.2\ninja.exe"
```

Standartinėje aplinkoje (VS2022 + CMake PATH'e):

```bat
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Rezultatas: `build/dist/Bimbieras_x64.dll` (Ninja) arba `build/Release/Bimbieras_x64.dll` (VS).

## Unit testai

```bat
build\BimbierasTests.exe
```

(variklis: mapping suma/clamp, **freeze semantika** (D3), **emisijos sutartis** (#8: įjungimas/`.flp` load nesiunčia, siunčiamas tik realus outo pokytis), kreivės + laužtinė su laisvais galiniais taškais (D7), **kreivės galų suvirinimas** (#5: galinių X bit-tiksliai 0/1, vidiniai taškai laikomi `kCurveBoundaryGap` nuo krašto — komandoje, `.flp` įkėlyje ir presetų banke), snapshotai + sklandus/instant recall (D5), scenos + armed Load A/B, **note stack** (D4), morph paviršius + matricos režimas, **autonominis X/Y kamuoliukas** (D9/#4: ištisinis Spin kreivumas, Inertia greičio swing'as po atsimušimo, jokio lipimo prie sienos), nuoseklus point skaičius, LED aktyvatoriai (D2), smoothing 0–3000 ms X/Y morph + režimų perjungimų glide'as (#7), macro/fader real-time, talpos 10/12/25/60, serializacija **v5** + legacy (v1–v4) atmetimas → default; be FL Studio ir GUI). **1999 patikros.**

UI peržiūra **be FL Studio** (dev-only įrankis, `Tests/UiPreview.cpp`):

```bat
build\BimbierasPreview.exe
```

Nupiešia editorių offscreen į `User/ui-check-r9-final-760.png`, `-final-1140.png`, `-e5-snap-900x500.png` (900×500 užklausa → **700×700** aspect-snap) ir panelių/kreivės shot'us (stub `TFruityPlugHost`; `NewTick` varomas rankiniu būdu). Naudinga layout/temos pataisymams tikrinti be FL instancijos. **#5:** `User/ui-check-r13-5-boundary-760.png` — į variklį įsiunčiami krašto taškai (0 / 0.9995 / 1); kadre matyti, kad galai suvirinti tiksliai į kampus, o vidinis taško segmentas liko matomas (jokio „pseudo-galo").

**Pelės gestų patikra (R13):** tas pats run'as paleidžia `CurveEditor` realiems `mouseDown/mouseDrag/mouseUp/mouseDoubleClick` įvykiams (7 gestai: galų sugriebimas ant pat plotės, `1/32` juostos grip'as, įterpimas, prišliejimas prie sienos, double-click trynimas) ir išveda `ok` / `FAIL` eilutes; **grąžina nefailų skaičių exit code'u**, todėl klaida pastebima ir CI stiliaus run'e. `BimbierasTests` to daryti negali — jis susieja tik `juce_data_structures`, be `juce_gui_basics`. **#4:** papildomi 4 auto juostos patikrinimai (`User/ui-check-r14-4-auto-760.png` — Speed/Inertia/Spin rodo **0–100** skalę; ValueBox drag'ai rašo į variklį **fizikinius** vienetus: u/s, −1…1, °/s).

## Diegimas į FL Studio

```bat
cmake --build build --target install-fl
```

Nukopijuoja DLL + `Plugin.nfo` į `C:\Program Files\Image-Line\FL Studio 2026\Plugins\Fruity\Generators\Bimbieras\` (reikia administratoriaus teisių, nes `Program Files`). Kelias keičiamas: `-DFL_PLUGIN_DIR=...`.

Arba rankiniu būdu: nukopijuok `Bimbieras_x64.dll` **ir `Plugin.nfo`** į `...\Plugins\Fruity\Generators\Bimbieras\` (be `Plugin.nfo` FL neatpažįsta native įskiepio).

Šioje mašinoje patogiau: `install-admin.bat` (projekto šaknyje) — paleidžia `install-fl` su UAC elevaciją (patvirtini UAC langą). Iš PowerShell: `Start-Process .\install-admin.bat -Verb RunAs`.

Tada FL Studio: **Options → Manage plugins → Find plugins** (su „Verify plugins“) → Bimbieras atsiranda „More plugins / Select plugin“ sąraše kaip **instrumentas**.

## Naudojimas

1. Užkrauk **Bimbieras** į Channel Rack kaip instrumentą (arba į Patcher).
2. Dešinys klavišas ant bet kurio taikinio parametro (VST ar native) → **Link to controller → Internal controller → Bimbieras → A1…A60**. Prijungimas **nejuda** taikinio — įskiepis siunčia `OnControllerChanged` tik tada, kai outo reikšmė pasikeitė nuo paskiausios išsiųstos (žr. „Emisijos taisyklė (#8)“).
3. Bimbieras UI (viršutinė juosta + **Macro**, **Assignments**, **Morph** sekcijos):
   - **Macro rankenėlės** — **visi 10 langelių visada matomi**; kiekvieno langelio kampinis **LED įjungia/išjungia macro** (starte aktyvūs M1 ir M2). Išjungtas macro **išlaiko priskyrimus ir FL link'us** ir lieka judinamas (reikšmė saugoma), signalo tiesiog nesiunčia. Numatytasis priskyrimas: **eilutė k → A(k+1)** (A1…A12). Rankenėlė = metalinis knob su tick'ais, orange lankas + rodyklė (FL stiliaus tema), pavadinimas po ja. **RMB ant rankenėlės** → standartinis FL meniu (Link to controller / Create automation clip / Edit events) — taip parametrai automatizuojami tiesiogiai iš channel rack.
   - **Assignment points** (viršutinė juosta) — skaičiaus langelis su up/down rodyklėmis ir rankiniu įvedimu: nustato aktyvių point'ų kiekį N (A1..N, nuosekliai; **pradžioje 12**). Sumažinus kiekį, nutraukiami FL link'ai į pašalintus point'us, o į juos taikiusios eilutės išsijungia (kreivė lieka).
   - **Assignments** — pasirinktam macro: **12 fiksuotų eilučių visada** (jokių „+"/„x"): point selector (**A#**), **kreivės miniatiūra** ir **LED**, kuris įjungia/išjungia eilutę. Išjungus **vienintelę** aktyvią eilutę, taškas **nenukrenta į 0 — lieka ties paskutine reikšme** (freeze); įjungus atgal skaičiuojama reikšmė **pritaikoma tyliai** — FL taikinys nešoka, kol neįvyksta tikras pokytis (#8). Min/Max sliderių nebėra — visą diapazoną (įskaitant invertavimą) formuoja pati kreivė. **Miniatiūros click** atidaro kreivių redaktorių per visą langą (atskiro „...“ mygtuko nebėra): lūžio taškai (iki 16), click = pridėti, drag = judinti, double-click = trinti; **Grid** toggle + dalijimų skaičius (numatytasis 12, abi ašys). **Kreivės formos presetų dropdown eilutėje nebėra** — viena laisvai redaguojama kreivė, kurios **galiniai taškai (kvadratėliai) tempiami tik vertikaliai**: pakėlus kairįjį arba nuleidus dešinįjį gaunamas invertuotas diapazonas be jokių papildomų mygtukų. **#5 (2026-12-23):** galo X visada lygus **tiksliai** 0 / 1 (ir po grid snap'o), todėl spragtelėjimas ant pat plotės krašto sugriebia kvadratėlį, o ne prilipdo „pseudo-galą"; vidiniai taškai sustabdomi `1/32` (smulkiausio grid žingsnio) atstumu nuo krašto, kad kreivė netektų rezidualaus segmento range gale. **R13 (2026-12-23):** ta `1/32` juosta nebėra negyva — klikas joje sugriebia artimiausio krašto **galinį tašką** ir tempia jo Y, todėl inversija/diapazonas pasiekiami spustelėjus bet kur ant vertikalios sienos, nereikia taikyti į 6 px kvadratėlį.
   - **Kreivių presetai** (redaktoriaus apačioje, antra eilutė) — **globalus bankas**: ComboBox „Presets“ + **Save** / **Apply** / **Del**. „Save“ toje pačioje eilutėje parodo **vardymo lauką** (Enter arba „Save“ įrašo, Esc / „Cancel“ atšaukia); tas pats vardas **perrašomas**, „Del“ trunka iškart. Presetai **bendri visiems macro'ams, eilutėms ir projektams** — saugomi `%APPDATA%\Bimbieras\curve_presets.bin` (ne `.flp` viduje), **iki 99**; bandant išsaugoti 100-ąjį nauju vardu pasirodo pranešimas ir bankas nepakinta. Kopijavimas į kitą macro = atidaryk to macro kreivę (miniatiūros click) ir paspausk **Apply**.
   - **Snapshots / Morph** (pradžioje 4, „+“ iki **25**) — du vaizdavimo režimai: **Free** (laisvai tempomi node'ai 2D lauke) arba **Matrix** (fiksuota 5×5 gardelė, S1 viršuje kairėje … S25 apačioje dešinėje). Abu režimai naudoja tą patį X/Y morph; **Free→Matrix perjungimas macro padėčių nekeičia**, o **Matrix→Free (#7) macro sklandžiai perglidinami į Free paviršiaus reikšmę ties žymekliu** per Smoothing laiką (be šuolio; su Smoothing 0 — instant). Tempk **žymeklį** (crosshair), kad interpoliuotum macro (Delaunay); **Matrix režime žymeklis paslėptas** — langelio click tik renka snapshotą. **Paspaudimas ant snapshot** = pasirinkti + morph į jį: **Free** režime sklandus (per MorphTime), **Matrix** režime — **instant**. **„+“** = naujas snapshot iš esamų macro; **„Save to...“** = įrašyti esamas padėtis į pasirinktą snapshotą; **„Update“** = perrašyti pasirinktą; **Delete** = trinti.
   - **Morph A - B (scenos)** — **„Load A“ / „Load B“** mygtukai: paspausk (armed), tada paspausk snapshotą morph lauke arba pagrok natą — snapshotas įkraunamas į tą sceną, mygtukas pats deaktyvuojasi. Antras paspaudimas = atšaukti. Faderis interpoliuoja A↔B. Octatrack taisyklė: krovimas į **neaktyvią** sceną (faderio svoris 0) tik paruošia; į **aktyvią** — instant šuolis. RMB ant Load A/B → automatizacija.
   - **Auto (autonominis X/Y kamuoliukas, #4)** — Morph panelės apačioje **„Auto“ LED** + **Speed / Inertia / Spin** laukai **0–100 skalėje** (Inertia/Spin ženkliniai −100…+100; variklis laiko fizikinius vienetus, UI tik map'ina). Įjungus, morph žymeklis juda savaime ir atšoka nuo [0,1] sienų: **Speed** 0–100 (eksponentinis mapping'as į 0.05–2.0 lauko/s, default 0.25 ≈ 44) — skrydžio greitis; **Spin** −100…+100 (default 0) — **ištisinis** trajektorijos lenkimas (°/s, eksponentinis mapping'as iki ±360): teigiamas lenkia kairėn, neigiamas dešinėn, kreivė matoma ir **tarp** atsimušimų, 0 = tiesi trajektorija; **Inertia** −100…+100 (default 0.5 ≈ 50) — **greičio swing'as po kiekvieno atsimušimo**: teigiamas po smūgio palaipsniui **sulėtėja** ir vėl įsibėgėja iki bazinio greičio, neigiamas — **pagreitėja** ir nusistovi; prie sienos **nelimpa** net prie maksimumo (swing'as ribotas 0.2–1.8× bazinio greičio, atsimušimas kietas). Veikia ir **uždarius editorių**; **Matrix** režime juda tik žymeklis (macro nemorphina); rankinis žymeklio drag perpozicionuoja kamuoliuką. OFF = standby ~0% CPU.
   - **Note trigger** — nata `Base` → snapshot S1, `Base+1` → S2 ir t.t. (tik savo kanalo notos: piano roll / live keyboard). **Natų stekas**: aktyvių natų seka laikoma steko tvarka — naujausia nata valdo morphą, **papusčius naujausią natą grįžtama prie naujausios likusios natos su jos own morph laiku**, o užvėrus paskutinę natą pozicija **lieka** (nekrenta). **Velocity→time**: ON = žemas velocity → ilgesnis morph (Min…Max ms), OFF = fiksuotas Time. „Last:“ rodo paskutinę gautą natą + velocity (patikrinti C5=MIDI60). Jei armed Load A/B — nata įkrauna sceną, ne morph. Notos Patcher'yje: „From FL Studio“ **Events** jungtis į Bimbieras. **Time/Min/Max — drag/type laukai** (`ValueBox`, taip pat Speed/Inertia/Spin): tempk aukštyn/žemyn (1 ms/px, **Shift ×0.1** smulkiam žingsniui), **double-click** → rašyk skaičių (Enter/focus-loss patvirtina, Esc atšaukia).
   - **Smoothing (ms)** — glodinamas **X/Y morph žymeklis** ir **režimų/drive perjungimai (#7)**, 0 = instant, **max 3000 ms**. Macro reikšmės perglidinamos nuo esamų į naujo šaltinio taikinį (smoothstep) šiais perėjimais: **Matrix→Free** vaizdo keitimas, **Auto įjungimas** Free režime, ir **A/B ↔ Free/Matrix** drive takeover (faderio/scenos rašymas po paviršiaus drive'o arba žymeklio/Auto judesys po A/B). Vykstant glide'ui šaltinis **vejasi** judantį taikinį (faderį/žymeklį), o nusistovėjus valdymas vėl **real-time**; Auto kamuoliukas skrenda iškart (be pauzės, glide'ą vejasi). **Macro rankenėlės visada instant** ir nutraukia glide'ą; natų morph'as/recall perima nuo esamų reikšmių be šuolio.
   - **Lango dydis** — bazė **760×760** (min 700×700, max 2000×2000), keičiamas **proporcingai**: visas UI scale'inamas vienodai (tempk kraštą arba kampinį gripperį apačioje dešinėje). Kitokio kraštinių santykio FL langas **snap'inamas** prie kvadrato (laikomas aukštis, plotis perskaičiuojamas; pvz. 900×500 → 700×700) — **tuščių zonų/paraščių nebėra**, vaizdas neištempiamas.
4. Keli macro gali maitinti tą patį point'ą — indėliai **sumuojami** ir apribojami [0, 1].
5. Automatizuojami parametrai (15): Macro 1..10, Morph X, Morph Y, AB Fader, Scene A Load, Scene B Load. RMB ant atitinkamų valdiklių → FL meniu (Morph X/Y — per RMB ant morph paviršiaus).

## Žinoma FL riba: channel rack „Link to controller" override

FL 2026 **channel rack**'e, kai po „Link to controller" į Bimbieras point'ą (A1…A60) **rankiai pajudini patį taikinio knob'ą**, taikinys nustoja sekti macro: link'as meniu vis dar rodomas, bet nieko nebeveikia, kol link'as neatnaujintas (*Assignment to controller* → „Apply") arba projektas neužkrautas. Tai FL globalaus link manageriaus „manual override" būsena — **ne įskiepio klaida**:

- Tas pats builds **Patcher'yje** veikia normaliai (po rankinio tweak'io target vėl sujudą kitu macro judesiu).
- Diagnostika (E1) patvirtino, kad įskiepis siunčia `OnControllerChanged` toliau, ir net periodinis persiuntimas kas 250 ms channel rack'e nepadeda (tas eksperimentinis `BIMBIERAS_REASSERT` kodas **ištrintas 2026-12-23** vykdant #8 — bandymo kartoti nebereikia); SDK neturi API link'ui perarmuoti.

**Workaround:** laikyk taikinius **Patcher'yje**, kur valdai parametrus knob'ais, arba channel rack'e nepajudink pririštų knob'ų rankiai (koreguok per Bimbieras macro / kreivės galinius taškus); jei jau pajudinai — atidaryk link'ą ir paspausk „Apply."

## Emisijos taisyklė (#8): priskyrimas nejuda taikinio

**Bimbieras siunčia `OnControllerChanged` tik tada, kai outo išskaičiuota reikšmė skiriasi nuo paskiausios išsiųstos.** Vartotojui matoma išvada: kol macro / žymeklis / nata **nejuda**, įskiepis FL nieko nebesiunčia — todėl eilutės ar macro įjungimas, out'ų aktyvavimas, priskyrimo keitimas, `.flp` įkėlimas ar editoriaus atidarymas **savaime nejuda** pririeto parametro.

Kaip: `Source/Engine/Engine.cpp::recompute()` — out'as, neturintis emisijos baseline'o (`kOutNoBaseline`, `Source/Engine/Capacity.h`), pirmą reikšmę **perima tyliai**. Baseline'as atstatomas `init()`, `.flp` įkėlimo metu, out'ui tapus neaktyviam ir jam praradus maitinimą (freeze).

Kas **vis tiek siunčiama** (sąmoninga — outo reikšmė iš tiesų pasikeitė):
- antras šaltinis (eilutė / macro) į out'ą, kuris **jau turi** baseline'ą: A1 maitina M1, įjungi M2 eilutę į tą patį A1 → suma pasikeičia → taikinys sujudą;
- kreivės keitimas (galinių/vidinių taškų drag, preseto taikymas) ant aktyvaus out'o;
- macro rankenėlės, A/B faderio, X/Y žymeklio, Auto kamuoliuko ir natų judesys — realiu laiku.

**Ko tai neišsprendžia (SDK riba).** Issue #8 prašė „priskyrimas turi veikti kaip poslinkis nuo esamos parametro reikšmės". FL SDK **neturi būdo sužinoti taikinio parametro reikšmės** (jokio target query API; vienintelė išeitis — `OnControllerChanged` su absoliučia 0…2³⁰ reikšme), todėl tikras offset plugino pusėje neįgyvendinamas: **pirmas judesys po prijungimo atneša absoliučią reikšmę**. Artimiausia priemonė — kreivės forma (galiniai taškai susiaurina/išplečia outo eigą) ir FL link'o diapazono nustatymai. Iš to išplaukiančią variklio ↔ FL reikšmių divergenciją iki pirmo judesio laikome priimta sutarties dalimi; antras žinomas FL šuolis gali kilti pačioje FL „Link to controller” dialoge, jei FL pritaiko savo cache'intą controller reikšmę (pluginas to neveikia — žr. „Žinoma FL riba“ skyrius).

## Žinoma FL riba: lango resize (priimta 2026-12-23, #9 uždarytas)

Lango dydis keičiamas **kampiniu drag'u** (apačioje dešinėje) — jis išlaiko kvadratinį aspect'ą ir veikia sklandžiai. Žinomi trūkumai, **priimti kaip yra** (naudojimui netrugdo, tik atrodo neišbaigtai; jei reiks — grįšim ateityje):

- **FL rėmelio krašto drag'as neveikia** — paspaudus kraštą sužybsi žydra linija, bet nei tempti, nei mažinti neleidžia. Resize'ui naudok **kampą**.
- **Host auto aspect-snap išjungtas** (R12-Q4 host-edge-snap atsisakyta): bet koks `FHD_EditorResized` pranešimas apie snap'ą verčia FL iš naujo pritaikyti/suvaržyti savo rėmelį → langas ratchet'ina iki min ir blokuoja krašto didinimą (FL 2026 patvirtinta 2026-12-23). Todėl host dydžiai **fit-scale'inami** tolygiai, o kvadratas išlaikomas tik kampu (constrainer) ir offscreen preview.
- **Minor vizualinis glitch:** kartais turinys laikinai „atsikabina" nuo rėmelio ir atsiranda pilkos tuščios zonos; **susitvarko** kampiniu drag'u sustūmus atgal ir vėl ištempus.

## Checklist (empiriniai testai FL Studio 2026)

Pagrindinės funkcijos vartotojo **patvirtintos veikiančiomis** (2026-12-08, 8 ratas). E1 link eksperimentai **uždaryti 2026-12-15** (žr. „Žinoma FL riba“ — kartoti nereikia). **E6 (9 ratas) checklist** — 8 punktai užfiksuoti kaip patikrinti 2026-12-23 (rev 2). **Po #4 (2026-12-23) DLL FL'e dar nešviežias:** prieš FL patikrą paleisk `install-admin.bat` (UAC) ir perkrauk instanciją / restartuok FL:

- [ ] **Tema/logo (E5)**: metaliniai knob'ai su tick'ais + orange lankas/rodyklė, LED lemputės su glow, SVG logo viršutinėje juostoje — atitinka mockup'ą (`User/Naujas GUI ir jopataisymai.png`); pasirinkto macro celės orange highlight.
- [ ] **Resize/aspect-snap (E5)**: tempimas abiem kryptim — **jokių tuščių zonų**, vaizdas neiškraipytas; ar FL priima mūsų `setSize` + `FHD_EditorResized` (kraštas/gripperis); ar `FPD_WindowMinMax` 700–2000 kvadratas gerbiamas; off-aspect dydis snap'inasi (laikomas aukštis, pvz. 900×500 → 700×700).
- [ ] **LED + freeze (E2) + emisija (#8)**: starte aktyvūs M1/M2, visos eilutės neaktyvios; deaktyvavus vienintelę eilutę/macro target **nejuda** (freeze, nenukrenta į 0); **įjungus atgal target'as taip pat nešoka** — jis pajuda tik pajudinus macro/žymeklį/natą (antras šaltinis į jau aktyvų out'ą sujuda iškart — tai priimta). Deaktyvuotas macro lieka drag'inamas, priskyrimai ir link'ai lieka. **FL patikros eilės:** (1) taikinys Volume = 100 %, M1 = 30 %, įjunk eilutę į A1 → Volume **lieka 100 %**; (2) pajudink M1 → Volume šoka į macro eigą (absoliuti kontrolė); (3) freeze → re-enable → nejuda, kol nejudintas macro; (4) įjunk antrą macro į tą patį A1 → sujuda iškart.
- [x] **Note stack (E2)** — **PATVIRTINTA FL 2026 (užfiksuota 2026-12-23)**: ilga nata + trumpa greita nata → greitas šuolis; trumpajai pasibaigus — grįžtama į ilgosios snapshotą jos laiku; užvėrus paskutinę natą pozicija lieka; velocity→time ON/OFF.
- [x] **Matrix (E2/E4)** — **PATVIRTINTA FL 2026 (užfiksuota 2026-12-23)**: langelio click = instant recall; Free→Matrix→Free macro pozicija nekinta; žymeklio Matrix'e nėra.
- [x] **Kreivė + presetai (E3) + galų tikslumas (#5)** — **PATVIRTINTA FL 2026 2026-12-23, issue #5 uždarytas** (`5645390` + `2f2aa11`): galinių taškų Y drag → invertavimas be šuolių; **abu galai sugriebiami ir tempiami ir tada, kai pelė stovi ant pat plotės krašto (dešinis/apatinis)**; po drag'o ir po Grid snap'o galo X sutampa su kampu tiksliai (jokio matomo tarpo tarp kvadratėlio ir sienos); **R13: klikas vertikalioje krašto juostoje (0..1/32) sugriebia artimiausią galą ir tempia jo Y — juosta nebėra negyva**; vidinis tašką tempiant prie krašto jis sustoja ~1/32 atstumu ir nebeužlieja galo; miniatiūra sutampa su editoriumi (miniatiūros click atidaro); Save su inline vardo lauku (Enter/„Save“, Esc/„Cancel“), Apply į kitą macro, to paties vardo perrašymas, „Del“ be patvirtinimo, 99 cap pranešimas; bankas išlieka po FL restarto ir kitame `.flp`; vardo laukas/pranešimai neužslenka po FL langu (z-order).
- [x] **Kamuoliukas (E2/E4 + #4)** — **PATVIRTINTA FL 2026 2026-12-23, issue #4 uždarytas** (`cb43503`): Auto ON juda **lenkta trajektorija** (Spin ≠ 0 lenkia ir tarp atsimušimų, ± kryptis); atšokimai kieti; **Inertia +** po atsimušimo palaipsniui sulėtėja ir vėl įsibėgėja, **Inertia −** pagreitėja; prie sienos **nelimpa** net prie ±100; Speed/Inertia/Spin laukai rodo **0–100** (−100…+100); uždarius editorių juda toliau; CPU task manager ~minimal; OFF standby ~0%.
- [x] **ValueBox (E4)** — **PATVIRTINTA FL 2026 (užfiksuota 2026-12-23)**: Time/Min/Max ir Speed/Inertia/Spin drag jautrumas + double-click įvedimas FL'e; reikšmės atsinaujina iš engine mirror (neperrašomos tempo metu). (#4 pakeitė auto laukų skalę į 0–100 — drag/type mechanizmas tas pats.)
- [x] **.flp v5 (#4)** — **PATVIRTINTA FL 2026 2026-12-23**: save/reload išsaugo LED/aktyvumą/auto nustatymus (fizikiniai vienetai); senas (v1–v4) .flp → default būsena be crash (D6, migracijų nėra).
- [x] **Repaint kaina (E5)** — **PATVIRTINTA FL 2026 (užfiksuota 2026-12-23)**: ValueBox/LED gradientai nebrangūs FL repaint'e (nėra lag'o tempiant).
- [x] **RMB meniu** — **PATVIRTINTA FL 2026 (užfiksuota 2026-12-23)**: ant macro/fader/Load A/B channel rack instancijai (Link/Automate/Edit events); Morph X/Y per paviršiaus RMB.
- [x] **A1–A60** — **PATVIRTINTA FL 2026 (užfiksuota 2026-12-23)**: nuoseklus aktyvavimas per „Assignment points“ spinbox; *Link to controller* sąraše vardai **A1…A60** (esami „Out N“ link'ai nutrūksta — perkurti).
- [ ] **Smoothing + režimų/drive perjungimai (#7)**: lėtas žymeklio glide'as; **Matrix→Free, Auto ON ir A/B ↔ Free/Matrix takeover macro perglidinami per Smoothing laiką be šuolio** (su 500–3000 ms), Free→Matrix laiko esamas reikšmes; faderis perėmimo metu vejasi taikinį, po to instant; **macro rankenėlės visada instant** ir nutraukia glide'ą.
- [x] **Load A/B armed** — **PATVIRTINTA FL 2026 (užfiksuota 2026-12-23)**: snapshot paspaudimas arba nata įkrauna sceną; mygtukas deaktyvuojasi; Load A/B sulygiuoti su faderio kraštais.
- [x] **Mojibake** pašalintas (ASCII + `/utf-8`); HiDPI; notų mapping „Last:“; Patcher Events; standby ~0% CPU — **PATVIRTINTA FL 2026 (užfiksuota 2026-12-23)**.

## Roadmap

2a–2d + UX pataisymai **įgyvendinti** (2026-12-08/09): A/B scenos, natų triggeris + velocity morph, morph paviršius (Free/Matrix), kreivių redaktorius + grid, RMB meniu, proporcingas lango dydis, Assignment points spinbox, Load A/B armed, smoothing tik X/Y morph, švarus knob/assignment layout. Liko: empiriniai FL testai (aukščiau), slide notes bonus testas (R5-Q3).

**9 ratas (2026-12-14/22, `PLAN.md` E0–E6):** E0 baseline, E1 link diagnostika (išvada — FL channel rack riba, žr. „Žinoma FL riba"), **E2** — engine semantika + serializacija v4 (LED aktyvatoriai, freeze, natų stekas, Matrix instant recall, laisvi kreivės galiniai taškai, autonominis X/Y kamuoliukas variklyje) + Macro/Assignment panelių perėjimas prie fiksuotų eilučių su LED, **E3** — kreivės redaktoriaus galinių taškų Y drag + **globalus kreivių presetų bankas** (`%APPDATA%\Bimbieras\curve_presets.bin`, ≤99, Save/Apply/Del), **E4** — `ValueBox` (drag/type Time/Min/Max ir Speed/Inertia/Spin), `LedButton` lemputės, auto cursor juosta MorphPanel, Matrix click = instant recall + paslėptas žymeklis, note trigger perkeltas žemiau Assignments, **E5** — **FL stiliaus tema** (metaliniai knob'ai su tick'ais, orange akcentas `#f58223`, LED su švytėjimu), **įdėtas SVG logo** viršutinėje juostoje, **760×760** bazė ir **aspect-snap resize** (tuščios zonos vietoj letterbox'o panaikintos). **E6 (2026-12-22):** build/testai/preview patikrinti, deploy patvirtintas šviežias (DLL FL'e == HEAD build), naudojimo dokumentai atnaujinti; **laukia vartotojo FL 2026 checklist rezultatų** (aukščiau).

## Atribucijos

- FL SDK headeriai: [Barsay/FL-Studio-SDK-CMake-Template](https://github.com/Barsay/FL-Studio-SDK-CMake-Template) (community kopija; oficialus SDK nebepalaikomas).
- Architektūros prototipas: [ModulatorX](https://github.com/KennyTheBoss05/ModulatorX) (GPLv3).
- GUI: [JUCE](https://juce.com) 7.0.12 (GPLv3).