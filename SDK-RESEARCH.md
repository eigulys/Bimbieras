# FL Studio native SDK tyrimas — projektas „Bimbieras"

**Data:** 2026-12-07
**Tikslas:** atsakyti į 7 klausimus apie FL Studio native plugin SDK (internal controllers, MIDI input, FPF flagai, glide, parametrų notify'inimas, ModulatorX architektūra, Barsay CMake template), remiantis tikru kodu ir dokumentacija.
**Metodas:** tik web fetch/search ir GitHub repozitorijų skaitymas (per `api.github.com` medžius ir `raw.githubusercontent.com` failus). Joks kodas nerašytas, niekas neklonuota ir nekompiliuota.

**Pagrindiniai šaltiniai:**
- ModulatorX: https://github.com/KennyTheBoss05/ModulatorX (native FL DLL + JUCE tik GUI — būtent planuojama „Bimbieras" architektūra)
- Barsay template: https://github.com/Barsay/FL-Studio-SDK-CMake-Template (SDK headeriai + `SDK/SDK_documentation` + oficialus `InternalController_VC` pavyzdys)
- tonikasoft/fpsdk (Rust): https://github.com/tonikasoft/fpsdk
- Image-Line forumas: https://forum.image-line.com/viewtopic.php?t=12092 (oficiali SDK tema), https://forum.image-line.com/viewtopic.php?p=26368#p26368 (reflex „Internal Controllers" tutorial), https://forum.image-line.com/viewtopic.php?t=339278 (2026-02 reikšmių diapazonų klausimas)
- FL Studio online manual: pianoroll.htm, Patcher.htm, MIDI Out.htm, Fruity Keyboard Controller.htm

**Svarbi pastaba dėl SDK statuso [dokumentuota, su išlyga]:** oficialios SDK forumo temos `t=12092` pirmame įraše reflex (Site Admin, Image-Line) rašo:

> „The FL Studio plugin SDK is no longer available. Please look into making VST, VST3, AudioUnit or CLAP plugins instead."

Puslapyje rodoma įrašo data „Fri Mar 07, 2008" — tai temos sukūrimo data; pranešimas greičiausiai vėlesnis redagavimas (tiksli SDK atšaukimo data nepatikrinta — [neišsiaiškinta]). Praktinė išvada: SDK headeriai nebėra oficialiai platinami, bet jie pilnai prieinami community repo (Barsay, ModulatorX), o FL Studio 2025 vis dar krauna native DLL (ModulatorX tai įrodo savo README ir CI). „Bimbieras" statomas ant community išsaugotų headerių — tai veikiantis, bet oficialiai nebepalaikomas kelias.

**Pasitikėjimo žymos:** `[patvirtinta kode]` — patikrinta tikrame kode; `[dokumentuota]` — SDK headerių komentarai / SDK_documentation / Image-Line staff forumas / oficialus manualas; `[neišsiaiškinta]` — nepavyko patikrinti, spėlioti negalima.

---

## 1. Internal controller išėjimai

### Atsakymas

Native FL pluginas internal controllerius eksponuoja per **4 žingsnius** (visi patvirtinti kode ir reflex tutorial):

1. `TFruityPlugInfo::NumOutCtrls` — deklaruoja išėjimų **maksimalų** skaičių (statinėje Info struktūroje, bendroje visiems instancams).
2. `Flags |= FPF_WantNewTick` — kad hostas kviestų `NewTick()`.
3. `GetName(FPN_OutCtrl, Index, Value, Name)` — kiekvieno išėjimo pavadinimas; **tuščias string = FL tą slotą ignoruoja**.
4. `NewTick()` metu kviesti `PlugHost->OnControllerChanged(HostTag, Index, Value)` — reikšmės stūmimas į hostą.

**Reikšmių diapazonas šiuolaikinėje FL: `0..FromMIDI_Max` (= `1 << 30` = 1073741824), 30 bitų.** Senasis `0..65536` diapazonas (iš `InternalController_VC` pavyzdžio ir tonikasoft `u16`) — legacy; Image-Line staff patvirtino, kad „dabar 30-bit".

**Kiekis fiksuotas apkrovos metu, bet „aktyvūs" slotai gali kisti runtime** — ribose iki `NumOutCtrls`. Augti **virš** `NumOutCtrls` nėra jokio dokumentuoto API (`FHD_SetNumOutCtrls` neegzistuoja; parametrų skaičiui yra `FHD_SetNumParams = 27`, controlleriams analogo nėra). ModulatorX tai apeina: 8 fiksuoti išėjimai + 8 vidiniai „instanciniai" moduliatoriai su tab'ais.

### Įrodymai

**`TFruityPlugInfo`** — `SDK/fp_plugclass.h` (Barsay):
```cpp
// plugin info, common to all instances of the same plugin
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
Šaltinis: https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/fp_plugclass.h

**Host callback signatūra** — `TFruityPlugHost` (tas pats headeris):
```cpp
    // internal controller
    virtual void _stdcall OnControllerChanged(TPluginTag Sender, intptr_t Index, intptr_t Value) = 0;
```
- `Sender` = plugino `HostTag` (identifikacinis tokenas, gautas iš `CreatePlugInstance`).
- `Index` = išėjimo slotas `0..NumOutCtrls-1`.
- `Value` = nauja reikšmė. **`Flags` parametro šis callback NETURI** — `Flags` yra `ProcessEvent` / `ProcessParam` (`RECFlags`) metodų parametrai, ne `OnControllerChanged`.

SDK dokumentacija (`SDK/SDK_documentation/doc/fruityplughost.html`):
> „This will be called by an event controller plugin when a controller has changed. Parameters: Sender (integer / int): The plugin's HostTag member; Index (integer / int): The index of the controller that has changed; Value: The new value for this controller. Result: none"

**Oficialus reflex (Image-Line Site Admin) tutorial „Internal Controllers", 2007-10-26** — https://forum.image-line.com/viewtopic.php?p=26368#p26368 (verbatim):
> „Let FL know your plugin is an internal controller
> - Add FPF_WantNewTick to to Flags field of the TFruityPlugInfo struct. This will let FL know that it has to call NewTick() (see below).
> - Set the NumOutCtrls field of the TFruityPlugInfoStruct to the (maximum) number of internal controllers your plugin exports.
>
> GetName()
> Implement the FPN_OutCtrl case to return the name of the internal controller specified by the Index parameter.
> Set the name to an empty string if the controller is not in use. FL will then ignore it.
>
> Adding an internal controller
> I'm not sure. Dashboard doesn't seem to do anything specific to let FL know that the internal controllers have changed, and FL calls GetName() when the user starts to link a control. So nothing to do here, I guess.
>
> Removing an internal controller
> Call PlugHost->Dispatcher with FHD_KillIntCtrl to tell FL that a range of internal controllers has been deactivated. This will delete all automation associated with it.
>
> Sending controller value changes
> Override the NewTick() method.
> In it, call PlugHost->OnControllerChanged() for all internal controllers whose value has changed.
>
> ProcessParam()
> Pay attention to the REC_InternalCtrl flag in RECFlags in the code that responds to REC_UpdateValue."

**Pavadinimų registracija** — `fp_plugclass.h`:
```cpp
const int FPN_OutCtrl           =7;     // for plugins that output controllers, retrieve the name of output controller Index
```
`GetName` komentaras: `// names (see FPN_Param) (Name must be at least 256 chars long)`.
Oficialus pavyzdys `Examples/InternalController_VC/TestPlug.cpp`:
```cpp
        // the name of our only internal controller
        case FPN_OutCtrl :
            switch (Index) {
				case 0 :  strcpy(Name, "Example Controller"); break;
			}
			break;
```
ModulatorX (`Source/ModulatorXPlugin.cpp`):
```cpp
case FPN_OutCtrl:
    if (Index >= 0 && Index < kMaxInstances)
        std::snprintf (Name, 256, "ModulatorX %d", Index + 1);
    break;
```
Pavadinimai matomi „Link to controller → Internal controller" sąraše (ModulatorX README: „Right-click any parameter … Select **Link to controller** → **Internal controller** → **ModulatorX - Output**"). Kai pavadinimai pasikeičia, hostą galima informuoti: `const int FHD_NamesChanged =3; // to notify the host that names (GetName function) have changed, with the type of names in Value (see the FPN_ constants)`.

**Reikšmių diapazonas — 30 bitų šiuolaikinėje FL.** Forumas `t=339278` (2026-02-13), Barsay (to pat CMake template autorius) eksperimentas su native controller pluginu **Patcher'yje**:
> „Printing the value received as an int … it appears that FL sends parameter values from 0 to 1073741824 (30 bits bitfield encoded in a int?). … Sending to the receiver the same raw value I received, I see the receiver's value corresponds to the sender's one. … I noticed the flag (RECFlags & REC_FromMIDI) is always true when receiving the parameter, at least inside patcher. But converting it as it happens on the VC_InternalController Example, so doing value/65536 doesn't return a meaningful value, because the received one is not encoded as uint16."

reflex (Site Admin) atsakymas (2026-02-16, forumas be login rodo tik fragmentą):
> „The values are 30-bit these days, they used to …"

Pilnas atsakymas neprieinamas be forumo login — bet kryptis aiški: legacy 16-bit (`0..65536`) → dabar 30-bit (`0..FromMIDI_Max`). [dokumentuota]

`SDK/fp_def.h`:
```cpp
// see REC_FromMIDI
const int FromMIDI_Max = 1 << 30;
const int FromMIDI_Half = FromMIDI_Max >> 1;
const float FromMIDI_Div = 1.0f / FromMIDI_Max;
```

ModulatorX konversija (`Source/ModulatorXPlugin.h`) [patvirtinta kode]:
```cpp
    /// Normalised [0, 1] float -> FL SDK integer range [0, FromMIDI_Max].
    static intptr_t toSDKValue (float normalised) noexcept
    {
        return static_cast<intptr_t> (normalised * static_cast<float> (FromMIDI_Max));
    }
```
Ir `NewTick()` kiekvienam instancui: `PlugHost->OnControllerChanged (HostTag, i, toSDKValue (value));` (neaktyviems — `OnControllerChanged (HostTag, i, 0)`).

**Mūsų praktika skiriasi (sąmoninga, #8):** Bimbieras neaktyviam ar frozen out'ui reikšmės nesiunčia visai, o out'ui **pirmą kartą įgyjant maitinimą** reikšmė perima tyliai kaip baseline'ą (`kOutNoBaseline`) — `OnControllerChanged` keliamas tik iš realaus outo reikšmės pokyčio. Taikinys todėl nejuda nuo paties įjungimo/priskyrimo (SDK neturi taikinio reikšmės užklausos, tad tikras poslinkis „nuo esamos" neįmanomas).

**Legacy prieštaravimas (svarbu žinoti):** senasis `InternalController_VC` pavyzdys siunčia `0..65536` (`Form->m_ControlSlider.SetRange(0, 65536);` ir `PlugHost->OnControllerChanged(HostTag, ThisIndex, ThisValue);` su komentaru „convert the value from its own range to 0..65536"), o tonikasoft/fpsdk `src/host.rs` naudoja `u16`:
```rust
pub fn on_controller(&mut self, tag: plugin::Tag, index: usize, value: u16) {
    unsafe { host_on_controller(*self.host_ptr.get_mut(), tag.0, index as intptr_t, value.as_raw_ptr()) };
}
```
`src/cxx/wrapper.cpp` — be jokio skalės keitimo:
```cpp
void host_on_controller(void *host, TPluginTag tag, intptr_t index, intptr_t value) {
    ((TFruityPlugHost *)host)->OnControllerChanged(tag, index, value);
}
```
Išvada: „Bimbieras" turi naudoti **`0..FromMIDI_Max`** (kaip ModulatorX, FL 2025), ne `0..65536`.

**Runtime kiekio keitimas:**
- `NumOutCtrls` yra statinėje `Info` („common to all instances of the same plugin") — fiksuotas maksimumas apkrovos metu. [patvirtinta kode]
- `FHD_SetNumOutCtrls` **neegzistuoja** — patikrintas visas `FHD_` konstantų sąrašas `fp_plugclass.h` (0..87); yra tik `FHD_SetNumParams =27` parametrams. [patvirtinta kode]
- Slotų „įjungimas/išjungimas" runtime: tuščias pavadinimas `GetName(FPN_OutCtrl)` → FL ignoruoja (reflex); FL klausia `GetName()` kai vartotojas pradeda link'inimą (reflex) — tad aktyvus rinkinys gali kisti neviršijant maksimumo. [dokumentuota]
- Šalinimas: `const int FHD_KillIntCtrl =25; // ask the host to kill anything linked to an internal controller, for # between Index & Value (included) (used when undeclaring internal controllers)` — nutraukia linkus ir ištrina susijusią automatizaciją. [patvirtinta kode + dokumentuota]
- ModulatorX praktinis pavyzdys: `/* NumOutCtrls */ 8` ir `kMaxInstances = 8` — vietoj dinaminio augimo, 8 fiksuoti išėjimai, kiekvienas su savo vidiniu moduliumi (`InstanceState instances[kMaxInstances]`), perjungiami tab'ais (`InstanceTabBar`). [patvirtinta kode]

**Patcher raudoni taškai:** Patcher manual (https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Patcher.htm):
> „**Parameters (red)** - Shows internal automation parameter links (plugin program/interface controls)."
> „**Events (green)** - Shows note/event links (MIDI control data)."

Formula Controller pavyzdyje: „(Right-Click) on Fruity Formula Controller, select **Inputs > Parameters** … Finally, select **Outputs > Controllers > 1. Out**." — controller išėjimai Patcher'yje yra raudoni „Controllers" output node'ai, jungiami į kitų pluginų parametrų input node'us. Barsay `t=339278` eksperimentas tai patvirtina praktiškai: „I'm putting my plugin in a patcher, as a 'parameter bridge' between two formula controllers : one FC is linked to the 'parameter' input and one FC is linked to the 'Control' output … this way I can decide what value to send with the first formula controller, and see what would be the output value of my plugin's controller in the second formula controller." [dokumentuota + patvirtinta kode]

**Feedback apsauga:** `fp_plugclass.h`:
```cpp
const int REC_InternalCtrl      =2048;  // sent by an internal controller - internal controllers should pay attention to those, to avoid nasty feedbacks
```
`InternalController_VC/TestPlug.cpp` `ProcessParam`:
```cpp
        // if the parameter value has changed,
        // then we notify the host that the controller has changed
        // (!) beware of messages that are sent by (other ?) internal controllers
        // (!) convert the value from its own range to 0..65536
        if ((RECFlags & REC_InternalCtrl) == 0)
            PlugHost->OnControllerChanged(HostTag, ThisIndex, ThisValue);
```

**Limitai:** dokumentuoto `NumOutCtrls` limito nerasta [neišsiaiškinta]. Parametrams: `SDK_documentation/doc/gettingstarted/parameters.html` — „The amount of parameters a plugin can have is not limited … Note however that there is a limit on the number of parameters FL will show to the user (currently 4096)." `GetName` buferis ≥ 256 simbolių.

### Pasitikėjimas
- Mechanizmas (NumOutCtrls + FPF_WantNewTick + GetName + OnControllerChanged iš NewTick): **[patvirtinta kode]** (ModulatorX, InternalController_VC, tonikasoft) + **[dokumentuota]** (reflex tutorial, SDK headeriai/docs).
- 30-bit reikšmės: **[dokumentuota]** (reflex fragmentas + Barsay matavimai) + **[patvirtinta kode]** (ModulatorX `toSDKValue`).
- Kiekis fiksuotas, augimas virš maksimumo neįmanomas dokumentuotu API: **[patvirtinta kode]** (konstantų sąrašas) + **[dokumentuota]** (reflex). Aktyvių slotų kaita ribose — [dokumentuota], praktiškai nepatikrinta mūsų pačių.
- Patcher raudoni node'ai: **[dokumentuota]** (manual + Barsay testas).

---

## 2. MIDI input

### Atsakymas

Taip — native FL efektas gauna MIDI per **`MIDIIn(int &Msg)`** callback'ą, kuris įjungiamas hostui išsiuntus **`FHD_WantMIDIInput = 5`** su `Value = 1`. Žinutė supakuota į vieną `int`: `Status | Data1<<8 | Data2<<16 | Port<<24` (little-endian `TMIDIOutMsg`). Note-on atpažįstamas `(status & 0xF0) == 0x90 && velocity > 0`; velocity = `(Msg >> 16) & 0xFF` (0..127). Patcher'yje MIDI reikia **eksplicitiškai maršrutizuoti** (Events jungtys, žr. žemiau); Mixer slot'e ModulatorX veikia kaip efektas ir gauna „pattern sequencer MIDI" kai registracija įjungta — tiksli channel→track taisyklė SDK šaltiniuose nedokumentuota [neišsiaiškinta].

### Įrodymai

**Signatūra** — `SDK/fp_plugclass.h`, `TFruityPlug`:
```cpp
    // MIDI input message (see FHD_WantMIDIInput & TMIDIOutMsg) (set Msg to MIDIMsg_Null if it has to be killed)
    virtual void _stdcall MIDIIn(int &Msg) = 0;  // (GM)
```
`(GM)` = called from GUI thread arba mixer thread (headerio komentarai: `(G) = called from GUI thread, (M) = called from mixer thread, (GM) = both, (S) = called from MIDI synchronization thread`).

**Įjungimas** — `fp_plugclass.h`:
```cpp
const int FHD_WantMIDIInput     =5;     // plugin wants to be notified about MIDI messages (for processing or filtering) (switch in Value)
```
SDK docs `doc/fruityplug.html` (verbatim):
> „The host will call this when there's new MIDI data available. This function is only called when the plugin has called the Dispatcher of PlugHost with the id FHD_WantMIDIInput and value 1. … Msg (var integer / int &): This is the midi message, encoded into one integer. So from the least significant byte to the most significant byte, the Status, Data byte 1, Data byte 2 and Port values are present. Msg can be typecast into a TMIDIOutMsg to make it easier to work with. To remove the port value from MSG, you can AND Msg with the MIDIMsg_PortMask constant … If you want to kill the midi message (so it won't be sent any further), set it to MIDI_MsgNull."

(Pastaba: docs rašo `MIDI_MsgNull`, headeris — `MIDIMsg_Null`; tai ta pati konstanta.)

**Pakavimo formatas** — `SDK/fp_def.h`:
```cpp
#define MIDIMsg_PortMask 0xFFFFFF;
#define MIDIMsg_Null     0xFFFFFFFF;

// MIDI out message structure (3 bytes standard MIDI message + port)
typedef struct 
{
    unsigned char Status;
    unsigned char Data1;
    unsigned char Data2;
    unsigned char Port;
} TMIDIOutMsg, *PMIDIOutMsg;
```

**ModulatorX praktika** [patvirtinta kode] — `Source/ModulatorXPlugin.cpp`:
```cpp
void _stdcall ModulatorXPlugin::MIDIIn (int &Msg)
{
    // The port number occupies the top byte of the packed MIDI int (bits 24-31).
    const int port = (Msg >> 24) & 0xFF;
    // Route the message to every active MIDI-mode instance whose port matches.
    for (int i = 0; i < kMaxInstances; ++i)
    {
        auto& inst = instances[i];
        if (! inst.active) continue;
        if (static_cast<TriggerMode> (inst.triggerManager.triggerMode.load (std::memory_order_relaxed))
            != TriggerMode::Midi) continue;
        const int filter = inst.midiPortFilter.load (std::memory_order_relaxed);
        if (filter != -1 && port != filter) continue;
        // We do NOT consume the message so it continues to any other plugins.
        inst.triggerManager.onMidiMessage (Msg);
    }
}
```
`Source/TriggerManager.cpp`:
```cpp
static inline int midiStatus   (int msg) noexcept { return  msg        & 0xFF; }
static inline int midiVelocity (int msg) noexcept { return (msg >> 16) & 0xFF; }

void TriggerManager::onMidiMessage (int packedMsg) noexcept
{
    ...
    const int status   = midiStatus (packedMsg);
    const int velocity = midiVelocity (packedMsg);
    if ((status & 0xF0) == 0x90 && velocity > 0)
        triggerFired.store (true, std::memory_order_relaxed);
}
```
Note number būtų `(msg >> 8) & 0xFF` (ModulatorX jo nenaudoja — trigger'inimui užtenka note-on; „Bimbieras" snapshot'ams reikės ir note numerio). Note-off: `0x80` arba `0x90` su `velocity == 0` — standartinė MIDI taisyklė; ModulatorX note-off ignoruoja.

**Dinaminė registracija** (ModulatorX `updateMidiInputRegistration()`):
```cpp
    if (anyMidi && ! midiInputRegistered)
    {
        PlugHost->Dispatcher (HostTag, FHD_WantMIDIInput, 0, 1);
        midiInputRegistered = true;
    }
    else if (! anyMidi && midiInputRegistered)
    {
        PlugHost->Dispatcher (HostTag, FHD_WantMIDIInput, 0, 0);
        midiInputRegistered = false;
    }
```
Konstruktoriaus komentaras (svarbus šalutinis efektas):
> „FHD_WantMIDIInput is registered dynamically when the user selects MIDI trigger mode (see setTriggerMode). Registering unconditionally here routes FL Studio pattern sequencer MIDI to MIDIIn(), causing spurious resets in LFO/TempoSync mode. Default trigger is TempoSync so we leave MIDI routing off at startup."

Tai įrodo: įjungus registraciją, FL siunčia pattern'uose grojančių kanalų MIDI į `MIDIIn()` — ne tik live klaviatūros. [patvirtinta kode]

**Alternatyvus kelias — `FPD_MIDIIn` dispatcher** (live preview, ne tas pats kas `MIDIIn()`):
```cpp
const int FPD_MIDIIn            =24;    // live MIDI input preview, allows the plugin to steal messages (mostly for transport purposes). Must return 1 if handled. Packed message (only note on/off for now) in Value.
```

**`FPF_GetNoteInput` flag — nepasikliauti:**
```cpp
const int FPF_GetNoteInput      =1 << 4;   // plugin accepts note events (not used yet, but effects might also get note input later)
```
„not used yet" — efektams note input per šį flagą neveikia; veikiantis kelias yra `FHD_WantMIDIInput` + `MIDIIn`. [patvirtinta kode]

**Mixer slot vs Patcher:**
- **Patcher** — oficialus manual (Patcher.htm, „Events or MIDI to FX plugins", verbatim):
  > „If you need to get MIDI data to an Instrument plugin that's loaded on Patcher in an **FX slot**, then:
  > 1. Load a MIDI Out channel and set it to 'Port 5', for example.
  > 2. Right click the '**From FL Studio**' icon
  > 3. Select **Patcher > Outputs > Events** and activate 'Port 5'.
  > 4. Make the Event connection from FL Studio to the Plugin as normal."

  Taip pat: „Connect the output of the MIDI Out plugin into the MIDI input of the generator plugin." — Patcher'yje MIDI teka žaliais Events link'ais; pluginas turi turėti aktyvuotą MIDI input node'ą. Vartotojas turi: MIDI Out channel (arba piano roll kanalą su MIDI output port'u) → port'o numeris → Patcher „From FL Studio" Events output → jungtis į plugino MIDI input. [dokumentuota]
- **Mixer slot** — ModulatorX README: „Add **ModulatorX** to any mixer track as an effect (it does not output audio — it appears as an effect slot only to keep a host context alive)." MIDI trigger režimas veikia su dinamine `FHD_WantMIDIInput` registracija; konstruktoriaus komentaras rodo, kad pattern sequencer MIDI pasiekia `MIDIIn()`. **Tiksli taisyklė, kurių kanalų/notų MIDI pasiekia efektą konkrečiame mixer track'e (ar tai kanalai nutempti į tą track'ą, ar pasirinktas channel, ar live input), SDK headeriuose/docs nerasta — [neišsiaiškinta].** Rekomendacija: empirinis testas su FL 2025 (ModulatorX MIDI režimas kaip atskaitos taškas).
- **MIDI Out port'ai** (MIDI Out.htm, verbatim): „**Port** - Ports are independent communications channels between **MIDI Out** and the target VST plugin or MIDI Interface. **Matching port numbers** on MIDI Out and the target creates the link. The Port number you choose does not matter, there are 256 available." VST wrapper'yje tai „Input Port number" nustatymas; native pluginams atitikmuo — `MIDIIn` gauna `Port` baitą ir gali filtruoti (ModulatorX `midiPortFilter` tai daro). [dokumentuota + patvirtinta kode]
- tonikasoft `src/cxx/wrapper.cpp` turi užkomentuotą šabloną (registracija pagal plugin enable):
```cpp
    // if (id == FPD_SetEnabled) {
    // host->Dispatcher(HostTag, FHD_WantMIDIInput, 0, value);
    // }
```

**Smart disable niuansas:** `const int FHD_SmartDisable =34; // plugin asks FL to exit or enter smart disabling (if currently active), mainly for generators when they get MIDI input (switch in Value)` ir `const int FPF_CantSmartDisable =1 << 23; // plugin can't be smart disabled`. Controller pluginui, kuris turi likti „gyvas" be audio, gali prireikti `FPF_CantSmartDisable` — bet ar FL smart-disable'ina `FPF_NoProcess` pluginus, nepatikrinta [neišsiaiškinta].

### Pasitikėjimas
- `MIDIIn` + `FHD_WantMIDIInput` mechanizmas, pakavimo formatas, note-on/velocity: **[patvirtinta kode]** + **[dokumentuota]**.
- Patcher maršrutizavimas (MIDI Out port + Events jungtys): **[dokumentuota]** (oficialus manual).
- Mixer slot'e pattern MIDI pasiekia MIDIIn: **[patvirtinta kode]** (ModulatorX komentaras/veikimas); tiksli routing taisyklė: **[neišsiaiškinta]**.

---

## 3. Flagai: FPF_NoProcess, FPF_WantNewTick, FPF_Type_Effect

### Atsakymas

**`FPF_NoProcess` EGZISTUOJA** (`1 << 6`): pluginas visiškai neapdoroja audio bufferių — `Eff_Render` paprastai nekviečiamas. Tai tiksliai „Bimbieras" atvejis (jokio audio). **Suderinamas ir su Mixer, ir su Patcher** — Barsay (template autorius) 2026-02 forume aprašo veikiantį `FPF_NoProcess | FPF_WantNewTick` pluginą Patcher'yje kaip „parameter bridge"; `FPF_Type_Visual` combo naudojamas vizualiniams pluginams (Fruity NoteBook), kurie gyvena mixer slot'uose. `FPF_WantNewTick` (`1 << 5`) įjungia `NewTick()` kvietimą **mixing thread'e prieš kiekvieną mixed tick'ą** (ne playback tick'ą). `FPF_Type_Effect` yra combo = `FPF_NewVoiceParams` (`1 << 21`, privalomas visiems moderniems pluginams).

### Įrodymai

**Visos FPF konstantos** — `SDK/fp_plugclass.h` (verbatim, aktualiausios):
```cpp
// plugin flags
const int FPF_Generator         =1;        // plugin is a generator (not effect)
const int FPF_GetNoteInput      =1 << 4;   // plugin accepts note events (not used yet, but effects might also get note input later)
const int FPF_WantNewTick       =1 << 5;   // plugin will be notified before each mixed tick (& be able to control params (like a built-in MIDI controller) (see NewTick))
const int FPF_NoProcess         =1 << 6;   // plugin won't process buffers at all (FPF_WantNewTick, or special visual plugins (Fruity NoteBook))
const int FPF_NoWindow          =1 << 10;  // plugin will show in the channel settings window & not in its own floating window
const int FPF_MIDIOut           =1 << 14;  // plugin will send MIDI out messages (only those will be enabled when rendering to a MIDI file)
const int FPF_CanSend           =1 << 16;  // plugin has access to the send tracks, so it can't be dropped into a send track or into the master
const int FPF_MsgOut            =1 << 17;  // plugin will send delayed messages to itself (will require the internal sync clock to be enabled)
const int FPF_NewVoiceParams    =1 << 21;  // MUST BE USED - tell the host to use TVoiceParams instead of TVoiceParams_Old
const int FPF_CantSmartDisable  =1 << 23;  // plugin can't be smart disabled
const int FPF_WantSettingsBtn   =1 << 24;  // plugin wants a settings button on the titlebar (mainly for the wrapper)
const int FPF_CanStealKBFocus   =1 << 25;  // plugin can steal keyboard focus away from FL
const int FPF_VFX               =1 << 26;  // is VFX plugin

// useful combo's
const int FPF_Type_Effect       =FPF_NewVoiceParams;                                      // for an effect (Eff_Render)
const int FPF_Type_FullGen      =FPF_Generator | FPF_GetNoteInput | FPF_NewVoiceParams;   // for a full standalone generator (Gen_Render)
const int FPF_Type_HybridGen    =FPF_Type_FullGen | FPF_UseSampler | FPF_NewVoiceParams;  // for an hybrid generator (Voice_Render)
const int FPF_Type_Visual       =FPF_NoProcess | FPF_NewVoiceParams;                      // for a visual plugin that doesn't use the wave data
```
Šaltinis: https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/fp_plugclass.h

**`FPF_NoProcess` elgsena** — `Examples/InternalController_VC/TestPlug.cpp`:
```cpp
TFruityPlugInfo PlugInfo = {
    CurrentSDKVersion,
    "InternalController_VC",
    "IC VC",
    FPF_Type_Effect | FPF_Type_Visual,  // FPF_Type_Visual means we don't process any sound
    NumParamsConst,
    0,                                  // infinite polyphony (it's an effect plugin)
    1                                   // one internal controller
};
...
void _stdcall TTestPlug::Eff_Render(PWAV32FS SourceBuffer, PWAV32FS DestBuffer, int Length)
{
    // we don't process any sound (see FPF_Type_Visual)
    // so Eff_Render will normally not get called
}
```
[patvirtinta kode]

**Patcher suderinamumas** — Barsay forumas `t=339278` (2026-02-13), veikiantis pluginas Patcher'yje:
```cpp
TFruityPlugInfo PlugInfo = { CurrentSDKVersion, PLUGIN_NAME, "PLUG", FPF_NoWindow  | FPF_WantNewTick | FPF_NoProcess | FPF_GetNoteInput , NumParamsConst, 0, 1, 0, {0} };

void _stdcall Plugin::NewTick() { 
        PlugHost->OnControllerChanged(HostTag, 0, (intptr_t)output_parameter); //The output control seems to correspond to the input
}
```
Autorius aprašo sėkmingą FC→plugin→FC „parameter bridge" Patcher'yje — t.y. `NewTick()` kviečiamas ir `OnControllerChanged` veikia su `FPF_NoProcess` Patcher'yje. [dokumentuota — forumo eksperimentas]

**Mixer suderinamumas:** flago komentaras mini „special visual plugins (Fruity NoteBook)" — vizualiniai pluginai be audio processing'o kraunami į mixer slot'us. ModulatorX sąmoningai **pašalino** `FPF_NoProcess`, nes jam reikėjo `Eff_Render` audio threshold trigger'iui:
```cpp
    // FPF_NoProcess removed — Eff_Render now performs audio pass-through and
    // monitors for the Audio threshold trigger.
    /* Flags       */ FPF_NewVoiceParams | FPF_WantNewTick,
```
Tai patvirtina: su `FPF_NoProcess` `Eff_Render` nekviečiamas; be jo — kviečiamas. „Bimbieras" (jokio audio) gali naudoti `FPF_Type_Visual` (= `FPF_NoProcess | FPF_NewVoiceParams`) + `FPF_WantNewTick`. [patvirtinta kode]

**`NewTick` timing:**
```cpp
    // (see FPF_WantNewTick) called before a new tick is mixed (not played)
    // internal controller plugins should call OnControllerChanged from here
    virtual void _stdcall NewTick() = 0;  // (M)
```
- `(M)` — mixing thread; headerio komentaras: „(M) calls are done inside the plugin lock (LockPlugin / UnlockPlugin)" ir „don't call back to the host while inside a LockPlugin / UnlockPlugin block" (pastarasis draudimas apie plugino *savo* explicit lock'us — `OnControllerChanged` iš `NewTick` yra numatytas naudojimas, ką įrodo reflex tutorial ir ModulatorX).
- Tick'ų trukmė: `const int FPD_SetSamplesPerTick =20; // # of samples per tick (changes when tempo, PPQ or sample rate changes) (FLOAT in Value (need to typecast)) (warning: can be called from the mixing thread) (GM)`. SDK docs `messages.html`: „FPD_SetSamplesPerTick lets you know how many samples there are in a 'tick' (the basic period of time in FL Studio)."
- Tempo: `const int FPE_Tempo =0; // FLOAT tempo in value (need to typecast), & average samples per tick in Flags (DWORD)`.
- Dabartinis mixing laikas: `virtual double _stdcall GetSongMixingTime_A() = 0; // get the current mixing time, in ticks (more accurate, with decimals)`; playback: `GetSongPlayingTime()`; modernesni keliai — `FHD_GetMixingTime =36` / `FHD_GetPlaybackTime =37` (su `GT_` formatais ir `TFPTime`).
- Tick'ų per beat'ą konstanta — `SDK/fp_cplug.h`: `const int AbsPPN = 192 / 4;  // 192 PPQ` (t.y. 48). ModulatorX: `const double beatsElapsed = ticks / static_cast<double> (AbsPPN);`.
- `MIDITick()` — atskiras, **neveikiantis** kelias: `// (see FHD_WantMIDITick) called when a tick is being played (not mixed) (not used yet)`; `FHD_WantMIDITick =6 // … (not used yet)`. Nenaudoti.

**Reikšmė „Bimbieras":** `NewTick()` yra vienintelis patikrintas periodiškumas controller reikšmėms stumti; jis eina prieš kiekvieną *mixed* tick'ą (render'yje taip pat), mixing thread'e, be heap/lock'ų. Moduliacijos laiko skyra ribojama tick'o trukme (samples per tick gaunami per `FPD_SetSamplesPerTick` / `FPE_Tempo.Flags`).

### Pasitikėjimas
- `FPF_NoProcess` egzistavimas, reikšmė, `Eff_Render` nekviečiamas: **[patvirtinta kode]**.
- Suderinamumas su Patcher: **[dokumentuota]** (Barsay forumo eksperimentas su veikiančiu kodu); su Mixer: **[dokumentuota]** (flago komentaras + Fruity NoteBook precedentas) — savo akimis FL 2025 netestinta.
- `FPF_WantNewTick` / `NewTick` timing: **[patvirtinta kode]** + **[dokumentuota]**.
- Smart-disable sąveika: **[neišsiaiškinta]**.

---

## 4. Glide / portamento

### Atsakymas

**FL playlist/piano-roll glide (slide notes) NEGALI tiesiogiai valdyti native efekto/controller plugino morph perėjimų.** Priežastys:
1. SDK **neturi jokio glide/slide/portamento callback'o ar konstantos** — `fp_plugclass.h` pilname tekste žodžiai „slide", „glide", „portamento" pasitaiko **0 kartų**; vienintelis „bend" paminėjimas — `FPE_MIDI_Pitch` komentare apie pitch bend range.
2. Slide notes pagal oficialų manualą veikia **tik su native FL instrumentais (generatoriais)** — hostas keičia *voice* lygio parametrus (`TVoiceParams` / `TLevelParams.Pitch`). Efektas voice'ų neturi (`TriggerVoice` — generatorių API), tad slide informacija jo nepasiekia.
3. VST atvejui FL rekomenduoja automatizuoti **channel pitch** knob'ą — tai pitch bend, ne slide notes.

**Alternatyvos „Bimbieras":** (a) vidinis glide — note-on trigger'is + morph trukmės parametras (kaip ModulatorX envelope/time); (b) pitch bend automatizacija kanale → `FPE_MIDI_Pitch = 4` (cents) — bet ar paprastas native *efektas* gauna šį event'ą, nėra aiškiai dokumentuota [neišsiaiškinta]; (c) pitch bend / portamento CC per MIDI maršrutą į `MIDIIn` (standartinės MIDI žinutės `0xE0` / CC#5/#65) — veikia, jei vartotojas maršrutizuoja MIDI (MIDI Out / Patcher Events).

### Įrodymai

**SDK headerio paieška** (Barsay `SDK/fp_plugclass.h`, 63 KB pilnas tekstas): „slide" — 0, „glide" — 0, „portamento" — 0; „bend" — 1:
```cpp
const int FPE_MIDI_Pitch        =4;     // MIDI channel pitch in *cents* (to be translated according to current pitch bend range) in EventValue (warning: can be called from the mixing thread) (GM)
```
Komentaras virš `FPE_MIDI_Pan/Vol/Pitch`: „since MIDI plugins, or other plugin wrappers won't support the voice system, they should be notified about channel pan, vol & pitch changes" — t.y. šie event'ai skirti MIDI pluginams/wrapper'iams; ar jie siunčiami visiems efektams, nepatikrinta. [patvirtinta kode — konstantos; neišsiaiškinta — gavėjų ratas]

**`TVoiceParams`** (vienintelis pitch kelias per voice sistemą):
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
Jokio slide/portamento/glide lauko nėra. [patvirtinta kode]

**SDK docs `processing.html`** (slide = voice levels kaita generatoriams):
> „Take care to always check the levels of a voice before rendering, as FL Studio can change those at any time (for example: when the user chooses to slide a note up or down)."

**Oficialus manual — piano roll** (https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/pianoroll.htm, verbatim):
> „The following **ONLY applies to native FL Studio instruments.** To slide a VST instrument automate the channel pitch knob."
> „**NOTES:** 1. these features only work with native FL Studio instruments and not VST instruments."
> „**Slide Toggle** ( S) - When selected, notes added to the Piano roll become '**slide notes**' … that causes notes, above or below the slide-note, to slide to the pitch of the slide-note. The slide-time is set by the length of the slide-note."
> „Slide notes **must overlap** the note they slide. A slide note, played on its own, without overlapping a standard note, will not produce sound. The length of the overlap sets the slide time."
> „**NOTE:** Slide events have all the usual note properties (velocity, panning, cutoff and resonance, etc). During slides all note properties move toward those set in the slide note. Slides themselves do NOT produce sound…"

Tai reiškia: slide yra hosto voice-levelių interpoliacija native generatoriams; „slide-time" gaunamas iš slide note ilgio, bet šis ilgis efektui per SDK neperduodamas (jokio event'o). [dokumentuota]

**Forumas `t=226989`** („Per note pitch bending", 2020-05, fragmentai be login): shroomhead_one (Content Creator): „no, since pitchbend and CCs in FL Studio are al[ways channel-wide]…" — pitch bend FL yra channel-wide, ne per-note. Papildomas kontekstas, ne lemiamas įrodymas. [dokumentuota, fragmentas]

**Išvada „Bimbieras":** naudoti FL glide morph laikui — **neįmanoma tiesiogiai** (nėra SDK kelio efektui gauti slide note parametrų). Jei vartotojas nori „glide" pojūčio: piešti pitch bend automatizaciją (channel pitch) ir tikėtis `FPE_MIDI_Pitch` (reikia empirinio testo), arba siųsti pitch bend/CC per MIDI Out → `MIDIIn`, arba — paprasčiausia ir patikimiausia — vidinis morph glide su note-on trigger'iu ir laiko parametru (ModulatorX Envelope/Time modelis). [dokumentuota + neišsiaiškinta dėl FPE_MIDI_Pitch efektams]

### Pasitikėjimas
- Jokio glide API SDK: **[patvirtinta kode]** (pilno headerio paieška).
- Slide veikia tik native instrumentams: **[dokumentuota]** (oficialus manual).
- `FPE_MIDI_Pitch` gavimas efektuose: **[neišsiaiškinta]**.
- Bendras verdiktas „nefeasible tiesiogiai": **[dokumentuota]**, su aiškiai pažymėta neišsiaiškinta dalimi.

---

## 5. Parametrų pakeitimų notify'inimas hostui (OnParamChanged)

### Atsakymas

Kai pluginas pats viduje pakeičia automatizuojamą parametrą (pvz., snapshot recall pastumia macro knob'us), jis turi kviesti **`PlugHost->OnParamChanged(HostTag, Index, Value)`** — „for the host to store changes". Tai padaro parametrą „recordable" (FL įrašo automatizaciją, atnaujina savo saugomą reikšmę). Reikšmės formatas priklauso nuo parametro tipo: standartiniams int parametrams — reikšmė plugino vidiniame diapazone; `PI_Float` parametrams (deklaruojami per `FPD_GetParamInfo`) — **float bit-cast į int** (ModulatorX praktika). Kai hostas *siunčia* reikšmę per `ProcessParam` su `REC_FromMIDI`, ji būna `0..FromMIDI_Max`. Plugino savo GUI atnaujinimas yra plugino reikalas (hostas GUI neatnaujina; `REC_UpdateControl` yra host→plugin kryptis).

### Įrodymai

**Signatūra** — `SDK/fp_plugclass.h`, `TFruityPlugHost`:
```cpp
	// for the host to store changes
	virtual void _stdcall OnParamChanged(TPluginTag Sender, int Index, int Value) = 0;
```

**SDK docs `doc/fruityplughost.html`:**
> „Notify the host that a parameter value has changed. Parameters: Sender … This has to be set to the plugin's HostTag; Index (integer / int): The parameter index; Value (integer / int): The new parameter value. Result: none"

**SDK docs `doc/gettingstarted/host.html`** (semantika, verbatim):
> „In order to make your parameters recordable in FL Studio, you have to call this function whenever a parameter is changed from within your plugin (probably because the user turned a wheel or something). You need to pass HostTag in the Sender parameter. To let the host know which parameter has just been changed, pass the parameter index in Index. Finally, pass the new value (as an integer) in Value."

**ModulatorX praktika** [patvirtinta kode] — `Source/ModulatorXPlugin.cpp`:
```cpp
void ModulatorXPlugin::notifyParamChange (int paramIndex, float normalisedValue) noexcept
{
    // The editor passes a local (per-instance) param index; offset to the
    // viewed instance's block before notifying the host.
    // PI_Float: emit the value as a bit-cast float in the int.
    const int sdkValue = normToRaw (normalisedValue);
    PlugHost->OnParamChanged (HostTag, viewedInstance * kParamsPerInstance + paramIndex, sdkValue);
}
```
Bit-cast helperiai:
```cpp
// PI_Float param value <-> SDK int: the float is bit-reinterpreted into the int
// (same trick the SDK uses for FPE_Tempo via T32Bit). This is DISTINCT from the
// controller-output convention (0..FromMIDI_Max) used by toSDKValue /
// OnControllerChanged -- parameters use bit-cast floats, controller output does not.
static inline float rawToNorm (int v) noexcept { T32Bit u; u.i = v; return u.s; }
static inline int   normToRaw (float n) noexcept { T32Bit u; u.s = n; return u.i; }
```
`PI_Float` deklaravimas per `Dispatcher`:
```cpp
        case FPD_GetParamInfo:
            if (Index >= 0 && Index < kTotalNumParams)
                return PI_Float;
            return 0;
```
(`FPD_GetParamInfo =26; // retrieves info about a parameter. Param number in Index, see PI_Float for the result`.)

**Dviguba konvencija `ProcessParam`** (host→plugin) — ModulatorX:
```cpp
    auto fromSDK = [&] (int v) -> float {
        const float n = (RECFlags & REC_FromMIDI)
            ? static_cast<float> (v) * FromMIDI_Div   // MIDI-link: int 0..FromMIDI_Max
            : rawToNorm (v);                           // PI_Float: bit-cast float
        return juce::jlimit (0.0f, 1.0f, std::isfinite (n) ? n : 0.0f);
    };
    auto toSDK = [&] (float n) -> int {
        return (RECFlags & REC_FromMIDI)
            ? static_cast<int> (n * static_cast<float> (FromMIDI_Max))
            : normToRaw (n);
    };
```
Pastaba: `REC_FromMIDI` ateina iš automation/link'ų (30-bit), o `PI_Float` bit-cast — iš `OnParamChanged`/`REC_GetValue` kelio. Barsay `t=339278` pastebėjo, kad Patcher'yje `REC_FromMIDI` „always true" — tad Patcher parameter bridge'ai eina per 30-bit kelią. [patvirtinta kode + dokumentuota]

**Papildomi API:**
- `const int FHD_SetDirty =48; // mark project as dirty (not required for automatable parameters, only for tweaks the host can't be aware of)` — snapshot recall, keičiantis *neautomatizuojamą* būseną, turėtų žymėti projektą dirty.
- `const int FHD_KillAutomation =8; // ask the host to kill the automation linked to the plugin, for params # between Index & Value (included)` — jei parametro prasmė pasikeičia.
- `FPD_SetInternalParam =16; // (private message to known plugins, ignore) tells the plugin to update a specific, non-automated param` — private, nenaudoti.
- Kai pats pluginas kviečia `OnControllerChanged` dėl parametro pokyčio (controller pluginas), `ProcessParam` turi filtruoti `REC_InternalCtrl` (žr. 1 skyrių) — feedback loop'ui išvengti.

**Semantika snapshot recall atvejui:** kiekvienam pasikeitusiam automatizuojamam parametrui iškviesti `OnParamChanged(HostTag, paramIndex, newValue)` (iš GUI thread, kaip ModulatorX daro per `notifyParamChange`); FL tada mato naujas reikšmes automatizacijoje/UI. Savo GUI (JUCE knob'us) atnaujinti patiems. Ar `OnParamChanged` sukelia atgalinį `ProcessParam` kvietimą — šaltiniuose nenurodyta [neišsiaiškinta]; ModulatorX po `notifyParamChange` papildomai atnaujina savo UI mirror'us pats.

### Pasitikėjimas
- `OnParamChanged` signatūra + „recordable" semantika: **[patvirtinta kode]** + **[dokumentuota]**.
- `PI_Float` bit-cast konvencija: **[patvirtinta kode]** (ModulatorX); oficialiame SDK docs `PI_Float` detaliai neaprašytas (tik konstantos paminėjimas) — tad tai community patvirtinta praktika.
- Atgalinio `ProcessParam` klausimas: **[neišsiaiškinta]**.

---

## 6. ModulatorX struktūra

Repo: https://github.com/KennyTheBoss05/ModulatorX — **native FL Studio DLL, JUCE tik GUI** (GPLv3). Tai tiesioginis „Bimbieras" architektūros prototipas.

### 6.1 Repo layout [patvirtinta kode]

```
ModulatorX/
├── .github/workflows/build.yml      # CI: windows-latest, VS17 2022, x64
├── CLAUDE.md                        # architektūros referensas (vietomis pasenęs — žr. 6.8)
├── CMakeLists.txt
├── LICENSE                          # GPL v3
├── README.md
├── ModulatorX_VST_Plan.md
├── SDK/                             # Image-Line SDK headeriai + implementation
│   ├── fp_cplug.cpp / fp_cplug.h    # TCPPFruityPlug C++ wrapper
│   ├── fp_def.h
│   ├── fp_extra.cpp / fp_extra.h
│   ├── fp_pathmanager.cpp / fp_pathmanager.h
│   ├── fp_plugclass.cpp / fp_plugclass.h
│   └── generictransport.h
├── Source/
│   ├── ModulatorXPlugin.*           # TCPPFruityPlug subclass — pagrindinė klasė
│   ├── ModulationEngine.*           # fazė, smoothing, random morph
│   ├── TriggerManager.*             # TempoSync / MIDI / Audio trigger
│   ├── WaveShape.* / RandomMorpher.*
│   ├── PluginEditor.*               # JUCE Component medis
│   ├── WaveEditorCanvas.* / ControlPanel.* / ShapePresetsPane.*
│   ├── PresetBar.* / InstanceTabBar.*
│   └── PresetState.* / PresetManager.* / FactoryPresets.*
└── docs/FL_Internal_Controller_Research.md
```

`docs/FL_Internal_Controller_Research.md` — ankstyvas tyrimo dokumentas (2026-03-26), daugiausia apie VST3 ribotumus; **dėmesio: jame yra netikslumų** (pvz., tvirtina `FPF_NoProcess` „may also be set" Fruity Peak Controller'iui ir aprašo VST3 planą, nors galutinis kodas yra native DLL). Kodas yra autoritetas, ne šis docs.

### 6.2 JUCE versija, gavimas, licencija [patvirtinta kode]

`CMakeLists.txt`:
```cmake
cmake_minimum_required(VERSION 3.22)
project(ModulatorX VERSION 1.2.1)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        7.0.12
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)
```
Moduliai (tik GUI/utility, jokio plugin wrapper):
```cmake
target_link_libraries(ModulatorX
    PRIVATE
        juce::juce_gui_basics       # Component, Graphics, Timer, UndoManager
        juce::juce_dsp              # One-pole IIR smoother
        juce::juce_data_structures  # ValueTree (state + presets)
)
```
Compile definitions:
```cmake
target_compile_definitions(ModulatorX
    PRIVATE
        JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
        JUCE_STANDALONE_APPLICATION=0
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        WIN32_LEAN_AND_MEAN
        NOMINMAX
)
```
Komentaras: „Source files include JUCE module headers directly (e.g. `<juce_gui_basics/juce_gui_basics.h>`) rather than using a generated JuceHeader.h, because juce_generate_juce_header requires targets created by juce_add_plugin/juce_add_gui_app."

Licencija (README, verbatim): „ModulatorX is released under the **GNU General Public License v3.0** … The JUCE library is used under its GPL v3 option." — **JUCE 7.0.12 naudojama GPLv3 opcija; „Bimbieras" su JUCE GUI taip pat turėtų būti GPL (arba turėti commercial JUCE licenciją).** „Bimbieras" planuoja `juce_gui_basics` + `juce_data_structures` — ModulatorX papildomai naudoja `juce_dsp` (smoother'iui); tai vienintelis modulių skirtumas.

### 6.3 Win32 HWND → JUCE įterpimas [patvirtinta kode]

`Source/ModulatorXPlugin.cpp`:
```cpp
void ModulatorXPlugin::showEditor (HWND parentHWND)
{
    // First show on this instance — initialise JUCE on the GUI thread.
    if (juceRefCount++ == 0)
        juce::initialiseJuce_GUI();

    if (editor == nullptr)
    {
        editor = std::make_unique<PluginEditor> (*this);
        editor->addToDesktop (0, reinterpret_cast<void *> (parentHWND));
        EditorHandle = reinterpret_cast<HWND> (editor->getWindowHandle());
    }
    editor->setVisible (true);
}

void ModulatorXPlugin::hideEditor()
{
    if (editor != nullptr)
    {
        editor->setVisible (false);
        editor->removeFromDesktop();
        editor.reset();
        EditorHandle = nullptr;
        if (--juceRefCount == 0)
            juce::shutdownJuce_GUI();
    }
}
```
Mechanizmas: **`juce::Component::addToDesktop(0, parentHWND)`** — JUCE pats sukuria native child window ant FL duoto HWND; `getWindowHandle()` grąžinamas kaip `TFruityPlug::EditorHandle`. Jokio `CreateWindowEx`/`SetParent` rankiniu būdu. Dispatcher:
```cpp
        case FPD_ShowEditor:
            // Value = parent HWND when showing, 0 when hiding.
            if (Value != 0)
                showEditor (reinterpret_cast<HWND> (Value));
            else
                hideEditor();
            break;
```
**Lazy JUCE init** — konstruktoriaus komentaras:
> „JUCE is initialised lazily in showEditor() on the first FPD_ShowEditor call, which is guaranteed to arrive on FL Studio's GUI thread. Doing it here risks being called from FL's scan/worker thread and causing juce::initialiseJuce_GUI() to assert."

`juceRefCount` — static, bendras visiems plugin instancams (FL gali laikyti kelis DLL objektus); `DestroyObject()` → `hideEditor()` → `TCPPFruityPlug::DestroyObject()` (`delete this`).

`Idle_Public()` — tuščias:
```cpp
void _stdcall ModulatorXPlugin::Idle_Public()
{
    // JUCE handles its own message processing on Windows via a hidden window
    // that receives WM_TIMER messages from FL Studio's Windows message pump.
    // No manual dispatch call is needed here.
}
```
(CLAUDE.md vis dar siūlo „override to pump JUCE messages" — kodas rodo, kad to nereikia.)

### 6.4 GUI scaling / HiDPI [neišsiaiškinta]

**Eksplicitinio DPI/scaling kodo nėra** nei `PluginEditor.cpp`, nei `ModulatorXPlugin.cpp` (patikrinta: nėra `getDesktopScaleFactor`, `setTransform`, `Desktop::getInstance()` scaling). Yra tik fiksuoti lango dydžiai (README: S 520×340, M 720×460, L 960×600) ir `requestWindowSize(int, int)` → `editor->setSize(...)`; komponentai persitvarko per `resized()`. Kaip FL 2025 HiDPI sąveikauja su JUCE `addToDesktop` child window — nepatikrinta; „Bimbieras" turėtų tai ištestuoti (JUCE 7 Windows'e paprastai gerbia hosto DPI awareness, bet FL native editor parent'o scaling elgsena nėra dokumentuota mūsų šaltiniuose).

### 6.5 CMake setup / FL SDK integracija / deploy [patvirtinta kode]

```cmake
add_library(ModulatorX SHARED
    SDK/fp_plugclass.cpp    # TFruityPlug constructor/destructor/DestroyObject
    SDK/fp_cplug.cpp        # TCPPFruityPlug — C++ convenience wrapper
    SDK/fp_extra.cpp        # Utility functions (VolumeToVelocity etc.)
    SDK/fp_pathmanager.cpp  # Plugin path helpers
    Source/... )

# FL Studio 2025 naming convention: <FolderName>_x64.dll
set_target_properties(ModulatorX PROPERTIES
    PREFIX ""
    OUTPUT_NAME "ModulatorX_x64"
    SUFFIX ".dll"
)
target_include_directories(ModulatorX PRIVATE SDK Source)

set(FL_PLUGIN_DIR
    "C:/Program Files/Image-Line/FL Studio 2025/Plugins/Fruity/Effects/ModulatorX"
    CACHE PATH "Directory the built DLL is deployed to. Override on CI / for packaging via -DFL_PLUGIN_DIR=...")
set_target_properties(ModulatorX PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${FL_PLUGIN_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG   "${CMAKE_BINARY_DIR}/Debug" ...)

# Post-build: write Plugin.nfo (required by FL Studio 2025 plugin scanner)
file(WRITE "${CMAKE_BINARY_DIR}/Plugin.nfo" "ps_vendorname=ModulatorX")
add_custom_command(TARGET ModulatorX POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_BINARY_DIR}/Plugin.nfo" "${FL_PLUGIN_DIR}/Plugin.nfo" ...)
```
- SDK `.cpp` failai kompiliuojami **tiesiai į DLL** (ne atskira static lib kaip Barsay).
- Deploy: `Plugins\Fruity\Effects\<PluginName>\<PluginName>_x64.dll` + `Plugin.nfo` (`ps_vendorname=...`) — ModulatorX komentaras teigia, kad `Plugin.nfo` reikalingas FL 2025 scanner'iui [patvirtinta kode — taip daro ModulatorX; ar tikrai privaloma, nepriklausomai nepatikrinta].
- **Debug DLL FL nekrauna** (nėra MSVC Debug CRT): „Debug builds stay local — FL Studio cannot load Debug DLLs because it lacks the MSVC Debug CRT (vcruntime140d.dll etc.). Always use Release for FL testing."
- CI (`.github/workflows/build.yml`): `windows-latest`, `cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DFL_PLUGIN_DIR=${{ github.workspace }}/dist"`, `cmake --build build --config Release`; artefakte `ModulatorX_x64.dll` + `Plugin.nfo` + LICENSE + README. JUCE cache nėra.
- README reikalavimai: Windows 10/11 x64, FL Studio 2025, VS2022 (C++ desktop workload), CMake 3.22+, Git; VC++ 2022 Redistributable.

**Plugin klasė ir eksportas** [patvirtinta kode]:
```cpp
class ModulatorXPlugin : public TCPPFruityPlug
...
ModulatorXPlugin::ModulatorXPlugin (int Tag, TFruityPlugHost *Host)
    : TCPPFruityPlug (Tag, Host, gDLLInstance)
{
    Info = &gPluginInfo;
    instances[0].active = true;
    PlugHost->Dispatcher (HostTag, FHD_RegisterSideInput, 1, RSIO_Register);
    ...
}

static char sLongName[]  = "ModulatorX";   // Must match DLL filename exactly
static char sShortName[] = "ModX";
TFruityPlugInfo gPluginInfo =
{
    /* SDKVersion  */ CurrentSDKVersion,
    /* LongName    */ sLongName,
    /* ShortName   */ sShortName,
    /* Flags       */ FPF_NewVoiceParams | FPF_WantNewTick,
    /* NumParams   */ kTotalNumParams,      // 1088 = 8 instancijos × 136
    /* DefPoly     */ 0,
    /* NumOutCtrls */ 8,
    /* NumOutVoices*/ 0,
    /* Reserved    */ {}
};

extern "C"
{
    __declspec(dllexport) TFruityPlug * _stdcall
    CreatePlugInstance (TFruityPlugHost *Host, int Tag)
    {
        return new ModulatorXPlugin (Tag, Host);
    }
}
```
(`NumOutCtrls` komentaras kode „One Internal Controller output" — pasenęs, faktinė reikšmė 8.)
`TCPPFruityPlug` bazė (Barsay `SDK/fp_cplug.h`) suteikia `PlugHost`, `AudioRenderer`, defaultines visų pure-virtual implementacijas, `TranslateMidi`, `ProcessAllParams`, `ShowHintMsg_*`, `Lock/Unlock`; konstruktorius `TCPPFruityPlug(intptr_t SetHostTag, TFruityPlugHost *SetPlugHost, HINSTANCE instance)`.

### 6.6 SaveRestoreState serializacija [patvirtinta kode]

ModulatorX naudoja **JUCE `ValueTree` → `MemoryOutputStream` → `IStream::Write`**:
```cpp
void _stdcall ModulatorXPlugin::SaveRestoreState (IStream *Stream, BOOL Save)
{
    if (Stream == nullptr) return;
    if (Save)
    {
        juce::ValueTree root ("ModulatorX");
        root.setProperty ("version", kStateVersion, nullptr);   // kStateVersion = 1
        root.setProperty ("viewed",  viewedInstance, nullptr);
        for (int i = 0; i < kMaxInstances; ++i)
        {
            auto child = patchToValueTree (capturePatch (instances[i]));
            child.setProperty ("active", instances[i].active, nullptr);
            root.addChild (child, -1, nullptr);
        }
        juce::MemoryOutputStream mos;
        root.writeToStream (mos);
        ULONG written = 0;
        Stream->Write (mos.getData(), static_cast<ULONG> (mos.getDataSize()), &written);
    }
    else
    {
        juce::MemoryBlock mb;
        readAllFromIStream (Stream, mb);
        if (mb.getSize() == 0) return;
        const auto root = juce::ValueTree::readFromData (mb.getData(), mb.getSize());
        if (! root.isValid()) return;
        ... // applyPatch kiekvienam vaikui, active flag'ai, viewedInstance,
            // updateMidiInputRegistration(), editor->refreshControlsFromPlugin()
    }
}
```
SDK docs patarimas (`parameters.html`): „exactly the same amount of data is read from the stream as was previously written … it would be a good idea to first write a version number … and the length of the block you're going to write (so it can be skipped if unknown)." ModulatorX rašo version property, bet bloko ilgio nerašo (readAllFromIStream skaito viską) — „Bimbieras" gali sekti docs patarimu griežčiau. `SaveRestoreState` kviečiamas iš GUI thread `(G)`; `FPD_PluginLoaded =40 // done opening the plugin - note that SaveRestoreState is called before this!`.

### 6.7 Threading modelis [patvirtinta kode]

- UI→audio: lock-free `PendingShapeData` / `PendingEngineSettings` (`alignas(64)`, `std::atomic<bool> ready`, release/acquire exchange `NewTick()` pradžioje); nustatymai — atomics (`midiPortFilter`, `minRangeAtomic`, ...).
- Audio→UI: `std::atomic<float> modulationOutput`, `currentPhase`; UI skaito 30 fps `startTimerHz(30)`.
- CLAUDE.md taisyklės: „No heap allocations in the audio render callback", „Audio ↔ UI communication via lock-free atomics or JUCE FIFO only — never mutexes", „JUCE init is lazy".
- Žinomas pitfall (CLAUDE.md, verbatim): „**MIDI/Audio trigger anchor invalid after FL pattern loop:** `GetSongMixingTime_A()` resets on loop → `ticks < triggerAnchorTicks` → negative phase. Fix: check `if (ticks < triggerAnchorTicks)` → deactivate engine, output held value, wait for new trigger." — aktualu „Bimbieras" morph laikui.
- Dar vienas pitfall: „NoteDivision Beat Values … returns **2x the naive musical value** — this compensates a pipeline factor-of-2. Verified correct." — ModulatorX vidinė laiko skaičiavimo ypatybė; „Bimbieras" turėtų skaičiuoti laiką tiesiogiai iš `GetSongMixingTime_A()` / `AbsPPN` / `FPD_SetSamplesPerTick` ir pasitikrinti empiriškai.

### 6.8 Kiti naudingi dispatcher'ai (ModulatorX kode) [patvirtinta kode]

`FPD_SetBlockSize`, `FPD_SetSampleRate`, `FPD_SetPlaying`, `FPD_SetTimeSig` (`TTimeSigInfo* Value` → `StepsPerBar, StepsPerBeat`), `FPD_SongPosChanged`, `FPD_RoutingChanged`, `FPD_GetParamInfo → PI_Float`, `FPD_GetParamType` (`PT_Default/PT_Percent/PT_Time/PT_Text/PT_Number/PT_Db`), `FPD_ConvertStringToValue` (`TConvertStringToValueData`). Sidechain: `FHD_RegisterSideInput(1, RSIO_Register)` + `FHD_GetNumInOut`/`FHD_GetInName` (headeriuose). `ProcessEvent` gaudo `FPE_Tempo` (BPM float per `T32Bit` union).

**CLAUDE.md pasenęs:** dokumente rašoma `NumOutCtrls = 1`, `NumParams = 66`, „Idle_Public … pump JUCE messages" — kode yra 8/1088 ir tuščias `Idle_Public`. Remtis kodu.

### Pasitikėjimas
- Visas 6 skyrius išskyrus HiDPI: **[patvirtinta kode]** (repo failai).
- HiDPI/scaling elgsena FL'e: **[neišsiaiškinta]**.
- `Plugin.nfo` privalomumas FL 2025: **[patvirtinta kode]** kad ModulatorX taip daro; nepriklausomas patvirtinimas — **[neišsiaiškinta]**.

---

## 7. Barsay FL-Studio-SDK-CMake-Template

Repo: https://github.com/Barsay/FL-Studio-SDK-CMake-Template

### 7.1 Ką shipsina [patvirtinta kode]

**SDK headeriai + implementation** (`SDK/`): `fp_cplug.cpp`, `fp_cplug.h`, `fp_def.h`, `fp_extra.cpp`, `fp_extra.h`, `fp_pathmanager.cpp`, `fp_pathmanager.h`, `fp_plugclass.cpp`, `fp_plugclass.h`, `generictransport.h`. README: „the FL Studio SDK with some slight modifications".

**SDK dokumentacija** (`SDK/SDK_documentation/`, HTML, atidaroma per `index.html`): `doc/fruityplug.html`, `doc/fruityplughost.html`, `doc/fruitypluginfo.html`, `doc/cppfruityplug.html`, `doc/delphifruityplug.html`, `doc/constants.html`, `doc/bitfields.html`, `doc/types.html`, `doc/variables.html`, `doc/functions.html`, `doc/levelparams.html`, `doc/guidelines.html`, `doc/installation.html`, `doc/changes.html`, `doc/gettingstarted/` (`principles.html`, `plugintypes.html`, `creating.html`, `host.html`, `messages.html`, `parameters.html`, `processing.html`, `voices.html`), `doc/examples/` (`fruitygain_c/d.html`, `osc3_c/d.html`, `sine_c/d.html`). Pastaba: `plugintypes.html` repo'e akivaizdžiai nutrūkęs (932 B, tekstas „Generators are divided into two more…" ir baigiasi) — docs kopija vietomis nepilna.

**Oficialūs SDK pavyzdžiai** (`Examples/`, MFC/VC++): `FruityGain_VC`, `InternalController_VC` (vienintelis internal controller pavyzdys — žr. 1 skyrių), `Osc3_VC`, `Saw_VC`. Kiekvienas su savo `CMakeLists.txt`; įjungiami užkomentavus eilutes root CMake.

**Template pluginas** (`Plugin/`): `plugin.cpp`, `plugin.h`, `utils/check_dir.cmake`, `utils/definitions.h.in`, `utils/install_rules.cmake`, `utils/plugin.def.in`.

### 7.2 CMake konfigūracija [patvirtinta kode]

Root `CMakeLists.txt`:
```cmake
cmake_minimum_required(VERSION 3.15)
project(FL_SDK_TEMPLATE)
set(FL_SDK_PATH ${CMAKE_CURRENT_SOURCE_DIR}/SDK )
set(FL_INSTALL_GENERATORS_PATH "C:\\Program Files\\Image-Line\\FL Studio 21\\Plugins\\Fruity\\Generators")
set(FL_INSTALL_EFFECTS_PATH "C:\\Program Files\\Image-Line\\FL Studio 21\\Plugins\\Fruity\\Effects")
#Set compilers. NOTICE: This template only works with VISUAL STUDIO compilers!
#Behaviour with other compilers (e.g. MinGW) is undefined and could (will) not work.
add_subdirectory(SDK)
add_subdirectory(Plugin)
#Uncomment to build example plugins
#add_subdirectory(Examples/Osc3_VC) ...
```
`SDK/CMakeLists.txt`:
```cmake
project(fl_sdk)
add_library(fl_sdk STATIC
        fp_cplug.h fp_cplug.cpp
        fp_def.h
        fp_extra.cpp fp_extra.h
        fp_pathmanager.cpp fp_pathmanager.h
        fp_plugclass.cpp
        fp_plugclass.h generictransport.h)
```
`Plugin/CMakeLists.txt`:
```cmake
project(PLUGIN)
set(IS_EFFECT TRUE)
set(IS_GENERATOR FALSE)
set(PLUGIN_DESCRIPTION "Describe your plugin here")
configure_file(utils/definitions.h.in definitions.h @ONLY)
configure_file(utils/plugin.def.in ${PROJECT_NAME}.def)
include_directories(${CMAKE_CURRENT_BINARY_DIR})
add_library(${PROJECT_NAME}_x64 SHARED
        plugin.h plugin.cpp
        ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.def #include the configured .def file for exporting functions.
        )
target_link_libraries(${PROJECT_NAME}_x64 fl_sdk)
include_directories(${FL_SDK_PATH})
include(utils/check_dir.cmake)
include(utils/install_rules.cmake)
#Definitions needed by Visual Studio compiler
add_definitions(-D_AFXDLL)
set(CMAKE_MFC_FLAG 2)
```
- **Target type:** `SHARED` DLL, vardas `${PROJECT_NAME}_x64` → `PLUGIN_x64.dll`.
- **Eksportas** per `.def` (`utils/plugin.def.in`):
```def
LIBRARY      "${PROJECT_NAME}"
DESCRIPTION  '${PLUGIN_DESCRIPTION}'
EXPORTS
    CreatePlugInstance
```
- **Install/copy į FL Plugins folderį** (`utils/install_rules.cmake`):
```cmake
if(${IS_EFFECT})
    install(TARGETS ${PROJECT_NAME}_x64
            RUNTIME DESTINATION ${FL_INSTALL_EFFECTS_PATH}/${PROJECT_NAME} )
endif()
if(${IS_GENERATOR})
    install(TARGETS ${PROJECT_NAME}_x64
            RUNTIME DESTINATION ${FL_INSTALL_GENERATORS_PATH}/${PROJECT_NAME})
endif()
```
T.y. `cmake --install . --config Release` nukopijuoja DLL į `...\FL Studio 21\Plugins\Fruity\Effects\<PROJECT_NAME>\`. („Bimbieras" su FL 2025 kelią pasikeistų į `FL Studio 2025`; ModulatorX deploy'ina tiesiai per `RUNTIME_OUTPUT_DIRECTORY_RELEASE` be install žingsnio.)
- **MFC:** `-D_AFXDLL` + `CMAKE_MFC_FLAG 2` (dynamic MFC) — reikalingas SDK pavyzdžiams/template GUI; pačiam SDK core MFC nereikia (ModulatorX įrodo, kad `fp_*.cpp` kompiliuojasi be MFC su JUCE GUI).

### 7.3 VS2022 / C++17 specifika [patvirtinta kode + dokumentuota]

- README: „This project is intended to be used on **Windows**, using a **Visual Studio** compiler." MFC komponentai per VS Installer: „e.g. for visual studio 17, MFC version 143" (VS2022 = v17, toolset v143).
- **C++17 template NENUSTATO** — nei root, nei `SDK/`, nei `Plugin/` CMakeLists nėra `CMAKE_CXX_STANDARD` / `target_compile_features`. „Bimbieras" turi pridėti `set(CMAKE_CXX_STANDARD 17)` pats (ModulatorX taip ir daro).
- **Tik Release:** README — „Notice: FL Studio seems to be able to open plugins compiled in release only." Build seka: `cmake -B build -DCMAKE_BUILD_TYPE=Release` → `cmake --build . --config Release` → `cmake --install . --config Release`.
- Root CMake komentaras: „This template only works with VISUAL STUDIO compilers! Behaviour with other compilers (e.g. MinGW) is undefined and could (will) not work."
- `LongName` turi atitikti DLL vardą (SDK komentaras „should be the same as DLL name"; ModulatorX: „Must match DLL filename exactly").

### Pasitikėjimas
- Viskas 7 skyriuje: **[patvirtinta kode]** (repo failai) + **[dokumentuota]** (README).
- Ar template veikia su FL 2025 be pakeitimų (be `Plugin.nfo`): **[neišsiaiškinta]** — template taikosi į FL 21; ModulatorX FL 2025 deploy'ui papildomai rašo `Plugin.nfo`.

---

## Santrauka ir rekomendacijos „Bimbieras"

| Klausimas | Verdiktas |
|---|---|
| Internal controllers | `NumOutCtrls` (statinis maks.) + `FPF_WantNewTick` + `GetName(FPN_OutCtrl=7)` + `OnControllerChanged(HostTag, Index, Value)` iš `NewTick()`; reikšmės `0..FromMIDI_Max` (30-bit); tuščias vardas = slotas ignoruojamas; `FHD_KillIntCtrl=25` šalinimui |
| Kiekis runtime | Fiksuotas maksimumas apkrovos metu; augti virš jo nėra API; aktyvūs slotai gali kisti (tušti vardai); ModulatorX modelis: N fiksuotų išėjimų + N vidinių instancijų |
| MIDI input | `MIDIIn(int &Msg)` (GM) po `Dispatcher(HostTag, FHD_WantMIDIInput=5, 0, 1)`; packed `Status|Data1<<8|Data2<<16|Port<<24`; note-on `(status&0xF0)==0x90 && vel>0`; Patcher'yje reikia Events maršruto (MIDI Out port → From FL Studio → plugin) |
| FPF_NoProcess | Egzistuoja, `1<<6`, `Eff_Render` nekviečiamas; `FPF_Type_Visual = FPF_NoProcess|FPF_NewVoiceParams`; veikia Patcher'yje (Barsay testas) ir Mixer'e (NoteBook precedentas) — „Bimbieras" gali naudoti |
| Glide | Tiesiogiai neįmanoma: SDK neturi slide/glide API; slide notes veikia tik native instrumentams (voice levels); alternatyvos — vidinis morph laikas, pitch bend per MIDI, channel pitch automatizacija (FPE_MIDI_Pitch efektams — neišsiaiškinta) |
| Param notify | `OnParamChanged(HostTag, Index, Value)` — „for the host to store changes" / recordable; `PI_Float` parametrams float bit-cast; `FHD_SetDirty=48` neautomatizuojamiems tweak'ams |
| Architektūra | ModulatorX = veikiantis šablonas: `TCPPFruityPlug` + JUCE 7.0.12 (FetchContent, GPLv3) tik GUI; `addToDesktop(0, parentHWND)`; lazy `initialiseJuce_GUI()` iš `FPD_ShowEditor`; C++17, VS2022, `*_x64.dll` į `Plugins\Fruity\Effects\<Name>\` + `Plugin.nfo`; tik Release |

**Praktinės rekomendacijos (įrodymais pagrįstos):**
1. Flags: `FPF_Type_Visual | FPF_WantNewTick` (= `FPF_NoProcess | FPF_NewVoiceParams | FPF_WantNewTick`); apsvarstyti `FPF_CantSmartDisable` (empirinis testas).
2. `NumOutCtrls` pasirinkti iš karto su atsarga (pvz., 8–16 snapshot/macro išėjimų) — vėliau padidinti nebus įmanoma; nenaudojamus slotus slėpti tuščiais `GetName` vardais.
3. Controller reikšmes stumti tik iš `NewTick()`, `0..FromMIDI_Max`, be heap/lock'ų; `ProcessParam` saugotis `REC_InternalCtrl` feedback'o.
4. MIDI registraciją įjungti tik kai reikia (ModulatorX patirtis: besąlyginė registracija atveda pattern MIDI ir gadina kitus režimus).
5. Snapshot recall → `OnParamChanged` kiekvienam pasikeitusiam parametrui + savo GUI refresh; `PI_Float` deklaruoti per `FPD_GetParamInfo`, jei norimi float parametrai.
6. Morph laiką skaičiuoti iš `GetSongMixingTime_A()` / `AbsPPN` (=48) / `FPD_SetSamplesPerTick`; saugotis pattern loop anchor reset'o.
7. Glide morph'ui — vidinis laikas/parametras, ne FL slide notes.
8. Build: CMake ≥3.22, VS2022 x64, C++17, JUCE 7.x FetchContent (`juce_gui_basics`, `juce_data_structures`), `OUTPUT_NAME "Bimbieras_x64"`, `PREFIX ""`, deploy į `FL Studio 2025\Plugins\Fruity\Effects\Bimbieras\` + `Plugin.nfo`; testuoti tik Release. GPL suderinamumą su JUCE įvertinti iš anksto.
9. Neišsiaiškintos dalys, kurias reikia empiriškai ištestuoti FL 2025: (a) MIDI routing taisyklė mixer slot'e; (b) ar `FPE_MIDI_Pitch` pasiekia efektus; (c) smart-disable sąveika su `FPF_NoProcess`; (d) HiDPI; (e) `Plugin.nfo` privalomumas.

---

## Šaltiniai (pilni URL)

**Repo failai (raw):**
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/fp_plugclass.h
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/fp_def.h
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/fp_cplug.h
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/Examples/InternalController_VC/TestPlug.cpp
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/CMakeLists.txt
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/Plugin/CMakeLists.txt
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/CMakeLists.txt
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/Plugin/utils/install_rules.cmake
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/Plugin/utils/plugin.def.in
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/README.md
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/fruityplughost.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/fruityplug.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/gettingstarted/parameters.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/gettingstarted/host.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/gettingstarted/messages.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/gettingstarted/processing.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/gettingstarted/voices.html
- https://raw.githubusercontent.com/Barsay/FL-Studio-SDK-CMake-Template/HEAD/SDK/SDK_documentation/doc/gettingstarted/plugintypes.html
- https://raw.githubusercontent.com/KennyTheBoss05/ModulatorX/HEAD/CMakeLists.txt
- https://raw.githubusercontent.com/KennyTheBoss05/ModulatorX/HEAD/Source/ModulatorXPlugin.h
- https://raw.githubusercontent.com/KennyTheBoss05/ModulatorX/HEAD/Source/ModulatorXPlugin.cpp
- https://raw.githubusercontent.com/KennyTheBoss05/ModulatorX/HEAD/Source/TriggerManager.cpp
- https://raw.githubusercontent.com/KennyTheBoss05/ModulatorX/HEAD/Source/PluginEditor.cpp
- https://raw.githubusercontent.com/KennyTheBoss05/ModulatorX/HEAD/README.md
- https://raw.githubusercontent.com/KennyTheBoss05/ModulatorX/HEAD/CLAUDE.md
- https://raw.githubusercontent.com/KennyTheBoss05/ModulatorX/HEAD/docs/FL_Internal_Controller_Research.md
- https://raw.githubusercontent.com/KennyTheBoss05/ModulatorX/HEAD/.github/workflows/build.yml
- https://raw.githubusercontent.com/tonikasoft/fpsdk/HEAD/src/host.rs
- https://raw.githubusercontent.com/tonikasoft/fpsdk/HEAD/src/cxx/wrapper.cpp
- https://raw.githubusercontent.com/tonikasoft/fpsdk/HEAD/examples/simple.rs

**Forumas / manualai:**
- https://forum.image-line.com/viewtopic.php?t=12092
- https://forum.image-line.com/viewtopic.php?p=26368#p26368
- https://forum.image-line.com/viewtopic.php?t=339278
- https://forum.image-line.com/viewtopic.php?t=226989
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/pianoroll.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Patcher.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/MIDI%20Out.htm
- https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Fruity%20Keyboard%20Controller.htm

**Repo medžiai:**
- https://api.github.com/repos/KennyTheBoss05/ModulatorX/git/trees/HEAD?recursive=1
- https://api.github.com/repos/Barsay/FL-Studio-SDK-CMake-Template/git/trees/HEAD?recursive=1
- https://api.github.com/repos/tonikasoft/fpsdk/git/trees/HEAD?recursive=1

*Pastaba: citatos gautos per web_fetch iš raw failų; forumo puslapiai be login rodo tik dalį įrašų (t=339278 reflex atsakymas ir t=226989 diskusija nutrūkę — tai pažymėta atitinkamose vietose).*
