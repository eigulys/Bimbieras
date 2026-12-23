# Sesijos handoff — „Bimbieras“ (atnaujinta 2026-12-23)

**Tęsiame naujoje sesijoje.** Šis dokumentas — įžanga; visi sprendimai ir detalės žemiau nurodytuose failuose.

## 9 rato būsena (2026-12-14) — `PLAN.md` E0–E6

- **E0 baseline — ✅:** `build.bat` žalias; `BimbierasTests.exe` 288/0; baseline PNG užfiksuoti naujais vardais: `User/ui-check-r9-base-760.png`, `User/ui-check-r9-base-1140.png`.
- **E1 diagnostika — ✅ UŽDARYTA 2026-12-15 su D12 fallback (dokumentuota FL riba).** `Source/Bridge/BimbierasPlugin.h` toggle'ai `BIMBIERAS_DEBUG_LOG` ir `BIMBIERAS_REASSERT` **grąžinti į 0**; `README.md` pridėta skiltis „Žinoma FL riba: channel rack „Link to controller" override", `PLAN.md` E1 skiltyje užfiksuotas rezultatas. **2026-12-23 (#8): `BIMBIERAS_REASSERT` kodas ištrintas** (persiuntimo kilpa + `reassertTimer_` + toggle), `BIMBIERAS_DEBUG_LOG`/`BIM_LOG` palikti (default 0).
  - `BIMBIERAS_DEBUG_LOG` — CRT `fprintf` į `%TEMP%\bimbieras_log.txt`: `Dispatcher` ID/Index/Value, `ProcessParam` idx/val/RECFlags, `NewTick` out siuntimai (index, raw, float), `uiCommand` (type/a/b/out/curve/x/y/ptCount), `TriggerVoice` (handle/note/vel), `Voice_Release/Kill`.
  - ~~`BIMBIERAS_REASSERT`~~ — buvusi eksperimentinė `NewTick` kilpa, kas **250 ms** persiunčianti `OnControllerChanged` visiems aktyviems Out'ams; **pašalinta #8 metu** (E1 išvada nepasikeitė — žr. `PLAN.md` E1 rezultatas).
- **E1 FL eksperimentų rezultatas (vartotojas, 2026-12-15, build'as su `REASSERT=1`):**
  - **Channel rack:** po rankinio target knob'ą pajudinus, macro toliau **neregistruoja** target'o, nors `OnControllerChanged` persiunčiamas kas 250 ms; link'as „Assignment to controller" lange vis dar rodomas; **nieko nekeitus paspaudus „Apply" ryšys atsistato**.
  - **Patcher:** tas pats build'as veikia — pajudinus target knob'ą jis per ≤250 ms nušoka atgal į macro padėtį.
  - **Išvada:** įskiepio siuntimo kelias tvarkingas (įrodo Patcher), griūva FL channel rack link manageriaus vidinė „manual override" būsena. SDK neturi API link'ui perarmuoti (tik `FHD_KillIntCtrl`), todėl fix'o plugin'e nėra. `DEBUG_LOG` (b) žingsnis neatliktas — jis nebeduoda naujos informacijos.
- **E2 — ✅ ĮGYVENDINTA 2026-12-15** (engine + serializacija v4; `build.bat` žalias, `BimbierasTests.exe` **1669 patikros / 0 klaidų**, `BimbierasPreview.exe` renderinasi be klaidų — PNG `User/ui-check-r9-e2-760.png`, `-1140`). Kas padaryta:
  - `Capacity.h`: `kInitialOuts = 12` (D13), `kInitialMacros` **pašalintas**, nauja `kMaxNoteStack = 128`, `kNoteRingSize = 64`.
  - `StateTypes.h`: `Assignment` be `min`/`max`, su `bool active` (D6); `Settings` + `autoMorphOn/autoSpeed/autoInertia/autoSpin` (D9); `CmdType`: `AddMacro`/`RemoveMacro`/`AddAssignment`/`RemoveAssignment` **pašalinti**, vietoj jų `SetMacroActive` (a=slot, x=0/1) ir `SetAssignActive` (a=macro, b=row, x=0/1).
  - `makeDefaultState()`: `macroActive = 0b11`, visiems 10 macro `assignCount = 12` su `out = k` (A1…A12) ir `active = false`, `outActive = A1..A12`.
  - `Engine::recompute()`: aktyvus Out be maitinimo ** freezes** (laiko paskutinę reikšmę, nesiunčia — D3); neaktyvūs Out → 0; indėlis = `applyCurve(...)` be min/max.
  - `applyCommand`: `SetOutCount`/`RemoveOut` orphan rows (LED off + `out = 0`, kreivė lieka); `SetSettings` nauji clamp'ai (speed 0.05–2, inertia 0–1, spin −180…180) ir **be** `evaluateSurface()` peržiūros keitimui (D5); `AddSnapshot`/`RemoveSnapshot`/`SetSnapshotPos` vertina tik `morphView == 0`; `RecallSnapshot` Matrix'e = **instant**; `SetCurvePoints` galiniai X fiksuotas (0/1), **Y laisvas** (D7).
  - Note stack (D4): `noteOnRing_` (MPSC, be heap/lock) vietoj last-note-wins `noteEvent_`, `noteOffMask_[2]`, `noteStack_[128]`; note-off pašalina viršutinę natą → retrigger naujausios likusios su **jos** velocity laiku; tuščias stekas → laikoma pozicija. Bridge: `voiceNote_[kVoiceSlots]`, `Voice_Release`/`Voice_Kill` → `engine_.releaseNote(note)`.
  - Autonomous ball (D9): `tickAutoBall(dt)` — tiesus judėjimas, atsimušimas į [0,1], `autoSpin` pasuka kryptį po atsimušimo, `autoInertia` glodina (k = 1−exp(−dt/(inertia·0.3))), rankinis X/Y drag perpozicionuoja kamuoliuką; Matrix režime juda tik žymeklis.
  - `Persistence`: **v4** (`kStateVersion = 4`) — `active` property eilutėse, `min`/`max` išmesti, settings auto laukai; **v1–v3 → `treeToState` grąžina false → default būsena** (D6).
  - Bridge: `GetName(FPN_Param)` rodo visus 10 macro vardus (jokio mask filtraus), `macroMaskMirror_` pašalintas; `uiCommand` nebebestebi `FHD_NamesChanged` macro pokyčiams.
  - **Dalį E4 jau padaryta kartu su E2 (kad DLL kompiliuotųsi):** `MacroPanel` — 10 rankenėlių visada, be „+"/„x", LED kampuje → `SetMacroActive`, neaktyvus macro paryškintas alpha bet drag'insamas; `AssignmentPanel` — 12 fiksuotų eilučių, LED → `SetAssignActive`, miniatiūra be min/max. **Likutinis E4/E5 darbas:** LED grafika (lampa vietoj „I" teksto), `ValueBox` (NotesPanel Time/Min/Max, MorphPanel Speed/Inertia/Spin + Auto LED), SnapshotPanel Matrix click/žymeklio slėpimas, tema/logo/layout 760×760 + aspect-snap.
- **E3 — ✅ ĮGYVENDINTA 2026-12-21** (curve editor galiniai taškai + globalūs presetai; `build.bat` žalias, `BimbierasTests.exe` **1814 patikros / 0 klaidų** (buvo 1669), preview PNG `User/ui-check-r9-curve-760.png` + `User/ui-check-r9-curve-save-760.png`). Kas padaryta:
  - `CurveEditor`: galinių taškų **Y drag** (`mouseDown`/`mouseDrag` leisk `idx==0`/`count_-1`, X fiksuojamas 0/1 po grid snap'o → snap'inasi tik Y), double-click galinių **netrina**, insert'as tik tarp galų (D7).
  - Nauja `Source/UI/CurvePresets.h/.cpp`: globalus bankas `%APPDATA%\Bimbieras\curve_presets.bin` (≤99, ValueTree `"CurvePresets"` → `"P" {name,n,pts}`), **failas turi „BRPS" magic + dydžio antraštę** (svetimas/sugadintas failas atmetamas — `ValueTree::readFromStream` be antraštės iš pirmo compressed int'o allokuotų dešimtis MB), įrašas per `File::replaceWithData`; `load()` nesėkmė **neištrina** atmintyje turimo banko; įrašas su tuščiu vardu arba `n < 2` praleidžiamas **prieš** taškų masylo indeksavimą (kitaip `pts[n-1]` su `n=0` rašytų už masylo ribos).
  - `CurveEditor` antra apačios eilutė: ComboBox „Presets" + **Save / Apply / Del**; vardo įvedimas **inline TextEditor** toje pačioje eilutėje (Enter/„Save" commit, Esc/„Cancel" — R10-Q3, nuokrypis nuo `PLAN.md` AlertWindow); pilnas bankas + naujas vardas → `AlertWindow::showMessageBoxAsync`, nieko neperrašoma; R10-Q1 (vardas perrašomas), R10-Q2 (delete be patvirtinimo).
  - `CMakeLists.txt`: `CurvePresets.cpp` pridėtas prie `BIMBIERAS_SOURCES` (DLL + Preview) **ir** `BimbierasTests` (naujas `testCurvePresetBank`). Dev hook'ai: `PluginEditor::showCurveEditorForPreview(macro,row,saveRow)` + `CurveEditor::showPresetSaveRow()` (tik PNG'ui).
- **E4 — ✅ ĮGYVENDINTA 2026-12-22** (panelių perdirbimas: LED, fiksuotos eilutės, ValueBox, note trigger kairėje, auto strip; `build.bat` žalias, `BimbierasTests.exe` **1814 patikros / 0 klaidų** — UI-only, testų skaičius nekito, preview PNG `User/ui-check-r9-panels-760.png` + `User/ui-check-r9-panels-matrix-760.png`). Kas padaryta:
  - Nauja `Source/UI/ValueBox.h/.cpp` — drag/type skaitinis laukas (`SettableTooltipClient`): `mouseDrag` (sens vienetų/px, Shift ×0.1), `mouseDoubleClick` → inline `TextEditor` (Enter/focus-loss commit, Esc cancel), pritemdymas per `enablementChanged` (**ne** `setEnabled` override — `Component::setEnabled` nėra virtual), `isBusy()` apsaugo nuo mirror persirašymo tempo metu.
  - Nauja `Source/UI/LedButton.h` (header-only, kaip `MenuSlider.h`) — `juce::Button` lemputė (ON užpildytas skritulys / OFF tamsus lizdas) vietoj „I" teksto; spalvos per LookAndFeel `OnColourId`/`OffColourId` (`Theme` dabar žalia/pilka, **E5 perdažys orange + glow**). MacroPanel/AssignmentPanel LED → `LedButton`.
  - `AssignmentPanel` — „..." mygtukas **pašalintas**, miniatiūra (`sparkRect`) dabar **click → `onEditCurve_(k)`** per `mouseDown` (D/Next 3).
  - `NotesPanel` — slideriai **pašalinti**, Time/Min/Max per `ValueBox`; `MorphPanel` — „Auto" `LedButton` + 3 `ValueBox` (Speed/Inertia/Spin) → `uiSetSettings` auto laukai (D9).
  - `SnapshotPanel` — Matrix režime morph žymeklis **paslėptas** (`paint`), `mouseDown` tik renka langelį (click → `RecallSnapshot`, engine instant, D5), `mouseDrag` nedaro nieko.
  - `PluginEditor::layoutBase` — note trigger perkeltas į kairę po Assignments (210×132), MorphPanel 96 px auto strip'ui, SnapPanel dešinėje. **Nuokrypis (R11-Q2):** E4 minimaliai keičia layoutBase; E5 perrašys 760×760 + aspect-snap. `CMakeLists.txt` — `ValueBox.cpp` pridėtas.
- **E5 — ✅ ĮGYVENDINTA 2026-12-22** (FL metal/orange tema, SVG logo, layout 760×760, aspect-snap resize; `build.bat` žalias, `BimbierasTests.exe` **1814 patikros / 0 klaidų** — UI-only, preview PNG `User/ui-check-r9-final-760.png`, `-final-1140.png`, `-e5-snap-900x500.png` (užklausta 900×500 → **gauta 700×900**, be paraščių) + `User/ui-check-r9-e5-panels-760.png`, `-panels-matrix-760.png`, `-curve-760.png`, `-curve-save-760.png`). Kas padaryta:
  - `Theme.h` **perrašytas**: `palette` (window `#23262b`, panelių gradientas `#474d58`→`#373b44`, well `#2a2d33`, akcentas `#f58223`, metal `#e8e8e8`/`#a9aeb6`/`#6f747c`, ring `#15171a`) + `fillPanel()` / `fillWell()` helperiai, kuriuos dabar naudoja visi paneliai. Knob = 11 tick'ų per 288°, orange reikšmės lankas, juodas žiedas, metalinis radial gradient kūnas, orange rodyklė; linear slider = įdubusi vaga + orange fill + metal thumb; ComboBox/TickBox/TextButton/ValueBox plokšti tamsūs; LED ON = orange + glow. **Visos žalios spalvos išnaikintos visame `Source/UI`** (grep patikra).
  - **Rastas 8 rato bug'as:** `drawRotarySlider` rodyklė buvo skaičiuojama `toAngle − π/2`, nors JUCE kampai jau yra ekrano koordinačių sistemoje → rodyklė rodė 90° nuo lanko. Pataisyta.
  - `LedButton` ON = radial glow + karšta šerdis, OFF = tamsus lizdas (spalvos vis dar per LookAndFeel ColourId).
  - **Logo (D11):** `Source/Assets/bimbieras.svg` (geometrija 2428×877, aspect 2,77, tik oranžiniai fill'ai, skaidrus fonas) įterptas į DLL ir **rasterizuojamas vieną kartą** (640 px) → `LogoBox` `(10,4,170,36)` su `RectanglePlacement::centred`; `title_` „BIMBIERAS" pašalintas; `outPanel_` `(190,8,250,24)`.
  - **Konstantos:** 760×760 bazė, min 700×700, max 2000×2000, constrainer aspect 1.0 (`FPD_WindowMinMax` seka automatiškai).
  - **layoutBase galutiniai skaičiai** pagal planą (assign `8,148,210,466` pitch 35, miniatiūra 20 px; notes `8,620,210,132`; morph `226,148,526,96`; snap `226,250,526,502`), smoothing perkeltas į `448/546` (plano `W−352` buvo ant outPanel).
  - **Aspect-snap `resized()`** (D10, R12-Q4): off-aspect → **laikomas aukštis**, plotis = `round(H*aspect)` (clamped), `setSize` + `uiEditorResized()`; guard'as `snappedFrom_` (vienas correction vienam host dydžiui) + fit-scale fallback, kad host'as negalėtų sukelti resize kovos ir niekas nebūtų iškirpta. Letterbox nebėra. Preview: 900×500 → **700×700** (`User/ui-check-r9-e5-snap-900x500.png`).
  - `MorphPanel::resized` auto strip'as dabar dalija panelės plotį dinamiškai; `Tests/UiPreview.cpp` shot'ai perkelti į naujus vardus/dydžius.
  - `CMakeLists.txt`: **`juce_add_binary_data` neveikia šitame projekte** — `juceaide` meta „Unhandled exception" dėl ne ASCII kelio („Žirnis"); vietoj to binary data generuojamas CMake (`file(READ ... HEX)` → `build/generated/BimbierasAssets.{h,cpp}`, `copy_if_different` + `CMAKE_CONFIGURE_DEPENDS`).
- **E6 — 🔄 VYKDOMA 2026-12-22** (integracija + dokumentai; laukia vartotojo FL 2026 checklist). Kas padaryta:
  - `build.bat` žalias (kode pakeitimų nebuvo — ninja „no work to do"), `BimbierasTests.exe` **1814 patikrų / 0 klaidų**, `BimbierasPreview.exe` peržiūrėtas naujais vardais: `User/ui-check-r9-e6-760.png`, `User/ui-check-r9-e6-snap-700.png` (900×500 užklausa → **700×700**, be paraščių), `User/ui-check-r9-e6-matrix-760.png` (Matrix be žymeklio, auto strip).
  - **Deploy patvirtintas šviežias be UAC:** FL'e įdiegtas DLL **binariškai identiškas** `build\dist\Bimbieras_x64.dll` (`fc /b` — no differences; abu 2026-12-22 20:18, 2 234 368 B) → `install-admin.bat` nereikalingas. Jei FL buvo atidarytas prieš DLL pakeitimą — instanciją pašalinti ir įkelti iš naujo arba restartuoti FL.
  - Dokumentai sinchronizuoti su E2–E5: `README.md` (1814 patikrų, preview vardai, **miniatiūros click** vietoj „...“, **aspect-snap** vietoj letterbox, **Auto morph** + **ValueBox** naudojimo aprašymai, Matrix žymeklis paslėptas, **E6 checklist** perrašytas pagal `PLAN.md` E6 + 8 rato likučius), `ARCHITECTURE.md` (statusas E0–E5, §3.3 E5 layout/LED/ValueBox/auto strip, pasenusi „plokščia tamsi tema“ pašalinta, §8 + 9 rato empiriniai klausimai), `HANDOFF.md`.
  - **Laukia vartotojo:** FL 2026 empiriniai testai — `README.md` „Checklist“ (tas pats kaip `PLAN.md` E6 žingsnis 2): tema/logo pagal mockup, aspect-snap FL'e (`setSize` + `FHD_EditorResized`, `FPD_WindowMinMax` kvadratas), LED/freeze, note stack, Matrix instant + perjungimas be šuolio, kreivės galai/presetai/z-order, kamuoliukas + CPU, ValueBox drag/type, .flp v4 + legacy → default, repaint kaina; 8 rato likučiai: RMB meniu, A1–A60 link'inimas, smoothing pojūtis, HiDPI/mojibake. **E1 link eksperimentų kartoti nereikia** (uždaryta 2026-12-15, D12 fallback).
  - Po rezultatų: smulkūs fix'ai arba ribų fiksavimas → galutinis E6 commit + push `origin/main` (tvarka „Sesijos pabaiga").
- **ISSUE_PLAN #8 — ✅ ĮGYVENDINTA 2026-12-23 (laukia vartotojo FL 2026 patikros).** `build.bat` žalias, `BimbierasTests.exe` **1865 patikrų / 0 klaidų** (buvo 1814), UI nepaliestas (preview nereikalingas). Kas padaryta:
  - **Emisijos sutartis:** `Source/Engine/Capacity.h` + `kOutNoBaseline`; `Engine::resetOutBaselines()` iš `init()` ir iš `.flp` `pendingFull_` perėmimo; `recompute()` — out'as, **pirmą kartą įgijęs maitinimą** (eilutės/macro įjungimas, out'ų aktyvavimas, įjungimas po freeze, įkeltas `.flp`), reikšmę perima **tyliai**, todėl `OnControllerChanged` kyla **tik iš realaus outo pokyčio**. Anksčiau `init()` dėjo `lastSent_[i] = -1 // force a first send` → pirmas įjungimas iškart siuntė absoliučią reikšmę = issue šuolis.
  - **Priimta išimtis (R13-Q1):** out'as, kuris **jau** turi baseline'ą, įjungus antrą šaltinį arba pakeitus kreivę, toliau siunčia iškart (kitaip eilutė atrodytų neaktyvi).
  - **Bridge:** ištrintas `BIMBIERAS_REASSERT` blokas/`reassertTimer_`/toggle'as; `BIMBIERAS_DEBUG_LOG` ir `FHD_KillIntCtrl` lieka.
  - **Nepasikeitė:** `outVals_`/seqlock mirror visada atnaujinami (GUI rodo variklį), D3 freeze, real-time keliai, standby fast path, **serializacija `kStateVersion = 4`** (#8 — tik transientinė būsena; v5 bump'as priklauso #4).
  - **Ribą fiksuoja** `README.md` „Emisijos taisyklė (#8)“: FL SDK neturi taikinio reikšmės užklausos, todėl tikras „offset nuo esamos“ neįmanomas — pirmas judesys po prijungimo atneša absoliučią reikšmę.
- **Darbo medis prieš šią sesiją (2026-12-23, #9):** `Source/UI/PluginEditor.{cpp,h}` (Option 3 — fit-scale-only host resize) + `README.md` skiltis „Žinoma FL riba: lango resize“ + `ISSUE_PLAN.md` + `User/2026-12-22_20-52.png` **buvo nekomituoti** — #8 sesijoje užfiksuoti **atskiru commit'u**, kad istorija liktų aiški.
- **Laukia toliau (`ISSUE_PLAN.md` tvarka):** #8 FL patikra → engine batch **#2 + #3** → **#7** → **#4** (ten pat v5 bump'as) → **#5** → **#6** → **#1** quick scale fix (Theme.h, parallel-safe).
- **Sesija uždaryta 2026-12-22 po E6 dalies** (dokumentų commit `b26d39d`). **Vartotojo sprendimas: FL 2026 testus atlieka kitoje sesijoje** ir praneš checklist rezultatus; deploy/docs šiame etape jau patikrinti. Kita sesija: priimk rezultatus → fix'ai/ribos → galutinis E6 commit + push.

## TL;DR būsena (8 ratas)

**Pastaba (9 ratas, E2 2026-12-15):** žemiau esąs 8 rato sąrašas — istorija. E2 jį dalinai perrašė: 4 punktas nebegalioja (`min`/`max` **pašalinti** iš engine + state, serializacija **v4**, legacy failai → default), Macro/Assignment „+"/„x" mygtukai pakeisti LED aktyvatoriais (D2). Aktualu — „9 rato būsena" viršuje.

- **Pagrindinės funkcijos vartotojo patvirtintos veikiančiomis** FL 2026 („funkciškai kol kas viskas atrodo gerai“). MVP + 2a–2d + 7 rato UX + **8 rato UI/semantikos pataisymai** įgyvendinti.
- **Unit testai žali: 1865 patikrų, 0 klaidų** (`build\BimbierasTests.exe`; prieš 9 ratą — 288, po E2 — 1669, E3 — 1814, #8 — 1865).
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
- **Serializacija: v4** (nuo E2) — `min`/`max` išmesti, eilučių LED (`active`), auto cursor laukai; **v1–v3 failai nekraunami** (grąžinami į default, D6).
- **Laukia vartotojo (E6)**: **FL 2026 empiriniai testai** — `README.md` „Checklist“ (= `PLAN.md` E6 žingsnis 2). Deploy **jau šviežias** (2026-12-22 patikrinta `fc /b`: FL'e DLL == HEAD build; `install-admin.bat` nereikalingas). Svarbiausia po E5: ar FL priima **aspect-snap** (mūsų `setSize` + `FHD_EditorResized`, jokių tuščių zonų), ar `FPD_WindowMinMax` 700–2000 kvadratas gerbiamas, ar tema/knob'ai/LED/logo atitinka mockup'ą; anksčiau likę: transform scale pelės/popup'ų korektiškumas, A1–A60 link'inimas, smoothing pojūtis.
- **Žinomas minor lag** (iš 7 rato): armed būsena GUI mirror'uje atsinaujina ≤33 ms (30 fps).

## Naujos sesijos pradžia

1. Perskaityk šio failo „9 rato būsena“ skiltį + `PLAN.md` (E0–E6 vykdymo planas) + `GRILLING.md` 9 ratą (E3/E4/E5 rezultatai + R10/R11/R12) ir **#8 emisijos sutartį** (`GRILLING.md` „ISSUE_PLAN vykdymas — #8“). **E0–E5 padaryti, E6 vykdomas** (build/testai/preview + deploy patikra + dokumentai ✅, commit `b26d39d`; vartotojas FL 2026 checklist rezultatus praneš **kitoje sesijoje** — 2026-12-22 sprendimas; priimk juos, tada fix'ai/ribos + galutinis commit/push). **`ISSUE_PLAN.md` vykdymas:** #9 resize **uždarytas** (Option 3 fit-scale, kode nekomituotas iki 2026-12-23 sesijos), #8 emisija **įgyvendinta** (lausia FL patikros), toliau pagal planą: #2+#3 → #7 → #4 (v5 bump) → #5 → #6 → #1.
2. E6 metu reikės vartotojo FL 2026 testų (`README.md` „Checklist“ = `PLAN.md` E6 checklist). Deploy jau šviežias; jei FL buvo atidarytas prieš DLL pakeitimą — restartuoti FL arba perkrauti instanciją.
3. **SDK iš naujo netyrinėti** — faktai `SDK-RESEARCH*.md` + `FL-NATIVE-PLUGIN-MANUAL.md`.
4. Leidimų neklausinėti — tik sprendimų neaiškumai (vartotojo nurodymas).
5. Prieš bet kokį „veikia“ tvirtinimą: `build.bat` + `build\BimbierasTests.exe` (**1865 patikrų** turi būti žali).
6. **Sesijos pabaigoje — privalomas GitHub atnaujinimas** (commit + push `origin/main`) kartu su šio failo atnaujinimu; tvarka žemiau „Sesijos pabaiga“.

## Kas tai per projektas

**Bimbieras** — native FL Studio tylus controller **generatorius** (channel rack instrumentas / Patcher, ne mixer efektas): Macro rankenėlės → priskyrimai (laužtinė kreivė) → 60 internal controller assignment point (**A1–A60**, nuoseklus) → FL pusės link'ai į bet kuriuos taikinius. Snapshotai (**25**, Free/Matrix) + A/B scenos (Load A/B armed), natų triggeris, morph paviršius. Standby ~0% CPU. GPL v3, JUCE 7 tik GUI. Projekto aplankas „Žirnis“, DLL `Bimbieras_x64.dll`.

## Dokumentai (skaitymo tvarka)

1. `HANDOFF.md` — šis failas.
2. **`FL-NATIVE-PLUGIN-MANUAL.md`** — manualas kitiems FL native plugin projektams (toolchain, SDK faktai, spąstai, workflow).
3. `GRILLING.md` — visi sprendimai, **9 ratai** (9 rate = `PLAN.md` D1–D13 + E1/E2 rezultatai). Naujų scope klausimų tvarka: frontier ratai, `Taip` = priima rekomendaciją.
4. `ARCHITECTURE.md` — architektūra (§3.3 UI, §4 parametrai, §5 v4, §7.1/§7.2 UX, §8 rizikos).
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
- **`juceaide` (ir `juce_add_binary_data`) neveikia šitame kelyje** — JUCE įrankio generavimas meta „Unhandled exception", jei kelias turi ne ASCII raidžių („Žirnis"); su ASCII keliu tas pats failas generuojasi. Binary data todėl generuojamas CMake (`build/generated/BimbierasAssets.{h,cpp}`).
- **`dumpbin`** ne PATH'e — pilnas kelias `...\MSVC\VC\Tools\MSVC\14.44.35207\bin\Hostx64\x64\dumpbin.exe`.
- **MSVC `/utf-8`** CMakeLists (abiem target'am) — be jo ne ASCII UI eilutės mojibake'ina.
- **JUCE API spąstai (šios sesijos)**: `TextButton` neturi `setFont`/`setJustificationType` — šriftas per `LookAndFeel::getTextButtonFont`, tekstas centruotas pagal nutylėjimą.

## Komandos

Build (iš projekto šaknies): `build.bat` (= vcvars64 + `chcp 65001` + `cmake --build build`).
Testai: `build\BimbierasTests.exe` (arba `ctest --test-dir build`).
**UI peržiūra be FL** (dev-only): `build\BimbierasPreview.exe` → `User/ui-check-r9-final-760.png`, `-final-1140.png`, `-e5-snap-900x500.png` (offscreen render su stub host; `Tests/UiPreview.cpp`). Naujas PNG visada rašyk **nauju failo vardu** — sesijos media cache gali grąžinti pasenusį vaizdą perrašytam failui.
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

- `Source/Bridge/BimbierasPlugin.*` — `TCPPFruityPlug` posūkis; `FPD_WindowMinMax` naudoja `PluginEditor::kMin*`/`kMax*`; `GetName(FPN_OutCtrl)` → **„A%d“**, `GetName(FPN_Param)` → visi 10 macro vardai (D2); `NewTick`→`OnControllerChanged` **tik iš `takeOutChangedMask()`** (#8 emisijos sutartis — jokių periodinių persiuntimų); `voiceNote_[kVoiceSlots]` → `engine_.releaseNote()` per `Voice_Release/Kill` (D4); `uiShowParamMenu`, `uiEditorResized`, `uiCommand`; diagnostikos toggle'as `BIMBIERAS_DEBUG_LOG` (0; `BIMBIERAS_REASSERT` **ištrintas #8**).
- `Source/Bridge/PluginParams.h` — indeksai; `outNumber(i)=i+1` (A1–A60).
- `Source/Engine/` — `Capacity.h` (10/12/25/60, `kMatrixSide=5`, `kMaxSmoothingMs=3000`, `kMaxNoteStack=128`, `kNoteRingSize=64`, `kInitialOuts=12`); `StateTypes.h` (POD, `Assignment{out,curve,pointCount,active,points}` be min/max, `Settings.morphView` + auto laukai, `State.armedScene`); `Engine.*` — **X/Y cursor glide** (`morphTargetX_/Y_`, `morphGlide_`, `cancelMorphGlide`), **autonomous ball** (`tickAutoBall`, `ballX_/Y_/DirX_/DirY_`, D9), **note stack** (`noteStack_`, `noteOnRing_`, `noteOffMask_[2]`, `startNoteMorph`, D4), Out recompute su **freeze** (D3), SPSC command ring, MPSC inputs, seqlock mirror, timed/instant recall; `MorphSurface.*` (Delaunay + matrix); `Curve.*`.
- `Source/State/Persistence.*` — **v4**: eilučių `active`, be `min`/`max`, settings auto laukai; `treeToState` leidžia **tik version == 4** (kita → false → default).
- `Source/UI/` — **`Theme.h` (E5: FL metal/orange tema — `palette` (window, panel gradient, well, accent `#f58223`, metal), `fillPanel()`, `fillWell()`; knob = 11 tickai + orange lankas + juodas žiedas + metal kūnas + orange rodyklė; linear slider = vaga + metal thumb; LED `OnColourId`/`OffColourId`)**; `PluginEditor` (**`content_` + vienodas scale + `resized()` aspect-snap be letterbox**, `layoutBase()` 760×760, `LogoBox` su rasterizuotu SVG viršutinėje juostoje, CurveEditor overlay); `Assets/bimbieras.svg` (E5 logo šaltinis → CMake binary data `build/generated/BimbierasAssets.*`); `MacroPanel` (10 rankenėlių visada, `LedButton` aktyvatorius `SetMacroActive`, be pridėjimo/šalinimo mygtukų, neaktyvus pilkas bet tempiamas); `AssignmentPanel` (12 fiksuotų eilučių, pitch 35, `LedButton` `SetAssignActive`, miniatiūros click atveria kreivės redaktorių); `OutPanel` (viršutinė juosta „Assignment points", `(190,8,250,24)`); `MorphPanel` (NoTextBox, sulygiuoti Load A/B, „Auto" `LedButton` + Speed/Inertia/Spin `ValueBox`, auto juosta dalijasi panelės plotį); `SnapshotPanel` (Free/Matrix, Delete dešinėje; Matrix — žymeklis paslėptas, click = instant recall); `NotesPanel` (be sliderių — Time/Min/Max `ValueBox`); `CurveEditor` (galinių taškų Y drag + presetų eilutė ComboBox/Save/Apply/Del su inline vardo lauku); `CurvePresets.h/.cpp` (globalus bankas `%APPDATA%\Bimbieras\curve_presets.bin`, „BRPS" magic + dydžio antraštė, ≤99); `ValueBox.h/.cpp` (drag/type skaitinis laukas, `SettableTooltipClient`, inline `TextEditor`); `LedButton.h` (E4: header-only lemputė; E5: orange + glow); `MenuSlider.h` (RMB).
- `Tests/EngineTests.cpp` — **1865 patikrų**; helperiai `bindRow` / `setMacroActive` / `setSettings` / `setupSquareSurface` / `drainMask` (kaukė nusalinama **prie** veiksmo); nauji: `testFreezeSemantics` (D3), `testEmissionContract` (**#8**: init/įjungimas/`.flp` load → kaukė tuščia, realus pokytis → bitas + `outSdkValue`, antras šaltinis aktyviam out'ui → siunčia, `SetOutCount` → jokių 0-siuntimų), `testNoteStack` (D4), `testMatrixInstantRecall` + `testMatrixView` be šuolio (D5), `testAutoBall` (D9), `testInvertedCurve`/`testCurvePoints` endpoint Y (D7), `testLegacyVersionsRefused` (v4 → default), `testCurvePresetBank` (E3/D8/R10: roundtrip, galų X weld, perrašymas, 99 cap, delete, corrupt failas); `testSmoothingAndStandby`/`testSmoothing3s` ant X/Y glide'o; `testRealtimeMacroFaderRecall`.
- `SDK/`, `CMakeLists.txt` (`/utf-8`), `cmake/Deploy.cmake`.

## Bendravimas

Vartotojas rašo lietuviškai — atsakyti lietuviškai (kodas/identifikatoriai angliškai). Sprendimų procesas: GRILLING frontier ratai; faktus renku pats, sprendimus priima vartotojas. **Nurodymas: „neklausinėk leidimų, klausk tik su sprendimais susijusių neaiškumų“** — taikyti ir toliau. **Nurodymas (2026-12-09): sesijos pabaigoje atnaujinti GitHub (`origin/main`) kartu su handoff** — tvarka „Sesijos pabaiga“. GUI dizaino tolesnis šlifavimas — pagal vartotojo empirinius pastebėjimus FL'e.
