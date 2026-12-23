# FL Studio native SDK tyrimas — „Bimbieras" kaip TYLUS GENERATORIUS (channel rack instrumentas)

**Data:** 2026-12-07
**Tikslas:** patikrinti, ar „Bimbieras" (native C++17 x64 DLL, TCPPFruityPlug + JUCE tik GUI) gali būti kraunamas kaip **instrumentas (channel rack generatorius)** arba Patcher'yje, nors jis **negamina jokio garso** — tik internal controller reikšmes ir note-on trigger'intus snapshot recall'ui. Tai papildymas ankstesniam tyrimui (`SDK-RESEARCH.md`), kuris nagrinėjo efekto (mixer slot) kelią.
**Metodas:** tik web fetch/search ir GitHub repozitorijų skaitymas (`api.github.com` medžiai + `raw.githubusercontent.com` failai). Joks kodas nerašytas, niekas neklonuota ir nekompiliuota. Vienintelis šio tyrimo failas — šis dokumentas.

**Pagrindiniai šaltiniai:**
- Barsay template: https://github.com/Barsay/FL-Studio-SDK-CMake-Template — `SDK/fp_plugclass.h`, `SDK/fp_def.h`, `SDK/fp_cplug.h`, `SDK/fp_cplug.cpp`, `SDK/fp_extra.h`, `SDK/fp_extra.cpp`, `SDK/SDK_documentation/doc/*` (ypač `gettingstarted/plugintypes.html`, `processing.html`, `voices.html`, `messages.html`, `constants.html`, `fruityplug.html`, `fruitypluginfo.html`, `levelparams.html`, `installation.html`, `gettingstarted/creating.html`), `Examples/Osc3_VC/testplug.cpp`, `Examples/Saw_VC/testplug.cpp`
- tonikasoft/fpsdk (Rust): https://github.com/tonikasoft/fpsdk — `src/lib.rs`, `src/voice.rs`; docs mirror: https://docs.rs/fpsdk/latest/fpsdk/
- ModulatorX: https://github.com/KennyTheBoss05/ModulatorX (architektūros prototipas; efektas, ne generatorius — žr. `SDK-RESEARCH.md`)
- FL Studio online manual: `channelrack.htm`, `generator_plugins.htm`, `automation_internal.htm`, `pianoroll.htm`, `app_opt.htm`, `envsettings_audio.htm`, `plugins/wrapper.htm`, `plugins/Patcher.htm`, `plugins/Fruity Keyboard Controller.htm`, `plugins/Fruity Envelope Controller.htm`, `plugins/Fruity Formula Controller.htm`, `plugins/Fruity NoteBook.htm`, `plugins/Dashboard.htm`, `plugins/Control Surface.htm`
- Image-Line forumas: `t=137669` (Scott apie smart disable), `t=199515` (hybrid generators, reflex), `t=339278` (Barsay Patcher eksperimentas), `t=76662` (C5 root note)

**Svarbi šaltinių būklės pastaba:** Barsay repo `SDK/SDK_documentation/doc/gettingstarted/plugintypes.html` yra **nepilnas** (932 baitai, nutrūksta ties „Generators are divided into two more"). Pilno teksto kopijos nerasta (grep.app 429, kitų mirror'ų paieška nedavė rezultatų) — [neišsiaiškinta]. Tačiau full/hybrid generatorių skirtumas pilnai padengtas `fp_plugclass.h` komentarais, `constants.html`, `processing.html` ir `fruityplug.html`. Image-Line forumas be login rodo tik pirmą įrašą + fragmentus; Scott'o citata apie smart disable atkurta per paieškos ištrauką (žr. 4 skyrių).

**Pasitikėjimo žymos:** `[patvirtinta kode]` — patikrinta tikrame kode; `[dokumentuota]` — SDK headerių komentarai / SDK_documentation / Image-Line staff forumas / oficialus manualas; `[neišsiaiškinta]` — nepavyko patikrinti, spėlioti negalima.

---

## 1. Tylus generatorius: ar tai įmanoma?

### Atsakymas

**Taip — tylus controller generatorius yra ne tik įmanomas, tai yra oficialiai palaikoma FL Studio pluginų kategorija.** FL Studio manualas tiesiogiai sako, kad Channel Rack'e gyvena instrumentai, kurie kuria garsą, **ir „internal generators that control automation"**. Image-Line turi bent 4 tokius native pluginus: **Fruity Keyboard Controller**, **Fruity Envelope Controller**, **Control Surface**, **Dashboard** (legacy) + **Automation Clip** kanalai. Jie visi kraunami į Channel Rack kaip generatoriai ir negamina audio.

Dėl flagų:
- **`FPF_Generator` (1) + `FPF_NewVoiceParams` (1<<21)** — būtini; `FPF_Type_FullGen` combo jau juos abu turi (+ `FPF_GetNoteInput`). Tai „standalone generator" kelias, kur hostas kviečia `Gen_Render`.
- **`FPF_NoProcess` (1<<6) generatoriams — tiesiogiai NEPATVIRTINTA** [neišsiaiškinta]. Flago komentaras mini tik `FPF_WantNewTick` ir „special visual plugins (Fruity NoteBook)" (efektus); SDK docs `constants.html` kartoja tą patį. Ar FL gerbia `FPF_NoProcess` generatoriui ir niekada nekviečia `Gen_Render` — šaltiniuose nėra. **Bet tai nesvarbu praktiškai**, nes yra dokumentuotas, kode patvirtintas fallback'as:
- **`Gen_Render` su `Length = 0`** — `processing.html`: „this value is a maximum in Gen_Render. The generator may choose to generate less samples than Length specifies. In this case, Length has to be set to the actual amount of samples that were generated before the function returns." Oficialus `Osc3_VC` pavyzdys tiksliai tai daro, kai nėra voice'ų: `Length = 0; // nothing to render, so tell it`. Tai reiškia „sugeneravau 0 sample'ų" — švarus, dokumentuotas tylos signalas hostui. CPU kaina — vienas tuščias kvietimas per bufferį (jokio sample apdorojimo). **Rekomendacija: implementuoti `Gen_Render` su `Length = 0` VISADA, net jei `FPF_NoProcess` nustatytas** — jei hostas `Gen_Render` vis dėlto kvies, pluginas vis tiek tylus; jei nekvies — dar geriau.
- **`FPF_WantNewTick` (1<<5)** — įjungia `NewTick()` prieš kiekvieną mixed tick'ą; controller reikšmių stūmimo kanalas (žr. 5 skyrių).
- **`FPF_CantSmartDisable` (1<<23)** — apsauga nuo smart disable (žr. 4 skyrių); controller generatoriui, kuris turi likti gyvas be audio, tai rekomenduojamas guard'as.

**Ką reiškia kiti generatorių flagai/laukai controller-style generatoriui:**
- **`FPF_Type_FullGen`** = `FPF_Generator | FPF_GetNoteInput | FPF_NewVoiceParams` — „for a full standalone generator (Gen_Render)". **Tai teisingas pasirinkimas „Bimbieras".** `constants.html`: „Use this to create a standalone generator (Gen_Render gets called by the host). This is a combination of FPF_Generator and FPF_NoteInput".
- **`FPF_Type_HybridGen`** = `FPF_Type_FullGen | FPF_UseSampler` — „for an hybrid generator (Voice_Render)". Hybrid generatorius stream'ina voice'us į **hosto samplerį** (`FPF_UseSampler` komentaras: „'hybrid' generator that will stream voices into the host sampler (Voice_Render)"); `Voice_Render` „only called when FPF_UseSampler was specified". Tai audio generatoriams (hostas tvarko envelope'us/pan/vol). „Bimbieras" to nereikia. Be to, reflex (Site Admin) 2019-02 forume `t=199515` rašo (fragmentas, login siena): „Please don't make any new hybrid generator plug…" — panašu, kad hybrid generatorių nebepatariama kurti [dokumentuota — fragmentas].
- **`FPF_UseSampler` (1<<2)** — atskiras flagas, įjungia `Voice_Render` kelią; nenaudoti.
- **`FPF_RenderVoice` (1<<1)** — „(not used yet)" — nenaudoti.
- **`DefPoly`** — „preferred (default) max polyphony (Fruity manages polyphony) (0=infinite)". FL pats valdo polifoniją/voice stealing'ą; `FPE_MaxPoly = 1` event'as praneša, kai max poly pasikeičia („only interesting for standalone generators"); `FPD_KillAVoice = 6` — „(in case the mixer was eating way too much CPU) the plugin is asked to kill its weakest voice… (not used yet)". Osc3/Saw pavyzdžiuose `DefPoly = 0` („infinite"). „Bimbieras" note→snapshot recall'ui paprasčiausia last-note-wins logika pačiame `TriggerVoice`; `DefPoly = 0` saugus default'as (FL vis tiek valdo voice'us). Ar `DefPoly = 1` duotų pageidaujamą monofoninį elgesį — empirinis testas.
- **`NumOutVoices`** — „number of internal output voices". Tai **VFX („voice effects")** pluginų išėjimai (Patcher note procesoriai, `FPF_VFX = 1<<26`), naudojami per `TriggerOutputVoice` / `OutputVoice_*` host callback'us. „Bimbieras" voice'ų neišduoda → **`NumOutVoices = 0`**.
- **`FPF_GetNoteInput` (1<<4)** — komentaras „plugin accepts note events (not used yet, but effects might also get note input later)" yra **pasenęs/painus**: jis įeina į `FPF_Type_FullGen` combo, ir generatoriai akivaizdžiai gauna notas per voice sistemą (`TriggerVoice`). „not used yet" greičiausiai reiškia note input **efektams**. Generatoriui šis flagas ateina su combo ir papildomai nieko nekeičia [patvirtinta kode — combo; dokumentuota — docs].

### Įrodymai

**Channel Rack manualas** (https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/channelrack.htm, verbatim):
> „The **Channel Rack** holds [instruments](generator_plugins.htm) that create sound and internal generators that control [automation](automation_internal.htm). Every pattern has access to all instruments in the rack."

**Internal controller manualas** (`automation_internal.htm`, verbatim):
> „Internal controller plugins, either effects such as the Fruity Peak Controller or generators like an Automation Clip, can be used to move FL Studio and plugin controls automatically."
> „**Load an internal controller** (optional) - You can skip this step if you are creating an **Automation Clip** OR linking to an external **MIDI Controller**. Otherwise, load an internal controller somewhere in your project. Some internal controllers load as effects in the Mixer and others as generators in the Channel Rack, see the list above."

**Fruity Keyboard Controller manualas** (`plugins/Fruity Keyboard Controller.htm`):
- Puslapio antraštė: „Fruity Keyboard Controller - **Generator**"; breadcrumb: „INSTRUMENTS / GENERATORS".
> „Load Fruity Keyboard Controller in the [Channel Rack](../channelrack.htm)."
> „**Fruity Keyboard Controller** generates automation data to control modulation targets (knobs, sliders etc.) from Piano roll or a live MIDI input."
> „**Fruity Keyboard Controller - Note** - Automation data depends on values assigned to each note via the Note Mapping Controls…"
> „**Fruity Keyboard Controller - Velocity** - Automation data depends on the note velocity. The actual note played does not matter only velocity is passed."

Tai tiesioginis „Bimbieras" analogas: native, tylus, channel rack generatorius, note/velocity → internal controller išėjimai.

**Fruity Envelope Controller manualas** (`plugins/Fruity Envelope Controller.htm`):
- Antraštė „Fruity Envelope Controller - Generator", breadcrumb „INSTRUMENTS / GENERATORS".
> „Load Fruity Envelope Controller in the [Channel Rack](../channelrack.htm)."
> „**Fruity Envelope Controller** generates automation data to control modulation targets (interface knobs, sliders etc.) from the [Piano roll](../pianoroll.htm) or live keyboard/MIDI input."
> „**[Envelope]** - Keys trigger an envelope."
> „The Keyboard Mapping maps MIDI note number to an output envelope value between 0 and 1."
> „There are **8 articulators** per plugin." / „When the Envelope Controller is loaded in the Channel Rack it will appear as 8 x Articulator options on the 'Link to controller' Right-click dialog…"

8 articulatoriai = 8 internal controller išėjimai, note-trigger'inti — dar artimesnis „Bimbieras" (note→snapshot, keli išėjimai) precedentas.

**Flagai ir combo** — `SDK/fp_plugclass.h` (verbatim):
```cpp
const int FPF_Generator         =1;        // plugin is a generator (not effect)
const int FPF_RenderVoice       =1 << 1;   // generator will render voices separately (Voice_Render) (not used yet)
const int FPF_UseSampler        =1 << 2;   // 'hybrid' generator that will stream voices into the host sampler (Voice_Render)
const int FPF_GetNoteInput      =1 << 4;   // plugin accepts note events (not used yet, but effects might also get note input later)
const int FPF_WantNewTick       =1 << 5;   // plugin will be notified before each mixed tick (& be able to control params (like a built-in MIDI controller) (see NewTick))
const int FPF_NoProcess         =1 << 6;   // plugin won't process buffers at all (FPF_WantNewTick, or special visual plugins (Fruity NoteBook))
const int FPF_NewVoiceParams    =1 << 21;  // MUST BE USED - tell the host to use TVoiceParams instead of TVoiceParams_Old
const int FPF_CantSmartDisable  =1 << 23;  // plugin can't be smart disabled
const int FPF_VFX               =1 << 26;  // is VFX plugin

// useful combo's
const int FPF_Type_Effect       =FPF_NewVoiceParams;                                      // for an effect (Eff_Render)
const int FPF_Type_FullGen      =FPF_Generator | FPF_GetNoteInput | FPF_NewVoiceParams;   // for a full standalone generator (Gen_Render)
const int FPF_Type_HybridGen    =FPF_Type_FullGen | FPF_UseSampler | FPF_NewVoiceParams;  // for an hybrid generator (Voice_Render)
const int FPF_Type_Visual       =FPF_NoProcess | FPF_NewVoiceParams;                      // for a visual plugin that doesn't use the wave data
```
Šaltinis: https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/fp_plugclass.h

**`constants.html`** (SDK docs, verbatim):
> **FPF_NoProcess** (1 shl 6): „The plugin won't process buffers at all (FPF_WantTick, or special visual plugins (Fruity NoteBook))"
> **FPF_CantSmartDisable** (1 shl 23): „(FL 7.0) Tells the host that this plugin can't be smart disabled"
> **FPF_Type_FullGen**: „Use this to create a standalone generator (Gen_Render gets called by the host). This is a combination of FPF_Generator and FPF_NoteInput"
> **FPF_Type_HybridGen**: „Use this to make a hybrid generator (Voice_Render is called to generate a voice). This is a combination of FPF_Type_FullGen and FPF_UseSampler"
> **FPF_Type_Visual**: „Use this to define a purely visual plugin, that doesn't process any audio data. This is the same as FPF_NoProcess"

**`Gen_Render` / `Eff_Render` / `Voice_Render` skyrimas** — `SDK_documentation/doc/fruityplug.html` (verbatim):
> **Gen_Render (M)**: „Called by the host to generate a voice for a full generator (**FPF_UseSampler was not specified**). … **Length** (var integer / int &): The number of samples in the buffers. If the generator creates less samples than this, it needs to set Length to the amount of samples it actually created."
> **Eff_Render (M)**: „Called by the host to apply an effect to some audio data **if the plugin is an effect (FPF_Generator was not specified)**."
> **Voice_Render (GM)**: „Render a voice (**only called when FPF_UseSampler was specified** in the info structure)"

**`processing.html`** (verbatim):
> „The Length parameter in Gen_Render serves a somewhat different purpose than in Eff_Render. It still specifies how many samples are in the buffers for each channel, just like in Eff_Render. But this value is a maximum in Gen_Render. The generator may choose to generate less samples than Length specifies. In this case, Length has to be set to the actual amount of samples that were generated before the function returns."

**Osc3_VC tylus fallback'as** — `Examples/Osc3_VC/testplug.cpp` (verbatim):
```cpp
TFruityPlugInfo PlugInfo = {
    CurrentSDKVersion,
    "osc3_VC",
    "Osc3",
    FPF_Type_FullGen,
    NumParamsConst,
    0  // infinite
    };
...
void _stdcall TTestPlug::Gen_Render(PWAV32FS DestBuffer, int &Length)
{
    if (VoiceList.GetCount() == 0)
        Length = 0;       // nothing to render, so tell it
    else
    { ... }
}
```
Šaltinis: https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/Examples/Osc3_VC/testplug.cpp

**Svarbu — `TCPPFruityPlug` bazinis `Gen_Render` yra TUŠČIAS ir `Length` nekeičia** (`SDK/fp_cplug.cpp`, verbatim):
```cpp
void _stdcall TCPPFruityPlug::Gen_Render(PWAV32FS DestBuffer, int &Length)
{
}
```
T.y. „Bimbieras" **privalo pats override'inti `Gen_Render` ir nustatyti `Length = 0`** (arba zero-fill'inti bufferį) — bazinė implementacija to nedaro, ir palikus ją hostas gautų neapibrėžtą bufferio turinį. Taip pat bazinis `TriggerVoice` grąžina `0`, `Voice_Render` grąžina `0` (= `FVR_Ok`), `MIDIIn`/`NewTick` tušti. [patvirtinta kode]

Papildomas pagalbinis metodas efektams (ne generatoriams) — `SkipRendering` (`fp_cplug.cpp`): „// to safely skip a rendering (for plugins that don't render)" — `memmove` source→dest. Generatoriams analogas yra `Length = 0`.

**`TFruityPlugInfo`** (`fp_plugclass.h`, verbatim):
```cpp
typedef struct {
    int SDKVersion;    // =CurrentSDKVersion
    char *LongName;    // full plugin name (should be the same as DLL name)
    char *ShortName;   // & short version (for labels)
    int Flags;         // see FPF_Generator
    int NumParams;     // (maximum) number of parameters, can be overridden using FHD_SetNumParams
    int DefPoly;       // preferred (default) max polyphony (Fruity manages polyphony) (0=infinite)
    int NumOutCtrls;   // number of internal output controllers
	int NumOutVoices;  // number of internal output voices
    int Reserved[30];  // set to zero
} TFruityPlugInfo, *PFruityPlugInfo;
```
(Pastaba: senesnė `fruitypluginfo.html` docs versija `NumOutVoices` dar neturi — laukas naujesnis, susijęs su VFX.)

### Pasitikėjimas
- Tylus controller generatorius kaip kategorija egzistuoja ir yra oficialiai palaikoma: **[dokumentuota]** (channelrack.htm, automation_internal.htm, FKC/FEC manualai) — native FL pluginai tai daro.
- `FPF_Type_FullGen` + `Gen_Render` kelias, `Length = 0` tylos signalas: **[patvirtinta kode]** (Osc3_VC) + **[dokumentuota]** (processing.html, fruityplug.html, constants.html).
- `FPF_NoProcess` gerbiamas generatoriams (Gen_Render nekviečiamas): **[neišsiaiškinta]** — todėl `Length = 0` fallback'as privalomas.
- `FPF_CantSmartDisable` reikalingumas: **[dokumentuota]** (žr. 4 skyrių), praktiškai netestinta.
- Hybrid/Sampler keliai netinka controller generatoriui: **[patvirtinta kode + dokumentuota]**; reflex „don't make new hybrid" — **[dokumentuota, fragmentas]**.

---

## 2. Precedentai

### Atsakymas

**Native FL precedentų yra daug ir jie tiesioginiai:** Fruity Keyboard Controller ir Fruity Envelope Controller — tylūs controller **generatoriai** Channel Rack'e; Control Surface — tylus controller pluginas, kraunamas **ir kaip instrumentas, ir kaip efektas** („there is no difference"); Dashboard — legacy controller generatorius; Automation Clip — tylus automation generatorius. **Community native controller generatorių GitHub/KVR paieškomis nerasta** [neišsiaiškinta] — community native pluginai reti (ModulatorX yra efektas; Barsay „parameter bridge" Patcher'yje — irgi be `FPF_Generator`). SDK pavyzdžiai: `Osc3_VC`/`Saw_VC` — full generatoriai (su audio), `InternalController_VC` — controller **efektas** (`FPF_Type_Effect | FPF_Type_Visual`).

### Įrodymai

| Pluginas | Tipas / kategorija (manual) | Kur kraunamas | Garsas? | Įvestis | Šaltinis |
|---|---|---|---|---|---|
| **Fruity Keyboard Controller** | „Fruity Keyboard Controller - Generator", INSTRUMENTS / GENERATORS | Channel Rack | Ne (automation data) | Piano roll + live MIDI; Note/Velocity → internal controllers | `plugins/Fruity Keyboard Controller.htm` |
| **Fruity Envelope Controller** | „… - Generator", INSTRUMENTS / GENERATORS | Channel Rack | Ne (automation data) | Piano roll / live keyboard; „Keys trigger an envelope"; 8 articulators | `plugins/Fruity Envelope Controller.htm` |
| **Control Surface** | INSTRUMENTS / EFFECTS (abi) | Channel Rack **arba** Effect slot **arba** Patcher | Ne (controls only) | Mouse/touch; „Keyboard - A clickable MIDI controller" | `plugins/Control Surface.htm` |
| **Dashboard** | INSTRUMENTS / GENERATORS | (loading instructions nėra) | Ne | „legacy plugin… For new projects use Control Surface" | `plugins/Dashboard.htm` |
| **Automation Clip** | generatorius („Automation Clip Generator - Holds automation shapes…") | Playlist clip track / channel | Ne | Drawn envelope | `generator_plugins.htm`, `automation_internal.htm` |
| **Fruity Formula Controller** | HTML title „… - Generator" (legacy), breadcrumb **MIXING & EFFECTS** | **Mixer FX Slot** („Load Fruity Formula Controller in a Mixer FX Slot.") | Ne | a/b/c knobs, formulės; ne notos | `plugins/Fruity Formula Controller.htm` |
| **Fruity NoteBook** | „Fruity NoteBook - **Text Effect**", MIXING & EFFECTS | Mixer (efektas) | Ne (RTF užrašai) | — | `plugins/Fruity NoteBook.htm`; `FPF_NoProcess` komentaras mini NoteBook |
| **VFX** (Color Mapper, Key Mapper, Keyboard Splitter, Level Scaler, Envelope, Sequencer, Note Mapper) | „Patcher Voice Effects Plugins" | **Tik Patcher** („VFX can't be used in FL Studio Channel or Effects slots") | Ne (note processing) | Piano roll notos per Events | `plugins/Patcher.htm` |
| **Osc3_VC / Saw_VC** (SDK) | `FPF_Type_FullGen` | Channel Rack | Taip (osc/saw) | `TriggerVoice` | `Examples/*/testplug.cpp` |
| **InternalController_VC** (SDK) | `FPF_Type_Effect \| FPF_Type_Visual` | Mixer/Patcher | Ne | parametrai | `Examples/InternalController_VC/TestPlug.cpp` |
| **ModulatorX** (community) | `FPF_NewVoiceParams \| FPF_WantNewTick` (efektas) | Mixer effect slot | Ne (be audio trigger režimo) | MIDIIn / audio / tempo | `SDK-RESEARCH.md` 6 skyrius |
| **Barsay bridge** (community, 2026-02) | `FPF_NoWindow \| FPF_WantNewTick \| FPF_NoProcess \| FPF_GetNoteInput` (be Generator) | Patcher | Ne | ProcessParam | forumas `t=339278` |

**Control Surface — dvigubas krovimas** (verbatim):
> „**Add a Control Surface** - The default Patcher loads with a single Control Surface, to add additional Control Surfaces drag from the **Browser > Plugin database > Visual > Control Surface** and drop on the [Channel Rack] an [Effect slot] or Patcher."
> „1. Add a **Control Surface** control as an Instrument or Effect (there is no difference)."

Tai įrodo, kad FL native tylus controller pluginas gali būti priimamas ir instrumento, ir efekto vietoje. Kokie flagai tai leidžia — Control Surface uždaras, nežinoma [neišsiaiškinta]; bet „Bimbieras" užtenka generatoriaus kelio.

**Dashboard** (verbatim):
> „The **Dashboard** allows you to create software interfaces to control external MIDI hardware (keyboards, mixers, samplers, etc) or you can link controls to [internal targets] to bring together a range of commonly tweaked knobs in one place."
> „Dashboard is a **legacy plugin**, retained for compatibility with older projects. **For new projects use [Control Surface]**."

reflex „Internal Controllers" tutorial (2007, cituotas `SDK-RESEARCH.md`) mini Dashboard kaip internal controller pavyzdį: „Dashboard doesn't seem to do anything specific to let FL know that the internal controllers have changed…".

**VFX — native note procesoriai be audio** (Patcher manual, verbatim):
> „**VFX Color Mapper** - Control up to 16 independent generators/instruments (or groups of generators) using the 16 note colors of the Piano roll."
> „**VFX Keyboard Splitter** - Split the Piano roll or keyboard zones into 16 separate outputs."
> „**VFX Level Scaler** - Scale Note Properties as received from the Piano roll."
> „VFX can't be used in FL Studio Channel or Effects slots so they are not generally made visible in the plugin lists."

VFX naudoja `FPF_VFX` (1<<26) + `NumOutVoices` + `TriggerOutputVoice` (`fp_plugclass.h`: „// output voices (VFX "voice effects")"). Tai alternatyvus native kelias apdoroti notas Patcher'yje, bet „Bimbieras" nori Channel Rack'o → VFX netinka (nematomas plugin listuose).

**Community paieškos ribotumas:** GitHub repo search („FL Studio SDK") grąžino daugiausia triukšmą + Barsay/tonikasoft/ModulatorX; grep.app code search (`FPF_WantNewTick`) buvo rate-limited (429); Reddit „[dev] IMGUI in a native FL Plugin" (2025) nepasiekiamas (403/JS); KVR forumas 403. **Vieno viešo community native controller generatoriaus (su `FPF_Generator` + `NumOutCtrls`) rasti nepavyko** — [neišsiaiškinta]. Tai nereiškia, kad tokių nėra; reiškia, kad „Bimbieras" bus ankstyvas šio kelio išbandytojas, ir empiriniai testai (žr. Verdiktą) būtini.

### Pasitikėjimas
- FL native tylūs controller generatoriai (FKC, FEC, Control Surface, Dashboard, Automation Clip): **[dokumentuota]** (oficialūs manualai).
- Jų tikslūs `Info.Flags` — **[neišsiaiškinta]** (uždaras kodas).
- Community native controller generatorius: **[neišsiaiškinta]** (nerasta).
- SDK pavyzdžių flagai: **[patvirtinta kode]**.

---

## 3. Notų įvestis generatoriui

### Atsakymas

**Native generatorius notas gauna per VOICE SISTEMĄ, ne per `MIDIIn`:** hostas kviečia **`TriggerVoice(PVoiceParams VoiceParams, intptr_t SetTag)`** kiekvienai note-on (piano roll ir live keyboard), **`Voice_Release(Handle)`** note-off, **`Voice_Kill(Handle)`** kai voice'ą reikia atlaisvinti. Abu SDK generatorių pavyzdžiai (`Osc3_VC`, `Saw_VC`) naudoja **tik** šį kelią — **jokio `MIDIIn`, jokio `FHD_WantMIDIInput`** juose nėra.

- **Generatorius gauna TIK SAVO KANALO notas.** Piano roll priklauso kanalui; voice'ai trigger'inami tame kanale. Tai priešingybė efektui su `FHD_WantMIDIInput`, kuris (ModulatorX patirtis) gauna „pattern sequencer MIDI" iš kitų kanalų.
- **Note numerio `TVoiceParams` NETURI** — tik `Pitch` (centais). **Atskaitos taškas: `Pitch = 0` ↔ C5 (middle C, MIDI note 60).** SDK kode tai patvirtinta: `fp_extra.h` `#define MiddleCFreq 523.251130601197` su komentaru „// freq for middle C5", o `GetStep_Cents` komentaras — „tuned around C5". FL piano roll C5 = MIDI 60 (forumas). Tad **MIDI note number ≈ 60 + `InitLevels.Pitch` / 100** (suapvalinus). Tikslų mapping'ą rekomenduojama patikrinti empiriškai (žr. testus), ypač FL 2025, kur „the way levels (especially pitch) is used in the receiving plugin was changed" (Patcher manual).
- **Velocity:** `FPV_GetVelocity` per `PlugHost->Voice_ProcessEvent(voiceTag, FPV_GetVelocity, …)` grąžina float 0..1 („this is computed from InitLevels.Vol", „should be called from trigger method"); arba SDK helperis **`VolumeToMIDIVelocity(float Volume)`** → 0..127 (log kreivė). Tai „Bimbieras" velocity→morph-time mapping'ui.
- **Pattern vs live:** `FPV_GetInfo` užpildo `TVoiceInfo`, kurio `Flags` turi **`VoiceInfo_FromPattern = 1` — „voice is received from score, not played live"**. Tad galima atskirti piano roll notas nuo live klaviatūros.
- **`MIDIIn` generatoriams:** docs `MIDIIn`/`FHD_WantMIDIInput` **neriboja** plugin tipo („The plugin either wants to be notified about MIDI messages (for processing or filtering)…"), o `FHD_SmartDisable` komentaras net mini „mainly for generators, so they can get MIDI input". Bet **kokie MIDI message'ai realiai pasiekia generatorių per `MIDIIn` (ar savo kanalo notos, ar live, ar pattern-wide) — [neišsiaiškinta]**. Patikrintas, dokumentuotas generatoriaus notų kelias yra `TriggerVoice`; `MIDIIn` generatoriui — antrinis, empiriškai tikrintinas kelias (pvz., CC/pitch bend, kurie voice sistemoje neateina).
- **Ar `MIDIIn` kviečiamas su `FPF_NoProcess`?** Tiesioginio patvirtinimo nėra [neišsiaiškinta]. `FPF_NoProcess` pagal komentarą liečia **bufferių processing'ą** („won't process buffers at all"), o `MIDIIn` gating'as yra tik `FHD_WantMIDIInput` — tad teoriškai nepriklauso. Efektams tai patvirtinta praktiškai (Barsay bridge su `FPF_NoProcess` Patcher'yje; ModulatorX istoriškai), generatoriams — testas.

### Įrodymai

**Voice callback'ai** — `SDK/fp_plugclass.h` (verbatim):
```cpp
    // voice handling
    virtual TVoiceHandle _stdcall TriggerVoice(PVoiceParams VoiceParams, intptr_t SetTag) = 0;  // (GM)
    virtual void _stdcall Voice_Release(TVoiceHandle Handle) = 0;  // (GM)
    virtual void _stdcall Voice_Kill(TVoiceHandle Handle) = 0;  // (GM)
    virtual int _stdcall Voice_ProcessEvent(TVoiceHandle Handle, intptr_t EventID, intptr_t EventValue, intptr_t Flags) = 0;  // (GM)
```
`(GM)` = called from GUI arba mixer thread.

**`voices.html`** (verbatim):
> „**TriggerVoice** — This is the first voice function that will get called by FL Studio. The plugin has to create a new voice (allocate memory) when this is called. FL Studio provides a pointer to a TVoiceParams structure. … The result of this function is going to be used in the other functions as the identifier of the voice. … Don't forget to save the SetTag parameter. It's needed when you want to call voice functions in the host class (see TFruityPlugHost). Check out the voice information codes to retrieve any relevant info about the newly triggered voice. These include FPV_GetLength, FPV_GetColor, FPV_GetVelocity and FPV_SetLinkVelocity."
> „**Voice_Release** — This function signals that a specified voice … should enter the releasing state. This is a note off in midi terms."
> „**Voice_Kill** — When FL Studio has no more need for a voice … it will call this function. You need to free all memory that you allocated for this voice in the TriggerVoice function."

**Osc3_VC `TriggerVoice`** (verbatim):
```cpp
TVoiceHandle _stdcall TTestPlug::TriggerVoice(PVoiceParams VoiceParams, int SetTag)
{
    PPlugVoice Voice;
    // create & init
    Voice = new TPlugVoice;
    Voice->HostTag = SetTag;
    for (int n = 0; n < nOsc; n++)
        Voice->Pos[n] = 0;
    Voice->Params = VoiceParams;
    Voice->State = 1;   // start the attack envelope
    // add to the list
    VoiceList.AddTail(Voice);
    return (TVoiceHandle)Voice;
}
```
**Saw_VC** — `FPF_Type_FullGen`, `DefPoly = 0` („infinite polyphony"), `NumOutCtrls = 0`; `TriggerVoice`/`Voice_Release`/`Voice_Kill` implementuoti, `Voice_ProcessEvent` grąžina 0; **`MIDIIn`/`FHD_WantMIDIInput`/`NewTick`/`OnControllerChanged`/`FPN_OutCtrl` — nėra**. Šaltiniai: `Examples/Osc3_VC/testplug.cpp`, `Examples/Saw_VC/testplug.cpp`.

**`TVoiceParams` / `TLevelParams`** (`fp_plugclass.h`, verbatim):
```cpp
// NEW VERSION (all floats), USE THESE
typedef struct {
    float Pan;    // panning (-1..1)
    float Vol;    // volume/velocity (0.0 = -inf dB .. 1.0 = 0 dB) - note: can go above 1.0!
    float Pitch;  // pitch (in cents) (semitone=Pitch/100)
    float FCut;   // filter cutoff (0..1)
	float FRes;   // filter Q (0..1)
} TLevelParams, *PLevelParams;

typedef struct {
    TLevelParams InitLevels;
    TLevelParams FinalLevels;
} TVoiceParams, *PVoiceParams;
```
`levelparams.html`: „The final levels are the initial (voice) levels altered by the channel levels. … the initial levels are made to be checked once the voice is triggered, while the other ones are to be checked every time". **Note-on reikšmėms naudoti `InitLevels`, nuolatinei moduliacijai (slide) — `FinalLevels`.**

**`TVoiceInfo` + `VoiceInfo_FromPattern`** (`fp_plugclass.h`, verbatim):
```cpp
// see FPV_GetInfo
typedef struct {
	int Length;
	int Color;
	float Velocity;
	int Flags;
	int Reserved[8];
} TVoiceInfo, *PVoiceInfo;

// TVoiceInfo.Flags
const int VoiceInfo_FromPattern	=1;	// voice is received from score, not played live
```
**Note number lauko nėra** — note numerį reikia išvesti iš `Pitch`.

**FPV_ kodai** (`fp_plugclass.h`, verbatim):
```cpp
const int FPV_GetLength         =1;     // retrieve length in ticks (not reliable) in Result (-1 if undefined)
const int FPV_GetColor          =2;     // retrieve color (0..15) in Result, can be mapped to MIDI channel
const int FPV_GetVelocity       =3;     // retrieve note on velocity (0..1) in Result (typecast as a float) (this is computed from InitLevels.Vol)
const int FPV_GetRelVelocity    =4;     // retrieve release velocity (0..1) in Result (typecast as a float) (to be called from Voice_Release) …
const int FPV_GetRelTime        =5;     // retrieve release time multiplicator (0..2) in Result (typecast as a float) (to be called from Voice_Release) …
const int FPV_SetLinkVelocity   =6;     // set if velocity is linked to volume or not (in EventValue)
const int FPV_GetInfo 			=7; 	// retrieve info about the voice (some of which also available above) (PVoiceInfo in EventValue)
```
Host pusės kvietimas: `virtual int _stdcall Voice_ProcessEvent(intptr_t Sender, intptr_t EventID, intptr_t EventValue, intptr_t Flags) = 0;` („Sender=voice tag" — t.y. `SetTag`, išsaugotas `TriggerVoice`).

**Pitch atskaita — C5** (`SDK/fp_extra.h`, verbatim):
```c
// freq for middle C5
#define MiddleCFreq 523.251130601197
const double MiddleCMul = (float)0x10000000*MiddleCFreq*(float)0x10;
```
`SDK/fp_cplug.cpp` (verbatim):
```cpp
// get the speed step to go through the LFO table at a given pitch (cents) (tuned around C5)
int TCPPFruityPlug::GetStep_Cents(int Pitch)
{
    return (int)(PitchMul * exp(NoteMul*Pitch));
}
```
FL piano roll C5 = MIDI 60: forumas `t=76662` — PW69: „FL uses C5 as the root note and all notes are r…" (fragmentas); paieškos ištrauka iš to paties thread'o: „In piano roll FL uses C5 as the root note. MIDI Middle C ( MIDI Note 60) = C5". KVR `t=299240` antraštė: „FL Studio has C5 root/midle note insted of C3. Why?" (pilnas tekstas 403). **[dokumentuota + patvirtinta kode — MiddleCFreq/„tuned around C5"; tiksli Pitch→note mapping FL 2025 empiriškai tikrintina]**

**Velocity helperiai** (`SDK/fp_extra.h` + `fp_extra.cpp`, verbatim):
```cpp
// translate FL voice volume to linear velocity (0..1)
float VolumeToVelocity(float Volume);
// translate FL voice volume to linear velocity (0..127)
float VolumeToMIDIVelocity(float Volume);
```
```cpp
float VolumeToVelocity(float Volume)
{
	return InvLogVol(Volume*10, 261*10/127);
}
float VolumeToMIDIVelocity(float Volume)
{
	return InvLogVol(Volume*10, 261*10/127) * 127;
}
```

**Tik savo kanalo notos** — `pianoroll.htm` (verbatim):
> „The Piano roll sends note and automation data to [plugin instruments] associated with the Piano roll's Channel. This process is known as 'sequencing'."

`channelrack.htm` (verbatim):
> „**Each line** in the Channel Rack belongs to a single Channel and the associated sequence data will only play the Channel instrument on the same line."

`docs.rs/fpsdk` crate docs (verbatim):
> „Generators are seen as channels by the user (like the SimSynth and Sytrus). The main reason to make something a generator is that it needs input from the FL Studio pianoroll (although there are other reasons possible)."

fpsdk `Notes` struktūros komentaras (papildomas patvirtinimas, kad generatorius turi „savo" kanalą): „Channel number. `None` for plugin's channel, or selected channel if plugin is an effect."

**Live keyboard** — `generator_plugins.htm` (verbatim):
> „FL Studio listens in 'Omni' mode so any connected controller will play the selected channel. If you have **more than one controller** you can use these to **simultaneously play separate instrument channels**."

T.y. live MIDI groja **pasirinktą** kanalą → to kanalo generatoriaus `TriggerVoice`. `channelrack.htm` papildomai: „Live MIDI input to the Channel will continue to play regardless of the switch mode as mute/solo applies only to Step Sequencer and Piano roll playback."

**MIDIIn docs** (`fruityplug.html`, verbatim):
> „The host will call this when there's new MIDI data available. This function is only called when the plugin has called the Dispatcher of PlugHost with the id FHD_WantMIDIInput and value 1."

`constants.html` `FHD_WantMIDIInput`: „The plugin either wants to be notified about MIDI messages (for processing or filtering), or wants to stop being notified about them. Value tells the host whether the plugin want to be notified or not (1 to be added to the list of plugins that are notified, 0 to be removed from the list)" — **tipo apribojimo nėra**.

**BONUS — slide notes veikia native generatoriams!** `pianoroll.htm`: „The following **ONLY applies to native FL Studio instruments.** … Slide notes have a small triangle drawn at the start of the note." `processing.html`: „Take care to always check the levels of a voice before rendering, as FL Studio can change those at any time (for example: when the user chooses to slide a note up or down)." Tai reiškia: „Bimbieras" **kaip generatorius** galėtų gauti FL slide/portamento notų pitch interpoliaciją per `FinalLevels.Pitch` (ko efektas negali — `SDK-RESEARCH.md` 4 skyrius). Potencialus papildomas morph valdymo šaltinis; empiriškai tikrintina. Taip pat per-voice `FCut`/`FRes` (Mod X/Y) galima perprasminti kaip custom parametrus: `FPD_UseVoiceLevels = 7` („return 2 if the plugin supports the per-voice level Index, but for another function (then check FPN_VoiceLevel)") + `FPN_VoiceLevel = 4`. [dokumentuota]

### Pasitikėjimas
- `TriggerVoice`/`Voice_Release`/`Voice_Kill` kaip generatoriaus notų kelias, be `MIDIIn`: **[patvirtinta kode]** (Osc3_VC, Saw_VC) + **[dokumentuota]** (voices.html, fruityplug.html).
- Tik savo kanalo notos + live „selected channel": **[dokumentuota]** (pianoroll.htm, channelrack.htm, generator_plugins.htm, fpsdk docs).
- Note numeris iš `Pitch`, C5=0/MIDI 60: **[patvirtinta kode]** (MiddleCFreq, „tuned around C5") + **[dokumentuota]** (forumas); tiksli mapping FL 2025 — empirinis testas.
- Velocity (`FPV_GetVelocity`, `VolumeToMIDIVelocity`), `VoiceInfo_FromPattern`: **[patvirtinta kode]**.
- `MIDIIn` generatoriams (kokie message'ai) ir su `FPF_NoProcess`: **[neišsiaiškinta]**.
- Slide notes generatoriui: **[dokumentuota]**, praktiškai netestinta.

---

## 4. Smart disable

### Atsakymas

**Taip — tylus generatorius bus smart-disable'inamas, kai negauna jokių duomenų**, ir tai sustabdo jo processing'ą (įskaitant, praktine išvada, `NewTick`/`MIDIIn` mixing kelyje). FL smart disable taisyklė (Scott, Site Admin): **„FL Studio actively disables anything not being fed note, audio or automation data."** Manualas: „disable effects & instruments **when they are not making any sound**" / „Stops FL Studio processing the plugin when inactive".

„Bimbieras" atveju:
- **Kol groja notos** — kanalas „fed note data" → gyvas → `TriggerVoice` + `NewTick` veikia.
- **Po paskutinio note-off**, kai nėra notų/audio/automation — kanalas tampa idle → smart disable → **morph interpoliacija ar GUI knob'ų pokyčiai nebebūtų stumiami per `NewTick`** (kol kas nors nepažadina). Tai blogai controller generatoriui, kuris turi likti gyvas.
- **Teisingas guard'as: `FPF_CantSmartDisable` (1<<23)** — „(FL 7.0) Tells the host that this plugin can't be smart disabled". Statinis, deklaratyvus, nereikia runtime logikos.
- **Dinaminė alternatyva: `FHD_SmartDisable = 34`** — „(FL 7.0) The plugin asks FL to enable or disable smart disabling. **This is mainly for generators, so they can get MIDI input (if applicable)**. Value holds the switch (0=off, 1=on)". T.y. generatorius, gavęs live MIDI, gali paprašyti FL išeiti iš smart disable (`Dispatcher(HostTag, FHD_SmartDisable, 0, 0)`), kad toliau gautų MIDI. Šis komentaras taip pat **patvirtina, kad smart disable blokuoja MIDI input generatoriams**. „Bimbieras" su `FPF_CantSmartDisable` šito dynamic žingsnio greičiausiai nereikės, bet tai dokumentuotas atsarginis mechanizmas.
- **Render'yje smart disable laikinai išjungtas** — „smart Disable is active only during live playback, it is temporarily disabled when rendering." Tad export'o metu `NewTick`/controller automation veiks net be guard'o; guard'as reikalingas **live playback**.
- **`FPF_NoProcess` ir smart disable sąveika — [neišsiaiškinta]**: ar `FPF_NoProcess` pluginai (pvz., Fruity NoteBook) apskritai smart-disable'inami, šaltiniuose nėra. `FPF_CantSmartDisable` nuo to nepriklauso ir yra saugus pasirinkimas.
- Native pluginams wrapper meniu „CPU > Smart disable" switch'as egzistuoja („All controls are common to all plugins (FL native & VST)"), bet „Settings/Processing" tab'ai (įskaitant „Allow smart disable") — **tik VST/AU**. Tad native pluginui patikimiausias valdymas yra per flagus (`FPF_CantSmartDisable`), ne per wrapper settings.

### Įrodymai

**Scott (Site Admin), forumas `t=137669` (2015-07-13)** — pilnas post'as už login sienos; citata atkurta per web paieškos ištrauką iš to thread'o (Scoox post'as, cituojantis Scott):
> „Scott wrote: **FL Studio actively disables anything not being fed note, audio or automation data.**"

Tiesioginiame fetch'e matomas tik fragmentas „Scott wrote:FL Studio actively disables anythin…" — tad citatos pilnas tekstas remiasi paieškos ištrauka [dokumentuota — staff citata, su šaltinio prieinamumo išlyga].

**`app_opt.htm`** (verbatim):
> „**Smart Disable** - Enable **Smart disable** on the Audio Settings **and then** run the **Tools Menu > Macros** Switch smart disable for all plugins. This will disable effects & instruments when they are not making any sound and can decrease CPU usage significantly."
> „**NOTE:** Smart disable can interfere with some plugins, including those that are time-based, envelope based or for long-decaying effects. Issues such as audio cutting out, not starting at the expected time, or timing out of sync. … Also, smart Disable is active only during live playback, it is temporarily disabled when rendering."

**`envsettings_audio.htm`** (verbatim):
> „**Smart disable** - Globally disables both instruments and effects, when inactive, to reduce CPU load. **NOTE:** This option works in conjunction with each plugin's Wrapper Smart disable switch setting. It **ONLY works** on wrappers that have their 'Smart Disable' settings switched ON. … **NOTE:** Smart Disable is active only during live playback, it is temporarily disabled when rendering."

**`plugins/wrapper.htm`** (verbatim):
> „**Smart disable** - Stops FL Studio processing the plugin when inactive. This can dramatically reduce CPU load, in certain projects."
> „The **Wrapper** is a software interface/layer between instrument / effect plugins and FL Studio. **All controls are common to all plugins (FL native & VST)**, while the **plugin options** (7) only appear on Wrappers hosting VST format plugins."
> „**Allow smart disable** - When deselected '**Smart disable**' will not be applied to the plugin." (Processing tab — „These options are only available when using VST/AU plugins")

**Flagai / dispatcher** — `SDK/fp_plugclass.h` (verbatim):
```cpp
const int FPF_CantSmartDisable  =1 << 23;  // plugin can't be smart disabled
const int FHD_SmartDisable      =34;    // plugin asks FL to exit or enter smart disabling (if currently active), mainly for generators when they get MIDI input (switch in Value)
```
`constants.html` (verbatim):
> **FPF_CantSmartDisable**: „(FL 7.0) Tells the host that this plugin can't be smart disabled"
> **FHD_SmartDisable**: „(FL 7.0) The plugin asks FL to enable or disable smart disabling. This is mainly for generators, so they can get MIDI input (if applicable). Value holds the switch (0=off, 1=on)"

**Ką smart disable sustabdo** — tiesioginio „NewTick/MIDIIn sustoja" patvirtinimo nėra; išvada iš „Stops FL Studio processing the plugin when inactive" + `FHD_SmartDisable` („so they can get MIDI input" — t.y. be exit'o MIDI negauna) + Scott taisyklės. **[dokumentuota + praktinė išvada; tikslus NewTick elgesys idle kanale — empirinis testas]**

### Pasitikėjimas
- Smart disable taisyklė („not being fed note, audio or automation data"): **[dokumentuota]** (Scott, Site Admin; citata per paieškos ištrauką).
- Tylus idle generatorius bus disable'inamas; render'yje smart disable off: **[dokumentuota]** (manualai).
- `FPF_CantSmartDisable` kaip guard'as: **[dokumentuota]** (header + constants.html); praktiškai netestinta.
- `FHD_SmartDisable` semantika (0=off/1=on, „mainly for generators… MIDI input"): **[dokumentuota]**.
- `FPF_NoProcess` × smart disable sąveika; ar tiksliai `NewTick` sustoja: **[neišsiaiškinta]**.

---

## 5. `NewTick` / `OnControllerChanged` iš generatoriaus

### Atsakymas

**Taip — mechanizmas identiškas efektui.** `NewTick()` komentaras ir docs nurodo tik `FPF_WantNewTick`, be plugin tipo apribojimo; „internal controller plugins should call OnControllerChanged from here". Internal controller išėjimai (`NumOutCtrls` + `GetName(FPN_OutCtrl)` + `OnControllerChanged` iš `NewTick`, reikšmės `0..FromMIDI_Max`) veikia vienodai efektams ir generatoriams — FL native FKC/FEC yra generatoriai, kurie būtent tai daro (jų output'ai matomi „Link to controller → Internal controller"). Barsay (2026-02) praktiškai patvirtino `NewTick` + `OnControllerChanged` veikimą Patcher'yje su `FPF_NoProcess` pluginu (tiesa, be `FPF_Generator`).

**Caveat'ai generatoriui:**
1. **Smart disable** — idle kanale `NewTick` gali nebebūti kviečiamas → `FPF_CantSmartDisable` (4 skyrius). Tai pagrindinis generatoriaus-specifinis rūpestis, nes tylus kanalas neturi audio, kuris laikytų jį gyvą.
2. **`NewTick` yra mixing thread'e `(M)`, prieš mixed tick'ą (ne played)** — jokio heap/lock; reikšmes stumti tik pasikeitusias; `OnControllerChanged(HostTag, Index, Value)` su `Value` ∈ `0..FromMIDI_Max` (30-bit, `SDK-RESEARCH.md` 1 skyrius).
3. **Feedback apsauga** — `ProcessParam` turi filtruoti `REC_InternalCtrl` (2048), kad savų controllerių reikšmės nesukeltų loop'o (reflex tutorial; `InternalController_VC` pavyzdys).
4. **Render** — `NewTick` eina prieš mixed tick'ą, tad veikia ir export'e; smart disable render'yje off.
5. **Patcher** — `NewTick`/`OnControllerChanged` ten patvirtinti (Barsay); controller išėjimai Patcher'yje yra raudoni „Controllers" output node'ai (`SDK-RESEARCH.md` 1 skyrius).

### Įrodymai

`SDK/fp_plugclass.h` (verbatim):
```cpp
    // (see FPF_WantNewTick) called before a new tick is mixed (not played)
    // internal controller plugins should call OnControllerChanged from here
    virtual void _stdcall NewTick() = 0;  // (M)
```
```cpp
    // internal controller
    virtual void _stdcall OnControllerChanged(TPluginTag Sender, intptr_t Index, intptr_t Value) = 0;
```
`fruityplug.html` **NewTick (M)**: „Gets called before a new tick is mixed (not played), if the plugin specified FPF_WantNewTick in its info structure" — **tipo apribojimo nėra**.
`fp_cplug.h` virš `NewTick`: „// FPF_EventController" (senas flago pavadinimas; dabar `FPF_WantNewTick`).

Barsay `t=339278` PlugInfo + NewTick (verbatim, cituota `SDK-RESEARCH.md` 3 skyriuje):
```cpp
TFruityPlugInfo PlugInfo = { CurrentSDKVersion, PLUGIN_NAME, "PLUG", FPF_NoWindow  | FPF_WantNewTick | FPF_NoProcess | FPF_GetNoteInput , NumParamsConst, 0, 1, 0, {0} };
void _stdcall Plugin::NewTick() {
        PlugHost->OnControllerChanged(HostTag, 0, (intptr_t)output_parameter);
}
```
FKC/FEC manualai (2 skyrius) — generatoriai su internal controller išėjimais („Fruity Keyboard Controller - Note / - Velocity"; „8 x Articulator options on the 'Link to controller'…").

### Pasitikėjimas
- Mechanizmas identiškas, be tipo apribojimo: **[patvirtinta kode]** (headeriai, pavyzdžiai) + **[dokumentuota]** (docs, FKC/FEC precedentas).
- Generatoriaus-specifinis smart disable caveat'as: **[dokumentuota + išvada]**, empirinis testas.
- Barsay Patcher bridge (be Generator flago): **[dokumentuota — forumo eksperimentas]**.

---

## 6. Patcher

### Atsakymas

**Taip — toks generatorius gali gyventi Patcher'yje.** Patcher „loads as an instrument or effect and allows you to chain both instruments and effects". Notos į Patcher'ų teka **žaliais Events link'ais** nuo „From FL Studio" node'o; generatoriaus viduje notos tada pasiekiamos per voice sistemą (`TriggerVoice`) — taip pat kaip Channel Rack'e. Controller išėjimai — raudoni „Controllers" output node'ai, jungiami į kitų pluginų parametrus (Barsay bridge tai patvirtino praktiškai).

**Svarbūs niuansai:**
- **Patcher kaip instrumentas (Channel Rack)**: parent kanalo piano roll notos → „From FL Studio" **Events** output → jungtis į generatoriaus Events input. Manualas **neaprašo eksplicitiškai automatinio notų maršrutizavimo** į Patcher viduje esančius instrumentus [neišsiaiškinta] — reikia empirinio testo (ar jungtis reikia piešti ranka, ar FL auto-connect'ina).
- **Patcher kaip efektas (Mixer FX slot)**: instrumentui viduje gauti MIDI reikia **MIDI Out channel + port'o** procedūros (manualas, verbatim žemiau). Tai kelias, kai „Bimbieras" norėtų būti Patcher'yje mixer'yje.
- **VFX precedentas**: native VFX pluginai (Keyboard Splitter, Color Mapper, Level Scaler…) Patcher'yje apdoroja notas be audio — įrodo, kad native note processing Patcher'yje veikia; bet VFX negali būti Channel/Effects slot'uose.
- **FL 2025 voice levels pokytis**: „From FL Studio 2025 the way levels (especially pitch) is used in the receiving plugin was changed" („Compatible voice levels (depreciated)" opcija legacy projektams). Tad Pitch→note mapping FL 2025 tikrinti empiriškai.
- **Barsay bridge** veikė Patcher'yje su `FPF_NoProcess | FPF_WantNewTick` (be `FPF_Generator`) — `NewTick` + `OnControllerChanged` ten veikia. Su `FPF_Generator` Patcher instrument slot'e — tikėtina analogiškai, bet netestinta.

### Įrodymai

`plugins/Patcher.htm` (verbatim):
> „**Patcher** loads as an **instrument** or **effect** and allows you to chain both instruments and effects into complete units for reuse in other projects. … You can also use it to add unlimited effects or instruments in a single Channel or Effects slot."
> „**Events (green)** - Shows note/event links (MIDI control data)."
> „**Parameters (red)** - Shows internal automation parameter links (plugin program/interface controls)."
> „**Connect MIDI** - Draw a connection from the '**From FL Studio**' MIDI output into the input of the MIDI Out plugin. This will allow other types of MIDI messages (Piano Roll, external keyboards) to also reach the generator plugin. Connect the output of the MIDI Out plugin into the MIDI input of the generator plugin."
> „**Events or MIDI to FX plugins** - If you need to get MIDI data to an Instrument plugin that's loaded on Patcher in an **FX slot**, then: 1. Load a MIDI Out channel and set it to 'Port 5', for example. 2. Right click the '**From FL Studio**' icon 3. Select **Patcher > Outputs > Events** and activate 'Port 5'. 4. Make the Event connection from FL Studio to the Plugin as normal."
> „**Compatible voice levels (depreciated)** - This 'compatibility option' is normally off, don't select it unless you load an older project and its not performing as expected. From FL Studio 2025 the way levels (especially pitch) is used in the receiving plugin was changed. The option enables the old behavior for legacy projects. For new projects this will be handled correctly."
> „VFX can't be used in FL Studio Channel or Effects slots so they are not generally made visible in the plugin lists."

Controller output'ai Patcher'yje (Formula Controller pavyzdys, verbatim): „(Right-Click) on Fruity Formula Controller, select **Inputs > Parameters** … Finally, select **Outputs > Controllers > 1. Out**."

Barsay `t=339278` (2026-02-13): „I'm putting my plugin in a patcher, as a 'parameter bridge' between two formula controllers… this way I can decide what value to send with the first formula controller, and see what would be the output value of my plugin's controller in the second formula controller." — veikiantis `NewTick`/`OnControllerChanged` Patcher'yje. [dokumentuota]

### Pasitikėjimas
- Patcher priima instrumentus; Events/Parameters node'ai; MIDI Out port procedūra FX slot'ui: **[dokumentuota]** (manualas).
- `NewTick`/`OnControllerChanged` Patcher'yje (efekto vėliavomis): **[dokumentuota — Barsay eksperimentas]**.
- Generatorius Patcher instrument slot'e + automatinis notų routing: **[neišsiaiškinta]** — empirinis testas.
- VFX kaip native note-processing precedentas: **[dokumentuota]**.

---

## 7. Kategorizavimas: kaip FL nusprendžia generatorius vs efektas

### Atsakymas

**Lemiamas mechanizmas — `Info.Flags` `FPF_Generator` bitas**, kurį FL perskaito per `CreatePlugInstance` → `Info`. SDK docs tiesiogiai sieja `Eff_Render` kvietimą su „FPF_Generator was not specified", o `Gen_Render` — su full generatoriumi. Papildomai:
- **Instaliavimo folderis**: SDK `installation.html` — generatoriai į `Plugins\Fruity\Generators\<PluginName>\`, efektai į `Plugins\Fruity\Effects\<PluginName>\`; folderio vardas = DLL vardas. Tai dokumentuota install konvencija (ir ji atitinka FL native pluginų išdėstymą).
- **FL 2025 scanner**: ModulatorX praktika — `Plugin.nfo` (`ps_vendorname=...`) šalia DLL, komentaras teigia, kad reikalingas FL 2025 plugin scanner'iui (`SDK-RESEARCH.md` 6.5). „Bimbieras" turėtų dėti `Plugin.nfo` į `Plugins\Fruity\Generators\Bimbieras\`.
- **Plugin Manager scan**: vartotojas „More plugins… → Manage plugins → Find plugins" (su „Verify plugins") — po scan'o pluginas atsiranda „Select plugin" sąraše, kuris rodo „all instruments present in FL Studio (including Native and VST/AU)".
- **Plugin database / picker**: Browser „Plugin database" folderiai (Generators/Effects/Installed) yra vartotojo organizuojami favorite'ai/preset'ai, kurie maitina picker'į; jie nekeičia plugino tipo.
- **`LongName`** „should be the same as DLL name"; FL 2025 naming — `<FolderName>_x64.dll` (ModulatorX: folder `ModulatorX`, DLL `ModulatorX_x64.dll`).

**Ką „Bimbieras" turi nustatyti, kad atsirastų kaip instrumentas:** `Flags |= FPF_Generator` (per `FPF_Type_FullGen`), instaliuoti į `Plugins\Fruity\Generators\Bimbieras\Bimbieras_x64.dll` + `Plugin.nfo`, tada Plugin Manager „Find plugins". Ar folderis vienas pats (be `FPF_Generator`) priverstų FL rodyti pluginą kaip generatorių — **[neišsiaiškinta]**; saugiausia daryti abu (flagas + Generators folderis).

### Įrodymai

`fp_plugclass.h`: `const int FPF_Generator =1; // plugin is a generator (not effect)`; `int Flags; // see FPF_Generator`.
`fruityplug.html` **Eff_Render**: „…if the plugin is an effect (**FPF_Generator was not specified**)"; **Gen_Render**: „…for a full generator (FPF_UseSampler was not specified)". [patvirtinta kode + dokumentuota]

`gettingstarted/creating.html` (verbatim):
> „The first thing FL Studio does when the user selects a plugin, is load the CreatePlugInstance function. Therefore, this function has to be exported from the dll. … Also set the Info field of the plugin class to point to a valid TPlugInfo structure. If this value is invalid, your plugin will not be loaded."

`installation.html` (verbatim):
> „FL Studio plugins have to be installed in subfolders of the FL Studio\Plugins\Fruity folder. Effect plugins have to be placed in the Effects subfolder, generators have to go into the Generators subfolder."
> „Plugins must be placed within their own subfolder of either the Effects or Generators folder. This folder has to have the same name as the plugin dll."
> FPSetup script: „*Type* can be either Effect or Generator. This tells FPSetup whether it has to install the plugin in Plugins\Fruity\Effects or Plugins\Fruity\Generators."

fpsdk `src/lib.rs` docs (verbatim): „Effects go in the **Effects** subfolder, generators are installed in the **Generators** subfolder. Each plugin has its own folder."

`channelrack.htm` (verbatim):
> „Click **More plugins...** to open the **Select plugin** window, that contains a list of **all instruments** present in FL Studio (including Native and VST/AU )…"
> „**To add newly installed plugins to this list** - Click **Manage plugins** at the bottom of the window to open the Plugin Manager. We recommend selecting '**Verify plugins**' before you '**Find plugins**'. After the scan is complete, your new plugins will be listed in the '**Select plugin**' window."

`generator_plugins.htm` (verbatim):
> „**Channels and instruments:** Each channel in FL Studio contains one instrument plugin. … FL Studio supports the VST, AU (macOS) and FL Studio's own native plugin formats. Native instruments are the most flexible with 'per note' slides and Right-Click automation linking."

ModulatorX `CMakeLists.txt` (cituota `SDK-RESEARCH.md` 6.5): deploy `Plugins/Fruity/Effects/ModulatorX`, `OUTPUT_NAME "ModulatorX_x64"`, post-build `Plugin.nfo` (`ps_vendorname=ModulatorX`) — „required by FL Studio 2025 plugin scanner". „Bimbieras" atitikmuo: `Plugins/Fruity/Generators/Bimbieras/Bimbieras_x64.dll` + `Plugin.nfo`. [patvirtinta kode — ModulatorX praktika; ar Plugin.nfo tikrai privaloma, nepriklausomai nepatikrinta]

### Pasitikėjimas
- `FPF_Generator` lemia tipą: **[patvirtinta kode + dokumentuota]**.
- `Info` skaitoma per `CreatePlugInstance`: **[dokumentuota]**.
- Generators/Effects folderių konvencija: **[dokumentuota]** (installation.html, fpsdk docs).
- Plugin Manager scan → „Select plugin" sąrašas: **[dokumentuota]** (channelrack.htm).
- `Plugin.nfo` FL 2025: **[patvirtinta kode — ModulatorX]**, būtinumas nepriklausomai nepatikrintas.
- Folderis be flago / flagas be folderio: **[neišsiaiškinta]**.

---

## VERDIKTAS

### Tylus controller generatorius — ĮMANOMAS ir rekomenduojamas kelias

FL Studio tai oficialiai palaiko (Channel Rack „internal generators that control automation"; FKC/FEC/Control Surface/Dashboard/Automation Clip precedentai). „Bimbieras" kaip **instrumentas** gauna tai, ko efektas negali: **savo kanalo piano roll notas per `TriggerVoice`** (note-on → snapshot recall), **tik savo kanalo** notų srautą (ne pattern-wide MIDI), ir bonus — **native slide notes** per `FinalLevels.Pitch`.

### Rekomenduojamas flagų rinkinys

```cpp
TFruityPlugInfo PlugInfo = {
    CurrentSDKVersion,
    "Bimbieras_x64",                 // LongName = DLL name
    "Bimbieras",                     // ShortName
    /* Flags */ FPF_Type_FullGen     // FPF_Generator | FPF_GetNoteInput | FPF_NewVoiceParams
              | FPF_WantNewTick      // NewTick() -> OnControllerChanged
              | FPF_CantSmartDisable // tylus kanalas turi likti gyvas (1<<23)
              | FPF_NoProcess,       // (1<<6) deklaratyviai „be audio"; Gen_Render vis tiek implementuoti su Length=0
    /* NumParams    */ <pagal dizainą>,
    /* DefPoly      */ 0,            // infinite; FL manages polyphony (last-note-wins logika TriggerVoice)
    /* NumOutCtrls  */ 4,            // MVP: 4 macro išėjimai (0..FromMIDI_Max)
    /* NumOutVoices */ 0,            // ne VFX
    /* Reserved     */ {0}
};
```

Pastabos:
- `FPF_NoProcess` generatoriams nėra tiesiogiai patvirtintas — **todėl `Gen_Render` override'inti ir VISADA nustatyti `Length = 0`** (Osc3 precedentas). Jei FL gerbia NoProcess, `Gen_Render` nekviečiamas; jei ne — tylus fallback'as veikia. Bazinis `TCPPFruityPlug::Gen_Render` tuščias ir `Length` nekeičia — jo palikti negalima.
- `FPF_CantSmartDisable` — guard'as, kad idle tylus kanalas nebūtų smart-disable'intas (morph po note-off, GUI knob'ų pokyčiai). Alternatyva/dinaminis papildymas: `Dispatcher(HostTag, FHD_SmartDisable, 0, 0)` kai reikia „pažadinti" (pvz., live MIDI).
- `FPF_Type_HybridGen` / `FPF_UseSampler` / `Voice_Render` — **nenaudoti** (audio streaming į host sampler; reflex nebepatariama kurti naujų hybrid).
- `FPF_NoWindow` — **nenustatyti** („Bimbieras" turi savo JUCE floating GUI).

### Notų įvesties mechanizmas

1. **`TriggerVoice(VoiceParams, SetTag)`** — note-on (piano roll + live keyboard, tik savo kanalo). Išsaugoti `SetTag` (voice tag host callback'ams) ir `VoiceParams`.
   - **Note number** ≈ `60 + (int)lround(VoiceParams->InitLevels.Pitch / 100.0f)` (C5=0=MIDI 60; `MiddleCFreq`/„tuned around C5"). **Empiriškai patikrinti FL 2025.**
   - **Velocity**: `PlugHost->Voice_ProcessEvent(SetTag, FPV_GetVelocity, 0, 0)` → float 0..1; arba `VolumeToMIDIVelocity(InitLevels.Vol)` → 0..127. („Bimbieras" velocity→morph-time: 10 ms @127 … 1000 ms @1.)
   - **Pattern vs live**: `FPV_GetInfo` → `TVoiceInfo.Flags & VoiceInfo_FromPattern`.
   - Snapshot recall: last-note-wins (arba chord logika) čia; `DefPoly=0`, FL valdo voice'us.
2. **`Voice_Release(Handle)`** — note-off; **`Voice_Kill(Handle)`** — atlaisvinti. „Bimbieras" morph'ui note-off gali būti nereikšmingas (morph tęsiasi pagal MorphTime), bet voice'us reikia tvarkingai naikinti.
3. **`Gen_Render(DestBuffer, Length)`** — `Length = 0;` (tyla).
4. **`NewTick()`** (mixing thread, prieš mixed tick'ą) — `PlugHost->OnControllerChanged(HostTag, i, value)` pasikeitusiems išėjimams, `value` ∈ `0..FromMIDI_Max` (30-bit). Morph interpoliacija čia (laiko skyra = tick, `FPD_SetSamplesPerTick`/`FPE_Tempo`). **Emisijos baseline'as (#8):** pirmą kartą atsiradusį maitinimą priimk kaip baseline'ą **neišsiųsdamas** (`lastSent_[i] = kOutNoBaseline`) — kad įjungimas/priskyrimas/`.flp` įkėlimas nekeltų taikinio šuolio; SDK neturi taikinio reikšmės užklausos, todėl „offset nuo esamos" alternatyvos nėra.
5. **`ProcessParam`** — filtruoti `REC_InternalCtrl` (feedback); `REC_FromMIDI` reikšmės 30-bit; `PI_Float` parametrams bit-cast (`SDK-RESEARCH.md` 5 skyrius).
6. **`GetName(FPN_OutCtrl, Index, …)`** — išėjimų pavadinimai; tuščias string = FL ignoruoja slotą.
7. **`MIDIIn` + `FHD_WantMIDIInput`** — **ne pagrindinis kelias generatoriui**; palikti kaip empirinį papildymą (CC/pitch bend ar live MIDI, jei voice sistema jų neatneša). Ar veikia generatoriams ir su `FPF_NoProcess` — [neišsiaiškinta].

### Deploy

`Plugins\Fruity\Generators\Bimbieras\Bimbieras_x64.dll` + `Plugin.nfo` (`ps_vendorname=Bimbieras`), Release build (Debug FL nekrauna), tada Plugin Manager „Verify plugins" → „Find plugins". JUCE 7 GUI-only (`juce_gui_basics` + `juce_data_structures`), `addToDesktop(0, parentHWND)` per `FPD_ShowEditor`, lazy `initialiseJuce_GUI()` — kaip ModulatorX (`SDK-RESEARCH.md` 6 skyrius).

### Būtini empiriniai testai (FL 2025, x64 Release)

1. **Load/kategorija**: DLL su `FPF_Generator` atsiranda „More plugins → Select plugin" sąraše ir kraunasi į Channel Rack kaip instrumentas; jokio audio išėjimo.
2. **`FPF_NoProcess` × generatorius**: ar `Gen_Render` kviečiamas su `FPF_NoProcess`? (log'inti kvietimus). Jei taip — `Length=0` fallback'as; patikrinti, kad nėra garbage audio.
3. **Notų mapping**: piano roll notos → `TriggerVoice`; `InitLevels.Pitch` → MIDI note number (C5=60? per kelias oktavas); `FPV_GetVelocity` / `VolumeToMIDIVelocity` reikšmės; `VoiceInfo_FromPattern` pattern vs live.
4. **Live keyboard**: typing MIDI + išorinis controller → pasirinkto kanalo `TriggerVoice`; note number mapping.
5. **Smart disable**: įjungti global Smart disable + „Switch smart disable for all plugins"; be `FPF_CantSmartDisable` — ar `NewTick` sustoja idle kanale (morph po note-off užšąla)? Su `FPF_CantSmartDisable` — ar `NewTick` tęsiasi? Ar `FHD_SmartDisable(0)` pažadina?
6. **Controller output**: „Link to controller → Internal controller" mato „Bimbieras" išėjimus; reikšmės `0..FromMIDI_Max` teisingai judina target; automation record; `REC_InternalCtrl` feedback nėra.
7. **`MIDIIn` generatoriui**: užregistravus `FHD_WantMIDIInput`, ar `MIDIIn` kviečiamas? Kokie message'ai (savo kanalo notos? live? pattern-wide?)? Ar su `FPF_NoProcess`?
8. **Patcher (instrument)**: Patcher kaip kanalas; „From FL Studio" Events → Bimbieras; ar notos pasiekia `TriggerVoice` (auto-routing ar rankinė jungtis)? Controller output'ai (raudoni node'ai) → kitų pluginų parametrai.
9. **Patcher (FX slot)**: MIDI Out port procedūra → ar Bimbieras gauna notas/MIDI; `NewTick`/`OnControllerChanged` veikia (Barsay precedentas).
10. **Render/export**: smart disable off render'yje → controller automation teisingai išrender'inama; `NewTick` timing offline.
11. **Polifonija/chords**: kelios notos → keli `TriggerVoice`; last-note-wins elgesys; `DefPoly` įtaka; `FPE_MaxPoly`.
12. **Slide notes (bonus)**: native slide note → `FinalLevels.Pitch` interpoliacija `Gen_Render`/`NewTick` metu; ar galima naudoti morph valdymui.
13. **FL 2025 voice levels**: patikrinti Pitch/velocity elgesį su „Compatible voice levels" off (default) — ar mapping nepasikeitusi.

### Neišsiaiškinta (sąrašas)

- `FPF_NoProcess` gerbiamas generatoriams (Gen_Render never called) — tiesioginio įrodymo nėra.
- `MIDIIn` generatoriams: kokie message'ai realiai ateina; ar kviečiamas su `FPF_NoProcess`.
- Smart disable tikslus `NewTick`/`MIDIIn` sustabdymas idle kanale; `FPF_NoProcess` × smart disable sąveika.
- FKC/FEC/Control Surface tikslūs `Info.Flags` (uždaras kodas).
- Community native controller generatoriaus precedentas (GitHub/KVR paieškos ribotos; grep.app 429, Reddit/KVR 403).
- Pilnas `plugintypes.html` tekstas (Barsay repo failas nepilnas; kito mirror nerasta).
- Patcher instrument slot automatinis notų routing; generatorius Patcher'yje su `FPF_Generator` (Barsay testavo be jo).
- Tiksli `Pitch`→MIDI note mapping FL 2025 (C5=60 prielaida paremta SDK `MiddleCFreq` + forumu).
- Ar `Generators` folderis be `FPF_Generator` (ar atvirkščiai) pakanka kategorizacijai; `Plugin.nfo` būtinumas FL 2025.
- Scott `t=137669` pilnas post'as (login siena; citata iš paieškos ištraukos).
- reflex `t=199515` pilnas atsakymas apie hybrid generators (fragmentas „Please don't make any new hybrid generator plug…").

---

**Šaltiniai (atidaryti ir cituoti):**
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/fp_plugclass.h
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/fp_cplug.h
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/fp_cplug.cpp
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/fp_extra.h
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/fp_extra.cpp
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/fp_def.h
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/constants.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/fruityplug.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/fruitypluginfo.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/levelparams.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/installation.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/gettingstarted/processing.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/gettingstarted/voices.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/gettingstarted/messages.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/gettingstarted/creating.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/gettingstarted/plugintypes.html (nepilnas)
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/Examples/Osc3_VC/testplug.cpp
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/Examples/Saw_VC/testplug.cpp
- https://raw.githubusercontent.com/tonikasoft/fpsdk/HEAD/src/lib.rs
- https://raw.githubusercontent.com/tonikasoft/fpsdk/HEAD/src/voice.rs
- https://docs.rs/fpsdk/latest/fpsdk/
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/channelrack.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/generator_plugins.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/automation_internal.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/pianoroll.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/app_opt.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/envsettings_audio.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/wrapper.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Patcher.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Fruity%20Keyboard%20Controller.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Fruity%20Envelope%20Controller.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Fruity%20Formula%20Controller.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Fruity%20NoteBook.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Dashboard.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Control%20Surface.htm
- https://forum.image-line.com/viewtopic.php?t=137669 (Scott smart disable; login siena)
- https://forum.image-line.com/viewtopic.php?t=199515 (hybrid generators; login siena)
- https://forum.image-line.com/viewtopic.php?t=339278 (Barsay Patcher bridge)
- https://forum.image-line.com/viewtopic.php?t=76662 (C5 root note; login siena)
