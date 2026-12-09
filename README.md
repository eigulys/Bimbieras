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

(variklis: mapping suma/clamp, kreivės + laužtinės, snapshotai + sklandus recall, scenos + armed Load A/B, notų morph, morph paviršius + matricos režimas, nuoseklus point skaičius, smoothing 0–3000 ms tik X/Y morph, macro/fader real-time, talpos 10/12/25/60, trynimas, serializacija v3 + v1/v2 migracija; be FL Studio ir GUI). **288 patikros.**

UI peržiūra **be FL Studio** (dev-only įrankis, `Tests/UiPreview.cpp`):

```bat
build\BimbierasPreview.exe
```

Nupiešia editorių offscreen į `User/ui-check-760.png`, `User/ui-check-1140.png`, `User/ui-check-900x500.png` (stub `TFruityPlugHost`; `NewTick` varomas rankiniu būdu). Naudinga layout/temos pataisymams tikrinti be FL instancijos.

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
2. Dešinys klavišas ant bet kurio taikinio parametro (VST ar native) → **Link to controller → Internal controller → Bimbieras → A1…A60**.
3. Bimbieras UI (viršutinė juosta + **Macro**, **Assignments**, **Morph** sekcijos):
   - **Macro rankenėlės** (pradžioje 4, „+“ iki 10) — numatytasis priskyrimas **Macro i → A i+1**. Rankenėlė = lankas + rodyklė (be burbulo), pavadinimas centruotas po ja, „x“ kampe. **RMB ant rankenėlės** → standartinis FL meniu (Link to controller / Create automation clip / Edit events) — taip parametrai automatizuojami tiesiogiai iš channel rack.
   - **Assignment points** (viršutinė juosta) — skaičiaus langelis su up/down rodyklėmis ir rankiniu įvedimu: nustato aktyvių point'ų kiekį N (A1..N, nuosekliai). Sumažinus kiekį, nutraukiami FL link'ai į pašalintus point'us.
   - **Assignments** — pasirinktam macro: point selector (**A#**), **kreivės miniatiūra** (efektyvi perdavimo forma), „...“ ir „x“; „+“ iki 12 priskyrimų. Min/Max sliderių nebėra — diapazoną formuoja pati kreivė. **„...“ mygtukas** atidaro kreivių redaktorių per visą langą: lūžio taškai (iki 16), click = pridėti, drag = judinti, double-click = trinti; **Grid** toggle + dalijimų skaičius (numatytasis 12, abi ašys). Kreivės formos presetų nebėra — viena laisvai redaguojama kreivė.
   - **Snapshots / Morph** (pradžioje 4, „+“ iki **25**) — du vaizdavimo režimai: **Free** (laisvai tempomi node'ai 2D lauke) arba **Matrix** (fiksuota 5×5 gardelė, S1 viršuje kairėje … S25 apačioje dešinėje). Abu režimai naudoja tą patį X/Y morph; perjungus vaizdą, macro padėtys perskaičiuojamos tame pačiame žymeklio taške. Tempk **žymeklį** (crosshair), kad interpoliuotum macro (Delaunay). **Paspaudimas ant snapshot** = pasirinkti + sklandus morph į jį (per MorphTime). **„+“** = naujas snapshot iš esamų macro; **„Save to...“** = įrašyti esamas padėtis į pasirinktą snapshotą; **„Update“** = perrašyti pasirinktą; **Delete** = trinti.
   - **Morph A - B (scenos)** — **„Load A“ / „Load B“** mygtukai: paspausk (armed), tada paspausk snapshotą morph lauke arba pagrok natą — snapshotas įkraunamas į tą sceną, mygtukas pats deaktyvuojasi. Antras paspaudimas = atšaukti. Faderis interpoliuoja A↔B. Octatrack taisyklė: krovimas į **neaktyvią** sceną (faderio svoris 0) tik paruošia; į **aktyvią** — instant šuolis. RMB ant Load A/B → automatizacija.
   - **Note trigger** — nata `Base` → snapshot S1, `Base+1` → S2 ir t.t. (tik savo kanalo notos: piano roll / live keyboard). **Velocity→time**: ON = žemas velocity → ilgesnis morph (Min…Max ms), OFF = fiksuotas Time. „Last:“ rodo paskutinę gautą natą + velocity (patikrinti C5=MIDI60). Jei armed Load A/B — nata įkrauna sceną, ne morph. Notos Patcher'yje: „From FL Studio“ **Events** jungtis į Bimbieras.
   - **Smoothing (ms)** — glodinamas **tik X/Y morph žymeklis**, 0 = išjungta, **max 3000 ms**. Macro rankenėlės ir A/B faderis veikia **realiu laiku** (be glodinimo); jie taip pat iškart perima valdymą iš vykstančio glide'o.
   - **Lango dydis** — keičiamas **proporcingai**: visas UI scale'inamas vienodai (tempk kraštą arba kampinį gripperį apačioje dešinėje). Jei FL langas kitokio kraštinių santykio, turinys centruojamas su paraštėmis, neištempiamas.
4. Keli macro gali maitinti tą patį point'ą — indėliai **sumuojami** ir apribojami [0, 1].
5. Automatizuojami parametrai (15): Macro 1..10, Morph X, Morph Y, AB Fader, Scene A Load, Scene B Load. RMB ant atitinkamų valdiklių → FL meniu (Morph X/Y — per RMB ant morph paviršiaus).

## Checklist (empiriniai testai FL Studio 2026)

Pagrindinės funkcijos vartotojo **patvirtintos veikiančiomis** (2026-12-08). 2026-12-09 UI/semantikos pataisymai (žr. `HANDOFF.md`) laukia empirinio patikrinimo:

- [ ] **RMB meniu** ant macro/fader/Load A/B channel rack instancijai (Link/Automate/Edit events); Morph X/Y per paviršiaus RMB.
- [ ] **Proporcingas lango dydis**: krašto tempimas (`FPD_WindowMinMax`) + kampinis gripperis (`FHD_EditorResized`); UI scale'inasi vienodai, meniu neišsidarko; kitokio santykio FL langas → paraštės.
- [ ] **A1–A60** nuoseklus aktyvavimas per „Assignment points“ spinbox viršutinėje juostoje; *Link to controller* sąraše vardai **A1…A60** (esami „Out N“ link'ai nutrūksta — perkurti).
- [ ] **Smoothing tik X/Y morph**: lėtas žymeklio glide'as; macro rankenėlė ir A/B faderis = instant.
- [ ] **Assignments be min/max**: A# + kreivės miniatiūra + „...“ + „x“; siauras stulpelis, morph laukas didelis; sekcijų sutraukimo nebėra.
- [ ] **Load A/B** sulygiuoti su faderio kraštais; faderis be skaitinio langelio.
- [ ] **Knob'ai**: lankas + rodyklė, centruoti pavadinimai, „x“ kampe; pasirinkto macro celė paryškinta.
- [ ] **Snapshotai 25**: Free/Matrix perjungimas; paspaudimas = sklandus recall; Save to.../Update/+; .flp v2→v3 migracija (26–32 apkerpami).
- [ ] **Load A/B armed** srautas: snapshot paspaudimas arba nata įkrauna sceną; mygtukas deaktyvuojasi.
- [ ] **Mojibake** pašalintas (ASCII + `/utf-8`): „Assignments - Macro N“, „Morph A - B“.
- [ ] Notų mapping „Last:“, velocity→morph; Patcher Events; standby ~0% CPU; HiDPI.

## Roadmap

2a–2d + UX pataisymai **įgyvendinti** (2026-12-08/09): A/B scenos, natų triggeris + velocity morph, morph paviršius (Free/Matrix), kreivių redaktorius + grid, RMB meniu, proporcingas lango dydis, Assignment points spinbox, Load A/B armed, smoothing tik X/Y morph, švarus knob/assignment layout. Liko: empiriniai FL testai (aukščiau), slide notes bonus testas (R5-Q3).

## Atribucijos

- FL SDK headeriai: [Barsay/FL-Studio-SDK-CMake-Template](https://github.com/Barsay/FL-Studio-SDK-CMake-Template) (community kopija; oficialus SDK nebepalaikomas).
- Architektūros prototipas: [ModulatorX](https://github.com/KennyTheBoss05/ModulatorX) (GPLv3).
- GUI: [JUCE](https://juce.com) 7.0.12 (GPLv3).