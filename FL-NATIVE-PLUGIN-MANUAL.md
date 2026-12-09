# FL Studio native plugin — kūrimo manualas

**Paskirtis:** pakartotinis kelias į veikiantį native FL Studio pluginą (DLL, `TCPPFruityPlug`) be naujų tyrimų ir klaidų. Visi faktai čia patvirtinti „Bimbieras“ projekte (2026-12-05…08, FL Studio 2026) arba SDK tyrimuose (`SDK-RESEARCH.md`, `SDK-RESEARCH-GENERATOR.md` — su citatomis). Kuriant kitą pluginą: **perskaityk šį failą + `HANDOFF.md` prieš pradedant**, nereikia iš naujo research'inti SDK.

**Kalba:** dokumentacija lietuviškai, kodas/identifikatoriai angliškai (FL ekosistemos konvencija).

---

## 1. TL;DR — greitas startas

1. Toolset'ai paruošti (§3), projekto skeletas (§4), SDK headeriai iš Barsay repo.
2. Pasirink tipą: **efektas** (mixer) ar **tylus generatorius** (channel rack / Patcher) — §5.
3. Minimalus pluginas: `CreatePlugInstance` eksportas + `Info` + `Gen_Render Length=0` (generatoriui) + `ProcessParam` — §6–8.
4. GUI: JUCE **tik GUI moduliams**, `setOpaque(true)` prieš `addToDesktop` — §10.
5. Build: **Release x64**, `chcp 65001`, oficialus Ninja — §13.
6. Deploy: `Plugins\Fruity\Generators\<Vardas>\` (arba `Effects\`) + **`Plugin.nfo` šalia DLL** — §13.
7. FL: Options → Manage plugins → Find plugins. **Po DLL pakeitimo — pašalinti instanciją ir įkelti iš naujo (arba restartuoti FL).**
8. Testai: unit (be FL) + empirinis checklist FL'e — §15.

---

## 2. Kada native, o kada VST3

- Native DLL kelias **oficialiai nebepalaikomas** (reflex: „no longer available… look into VST/VST3/CLAP“), bet FL 2026 vis dar krauna native DLL. Community headeriai pilni.
- Native pranašumai, ko VST3 negali: **internal controller išėjimai** (tiesioginis „Link to controller → Internal controller“), **tik savo kanalo notos per voice sistemą**, native slide notes, Patcher raudoni Controllers node'ai, gilus host integravimas (`FHD_*`).
- Jei užtenka standartinio instrumento/efekto — VST3 (JUCE wrapper) bus mažiau rizikos. Jei reikia controller generatoriaus ar host-specific integracijos — native.
- Licencija: JUCE naudojamas GPLv3 opcija → pluginas GPL/nekomercinis (arba JUCE komercinė licencija).

## 3. Toolchain (šioje mašinoje patikrintas)

Viskas `C:\Users\eigulys\Documents\AlchemyBridge\tools\` (iš kito projekto, veikia — nereikia nieko instaliuoti iš naujo):

| Įrankis | Kelias / versija | Pastabos |
|---|---|---|
| MSVC | `tools\MSVC\VC\Auxiliary\Build\vcvars64.bat` | 14.44.35207, VS2022 Build Tools layout. SDK MSVC-only. |
| CMake | `tools\cmake-4.4.5-windows-x86_64\bin\cmake.exe` | **nėra PATH'e** — naudoti pilną kelią. |
| Ninja | `tools\ninja-official\v1.13.2\ninja.exe` | **oficialus**, ne w64devkit portas (žr. §14 spąstus). Duoti per `-DCMAKE_MAKE_PROGRAM`. |
| JUCE | 7.0.12 per FetchContent | Veikia su CMake 4.4.5. Atsarginis lokalaus medžio variantas: `tools\JUCE-9.0.4` arba `-DJUCE_LOCAL_PATH=...`. |
| Git | `C:\Program Files\Git\cmd\git.exe` | PATH'e. Reikia FetchContent. |
| FL Studio | `C:\Program Files\Image-Line\FL Studio 2026` | **2026, ne 2025** — seni tyrimai referavo 2025; empiriniai testai parodys skirtumus. |

Kitose mašinose: VS2022 („Desktop development with C++“), CMake ≥3.22, Git, Windows SDK.

## 4. Projekto skeletas

```
Projektas/
├── CMakeLists.txt
├── build.bat                  # vcvars64 + chcp 65001 + cmake --build build
├── install-admin.bat          # install-fl su UAC
├── SDK/                       # Barsay headeriai + .cpp (kompiliuojami tiesiai į DLL)
│   ├── fp_plugclass.h/.cpp, fp_cplug.h/.cpp, fp_def.h,
│   ├── fp_extra.h/.cpp, fp_pathmanager.h/.cpp, generictransport.h
│   └── SDK_documentation/     # HTML docs (nuorodai, ne build'e)
├── Source/
│   ├── Bridge/                # VIENINTELIS sluoksnis, kalbantis su hostu
│   ├── Engine/                # grynas C++17: be FL/JUCE, be heap/lock audio gijoje
│   ├── State/                 # serializacija (ValueTree, GUI thread)
│   └── UI/                    # JUCE GUI
├── Tests/                     # console exe be FL (Engine + State)
└── cmake/Deploy.cmake         # DLL + Plugin.nfo → FL folder
```

SDK šaltinis: https://github.com/Barsay/FL-Studio-SDK-CMake-Template (kopijuoti `SDK/` folderį; atribucija README). Architektūros prototipas: https://github.com/KennyTheBoss05/ModulatorX (GPLv3).

**3 sluoksnių taisyklė** (Bimbieras patvirtinta): Bridge (FL SDK) ↔ Engine (matematika, fiksuoti masyvai, atomics) ↔ UI (JUCE). Engine unit-testuojamas be FL. UI→engine — lock-free pending exchange; engine→UI — seqlock mirror; jokių mutex audio gijoje.

### CMakeLists.txt esmė

```cmake
cmake_minimum_required(VERSION 3.22)
project(Pluginas VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
if(NOT MSVC)
    message(FATAL_ERROR "FL SDK is MSVC-only")
endif()

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 7.0.12
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# SDK .cpp — TIESIAI į DLL (ModulatorX modelis, ne static lib)
add_library(Pluginas SHARED
    SDK/fp_plugclass.cpp SDK/fp_cplug.cpp SDK/fp_extra.cpp SDK/fp_pathmanager.cpp
    Source/Bridge/Plugin.cpp Source/Engine/Engine.cpp ...)
target_include_directories(Pluginas PRIVATE SDK Source)
target_compile_definitions(Pluginas PRIVATE
    JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 JUCE_STANDALONE_APPLICATION=0
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_link_libraries(Pluginas PRIVATE juce::juce_gui_basics juce::juce_data_structures)
set_target_properties(Pluginas PROPERTIES PREFIX "" OUTPUT_NAME "Pluginas_x64" SUFFIX ".dll")
# + Deploy.cmake (install-fl target) + Tests target (be juce_gui_basics)
```

Jokio `juce_add_plugin` wrapperio — tik GUI moduliai. `juce_dsp` nereikia, jei DSP rašai pats.

## 5. Plugin tipas: efektas vs tylus generatorius

| | Efektas | Tylus controller generatorius |
|---|---|---|
| Vieta | Mixer FX slot | **Channel Rack instrumentas** / Patcher |
| Flags | `FPF_Type_Effect` (= `FPF_NewVoiceParams`) | `FPF_Type_FullGen \| FPF_WantNewTick \| FPF_CantSmartDisable \| FPF_NoProcess` |
| Render | `Eff_Render` (pass-through jei tylus) | `Gen_Render` **visada `Length = 0`** |
| Notos | `MIDIIn` + `FHD_WantMIDIInput` (pattern-wide MIDI rizika) | **`TriggerVoice` — tik savo kanalo** notos |
| Deploy | `Plugins\Fruity\Effects\<Vardas>\` | `Plugins\Fruity\Generators\<Vardas>\` |

**Tylus controller generatorius — oficialiai palaikoma FL kategorija** (precedentai: Fruity Keyboard Controller, Fruity Envelope Controller, Control Surface, Dashboard, Automation Clip). „Bimbieras“ tai įrodė praktiškai FL 2026.

Svarbūs faktai:
- `FPF_NoProcess` generatoriams tiesiogiai nepatvirtintas → **`Gen_Render` override'inti ir VISADA `Length = 0`** (Osc3_VC precedentas). Bazinis `TCPPFruityPlug::Gen_Render` tuščias ir `Length` nekeičia — palikti negalima (garbage audio).
- **`FPF_CantSmartDisable` būtinas** tyliam generatoriui: FL smart-disable'ina kanalus be note/audio/automation duomenų; užšaldytų `NewTick`/morph. Render'yje smart disable laikinai off.
- `FPF_Type_HybridGen` / `FPF_UseSampler` / `Voice_Render` — **nenaudoti** (audio streaming į host sampler; reflex nebepatariama).
- `FPF_NewVoiceParams` — **MUST BE USED** (TVoiceParams vietoj seno).
- Kategorizaciją lemia `FPF_Generator` bitas + install folderis (daryti abu).

## 6. Minimalus karkasas

```cpp
#include "fp_cplug.h"

static char sLongName[] = "Pluginas";      // = DLL vardas be _x64
static char sShortName[] = "Plug";
static TFruityPlugInfo gInfo = {
    CurrentSDKVersion, sLongName, sShortName,
    FPF_Type_FullGen | FPF_WantNewTick | FPF_CantSmartDisable | FPF_NoProcess,
    /*NumParams*/ 4, /*DefPoly*/ 0, /*NumOutCtrls*/ 8, /*NumOutVoices*/ 0, {0}
};

class MyPlug : public TCPPFruityPlug {
public:
    MyPlug(int Tag, TFruityPlugHost* Host) : TCPPFruityPlug(Tag, Host, gDLLInstance)
    { Info = &gInfo; }
    void _stdcall Gen_Render(PWAV32FS, int& Length) override { Length = 0; }
    void _stdcall NewTick() override { /* engine.tick(dt); OnControllerChanged... */ }
    int _stdcall ProcessParam(int Index, int Value, int RECFlags) override { /* §8 */ }
    void _stdcall GetName(int Section, int Index, int Value, char* Name) override { /* §7 */ }
    // + Dispatcher, SaveRestoreState, TriggerVoice... pagal poreikį
};

extern "C" __declspec(dllexport) TFruityPlug* _stdcall
CreatePlugInstance(TFruityPlugHost* Host, int Tag) { return new MyPlug(Tag, Host); }
```

- Eksportas `_stdcall`, `.def` nereikia. `Info` **privalo** būti validus prieš grąžinant instanciją.
- `DllMain` įsiminti `HINSTANCE` (reikia `TCPPFruityPlug` konstruktoriui).
- `LongName` = DLL vardas; `ShortName` trumpas label'ams.

## 7. Internal controller išėjimai (Out)

Mechanizmas (identiškas efektams ir generatoriams):
1. `Info.NumOutCtrls = N` — **fiksuotas apkrovos metu, augti virš jo neįmanoma**. Registruok iš karto maksimalų skaičių (Bimbieras: 60).
2. `GetName(FPN_OutCtrl, Index, …)` — išėjimo vardas. **Tuščias vardas = FL slotą ignoruoja/slepia**; FL klausia vardų link'inimo metu → aktyvūs slotai gali kisti runtime („+“ logika): paslėpti slotai tuščiais vardais, atidengus — pavadinti.
3. `NewTick()` (mixing thread, prieš mixed tick): `PlugHost->OnControllerChanged(HostTag, Index, Value)`.
   - **`Value` ∈ 0..FromMIDI_Max (2^30, 30-bit)** — ne legacy 0..65536. `value_float * (1<<30)`.
   - Siųsk **tik pasikeitusius** (dirty-check) → standby ~0% CPU.
4. Trynimas: `PlugHost->Dispatcher(HostTag, FHD_KillIntCtrl, Index, Index)` — nutraukia FL link'us + automatizaciją (UI įspėjimas). Po vardų pasikeitimo: `FHD_NamesChanged, 0, FPN_OutCtrl`.
5. FL pusėje vartotojas riša: dešinys klavišas ant taikinio → Link to controller → Internal controller → pluginas → out. Patcher'yje — raudoni Controllers node'ai.

**Svarbu: SDK neturi API, išvardijančio, kokie taikiniai pririšti prie išėjimo.** Vienintelis link'ų call — `FHD_KillIntCtrl`. Pluginas gali rodyti tik savo vidinį mapping (kurie macro/šaltiniai maitina out), ne FL pusės taikinių.

## 8. Parametrai (automatizuojami)

- `Info.NumParams`; indeksai **stabilūs** per versijas (FL automatizacija juos įsimena). Neaktyvius parametrus slėpki tuščiu `GetName(FPN_Param)` vardu.
- `FPD_GetParamInfo` → `PI_Float` (paprastas kelias).
- **`ProcessParam(Index, Value, RECFlags)`** — dvi konvencijos:
  - `REC_FromMIDI` (32): `Value` ∈ 0..FromMIDI_Max → `v = Value * FromMIDI_Div` (1/2^30).
  - be `REC_FromMIDI`: `Value` = **float bit-cast** (`memcpy` į int32, ne cast!).
  - `REC_GetValue` → grąžinti dabartinę reikšmę ta pačia konvencija, kurios prašo hostas.
  - `REC_UpdateValue` → rašyti į engine; **`REC_InternalCtrl` (2048) filtruoti** (feedback apsauga — reflex tutorial).
  - `REC_ShowHint` → `ShowHintMsg_Percent(v*100, 100)` arba `ShowHintMsg("S5")`.
- Vidiniai pakeitimai (ne iš hosto) → `PlugHost->OnParamChanged(HostTag, Index, floatBitCast)` **iš GUI gijos** (queue + flush per editor timer / `Idle_Public`; ne iš mixing thread).
- Neautomatizuojami pakeitimai → `Dispatcher(HostTag, FHD_SetDirty, 0, 0)`.
- Laikas: `FPD_SetSamplesPerTick` (Value = float bit-cast) + `FPD_SetSampleRate` → `dt = spt/sr`. **Vidinį akumuliuotą laiką**, ne song position (atsparus pattern loop reset'ui — ModulatorX pitfall). `FPD_Flush` → nutraukti smoothing/envelope continuity.

## 9. Notos generatoriui (voice sistema)

- **`TriggerVoice(PVoiceParams, SetTag)`** — note-on (piano roll + live keyboard, **tik savo kanalo**). Grąžinti unikalų handle (fiksuotas slotų masyvas, be `new` audio kelyje — `std::atomic_flag` slotai tinka).
- **Note numerio `TVoiceParams` neturi** — tik `Pitch` centais: `note = 60 + lround(InitLevels.Pitch / 100)` (C5 = MIDI 60; `MiddleCFreq` „tuned around C5“). **FL 2025+ voice levels pokytis → empiriškai tikrinti** (Bimbieras „Last:“ indikatorius tam ir yra).
- Velocity: `PlugHost->Voice_ProcessEvent(SetTag, FPV_GetVelocity, 0, 0)` → float 0..1 (bit-cast); fallback `VolumeToVelocity(InitLevels.Vol)` (`fp_extra.h`).
- `Voice_Release` = note-off, `Voice_Kill` = atlaisvinti. Pattern vs live: `FPV_GetInfo` → `TVoiceInfo.Flags & VoiceInfo_FromPattern`.
- `InitLevels` — note-on reikšmės; `FinalLevels` — nuolatinei moduliacijai (**slide notes** bonus native generatoriams — efektai to negali).
- `MIDIIn` generatoriams — antrinis, neišsiaiškintas kelias; pagrindinis — voice sistema. `FPF_GetNoteInput` „not used yet“ — neveikiantis kelias efektams.
- Patcher'yje notos teka žaliais **Events** link'ais nuo „From FL Studio“; auto-routing į instrument slot'ą nepatvirtintas — empirinis testas. FX slot'ui: MIDI Out channel + port procedūra (žr. `SDK-RESEARCH-GENERATOR.md` §6).

## 10. GUI (JUCE tik GUI)

- Moduliai: `juce_gui_basics` + `juce_data_structures` (serializacijai). Jokio plugin wrapperio.
- **Lazy init**: `FPD_ShowEditor` (GUI thread) → `juce::initialiseJuce_GUI()` (refcount tarp instancijų) → `editor->addToDesktop(0, parentHWND)` → `EditorHandle = editor->getWindowHandle()`. Hide: `removeFromDesktop` + `shutdownJuce_GUI` kai refcount 0.
- **`setOpaque(true)` (+ `setWantsKeyboardFocus(true)`) PRIEŠ `addToDesktop` — BŪTINA.** Be jo JUCE sukuria layered/skaidrų langą: DAW persišviečia pro „kadrą“, GUI trumpam pasirodo kampe ir išnyksta. Patvirtinta FL 2026 (ModulatorX daro tą patį).
- `Idle_Public` gali būti tuščias — JUCE pats pump'ina žinutes (ModulatorX patirtis).
- UI↔engine: 30 fps timer skaito seqlock mirror; UI rašo per atomics/command ring. **Jokių host call'ų iš mixing thread** (išskyrus `OnControllerChanged` iš `NewTick` — tai dokumentuotas kelias).
- **Laisvas lango dydis** `[dokumentuota; FL empirinis testas laukia]`: `Dispatcher(FPD_WindowMinMax)` → užpildyti `RECT*` (Index): Left/Top = min plotis/aukštis, Right/Bottom = max; `POINT*` (Value) = resize žingsnis (1,1 = laisvas). Grąžinti 1. Host-driven resize: JUCE pats atnaujina komponento dydį per `WM_WINDOWPOSCHANGED` → `handleMovedOrResized` (patikrinta JUCE 7.0.12 kode); atsarginis `GetClientRect` sync timer'yje. Plugin-driven resize (kampinis `ResizableCornerComponent`) → `Dispatcher(FHD_EditorResized)`, kad FL pritaikytų savo rėmelį. Default/min/max dydžiai turi tilpti į layout.
- **RMB parametrai iš channel rack** `[dokumentuota; FL empirinis testas laukia]`: custom GUI neatidengia FL parametro meniu automatiškai — reikia `PlugHost->Dispatcher(HostTag, FHD_ShowStandardParamMenu, paramIndex, 0)` ant RMB (Link to controller / Create automation / Edit events). Be jo parametrai automatizuojami tik per Patcher. JUCE: perimti `mouseDown` su `e.mods.isPopupMenu()` (subklasė `MenuSlider`/`MenuButton`).
- **Mojibake spąstai** `[patvirtinta kode 2026-12-08]`: MSVC be `/utf-8` skaito šaltinį kaip sistemos ANSI koduotę (cp1257 LT) → UTF-8 „—“/„→“ UI eilutėse rodomi iškraipyti. Sprendimas: `target_compile_options(... PRIVATE /utf-8)` + dekoratyvinius simbolius keisti ASCII. (Build `chcp 65001` — atskiras dalykas, žr. §13.)
- `AlertWindow` trynimui su įspėjimu (FL link'ai bus nutraukti) — gera praktika.

## 11. Threading modelis (audio gija be heap/lock)

Patikrintas Bimbieras modelis:
- **Engine būsena**: POD, fiksuoti masyvai (compile-time talpos), jokių `new`/`std::vector` audio kelyje.
- **UI→engine struktūriniai pakeitimai**: SPSC command ring (fiksuotas, power-of-two, `atomic` head/tail, release/acquire). Full → drop, GUI resyncs from mirror.
- **Host/GUI→engine reikšmės**: MPSC atomics (`atomic<float>` + dirty bitmask `fetch_or`). Last-writer-wins.
- **Engine→UI**: seqlock mirror (`atomic<uint32_t>` seq: odd=writing, even=stable; GUI retry ≤8).
- **Full state load** (`SaveRestoreState`): atskiras `alignas(64)` pending slot + `atomic<bool>` ready.
- **Vieno įvykio MPSC** (pvz. note trigger): supakuoti į vieną `atomic<uint64_t>` (last-writer-wins semantiškai tinka chord'ams).
- `NewTick` — mixing thread `(M)`; `TriggerVoice`/`ProcessParam` — `(GM)` (GUI arba mixer) → **visi input keliai turi būti MPSC-safe**, ne SPSC.
- Dirty-check standby: nieko nepasikeitus + smoothing konvergavęs (ε) → early return, ~0% CPU.

## 12. Serializacija (.flp / .fst)

- `SaveRestoreState(IStream*, BOOL Save)` — **GUI thread**.
- Formatas: **`[int32 blockSize][ValueTree bytes]`** (SDK docs patarimas: versija + bloko ilgis → nežinomas versijas galima praleisti).
- `ValueTree` → `MemoryOutputStream` → `IStream::Write`; atgal `Read` → `ValueTree::readFromData`.
- Versijos politika: `version < 1 || version > kCurrent → false` (laikyti default'us); **senos versijos kraunamos su trūkstamų laukų default'ais** (Bimbieras v1→v2 taip migravo).
- POD↔ValueTree konversijos tik `State/` sluoksnyje; engine be JUCE.
- Kaukės >32 bitų → `int64` (`juce::var` palaiko; senas int32 skaitosi be praradimų).
- Dydžio limitas (pvz. 16 MB) — apsauga nuo sugadintų srautų.

## 13. Build ir deploy

### Build
```bat
rem build.bat
call "...\tools\MSVC\VC\Auxiliary\Build\vcvars64.bat"
chcp 65001 >nul
"...\tools\cmake-4.4.5-windows-x86_64\bin\cmake.exe" --build "%~dp0build" %*
```
Konfigūracija (vieną kartą, irgi su `chcp 65001`):
```bat
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release ^
  "-DCMAKE_MAKE_PROGRAM=...\tools\ninja-official\v1.13.2\ninja.exe"
```
- **Tik Release** — FL nekrauna Debug DLL (MSVC Debug CRT).
- **`chcp 65001` būtinas**, jei kelyje yra ne ASCII (pvz. „Žirnis“): CMake `build.ninja` rašo konsolės koduote; su cp1257 ninja header-deps sulūžta → amžinas full rebuild.
- **Oficialus Ninja**, ne w64devkit portas.
- Rezultatas: `build\dist\Pluginas_x64.dll`. Eksportą patikrink: `dumpbin /exports` (pilnas kelias į MSVC `dumpbin.exe`, jei ne PATH'e).

### Deploy
- Folderis: `C:\Program Files\Image-Line\FL Studio 2026\Plugins\Fruity\Generators\<Vardas>\` (generatoriai) arba `...\Effects\<Vardas>\` (efektai). **Folderio vardas = DLL vardas** (be `_x64`).
- **Šalia DLL privalomas `Plugin.nfo`** (pvz. `ps_vendorname=<Vardas>`). Be jo FL 2026 nuskenuoja DLL kaip VST ir neatidaro „unknown reason“. Patvirtinta empiriškai.
- `Program Files` → **admin teisės**: `install-admin.bat` (UAC) arba `cmake --build build --target install-fl` iš elevated shell.
- FL: **Options → Manage plugins → Find plugins** (su „Verify plugins“).
- **Po DLL pakeitimo: pašalinti FL instanciją ir įkelti iš naujo arba restartuoti FL** — senas DLL lieka atmintyje.

## 14. Spąstų registras (visi patvirtinti praktiškai)

| Spąstas | Simptomas | Sprendimas |
|---|---|---|
| Trūksta `Plugin.nfo` | FL „unknown reason“, rodo kaip VST | DLL + `Plugin.nfo` į `Generators\<Vardas>\` |
| JUCE be `setOpaque(true)` | DAW persišviečia, GUI mirga kampe ir dingsta | `setOpaque(true)` + `setWantsKeyboardFocus(true)` prieš `addToDesktop` |
| cp1257 + ne ASCII kelias | Kiekvienas build = full rebuild | `chcp 65001` prieš cmake; oficialus Ninja |
| w64devkit Ninja | Tas pats amžinas rebuild | Oficialus Ninja 1.13.2 per `CMAKE_MAKE_PROGRAM` |
| Debug build | FL nekrauna DLL | Tik Release |
| Bazinis `Gen_Render` | Garbage audio / neapibrėžtas bufferis | Override + `Length = 0` visada |
| Smart disable | Morph/controller'ai užšąla idle kanale | `FPF_CantSmartDisable` |
| `REC_InternalCtrl` nefiltruojamas | Feedback loop | `ProcessParam` ignoruoti `REC_InternalCtrl` writes |
| Legacy 16-bit Out skalė | Taikiniai juda neteisingai | 30-bit: `v * (1<<30)` (`FromMIDI_Max`) |
| `near`/`far` identifikatoriai | MSVC klaidos (Windows.h makrosai) | Nevadinti kintamųjų `near`/`far` |
| `%PATH%` cmd grandinėje | Praranda MSVC kelius | `%PATH%` išskleidžiamas PRIEŠ vcvars; nenaudoti `set PATH=%PATH%;...` po `call vcvars` toje pačioje eilutėje |
| Senas DLL FL atmintyje | Pakeitimai „neveikia“ | Pašalinti instanciją / restartuoti FL |
| Song position morph laikui | Loop reset sujaukia morph | Vidinis akumuliuotas laikas iš samples-per-tick |
| `ProcessParam` float cast | Reikšmės šiukšlės | `memcpy` bit-cast, ne `static_cast` |

## 15. Testavimo strategija

**Unit testai (be FL, console exe):** Engine + State sluoksniai atskirai — mapping, kreivės, morph, smoothing konvergencija + standby dirty-check, talpos, trynimo jungčių valymas, serializacijos roundtrip + versijų migracija, ring overflow. Bimbieras: 212 patikrų. Tai pigus ir greitas feedback — **rašyti prieš FL testus**.

**Empirinis FL checklist (ko unit testais neįmanoma):**
1. Įkrovimas kaip instrumentas/efektas; jokio garbage audio.
2. Out link'ai: taikiniai juda, automation record, nėra feedback.
3. **Dinaminis Out atidengimas** (tuščias→pavadintas vardas) — svarbiausias nežinomas; fallback: visi matomi iš karto.
4. Patcher raudoni node'ai; Events routing notoms.
5. Standby ~0% CPU; smart-disable.
6. .flp save/reload; .fst preset; versijų migracija.
7. HiDPI / lango skalavimas.
8. Notų mapping (C5=60 per oktavas), velocity, pattern vs live.
9. Slide notes (bonus, be pažado).

**Kaip nesugaišti kreditų:** empirinius klausimus fiksuoti dokumentuose su `[patvirtinta kode]` / `[dokumentuota]` / `[neišsiaiškinta]` žymomis (žr. `SDK-RESEARCH*.md`); naujoje sesijoje **neperrašyti tyrimų iš naujo** — skaityti dokumentus. Vartotojo FL testų rezultatus iškart fiksuoti `HANDOFF.md` / `GRILLING.md`.

## 16. Darbo tvarka su AI agentu (šio projekto modelis)

1. **`HANDOFF.md`** — sesijos įžanga: būsena, komandos, kodo žemėlapis, aplinka. Nauja sesija pradeda nuo jo.
2. **`GRILLING.md`** — frontier klausimų ratai: agentas renka faktus pats (SDK/web), **sprendimus priima vartotojas** (`Taip` = priima rekomendaciją). Nieko neimplementuoti be patvirtinimo; scope pakeitimai — nauju ratu.
3. **`ARCHITECTURE.md`** — patvirtinta architektūra + checklist + rizikos.
4. **`SDK-RESEARCH*.md`** — faktai su citatomis ir pasitikėjimo žymomis.
5. Auto-memory (agento): projekto tapatybė, build spąstai, GUI spąstai — atnaujinti po kiekvienos sesijos.
6. Etapavimas: MVP (minimalus veikiantis) → empiriniai vartotojo testai → pataisymai → 2 etapo funkcijos pagal užfiksuotus sprendimus.

## 17. Šaltiniai

- Barsay SDK template: https://github.com/Barsay/FL-Studio-SDK-CMake-Template (headeriai + `SDK_documentation` + Osc3_VC/Saw_VC/InternalController_VC pavyzdžiai)
- ModulatorX: https://github.com/KennyTheBoss05/ModulatorX (JUCE GUI-only + `addToDesktop` modelis)
- tonikasoft/fpsdk (Rust): https://github.com/tonikasoft/fpsdk / https://docs.rs/fpsdk (papildomi docs)
- FL manualai: `channelrack.htm`, `automation_internal.htm`, `plugins/Patcher.htm`, `plugins/Fruity Keyboard Controller.htm`, `plugins/Fruity Envelope Controller.htm`, `app_opt.htm` (smart disable)
- Forumas: `t=137669` (Scott smart disable), `t=339278` (Barsay Patcher bridge), `t=76662` (C5 root), `t=199515` (hybrid generators)
- Šio projekto tyrimai su verbatim citatomis: `SDK-RESEARCH.md`, `SDK-RESEARCH-GENERATOR.md`

---

*Šis manualas — „Bimbieras“ projekto šalutinis produktas (2026-12-08). Atnaujinti, kai FL testai patikrins naujus faktus ar atsiras naujų spąstų.*
