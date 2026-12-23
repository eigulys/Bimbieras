# ISSUE_PLAN — Bimbieras open GitHub issues vs FL 2026 checklist (2026-12-23, rev 2)

Sources: GitHub issues #1–#9 (all open, no labels; public REST API — `gh` CLI not installed), user's finalized FL 2026 checklist (2026-12-23) + **finalized decisions (2026-12-23, rev 2)**. Planning pass only — no source edits, no commit/push.

## Finalized decisions (2026-12-23, rev 2 — supersede earlier open questions)

1. **Serialization policy (supersedes the v4 lock):** Bimbieras is an **unreleased prototype** — backward compatibility with v1–v4 is **NOT required**. Bumping to **.flp v5** is allowed for #3/#4 (or wherever cleaner). **No legacy migration code.** The existing version check (`version != kStateVersion → default`) already refuses old files; a bump = constant + clamp/test updates only.
2. **#4:** trust the updated GitHub issue body (the old "bounce doesn't work" checklist note is obsolete). The **0–100 UI scale is UI-only and optional (nice-to-have)** — keep the internal engine representation clean (physical units).
3. **#8 RE-SCOPED:** E1 channel-rack manual-override break is **accepted as an FL limitation**. The real bug = unwanted initial jump + any leftover E1 resend/CPU overhead. See the rewritten #8 entry (call sites mapped; tier dropped to medium).
4. **#1:** **quick scale fix only — defer the full dev editor.** Issue #1 stays open as backlog (reduced scope).
5. **#7:** **smooth only between Free/Matrix view switches and Auto on/off.** A/B fader and macro knobs stay strictly real-time (cancel any glide).

## Locked baseline — verified OK in FL 2026, DO NOT rework

Note stack (E2) · Matrix (E2/E4) · ValueBox (E4) · Repaint cost / ValueBox & LED gradients (E5) · RMB menu (macro/fader/Load A/B + Morph X/Y) · A1–A60 sequential activation & naming · Load A/B armed workflow & alignment · Mojibake removal, HiDPI, note mapping "Last:", Patcher Events, standby ~0% CPU.

**.flp v4 (E2) lock is superseded** by decision 1: after the v5 bump, re-verify v5 save/reload (+ v1–v4 → default) before marking that item.

**E1 channel-rack "Link to controller" manual override = closed FL limitation (2026-12-15, README „Žinoma FL riba"). Do not investigate or touch.** #8 is now the attach-jump/emission bug, not E1.

## Issue entries

### #9 — Fix FL Studio editor window resizing — P0
- **Tier:** `qwen4-max (high)` — FL-host resize interaction, empirical iteration.
- **Files:** `Source/UI/PluginEditor.cpp` (`resized()`, `syncNativeSize()`, `snappedFrom_` guard, constrainer), `Source/UI/PluginEditor.h`, `Source/Bridge/BimbierasPlugin.cpp` (`uiEditorResized` → `FHD_EditorResized`, `FPD_WindowMinMax`, `showEditor`); facts: `FL-NATIVE-PLUGIN-MANUAL.md` §resize, `SDK/fp_plugclass.h:715`.
- **Overlap:** PluginEditor with #1 (deferred editor — no conflict now); BimbierasPlugin.cpp with #8 → serialize #9/#8.
- **Root-cause hypothesis (verified):** resize fight. FL owns the frame; `syncNativeSize()` (30 fps) forces the JUCE component back to the FL HWND client rect while `resized()` aspect-snaps via `setSize` + `FHD_EditorResized`; the one-shot `snappedFrom_` guard then disables further correction → fit-scale fallback ("snaps back"), and the timer keeps reverting corner drags ("no effect").
- **Fix outline:**
  - Trace who resizes first (FL `WM_WINDOWPOSCHANGED` vs our `setSize`); confirm FL's reaction to `FHD_EditorResized`.
  - Make one direction authoritative; reset `snappedFrom_` when the size settles / editor reopens (no permanent one-shot lock).
  - Pause `syncNativeSize()` reverts during an active user resize drag.
  - Keep height-preserving square snap (R12-Q4) + 700–2000 limits.
- **Verify:** manual FL 2026 — edge + corner drag, off-aspect snap (900×500→700×700), min/max, reopen. Preview checks rendering only.
- **STATUS 2026-12-23 — ESCALATED to `qwen4-max (high)` (2-strike: two failed FL verifications).**
  - **Done (uncommitted working tree):** resize arbitration in `PluginEditor.cpp/.h` — 250 ms settle defer (`maybeSnapSettled`), 500 ms grace before 30 Hz client-rect sync, corner-drag pause (`ResizeCorner` subclass + `cornerDragging_`), `snappedFrom_` re-arm on square settle. **Fix A:** `syncNativeSize()` sets `lastNotifiedSize_={w,h}` before `setSize()` (no host echo) + `lastNotifiedSize_` init `{kWidth,kHeight}` (no premature ctor notify). Bridge untouched. Build green, 1814 tests 0 failures, preview 900×500→700×700 preserved.
  - **FL result:** drag resize now smooth/no distortion (original fight fixed), BUT editor **auto-shrinks on open** in uniform ~300 ms steps (whole FL frame) down to ~700×700; manual enlarge holds; hide/show resumes.
  - **RULED OUT:** sync-echo ratchet — Fix A changed nothing. Do not retry echo suppression (kept as hygiene: never send `FHD_EditorResized` when merely mirroring FL's client rect).
  - **HIGH-CONFIDENCE root cause:** aspect-snap ↔ FL frame-fit ratchet. `maybeSnapSettled` → `setSize(square)` → `FHD_EditorResized`; FL treats notified size as desired **outer frame**, client loses caption/border (nc) pixels; height-preserving snap re-snaps the smaller off-aspect client → notify → ratchet to min. Cadence confirmed: user counted ~30 steps/10 s ≈ 300 ms (snap settle pacing), NOT 33 ms (sync). Corner click mid-shrink stops it permanently (constrainer aspect 1.0 + `cornerDragging_` pause lets FL frame settle consistent; brief blue/cyan line = FL fit feedback).
  - **High-tier plan:** (1) diagnostic experiment — disable on-desktop auto-snap (`maybeSnapSettled`/`resized` snap branch); if shrink stops, snap driver confirmed. (2) Fix direction: don't auto-snap in response to FL's own frame-fit / calibrate notify to FL outer-frame expectation (nc metrics `GetWindowRect`−`GetClientRect`) / drop height-preserving auto-snap in FL entirely (fit-scale only — snap may be fundamentally incompatible with FL frame-fit semantics). (3) Investigate `FHD_EditorResized` outer-vs-client semantics empirically.
  - **Full diagnosis + clues:** memory `fl2026-resize-shrink-bug`. Working tree left uncommitted/buildable for the high session; README/HANDOFF/push batched at end.
  - **UPDATE 2026-12-23 (in-session, user authorized "darom #9"):** diagnostic snap-off build (`kEnableHostAutoSnap=false`) → FL **stable, no shrink, smooth enlarge** ⇒ snap notify ratchet driver **100% confirmed**. User chose **Option 1 — snap-once + post-snap guard**: `kEnableHostAutoSnap=true` (master switch) + `postSnap_`/`lastSnapTarget_`; snap first user off-aspect drag once (R12-Q4), notify FL once, then accept FL frame-fit as fit-scale (no re-snap); re-arm on enlarge-beyond-target / square / corner drag. Build green, 1814 tests, preview 900×500→700×700 preserved. **FL re-test pending.** Accepted caveats: one nc undershoot after snap; deliberate shrink right after snap is fit-scale until re-arm.
  - **UPDATE 2026-12-23 (Option 1 FAILED → Option 3 implemented):** Option 1 FL re-test failed (shrink returns; edge drag can only shrink, not enlarge; edge-press mid-shrink → fast smooth shrink). Found `postSnap_` self-defeat (set before `setSize`, cleared by the snap's own square `resized()`); deeper: snap notify caps FL frame max ⇒ any host auto-snap notify incompatible with FL. User approved **Option 3 — fit-scale-only host resize**: removed all host auto-snap machinery (`maybeSnapSettled`, `pendingSnap_`, `postSnap_`, `lastSnapTarget_`, `snappedFrom_`, `lastSizeChangeMs_`, `kSettleMs`, `kEnableHostAutoSnap`); `resized()` keeps off-desktop preview snap + uniform fit-scale on-desktop; `FHD_EditorResized` notified only during `cornerDragging_` (plugin-driven), never host-follow; `syncNativeSize()` mirrors FL client (Fix A, no echo) + corner pause + 500 ms grace. **Relaxes R12-Q4 host-edge-snap** (corner still square). Build green, 1814 tests, preview 900×500→700×700 preserved. **FL re-test pending.**
  - **CLOSED 2026-12-23 (user decision: accept as-is, note shortcomings, close; revisit later if needed — doesn't hinder usage, just looks unfinished).** FL re-test of Option 3: **stable on open (no shrink), corner drag works.** Accepted known limitations (documented in README „Žinoma FL riba: lango resize"):
    1. **FL frame edge drag non-functional** — pressing the edge flashes a cyan line but neither stretches nor shrinks; use the corner to resize.
    2. **Occasional visual glitch** — content transiently detaches from the frame leaving gray empty zones; self-heals by corner-dragging back in and re-stretching.
    - Host auto-snap stays disabled (any snap notify ratchets/caps FL frame). R12-Q4 host-edge-snap relaxed permanently for now; corner constrainer + offscreen preview keep the square. No further #9 work unless reopened.

### #8 — Remove E1 leftovers + emit controller updates only on real value changes (RE-SCOPED) — P0
- **Tier:** `qwen3.8-flash (medium)` — **dropped from high**: call sites mapped, isolated engine+bridge change with clear acceptance.
- **Files:** `Source/Engine/Engine.cpp` (`init` lastSent seeding, `recompute`, `SetAssignActive`/`SetMacroActive`/out-enable), `Source/Bridge/BimbierasPlugin.cpp` (NewTick send path + dead E1 block), `Source/Bridge/BimbierasPlugin.h` (toggles, `reassertTimer_`), `Tests/EngineTests.cpp`, README/GRILLING + GitHub issue #8 body/comment.
- **Overlap:** Engine.cpp with engine batch; BimbierasPlugin.cpp/h with #9 → serialize.
- **Findings — exact call sites (verified in current code):**
  - **Live `OnControllerChanged`: exactly ONE** — `BimbierasPlugin.cpp:337`, inside `NewTick`'s changed-mask loop, gated by `engine_.takeOutChangedMask()` (mask set in `recompute()` only when `sdk != lastSent_[i]`).
  - **Dead E1 resend:** `BimbierasPlugin.cpp:340–352` `#if BIMBIERAS_REASSERT` block (250 ms resend of all active outs; second `OnControllerChanged` at `:349`) + `reassertTimer_` (`BimbierasPlugin.h:94–96`) + toggles (`BimbierasPlugin.h:20–25`). **Both toggles = 0 → compiled out → ZERO active runtime CPU cost. No active leftover resend loop exists.**
  - `BIM_LOG` scaffolding (`BimbierasPlugin.cpp:16–40` + ~10 sites) is a no-op at `BIMBIERAS_DEBUG_LOG=0`.
  - `FHD_KillIntCtrl` (`BimbierasPlugin.cpp:488` RemoveOut, `:499` SetOutCount) = legitimate FL link/automation cleanup on out removal — **KEEP, not E1 leftover.** `OnParamChanged` (plugin's own macro/fader/morph params) is unrelated to controller output.
  - **Real attach-jump source (engine):** `Engine::init` sets `lastSent_[i] = -1` ("force a first send", `Engine.cpp:~63`); `recompute()` emits immediately when enabling a row/macro/out flips `hasFeed` false→true — no macro movement needed. Default rows are inactive → no emission at creation; the jump appears on first enable/attach.
  - Standby fast path intact (`tick`: `!work && !morphGlide_` early return) — locked ~0% CPU passes; `NewTick` itself is required (`FPF_WantNewTick`), not removable.
- **Fix outline:**
  - **(a) Remove dead E1 scaffolding:** delete the `REASSERT` block + `reassertTimer_` + toggle (prevent accidental re-enable). `DEBUG_LOG`/`BIM_LOG` removal optional (harmless at 0).
  - **(b) Emit strictly on real changes:** drop the `lastSent_ = -1` forced first send (seed to the initial computed value); on row/macro/out **enable**, seed `lastSent_` to the current computed SDK value **without emitting** → no plugin-side attach jump; emit only when the value subsequently changes. Freeze (D3, hold on no-feed) unchanged.
  - **(c) Macro-attach contract (document in README/GRILLING + issue #8):** *"Bimbieras emits `OnControllerChanged` only when an out's computed value changes from the last emitted value. Enabling a macro/row/out, opening the editor, or creating an FL link does not itself emit. FL may still apply its cached/current controller value to the target at link time — FL-side, the SDK has no target-value query or link re-arm API. The E1 channel-rack manual-override break remains a documented FL limitation."*
- **Tests:** enable row/macro → no emission until macro moves; init → no emission; real value change → emission; freeze unchanged.
- **Verify:** `build\BimbierasTests.exe` (new emission tests); manual FL 2026 — attach macro to a tuned parameter, enable, no jump until movement; standby CPU ~0%.
- **STATUS 2026-12-23 — ĮGYVENDINTA (lausia vartotojo FL 2026 patikros).** `build.bat` žalias, `BimbierasTests.exe` **1865 / 0** (buvo 1814).
  - (a) **DONE:** `BIMBIERAS_REASSERT` block + `reassertTimer_` + toggle'as ištrinti; `BIMBIERAS_DEBUG_LOG`/`BIM_LOG` **palikti** (R13-Q2 — vartotojo sprendimas).
  - (b) **DONE (plečiama):** `Capacity.h` `kOutNoBaseline = -1`; `Engine::resetOutBaselines()` iš `init()` **ir** `.flp` `pendingFull_` perėmimo; `recompute()` — neaktyvaus outo ir freeze šakos taip pat grąžina baseline'ą į sentinel'ą, todėl **įjungimas/pakartotinis įjungimas po freeze nieko nesiunčia** (ne tik `init` seed, kaip siūlė rev 2).
  - **Papildytas sutarties punktas (R13-Q1, vartotojo sprendimas):** out'as, kuris **jau turi** baseline'ą, įjungus antrą šaltinį (eilutę/macro) arba pakeitus kreivę — **siunčia iškart** (reikšmė iš tiesų pasikeitė; kitaip eilutė atrodytų „mira").
  - (c) **DONE:** sutartis užfiksuota `README.md` „Emisijos taisyklė (#8)" + `GRILLING.md` #8 rezultatas + `ARCHITECTURE.md` §3.1/§3.2 + `SDK-RESEARCH.md`/`SDK-RESEARCH-GENERATOR.md` nuokrypio pastabos.
  - **Neliesta:** `kStateVersion = 4` (v5 → #4), `outVals_`/mirror semantika, D3 freeze, real-time keliai, standby fast path.
  - **Liko vartotojui:** FL 2026 testas (`README.md` checklist „LED + freeze (E2) + emisija (#8)"): prijungus/įjungus taikinys nejuda; pirmas macro judesys atneša **absoliučią** reikšmę (tikras offset neįmanomas — SDK be target query); `.flp` load po pilno FL uždarymo taikinių neperkėlia. **Po patvirtinimo — issue #8 uždarymas** (gh: „C:\Program Files\GitHub CLI\gh.exe issue close 8").

### #5 — Fix curve endpoint Y dragging and enforce exact boundary X values — P1
- **Tier:** `qwen3.8-flash (medium)`.
- **Files:** `Source/UI/CurveEditor.cpp` (`mouseDown`, `mouseDrag`, `hitPoint`, `applyGrid`), `Source/Engine/Engine.cpp` (`SetCurvePoints` — already pins X, verify only), `Tests/EngineTests.cpp` (`testCurvePoints`).
- **Overlap:** CurveEditor with #6; Engine.cpp with engine batch.
- **Root cause (verified):** `mouseDown` guards with `plot_.contains()` — JUCE `Rectangle::contains` excludes right/bottom edges, so the X=1 / Y=0 endpoints can't be grabbed on the boundary; a near-boundary click inserts an interior point instead → residual segment + jumps.
- **Fix outline:**
  - Accept endpoint grabs on/just outside the plot boundary; endpoints win hit-test ties.
  - Guarantee X exactly 0/1 in every path (drag, preset apply, engine clamp).
  - Regression: `SetCurvePoints` near-boundary X (0.999/0.001) → exact 0/1, endpoint Y free, no boundary interior-point injection.
- **Verify:** `build\BimbierasTests.exe`; manual FL 2026 — drag both endpoint Ys, inversion without jumps.
- **STATUS 2026-12-23 — ✅ ĮGYVENDINTA IR UŽDARYTA (FL 2026 patikta, R13 žemiau).** `build.bat` žalias, `BimbierasTests.exe` **1903 / 0** (buvo 1865; nauja `testCurveBoundarySnap`), `BimbierasPreview.exe` → `User/ui-check-r13-5-boundary-760.png` (galai kampuose, vidinis taškas matomu segmentu nuo sienos).
  - **Papildoma šakninė priežastis (ne tik `plot_.contains`):** `mouseDrag` vidinio taško ribų klampas (`hi = galo X − 0.001f`) ir grid snap'as leisdavo **0.999 / 0.001** vidinį tašką — sub-pikselio „pseudo-galą" su rezidualiu segmentu. Tai ir yra issue aprašytas „antras galas, kuris atrodo sukimptas į ašį, bet turi X atstumą".
  - **DONE:** vienas `Curve.h/.cpp` `normalizeCurvePoints()` + `kCurveBoundaryGap = 1/32` (lygus smulkiausiam grid žingsniui) — taikomas **visuose** taškų šaltiniuose: `Engine::SetCurvePoints` (pakeitė rankinį `tmp[0].x=0`/`tmp[n-1].x=1`), `Persistence::treeToState`, `CurvePresets::parse`/`addOrReplace`, `CurveEditor::open` (+ `sendPoints()` jei pakeista) ir `applySelectedPreset`. Vidiniai X **clamp'inami**, ne trinami (`pointCount` stabilus, Y išsaugomas).
  - **DONE (UI):** `mouseDown` dabar hit-test'ina **prieš** ribas (galai sugriebiami ant pat plotės, +4 px prieva; dvigubam klikui prieva netaikoma); įterpimas atmestas krašto juostoje po grid snap'o; vidinio taško drag = **clamp → grid → clamp** (snap'as negali išstumti ant 0/1); galų X suvirinamas **po** `applyGrid` (kaip ir buvo).
  - **Neliesta:** D6/D7 semantika, kreivės piešimas, banko formatas, `kStateVersion = 4` (naujų laukų nėra), #6 (CurveEditor — daromas po #5).
  - **R13 (2026-12-23, po vartotojo FL 2026 patikros):** abiejų galų Y drag nuo pat krašto, invertavimas ir diapazonas — **PATVIRTINTA** („juda normaliai, viskas ok"; `User/2026-12-23_19-09.png`). Likusi pretenzija: `1/32` juosta prie vertikalių sienų buvo negyva (klikas — jokių veiksmų). **Sprendimas (vartotojo pasirinkimas):** klikas juostoje sugriebia artimiausią galą ir tempia jo Y — UI-only pataisymas `CurveEditor::mouseDown`, invariantas (vidinis taškas ne arčiau kaip `kCurveBoundaryGap`) nepažeistas. Regresija: `Tests/UiPreview.cpp` pelės gestų patikros (7, exit code) — `BimbierasPreview.exe` visos `ok`; `BimbierasTests.exe` 1903/0.
  - **STATUS 2026-12-23 — ✅ UŽDARYTA.** FL 2026 pakartotina patikra praėjo sėkmingai: klikas į vertikalų plotės kraštą (ne į kvadratėlį) pradeda to galo tempimą. Deploy patvirtintas (`fc /b` su `build\dist` — no differences, 20:11). GitHub issue **#5 uždarytas** su statuso komentaru (`issues/5#issuecomment-8003834437`).

### #4 — Auto cursor Spin/Inertia redesign (0–100 UI scale optional) — P1
- **Tier:** `qwen4-max (high)` — physics behavior redesign + serialization bump.
- **Files:** `Source/Engine/Engine.cpp` (`tickAutoBall`, `SetSettings` clamps), `Source/Engine/Engine.h` (physics state), `Source/Engine/StateTypes.h` (auto ranges/defaults), `Source/State/Persistence.cpp` (`kStateVersion` → 5, auto clamps), `Source/UI/MorphPanel.cpp` (optional 0–100 UI mapping), `Tests/EngineTests.cpp` (`testAutoBall`, `testSerialization`, `testLegacyVersionsRefused`), README/ARCHITECTURE/GRILLING.
- **Overlap:** Engine.cpp/StateTypes.h with #2/#3/#7; MorphPanel with #1 (quick fix is Theme-only — no conflict).
- **Current behavior (verified):** Spin rotates heading only on bounce; Inertia smooths heading (k=1−exp(−dt/(inertia·0.3))) → at 1 the heading barely turns → wall-stick. Ranges: speed 0.05–2, inertia 0–1, spin −180..180 (D9).
- **Fix outline (per issue body — decisions settled):**
  - Spin → continuous curved trajectory (log/exponential-shaped turn rate, ± direction), not bounce-only rotation.
  - Inertia → physical speed decay/growth after bounce (± values); must never stick at max.
  - **Keep internal engine representation clean (physical units).** 0–100 UI scale is **optional, UI-only** (MorphPanel ValueBox mapping); may be deferred.
  - **Bump .flp v5** (decision 1): no migration; v1–v4 → default via existing version check; update clamps + tests. Overrides D9 defaults — record in GRILLING.
- **Verify:** `build\BimbierasTests.exe` (no wall-stick at max inertia, curved spin path, v5 serialization + legacy refusal); `BimbierasPreview.exe` auto strip; manual FL 2026 feel + CPU.
- **STATUS 2026-12-23 — ✅ UŽDARYTA (FL 2026 patikra sėkminga, „viskas veikia").** `build.bat` žalias, `BimbierasTests.exe` **1921 / 0** (buvo 1903), `BimbierasPreview.exe` → `User/ui-check-r14-4-auto-760.png` + 4 naujos auto juostos gestų patikros (visos `ok`). Deploy patvirtintas (`Get-FileHash` identiškas), GitHub issue **#4 uždarytas** su statuso komentaru (`issues/4#issuecomment-8005035852`), commit `cb43503`. Checklist „Kamuoliukas" + „.flp v5" `[x]`.
  - **Spin:** `autoSpin` dabar **°/s** (−360…360, default 0) — ištisinis krypties sukimas kas tick'ą (lenkta trajektorija ir tarp atsimušimų; + = kairėn/CCW). Atsimušimas **kietas** — heading glodinimo nebėra, wall-stick neįmanomas.
  - **Inertia:** `autoInertia` dabar **−1…1** (default 0.5) — po kiekvieno atsimušimo greičio taikinys = `autoSpeed·(1−0.8·inertia)`, taikinys relaksuoja atgal (τ 0.6 s), greitis glid'ina paskui (τ 0.2 s) → laipsniškas decay/growth + atsistatymas po **kiekvieno** smūgio; ribota [0.2, 1.8]× → nelimpa net prie ±1. Nauja transient būsena `ballSpeed_/ballSpeedTarget_` (seed: init / `.flp` load / Auto ON).
  - **0–100 UI (įgyvendinta, ne atidėta):** MorphPanel ValueBox range'ai 0–100 / −100…100; mapping'as **tik UI** (`speedToUi/uiToSpeed` eksponentinis 0.05–2 u/s, `spinToUi/uiToSpin` eksponentinis ±360 °/s, Inertia tiesinis). Variklis/serializacija fizikiniuose vienetuose.
  - **v5:** `kStateVersion = 5`, clamp'ai atnaujinti, **v1–v4 → default** (testas išplėstas), migracijų nėra. D9 semantika perrašyta — įrašyta `GRILLING.md` „#4".
  - **Neliesta:** #8 emisija, D3 freeze, real-time keliai, standby fast path, 8 locked punktai.
  - **Liko vartotojui:** `install-admin.bat` (UAC — deploy elevacija sesijoje užblokuota politikos) + FL 2026 patikra (checklist „Kamuoliukas (E2/E4 + #4)" + „.flp v5 (#4)"). Po patvirtinimo — issue #4 uždarymas (`"C:\Program Files\GitHub CLI\gh.exe" issue close 4`).
  - **Testų spąstas (įrašytas GRILLING):** 6 `Engine` ant steko viename teste = stack overflow (`Engine` ≈ 168 KB dėl `kCommandRingSize = 512`) — scenarijai pernaudoja variklį per `init()`.

### #7 — Smooth Free/Matrix/Auto mode transitions — P1
- **Tier:** `qwen4-max (high)` — behavior redesign in the morph/glide path (scope narrowed by decision 5).
- **Files:** `Source/Engine/Engine.cpp` (`SetSettings` viewChanged + autoMorphOn toggle, `evaluateSurface`, glide/note-morph interplay), `Source/Engine/Engine.h` (if new transition state), `Tests/EngineTests.cpp` (`testMatrixView`, `testSmoothing*`).
- **Overlap:** Engine.cpp with #2/#3/#4/#5/#8.
- **Scope (decision 5):** glide **only** on Free↔Matrix view switch and Auto on/off. A/B fader + macro knobs stay strictly real-time and cancel any transition.
- **Fix outline:**
  - On view switch / Auto toggle, glide macros from current effective values to the new mode's target over `smoothingMs` (reuse note-morph smoothstep or a dedicated transition).
  - Targets: Matrix→Free = surface evaluation at current cursor; Free→Matrix = hold current macros; Auto on/off = glide if macro drive changes.
  - Direct macro/fader writes cancel instantly (locked real-time baseline preserved).
  - Tests: switch with smoothing>0 glides, with 0 instant; fader/knob takeover cancels.
- **Verify:** `build\BimbierasTests.exe`; manual FL 2026 — Free↔Matrix + Auto toggle with smoothing 500–3000 ms, no jump; knobs/fader instant.
- **STATUS 2026-12-23 — ĮGYVENDINTA + A/B scope extension (laukia vartotojo FL 2026 patikros).** `build.bat` žalias, `BimbierasTests.exe` **1999 / 0** (buvo 1921), preview gestai `ok` (UI nepaliesta).
  - **A/B ↔ Free/Matrix takeover (vartotojo scope extension po FL patikros):** issue #7 antraštė apėmė AB, bet rev 2 sprendimas 5 („faderis real-time") tą išmetė — vartotojas grąžino. **Drive šaltinio sekimas** (`Drive {None,Surface,AB,Note,Knob}`) + `writeMacros(target,src)`: kito šaltinio takeover glid'ina nuo esamų reikšmių, vykstant glide'ui šaltinis retarget'ina (vejasi faderį/žymeklį), steady-state = instant. **Faderis perėmimo metu glid'ina, po to real-time; knobs visada instant** (vartotojo sprendimas). Ball-hold pašalintas — Auto ON skrenda iškart, glide'ą retarget'ina (be pauzės/šuolio). Nauja `testAbSurfaceTakeover`; `testRealtimeMacroFaderRecall`/`testModeTransitionGlide` atnaujinti. Žr. `GRILLING.md` „#7 papildymas".
  - **Nauja transient** `modeGlideActive_/From_/To_/Elapsed_/Duration_` (`Engine.h`): smoothstep per `smoothingMs` nuo esamų efektyvių macro reikšmių į naujo režimo taikinį; 0 = instant; already-at-target praleidžiamas.
  - **Taikiniai:** Matrix→Free = `surfaceValues(cursor)` (naujas const helper'is iš `evaluateSurface`); Free→Matrix = hold (D5 lieka); Auto ON Free = glide'as jei drive'as keičiasi; Auto OFF / Auto ON Matrix = be glide'o. **D5 perraštas Matrix→Free krypčiai** (vartotojo sprendimas 5).
  - **Auto kamuoliukas laukia** ties žymekliu kol glide'as veikia — jokio šuolio pabaigoje; already-at-target → startas iškart.
  - **Real-time takeover:** macro/fader/scenos input'ai + žymeklio drag'as + `applyFader` → `cancelModeGlide()` (šuolis į taikinį, tada tiesioginė reikšmė laimi); note morph / recall perima **be šuolio** nuo esamų; struktūriniai snapshot edit'ai deactivate + instant evaluate; flush / `.flp` load atstato.
  - **Testai:** nauja `testModeTransitionGlide` (12 scenarijų), `testMatrixView` atnaujintas. Spąstai įrašyti GRILLING: Delaunay centras ant įstrižainės; parkavimo glide'as turi būti settled prieš perjungimą.
  - **Neliesta:** serializacija v5 (transient), #8 emisija, D3 freeze, standby fast path.
  - **Liko vartotojui:** `install-admin.bat` (UAC) + FL 2026 patikra (checklist „Smoothing + režimų perjungimai (#7)"). Po patvirtinimo — issue #7 uždarymas.

### #2 — Respect morph smoothing for MIDI snapshot triggers in Matrix mode — P1
- **Tier:** `qwen3.8-flash (medium)`.
- **Files:** `Source/Engine/Engine.cpp` (`startNoteMorph` — drop `morphView == 1 → duration 0`), `Tests/EngineTests.cpp` (`testNoteMorph`, `testMatrixInstantRecall`).
- **Overlap:** Engine.cpp; pair with #3.
- **Fix outline:**
  - Note-triggered recall in Matrix uses Free-mode duration logic (velocity→time or MorphTime).
  - Keep **cell-click** `RecallSnapshot` instant in Matrix (issue preserves it; D5 stays for clicks).
  - Update tests asserting Matrix note-recall instant; add Matrix note-glide test.
- **Verify:** `build\BimbierasTests.exe`; manual FL 2026 — notes in Matrix glide per Time/velocity; cell click instant.

### #3 — Highlight the MIDI-triggered snapshot in Matrix mode — P2
- **Tier:** `qwen3.8-flash (medium)`.
- **Files:** `Source/Engine/StateTypes.h` (transient `selectedSnapshot`), `Source/Engine/Engine.cpp` (set in `startNoteMorph` + `RecallSnapshot`), `Source/UI/SnapshotPanel.cpp/.h` (`refresh` syncs `selected_` from mirror).
- **Overlap:** Engine.cpp/StateTypes.h; pair with #2.
- **Fix outline:**
  - Engine records last recalled/triggered slot → seqlock mirror; `SnapshotPanel::refresh` adopts it (deleted-slot fallback).
  - Field stays **transient** (like `armedScene`) — no serialization needed; v5 bump (decision 1) is allowed but not required here.
  - Test: mirror carries the note-triggered slot.
- **Verify:** `build\BimbierasTests.exe`; `BimbierasPreview.exe` (drive `triggerNote` + `NewTick`, new matrix PNG filename); manual FL 2026.

### #6 — Apply curve presets on selection + resettable INIT curve — P2
- **Tier:** `qwen3.8-flash (medium)`.
- **Files:** `Source/UI/CurveEditor.cpp/.h` (presetCombo onChange, remove `presetApply_`, INIT item + open-time curve), `Tests/UiPreview.cpp` (preset-row shot if needed).
- **Overlap:** CurveEditor with #5 → serialize.
- **Fix outline:**
  - Selecting a preset applies immediately; remove Apply button, reflow row.
  - INIT = curve captured at `open()` (per issue, not a fixed linear default); selecting INIT restores + sends it.
  - Preserve Save (inline name/overwrite/99 cap) + Del; INIT id must not collide with bank ids; keep selection stable across bank edits.
- **Verify:** `BimbierasPreview.exe` preset-row PNG (no Apply, INIT present); manual FL 2026 — select applies, INIT resets, save/delete unchanged.

### #1 — Quick knob-scale alignment fix (full dev editor DEFERRED) — P2
- **Tier:** `qwen3.8-flash (medium)` — isolated 1-file visual fix (decision 4).
- **Files:** `Source/UI/Theme.h` (`drawRotarySlider` knob tick/arc geometry — the "misaligned scales"), `Tests/UiPreview.cpp` (new knob PNG); `Source/UI/MacroPanel.cpp` only if cell layout contributes.
- **Overlap:** Theme.h is disjoint from the engine batch and #9 → **parallel-safe anytime**.
- **Scope:** fix the misaligned knob scales/arc alignment only. **Full dev editor deferred** — issue #1 stays open as backlog with a reduced-scope note; do not build the design-mode tool now.
- **Fix outline:**
  - Compare current knob render vs mockup (`User/Naujas GUI ir jopataisymai.png`) via a new preview PNG; identify the tick/arc misalignment.
  - Correct tick angles/radius/arc start-end in `Theme.h` (E5 already fixed the pointer −π/2 bug; verify ticks share the same angle base).
  - Keep repaint cost flat (locked baseline).
- **Verify:** `BimbierasPreview.exe` new knob PNG vs mockup; manual FL 2026 visual.

## Execution order & file-overlap groups

**Engine.cpp is the hotspot (#2 #3 #4 #5 #7 #8) — never edit it in parallel. BimbierasPlugin.cpp/h shared by #9/#8 — serialize those two.**

1. **#9** (P0, high) — PluginEditor/Bridge resize path.
2. **#8** (P0, medium) — engine emission semantics + Bridge dead-E1 removal (after #9 on BimbierasPlugin.cpp).
3. Engine batch, sequential: **#2 + #3 together** (medium) → ~~**#7**~~ (high) → ~~**#4**~~ (high, v5 bump) — **#4 UŽDARYTAS 2026-12-23** (FL patikta), **#7 ĮGYVENDINTAS 2026-12-23 vartotojo prašymu, aplenkiant #2/#3** (laukia FL patikros).
4. **#6** (medium, CurveEditor) — **#5 UŽDARYTAS 2026-12-23** (FL patikta + R13 krašto juosta), todėl #6 dabar laisvas.
5. **#1** quick scale fix (medium, Theme.h) — **parallel-safe at any point**; full editor deferred.

Each issue: `build.bat` + `build\BimbierasTests.exe` green before moving on; UI changes also `BimbierasPreview.exe` with a **new PNG filename** (media cache serves stale overwrites). Session-end commit/push + HANDOFF update per README convention applies during execution.

### Model tiers (summary)

| Issue | Tier | Priority |
|---|---|---|
| #9 resize | qwen4-max (high) | P0 |
| #8 emission/E1 cleanup | qwen3.8-flash (medium) ↓ | P0 |
| #5 curve endpoints | qwen3.8-flash (medium) | P1 |
| #4 Spin/Inertia + v5 | qwen4-max (high) | P1 |
| #7 mode-transition glide | qwen4-max (high) | P1 |
| #2 Matrix MIDI smoothing | qwen3.8-flash (medium) | P1 |
| #3 Matrix MIDI highlight | qwen3.8-flash (medium) | P2 |
| #6 preset apply + INIT | qwen3.8-flash (medium) | P2 |
| #1 quick scale fix | qwen3.8-flash (medium) | P2 |

## Resolved decisions / open questions

All rev-1 clarifying questions are **resolved** by the finalized decisions above (#1 quick fix, #7 Free/Matrix/Auto only, #4 trust issue body + v5 + optional 0–100, #8 re-scope). No blocking questions remain. Execution-time detail: for #1, confirm visually which scales are misaligned (knob ticks vs arc) from the preview PNG before editing.

## Closing action item

- [x] During execution: mark the **8 still-locked** passed items `[x]` in `README.md` (Note stack, Matrix, ValueBox, Repaint kaina, RMB meniu, A1–A60, Load A/B armed, Mojibake/HiDPI/„Last:"/Patcher Events/standby) — **DONE 2026-12-23 (#4 sesija)**. **.flp item:** re-verify **v5** save/reload (+ v1–v4 → default) after the #4 bump, then mark `[x]` (v4 pass superseded) — **laukia vartotojo FL patikros**. Remaining unchecked map: Tema/logo→#1, Resize→#9 (uždarytas su priimtais trūkumais), LED+freeze→#8, Kamuoliukas→#4 (įgyvendintas, laukia FL), Smoothing→#7, .flp→v5 re-test.

## Tooling note (model selection)

The `agent` subagent tool has **no model or effort parameter** (only subagent_type/prompt/background/isolation); `claude-code`/`codex` adapters use their own fixed settings. **Per-worker model + effort selection is unavailable → switch models manually for execution** (tiers above).
