# „Bimbieras“ — architektūra

**Statusas (2026-12-23):** MVP + 2a–2d + 7/8 rato UX pataisymai + **9 ratas E0–E5 įgyvendinti** (E2 variklio semantika, E3 kreivės galai + globalūs presetai, E4 paneliai, E5 FL metal/orange tema, SVG logo, 760×760 layout). **ISSUE_PLAN vykdymas:** #9 resize **uždarytas** (Option 3 fit-scale, priimti trūkumai — `README.md` „Žinoma FL riba: lango resize"), #5 kreivės galai **uždarytas** (FL patikta + R13 krašto juosta), #4 Spin/Inertia + v5 **uždarytas** (FL patikta 2026-12-23), #8 emisijos sutartis **įgyvendinta** (laukia FL patikros), **#7 režimų/drive perjungimų glide'as įgyvendintas 2026-12-23 (Matrix↔Free, Auto ON, A/B ↔ Free/Matrix takeover) — 1999 unit patikros, 0 klaidų** (laukia FL patikros). E1 išvada: channel rack link praradimas = FL riba (žr. `README.md`). 8 checklist punktai užfiksuoti kaip patikrinti FL 2026 (2026-12-23). Remiasi `GRILLING.md` 1–9 ratų + R10–R13 sprendimais ir SDK tyrimais.

**Produkto santrauka:** native FL Studio tylus controller generatorius (channel rack instrumentas / Patcher), C++17 x64, FL SDK (`TCPPFruityPlug`) + JUCE 7 tik GUI. 10 macro rankenėlių → priskyrimai (laužtinė perdavimo kreivė) → **60 internal controller assignment point (A1–A60, nuoseklus aktyvavimas)** → FL pusės link'ai į bet kuriuos taikinius. **Snapshotai (25)** = macro vektorių nuotraukos; morph varikliai (A/B scenos + faderis, natų triggeris su velocity→time, morph paviršius **dviem vaizdavimo režimais: laisvas X/Y arba 5×5 matrica**). Standby ~0% CPU (dirty-check). GPL v3.

---

## 1. Aplankų struktūra

```
Žirnis/
├── PROJECT.md, GRILLING.md, ARCHITECTURE.md
├── SDK-RESEARCH.md, SDK-RESEARCH-GENERATOR.md
├── CMakeLists.txt
├── README.md                        # diegimo + naudojimo instrukcija (LT), MIDI maršrutas
├── LICENSE                          # GPL v3
├── SDK/                             # FL SDK headeriai + .cpp, kopijuoti iš Barsay template
│   ├── fp_plugclass.h/.cpp          # (kaip ModulatorX; atribucija README)
│   ├── fp_cplug.h/.cpp
│   ├── fp_def.h
│   ├── fp_extra.h/.cpp
│   ├── fp_pathmanager.h/.cpp
│   ├── generictransport.h
│   └── SDK_documentation/           # HTML docs (nuorodai, ne build'e)
├── Source/
│   ├── Bridge/                      # FL SDK tiltas (vienintelis sluoksnis, kalbantis su hostu)
│   │   ├── BimbierasPlugin.h/.cpp   # TCPPFruityPlug posūkis
│   │   └── PluginParams.h           # parametrų indeksai / tipai / pavadinimai (outNumber(i)=i+1 → A1–A60)
│   ├── Engine/                      # matematinis variklis: grynas C++17, be JUCE/FL,
│   │   │                            # be dinaminės atminties ir lock'ų audio gijoje
│   │   ├── Capacity.h               # compile-time: 10 macro, 12 assign/macro, 25 snap, 60 Out, 16 curve taškų, note stack 128
│   │   ├── StateTypes.h             # POD būsena: Assignment{out,curve,active,points} (be min/max), Settings (auto laukai), CmdType
│   │   ├── Curve.h/.cpp             # laužtinė ≤16 taškų + grid, applyCurve (galinių Y laisvi, D7), normalizeCurvePoints + kCurveBoundaryGap (#5)
│   │   ├── MorphSurface.h/.cpp      # Delaunay Free paviršius + 5×5 Matrix (D5)
│   │   └── Engine.h/.cpp            # būsenos agregatas, tick(), X/Y glide, note stack (D4), auto ball (D9), freeze (D3), lock-free UI↔audio
│   ├── State/
│   │   └── Persistence.h/.cpp       # ValueTree schema v4 + versija + bloko ilgis (GUI thread; v1–v3 → default)
│   ├── Assets/
│   │   └── bimbieras.svg            # logo (D11) → CMake binary data (build/generated/BimbierasAssets.*)
│   └── UI/                          # JUCE sluoksnis (anglų kalba)
│       ├── Theme.h                  # E5 FL metal/orange tema: palette, fillPanel/fillWell, knob tick'ai+lankas, LED glow
│       ├── PluginEditor.h/.cpp      # root Component, content_ vienodas scale + aspect-snap resize, logo, CurveEditor overlay, 30 fps timer
│       ├── MacroPanel.h/.cpp        # visi 10 knob visada + LedButton (SetMacroActive), celės highlight
│       ├── AssignmentPanel.h/.cpp   # 12 fiksuotų eilučių: A# + miniatiūra (click → editorius) + LedButton (be min/max, be „+“/„x“)
│       ├── SnapshotPanel.h/.cpp     # Free/Matrix morph paviršius, Save to.../Update/Delete/„+“; Matrix: žymeklis paslėptas, click = instant
│       ├── MorphPanel.h/.cpp        # Load A/B armed + faderis + „Auto“ LED + Speed/Inertia/Spin ValueBox (D9)
│       ├── OutPanel.h/.cpp          # viršutinė juosta: „Assignment points“ spinbox A1..N (default 12)
│       ├── NotesPanel.h/.cpp        # natų triggeris, velocity→time, Time/Min/Max ValueBox
│       ├── CurveEditor.h/.cpp       # laužtinės redaktorius (overlay per visą langą) + presetų eilutė (Save/Apply/Del, inline vardas); galai sugriebiami ant pat plotės (#5)
│       ├── CurvePresets.h/.cpp      # globalus kreivių bankas %APPDATA%\Bimbieras\curve_presets.bin (≤99, D8, „BRPS“ antraštė)
│       ├── ValueBox.h/.cpp          # drag/type skaitinis laukas (E4): drag + Shift ×0.1, double-click → inline TextEditor
│       ├── LedButton.h              # header-only lemputė (E4): ON užpildyta + glow (E5), OFF tamsus lizdas
│       └── MenuSlider.h             # MenuSlider/MenuButton RMB → FL param meniu
├── Tests/
│   ├── EngineTests.cpp              # mapping, curves (+ #5 galų tikslumas), morph, smoothing glide, serializacija, presetų bankas (1903)
│   └── UiPreview.cpp                # dev-only offscreen UI renderis į PNG (stub host, be FL)
└── cmake/
    └── Deploy.cmake                 # DLL + Plugin.nfo → FL Generators folder
```

## 2. CMake planas

- `cmake_minimum_required(VERSION 3.22)`, `project(Bimbieras VERSION 0.1.0 LANGUAGES CXX)`, `CMAKE_CXX_STANDARD 17` (Barsay template nenustato — pridedam patys).
- **Tik VS2022 (v143), x64, tik Release FL testavimui** (Debug CRT FL nekrauna). Be MFC (ModulatorX įrodo, kad SDK kompiliuojasi be jo).
- JUCE **7.0.12** per `FetchContent` (GIT_SHALLOW), moduliai: `juce::juce_gui_basics`, `juce::juce_data_structures`. `juce_dsp` nereikia (one-pole parašysim patys). Jokio `juce_add_plugin` wrapperio.
- SDK `.cpp` kompiliuojami **tiesiai į DLL** (ModulatorX modelis, ne Barsay static lib).
- `add_library(Bimbieras SHARED ...)`; `PREFIX ""`, `OUTPUT_NAME "Bimbieras_x64"`, `SUFFIX ".dll"`.
- Compile definitions: `JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1`, `JUCE_STANDALONE_APPLICATION=0`, `JUCE_WEB_BROWSER=0`, `JUCE_USE_CURL=0`, `WIN32_LEAN_AND_MEAN`, `NOMINMAX`.
- Eksportas: `extern "C" __declspec(dllexport) TFruityPlug* _stdcall CreatePlugInstance(TFruityPlugHost*, int)` (ModulatorX modelis; `.def` nereikia).
- Deploy: `FL_PLUGIN_DIR` cache path, numatytasis `C:/Program Files/Image-Line/FL Studio 2025/Plugins/Fruity/Generators/Bimbieras`; `RUNTIME_OUTPUT_DIRECTORY_RELEASE` → ten; post-build `Plugin.nfo` (`ps_vendorname=Bimbieras`). **Generators**, ne Effects (instrumentinis režimas).
- `Tests` target: console exe, `Engine/` + `State/` + `juce_data_structures` (be FL, be GUI).

## 3. C++ klasių architektūra — 3 sluoksniai

```
┌─────────────────────────────────────────────────────────────┐
│ UI (JUCE)          PluginEditor, MacroPanel, SnapshotPanel… │
│                    anglų UI, 30 fps timer, fiksuotas dydis  │
└───────────────▲──────────────────────────┬──────────────────┘
                │ atomics (Out/macro mirror)│ lock-free pending
                │                          │ state/param exchange
┌───────────────┴──────────────────────────▼──────────────────┐
│ Bridge (FL SDK)    BimbierasPlugin : TCPPFruityPlug         │
│   ProcessParam / NewTick / TriggerVoice / Gen_Render /      │
│   GetName / Dispatcher / SaveRestoreState / editor HWND     │
└───────────────▲──────────────────────────┬──────────────────┘
                │ tick() rezultatai        │ tick(dt), note events,
                │                          │ param writes, edits
┌───────────────┴──────────────────────────▼──────────────────┐
│ Engine (grynas C++17)  Mapping + Snapshots + Morph +        │
│   Smoothing + Curve; fiksuoti masyvai; jokių heap/lock      │
└─────────────────────────────────────────────────────────────┘
```

### 3.1 Bridge — `BimbierasPlugin : TCPPFruityPlug`

- **Info** (statinis, bendras instancams):
  ```cpp
  TFruityPlugInfo PlugInfo = {
      CurrentSDKVersion,
      "Bimbieras",                  // LongName
      "Bimbieras",                  // ShortName
      FPF_Type_FullGen | FPF_WantNewTick | FPF_CantSmartDisable | FPF_NoProcess,
      15,                           // NumParams (žr. 4 skyrių)
      0,                            // DefPoly = infinite (FL valdo voice'us)
      60,                           // NumOutCtrls — fiksuotas apkrovos metu (R4-Q1, R6)
      0,                            // NumOutVoices (ne VFX)
      {0}
  };
  ```
- **`Gen_Render`**: visada `Length = 0` (privalomas override — bazinis `TCPPFruityPlug::Gen_Render` tuščias ir `Length` nekeičia). Jei FL gerbia `FPF_NoProcess` — nekviečiamas; jei ne — tylus fallback (Osc3_VC precedentas).
- **`NewTick()`** (mixing thread, prieš mixed tick): `engine.tick(dt)`; pasikeitusiems Out → `PlugHost->OnControllerChanged(HostTag, i, value * FromMIDI_Max)` (30-bit). **Emisijos baseline'as (#8):** out'as, neturęs baseline'o (niekad nemaitintas / frozen / neaktyvus / tikka įkeltas `.flp`) `recompute()` pirmą reikšmę perima **tyliai** (`kOutNoBaseline`) — kaukėje bito nėra, todėl įjungimas neverčia taikinio šokti; siunčiama `outSdkValue(i)` (iš `outVals_`), ne pats baseline'as. Dirty-check: nieko nepasikeitus ir smoothing konvergavus → early return (~0% CPU).
- **`TriggerVoice(VoiceParams, SetTag)`** (GM thread): note = `60 + lround(InitLevels.Pitch / 100)` (C5 = MIDI 60; empirinis testas FL 2026); velocity = `Voice_ProcessEvent(SetTag, FPV_GetVelocity, …)` × 127; į **MPSC note-on ring'ą** (D4). Voice slotai — **fiksuotas masyvas** (be `new`!), `voiceNote_[slot]` laiko natą, todėl `Voice_Release`/`Voice_Kill` siunčia **note-off** į `engine_.releaseNote()` (natų stekui). `VoiceInfo_FromPattern` — pattern vs live.
- **`ProcessParam`**: `REC_InternalCtrl` filtras (feedback apsauga); `REC_FromMIDI` → 30-bit skalė; `PI_Float` → bit-cast; rašo į engine per atomics.
- **`GetName`**: `FPN_Param` — **visi 10 macro vardai rodomi visada** (neaktyvus macro = link'us išlaikantis, bet tylias parametras, D2); `FPN_OutCtrl` — „A%d“ aktyviems, tuščias paslėptiems (R4-Q1).
- **`Dispatcher`**: `FPD_ShowEditor` → lazy `initialiseJuce_GUI()` (GUI thread, refcount) + `editor->addToDesktop(0, parentHWND)`; `FPD_GetParamInfo` → `PI_Float`; `FPD_SetSamplesPerTick` → engine laiko bazė; `FPD_PluginLoaded`.
- **Host notify**: GUI/vidiniai automatizuojamų parametrų pakeitimai → `OnParamChanged(HostTag, idx, bitcast)`; neautomatizuojami → `FHD_SetDirty`; Out aktyvavimas → `FHD_NamesChanged`; Out trynimas → `FHD_KillIntCtrl` (įspėjimas UI).
- **`SaveRestoreState(IStream, BOOL)`** (GUI thread): per `State::Persistence` (5 skyrius).
- **`Idle_Public`**: tuščias (JUCE pats pump'ina žinutes, ModulatorX patirtis).

### 3.2 Engine — matematinis variklis

- **Būsena** (POD, fiksuoti masyvai, `Capacity.h` konstantos):
  - `macroActive` (uint32 kaukė; 10 langelių visada, starte M1+M2) + `macros[10]`;
  - `assigns[10][12]` = `{ out, curve, pointCount, active, points[16] }` — **be min/max** (D6), `assignCount[10] == 12` (fiksuotos eilutės, D2);
  - `snapshots[25]` = `{ values[10], x, y }`, `snapshotActive`;
  - `outActive` (uint64 kaukė, 60 slotų; default nuoseklūs A1..A12);
  - morph: `{ aSlot, bSlot, fader, armedScene }` + `morphX/morphY`;
  - settings: `{ smoothingMs (10), baseNote (60), velocityMode (off), morphTimeMs (100), minTimeMs (10), maxTimeMs (1000), gridDivisions (12), gridSnap (on), morphView (0), autoMorphOn (off), autoSpeed (0.25 u/s, 0.05..2), autoInertia (0.5, -1..1 greičio swing'as po atsimušimo, #4), autoSpin (0 °/s, -360..360 ištisinis posūkio greitis, #4) }`.
- **Transient (ne `State` dalis) — 9 ratas:** natų stekas `noteStack_[128]` + `noteOffMask_[2]` + note-on MPSC ring'as (`noteOnRing_`, be heap/lock, D4); kamuoliuko būsena `ballX_/Y_/DirX_/DirY_` + `ballSpeed_/ballSpeedTarget_` (D9/#4 — greitis glid'ina po taikinio, kurį kiekvienas atsimušimas perstato pagal `autoInertia`); X/Y glide `morphTargetX_/Y_` (8 ratas); režimų glide'as `modeGlideActive_/From_/To_/Elapsed_/Duration_` + drive šaltinis `drive_` (`Drive{None,Surface,AB,Note,Knob}`, #7 — takeover glide'as per `smoothingMs`, transient); emisijos baseline'ai `lastSent_[60]` (mixing thread, `kOutNoBaseline` = FL nieko nežino apie out'ą, #8).
- **`tick(dt)`** eiga: (1) pending pilnos būsenos + flush perėmimas (flush/out stekas išvalomi; `.flp` įkėlimas **atstato emisijos baseline'us** → įkėlimas nejuda taikinių, #8); (2) command ring; (3) MPSC parametrų rašymai (macro / fader / morphX-Y / scene A-B; morphX-Y drag perpozicionuoja kamuoliuką); (4) X/Y žymeklio glide'as (one-pole `smoothingMs`, tik morph paviršiui; kiti macro rašytojai jį nutraukia šuoliu į taikinį); (5) note-on → steko push + `startNoteMorph`, note-off → viršutinės natos šalinimas + retrigger (tuščias stekas = pozicija laikoma, D4; Matrix = instant); (6) `tickAutoBall` (D9/#4) — veikia tik kai `autoMorphOn`: ištisinis krypties sukimas per `autoSpin` °/s (lenkta trajektorija ir tarp atsimušimų), kieti atsimušimai į [0,1], `autoInertia` po kiekvieno atsimušimo perstato greičio taikinį (`autoSpeed * (1 − 0.8·inertia)`, ribota 0.2–1.8× — jokio lipimo prie sienos), greitis ir taikinys glid'ina atgal į `autoSpeed`; paviršių vertina tik Free režime ir neveikiant natų morph'ui; kamuoliukas skrenda ir per macro glide'ą — `evaluateSurface` jį retarget'ina (#7); (6b) **macro glide'as (#7)** — `writeMacros(target, src)` centrinis rašytojas: kito drive šaltinio takeover (Surface↔AB, iš Knob/Note) glid'ina nuo esamų efektyvių reikšmių į taikinį per `smoothingMs` (smoothstep), vykstant glide'ui šaltinis retarget'ina (vejasi judantį faderį/žymeklį, laikas išlaikomas), steady-state tas pats šaltinis = instant; view-switch/Auto-ON iniciacijai `startModeGlide` (Matrix→Free taikinys = paviršius ties žymekliu; Free→Matrix laiko esamas; already-at-target praleidžiamas); **knobs visada instant** (`cancelModeGlide` snap + `drive_=Knob`), natų morph'as/recall perima nuo esamų be snap; (7) note morph progresas (smoothstep); (8) Out skaičiavimas **instant**: `out = clamp(Σ curve(macro))` tik per aktyvias eilutes/aktyvius macro; **aktyvus Out be maitinimo = freeze** (laiko paskutinę reikšmę, nesiunčia, D3); **maitinimo atsiradimas = tyli baseline sėkla, ne siuntimas (#8)**; (9) dirty flag'ai + seqlock mirror.
- **Priskyrimo kreivė (D7 + #5):** `SetCurvePoints` visada praleidžia taškų sąrašą per `normalizeCurvePoints()` — **galinių X suvirinamas tiksliai į 0 / 1** (paskutinis veiksmas, todėl grid snap'as negali palikti likutinio tarpo), **Y lieka laisvas**, o vidinių taškų X suspaudžiamas į `[kCurveBoundaryGap, 1 − kCurveBoundaryGap]` (`1/32` = smulkiausias grid žingsnis). Tas pats normalizatorius taikomas **visuose** taškų šaltiniuose: `.flp` įkėlime (`treeToState`), presetų banke (`CurvePresets::parse`/`addOrReplace`) ir editoriaus atidaryme. Rezultatas: kreivė range gale visada baigiasi tiksliai tame taške, kur rodomas kvadratėlis — jokių „pseudo-galų", kurie atrodytų priklijuoti prie sienos, bet turėtų rezidualų segmentą (šuolis išėjime).
- **Last-writer-wins** macro reikšmėms (Q7): rankinis sukimas, automatizacija, snapshot recall, morph — visi rašo į tą patį `macroValues`; paskutinis laimi. Out indėliai **sumuojami** (R2-Q1).
- **UI↔audio**: UI→engine — lock-free pending exchange (ModulatorX `PendingShapeData` modelis, `alignas(64)` + `atomic<bool>`); engine→UI — `atomic<float>` mirror'ai, UI skaito 30 fps. Jokių mutex audio gijoje.
- **Be JUCE/FL include'ų** — unit testuojamas atskirai.

### 3.3 UI — JUCE

- **Proporcingai keičiamas dydis** (bazė **760×760**, min 700×700, max 2000×2000, fiksuotas kraštinių santykis 1.0): visas UI gyvena `content_` komponente, išdėstytame baziniame dydyje; `resized()` taiko vienodą `AffineTransform::scale(s)` (+ centravimo transliacija), todėl panelės, šriftai ir rankenėlės scale'inasi kartu, neišsitempdamos. Kitokio santykio host langas **snap'inamas** prie turinio santykio (**laikant aukštį**, R12-Q4: `setSize` į `round(H*aspect)` plotį, clamped į min/max, + `FHD_EditorResized`) — **letterbox'o nebėra** (D10). Apsauga nuo resize kovos su host'u: `snappedFrom_` leido **vieną** correction'ą vienam unikaliam host dydžiui; jei host'as dydį grąžina atgal, naudojamas fit-scale (`min(W/kW, H/kH)` + centravimas), todėl jokia UI dalis niekada nebūna iškirpta. `FPD_WindowMinMax` (RECT min/max + POINT žingsnis 1) + `ResizableCornerComponent` kampinis gripperis; plugin-driven resize → `FHD_EditorResized`; host-driven resize → atsarginis `GetClientRect` sinchronizavimas 30 fps timer'yje.
- **Tema (E5):** `Source/UI/Theme.h` — FL stiliaus `palette` (window `#23262b`, panelių gradientas, well, akcentas `#f58223`, metaliniai knob'ai) + `fillPanel()`/`fillWell()` helperiai, kuriuos naudoja visi paneliai; `LookAndFeel` perduoda spalvas per ColourId (ir `LedButton::OnColourId`/`OffColourId`). Logo: `Source/Assets/bimbieras.svg` → CMake binary data → **rasterizuojamas vieną kartą** ir piešiamas `LogoBox` (`RectanglePlacement::centred`), viršutinėje juostoje vietoj teksto.
- **Sekcijos (E5 layout, bazė 760×760):** viršutinė juosta (**SVG logo** kairėje + **Assignment points** spinbox + Smoothing slider), Macro eilė `(8,40,744,104)`; kairė: Assignments `(8,148,210,466)` + **Note trigger** `(8,620,210,132)`; dešinė: Morph A-B `(226,148,526,96)` (A/B + auto strip) + Snapshots/Morph `(226,250,526,502)`. **Sutraukimo nebėra** — viskas telpa baziniame dydyje.
- **RMB kontekstinis meniu** ant automatizuojamų valdiklių → `FHD_ShowStandardParamMenu` (Link to controller / Create automation / Edit events): macro rankenėlės, AB faderis, Load A/B mygtukai, Morph X/Y (per paviršiaus RMB meniu). Taip parametrai pasiekiami tiesiogiai iš channel rack, ne tik per Patcher.
- Macro langeliai: **visi 10 visada** (be „+“/„x“, D2), kiekvieno kampinis **LED** = aktyvatorius (`SetMacroActive`; `LedButton` lemputė, ON = orange + glow, E4/E5), neaktyvus macro pilkšvas, bet drag'insamas; pasirinkto macro celė paryškinta (orange, R12-Q5). Point valdymas — **skaičiaus langelis su up/down rodyklėmis + rankinis įvedimas** (`Slider::IncDecButtons`, editable) viršutinėje juostoje, nuoseklus A1..N (default 12).
- Priskyrimų eilutė: **A# selector / kreivės miniatiūra / LED** — 12 fiksuotų eilučių, jokių „+“/„x“/„...“ (E4: **miniatiūros click** atidaro redaktorių). **Min/Max pašalinti visiškai** (engine ir failuose, D6) — diapazoną ir invertavimą formuoja kreivė (galinių taškų Y laisvi, D7). **Formos presetų dropdown eilutėje pašalintas** — forma redaguojama tik laužtinėje, kurios apačioje yra **globalus presetų bankas** (D8): ComboBox + Save/Apply/Del, inline vardo laukas (R10), ≤99 vardinti `%APPDATA%\Bimbieras\curve_presets.bin` (ne `.flp` — presetai bendri visiems projektams/macro'ams; kopija į kitą macro = atidaryk jo kreivę ir Apply). Redaktorius atsidaro **per visą langą** (`PluginEditor` overlay).
- **CurveEditor pataikymo logika (#5):** `mouseDown` pirmiauja daro **hit-test**, tik tada ribų patikrą — `plot_` yra sveikaskaitis `Rectangle`, kurio dešinė/apatinė kraštinė `contains()` **neįtraukia**, o galiniai kvadratėliai piešiami tiksliai ant tų kraštinių, todėl anksčiau spragtelėjimas ant galo būdavo laikomas „už plotės" ir įterpdavo vidinį tašką beveik ant krašto. Galai turi +4 px prievą (`kEndpointGrab`, dvigubam klikui — trynimui — prieva netaikoma, kad šalia galo esantis taškasis vis tiek ištrintųsi); taškų įterpimas atmetamas krašto juostoje (`kCurveBoundaryGap`), tempiant vidinį tašką galioja tvarka **clamp → grid snap → clamp**, todėl snap'as negali išstumti taško ant sienos. **R13:** ta pati juosta nebėra negyva — klikas `x < gap` / `x > 1 − gap` (neapdoroto, nesupastulinto ekrano X) priskiria **artimiausią galą** (`dragIndex_ = 0` / `count_ − 1`) ir toliau veikia kaip galo Y drag'as, todėl inversija/diapazonas pasiekiami spustelėjus bet kur ant vertikalios sienos; įterpimo atmetimas lieka tik tada, kai grid snap'as į juosta įstumia jau **vidurį** (pvz. `divisions = 2`).
- **ValueBox** (`Source/UI/ValueBox.h/.cpp`, E4): drag/type skaitinis laukas — NotesPanel Time/Min/Max ir MorphPanel Speed/Inertia/Spin; `mouseDrag` (sens vienetų/px, Shift ×0.1), double-click → inline `TextEditor` (Enter/focus-loss commit, Esc cancel), pritemdymas per `enablementChanged`, `isBusy()` saugo nuo mirror persirašymo tempo metu. MorphPanel apačioje **„Auto“ `LedButton`** + 3 ValueBox → `Settings.autoMorphOn/autoSpeed/autoInertia/autoSpin` (D9). **#4:** auto laukai rodo **0–100** skalę (Inertia/Spin −100…+100) — mapping'as į fizikinius vienetus gyvena **tik MorphPanel** (`speedToUi/uiToSpeed` eksponentinis 0.05–2 u/s, `spinToUi/uiToSpin` eksponentinis ±360 °/s, Inertia tiesinis ±1); variklis ir serializacija 0–100 skaičių nemato.
- Snapshot semantika: **„+“** = naujas iš esamų macro; **„Save to...“** = pasirinkti snapshotą ir įrašyti esamas padėtis; **„Update“** = perrašyti pasirinktą; **paspaudimas ant snapshot** = pasirinkti + morph į jį — **Free**: sklandus (`MorphTime`, smoothstep), **Matrix**: **instant** (D5); armed atveju — įkrauna į A/B sceną. Atskiro „Load“ mygtuko nebėra.
- Morph paviršius: **Free / Matrix** perjungimas; Matrix = fiksuota 5×5 gardelė (S1 viršuje kairėje … S25 apačioje dešinėje), laisvi x/y išlieka būsenoje; **Free→Matrix macro NEPERSKAIČIUOJAMI** (D5), o **Matrix→Free (#7, perrašo D5 šią kryptį) macro perglidinami į paviršiaus reikšmę ties žymekliu** per `smoothingMs` (`startModeGlide`, smoothstep; su 0 — instant) — jokių šuolių perjungiant režimą. `evaluateSurface()` Free režime vykdomas tik peržiūrai esant 0.
- A/B scenos: **„Load A“ / „Load B“ armed mygtukai** vietoj dropdown; paspaudus → armed, tada snapshot paspaudimas arba MIDI nata įkrauna į sceną ir mygtukas pats deaktyvuojasi; antras paspaudimas = atšaukti.
- Anglų kalba (Q18); UI eilutės ASCII (em-dash/rodyklės pakeistos, kad nebūtų mojibake) + `/utf-8` MSVC vėliavėlė.

## 4. Parametrai (automatizuojami, stabilūs indeksai)

| Index | Vardas | Tipas | Statusas |
|---|---|---|---|
| 0..9 | Macro 1..10 | float [0,1], `PI_Float` | **visi 10 visada** (aktyvumas = LED kaukė `macroActive`, starte M1+M2; neaktyvus = tylias, link'ai lieka, D2) |
| 10 | Morph X | float [0,1] | aktyvus (2c morph paviršiaus žymeklis) |
| 11 | Morph Y | float [0,1] | aktyvus (2c) |
| 12 | AB Fader | float [0,1] | aktyvus |
| 13 | Scene A Load | float, reikšmė 1..25 = lizdas+1 | aktyvus (2a) |
| 14 | Scene B Load | float, reikšmė 1..25 = lizdas+1 | aktyvus (2a) |

`NumParams = 15` (indeksai stabilūs per etapus). `Scene A/B Load` — apvalinama iki artimiausio sveiko; neegzistuojantis lizdas ignoruojamas; keitimas pagal R2-Q6 taisyklę (neaktyvi scena = svoris 0). Point vardai: **`A1..A60`** (nuoseklus numeris, slotas i → „A i+1“; tie patys vardai FL `FPN_OutCtrl` pusėje); paslėpti slotai — tuščiais vardais. Aktyvavimas nuoseklus per `SetOutCount` (A1..N, **default 12**); priskyrimų eilučių default — **eilutė k → A(k+1)** su išjungtu LED (D2).

## 5. Serializacijos schema (v5, įgyvendinta 2026-12-23, #4)

**v5 taisyklė (D6 + #4):** `treeToState` priima **tik `version == 5`**. v1–v4 ir bet kokia nežinoma versija atmetami — `SaveRestoreState` load tuomet nieko nekeičia ir instancija lieka **default būsenoje**. Migracijų nėra (neišleistas prototipas — backward compatibility nereikalaujama; v4 auto laukai turėjo kitą semantiką: Spin = laipsniai per atsimušimą, Inertia = 0..1 krypties glodinimas).

`SaveRestoreState` → `ValueTree` → `MemoryOutputStream` → `IStream` (ModulatorX modelis + SDK docs patarimas dėl bloko ilgio):

```
[int32 blockSize][ValueTree bytes]
Root "Bimbieras":
  properties: version=5
  children:
    "Macros"      { activeMask, values[10] }
    "Assignments" { per-macro: count (=12), per-row: out, active, curve, pc, pts[2*pc] }  # be min/max
    "Snapshots"   { activeMask, per-snapshot: values[10], x, y }
    "Outs"        { activeMask (int64 — 60 slotų; default A1..A12) }
    "Morph"       { aSlot, bSlot, fader, morphX, morphY }
    "Settings"    { smoothingMs, baseNote, velocityMode, morphTimeMs, minTimeMs, maxTimeMs,
                    gridDivisions, gridSnap, morphView,
                    autoMorphOn, autoSpeed, autoInertia, autoSpin }
```

- Versijos antraštė + bloko ilgis: nežinomos versijos bloką galima praleisti (forward compat).
- `assignCount` rašomas, bet kraunant visada atstatomas į `kMaxAssignments = 12` (fiksuotos eilutės, D2).
- `armedScene`, natų stekas (D4) ir autonominis kamuoliukas (D9) — transient, nserializuojami.
- Konversijos POD↔ValueTree tik `State/` sluoksnyje (GUI thread); engine lieka be JUCE.
- **Istorija:** v4 (2026-12-15–12-23) — 12 fiksuotų eilučių + LED kaukės, be min/max, auto laukai sena semantika (Spin °/atsimušimą, Inertia 0..1 krypties glodinimas); v3 (2026-12-08–12-14) turėjo `min`/`max` eilutėse, dinaminį `assignCount`, be auto laukų, ir migravo v1/v2 (snapshotų kaukė apkerpama iki 25, out kaukė normalizuojama į nuoseklų prefiksą). Nuo v5 visi senesni → default.

## 6. MVP apimtis ir checklist

**MVP (užfiksuota):** 4 macro (iki 10), 4 snapshotai (iki 32), 4 Out (32 registruoti, „+“ atidengia), priskyrimai iki 12/macro su Out/Min/Max/presetu, A/B faderis su dropdown, one-pole smoothing 10 ms (0=off), „+“/trynimas visur, .flp/.fst būsena, anglų UI. **Nėra MVP:** kreivių taškų redaktorius, morph paviršius, scenų live semantika, natų triggeris, velocity morph.

**Unit testai (Tests target):** mapping suma+clamp, min>max invertavimas, presetai, snapshot capture/recall, A/B lerp, smoothing konvergencija + dirty flag, serializacijos roundtrip + versijos apsauga, „+“ talpos ribos, trynimo jungčių valymas.

**FL checklist (empiriniai testai, FL 2025 x64 Release):**
1. Deploy + Plugin Manager scan → kraunasi kaip **instrumentas** Channel Rack'e; jokio audio.
2. `FPF_NoProcess` × generatorius: ar `Gen_Render` kviečiamas; `Length=0` fallback; nėra garbage audio.
3. 4 rankenėlės → Out 1–4 per *Link to controller → Internal controller*; taikiniai juda; automation record; nėra feedback.
4. Out „+“ dinaminis atidengimas (tuščias→pavadintas vardas link'inimo metu); fallback — visi 32 matomi.
5. Patcher: raudoni Controllers node'ai → kitų pluginų parametrai.
6. A/B morph + smoothing; **standby ~0% CPU**; smart-disable testas su `FPF_CantSmartDisable`.
7. .flp save/reload; .fst preset.
8. HiDPI / lango skalavimas.
9. (2b išankstiniai) `TriggerVoice` Pitch→note mapping (C5=60 per kelias oktavas), velocity, pattern vs live; Patcher Events routing; slide notes bonus.

## 7. 2 etapas (R3-Q4 tvarka) — ĮGYVENDINTA 2026-12-08

- **2a — A/B scenos ✓:** `Scene A/B Load` parametrai (13/14), scenos = nuorodos į lizdus, neaktyvi = svoris 0, krovimas į aktyvią = instant šuolis; faderis = scenų crossfaderis.
- **2b — natų triggeris + velocity morph ✓:** `TriggerVoice` kelias, baseNote, velocity toggle (10 ms @127 … 1000 ms @1), `MorphTime` (100 ms, 1–2000), smoothstep, retrigger nuo dabartinių reikšmių, last-note-wins chord'ams; nata į neegzistuojantį lizdą — ignoruojama; „Last:“ indikatorius Pitch→note mapping empiriniam testui. MIDI maršruto instrukcija (README).
- **2c — morph paviršius ✓:** Delaunay (Bowyer-Watson, ≤32 taškai, fiksuoti masyvai, perskaičiuojama tik redaguojant) + baricentrinės; už hull → artimiausias kraštinės taškas; 1 snap → pastovi, 2 → projekcija į atkarpą; snapshotų drag pozicijos (būsena), žymeklis = `Morph X/Y`.
- **2d — kreivių redaktorius + grid ✓:** laužtinė ≤16 taškų (galai (0,0)/(1,1) fiksuoti), tiesinė interpoliacija, presetai generuoja taškus, snap-to-grid abi ašys (numatytasis 12 dalijimų, toggle); serializacija v2.
- **Liko empiriniai FL testai** (`GRILLING.md` 6 ratas) + slide notes bonus testas (R5-Q3, be pažado).

## 7.1 UX pataisymai (2026-12-08, vėlyva sesija) — ĮGYVENDINTA

Vartotojas patvirtino, kad pagrindinės funkcijos veikia; pateiktas pataisymų sąrašas (GRILLING 7 ratas):
1. **RMB kontekstinis meniu** parametrams (channel rack automatizacijai) — `FHD_ShowStandardParamMenu` ant macro/fader/scene/morphXY.
2. **Laisvas lango dydis** — `FPD_WindowMinMax` + kampinis gripperis + `FHD_EditorResized`.
3. **Out skaičiaus spinbox** (up/down + rankinis įvedimas), nuoseklus Out 1..N; grupinis aktyvumas pašalintas; Out pervadinti į **Out 1–60** (vartotojo pasirinkimas), default Macro i → Out i+1.
4. **Didesnės macro rankenėlės.**
5. **Mojibake pataisyta** — ASCII UI eilutės + `/utf-8`.
6. **Kreivės presetų dropdown pašalintas** iš priskyrimų ir „...“ redaktoriaus; viena laisvai redaguojama kreivė.
7. **Snapshotai 25** (buvo 32), **Free/Matrix** vaizdavimo režimai (5×5); **paspaudimas = sklandus recall** (per MorphTime); **„Save to...“ / „Update“ / „+“** naujas srautas; „Load“ pašalintas.
8. **Sutraukiama Assignments sekcija** → Morph išsiplėčia.
9. **„Load A“ / „Load B“ armed mygtukai** vietoj A/B dropdown; snapshot paspaudimas arba nata įkrauna į armed sceną, mygtukas pats deaktyvuojasi.

Serializacija v3. Unit testai: **260 patikrų, 0 klaidų**. Nauji engine keliai: `SetOutCount`, `SetArmScene`, `RecallSnapshot` (timed morph), `Settings.morphView`, `State.armedScene`.

## 7.2 UI/semantikos pataisymai (2026-12-09) — ĮGYVENDINTA

Vartotojo sąrašas + screenshot `User/pataisyk1.png` (GRILLING 8 ratas):
1. **Smoothing tik X/Y morph** — one-pole glide'as taikomas morph žymekliui (`morphTargetX_/Y_`, `morphGlide_`), Out'ai skaičiuojami instant. Macro rankenėlė, A/B faderis, scenų krovimas ir recall **nutraukia glide'ą** (`cancelMorphGlide`: šuolis į taikinį + evaluate) ir laimi tą tick'ą. `FPD_Flush` irgi šoka į taikinį.
2. **Sutraukimas pašalintas** — Assignments/Morph sekcijos nebesutraukiamos; layout ergonominis baziniame dydyje.
3. **Proporcingas resize** — `content_` + vienodas `AffineTransform` scale; fiksuotas aspect constrainer'yje; letterbox kitokiam host santykiui.
4. **Min/Max slideriai pašalinti** iš Assignments; eilutė = A# + kreivės miniatiūra + „...“ + „x“. Legacy min/max lieka engine'e (serializacija nesikeičia, v3) ir taikomi toliau; `SetAssignment` iš UI jų nekeičia.
5. **Out → assignment points A1–A60** visur (UI combo, viršutinė juosta, FL `FPN_OutCtrl` vardai). „Outs“ eilutė pašalinta; spinbox viršutinėje juostoje su pavadinimu „Assignment points“.
6. **AB faderio skaitinis langelis pašalintas**; **Load A/B sulygiuoti** su faderio kraštais (8 .. W-8).
7. **Assignments stulpelis susiaurintas** (210 px bazėje), Morph/snapshot X/Y laukas padidintas (~510×202 bazėje).
8. **Knob/tema perdirbti** — `Theme.h`: lankas + rodyklė be burbulo, centruoti pavadinimai, „x“ kampe, plokšti mygtukai/slideriai; pasirinkto macro celės paryškinimas.
9. **CurveEditor per visą langą** — perkeltas iš AssignmentPanel į PluginEditor overlay (siaurame stulpelyje netilptų).

Unit testai: **288 patikros, 0 klaidų** (`testSmoothingAndStandby`, `testSmoothing3s` perrašyti ant X/Y glide'o; naujas `testRealtimeMacroFaderRecall`). Serializacija **nepakeista** (v3).

## 8. Rizikos ir atviri empiriniai klausimai

- **Oficialiai nebepalaikomas SDK** — priimta (Q1, GPL/nekomercinis); FL 2025 vis dar krauna native DLL.
- **Ankstyvas adopteris:** viešo community controller-generatoriaus precedento nerasta — empiriniai testai (6 skyrius) yra MVP vartai.
- `FPF_NoProcess` generatoriams nepatvirtintas → `Gen_Render Length=0` visada; jei testuose problemų — nuimam `FPF_NoProcess`.
- Smart-disable × tylus kanalas → `FPF_CantSmartDisable`; tikslus `NewTick` sustojimas idle kanale — testas.
- FL 2025 voice pitch pokytis → Pitch→note mapping tikrinti empiriškai.
- `NumOutCtrls=60` fiksuotas visam laikui (augti nebus įmanoma) — priimta R4-Q1 + R6. Ar FL 2026 priima 60 ir dinaminį atidengimą — empirinis testas.
- Patcher instrument slot auto note-routing — testas (2b).
- Slide notes bonus (`FinalLevels.Pitch`) — tik empirinis testas 2b, be pažado.
- **Nauji UX empiriniai klausimai (7.1):** ar FL 2026 gerbia `FPD_WindowMinMax` (border drag) ir `FHD_EditorResized` (gripperis); ar `FHD_ShowStandardParamMenu` rodo standartinį meniu channel rack instancijai; ar `/utf-8` + ASCII pašalina mojibake. Jei `FPD_WindowMinMax` neveiks — kampinis gripperis yra atsarginis plugin-driven kelias.
- **Nauji empiriniai klausimai (7.2):** ar JUCE `AffineTransform` scale korektiškai veikia FL native HWND'e (pelės hit-test, ComboBox/PopupMenu padėtys, repaint); ar letterbox paraštės priimtinos kitokio santykio FL langui; ar A1–A60 vardai matosi *Link to controller* sąraše (esami „Out N“ link'ai nutrūksta); ar smoothing glide'as jaučiasi tik ant X/Y, o macro/fader instant.
- **9 rato empiriniai klausimai (E6, 2026-12-22):** ar FL priima mūsų `setSize` + `FHD_EditorResized` aspect-snap'ui (jei ne — veikia fit-scale fallback'as, R12-Q3); ar `FPD_WindowMinMax` 700–2000 kvadratas gerbiamas; ar tema/logo/LED atitinka mockup'ą; ar `ValueBox`/`LedButton` gradientai nebrangūs FL repaint'e; freeze/note stack/Matrix instant/kamuoliukas FL'e; `.flp` v4 save/reload ir legacy → default. Letterbox klausimas (7.2) nebeaktualus — D10/E5 jį pašalino. Pilnas checklist — `README.md`.