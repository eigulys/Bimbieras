# Projekto užduotis: Native FL Studio „Macro, Snapshot & Morphing“ Internal Controller įskiepis

Veik kaip vyresnysis C++ garso programinės įrangos ir DAW įskiepių architektas. Tavo užduotis – suprojektuoti ir padėti sukurti **native FL Studio įskiepį** (Internal Controller), skirtą valdyti kitus FL Studio ir VST įskiepius naudojant Macro rankenėles, Snapshotus ir sklandų Morfingą tarp jų.

## 1. Pagrindinis tikslas
Naujas C++ native įskiepis turi turėti **~0.0% CPU apkrovą standby režime**, veikti su **32-bitų float raiška** ir eksponuoti savo išėjimus kaip standartinius **FL Studio Internal Controllers** (tiek Patcher raudoniems taškams, tiek visame FL Studio per *Link to controller -> Internal controller*).

## 2. Rekomenduojamas Tech Stack ir privalomi šaltiniai (References)
Kadangi oficiali FL Studio SDK dokumentacija yra sena, privalai remtis šiais patikrintais moderniais atvirojo kodo pavyzdžiais ir šablonais:
1. **Pagrindinė architektūrinė nuoroda (FL SDK + JUCE UI hibridas):**
   - `https://github.com/KennyTheBoss05/ModulatorX` – pavyzdys, kaip sujungti **FL Studio Plugin SDK (`TCPPFruityPlug`)** su **JUCE (`juce_gui_basics`, `juce_data_structures`)** naudojant JUCE tik grafinei sąsajai ir duomenų struktūroms (be JUCE plugin wrapperio), kompiliuojant su CMake + Visual Studio 2022 (C++17, x64).
2. **CMake ir FL SDK šablonas:**
   - `https://github.com/Barsay/FL-Studio-SDK-CMake-Template` – CMake konfigūracija, paruošti `SDK` antraštiniai failai ir `SDK/SDK_documentation`.
3. **Alternatyva (jei būtų svarstomas Rust):** `https://github.com/tonikasoft/fpsdk` (parodo švarų `TFruityPlugHost->OnControllerChanged` iškvietimą).
4. **Oficiali FL Studio SDK tema forume:** `https://forum.image-line.com/viewtopic.php?t=12092`.

Prieš rašydamas kodą, išanalizuok `ModulatorX` ir `FL-Studio-SDK-CMake-Template` struktūrą.

## 3. Funkciniai reikalavimai
1. **Daugiakanaliai Internal Controller išėjimai:**
   - Įskiepis turi registruoti N nepriklausomų vidinių valdiklių išėjimų (pvz., 16 arba 32 „Out 1..N“ valdiklių, matomų *Remote Control Settings -> Internal controller* meniu ir *Patcher*).
2. **Macro valdikliai su Range nustatymais:**
   - Bent 8 Macro rankenėlės (kurios pačios yra automatizuojami įskiepio parametrai, kad vartotojas galėtų jas automatizuoti FL Studio Playlist'e).
   - Kiekviena Macro rankenėlė gali būti susieta su keliais išėjimais (Outputs), kiekvienam ryšiui nustatant individualų `Min` (0.0–1.0), `Max` (0.0–1.0), poliškumą (invertavimą) ir kreivės įtempimą (tension/curve).
3. **Snapshots ir Morphing:**
   - Galimybė išsaugoti kelis Snapshot'us (iki 16 būsenų: Macro rankenėlių pozicijas ir/arba tiesiogines išėjimų reikšmes).
   - Du **Morph** valdikliai, leidžiantis tolygiai interpoliuoti (linijiniu arba S-kreivės būdu) tarp pasirinktų Snapshot'ų. Vienas paremtas X/Y su laisvai pasirenkamais 4 snap6otais, kitas elektron octatrack scenes stiliaus morfinimas su A ir B scena, 5 kuria užkraunamas pasirinktas snapšotas ir faderio pagalba galima morfinti tarp dviejų scenų, gyvai keičiant/įkraunant naujus snapšotus.
   - Galimybė įjungti lengvą reikšmių glodinimą (*One-pole smoothing*), kad staigūs perėjimai nesukeltų garsinių spragtelėjimų tiksliniuose VST.
   -  galimybė keisti snapšoptus natomis iš playlisto (natų range laisvai pasirenkamas nustatant žemiausią natą kuri aktyvuoja pirmą snapšotą, visi kiti aktyvuojami sekančiomis natomis, eilės tvarka)

## 4. Kritiniai FL Studio SDK techniniai reikalavimai
- **0% CPU Standby:** Audio apdorojimo funkcijoje (`Process` / `NewTick`) nenaudoti sunkių skaičiavimų, jei niekas nesikeičia. Taikyti griežtą *dirty-check* mechanizmą: kviesti `PlugHost->OnControllerChanged(...)` ir skaičiuoti išėjimus **tik tada**, kai pasikeitė įvesties parametras, Morph reikšmė arba kol vyksta aktyvus smoothing'as.
- **Vėliavėlės (Flags):** Teisingai sukonfigūruoti `FPF_Type_Effect` (kad veiktų tiek Mixer, tiek Patcher aplinkoje be garso iškraipymo – tiesioginis audio pass-through arba `FPF_NoProcess` / tylus efektas pagal FL SDK reikalavimus) ir `FPF_WantNewTick` (jei reikia glodinimo pagal tick'us).
- **Būsenos išsaugojimas (`SaveRestoreState`):** Visi Macro nustatymai, range matricos, Snapshot'ai ir Morph būsena privalo būti serializuojami (pvz., JSON arba binary ValueTree) per FL SDK `SaveRestoreState`, kad pilnai išsisaugotų `.flp` projektuose ir `.fst` presetuose.
- **Kompiliavimas ir diegimas:** Tik **x64 Release** režimu (`_x64.dll` pavadinimo konvencija, nes FL Studio dažnai nekrauna Debug build'ų). Paruošti CMake post-build arba install skriptą, kopijuojantį DLL į FL Studio `Plugins/Fruity/Effects/<PluginName>/` aplanką.
- **UI ir HiDPI:** Korektiškas Win32 `HWND` įterpimas iš FL Studio į JUCE komponentą ir FL Studio GUI skalavimo palaikymas.

## 5. Darbo eiga (kaip turi veikti dabar)
1. Pirmiausia pateik aiškią projekto aplankų struktūrą ir CMake konfigūracijos planą, pagrįstą `ModulatorX` ir `FL-Studio-SDK-CMake-Template`.
2. Aprašyk C++ klasių architektūrą (atskiriant FL SDK host tiltą, Macro/Snapshot/Morph matematinį variklį be dinaminės atminties alokacijų audio gijoje ir JUCE UI sluoksnį).
3. Tik po mano patvirtinimo pradėk generuoti veikiantį minimalų prototipą (MVP) su 4 Macro, 2 Snapshot'ais, 1 Morph slankikliu ir 4 Internal Controller išėjimais.