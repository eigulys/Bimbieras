# PLAN — Bimbieras 9 rato pakeitimai (2026-12-14)

Šis planas paruoštas vykdymui **žemesnio lygio agentui**. Kiekvienas etapas (E0–E6) turi: tikslą, rekomenduojamą agentą ir effort lygį, failus, žingsnius ir priėmimo kriterijus. Vykdyk etapus eilės tvarka; kiekvieno etapo pabaigoje — build + testai žali. **Nekask scope už šio plano ribų** ir nekeisk jau užfiksuotų sprendimų (žr. „Užfiksuoti sprendimai“).

## Privaloma perskaityti prieš pradedant

1. `HANDOFF.md` — būsena, komandos, spąstai, sesijos pabaigos tvarka.
2. `GRILLING.md` — 1–8 ratų sprendimai (šie nepakeičiami, išskyrus kur planas aiškiai sako kitaip).
3. `ARCHITECTURE.md` — sluoksniai, parametrų indeksai, serializacija.
4. `User/Next.md` — vartotojo užsakymas (šio plano šaltinis).
5. `User/Naujas GUI ir jopataisymai.png` — naujo GUI mockup (vizualinis tikslas).
6. `SDK-RESEARCH*.md`, `FL-NATIVE-PLUGIN-MANUAL.md` — SDK faktai; **iš naujo netyrinėti**.

## Aplinka ir komandos (iš HANDOFF)

- Build: `build.bat` (vcvars64 + `chcp 65001` + official Ninja 1.13.2). Rankiniai cmake paleidimai — tik su `chcp 65001` ir `-DCMAKE_MAKE_PROGRAM` į official ninja.
- Testai: `build\BimbierasTests.exe` (po E2 — **1669 patikros**; anksčiau 288).
- UI peržiūra be FL: `build\BimbierasPreview.exe` → PNG **visada nauju failo vardu** (pvz. `User/ui-check-r9-760.png`), nes media cache grąžina pasenusį vaizdą perrašytam failui.
- Diegimas: `install-admin.bat` (UAC, vartotojas). Po DLL pakeitimo FL instanciją pašalinti ir iš naujo įkelti arba restartuoti FL. DLL privalo būti su `Plugin.nfo`.
- Git: sesijos pabaigoje commit + push `origin/main` kartu su HANDOFF atnaujinimu; **no force push**.
- Spąstai: MSVC `/utf-8` (abiem target'am); `TextButton` neturi `setFont` (šriftas per LookAndFeel); `near`/`far` — Windows.h makrosai; `&&` grandinėje `%PATH%` išskleidžiamas prieš vcvars; audio gijoje **jokio heap, jokių lock'ų**; `PluginEditor` `setOpaque(true)` prieš `addToDesktop`.

## Užfiksuoti sprendimai (grilling 2026-12-14, ratai 1–2 = projekto 9 ratas)

- **D1 Tema**: nauja FL stiliaus tema pagal mockup — metalinės knob'ai (radial gradient + tick'ai aplinkui + orange lankas/rodyklė), orange akcentas `#f58223`, FL stiliaus pilkos panelės. Apytikslė ištikimybė mockup'ui, ne pixel-perfect. Viršutinė „Smoothing (ms)" **slider lieka** (kaip mockup).
- **D2 Assignments**: fiksuotos **12 eilučių** kiekvienam macro, visada rodomos; **nėra „+" ir nėra „x"**. Eilutės LED = aktyvatorius/deaktyvatorius (A# ir kreivė išsaugomi, signalas nesiunčiamas). Eilutė k iš anksto priskirta **A(k+1)** (A1…A12). Starte **visos eilutės neaktyvios**. Macro LED: starte aktyvūs **M1 ir M2**; macro deaktyvacija **išsaugo** priskyrimus ir FL link'us (jokio `FHD_KillIntCtrl`).
- **D3 Mute = freeze**: deaktyvuota eilutė/macro nesiunčia signalo; Out, kurį maitina tik deaktyvuotos eilutės, **laiko paskutinę reikšmę** (nenukrenta į 0). Įjungus — taikoma esama skaičiuojama reikšmė. **#8 pataisymas (2026-12-23):** įjungus reikšmė taikoma **tyliai** (emisijos baseline sėkla) — FL taikinys nejuda, kol neįvyksta tikras pokytis; siunčiama tik out'ui, turinčiam baseline'ą, pasikeitus (pvz. antras šaltinis arba kreivės redagavimas).
- **D4 Note stack („last active note")**: note-on stumia natą į steką ir morphina į jos snapshotą su tos natos laiku (velocity->time ON: 10 ms@127…1000 ms@1; OFF: `MorphTime`). Note-off pašalina natą; jei liko natų — morph į **naujausią likusią** su jos laiku; jei neliko — laikoma esama pozicija. Chord = naujausia nata viršuje.
- **D5 Matrix**: langelis = **instant** recall (be MorphTime); morph žymeklis **paslėptas**; Free↔Matrix perjungimas **niekada nekeičia macro reikšmių**; `Morph X/Y` automatizacija Matrix režime saugoma, bet netaikoma; notų morph Matrix režime irgi instant; A/B faderis ir Load A/B veikia realiu laiku abiejuose režimuose.
- **D6 Serializacija v4**: `min/max` **pašalinami** iš `Assignment` ir engine (kreivė apibrėžia visą diapazoną; invertavimas per galinius taškus). v1–v3 failai → **default būsena** (be migracijos, be crash).
- **D7 Kreivės galiniai taškai**: X fiksuoti (0 ir 1), **Y laisvai tempiami** tiek editoriuje, tiek engine (`SetCurvePoints` nebefiksuoja (0,0)/(1,1)). Miniatiūra piešia tuos pačius taškus → sutampa su editoriumi. **#5 pataisymas (2026-12-23):** suvirinimas daromas **po** grid snap'o ir visuose taškų šaltiniuose (komanda, `.flp` įkėlimas, presetų bankas, editoriaus atidarymas) per `normalizeCurvePoints()`; vidiniai taškai negali būti arčiau krašto nei `kCurveBoundaryGap` (1/32), o editoriaus hit-test'as leidžia sugriebti galą ant pat plotės (anksčiau tokiame klik'e būdavo įterpiamas „pseudo-galas" su rezidualiu segmentu → šuolis range gale). **R13 (vartotojo sprendimas 2026-12-23):** `1/32` krašto juosta atiduota galams — klikas joje sugriebia artimiausio krašto galinį tašką ir tempia jo Y (negyvos zonos nebėra); gestų regresija — `Tests/UiPreview.cpp` (`BimbierasPreview.exe`, 7 patikros, exit code).
- **D8 Presetai**: globalūs, ≤ **99**, vardinti, `%APPDATA%\Bimbieras\` (per `juce::File::getSpecialLocation(userApplicationDataDirectory)`). FL „state" interop (Fruity Envelope Controller/Filter) **nedaromas** — SDK neturi API, `.fst` nedokumentuotas. Kopija į kitą macro = atidaryti to macro kreivę ir Apply presetą.
- **D9 Autonominis X/Y „kamuoliukas"**: **Speed** 0.05–2.0 lauko/s (default 0.25); **Spin** −180…+180° (default 0) — kampas, pridedamas prie atšokimo krypties kiekvieno atsimušimo metu; **Inertia** 0…1 (default 0.5) — krypties pokyčio glodinimas (lenkta trajektorija). LED aktyvatorius; veikia ir uždarius editorių; Matrix režime juda tik žymeklis (macro nemorphina); rankinis žymeklio drag perpozicionuoja kamuoliuką; standby ~0% kai OFF.
- **D10 Langas**: bazė **760×760**; Note trigger kairėje po Assignments; snapshot laukas ~526×500 (beveik kvadratinis); **tuščios zonos naikinamos** aspect-snap'inant FL langą prie turinio santykio (vietoj letterbox), vienodas scale išlieka.
- **D11 Logo**: `User/bimbieras.svg` → `Source/Assets/bimbieras.svg`, embed per CMake binary data, rodomas viršutinės juostos kairėje vietoj „BIMBIERAS" teksto.
- **D12 Link'ų praradimas**: stebėjimas — channel rack'e po rankinio target knob pajudinimo target nebereaguoja į macro; Patcher'yje veikia; link'as meniu lieka; reload atstato. Tai FL globalaus „Link to controller" mechanizmo elgsena, ne mūsų event flow. E1 — diagnostika + kandidatas fix (periodinis `OnControllerChanged` pakartojimas); jei nepavyksta — dokumentuota FL riba + workaround (Patcher).
- **D13 Out count default = 12** (kad iš anksto priskirtos eilutės A1…A12 būtų validžios); spinbox max 60 lieka.

---

## E0 — Baseline (nieko nekeisti)

**Agentas: `general-purpose`, effort: low.**

1. `build.bat` → žalias; `build\BimbierasTests.exe` → 288/0.
2. `build\BimbierasPreview.exe` → peržiūrėk `User/ui-check-r9-base-760.png` (naujas vardas) — užfiksuok esamą išvaizdą palyginimui.
3. Jei baseline ne žalias — STOP, pranešk (negalima tęsti ant sugadinto pagrindo).

**Priėmimas:** build + testai žali, baseline PNG egzistuoja.

## E1 — Link'ų praradimo diagnostika (channel rack)

**Agentas: `general-purpose`, effort: medium. FL eksperimentus atlieka vartotojas (žr. E6 checklist).**

Faktai: mūsų kode nėra kelio, kuris nutrauktų link'ą pajudinus target (`FHD_KillIntCtrl` tik `SetOutCount`/`RemoveOut`); Patcher'yje tas pats `OnControllerChanged` srautas veikia → problema FL globalaus link managerio pusėje.

1. `Source/Bridge/BimbierasPlugin.h/.cpp`: pridėk **debug-only** logą (`#define BIMBIERAS_DEBUG_LOG 0`, default OFF): `NewTick` out siuntimai (index, value), `Dispatcher` ID, `uiCommand` tipai, `TriggerVoice/Voice_Release/Voice_Kill`. Rašyk per CRT `fprintf` į `%TEMP%\bimbieras_log.txt` (debug tikslais; jokių juce::File audio gijoje).
2. Pridėk eksperimentinį toggle `#define BIMBIERAS_REASSERT 0`: kai 1 — `NewTick` kas **250 ms** persiunčia `OnControllerChanged` visiems aktyviems Out'ams nepriklausomai nuo pokyčio (kaina: ≤60 eventų/250 ms — nykstama). **(Pašalintas 2026-12-23 vykdant #8 — žr. E1 rezultato pabaigą. `BIMBIERAS_DEBUG_LOG` lieka.)**
3. Build + testai žali; deploy per vartotoją (`install-admin.bat`).
4. Vartotojo FL eksperimentai (checklist E6): (a) channel rack link → macro juda → target juda; (b) rankinis target tweak → macro juda → target nebejuda (baseline); (c) su `REASSERT=1` pakartok (b) — jei target vėl seka, fix = palikti reassert nuolat ON (įjunk be define, kaip nuolatinę elgseną); (d) jei ne — po praradimo pabandyk link dialog „Reset" (be reload) ir užfiksuok rezultatą; (e) Patcher kontrolė.
5. Rezultatas: arba reassert fix (žingsnis 3c), arba `README.md` + `HANDOFF.md` pastaba „FL channel rack global link override — naudok Patcher arba neliesk pririštų knob'ų" (D12 fallback).

**Priėmimas:** log/toggle veikia, testai žali, FL eksperimentų rezultatas užfiksuotas HANDOFF; fix arba dokumentuota riba.

### E1 rezultatas (2026-12-15, vartotojo FL 2026 testai) — ✅ UŽDARYTA su D12 fallback

`REASSERT=1` (build iš HEAD, `install-admin.bat`):
- **Channel rack:** po rankinio target knob pajudinimo macro vis tiek **neregistruoja** target'o — net ir nuolatinis kas 250 ms `OnControllerChanged` persiuntimas. „Assignment to controller" langas rodo link'ą; **nic nekeitus paspaudus „Apply", ryšys atsistato**.
- **Patcher:** tas pats build'as veikia — pajudinus target knob'ą, reassert per ≤250 ms grąžina jį į macro poziciją (be reassert'ui tai irgi įvykduotų kitą macro judesį).

Išvada: siuntimo kelias kode tvarkingas (įrodo Patcher), problema — FL channel rack link manageriaus vidinė „manual override" būsena. SDK neturi jokios API link'ui perarmuoti (tik `FHD_KillIntCtrl`), todėl fix'o plugin'e nėra. **Sprendimas:** `BIMBIERAS_REASSERT`/`BIMBIERAS_DEBUG_LOG` grąžinti į `0` (kodas lieka diagnostikai), D12 riba dokumentuojama `README.md` + `HANDOFF.md` (workaround: Patcher, arba nejudinti pririšto knob'o, arba per-Apply link'e).

**#8 (2026-12-23):** eksperimentinis `BIMBIERAS_REASSERT` kodas (**250 ms** persiuntimo kilpa + `reassertTimer_` + toggle) **ištrintas** — jis niekada nebuvo įjungtas (toggle = 0), o E1 išvada (FL riba) nuo to nepasikeičia; paliktas tik `BIMBIERAS_DEBUG_LOG`/`BIM_LOG` (default 0). Vietoj periodinio persiuntimo įvesta **emisijos sutartis**: `OnControllerChanged` tik iš realaus outo pokyčio, įjungimas/`.flp` load = tyli baseline sėkla (`README.md` „Emisijos taisyklė (#8)“, `GRILLING.md` #8 rezultatas).

## E2 — Engine + serializacija v4 (branduolio semantika)

**Agentas: `general-purpose`, effort: medium** (jei vykdytojas silpnesnis — high; čia delicate threading, bet visi žingsniai apibrėžti).

Failai: `Source/Engine/Capacity.h`, `StateTypes.h`, `Engine.h/.cpp`, `Source/State/Persistence.h/.cpp`, `Source/Bridge/BimbierasPlugin.h/.cpp`, `Tests/EngineTests.cpp`.

1. **Capacity.h**: `kInitialOuts = 12` (D13). `kInitialMacros` nebenaudojamas mask'ui — žr. 2.
2. **StateTypes.h**:
   - `Assignment`: pašalink `min`, `max`; pridėk `bool active = false;`.
   - `Settings`: pridėk `bool autoMorphOn = false; float autoSpeed = 0.25f; float autoInertia = 0.5f; float autoSpin = 0.f;`.
   - `CmdType`: pašalink `AddMacro/RemoveMacro/AddAssignment/RemoveAssignment`; pridėk `SetMacroActive` (a=slot, x=0/1) ir `SetAssignActive` (a=macro, b=eilutė, x=0/1).
   - `makeDefaultState()`: `macroActive = 0b11` (M1, M2); `assignCount[m] = 12` **visiems** m; `assigns[m][k] = { out=k, curve=CurveLinear, pointCount=0, active=false }`; `outActive = lowMask<uint64_t>(12)`.
3. **Engine.cpp `applyCommand`**:
   - `SetMacroActive`: keisk tik mask bitą; **nieko nevalyk** (D2).
   - `SetAssignActive`: keisk `assigns[a][b].active`.
   - `SetOutCount`/`RemoveOut`: eilutės, taikančios į pašalintą out → `active=false`, `out=0` (kreivė lieka).
   - `SetSettings`: clamp'ai naujiems laukams (speed 0.05–2, inertia 0–1, spin −180–180). **Pašalink `evaluateSurface()` iš `viewChanged` bloko** (D5) — perjungimas tik perjungia view.
   - `SetSnapshotPos`/`AddSnapshot`/`RemoveSnapshot`: `surface_.rebuild` lieka, bet `evaluateSurface()` tik kai `settings.morphView == 0`.
   - `RecallSnapshot`: `noteMorphDuration_ = (morphView==1) ? 0 : morphTimeMs`; jei 0 — instant memcpy macro + `internalMacroMask_`, `noteMorphActive_=false`.
   - `SetCurvePoints`: `tmp[0] = {0.f, clamp01(c.pts[0].y)}; tmp[n-1] = {1.f, clamp01(c.pts[n-1].y)};` (D7); interior sort/dedupe kaip dabar.
4. **Engine.cpp `recompute`** (D2/D3): skip `!macroActive` macro ir `!a.active` eilutes; skaičiuok `bool hasFeed[kMaxOuts]`; aktyviam Out: jei `hasFeed` → update + send kaip dabar; **jei ne → laikyk `outVals_[i]`/`lastSent_[i]` (freeze, nesiųsk)**. Neaktyvūs Out → 0 kaip dabar. (**#8:** naujai atsiradęs maitinimas = `lastSent_[i] = kOutNoBaseline` sėkla be siuntimo — send tik iš pokyčio nuo baseline'o.)
5. **Note stack** (D4): `Engine.h`: `struct NoteEntry { int note; int vel; }; NoteEntry noteStack_[128]; int noteStackSize_ = 0; std::atomic<uint64_t> noteOffMask_[2];`.
   - `triggerNote(note, vel)`: push (cap 128 — drop oldest), tada `startNoteMorph(note, vel)`.
   - Naujas `releaseNote(int note)`: `noteOffMask_[note/64].fetch_or(1ull<<(note%64))`.
   - `tick()`: exchange offMask; kiekvienam bit'ui pašalink **viršutinį** atitinkantį įrašą; jei pašalintas buvo viršutinis ir stekas netuščias → `startNoteMorph(top.note, top.vel)`; jei tuščias → nieko.
   - `startNoteMorph`: kaip dabartinis note blokas (armedScene šaka lieka), bet duration pagal D4; `morphView==1` → duration 0 (instant).
   - Bridge: `voiceNote_[kVoiceSlots]` masyvas; `TriggerVoice` įrašo note ir kviečia `triggerNote`; `Voice_Release/Kill` → `engine_.releaseNote(voiceNote_[h-1])`.
6. **Kamuoliukas** (D9): `Engine.h` transient `float ballX_, ballY_, ballDirX_, ballDirY_;` (init iš `morphX/Y`, kryptis (1,0)). `tick()` kai `autoMorphOn`: `work=true`; `v = dir*autoSpeed*dt`; `pos += v`; atsimušimas į [0,1] sienas: clamp pos, atspindėk komponentę, `bounced=true`; jei bounced — pasuk `v` per `autoSpin` laipsnių; target dir = normalize(v); dir = normalize(dir + (target−dir)*k), `k = (autoInertia<=0) ? 1 : 1−exp(−dt/(autoInertia*0.3))`; įrašyk `state_.morphX/Y = pos`; jei `morphView==0` → `evaluateSurface()` + `internalMacroMask_`. Rankiniai `morphX/Y` input'ai (tick input blokas) taip pat perpozicionuoja `ballX_/ballY_`. Standby fast path: kamuoliukas ON = work (jau padengta).
7. **Persistence**: `kStateVersion = 4`; `stateToTree`: assigns visiems 12 su `active` property, **be min/max**; settings + auto laukai. `treeToState`: `version != 4 → return false` (seni → default, D6).
8. **Testai**: pataisyk esamus (min/max, Add/Remove komandos); pridėk: note stack retrigger ON/OFF + empty hold; freeze semantika; matrix instant recall + view switch be šuolio; kamuoliuko ribos [0,1] + spin keičia kryptį + standby OFF; endpoint Y išsaugomas ir invertuota kreivė `applyCurvePoints(0)=1, (1)=0`; v4 roundtrip su active mask'ais; v3 medis → default.

**Priėmimas:** `build.bat` žalias; visi testai žali (naujas skaičius); audio gija be heap/lock; standby testas ~0%.

### E2 rezultatas (2026-12-15) — ✅ ĮGYVENDINTA

`build.bat` žalias; `BimbierasTests.exe` **1669 patikros / 0 klaidų** (buvo 288 — persirašyta pagal naują semantiką + D2–D9 testai); `BimbierasPreview.exe` renderinasi (`User/ui-check-r9-e2-760.png`, `-r9-e2-1140.png`). Visi 8 žingsniai padaryti pagal planą (detalės: `HANDOFF.md` „9 rato būsena", `ARCHITECTURE.md` §3.1/§3.2/§4/§5). Papildomai su E2 atlikta dalis E4 — Macro/Assignment paneliai pereina prie LED + fiksuotų eilučių (be jų DLL nesikompiliuotų): LED dabar yra mygtukai su tekstu „I", jų grafika, `ValueBox` ir auto strip lieka E4/E5.

## E3 — Curve editor: galiniai taškai + globalūs presetai

**Agentas: `general-purpose`, effort: low.**

Failai: `Source/UI/CurveEditor.h/.cpp`, naujas `Source/UI/CurvePresets.h/.cpp`, `CMakeLists.txt` (pridėk naujus failus prie target'ų — patikrink kaip sąrašas sudarytas).

1. **Galiniai taškai** (D7): `mouseDown` — leisk drag'inti `idx==0` ir `idx==count_-1`; `mouseDrag` — galiniams: `p.x = (idx==0)?0:1`, `p.y` laisvas (grid snap taikomas tik Y); `mouseDoubleClick` galinių netrina; naujų taškų insert lieka tarp galų.
2. **CurvePresets** (UI sluoksnis, JUCE leidžiamas): ValueTree medis `"CurvePresets"` → vaikai `"P"` `{name, pts (float masyvas x,y poromis)}`; failas `%APPDATA%\Bimbieras\curve_presets.bin` (`File::getSpecialLocation(userApplicationDataDirectory).getChildFile("Bimbieras")`, `createDirectory()`); load/save per `ValueTree::writeToStream/readFromStream`; cap 99 (pilnas → `AlertWindow` pranešimas, nieko neperrašyk).
3. **CurveEditor UI**: antra apačios eilutė (arba šalia grid eilutės): ComboBox „Presets" + mygtukai `Save` (vardas per `AlertWindow` su TextEditor), `Apply` (įkelia pts į `pts_/count_` + `sendPoints()`), `Delete`. ComboBox atsinaujina iš banko; pasirinkimas + Apply = kopija į bet kurį macro (D8).
4. Priėmimas: build + testai žali; preview PNG (`User/ui-check-r9-curve-760.png`) rodo editorių su presetų eilute; rankinis patikrinimas per preview/stub nėra privalomas — FL checklist E6.

### E3 rezultatas (2026-12-21) — ✅ ĮGYVENDINTA

`build.bat` žalias; `BimbierasTests.exe` **1814 patikros / 0 klaidų** (buvo 1669; pridėta `testCurvePresetBank`); `BimbierasPreview.exe` → `User/ui-check-r9-curve-760.png` (presetų eilutė: ComboBox + Save/Apply/Del) ir `User/ui-check-r9-curve-save-760.png` (inline vardo laukas).

1. **Galiniai taškai (D7)** — `mouseDown` leidžia drag'inti `idx==0` ir `idx==count_-1`; `mouseDrag` galiniams fiksuoja `p.x = 0/1` po grid snap'o (snap'inasi tik Y), `mouseDoubleClick` galinių netrina; insert'as lieka tarp galų.
2. **`Source/UI/CurvePresets.h/.cpp`** — bankas `%APPDATA%\Bimbieras\curve_presets.bin`, ValueTree `"CurvePresets"` → `"P" {name, n, pts}`, cap 99, vardų lookup case-insensitive. **Nukrypimas nuo plano:** vietoj pliko `ValueTree::readFromStream` failas turi **magic („BRPS") + dydžio antraštinę dalį** — `readFromStream` pirmą compressed int'ą traktuoja kaip string ilgį, todėl svetimas/sugadintas failas priverstų allokuoti dešimtis MB; antraštinė dalis tai atmeta (corrupt → `load()` grąžina false ir **neištrina** atmintyje jau turimo banko). Įrašas su tuščiu vardu arba `n < 2` praleidžiamas **prieš** taškų masylo indeksavimą (anksesnis variantas rašytų `pts[n-1]` su `n=0` — out-of-bounds); testas dengia „mixed" banką su Broken/Unnamed/Good įrašais. Įrašas per `File::replaceWithData` (temp + move). Pridėta prie `BIMBIERAS_SOURCES` **ir** `BimbierasTests` (testui).
3. **CurveEditor UI** — antro apačios eilutė: ComboBox + `Save` / `Apply` / `Del`; **R10-Q3: vardas įvedamas inline `TextEditor` toje pačioje eilutėje** (Enter/„Save" = commit, Esc/„Cancel" = atšaukti) — `AlertWindow` su TextEditor atsisakyta dėl FL z-order rizikos; `Apply` = pts → `pts_/count_` + `sendPoints()`; cap pilnas + naujas vardas → `AlertWindow::showMessageBoxAsync`, nieko neperrašoma.
4. **R10 sprendimai** (vartotojas, `GRILLING.md`): Save su esamu vardu **perrašo**; Delete **be patvirtinimo**; vardo įvedimas **inline**.

## E4 — Panelių perdirbimas (LED, fiksuotos eilutės, ValueBox, note trigger kairėje, auto strip)

**Agentas: `general-purpose`, effort: medium.**

Failai: naujas `Source/UI/ValueBox.h/.cpp`; `MacroPanel.*`, `AssignmentPanel.*`, `NotesPanel.*`, `MorphPanel.*`, `SnapshotPanel.*`, `PluginEditor.cpp` (layout žr. E5 — čia tik panelių vidus), `CMakeLists.txt`.

1. **ValueBox**: `juce::Component`; piešia tamsų inset langelį su skaičiumi; `mouseDrag`: `value -= dy * sensitivity` (aukštyn = daugiau); `mouseDoubleClick` → inline `juce::TextEditor` (Enter/focus-loss commit, Esc cancel); range/step/sensitivity/`onValueChange`; `setEnabled` pritemdo. Naudoti Time/Min/Max (NotesPanel) ir Speed/Inertia/Spin (MorphPanel).
2. **MacroPanel**: visi 10 knob visada matomi; pašalink `add_`, `remove_`, `confirmRemove`; kiekvienam knob LED viršutiniame dešiniame kampe (click → `SetMacroActive` toggle); neaktyvus macro: knob pilkas (tema pagal mask), **drag leidžiamas** (reikšmė saugoma, signalo nėra); label'ai M1…M10 visada; pasirinkto macro celės highlight lieka.
3. **AssignmentPanel**: 12 fiksuotų eilučių visada; pašalink `add_`, `remove_`, `edit` mygtukus; eilutė = A# combo + miniatiūra + **LED** (`SetAssignActive`); **miniatiūros click → `onEditCurve_(k)`** (D/Next 3 punktas); neaktyvi eilutė: miniatiūra pritemdyta, combo/redagavimas leidžiamas; eilučių aukštis užpildo panelės aukštį (žr. E5 skaičius); `refresh` nebeslepia eilučių pagal count.
4. **NotesPanel**: be sliderių — Time/Min/Max per ValueBox (sens: Time 1 ms/px, Min/Max 1 ms/px; shift ×0.1 jei paprasta); kompaktiškas vertikalus layout 210×132 (title; Base combo; Velocity->time checkbox; Time; Min+Max; Last label). `sendSettings` per ValueBox callback.
5. **MorphPanel**: Load A/B + fader viršuje; apačioje „Auto" LED + 3 ValueBox (Speed/Inertia/Spin) → `uiSetSettings` auto laukai; LED toggle = `autoMorphOn`.
6. **SnapshotPanel**: Matrix režime žymeklis paslėptas ir nedirba drag; langelio click → `RecallSnapshot` (engine padaro instant Matrix'e, D5); Free režimas kaip dabar; „Save to…/Update/+/Delete" lieka abiejuose.
7. Priėmimas: build + testai žali; preview PNG `User/ui-check-r9-panels-760.png` — 10 knob, 12 eilučių, LED, note trigger kairėje (layout galutinai E5).

### E4 rezultatas (2026-12-22) — ✅ ĮGYVENDINTA

`build.bat` žalias; `BimbierasTests.exe` **1814 patikros / 0 klaidų** (E4 – UI-only, testų skaičius nesikeitė); `BimbierasPreview.exe` → `User/ui-check-r9-panels-760.png` (Free: 10 knob'ų su LED lemputėmis, 12 eilučių, auto strip'as, note trigger kairėje) ir `User/ui-check-r9-panels-matrix-760.png` (Matrix: tinklelis, morph žymeklis **paslėptas**).

1. **`Source/UI/ValueBox.h/.cpp` (nauja)** – `juce::Component` + `SettableTooltipClient`: tamsus inset langelis su skaičiumi; `mouseDrag` keičia reikšmę (aukštyn = daugiau, `sensitivity` vienetų/px, Shift ×0.1 smulkiam žingsniui), `mouseDoubleClick` → inline `juce::TextEditor` (Enter/focus-loss commit, Esc cancel – atskiro lango nėra, z-order saugu kaip R10-Q3); `setRange/setSensitivity/setPrecision/setTextSuffix`; pritemdymas per `enablementChanged` (**ne** `setEnabled` override – `Component::setEnabled` nėra virtual); `isBusy()` sustabdo engine mirror persirašymą tempo/redagavimo metu.
2. **`Source/UI/LedButton.h` (nauja, header-only)** – `juce::Button` posūkis, piešiantis lemputę (ON = užpildytas skritulys, OFF = tamsus lizdas) vietoj „I" teksto; spalvos per LookAndFeel (`OnColourId`/`OffColourId`, `Theme` nustatė žalią/pilką – **E5 perdažys orange + glow**).
3. **MacroPanel / AssignmentPanel** – LED `TextButton` → `LedButton`; MacroPanel neaktyvus macro: lemputė išsijungia, knob'as pilkas bet **drag'inamas** (reikšmė saugoma, engine `recompute` praleidžia neaktyvų → signalo Out'ams nėra, D2/D3).
4. **AssignmentPanel** – „..." mygtukas **pašalintas**; miniatiūra (`sparkRect`) dabar **click → `onEditCurve_(k)`** per `mouseDown` (D/Next 3); miniatiūra ištempta per visą plotį tarp combo ir LED.
5. **NotesPanel** – slideriai **pašalinti**; Time/Min/Max per `ValueBox` (sens 1 ms/px; Max ≥ Min – engine clamp'as); kompaktiškas layout; `sendSettings` per box callback.
6. **MorphPanel** – apačioje „Auto" `LedButton` (toggle → `autoMorphOn`) + 3 `ValueBox` (Speed 0.05–2, Inertia 0–1, Spin −180–180) → `uiSetSettings` auto laukai; `resized` perskirstytas į A/B eilutę + faderį + auto strip'ą.
7. **SnapshotPanel** – Matrix režime: `paint` **nebebraižo morph žymeklio**, `mouseDown` tik renka langelį (click → `RecallSnapshot`, engine instant, D5), `mouseDrag` nedaro nieko; Free režimas nepakitęs.
8. **layoutBase (PluginEditor.cpp)** – note trigger perkeltas į kairį stulpelį po Assignments (210×132), MorphPanel 96 px (auto strip'ui), SnapPanel užpildo dešinę. **Nuokrypis nuo plano:** E4 minimaliai paliečia layoutBase (vartotojo sprendimas „perkelti dabar"); E5 vis tiek perrašys 760×760 + aspect-snap.
9. **CMakeLists.txt** – `ValueBox.cpp` pridėtas prie `BIMBIERAS_SOURCES` (DLL + Preview). `LedButton.h` header-only (kaip `MenuSlider.h`) – CMake sąrašo nekeičia.

**E4 vykdymo sprendimai** (vartotojas, `GRILLING.md` R11): LED grafika = paprasta lemputė E4 (E5 tik spalva/švytėjimas); layoutBase perkelimas = E4 (E5 perrašys masteliui).

## E5 — Tema, logo, layout 760×760, aspect-snap resize

**Agentas: `general-purpose`, effort: medium.**

Failai: `Source/UI/Theme.h`, `PluginEditor.h/.cpp`, `OutPanel` pozicija, `CMakeLists.txt`, `Source/Assets/bimbieras.svg` (kopija iš `User/bimbieras.svg`).

1. **Theme.h perrašymas** (D1): panelės — FL stiliaus pilkas gradientas; akcentas `0xfff58223`; knob LookAndFeel: juodas išorinis žiedas, metalinis radial gradient (`0xffe8e8e8` centras → `0xff888888` → tamsus rim), 11 tick'ų ~270° lanke, orange lankas nuo pradžios iki reikšmės (aktyvus) / pilkas (neaktyvus), orange rodyklė; LED: ON = orange + glow, OFF = `0xff55555a`; ValueBox/ComboBox/TextButton plokšti tamsūs; šriftai per LookAndFeel (ne `TextButton::setFont`).
2. **Logo**: nukopijuok SVG į `Source/Assets/bimbieras.svg`; CMake `juce_add_binary_data` (arba esamas binary data target) → `juce::Drawable::createFromSVG` per `XmlDocument`; top-bar kairėje `(10,4,170,36)`; pašalink `title_` „BIMBIERAS" tekstą; `outPanel_` paslink į `(190,8,250,24)`.
3. **Konstantos**: `kWidth=760, kHeight=760`; `kMinWidth=700, kMinHeight=700`; `kMaxWidth=2000, kMaxHeight=2000`; constrainer aspect 1.0.
4. **layoutBase()**: macroPanel `(8,40,744,104)`; kairė: assignPanel `(8,148,210,466)`, notesPanel `(8,620,210,132)`; dešinė: morphPanel `(226,148,526,96)`, snapPanel `(226,250,526,502)`; eilučių aukštis AssignmentPanel ≈ `(466−28−8)/12 ≈ 35`; miniatiūra ≈ 20 px aukščio.
5. **Aspect-snap resize** (D10, bug1 fix): `resized()` — jei `|W − H*aspect| > 1` px: vietoj letterbox perskaičiuok dydį į artimiausią aspect-correct (laikyk plotį, keisk aukštį; jei viršija max — laikyk aukštį, keisk plotį), `setSize(...)` + `plugin_.uiEditorResized()` (FL langas prisitaiko per `FHD_EditorResized`). Loop guard: epsilon 1 px + `lastNotifiedSize_`. Kai santykis sutampa — dabartinis uniform scale be offsetų (jokių tuščių zonų). `syncNativeSize()` lieka.
6. Priėmimas: build + testai žali; preview PNG **nauvais vardais**: `ui-check-r9-final-760.png`, `ui-check-r9-final-1140.png`, `ui-check-r9-final-900x500.png` — pastarajame (off-aspect) turinys užpildo langą be paraščių; vizualiai palygink su mockup.

### E5 rezultatas (2026-12-22) — ✅ ĮGYVENDINTA

`build.bat` žalias; `BimbierasTests.exe` **1814 patikros / 0 klaidų** (E5 – UI-only, testų skaičius nekito); `BimbierasPreview.exe` → `User/ui-check-r9-final-760.png`, `User/ui-check-r9-final-1140.png`, `User/ui-check-r9-final-900x500.png` (užklausta 900×500 → **išvesta 900×900**, t. y. turinys užpildo langą be paraščių), plius `User/ui-check-r9-e5-panels-760.png`, `-panels-matrix-760.png`, `-curve-760.png`, `-curve-save-760.png`. DLL `Bimbieras_x64.dll` 2,23 MB (logo įdėtas į duomenis).

1. **`Theme.h` perrašytas** (D1): `palette` vardų erdvė (window `#23262b`, panelių gradientas `#474d58`→`#373b44`, well `#2a2d33`, akcentas `#f58223`, metal `#e8e8e8`/`#a9aeb6`/`#6f747c`, ring `#15171a`) + pagalbiniai `fillPanel()` / `fillWell()`, kuriuos naudoja visi paneliai. Senos žalios spalvos (`9fd66b`, `5a7a3a`, `3a3a3e`, `lightgrey`) **išnaikintos visame `Source/UI`** (patikrinta grep). Knob: 11 tick'ų per 288° lanke (praeiti — orange), orange reikšmės lankas, juodas išorinis žiedas, metalinis radial gradient kūnas, orange rodyklė; linear slider — įdubusi vaga + orange fill + metal thumb su grip'o linija; ComboBox/TickBox/TextButton/ValueBox plokšti tamsūs su orange akcentu; LED ON = orange + radial glow, OFF = `#55555a`.
   **Rastas bug'as (buvo nuo 8 rato):** senasis `drawRotarySlider` rodyklę skaičiavo kaip `toAngle − π/2`, nors JUCE rotary kampai jau matuojami ekrano koordinačių sistemoje (0 = 3 val.) — rodyklė rodė 90° nuo lanko. Dabar `cos/sin(toAngle)` be poslinkio (taip pat elgiasi `LookAndFeel_V4::drawRotarySlider`).
2. **Logo** (D11): `User/bimbieras.svg` → `Source/Assets/bimbieras.svg`; `PluginEditor::buildLogo()` → `Drawable::createFromSVG` → **rasterizuojama vieną kartą** (640 px plotis) ir piešiama `LogoBox` per `drawImage(..., RectanglePlacement::centred)`; `title_` „BIMBIERAS" pašalintas, logo `(10,4,170,36)`, `outPanel_` `(190,8,250,24)`.
   **Nuokrypis:** `juce_add_binary_data` **netinka** — `juceaide` meta „Unhandled exception", kai projekto kelias turi ne ASCII raidžių („Žirnis") (patikrinta: su ASCII keliu tas pats failas sugeneruojamas). Vietoj to CMake pats konfigūravimo metu generuoja `build/generated/BimbierasAssets.{h,cpp}` (`file(READ ... HEX)` → `unsigned char` masyvas; `copy_if_different`, kad pakartotinis configure nebe-triggerintų kompiliavimo; `CMAKE_CONFIGURE_DEPENDS` — pakeitus SVG, configure persiklauna).
3. **Konstantos**: `kWidth/kHeight = 760×760`, `kMin = 700×700`, `kMax = 2000×2000`, constrainer `setFixedAspectRatio(1.0)`; `FPD_WindowMinMax` automatiškai gauna nauš ribas (naudoja `PluginEditor::kMin*`/`kMax*`).
4. **layoutBase()** pagal plano skaičius (macro `8,40,744,104`; assign `8,148,210,466`; notes `8,620,210,132`; morph `226,148,526,96`; snap `226,250,526,502`), AssignmentPanel pitch = `(466−28−8)/12 = 35`, miniatiūra 20 px.
   **Nuokrypis:** plano `smoothingLabel_ (W−352)` krito ant `outPanel_` (190…440), todėl perkelta: label `(448,10,96,20)`, slider `(546,6,206,26)`.
5. **Aspect-snap resize** (D10): `resized()` — jei `|W/aspect − H| > 1` px, laikomas plotis, aukštis = `round(W/aspect)` (clamped į min/max, tada plotis peraskaičiuojamas iš aukščio), `setSize()` → antras `resized()` praėjimas jau tenka epsilon'ui → `uiEditorResized()` (FL pritaiko rėmelį per `FHD_EditorResized`).
   **Nuokrypis (R12-Q4, vartotojas):** kryptis pakeista į **prieingą — laikomas AUKŠTIS, plotis = `round(H*aspect)`**, kad tempus FL langą plačiai-žemai langas niekada neiššoktų už ekrano. 900×500 → idealW 500 → clamp į min 700 → **700×700**.
   **Nuokrypis (loop guard):** plano „epsilon + `lastNotifiedSize_`" nepakanka — jei host'as atmeta mūsų `setSize` ir grąžina tą patį off-aspect dydį, prasidėtų resize kova. Dabar guard'as yra `snappedFrom_`: **vienas** correction'as vienam unikaliam host dydžiui; pakartotinai gavus tą patį dydį snap'inama nebemėginant, o turinys scale'inamas `min(W/kW, H/kH)` su centravimu (t. y. viskas matoma, jokių iškirptų dalių, tik laikinas offset'as). Santykiui sutampant offset'ai sub-pikseliniai → tuščių zonų nėra.
6. **`MorphPanel::resized`** auto strip'as perskaičiuojamas dinamiškai (3 label+box poros dalijasi likusiu pločiu) — 526 px panelėje nereikia rankinių x'ų.
7. **`Tests/UiPreview.cpp`**: shot'ai perkelti į 760×760 / 1140×1140 / off-aspect `User/ui-check-r9-e5-snap-900x500.png` (naujas vardas, kad media cache negrąžintų seno 900×900 vaizdo) — išvestis **700×700**.

**Lauko E6 patikra (negalima patikrinti be FL):** ar FL priima mūsų `setSize` + `FHD_EditorResized` (jei ne — veikia fit-scale fallback'as), ar `FPD_WindowMinMax` 760×760 kvadratas gerbiamas, ar logo/tema atrodo kaip mockup, ar `ValueBox`/`LedButton` gradientai nebrangūs FL repaint'e.

## E6 — Integracija, FL checklist, dokumentai, push

**Agentas: pagrindinis agentas arba `general-purpose`, effort: high.**

1. `build.bat` + `BimbierasTests.exe` žali; preview PNG peržiūra.
2. Vartotojas deploy'ina (`install-admin.bat`, UAC) ir atlieka **FL checklist**:
   - Tema/knob'ai/LED pagal mockup; logo matomas.
   - Resize abiem kryptim: **jokių tuščių zonų**, vaizdas neiškraipytas.
   - Macro LED (M1/M2 default), eilučių LED; freeze: deaktyvavus vienintelę eilutę target **nejuda**, įjungus — šoka į esamą reikšmę. **(Priimimo kriterijus pakeistas #8, 2026-12-23: įjungus taikinys **nešoka** — reikšmė perimama tyliai, juda tik iš realaus pokyčio; žr. `README.md` „Emisijos taisyklė (#8)".)**
   - Note stack: ilga nata + trumpa greita nata → greitas šuolis; trumpai pasibaigus — grįžtama į ilgosios snapshotą jos laiku; velocity ON/OFF.
   - Matrix: click instant; Free→Matrix→Free macro pozicija nekinta; žymeklio nėra Matrix.
   - Kreivė: galinių taškų Y drag → invertavimas be šuolių; miniatiūra sutampa; presetai Save/Apply kitame macro; ≥99 cap.
   - Kamuoliukas: ON juda, atšokimai su spin/inertia; uždarius editorių juda toliau; CPU task manager ~minimal; OFF standby ~0%.
   - .flp save/reload (v4); senas .flp → default be crash.
   - **E1 link eksperimentai** (žr. E1 žingsnį 4).
3. Pagal rezultatus: fix'inti smulkmenas arba užfiksuoti ribas.
4. Dokumentai: `HANDOFF.md` (būsena, naujas testų skaičius, pakeitimai, kas laukia), `GRILLING.md` (**9 ratas** — D1–D13 + E1 rezultatas), `README.md` (naudojimas: LED, presetai, auto morph, matrix), `ARCHITECTURE.md` (v4, nauji laukai, layout).
5. Git: `git add -A` → peržiūrėk `git status --short` (jokio `build/`, `.qwen/`, `User/ui-check-*.png`) → commit → push `origin/main`; jei atmesta — fetch + rebase, no force push; `git status` tuščias.

**Priėmimas:** viskas žalia, dokumentai atnaujinti, push padarytas, FL checklist rezultatai užfiksuoti.

### E6 rezultatas (2026-12-22) — 🔄 VYKDOMA, laukia vartotojo FL testų

1. ✅ `build.bat` žalias; `BimbierasTests.exe` **1814/0**; preview peržiūrėtas naujais vardais (`User/ui-check-r9-e6-760.png`, `-e6-snap-700.png` — 900×500 → 700×700 be paraščių, `-e6-matrix-760.png`).
2. ✅ **Deploy jau šviežias** — FL'e įdiegtas DLL binariškai identiškas `build\dist` (`fc /b`, abu 2026-12-22 20:18) → `install-admin.bat`/UAC nereikalingas. Jei FL buvo atidarytas prieš DLL pakeitimą — restartuoti FL arba perkrauti instanciją.
3. ⏳ **Vartotojo FL 2026 checklist** (`README.md` „Checklist" = žingsnio 2 sąrašas + 8 rato likučiai) — vartotojas testuos **kitoje sesijoje** (2026-12-22 sprendimas). E1 link eksperimentai **nekartojami** (uždaryti 2026-12-15, D12 fallback).
4. ✅ Dokumentai: `README.md` (naudojimas: LED/freeze, presetai, auto morph, ValueBox, Matrix, aspect-snap; E6 checklist; 1814 patikrų), `ARCHITECTURE.md` (§3.3 E5 layout/tema/ValueBox, §8 9 rato klausimai), `HANDOFF.md` (E6 būsena). `GRILLING.md` — naujų sprendimų šioje sesijoje nebuvo (9 ratas + R10–R12 jau užfiksuoti).
5. ✅ Dokumentų commit + push `b26d39d` (2026-12-22, sesijos pabaiga); ⏳ galutinis E6 commit + push — po FL rezultatų kitoje sesijoje.

---

## Agentų suvestinė

| Etapas | Agentas | Effort | Pastaba |
|---|---|---|---|
| E0 | general-purpose | low | baseline |
| E1 | general-purpose | medium | FL eksperimentus daro vartotojas |
| E2 | general-purpose | medium | silpnesniam vykdytojui — high |
| E3 | general-purpose | low | UI CRUD + paprasta geometrija |
| E4 | general-purpose | medium | panelių vidus |
| E5 | general-purpose | medium | tema + layout + resize |
| E6 | pagrindinis / general-purpose | high | integracija, docs, push |

## Ko nedaryti

- Negrąžinti min/max sliderių ar laukų (D6), „+"/„x" mygtukų (D2), letterbox (D10), FL-state interop (D8).
- Nekeisti SDK faktų, deploy taisyklių, GPL, vardo `Bimbieras`, DLL `Bimbieras_x64.dll`.
- Nepridėti heap/lock audio gijoje; nekeisti `Gen_Render Length=0`, `FPF_CantSmartDisable`, `setOpaque(true)`.
- Neklausinėti leidimų — tik sprendimų neaiškumai (vartotojo nurodymas); nauji sprendimai — į GRILLING nauju ratu.
