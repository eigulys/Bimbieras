# Sesijos handoff — „Bimbieras“ (atnaujinta 2026-12-14)

**Tęsiame naujoje sesijoje.** Šis dokumentas — įžanga; visi sprendimai ir detalės žemiau nurodytuose failuose.

## 9 rato būsena (2026-12-14) — `PLAN.md` E0–E6

- **E0 baseline — ✅:** `build.bat` žalias; `BimbierasTests.exe` 288/0; baseline PNG užfiksuoti naujais vardais: `User/ui-check-r9-base-760.png`, `User/ui-check-r9-base-1140.png`.
- **E1 diagnostika — kodo dalis ✅, laukiama vartotojo FL eksperimentų.** `Source/Bridge/BimbierasPlugin.h` pridėti du compile-time toggle'ai (projekto default — abu `0`; patikrinta, kad variantas `1/1` kompiliuojasi). **Dėmesio: HEAD `794d52b` įkomituotas vartotojo vietinis `REASSERT=1` (pasiruošimas eksperimentui); `DEBUG_LOG` vis dar 0 — eksperimento (b) žingsniui perjunk į 1. `build\dist\Bimbieras_x64.dll` sukompiliuotas dar su 0/0 — prieš deploy būtinai perleisk `build.bat`. Po eksperimento, jei reassert fix nepaliekamas, grąžinti abu į 0:**
  - `BIMBIERAS_DEBUG_LOG` — CRT `fprintf` į `%TEMP%\bimbieras_log.txt`: `Dispatcher` ID/Index/Value, `ProcessParam` idx/val/RECFlags, `NewTick` out siuntimai (index, raw, float), `uiCommand` (type/a/b/out/curve/x/y/ptCount), `TriggerVoice` (handle/note/vel), `Voice_Release/Kill`.
  - `BIMBIERAS_REASSERT` — `NewTick` kas **250 ms** persiunčia `OnControllerChanged` visiems aktyviems Out'ams (nepriklausomai nuo pokyčio); `reassertTimer_` — mixing thread, be heap/lock.
- **E1 FL eksperimentų checklist'as (vartotojas; po kiekvieno žingsnio — `%TEMP%\bimbieras_log.txt` išsaugoti kopija):**
  1. Paruoštis: `BimbierasPlugin.h` toggle'ai → `DEBUG_LOG=1`, `REASSERT=0`; `build.bat`; `install-admin.bat`; FL instanciją pašalinti + įkelti iš naujo.
  2. (a) channel rack: link target knob → macro „Link to controller" → judinam macro → **target seka** (baseline OK).
  3. (b) rankiai pajudinti target knob'ą → judinti macro → target **nebejuda** (bug reprodukcija); log'e tuo tarpu matytis `NewTick send out=…` reikšmėms keičiantis → įrodo, kad plugin event'us siunčia, problema FL pusėje.
  4. (c) `REASSERT=1` → build → deploy → reload → pakartoti (b): jei target **vėl seka** po rankinio tweak'io → fix = palikti reassert kaip nuolatinę elgseną (be define; fiksuoti GRILLING/E1 rezultatu).
  5. (d) jei ne — po praradimo atidaryti link dialog → „Reset" (be projekto reload) → užfiksuoti, ar atkuria sekimą.
  6. (e) Patcher kontrolė: tas pats flow ten turi veikti (patvirtinti, kad skirtumas tik channel rack).
  7. Rezultatą (c/d/e + log'ų išvadas) įrašyti į HANDOFF/GRILLING → tada arba reassert fix, arba D12 fallback: dokumentuota FL riba + Patcher workaround (`README.md` + `HANDOFF.md`).
- **Sesija uždaryta 2026-12-14 laukiant vartotojo E1 FL eksperimento rezultatų.** Nauja sesija: FIRST paklausti/perskaityti eksperimento rezultatus (a–e punktai + `%TEMP%\bimbieras_log.txt` įžvalgos) → užfiksuoti E1 rezultatą (fix arba D12 fallback) → tik tada tęsti **E2** (engine + serializacija v4). Vartotojas žadėjo duomenis kitoje sesijoje.
- **E2–E6 — nepradėti.**

## TL;DR būsena (8 ratas)

- **Pagrindinės funkcijos vartotojo patvirtintos veikiančiomis** FL 2026 („funkciškai kol kas viskas atrodo gerai“). MVP + 2a–2d + 7 rato UX + **8 rato UI/semantikos pataisymai** įgyvendinti.
- **Unit testai žali: 288 patikros, 0 klaidų** (`build\BimbierasTests.exe`; buvo 260).
- **DLL šviežia:** `build\dist\Bimbieras_x64.dll` (Release x64), `build.bat` žalias.
- **GitHub:** `origin` = `https://github.com/eigulys/Bimbieras.git`, šaka `main`. **Kiekviena sesija pabaigoje commit'ina ir push'ina savo pakeitimus į `origin/main` kartu su handoff atnaujinimu** (žr. „Sesijos pabaiga“).
- **Šios sesijos pakeitimai (8 ratas, pagal vartotojo sąrašą + `User/pataisyk1.png`):**
  1. **Smoothing tik X/Y morph.** One-pole glide'as taikomas morph žymekliui (`Engine::morphTargetX_/Y_`, `morphGlide_`), Out'ai skaičiuojami **instant**. Macro rankenėlė, A/B faderis, scenų krovimas, recall ir nata **nutraukia glide'ą** (`cancelMorphGlide()` = šuolis į taikinį + evaluate) ir laimi tą tick'ą; `FPD_Flush` irgi šoka į taikinį. Standby fast path dabar `!work && !morphGlide_`.
  2. **Sekcijų sutraukimas pašalintas** (Assignments „−“/„+“ nebėra) — layout ergonominis, viskas telpa baziniame 760×600.
  3. **Proporcingas lango dydis.** Visas UI gyvena `PluginEditor::content_` komponente, išdėstytame baziniame dydyje (`layoutBase()`); `resized()` taiko **vienodą** `AffineTransform::scale(s).translated(ox, oy)` — panelės/šriftai/knob'ai scale'inasi kartu. Constrainer'is su `setFixedAspectRatio(760/600)`; min 700×553, max 2000×1579 (`FPD_WindowMinMax` irgi). Kitokio santykio host langas → **letterbox** (centruotas turinys, tamsios paraštės), ne ištempimas. JUCE transform palaiko pelės hit-test/koordinates ir clip (patikrinta JUCE 7.0.12 šaltinyje).
  4. **Min/max slideriai pašalinti** iš Assignments. Eilutė = **A# combo + kreivės miniatiūra + „...“ + „x“**. Miniatiūra piešia **efektyvią** perdavimo formą (kreivė per legacy min/max). Legacy failų min/max **lieka engine'e ir taikomi** (serializacija v3 nesikeičia); `SetAssignment` iš UI jų nekeičia (perima iš cached).
  5. **Out → assignment points A1–A60 visur**: UI combo, viršutinė juosta, FL `GetName(FPN_OutCtrl)` → „A%d“. **Esami FL link'ai į „Out N“ nutrūksta — juos reikia perkurti** (vartotojo sprendimas R8-Q1).
  6. **„Outs“ eilutė pašalinta**; spinbox viršutinėje juostoje su pavadinimu **„Assignment points“** + info „A1..N“.
  7. **AB faderio skaitinis langelis pašalintas** (`NoTextBox`); **„Load A“ / „Load B“ sulygiuoti** su faderio kraštais (8 .. W-8; slot label'ai tarp jų).
  8. **Assignments stulpelis 210 px** bazėje; Morph stulpelis ~526 px → snapshot X/Y laukas ~510×202 (buvo ~300×150).
  9. **Nauja plokščia tema `Source/UI/Theme.h`** (`LookAndFeel_V4` posūkis, `PluginEditor::theme_`): knob = **lankas + rodyklė** be thumb burbulo, linear slider = plona track + stačiakampis thumb, mygtukai/ComboBox/tickbox plokšti. Macro celė: knob centruotas, pavadinimas centruotas po juo, „x“ celės kampe, pasirinkto macro celė paryškinta (`MacroPanel::paint`).
  10. **CurveEditor perkeltas į PluginEditor overlay per visą langą** (siaurame Assignments stulpelyje netilptų); AssignmentPanel turi `setOnEditCurve(k)` callback.
- **Serializacija nepakeista (v3)** — jokių naujų migracijų; min/max laukai lieka dėl legacy failų.
- **Laukia vartotojo**: deploy (`install-admin.bat`, UAC) + **FL 2026 empiriniai testai** — sąrašas `GRILLING.md` 8 rate ir `README.md` checklist. Svarbiausi nežinomi: ar transform scale korektiškas FL native HWND'e (pelė, ComboBox/PopupMenu padėtys, repaint), letterbox priimtinumas, A1–A60 link'inimas, smoothing pojūtis.
- **Žinomas minor lag** (iš 7 rato): armed būsena GUI mirror'uje atsinaujina ≤33 ms (30 fps).

## Naujos sesijos pradžia

1. Perskaityk šio failo „9 rato būsena“ skiltį + `PLAN.md` (E0–E6 vykdymo planas) + `GRILLING.md` 8 ratą. **Pirmiausia — vartotojo E1 FL eksperimento rezultatai** (žr. aukščiau); be jų E1 nefiksuojamas, bet E2 galima tęsti susitarus.
2. Paklausk vartotojo FL 2026 testų rezultatų (arba jie bus pateikti iškart) → taisom, kas neveikia.
3. **SDK iš naujo netyrinėti** — faktai `SDK-RESEARCH*.md` + `FL-NATIVE-PLUGIN-MANUAL.md`.
4. Leidimų neklausinėti — tik sprendimų neaiškumai (vartotojo nurodymas).
5. Prieš bet kokį „veikia“ tvirtinimą: `build.bat` + `build\BimbierasTests.exe` (**288 patikros** turi būti žali).
6. **Sesijos pabaigoje — privalomas GitHub atnaujinimas** (commit + push `origin/main`) kartu su šio failo atnaujinimu; tvarka žemiau „Sesijos pabaiga“.

## Kas tai per projektas

**Bimbieras** — native FL Studio tylus controller **generatorius** (channel rack instrumentas / Patcher, ne mixer efektas): Macro rankenėlės → priskyrimai (laužtinė kreivė) → 60 internal controller assignment point (**A1–A60**, nuoseklus) → FL pusės link'ai į bet kuriuos taikinius. Snapshotai (**25**, Free/Matrix) + A/B scenos (Load A/B armed), natų triggeris, morph paviršius. Standby ~0% CPU. GPL v3, JUCE 7 tik GUI. Projekto aplankas „Žirnis“, DLL `Bimbieras_x64.dll`.

## Dokumentai (skaitymo tvarka)

1. `HANDOFF.md` — šis failas.
2. **`FL-NATIVE-PLUGIN-MANUAL.md`** — manualas kitiems FL native plugin projektams (toolchain, SDK faktai, spąstai, workflow).
3. `GRILLING.md` — visi sprendimai, **8 ratai**. Naujų scope klausimų tvarka: frontier ratai, `Taip` = priima rekomendaciją.
4. `ARCHITECTURE.md` — architektūra (§3.3 UI, §4 parametrai, §5 v3, §7.1/§7.2 UX, §8 rizikos).
5. `SDK-RESEARCH.md`, `SDK-RESEARCH-GENERATOR.md` — SDK faktai su citatomis.
6. `README.md` — build/diegimas/naudojimas (LT, atnaujintas 2026-12-09).
7. `PROJECT.md` — pradinė užduotis.

## Aplinka (svarbu naujai sesijai)

- Windows, shell **cmd.exe**. Projektas: `D:\Documents\AI projektai\Žirnis`.
- **Git repo veikia** (nuo 2026-12-09): `origin` = `https://github.com/eigulys/Bimbieras.git`, šaka `main` (track'ina `origin/main`). Pradinis commit `a00e842` (93 failai) ant GitHub „Initial commit“; remote LICENSE buvo MIT — vartotojo sprendimu perrašyta **GPL v3**. `.gitignore` neša `build/`, `dist/`, `.qwen/`, `User/ui-check-*.png`, `User/preview-*.png`; `User/pataisyk1.png` (sprendimų screenshot) track'inamas.
- Toolset'ai — `C:\Users\eigulys\Documents\AlchemyBridge\tools\`:
  - MSVC: `...\tools\MSVC\VC\Auxiliary\Build\vcvars64.bat` (14.44.35207).
  - CMake 4.4.5: `...\tools\cmake-4.4.5-windows-x86_64\bin\cmake.exe` (**nėra PATH'e**).
  - Ninja: **oficialus 1.13.2** `...\tools\ninja-official\v1.13.2\ninja.exe` (per `-DCMAKE_MAKE_PROGRAM`). Build'ui būtinas `chcp 65001` (žr. `build.bat`).
- Git PATH'e: `C:\Program Files\Git\cmd\git.exe`.
- **FL Studio 2026**: `C:\Program Files\Image-Line\FL Studio 2026`.
- **cmd spąstai**: `&&` grandinėje `%PATH%` išskleidžiamas PRIEŠ `vcvars`; `near`/`far` — Windows.h makrosai.
- **`dumpbin`** ne PATH'e — pilnas kelias `...\MSVC\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64\dumpbin.exe`.
- **MSVC `/utf-8`** CMakeLists (abiem target'am) — be jo ne ASCII UI eilutės mojibake'ina.
- **JUCE API spąstai (šios sesijos)**: `TextButton` neturi `setFont`/`setJustificationType` — šriftas per `LookAndFeel::getTextButtonFont`, tekstas centruotas pagal nutylėjimą.

## Komandos

Build (iš projekto šaknies): `build.bat` (= vcvars64 + `chcp 65001` + `cmake --build build`).
Testai: `build\BimbierasTests.exe` (arba `ctest --test-dir build`).
**UI peržiūra be FL** (dev-only): `build\BimbierasPreview.exe` → `User/ui-check-760.png`, `ui-check-1140.png`, `ui-check-900x500.png` (offscreen render su stub host; `Tests/UiPreview.cpp`). Naujas PNG visada rašyk **nauju failo vardu** — sesijos media cache gali grąžinti pasenusį vaizdą perrašytam failui.
Diegimas (**admin**): `install-admin.bat` (UAC) arba `cmake --build build --target install-fl` → `C:\Program Files\Image-Line\FL Studio 2026\Plugins\Fruity\Generators\Bimbieras\` (DLL + `Plugin.nfo`). Tada FL: Options → Manage plugins → Find plugins. **Po DLL pakeitimo FL reikia pašalinti ir iš naujo įkrauti instanciją (arba restartuoti FL).**
Git: `git status --short`, `git add -A`, `git commit -m "..."`, `git push` (šaka `main` track'ina `origin/main`; kredencialai jau saugomi GCM, `gh` CLI nėra).

## Sesijos pabaiga — privalomas GitHub atnaujinimas

Vartotojo nurodymas (2026-12-09): kita sesija turi žinoti apie GitHub ir **atnaujinti jį sesijos pabaigoje, kartu su handoff**. Tvarka:

1. `build.bat` + `build\BimbierasTests.exe` žali; jei keitei UI — `build\BimbierasPreview.exe` ir naujai pavadinto PNG peržiūra.
2. Atnaujink `HANDOFF.md` (būsena, pakeitimai, kas laukia vartotojo, komandos/spąstai) ir, jei keitėsi scope/sprendimai, `GRILLING.md` (naujas ratas) bei `README.md`/`ARCHITECTURE.md` atitinkamas vietas.
3. `git add -A` → peržiūrėk `git status --short` (jokio `build/`, `.qwen/`, `User/ui-check-*.png` — juos dengia `.gitignore`) → `git commit` → `git push`.
4. Jei push atmestas (remote pasistūmėjo): `git fetch origin` + `git rebase origin/main`, konfliktus spręsk projekto naudai, tada push. **Nenaudok force push.**
5. Patikrink `git status --short` tuščią ir `git log --oneline -2` prieš baigdamas sesiją.

## Kodo žemėlapis

- `Source/Bridge/BimbierasPlugin.*` — `TCPPFruityPlug` posūkis; `FPD_WindowMinMax` naudoja `PluginEditor::kMin*`/`kMax*`; `GetName(FPN_OutCtrl)` → **„A%d“**; `NewTick`→`OnControllerChanged`; `uiShowParamMenu`, `uiEditorResized`, `uiCommand`.
- `Source/Bridge/PluginParams.h` — indeksai; `outNumber(i)=i+1` (A1–A60).
- `Source/Engine/` — `Capacity.h` (10/12/25/60, `kMatrixSide=5`, `kMaxSmoothingMs=3000`); `StateTypes.h` (POD, `Settings.morphView`, `State.armedScene`); `Engine.*` — **X/Y cursor glide** (`morphTargetX_/Y_`, `morphGlide_`, `cancelMorphGlide`), instant Out recompute, SPSC ring, MPSC inputs, seqlock mirror, timed recall/note morph; `MorphSurface.*` (Delaunay + matrix); `Curve.*`.
- `Source/State/Persistence.*` — **v3 be pakeitimų** (min/max laukai lieka legacy failams).
- `Source/UI/` — **`Theme.h` (nauja plokščia tema)**; `PluginEditor` (**`content_` + vienodas scale**, `layoutBase()`, CurveEditor overlay, top bar); `MacroPanel` (lankas+rodyklė per temą, centruoti label'ai, „x“ kampe, celės highlight); `AssignmentPanel` (be collapse/min/max, **kreivės miniatiūra**, A# combo, `setOnEditCurve`); `OutPanel` (**viršutinė juosta, „Assignment points“**); `MorphPanel` (NoTextBox, sulygiuoti Load A/B); `SnapshotPanel` (Free/Matrix, Delete dešinėje); `NotesPanel`; `CurveEditor`; `MenuSlider.h` (RMB).
- `Tests/EngineTests.cpp` — **288 patikros**; `setupSquareSurface` helper; `testSmoothingAndStandby`/`testSmoothing3s` ant X/Y glide'o; **`testRealtimeMacroFaderRecall`** (macro/fader instant + glide perėmimas).
- `SDK/`, `CMakeLists.txt` (`/utf-8`), `cmake/Deploy.cmake`.

## Bendravimas

Vartotojas rašo lietuviškai — atsakyti lietuviškai (kodas/identifikatoriai angliškai). Sprendimų procesas: GRILLING frontier ratai; faktus renku pats, sprendimus priima vartotojas. **Nurodymas: „neklausinėk leidimų, klausk tik su sprendimais susijusių neaiškumų“** — taikyti ir toliau. **Nurodymas (2026-12-09): sesijos pabaigoje atnaujinti GitHub (`origin/main`) kartu su handoff** — tvarka „Sesijos pabaiga“. GUI dizaino tolesnis šlifavimas — pagal vartotojo empirinius pastebėjimus FL'e.
