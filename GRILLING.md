# „Žirnis“ — Grilling klausimai, 1 ratas

Pagal `PROJECT.md`. Čia tik **frontier** klausimai — sprendimai, kuriuos galima priimti dabar, nes jų prielaidos jau aiškios. Klausimai, priklausantys nuo tavo atsakymų, bus 2 rate.

**Kaip atsakyti:** prie kiekvieno klausimo įrašyk `Taip` (priimi ➡️ rekomendaciją) arba savo sprendimą / patikslinimą. Užpildyk `Atsakymas:` eilutes. Kai atsakysi, perskaičiuosiu frontier ir pateiksiu 2 ratą. Nieko neimplementuosiu, kol nepatvirtinsi bendro supratimo (`PROJECT.md` §5).

---

❓ **Q1** - **Platinimas ir JUCE licencija**: `PROJECT.md` §2 numato JUCE hibridą (`juce_gui_basics`, `juce_data_structures`) kaip `ModulatorX`. JUCE yra dual-licencija: GPL v3 arba komercinė. Jei įskiepis bus platinamas uždaru kodu komerciškai, GPL netiks — reikės JUCE licencijos arba gryno Win32 UI (tai keistų architektūrą). Ar patvirtini, kad įskiepis bus asmeniniam / nekomerciniam naudojimui arba platinamas atvirai (GPL)?

➡️ Taip — nekomercinis / atviro kodo kelias; JUCE GPL pakanka, architektūra lieka kaip §2.

**Atsakymas:**
Taip
---

❓ **Q2** - **Įskiepio pavadinimas ir DLL vardas**: Aplankas „Žirnis“, bet §4 reikalauja `_x64.dll` konvencijos ir diegimo į `Plugins/Fruity/Effects/<PluginName>/`. Ne ASCII simboliai DLL varduose ir keliuose — rizika. Koks bus FL rodomas pavadinimas ir techninis vardas?

➡️ FL rodomas pavadinimas „Žirnis“; techninis vardas `Zirnis`: `Zirnis_x64.dll`, diegimo aplankas `Zirnis`.

**Atsakymas:**
Bimbieras
---

❓ **Q3** - **Fiksuoti dydžiai ir etapavimas**: §3.1 sako N = 16 arba 32, §3.2 — „bent 8“ macro, §3.3 — iki 16 snapshotų. §5.2 reikalauja matematinio variklio be dinaminės atminties alokacijų audio gijoje, todėl dydžiai turi būti fiksuoti compile-time. Ar fiksuojam: **8 macro, 16 snapshotų, 32 išėjimai**, o MVP (§5.3) realizuoja tik 4 macro, 2 snapshotus, 1 morph slankiklį ir 4 išėjimus; pilnas rinkinys — 2 etape?

➡️ Taip — 8 / 16 / 32 kaip compile-time konstantos; MVP = 4 / 2 / 1 / 4, likę funkcionalumai 2 etape.

**Atsakymas:**
10 makro rankenėlių, kiekvienai macro galima pridėti iki 12 parametrų su individualiais min/max ir perdavimo kreve. iki 32 snapšotų. nesu tikras ką reiškia "išėjimai" čia reikia patikslinimo. Macro, parameter assignmen ir snapšots turėtų veikti "+" logika, tai yra pradedame su keletu ir prireikus pridedame daugiau.
---

❓ **Q4** - **Snapshotų turinys**: §3.3 sako snapshotai saugo „Macro rankenėlių pozicijas **ir/arba** tiesiogines išėjimų reikšmes“ — dviprasmiška. Jei snapshotas saugo ir tiesiogines išėjimų reikšmes, reikia pirmumo taisyklių prieš mapping matricą (kas laimi, kai macro ir snapshotas nesutampa). Ar snapshotas = **tik macro reikšmių vektorius**, o išėjimai visada skaičiuojami per mapping matricą?

➡️ Taip — snapshotas = 8 macro float'ų; išėjimas = mapping(matrica, macro). Vienas tiesos šaltinis, jokių konfliktų; „tiesioginės išėjimų reikšmės“ atmetamos.

**Atsakymas:**
Taip — snapshotas = macro float'ų; išėjimas = mapping(matrica, macro). Vienas tiesos šaltinis, jokių konfliktų; „tiesioginės išėjimų reikšmės“ atmetamos.
---

❓ **Q5** - **Keli macro → vienas išėjimas**: §3.2 leidžia vieną macro susieti su keliais išėjimais, bet nepasako, ar **keli macro** gali valdyti tą patį išėjimą ir kaip reikšmės jungiamos. Ar leidžiam kelis macro vienam išėjimui, o reikšmes sumuojam?

➡️ Taip — keli macro → vienas išėjimas; kiekvienas ryšys pritaiko savo Min/Max/invert/tension, tada indėliai sumuojami ir apribojami [0, 1].

**Atsakymas:**
Išėjimų samprata man vis dar nesuprantama, reikia patikslinimo. Kiek  spėju, tai gali būti kalbama apie prisegamus parametrus prie macro valdiklių, ar taip? o ta paty parametrą (tarkim filtro cut off) galivaldyti keli macro, su skirtingais min/max ir kreivėm. tokiu atveju indėliai sumuojami ir apribojami [0, 1].
---

❓ **Q6** - **Kreivės modelis (tension)**: §3.2 mini „kreivės įtempimą (tension/curve)“. Ar tai vienas skaitinis parametras kiekvienam ryšiui, ar pasirenkamų kreivių tipų (linear/exp/log/S) sąrašas?

➡️ Vienas `tension` parametras [-1, 1] kiekvienam ryšiui: 0 = tiesinė, teigiamas/neigiamas = įtempimas (kaip FL mapping formulėse). Be atskirų kreivių tipų pasirinkimo.

**Atsakymas:**
kreivė turėtų būti laisvai redaguojama, pridedant lūžio taškus. kreivių tipai tinka standartiniai iš fl studio, taip pat turėtų buti snap to grid opcija, norint padaryti pavyzdziui pustoniais išdėstyta macro. 
---

❓ **Q7** - **Morph variklių ir automatizacijos konfliktas**: X/Y morph, A/B faderis, natų triggeris, rankinis rankenėlių sukimas ir FL playlist automatizacija — visi rašo į tas pačias macro reikšmes. §3 nenustato pirmumo. Kokia taisyklė?

➡️ „Last-writer-wins“: macro reikšmę nustato paskutinis pasikeitęs šaltinis; jokių šaltinių užraktų ar prioritetų. Abu morph varikliai naudojami pakaitomis, paskutinis pakeitimas laimi.

**Atsakymas:**
taip
---

❓ **Q8** - **X/Y morph interpoliacija**: §3.3 — X/Y pad su 4 laisvai pasirenkamais snapshotais. Kaip skaičiuojamos tarpinės reikšmės ir ar X/Y patys yra automatizuojami?

➡️ Bilinearinė interpoliacija: 4 snapshotai kampuose, X/Y ∈ [0, 1], svoriai pagal plotą. X ir Y — atskiri automatizuojami įskiepio parametrai (playlist).

**Atsakymas:**
Bilinearinė interpoliacija: 4 snapshotai kampuose, X/Y ∈ [0, 1], svoriai pagal plotą. X ir Y — atskiri automatizuojami įskiepio parametrai (playlist). jei nepasirinkti visi 4 snapšotai, tai mofninimas į "tuščią" zoną neleidžiamas.
---

❓ **Q9** - **A/B scenos: nuoroda ar kopija**: §3.3 — Octatrack scenes stilius: A ir B scenos, faderis, „gyvai keičiant/įkraunant naujus snapshotus“. Ar scena yra snapshoto **kopija**, ar **nuoroda į lizdą**? Nuo to priklauso, ar redaguojant snapshotą scena atsinaujina iškart.

➡️ Scena = nuoroda į snapshoto lizdo indeksą (1..16), ne kopija. Faderis interpoliuoja A→B; pakeitus lizdo turinį ar pasirinkimą, scena atsinaujina iškart (tikras „live“ režimas).

**Atsakymas:**
Scena = nuoroda į snapshoto lizdo indeksą (1..16), ne kopija. Faderis interpoliuoja A→B; pakeitus lizdo turinį ar pasirinkimą, scena atsinaujina iškart (tikras „live“ režimas). veikimas įdentiškas octatrack - ikrauni į neaktyvią scena snapšotą (tarkim kai faderis ties A, tai B gaunasi neaktyvi). o jei įkraunama į aktyvią, tai tada gaunasi instant šuolis į tą snapšot. 
---

❓ **Q10** - **Interpoliacijos kreivės režimas**: §3.3 — „linijiniu arba S-kreivės būdu“. Ar režimas vienas globalus, ar atskiras kiekvienam morph varikliui?

➡️ Atskiras nustatymas kiekvienam varikliui (X/Y ir A/B): `Linear` arba `S-curve` (smoothstep), saugoma būsenoje. Numatytasis — Linear.

**Atsakymas:**
X/Y ir A/B yra linijinis, smoothstep ir morph trukmė reikalingi snapshot'us keičiant per natas. Kadangi kursime native iskiepi, šias reikšmes galime kogeruoti kiekvienam perėjimui naudodomi natos velocity
---

❓ **Q11** - **Smoothing modelis**: §3.3 — one-pole glodinimas, §4 — dirty-check. Kur glodinama: macro reikšmės ar išėjimai? Koks laikas ir valdymas?

➡️ Glodinami **tik išėjimai** (po mapping/clamp), ne macro. Globalus laikas ms (numatytasis 10, 0 = išjungta), one-pole būsena kiekvienam išėjimui. Konvergavus (ε) dirty flag nuimamas → standby ~0% CPU.

**Atsakymas:**
nelabai suprantu klausimo, tad renkuosi tavo pasiūlytą atsakymą. Taip
---

❓ **Q12** - **Natų triggerio elgsena**: §3.3 — žemiausia nata pasirenkama, sekančios natos aktyvuoja snapshotus eilės tvarka. Detalės: velocity? note-off? nata už diapazono? šuolis ar glide?

➡️ Note-on aktyvuoja (velocity ignoruojama), note-off nieko nedaro; nata `base + i` → snapshotas `i + 1` (i = 0..15); už diapazono — ignoruojama. Triggeris iškart nustato macro reikšmes (matomas host/UI), o šuolį sušvelnina išėjimų smoothing. Numatyta bazinė nata — C4 (60). MIDI gavimo mechanizmą native FL pluginui patikrinsiu SDK pats (žr. faktų sąrašą).

**Atsakymas:**
nuspausta nata aktyvuoja snapšotą. žemiausia nata tiesiog indikuoja snapšotam priskirtos natų sekos pradžią. specialių "galių" ji neturi, veikia kaip ir kitos snapshot aktyvuojancios natos. (Ši ideja pasiskolinta iš camelaudio alchemy, kuri taip pat turėjo morh skyrių su tokia funkcija). Velocity nustatomorh greiti - kuo žemesnis velocity, tuo ilgesnis morh. Ši funkcija turėtų būti pasirenkama (on/off). Jei įmanoma įgalinti fl studio playlist "glide" funkcijija, kuria būtų galima labai tiksliai reguliuoti perėjimo trukme, persidengiant natom. 
---

❓ **Q13** - **Automatizuojamų parametrų sąrašas**: Kurie parametrai matomi FL automatizacijoje / playlist'e, o kurie lieka tik būsenoje?

➡️ Automatizuojami: 8 macro, Morph X, Morph Y, A/B faderis. Nustatymai (Min/Max/tension, smoothing, bazinė nata, snapshotų/scenų pasirinkimai) — tik būsenoje, ne automatizacijoje.

**Atsakymas:**
Automatizuojami: macro, Morph X, Morph Y, A/B faderis, scenų A/B užkrovimas snapshotais. Nustatymai (Min/Max/tension, smoothing, bazinė nata, snapshotų/scenų pasirinkimai) — tik būsenoje, ne automatizacijoje.
---

❓ **Q14** - **Audio kelias ir flag'ai**: §4 — `FPF_Type_Effect` + pass-through **arba** `FPF_NoProcess` / tylus efektas. Kurį kelią renkamės Mixer ir Patcher suderinamumui?

➡️ `FPF_Type_Effect` + paprastas audio pass-through (kopijavimas), kad veiktų abiejose aplinkose; `FPF_WantNewTick` glodinimo tick'ams. `FPF_NoProcess` tikslią elgseną patikrinsiu SDK prieš galutinį flag'ų rinkinį.

**Atsakymas:**
logiškiausia atrodo naudoti FPF_NoProcess nes kuriamas iskiepis neapdoros jokio audio.
---

❓ **Q15** - **Serializacijos formatas**: §4 — JSON arba binary ValueTree per `SaveRestoreState` (.flp / .fst). Kurį?

➡️ Binary JUCE `ValueTree` stream su versijos antrašte. Serializacija FL tilt / UI sluoksnyje; matematinis variklis lieka be JUCE priklausomybių ir be dinaminės atminties audio gijoje.

**Atsakymas:**
nežinau apie ką kalbi, tai sutinku su tavo pasiūlymu
---

❓ **Q16** - **MVP UI apimtis**: §5.3 MVP = 4 macro, 2 snapshot, 1 morph slankiklis, 4 išėjimai. Kokia konkreti UI apimtis MVP ir koks dydžio/HiDPI modelis?

➡️ Minimali UI: 4 rankenėlės, 2 snapshot save/load mygtukai, 1 morph faderis (A→B), mapping sąrašas su skaitiniais Min/Max/Invert/Tension laukais. Fiksuoto loginio dydžio UI su FL HiDPI skalavimu (resize — vėliau). X/Y pad, A/B scenų pasirinkimas, natų nustatymai — 2 etape.

**Atsakymas:**
taip
---

❓ **Q17** - **Verifikacija**: Kaip tikrinam „~0% CPU standby“, dirty-check, būsenos išsaugojimą ir internal controller registraciją?

➡️ Variklio unit testai (atskiras CMake target be FL Studio: mapping, morph, smoothing, serializacija) + rankinis FL checklist: standby CPU, .flp reload, Patcher raudoni taškai, *Link to controller*, playlist automatizacija.

**Atsakymas:**
taip
---

❓ **Q18** - **UI kalba**: Lietuvių ar anglų?

➡️ Anglų UI (FL ekosistemos konvencija, parametrų vardai anglų); dokumentacija ir komunikacija — lietuvių.

**Atsakymas:**
taip
---

## Faktai — SDK tyrimas paleistas fone (rezultatai bus panaudoti 3 rate)

- Kaip FL SDK registruoja ir rodo internal controller išėjimus (`OnControllerChanged` tag'ai, pavadinimai, matomumas *Link to controller* / Patcher) — `ModulatorX` + `FL-Studio-SDK-CMake-Template`.
- Kaip native FL efektas gauna MIDI natas (flag'ai / `MIDIIn` / Patcher MIDI routing) — SDK + forumo tema.
- Kaip pluginas praneša host'ui apie savo pakeistus parametrus (macro reikšmių atnaujinimas iš snapshotų / natų).
- Tiksli `FPF_NoProcess`, `FPF_WantNewTick`, `FPF_Type_Effect` elgsena.
- `ModulatorX` struktūra, JUCE versija ir licencija; Barsay CMake šablono konfigūracija.
- Win32 `HWND` įterpimo ir FL GUI skalavimo API.

---

# 2 ratas — frontier po tavo atsakymų

**Užfiksuoti sprendimai iš 1 rato:** pavadinimas **Bimbieras** (`Bimbieras_x64.dll`, aplankas `Bimbieras`; projekto aplankas lieka „Žirnis“); GPL / nekomercinis; snapshotas = macro reikšmių vektorius; last-writer-wins; X/Y bilinear + automatizuojami X/Y; A/B scenos = nuorodos į lizdus (Octatrack stilius); X/Y ir A/B interpoliacija linijinė, smoothstep + trukmė — natų perėjimams, velocity → morph greitis (on/off); one-pole smoothing išėjimuose su dirty-check; automatizuojami macro, X, Y, A/B faderis, scenų užkrovimas; `FPF_NoProcess` pageidaujamas (laukia SDK patikros); binary ValueTree serializacija; unit testai + FL checklist; anglų UI. Talpos: **10 macro, iki 12 priskyrimų/macro, iki 32 snapshotų**, „+“ logika.

SDK tyrimas vyksta fone — klausimai, priklausantys nuo jo (išėjimų dinaminė registracija, MIDI/glade mechanizmas, galutiniai flag'ai), bus 3 rate. Čia tik tai, ką galima spręsti dabar.

**Kaip atsakyti:** `Taip` = priimi ➡️ rekomendaciją, arba įrašyk savo sprendimą.

---

❓ **R2-Q1** - **„Išėjimų“ sąvoka ir modelio patvirtinimas**: Native FL pluginas **negali tiesiogiai įrašyti reikšmių į kito plugino parametrus**. FL mechanizmas toks: pluginas eksponuoja virtualius valdiklius („internal controllers“), kurie atsiranda *Link to controller → Internal controller* sąraše ir Patcher raudonuose taškuose. Tu **FL pusėje** pririši norimą taikinį (pvz., filtro cutoff) prie mūsų išėjimo „Out 1“. Mūsų plugino **viduje** grandinė yra: `Macro rankenėlė → (Min/Max + kreivė) → Out N`. Tai dvi sluoksninės jungtys: (1) macro → Out plugino viduje, (2) Out → tikslinis parametras FL pusėje. Tavo Q3 atsakyme „parametrai, pridedami prie macro“ = sluoksnis (1), t. y. vidiniai Out išėjimai; „Out“ yra tarpininkas, leidžiantis valdyti **bet kurį** FL/VST parametrą be tiesioginės integracijos. Vieną Out galima FL pusėje pririšti prie kelių taikinių; kelis macro galima jungti į tą patį Out — indėliai sumuojami ir apribojami [0, 1] (kaip Q5). Ar patvirtini šį modelį?

➡️ Taip — modelis `macro → (min/max + kreivė) → Out → FL link → taikinys`; „parametrai“ = vidiniai Out išėjimai; keli macro → vienas Out = suma + clamp.

**Atsakymas:**
dar šiek tiek neaišku dėl sumavimo, kaip keli macro sumuojasi į vieną "out". nasakau, jog cia klaida, tiesiog dar nesupratau logikos. Galiu pritarti tavopasiulytamvariantui, jei jis leis išpildyti mano nurodytas funkcijas, t.y. su makro valdyti po keleta skirtingų parametrų, mofinti tarp visų macro kurie turi prisegtus įvairių parametrų valdymus. taip pat parametrai pri emacro gali būti prisegti ne iš vieno o kelių skirtingų vst ar native fl pluginų. Jei tavo pasiūlymas tai įgyvendina, tada jis man tinka.
---

❓ **R2-Q2** - **„+“ logika: pradiniai kiekiai ir trynimas**: Q3 — pradedam nuo kelių, pridedam prireikus. Talpos fiksuotos compile-time (10 macro, 12 priskyrimų/macro, 32 snapshotai), kad audio gija būtų be dinaminės atminties. Kiek pradinių vienetų UI rodo, ir ar leidžiam trynimą?

➡️ MVP startas: 4 macro, 2 snapshotai, 4 Out (Out skaičius galutinai po SDK tyrimo); „+“ prideda iki talpos; leidžiam ir trynimą (pašalinus macro/snapshotą, jo jungtys išvalomos); vienetų pertvarkymas (reorder) — ne MVP.

**Atsakymas:**
Taip, tik 4 snapšotai nuo pat pradziu
---

❓ **R2-Q3** - **Kreivės redaktorius: lūžio taškai ir segmentai**: Q6 — laisvai redaguojama kreivė su lūžio taškais + standartiniai FL kreivių tipai. Detalės: kiek taškų, kokia interpoliacija tarp jų, ar lieka atskiras invert toggle?

➡️ Kreivė = laužtinė (breakpoints): iki 16 taškų įskaitant galus (0,0) ir (1,1); tarp taškų — tiesinė interpoliacija; FL stiliaus presetai (Linear, Exp, Log, S ir kt.) sugeneruoja pradinę taškų seką, kurią galima laisvai redaguoti; atskiras invert toggle atmetamas (kreivė gali būti mažėjanti). Min/Max lieka ir taikomi po kreivės: `out = min + curve(x) * (max - min)`.

**Atsakymas:**
pradžiai tinka tavo variantas, kai jau turėsim prototipą, matysim ar reikia tobulinti
---

❓ **R2-Q4** - **Snap-to-grid semantika**: Q6 — snap to grid, pvz., „pustoniais išdėstyta macro“. Kuriai ašiai taikomas grid ir koks žingsnis?

➡️ Grid abiem ašims (X = macro įvestis, Y = išėjimo reikšmė), dalijimų skaičius konfigūruojamas (numatytasis 12 → 1/12 žingsnis „pustoniams“), snap toggle on/off; tempiami taškai prilimpa prie artimiausio grid mazgo.

**Atsakymas:**
taip
---

❓ **R2-Q5** - **X/Y pad su nepilnais kampais**: Q8 — morphing į „tuščią“ zoną neleidžiamas. Kaip elgtis, kai priskirti ne visi 4 kampai?

➡️ X/Y pad neaktyvus (disabled), kol visi 4 kampai turi snapshotus; UI rodo, kurių trūksta. Alternatyva — apriboti X/Y iki priskirtų kampų stačiakampio (leistų morph išilgai kraštinės su 2 kampais) — sudėtingiau; siūlau ją 2 etapui, jei reikės.

**Atsakymas:**
Manau, jog naikinam X/Y visai, geriau padarom, jog snapšotų langas (kur išdėstyti snapšot) veikia kaip morf table. tai yra žymekliu galima tempti per visą lauką o parametrai interpoliuojami priklausomai nuo padėties tarp "liečiamų" snapšotų. toks morf modelis buvo ir mano minėtame camelaudio alchemy.
---

❓ **R2-Q6** - **A/B scenų aktyvumo taisyklė**: Q9 — Octatrack stilius: krovimas į neaktyvią sceną = paruošimas, į aktyvią = instant šuolis. Kada scena laikoma „neaktyvia“? Faderis ties A (0) → B neaktyvi. O faderiui viduryje?

➡️ Scena neaktyvi tik kai jos faderio svoris = 0 (faderis visiškai kitoje pusėje). Krovimas į neaktyvią — tik paruošia (garsas nesikeičia); krovimas į aktyvią (svoris > 0) — instant šuolis į naują snapshotą (su išėjimų smoothing). Faderiui viduryje abi aktyvios → bet kuris krovimas iškart keičia garsą proporcingai svoriui. Tas pats galioja automatizuojant scenų užkrovimą (Q13).

**Atsakymas:**
taip
---

❓ **R2-Q7** - **Natų morph: trukmė, velocity, retrigger**: Q10/Q12 — velocity → morph greitis (on/off), smoothstep natų perėjimams. Reikia konkrečių skaičių ir kraštinių atvejų.

➡️ Velocity režimas (toggle, numatytasis OFF): kai ON, trukmė = tiesinė atvirkštinė priklausomybė nuo velocity tarp `MinTime` ir `MaxTime` (numatyta 20 ms @ vel 127 … 1000 ms @ vel 1); kai OFF — fiksuotas `MorphTime` (numatytas 100 ms, ribos 1–2000 ms). Kreivė — smoothstep. Note-off ignoruojamas (morph užbaigiamas). Nauja nata morph'o metu → retrigger: naujas perėjimas nuo dabartinių interpoliuotų reikšmių. Glide/portamento iš playlist — laukia SDK tyrimo (3 ratas).

**Atsakymas:**
taip, tik bandom 10 ms @ vel 127
---

❓ **R2-Q8** - **MVP apimtis vs. kreivių redaktorius**: Q16 priimta (minimali MVP UI), bet Q6 reikalauja laisvos kreivės su lūžio taškais — tai rimčiausia UI dalis. Ar kreivių redaktorius bus MVP, ar 2 etape?

➡️ MVP: skaitiniai Min/Max + kreivės preseto pasirinkimas (be taškų redaktoriaus); „+“ mygtukai macro/snapshotams; 1 morph faderis (A→B); 4 Out. 2 etape: laužtinių kreivių redaktorius + snap-to-grid, X/Y pad, A/B scenos, natų triggeris, velocity morph. Jei nori kreivių redaktoriaus iškart MVP — pasakyk, tai pakeis etapavimą.

**Atsakymas:**
taip
---

❓ **R2-Q9** - **Automatizacija: scenų užkrovimo parametrai**: Q13 — „scenų A/B užkrovimas snapshotais“ automatizuojamas, bet „snapshotų/scenų pasirinkimai“ tik būsenoje. Patikslinu interpretaciją.

➡️ Automatizuojami discrete parametrai `Scene A Load` ir `Scene B Load` (reikšmė = snapshoto lizdo indeksas 1..32); jų pakeitimas (rankinis ar automatizacija) vyksta pagal R2-Q6 taisyklę. X/Y kampų priskyrimai lieka tik būsenoje (ne automatizacijoje).

**Atsakymas:**
taip
---

❓ **R2-Q10** - **FPF_NoProcess fallback**: Q14 — pasirinkai `FPF_NoProcess`, nes audio neapdorojamas. Ar šis flag'as egzistuoja ir kaip veikia Mixer/Patcher aplinkose — tikrinsiu SDK (tyrimas fone). Jei paaiškėtų, kad jis netinka (neegzistuoja / laužo Patcher grandinę), ar priimi fallback?

➡️ Taip — fallback: `FPF_Type_Effect` + tylus pass-through (audio kopijavimas be pokyčių), `FPF_WantNewTick` glodinimui. Galutinį flag'ų rinkinį užfiksuosiu po tyrimo.

**Atsakymas:**
taip
---

## 3 rato temos (laukia SDK tyrimo ir/ar tavo atsakymų)

- Išėjimų skaičius ir dinaminė registracija („+“ Out) — po SDK tyrimo + R2-Q1.
- MIDI mechanizmas, glide/portamento feasibility, natų kraštiniai atvejai — po SDK tyrimo + R2-Q7.
- Galutiniai `FPF_*` flag'ai — po SDK tyrimo + R2-Q10.
- Aplankų struktūra + CMake planas (`PROJECT.md` §5.1) ir C++ klasių architektūra (§5.2) — kai visi sprendimai užfiksuoti; pateiksiu kaip pasiūlymą tvirtinimui.
- Serializacijos schema ir versijavimas (kintami „+“ kiekiai).
- 2 etapo funkcijų prioritetai.

---

# 3 ratas — frontier po 2 rato atsakymų

**Užfiksuoti sprendimai iš 2 rato:**
- Modelis `macro → (min/max + kreivė) → Out → FL link → taikinys` — priimtas (R2-Q1 sąlyga išpildyta, žr. sumavimo paaiškinimą žemiau).
- MVP startas: **4 macro, 4 snapshotai, 4 Out**; „+“ prideda iki talpos (10 macro / 12 priskyrimų / 32 snapshotai); trynimas leidžiamas (pašalinus vienetą, jo jungtys išvalomos); reorder — ne MVP.
- Kreivė (2 etape): laužtinė, ≤16 taškų įskaitant galus (0,0) ir (1,1), tiesinė interpoliacija tarp taškų, FL stiliaus presetai generuoja pradinę taškų seką; atskiro invert toggle nėra; `out = min + curve(x) * (max - min)`.
- Snap-to-grid: abi ašys, konfigūruojamas dalijimų skaičius (numatytasis 12 → „pustoniams“), toggle on/off.
- **X/Y pad naikintas visai** → vietoj jo **morph paviršius**: snapshotų laukas, per kurį tempiamas žymeklis; reikšmės interpoliuojamos pagal padėtį tarp „liečiamų“ snapshotų (CamelAudio Alchemy stilius).
- A/B scenos: scena neaktyvi tik kai jos faderio svoris = 0; krovimas į neaktyvią = paruošimas, į aktyvią = instant šuolis (su išėjimų smoothing).
- Natų morph: velocity režimas toggle (numatytasis OFF); ON → trukmė tiesiškai atvirkštinė velocity: **10 ms @ vel 127 … 1000 ms @ vel 1**; OFF → fiksuotas `MorphTime` (numatytas 100 ms, ribos 1–2000 ms); kreivė — smoothstep; note-off ignoruojamas; nauja nata morph'o metu = retrigger nuo dabartinių interpoliuotų reikšmių.
- MVP apimtis: skaitiniai Min/Max + kreivės preseto pasirinkimas (be taškų redaktoriaus), „+“ mygtukai, 1 morph faderis (A→B), 4 Out. 2 etape: laužtinių kreivių redaktorius + grid, morph paviršius, A/B scenos, natų triggeris + velocity morph.
- Automatizuojami parametrai: 10 macro, Morph X, Morph Y (morph paviršiaus žymeklis), A/B faderis, `Scene A Load`, `Scene B Load` (reikšmė = lizdo indeksas 1..32). Snapshotų pozicijos / pasirinkimai / Min/Max / kreivės / smoothing / bazinė nata — tik būsenoje.
- `FPF_NoProcess` pageidaujamas; fallback `FPF_Type_Effect` + tylus pass-through + `FPF_WantNewTick` — priimtas.

**R2-Q1 — sumavimo paaiškinimas** (kad neliktų neaiškumo, su konkrečiu pavyzdžiu):
- Macro 1 turi priskyrimą **Out 1** (min 0, max 0.5) ir **Out 2** (min 0, max 1). Macro 2 turi priskyrimą **Out 1** (min 0, max 0.5).
- FL pusėje tu pririši: Out 1 → VST „A“ filtro cutoff; Out 2 → native FL plugino „B“ reverb mix.
- Macro 1 = 100 %, Macro 2 = 0 % → Out 1 = 0.5 + 0 = **0.5** (cutoff 50 %).
- Macro 1 = 100 %, Macro 2 = 100 % → Out 1 = 0.5 + 0.5 = **1.0** (cutoff 100 %).
- Jei abiejų priskyrimų max būtų 1: 1 + 1 = 2 → apribojama iki **1** (clamp).
- Esmė: keli macro gali **vienu metu** stumti tą patį taikinį, kiekvienas savo indėlio ribose (addityvi moduliacija). „Last-writer-wins“ (Q7) galioja tik pačioms macro reikšmėms, ne Out indėliams.
- Tavo sąlygos išpildytos: (1) vienas macro valdo po keletą skirtingų parametrų (iki 12 priskyrimų → skirtingi Out → skirtingi taikiniai); (2) taikiniai gali būti **bet kuriuose** VST ar native FL pluginuose — FL pusės link'ai nuo mūsų plugino nepriklauso; (3) snapshotai ir morph judina **visus** macro iš karto → visi pririšti taikiniai juda kartu.

**SDK tyrimas:** praėjusios sesijos tyrimo rezultatai nebuvo išsaugoti — tyrimas paleistas iš naujo 2026-12-07, rezultatai bus `SDK-RESEARCH.md`. Nuo jo priklausantys klausimai (Out registracija / skaičius / dinaminis „+“, MIDI mechanizmas, glide feasibility, galutiniai flag'ai, host parametro pranešimai) — **4 rate**. Čia tik tai, ką galima spręsti dabar.

**Kaip atsakyti:** `Taip` = priimi ➡️ rekomendaciją, arba įrašyk savo sprendimą.

---

❓ **R3-Q1** - **Morph paviršiaus interpoliacijos algoritmas**: R2-Q5 — snapshotai laisvai išdėstomi 2D lauke, žymeklis tempiamas, interpoliuojama tarp „liečiamų“ snapshotų. Koks algoritmas? (a) **Delaunay trianguliacija + baricentrinės koordinatės**: žymeklis trikampyje → svoriai tik to trikampio 3 snapshotams (lokalu, tikrai „tarp liečiamų“); už snapshotų gaubto (convex hull) → artimiausias gaubto kraštinės taškas; 1 snapshot → pastovi reikšmė; 2 snapshotai → projekcija į atkarpą tarp jų. (b) **Atvirkštinio atstumo svoriai (IDW)**: visi snapshotai veikia visur — paprasčiau, bet nelokalu (tolimi snapshotai visada šiek tiek maišosi).

➡️ (a) Delaunay + baricentrinės — lokalus morphing atitinka tavo „tarp liečiamų snapshotų“ apibūdinimą. Trianguliacija perskaičiuojama tik redaguojant (pridėjus / pastūmus / ištrynus snapshotą), audio gijoje — tik svorių skaičiavimas iš fiksuotų duomenų, be dinaminės atminties.

**Atsakymas:**
taip
---

❓ **R3-Q2** - **Morph paviršiaus UX ir automatizacija**: Kaip snapshotai patenka į lauką ir kas automatizuojama?

➡️ Naujas snapshotas automatiškai pastatomas lauke (numatytasis išdėstymas — ratu), vėliau laisvai tempiamas pele; pozicijos saugomos būsenoje, **neautomatizuojamos**. Žymeklis = automatizuojami `Morph X` / `Morph Y` parametrai (playlist). Paviršius aktyvus nuo 1 snapshoto; su A/B faderiu gyvena kartu pagal last-writer-wins (Q7).

**Atsakymas:**
Taip
---

❓ **R3-Q3** - **MVP faderio šaltiniai**: MVP dabar turi 4 snapshotus ir 1 morph faderį. Tarp ko jis interpoliuoja?

➡️ A ir B = du snapshoto lizdo pasirinkimai (dropdown 1..4); faderis tiesiškai interpoliuoja A→B; išėjimai glodinami (one-pole, 10 ms). Tikrų A/B scenų „live“ krovimo semantika — 2 etape.

**Atsakymas:**
taip
---

❓ **R3-Q4** - **2 etapo eiliškumas**: 2 etapo darbai: A/B scenos, natų triggeris + velocity morph, morph paviršius, kreivių redaktorius + grid. Kokia tvarka?

➡️ 2a: **A/B scenos** (natūralus MVP faderio tęsinys, mažiausias žingsnis) → 2b: **natų triggeris + velocity morph** (kai MIDI faktai patvirtinti) → 2c: **morph paviršius** → 2d: **kreivių redaktorius + snap-to-grid**. Patvirtink arba pakeisk tvarką.

**Atsakymas:**
Taip
---

❓ **R3-Q5** - **Natų triggerio kraštiniai atvejai**: Nata `base + i` → snapshotas `i + 1` (i = 0..31), bazinė nata laisvai pasirenkama. Kas, jei ta nata atitinka **tuščią ar ištrintą** snapshoto lizdą?

➡️ Ignoruojama (jokio wrap-around ar „artimiausio užpildyto“); velocity režimas, kai ON, galioja visiems natų perėjimams; už diapazono natos — ignoruojamos (jau užfiksuota Q12).

**Atsakymas:**
Visi pradzioje atidaromi snapšotai pagal default turi vienodas pradines macro padėtis. naujai atidaromi snapšot automatiškai išsisaugo esamą macro padėtį. tokiu būdu niekada nebus macro kuris yra "tuščias"
---

## 4 rato temos (laukia SDK tyrimo — `SDK-RESEARCH.md`)

- Out skaičius, registracija ir dinaminis „+“ (kiek internal controllers FL leidžia, ar galima pridėti runtime, kaip jie pavadinami).
- MIDI gavimo mechanizmas (Mixer vs Patcher) + glide/portamento feasibility.
- Galutiniai `FPF_*` flag'ai (`FPF_NoProcess` verdiktas).
- Kaip pluginas praneša host'ui apie viduje pakeistus macro parametrus.
- Po to: aplankų struktūra + CMake planas + C++ klasių architektūra + serializacijos schema — pateiksiu kaip pasiūlymą tvirtinimui (`PROJECT.md` §5).

---

# 4 ratas — frontier po SDK tyrimo (2026-12-07)

**SDK tyrimas baigtas.** Pilna ataskaita su citatomis ir pasitikėjimo žymomis — `SDK-RESEARCH.md`. Svarbiausi faktai:

- **Internal controllers:** `TFruityPlugInfo::NumOutCtrls` (statinis maksimumas, **fiksuotas apkrovos metu**) + `FPF_WantNewTick` + `GetName(FPN_OutCtrl)` + `PlugHost->OnControllerChanged(HostTag, Index, Value)` iš `NewTick()`. Reikšmės šiuolaikinėje FL: **0..FromMIDI_Max (2^30, 30-bit)** — ne legacy 0..65536. **Tuščias `GetName` vardas = FL slotą ignoruoja**; FL klausia `GetName()` kai vartotojas pradeda link'inimą (reflex, Image-Line) — tad aktyvūs slotai gali kisti runtime neviršijant maksimumo. Šalinimui: `FHD_KillIntCtrl` (nutraukia linkus ir ištrina susijusią automatizaciją). Augti **virš** `NumOutCtrls` nėra API.
- **MIDI:** `MIDIIn(int &Msg)` įjungiama `Dispatcher(HostTag, FHD_WantMIDIInput, 0, 1)`; nata = `(Msg>>8)&0xFF`, velocity = `(Msg>>16)&0xFF`. Patcher'yje reikia eksplicitiško Events maršruto (MIDI Out port → „From FL Studio“ → plugin MIDI input). Mixer slot'e pattern MIDI pasiekia `MIDIIn` (ModulatorX įrodo), bet tiksli routing taisyklė — neišsiaiškinta, reikės empirinio testo. `FPF_GetNoteInput` — „not used yet“, neveikiantis kelias.
- **Flag'ai:** `FPF_NoProcess` **egzistuoja** (1<<6), `Eff_Render` nekviečiamas; **Patcher suderinamas** (Barsay veikiančio plugino eksperimentas), Mixer — vizualinių pluginų precedentas (Fruity NoteBook). Rekomenduojamas rinkinys: `FPF_Type_Visual | FPF_WantNewTick` (= `FPF_NoProcess | FPF_NewVoiceParams | FPF_WantNewTick`). `NewTick()` — mixing thread, prieš kiekvieną mixed tick; laikas skaičiuojamas iš `GetSongMixingTime_A()` / samples-per-tick.
- **Glide: tiesiogiai neįmanomas.** SDK neturi slide/glide/portamento API; slide notes pagal oficialų manualą veikia **tik native FL instrumentams** (voice levels), efektas voice'ų negauna.
- **Param notify:** `OnParamChanged(HostTag, Index, Value)` — hostas įsimena/įrašo automatizaciją; `PI_Float` parametrams — float bit-cast; `ProcessParam` turi filtruoti `REC_InternalCtrl` (feedback apsauga); `FHD_SetDirty` neautomatizuojamiems pakeitimams.
- **Architektūros prototipas:** ModulatorX = `TCPPFruityPlug` + JUCE **7.0.12** (FetchContent, GPLv3) tik GUI; `addToDesktop(0, parentHWND)`; lazy `initialiseJuce_GUI()` iš `FPD_ShowEditor`; C++17, VS2022, **tik Release** (Debug DLL FL nekrauna); deploy `Plugins\Fruity\Effects\Bimbieras\Bimbieras_x64.dll` + `Plugin.nfo`; ValueTree → IStream serializacija; UI↔audio — lock-free atomics.
- **SDK statusas:** oficialiai nebepalaikomas/platinamas (reflex: „no longer available… look into VST/VST3/CLAP“), bet community headeriai pilni, o FL 2025 vis dar krauna native DLL (ModulatorX įrodo). Kelias veikiantis, bet oficialiai nebepalaikomas — rizika priimta Q1 (GPL/nekomercinis).

**3 ratas vis dar laukia tavo atsakymų.** 4 rato klausimai nuo 3 rato atsakymų nepriklauso — gali atsakyti į abu ratus iš karto.

**Kaip atsakyti:** `Taip` = priimi ➡️ rekomendaciją, arba įrašyk savo sprendimą.

---

❓ **R4-Q1** - **Out skaičius ir „+“ logika esant fiksuotam maksimumui**: Faktai: `NumOutCtrls` fiksuotas apkrovos metu, augti virš jo neįmanoma; bet tuščias vardas = paslėptas slotas, o FL pavadinimus klausia link'inimo metu. Variantai: (a) registruojam **32 Out** iš karto, nenaudojami paslėpti (tušti vardai); „+“ Out aktyvuoja slotą (vardas „Out N“ atsiranda link'inimo sąraše); trynimas → `FHD_KillIntCtrl` (FL pusės link'ai ir automatizacija nutraukiami — UI įspėja). (b) 32 Out visi matomi iš karto (ModulatorX stilius, paprasčiausia, jokios rizikos dėl dinaminio atidengimo). (c) mažesnis fiksuotas skaičius (8/16) — apribotų būsimus priskyrimus.

➡️ (a) — 32 registruoti, „+“ atidengia po vieną, pradedam nuo 4 (kaip R2-Q2). Dinaminis atidengimas dokumentuotas (reflex), bet mūsų netestintas — MVP pradžioje empirinis testas; jei neatidengia be perkrovimo, fallback (b). Vienas Out gali būti pririštas prie kelių taikinių, keli macro gali maitinti tą patį Out — 32 magistralių pakanka su kaupu (10 macro × 12 priskyrimų gali dalintis Out).

**Atsakymas:**
Taip
---

❓ **R4-Q2** - **Glide verdiktas**: Q12 norėjai FL playlist „glide“ perėjimo trukmei reguliuoti. Tyrimas: slide notes veikia tik native instrumentams, SDK efektui slide informacijos neperduoda — **tiesiogiai neįmanoma**. Alternatyvos: vidinis morph laikas (jau suprojektuotas), pitch bend per MIDI maršrutą (papildomas sudėtingumas, neplanuojamas).

➡️ Priimam: playlist glide integracijos atsisakom; tikslią perėjimo trukmę valdome **velocity→morph time** (10–1000 ms) + fiksuotu `MorphTime` + **retrigger nuo dabartinių reikšmių** persidengiančiomis natomis (natų ilgiais/dengimu galima „piešti“ perėjimus praktiškai taip pat tiksliai kaip glide).

**Atsakymas:**
taip
---

❓ **R4-Q3** - **Galutiniai flag'ai ir MIDI registracija**: Tyrimas patvirtino `FPF_NoProcess` veikimą Patcher'yje.

➡️ Flag'ai: `FPF_Type_Visual | FPF_WantNewTick` (= `FPF_NoProcess | FPF_NewVoiceParams | FPF_WantNewTick`); `FPF_GetNoteInput` nenaudojam (neveikia). Jei FL smart-disable'ina pluginą ir nutraukia morph/smoothing — pridedam `FPF_CantSmartDisable` (empirinis MVP testas). MIDI registracija (`FHD_WantMIDIInput`) įjungiama **tik kai natų triggeris aktyvus** (ModulatorX pamoka: besąlyginė registracija atveda pattern MIDI ir gadina kitus režimus).

**Atsakymas:**
taip
---

❓ **R4-Q4** - **MIDI maršruto lūkesčiai**: Patcher'yje natų triggeris veiks tik vartotojui susimaršrutizavus MIDI (MIDI Out channel su portu → „From FL Studio“ Events → Bimbieras MIDI input). Mixer slot'e pattern MIDI pasiekia pluginą, bet tiksli taisyklė (kurie kanalai/track'ai) — neišsiaiškinta.

➡️ Priimam: natų triggeris reikalauja MIDI maršruto (paruošiu trumpą instrukciją); pridedam **MIDI porto filtrą** (kad tik pasirinktas MIDI Out portas trigintų snapshotus, kaip ModulatorX); Mixer slot routing taisyklę empiriškai ištestuojam MVP ir dokumentuojam.

**Atsakymas:**
Pluginą naudosiu arba užkrautą kaip instrumentą, arba patcheryje. į mikserį neplanuoju jo kelti, nes tai valdiklis, nėra skirtumo kur užkrausi, parametrus visvien gali prisegti tiek iš instrumentų tiek iš efektų
---

## Kas toliau

Kai 3 + 4 ratai atsakyti, frontier bus beveik tuščias. Tada pateiksiu **tvirtinimui** (`PROJECT.md` §5):
- Aplankų struktūrą + CMake planą (Barsay headeriai + ModulatorX deploy modelis, C++17, VS2022 x64, tik Release, JUCE 7.x FetchContent GPLv3).
- C++ klasių architektūrą: FL SDK tiltas / matematinis variklis (be dinaminės atminties audio gijoje) / JUCE UI.
- Serializacijos schemą ir versijavimą (kintami „+“ kiekiai, ValueTree → IStream, versijos antraštė + bloko ilgis).

**Empiriniai MVP testai (neišsiaiškinti faktai, `SDK-RESEARCH.md` §9):** Out slotų dinaminis atidengimas, MIDI routing mixer slot'e, smart-disable sąveika, HiDPI, `Plugin.nfo` privalomumas, `FPE_MIDI_Pitch` efektams (tik jei reikės).

---

# Užfiksuoti sprendimai iš 3 ir 4 ratų (2026-12-07)

**3 ratas:**
- **R3-Q1 ✓** Morph paviršius: **Delaunay trianguliacija + baricentrinės koordinatės** (lokalu — tik artimiausi „liečiami“ snapshotai); už convex hull → artimiausias kraštinės taškas; 1 snapshot → pastovi reikšmė; 2 → projekcija į atkarpą. Trianguliacija perskaičiuojama tik redaguojant, audio gijoje — tik svoriai iš fiksuotų duomenų.
- **R3-Q2 ✓** Naujas snapshotas automatiškai pastatomas lauke (numatytasis išdėstymas — ratu), tempiamas pele; pozicijos — tik būsenoje; žymeklis = automatizuojami `Morph X` / `Morph Y`; paviršius aktyvus nuo 1 snapshoto; su A/B faderiu — last-writer-wins.
- **R3-Q3 ✓** MVP faderis: A ir B = dropdown lizdo pasirinkimai (1..4), tiesinė interpoliacija A→B, išėjimų smoothing (one-pole, 10 ms).
- **R3-Q4 ✓** 2 etapo tvarka: **2a A/B scenos → 2b natų triggeris + velocity morph → 2c morph paviršius → 2d kreivių redaktorius + snap-to-grid**.
- **R3-Q5 ✓ (patikslintas)** Snapshotai **niekada nebūna „tušti“**: pradiniai 4 snapshotai turi vienodas default macro padėtis; naujai sukurtas („+“) automatiškai išsaugo esamą macro padėtį. Išvestinė taisyklė (mano interpretacija — pataisyk, jei ne taip): nata, atitinkanti **neegzistuojantį** (dar nesukurtą ar ištrintą) lizdą, ignoruojama; snapshoto turinys visada pilnas macro vektorius.

**4 ratas:**
- **R4-Q1 ✓** registruojam **32 Out** apkrovos metu; nenaudojami paslėpti (tuščias `GetName` vardas); „+“ atidengia po vieną, pradedam nuo 4; trynimas → `FHD_KillIntCtrl` (UI įspėja, kad FL link'ai/automatizacija bus nutraukti). Dinaminis atidengimas — empirinis testas MVP pradžioje; fallback: visi 32 matomi iš karto.
- **R4-Q2 ✓** Playlist glide integracijos **atsisakom** (SDK kelio nėra); perėjimo tikslumas = velocity→morph time (10–1000 ms) + `MorphTime` + retrigger nuo dabartinių reikšmių persidengiančiomis natomis.
- **R4-Q3 ✓ (tikslinamas)** Bazė: `FPF_Type_Visual | FPF_WantNewTick`; `FPF_CantSmartDisable` jei reikia; MIDI registracija tik kai natų triggeris aktyvus. **Tikslinama pagal R4-Q4** (instrumentinis režimas) — laukia papildomo tyrimo.
- **R4-Q4 ✓ (patikslintas)** **Naudojimas: kaip instrumentas (channel rack) arba Patcher'yje; į mikserį neplanuojama.** Internal controller link'ai veikia nepriklausomai nuo užkrovimo vietos. Pasekmė: reikia patvirtinti tyliojo generatoriaus (`FPF_Generator` + `FPF_NoProcess`) feasibility, natų gavimą generatoriaus kontekste ir smart-disable apsaugą. **Papildomas tyrimas paleistas 2026-12-07** — rezultatai bus `SDK-RESEARCH-GENERATOR.md`.

**Frontier būklė:** visi funkciniai sprendimai užfiksuoti. Liko viena techninė šaka — **instrumentinis užkrovimo režimas** (flag'ai + MIDI mechanizmas + smart-disable), laukia faktų. Kai ji užsidarys:
1. Galutinis patvirtinimo ratas: galutinis flag'ų rinkinys + užkrovimo/MIDI maršruto instrukcija.
2. **Architektūros pasiūlymas tvirtinimui** (`PROJECT.md` §5): aplankų struktūra, CMake planas, C++ klasės (FL SDK tiltas / matematinis variklis be dinaminės atminties audio gijoje / JUCE UI), serializacijos schema ir versijavimas, MVP checklist (instrumentas + Patcher + Out atidengimas + HiDPI + standby CPU).
3. Tik po tavo patvirtinimo — MVP implementacija.

---

# 5 ratas — galutiniai techniniai patvirtinimai (2026-12-07)

**Generatoriaus tyrimas baigtas** (`SDK-RESEARCH-GENERATOR.md`). Verdiktas: **tylus controller generatorius — oficialiai palaikoma FL kategorija** (Channel Rack manualas: „internal generators that control automation“; precedentai: Fruity Keyboard Controller, Fruity Envelope Controller, Control Surface, Dashboard). Svarbiausi faktai:
- Notos generatorių pasiekia per **voice sistemą** (`TriggerVoice` / `Voice_Release` / `Voice_Kill`), ne per `MIDIIn` — **tik savo kanalo** notos (piano roll + live keyboard). Note numeris ≈ `60 + Pitch/100` (C5 = MIDI 60; FL 2025 — empirinis testas). Velocity per `FPV_GetVelocity` (0..1).
- **`FPF_CantSmartDisable` būtinas**: FL smart-disable'ina kanalus, negaunančius note/audio/automation duomenų — tylus idle kanalas užšaldytų `NewTick`/morph.
- `FPF_NoProcess` generatoriams tiesiogiai nepatvirtintas → **`Gen_Render` visada `Length = 0`** (dokumentuotas Osc3_VC fallback; bazinis `TCPPFruityPlug::Gen_Render` tuščias ir `Length` nekeičia — override'inti privaloma).
- **Bonus: slide notes pasiekia native generatorius** per `FinalLevels.Pitch` (ko efektai negali) — potencialus glide-like morph valdymas, empiriškai tikrintina.
- Kategorizaciją lemia `FPF_Generator` flagas; diegimas į `Plugins\Fruity\Generators\Bimbieras\` + `Plugin.nfo`.
- Patcher'yje veikia kaip instrumentas; notos per Events jungtis (auto-routing — testas).

**Architektūros pasiūlymas paruoštas: `ARCHITECTURE.md`** (aplankai, CMake, 3 sluoksniai, 15 parametrų, serializacija v1, MVP checklist, 2a–2d planas, rizikos).

**Kaip atsakyti:** `Taip` = priimi ➡️ rekomendaciją, arba įrašyk savo sprendimą.

---

❓ **R5-Q1** - **Galutinis `Info` / flag'ų rinkinys**: `FPF_Type_FullGen | FPF_WantNewTick | FPF_CantSmartDisable | FPF_NoProcess`; `Gen_Render` visada `Length = 0`; `NumParams = 15`, `DefPoly = 0`, **`NumOutCtrls = 32`** (pagal R4-Q1 — tyrimo juodraštis siūlė 4, bet tai prieštarautų „+“ Out sprendimui), `NumOutVoices = 0`; `LongName = "Bimbieras"`; deploy į `Generators\Bimbieras\` + `Plugin.nfo`, tik Release. Jei `FPF_NoProcess` × generatorius testuose sukels problemų — nuimam `NoProcess` (`Length = 0` lieka).

➡️ Taip — kaip išvardyta; `FPF_NoProcess` lieka deklaratyvus, `Length = 0` — praktinė garantija.

**Atsakymas:**
taip
---

❓ **R5-Q2** - **Natų triggeris per voice sistemą (ne `MIDIIn`)**: `TriggerVoice` → note = `60 + round(Pitch/100)`, velocity = `FPV_GetVelocity × 127`; `Voice_Release` / `Voice_Kill` — tik voice slotų tvarkymas (fiksuotas masyvas, be heap), morph tęsiasi pagal `MorphTime`; chord'ai = last-note-wins retrigger; tik savo kanalo notos → **porto filtras nereikalingas** channel režimui; `MIDIIn` MVP nenaudojam (lieka empirinis fallback Patcher FX režimui, jei voice sistema ten neveiktų). Pitch→note mapping empiriškai tikrinam FL 2025 (2b etape).

➡️ Taip — voice sistema yra dokumentuotas generatorių notų kelias (Osc3_VC/Saw_VC precedentas); tai paprasčiau ir tiksliau nei `MIDIIn` + porto filtras.

**Atsakymas:**
taip
---

❓ **R5-Q3** - **Slide notes bonus**: kaip generatorius galime gauti FL slide notų pitch interpoliaciją (`FinalLevels.Pitch`) — efektai to negali. Ar įtraukiam empirinį testą į 2b etapą?

➡️ Taip — testas be pažado: jei pavyks išgauti slide trukmę/interpoliaciją, galėsim pridėti glide-like morph valdymą kaip papildomą 2b funkciją; MVP apimties nekeičia.

**Atsakymas:**
taip
---

❓ **R5-Q4** - **Architektūros patvirtinimas (`PROJECT.md` §5)**: peržiūrėk `ARCHITECTURE.md` — aplankų struktūra, CMake planas (JUCE 7.0.12 FetchContent, SDK tiesiai į DLL, Release-only, Generators deploy), 3 sluoksniai (Bridge / Engine be heap audio gijoje / JUCE UI), 15 automatizuojamų parametrų su stabiliais indeksais, serializacija v1 (versija + bloko ilgis), MVP apimtis + unit testai + FL checklist, 2a–2d planas.

➡️ Patvirtinti — tai atitinka visus 1–4 ratų sprendimus ir SDK faktus. Po patvirtinimo pradedu MVP implementaciją (Build → FL checklist → unit testai).

**Atsakymas:**
taip
---

## Po 5 rato

Jei visi atsakymai „Taip“ / patvirtinta — **frontier tuščias, bendras supratimas pasiektas**: pradedu MVP implementaciją pagal `ARCHITECTURE.md` §6. Jei turi pastabų architektūrai — įrašyk prie R5-Q4, pataisysiu prieš pradedant.

---

# MVP implementacijos statusas (2026-12-07)

- **5 ratas patvirtintas** (visi atsakymai „taip“, architektūra patvirtinta pokalbyje) — implementacija pradėta.
- **Build pavyko:** `build/dist/Bimbieras_x64.dll` (Release x64; MSVC 14.44 + Ninja + CMake 4.4.5; JUCE 7.0.12 per FetchContent — suderinama su CMake 4.x). Eksportas `CreatePlugInstance` patikrintas (`dumpbin`).
- **Unit testai: 117 patikrų, 0 klaidų** (`build/BimbierasTests.exe`): mapping suma/clamp, invertuoti range'ai, kreivės, snapshot capture/recall, A/B faderis, smoothing konvergencija + standby dirty-check, talpos (10/12/32/32), trynimo jungčių valymas, Out atidengimas, serializacijos roundtrip + versijos apsauga, ring overflow.
- **Diegimas:** `install-fl` target paruoštas, bet rašymas į `C:\Program Files\Image-Line\FL Studio 2026\Plugins\Fruity\Generators\Bimbieras\` reikalauja **admin teisių** — vartotojas paleidžia iš elevated shell arba kopijuoja ranka (`Bimbieras_x64.dll` + `Plugin.nfo`).
- **Laukia vartotojo FL checklist** (`ARCHITECTURE.md` §6): instrumentinis užkrovimas, Out link'ai, Patcher raudoni node'ai, standby CPU, .flp reload, HiDPI, Out dinaminis atidengimas, smart-disable.
- Pastaba: šioje mašinoje **FL Studio 2026** (tyrimai referavo FL 2025 — empiriniai testai parodys skirtumus, ypač voice/pitch elgseną 2b etapui).

---

# 6 ratas — talpų pakeitimai ir 2 etapo implementacija (2026-12-08)

Vartotojo nurodymai: „prototipo valdikliai veikia“; padidinti smoothing max iki 3 s; max Out iki 60 („teoriškai po 6 individualius out kiekvienam macro“); sutrumpinti Out žymėjimą; tęsti likusias funkcijas be leidimų klausinėjimo (tik sprendimų neaiškumai). GUI dizaino nepatogumai pripažįstami — sprendžiami būsimose versijose, ne šioje sesijoje.

❓ **R6-Q1** - **Out žymėjimo schema**: „A1, A2…“ galima suprasti dvejopai: (a) raidė = macro grupė — A1–A6 = Macro 1, B1–B6 = Macro 2, …, J1–J6 = Macro 10; (b) viena seka A1–A60.

➡️ (a) — atitinka „po 6 out kiekvienam macro“ modelį; FL link'ų sąraše matosi grupės. Priskyrimai lieka laisvi (bet kuris macro → bet kuris out), raidės — tik pavadinimas.

**Atsakymas:**
Raidė = macro (pasirinkta pokalbyje 2026-12-08)
---

**Užfiksuoti pakeitimai (vartotojo nurodymai, ne klausimai):**
- **Out talpa 60** (`kMaxOuts = 60`, `NumOutCtrls = 60` apkrovos metu). Kaukės 64-bit (`uint64_t`) — 32-bit nebetinka. Registravimo/„+“/trynimo semantika nepakeista (R4-Q1).
- **Numatytasis mapping**: Macro i → pirmas savo grupės out (A1, B1, C1, D1); pradiniai 4 aktyvūs out = tie patys.
- **Smoothing max 3000 ms** (buvo 1000 engine'e / 200 UI); default 10 ms lieka; UI slankiklis su skew (smulki kontrolė žemame gale).
- **Pririštų parametrų rodymas**: SDK **neturi** funkcijos, išvardijančios, kokie FL taikiniai pririšti prie internal controller (vienintelis link'ų API — `FHD_KillIntCtrl`, nutraukimui). Todėl Bimbieras rodo **vidinę** pusę: kiekvieno Out tooltip'e — jį maitinantys macro („Fed by: M1, M3“). FL pusės taikinių pluginas nežino ir negali žinoti.
- **2a–2d implementuoti** pagal užfiksuotus 1–5 ratų sprendimus (scenos R2-Q6; notos per `TriggerVoice` R5-Q2, velocity→time R2-Q7, smoothstep, retrigger; morph paviršius Delaunay+baricentrinės R3-Q1/Q2; kreivių laužtinė ≤16 taškų + grid R2-Q3/Q4). Serializacija **v2** (v1 kraunasi su default'ais). `Scene A/B Load` ir `Morph X/Y` parametrai aktyvūs — visi 15 automatizuojami.
- **Unit testai: 212 patikrų, 0 klaidų** (buvo 117). Build + `CreatePlugInstance` eksportas patikrinti.

**Laukia vartotojo FL 2026 empirinių testų (nauji):**
1. 60 Out registracija + dinaminis atidengimas (ar FL priima 60; ar „+“ atidengia be perkrovimo) — svarbiausias nežinomas.
2. Notų mapping: „Note trigger“ skydelyje „Last: C5 v100“ indikatorius — patikrinti C5=MIDI60 per kelias oktavas (FL 2026 voice levels pokytis).
3. Velocity→morph time (10 ms @127 … 1000 ms @1), retrigger persidengiančiomis natomis.
4. Morph paviršius: node'ų drag, žymeklio drag, interpoliacija; `Morph X/Y` automation.
5. `Scene A/B Load` automation (R2-Q6 taisyklė).
6. Kreivių redaktorius + grid; .flp v1→v2 migracija (seni projektai).
7. Patcher Events routing notoms (auto ar rankinė jungtis).
8. Standby CPU su 60 out; smart-disable; HiDPI (langas dabar 760×600).

---

# 7 ratas — UX pataisymai (2026-12-08, vėlyva sesija)

Vartotojas: „Funkciškai kol kas viskas atrodo gerai, laikome kad pagrindinės funkcijos veikia.“ Pateiktas pataisymų sąrašas (įgyvendintas šioje sesijoje):

**Užfiksuoti pakeitimai (vartotojo nurodymai):**
1. **RMB kontekstinis meniu** parametrams — automatizacija pasiekiama tiesiogiai iš channel rack (ne tik per Patcher). `FHD_ShowStandardParamMenu` ant macro rankenėlių, AB faderio, Load A/B mygtukų, Morph X/Y (per paviršiaus RMB).
2. **Laisvai keičiamas lango dydis** (prioritetas) — `FPD_WindowMinMax` (min 700×530, max 2000×1600, žingsnis 1) + kampinis gripperis + `FHD_EditorResized`; adaptive layout.
3. **Out skaičiaus spinbox** (up/down + rankinis įvedimas), **nuoseklus aktyvavimas** Out 1..N; grupinis (A/B/C/D) aktyvumas pašalintas.
4. **Didesni macro mygtukai** (~63 px rankenėlės).
5. **Mojibake pataisyta** — „Assignments — Macro“, „Morph A → B“ simboliai rodyti iškraipyti; ASCII eilutės + `/utf-8` MSVC vėliavėlė (šakninė priežastis: MSVC skaitė UTF-8 šaltinį kaip cp1257).
6. **Kreivės presetų dropdown pašalintas** iš priskyrimų eilutės ir „...“ redaktoriaus (Linear/Exp/Log/S-Curve); lieka viena laisvai redaguojama kreivė. Presetai engine'e palikti tik senų failų suderinamumui.
7. **Snapshotai 25** (buvo 32) → **5×5 matrica**; du vaizdavimo režimai (**Free / Matrix**), perjungiami vartotojo; abu palaiko tą patį X/Y morph (automatizacija/priskyrimai išlieka, macro padėtys perskaičiuojamos). **„Load“ pašalintas** — paspaudimas ant snapshot iškart morfina į jį; **„Save to...“** (pasirinkti snapshotą ir įrašyti), **„Update“** (perrašyti pasirinktą), **„+“** (naujas iš esamų macro).
8. **Trys sekcijos** (Macro / Assignments / Morph); **Assignments sutraukiama** → Morph išsiplėčia.
9. **Morph A/B dropdown → „Load A“ / „Load B“ armed mygtukai**: paspaudus → armed, tada snapshot paspaudimas arba MIDI nata įkrauna į sceną; mygtukas pats deaktyvuojasi; antras paspaudimas = atšaukti.

**Sprendimų klausimai (atsakyti pokalbyje):**
❓ **R7-Q1** - Out pervadinimas po nuoseklaus aktyvavimo: palikti A1–J6 ar numeriai?
**Atsakymas:** **Numeriai 1–60** (Out 1..Out 60), default mapping Macro i → Out i+1. (Ankstesnis R6-Q1 raidžių pasirinkimas pakeistas.)
❓ **R7-Q2** - Recall paspaudus snapshotą: momentinis šuolis ar sklandus morph?
**Atsakymas:** **Sklandus morph** per `MorphTime` (default 100 ms), smoothstep — tas pats mechanizmas kaip notų morph.

**Įgyvendinta:** serializacija **v3** (v1/v2 kraunasi; 26–32 snapshotai apkerpami; v1/v2 Out grupių kaukė normalizuojama į nuoseklų prefiksą; `morphView` laukas; `armedScene` transient). Nauji engine keliai: `SetOutCount`, `SetArmScene`, timed `RecallSnapshot`, `Settings.morphView`. **Unit testai: 260 patikrų, 0 klaidų** (buvo 212). Build + eksportas patikrinti.

**Laukia vartotojo FL 2026 empirinių testų (nauji UX):**
1. RMB meniu channel rack instancijai (ar `FHD_ShowStandardParamMenu` veikia FL 2026).
2. Laisvas lango dydis: krašto tempimas + gripperis; ar FL gerbia `FPD_WindowMinMax`/`FHD_EditorResized`.
3. Out 1–60 nuoseklus aktyvavimas spinbox'u; link'inimas; sumažinimo link'ų nutraukimas.
4. Free/Matrix perjungimas; sklandus recall; Save to.../Update/+; .flp v2→v3 migracija.
5. Load A/B armed srautas (snapshot paspaudimas + nata).
6. Sutraukiama Assignments; mojibake pašalintas.

---

# 8 ratas — UI ergonomika + smoothing semantika (2026-12-09)

Vartotojas: „Funkciškai kol kas viskas atrodo gerai, laikome jog pagrindinės funkcijos veikia.“ Pataisymų sąrašas + screenshot `User/pataisyk1.png` (7 pažymėti taškai). Įgyvendinta šioje sesijoje.

**Užfiksuoti pakeitimai (vartotojo nurodymai):**
1. **Smoothing veikia tik X/Y morph**; macro rankenėlės ir morph A/B — **realiu laiku**. Engine: one-pole glide'as taikomas morph žymekliui, Out'ai instant; kiti macro rašytojai (macro input, faderis, scenų krovimas, recall, nata) glide'ą nutraukia šuoliu į taikinį.
2. **Sekcijų sutraukimas pašalintas** (neveikė ir nebereikalingas) — viskas išdėstyta ergonomiškai baziniame dydyje.
3. **Lango didinimas proporcingas** — vienodas UI scale (`content_` + `AffineTransform`), fiksuotas kraštinių santykis; jokių ištemptų kraštinių/išdarkyto meniu.
4. **Min/max slideriai pašalinti** iš Assignments (diapazoną formuoja perdavimo kreivė); stulpelis susiaurintas, Morph/snapshot X/Y laukas padidintas.
5. **„Out ...“ → trumpi „A1“, „A2“…** priskyrimų eilutėje.
6. **AB faderio skaitinis langelis pašalintas**.
7. **„Load A“ / „Load B“ sulygiuoti su morph sliderio kraštais** (estetika).
8. **„Outs“ → „Assignment points“, perkelta į viršutinę juostą**.
9. **Knob dizainas perdirbtas**: burbulas pakeistas lanku + rodykle (maži poslinkiai įskaitomi), pavadinimai centruoti, „x“ nebesugrūstas; plokščia tema visiems valdikliams.

**Sprendimų klausimai (atsakyti pokalbyje):**
❓ **R8-Q1** - Ar FL pusės internal controller vardai irgi tampa A1–A60 (esami „Out N“ link'ai nutrūksta), ar FL lieka Out 1–60?
**Atsakymas:** **A1–A60 visur** (UI + FL `FPN_OutCtrl`). (R7-Q1 numerių pasirinkimas pakeistas vardų nuoseklumui su UI.)
❓ **R8-Q2** - Kas lieka priskyrimo eilutėje pašalinus min/max?
**Atsakymas:** **A# + kreivės miniatiūra** (efektyvi perdavimo forma) + „...“ + „x“.
❓ **R8-Q3** - Kaip rodyti knob poziciją, kad maži poslinkiai būtų įskaitomi?
**Atsakymas:** **Lankas + rodyklė**, be skaitinio rodmens.

**Įgyvendinta:** `Theme.h` (plokščia tema), `content_` proporcingas scale, CurveEditor overlay per visą langą, Assignments be collapse/min/max, OutPanel viršutinėje juostoje, MorphPanel be text box + sulygiuoti Load mygtukai, `FPN_OutCtrl` vardai A1–A60, `FPD_WindowMinMax` min/max pagal naują aspect. Serializacija **nepakeista (v3)** — legacy min/max lieka engine'e ir taikomi, UI jų neberodo/nekeičia. **Unit testai: 288 patikros, 0 klaidų** (buvo 260; smoothing testai perrašyti ant X/Y glide'o + naujas `testRealtimeMacroFaderRecall`).

**Laukia vartotojo FL 2026 empirinių testų (nauji):**
1. Proporcingas resize: gripperis + krašto tempimas; ar transform scale korektiškas FL HWND'e (pelė, popup'ai, repaint); letterbox paraštės.
2. A1–A60 *Link to controller* sąraše; esami „Out N“ link'ai nutrūksta → perkurti.
3. Smoothing: lėtas X/Y glide'as; macro/fader instant; glide'o perėmimas sukant rankenėlę.
4. Assignments miniatiūros + „...“ per visą langą; Load A/B lygiuotė; knob įskaitomumas.

---

# 9 ratas — GUI perdirbimas + semantikos pataisymai (2026-12-14/15)

Šaltinis: `User/Next.md` + `User/Naujas GUI ir jopataisymai.png` + vartotojo klaimų sąrašas. Sprendimai priimti frontier baru (visi „Taip", 2026-12-14) ir užfiksuoti **`PLAN.md` „Užfiksuoti sprendimai" D1–D13** (ten pat E0–E6 vykdymo planas). Šioje vietoje — tik rezultatai, kad 1–8 ratų istorija liktų nepakitusi.

**Sprendimai (detalės `PLAN.md`):** D1 FL metal/orange tema (`#f58223`) • D2 12 fiksuotų eilučių su LED aktyvatoriais, be „+"/„x", M1/M2 starte aktyvūs, deaktyvacija išsaugo priskyrimus ir FL link'us • D3 mute = freeze • D4 note stack („last active note") • D5 Matrix instant recall + paslėptas žymeklis, peržiūros keitimas nekeičia macro • D6 serializacija v4 be min/max, v1–v3 → default • D7 kreivės galinių taškų Y laisvas • D8 globalūs kreivių presetai ≤99 `%APPDATA%\Bimbieras` • D9 autonominis X/Y kamuoliukas (Speed/Spin/Inertia) • D10 760×760 + aspect-snap resize (be letterbox) • D11 SVG logo • D12 channel rack link praradimas • D13 default 12 point'ų.

## E1 rezultatas (2026-12-15) — D12 = dokumentuota FL riba

Vartotojo FL 2026 testai su `BIMBIERAS_REASSERT=1` build'u:
- **Channel rack:** rankiškai pajudinus link'o target knob'ą, taikinys nustoja sekti macro ir **reassert nepadeda** (kas 250 ms siunčiamas `OnControllerChanged` ignoruojamas). Link'as „Assignment to controller" lange lieka matomas; **nieko nekeitus paspaudus „Apply" ryšys atsistato**.
- **Patcher:** tas pats build'as veikia — target per ≤250 ms grįžta į macro poziciją.

Įrodyta: kaltas ne įskiepio event'ų kelias, o FL channel rack link manageriaus „manual override" būsena. SDK neturi link perarmavimo API (`SDK-RESEARCH*` + `fp_plugclass.h`: tik `FHD_KillIntCtrl`), todėl fix'o plugin'e nėra. **Sprendimas:** toggle'ai grąžinti į 0 (kodas lieka diagnostikai), riba aprašyta `README.md` („Žinoma FL riba") su workaround'ais: Patcher, nejudinti pririštų knob'ų rankiai, arba per-Apply link'e. **(Atnaujinta 2026-12-23 #8 metu: „kodas lieka diagnostikai" nebegalioja `BIMBIERAS_REASSERT` daliai — persiuntimo kilpa ištrinta; `BIMBIERAS_DEBUG_LOG`/`BIM_LOG` palikti. Žr. „ISSUE_PLAN vykdymas — #8".)**

## E2 rezultatas (2026-12-15) — engine + v4 ĮGYVENDINTA

`build.bat` žalias; `BimbierasTests.exe` **1669 patikros / 0 klaidų** (buvo 288 — persirašyta pagal naują semantiką + D2–D9 testai); `BimbierasPreview.exe` renderinasi (`User/ui-check-r9-e2-760.png`, `-r9-e2-1140.png`).

Padaryta: `kInitialOuts=12` + `Assignment.active` be min/max + `Settings.auto*` + `SetMacroActive`/`SetAssignActive` komandos (D2/D6/D9/D13); `recompute` freeze (D3); note stack + `releaseNote` per `Voice_Release/Kill` (D4); Matrix instant recall, peržiūros keitimas be macro šuolio, evaluate tik Free režime (D5); kreivės galinių taškų Y laisvas (D7); autonominis kamuoliukas su spin/inertia (D9); serializacija **v4**, v1–v3 atmetami → default (D6); `GetName(FPN_Param)` rodo visus 10 macro (D2). Kartu su E2 atlikta dalis E4: `MacroPanel` (10 visada, LED, be „+"/„x") ir `AssignmentPanel` (12 fiksuotų eilučių, LED, miniatiūra be min/max) — LED grafika, `ValueBox`, auto strip, Matrix click ir visa tema/layout lieka **E3/E4/E5**.

## R10 — E3 kreivių presetai (2026-12-21)

`PLAN.md` E3 paliko tris vartotojui jautrias vietas atviras. Sprendimai (vartotojas):

❓ **R10-Q1** — „Save" su jau egzistuojančiu preseto vardu: perrašyti, atmesti su pranešimu, ar automatinis sufiksas („S-curve 2")?
**Atsakymas:** **perrašyti esamą** — tas pats vardas = tas pats presetas; sufiksų, kurie greitai užpildo 99 limitą, nėra.

❓ **R10-Q2** — „Delete" iš banko: iškart ar su patvirtinimu?
**Atsakymas:** **iškart be patvirtinimo** — sutampa su kitais vieno klikšnio UI veiksmais (LED, recall).

❓ **R10-Q3** — Vardo įvedimas: `PLAN.md` numatė atskirą `AlertWindow` su TextEditor, bet FL native HWND'e atskiras JUCE langas gali užsilenkti po FL langu. Alternatyva?
**Atsakymas:** **inline TextEditor toje pačioje preseto eilutėje** (Enter/„Save" = commit, Esc/„Cancel" = atšaukti) — jokių z-order rizikų; nuokrypis nuo plano fiksuotas `PLAN.md` E3 rezultate.

## E3 rezultatas (2026-12-21) — curve editor + globalūs presetai ĮGYVENDINTA

`build.bat` žalias; `BimbierasTests.exe` **1814 patikros / 0 klaidų** (buvo 1669; nauja `testCurvePresetBank`: roundtrip, galų Y išsaugojimas, X „weld" prie 0/1, case-insensitive perrašymas, 99 cap, delete persistencija, sugadinto failo atmetimas, `n<2`/bevardžio įrašo praleidimas prieš masylo indeksavimą); `BimbierasPreview.exe` → `User/ui-check-r9-curve-760.png` (presetų eilutė matoma) ir `User/ui-check-r9-curve-save-760.png` (inline vardo laukas).

Padaryta: D7 galiniai taškai redaktoriuje (drag tik Y, double-click netrina); `Source/UI/CurvePresets.h/.cpp` — globalus bankas `%APPDATA%\Bimbieras\curve_presets.bin` su „BRPS" magic + dydžio antrašte (apsauga nuo svetimo failo, `File::replaceWithData`); `CurveEditor` antra eilutė: ComboBox + Save/Apply/Del + inline vardo laukas; `CMakeLists.txt` — CurvePresets pridėtas prie plugin/preview ir testų target'ų. **FL pusės patikra (Save/Apply per macro'us, cap 99, z-order) — E6 checklist.**

## R11 — E4 vykdymo ribos (2026-12-22)

`PLAN.md` atskyrimas „E4 = panelių vidus, E5 = tema/layout" paliko dvi ribas neaiškias, kur E4 priėmimo kriterijus („LED", „note trigger kairėje") reikalauja to, ką E5 formaliai priskiria sau. Sprendimai (vartotojas):

❓ **R11-Q1** — LED grafika: `PLAN.md` LED vizualą (lampa + orange glow) deda į E5 `Theme`, bet E4 priėmimas mini „LED". Dabar LED = `TextButton` su tekstu „I". Ar E4 jau daro lemputę?
**Atsakymas:** **E4 daro paprastą lemputę** (`LedButton` header-only, `juce::Button` posūkis: ON = užpildytas skritulys, OFF = tamsus lizdas; spalvos per LookAndFeel ColourId). E5 `Theme` tik **perdažo** `OnColourId` → orange + prideda glow; jokių panelių wiring'ų nebelies.

❓ **R11-Q2** — layout: E4 nori „note trigger kairėje" + MorphPanel auto strip'ui reikia vietos, tai liečia `PluginEditor::layoutBase()`, kurį planas priskiria E5. Ar E4 keičia layoutBase?
**Atsakymas:** **E4 minimaliai perkelia** (note trigger į kairį stulpelį po Assignments 210×132, MorphPanel 96 px auto strip'ui, SnapPanel užpildo dešinę), kad peržiūra atitiktų mockup. E5 vis tiek **perrašo layoutBase** 760×760 + aspect-snap masteliui — šis E4 išdėstymas bus numestas, tai sąmoningas dvigubas darbas dėl koherentaus E4 patikrinimo.

## E4 rezultatas (2026-12-22) — panelių perdirbimas ĮGYVENDINTA

`build.bat` žalias; `BimbierasTests.exe` **1814 patikros / 0 klaidų** (E4 UI-only — testų skaičius nesikeitė, engine semantika liesta nebuvo); `BimbierasPreview.exe` → `User/ui-check-r9-panels-760.png` (Free: 10 LED knob'ų, 12 eilučių, auto strip'as, note trigger kairėje) ir `User/ui-check-r9-panels-matrix-760.png` (Matrix: morph žymeklis paslėptas, D5). Detalės `PLAN.md` „E4 rezultatas".

Nauji failai: `Source/UI/ValueBox.h/.cpp` (drag/type skaitinis laukas, `SettableTooltipClient`, pritemdymas per `enablementChanged`), `Source/UI/LedButton.h` (lemputė). Pakeista: MacroPanel/AssignmentPanel LED → `LedButton`, AssignmentPanel „..." pašalintas (miniatiūros click → kreivės redaktorius), NotesPanel be sliderių (ValueBox), MorphPanel auto strip'as, SnapshotPanel Matrix elgsena, `layoutBase` perkelimas, `CMakeLists.txt` (+ValueBox.cpp). **FL pusės patikra (ValueBox drag jautrumas, miniatiūros click, Matrix click-recall, auto strip realiu laiku) — E6 checklist.**

## R12 — E5 vykdymo sprendimai (2026-12-22)

E5 (tema + logo + 760×760 + aspect-snap) turėjo tris vietas, kur plano tekstas buvo arba neįgyvendinamas, arba dviprasmiškas. Sprendimai priimti vykdymo metu ir užfiksuoti čia (faktai surinkti eksperimentiškai, ne spėjant):

❓ **R12-Q1** — `PLAN.md` žingsnis 2 sako „CMake `juce_add_binary_data` (arba esamas binary data target)". Neveikia šitame projekte?
**Faktas:** `juceaide binarydata` meta „Unhandled exception", jei kurios nors dalyvaujančio kelio dalies yra ne ASCII raidžių („Žirnis"); su identišku failu ASCII kelyje (`C:\Windows\Temp\...`) generavimas pavyksta (exit 0). Tai JUCE įrankio klaidų klasė, ne mūsų konfigūracijos problema.
**Sprendimas:** binary data generuojamas **CMake script'e** (`file(READ ... HEX)` → `unsigned char` masyvas `build/generated/BimbierasAssets.{h,cpp}`, pridedamas prie `BIMBIERAS_SOURCES`, todėl jo gauna ir DLL, ir Preview). `copy_if_different` — configure be pokyčių nebeverčia persirašyti; `CMAKE_CONFIGURE_DEPENDS` — pakeitus SVG, configure persiklauna. **JUCE `Path`/`Drawable` SVG parseris palaiko 'a' (arc) komandas**, todėl 55 path'ų logo nubraižomas teisingai.

❓ **R12-Q2** — Logo: piešti `Drawable` tiesiogiai ar rasterizuoti?
**Sprendimas:** rasterizuojama **vieną kartą** konstruktoriuje (640 px) ir piešiama kaip `juce::Image` su `RectanglePlacement::centred`. 55 path'ų ~20 tūkst. segmentų — vektorius kiekvieną karto, kai persidažo viršutinė juosta, būtų tuščia CPU kaina (vartotojo reikalavimas: minimalus CPU). 640 px rezoliucijos užtenka ir didžiausiame lange (2000/760 ≈ 2,6× mastelis).

❓ **R12-Q3** — Aspect-snap loop guard: plane rašyta „epsilon 1 px + `lastNotifiedSize_`". To nepakanka?
**Sprendimas:** `lastNotifiedSize_` sargo tik `FHD_EditorResized` siuntimą, ne patį `setSize` ciklą. Jei FL atmeta mūsų dydį ir atsiunčia tą patį off-aspect dydį, `resized()` su epsilon guard'u vėl ir vėl `setSize`'intų → resize kova su host'u. Dabar: `snappedFrom_` (vienas correction'as vienam unikaliam host dydžiui) + **fit-scale fallback'as** (`min(W/kW, H/kH)` su centravimu), kad net ir atmestu atveju niekur nebūtų iškirpta. Santykiui sutampant offset'ai sub-pikseliniai → D10 reikalavimas „jokių tuščių zonų" galioja normaliu keliu.

❓ **R12-Q4** — Aspect-snap kryptis: kai FL langas plačius ir žemas (900×500), kurį matmenį laikyti?
**Atsakymas (vartotojas, 2026-12-22):** **laikyti aukštį** (900×500 → 500×500, čia dar per min 700 → **700×700**), ne plotį, kaip siūlė `PLAN.md`. Langas niekada neiššoka už ekrano; kaina — UI sumažėja, bet fit-scale fallback'u viskas lieka matoma.

**Kitos E5 detalės (be vartotojo įsikišimo, pagal D1 mockup):**
- Patvirtinta (R12-Q5/Q6): pasirinkto macro celės **orange** highlight'as paliekamas (nors mockup rodo pilką), logo dydis `(10,4,170,36)` ≈ 100×36 **pakankamas** — viršutinės juostos nekeičiame.
- Vykdymo metu rastas **8 rato bug'as**: `Theme::drawRotarySlider` rodyklę skaičiavo `toAngle − π/2`, nors JUCE rotary kampai matuojami ekrano koordinačių sistemoje (0 = 3 val., π/2 = 6 val.) — rodyklė rodė statmenai reikšmės lankui (matyti `ui-check-r9-panels-760.png` prieš E5: M1=0,30 rodyklė žiūrėjo į 7:30, lankas prasideda 10:30). Pataisyta į `cos/sin(toAngle)`.
- `PLAN.md` „smoothingLabel_ (W−352)" 760 pločio bazėje krito ant `outPanel_` (190…440) → perkelta į `(448,10)` / slider `(546,6,206,26)`.
- Pasirinkto macro celės highlight'as padarytas **orange** (mockup rodo neutralią pilką); tai laisvas E5 akcento nuoseklumo sprendimas — jei E6 FL peržiūroje nepatiks, keičiama `MacroPanel::paint` (2 eilutės).
- Visos senos žalios spalvos (`9fd66b`, `5a7a3a`, `d6f0b0`) ir seni panelių literalai (`3a3a3e`, `26262a`, `55555a`, `lightgrey`) išnaikinti visame `Source/UI`; liko tik `palette::ledOff()` = `0xff55555a`, kurį reikalauja planas.

# ISSUE_PLAN vykdymas — #8 emisijos sutartis (2026-12-23)

Šaltinis: GitHub issue #8 + `ISSUE_PLAN.md` rev 2 (pergrupetas #8: E1 channel-rack override = priimta FL riba, tikrasis plugino pusės bug'as = **nepageidaujamas šuolis prijungus/įjungus** + E1 likučiai). `build.bat` žalias; `BimbierasTests.exe` **1865 patikros / 0 klaidų** (buvo 1814; nauja `testEmissionContract` + sustiprinti `testFreezeSemantics`/`testOut60`/`testOutCount` asertai); UI nepaliestas → preview PNG nereikalingi.

## R13 — du elgsenos sprendimai (vartotojas, 2026-12-23)

❓ **R13-Q1** — Out'as, kurį **jau** maitina aktyvi eilutė (FL žino jo reikšmę), gauna **antrą** šaltinį (dar vieną eilutę/macro). Siųsti iškart ar tylėti iki pirmo judesio?
**Atsakymas:** **siųsti iškart** — out'as jau yra plugino valdomas, jo sumos pokytis = įprastas realus pokytis; nutildžius eilutė atrodytų „mira" (LED dega, taikinys nejuda). Tyli sėkla lieka tik **pirmam** maitinimui (irišimas/įjungimas) ir įjungimui **po freeze**.

❓ **R13-Q2** — `BIMBIERAS_DEBUG_LOG` / `BIM_LOG` (~10 iškvietimų bridge'e): trinti kartu su REASSERT ar palikti?
**Atsakymas:** **palikti** — #8 reikalauja ištrinti tik persiuntimo kilpą; DEBUG_LOG default = 0 (nulinės išlaidos) ir lieka naudingas būsimam hostų elgesio tyrimui.

## #8 rezultatas (2026-12-23) — ĮGYVENDINTA

- **Engine:** `Capacity.h` + `kOutNoBaseline = -1` (galiojančios SDK reikšmės — `0..kOutScale`, todėl sentinel'as nesugeina); `Engine::resetOutBaselines()` (baseline'ai + changed kaukės valymas) iš `init()` ir iš `.flp` `pendingFull_` perėmimo; `recompute()` — neaktyvaus outo ir freeze šakos taip pat grąžina sentinel'ą, maitinamas outas: **be baseline'o → perima reikšmę tyliai, su baseline'u → siunčia tik skirtumą**. Anksčiau `init()` dėjo `lastSent_[i] = -1` su komentaru „force a first send", todėl **pirmas įjungimas** iškart siuntė absoliučią reikšmę — tai ir buvo issue šuolis.
- **Kas nepasikeitė:** `outVals_`/mirror visada atnaujinami (GUI rodo variklio reikšmę), D3 freeze reikšmių semantika, real-time macro/fader/žymeklio/notų keliai, `firstTick_`, `internalMacroMask_`, serializacija (**`kStateVersion = 4` — #8 grynai transientinis, v5 bump'as lieka #4**). Standby kelias nepaliestas (siuntimų **mažiau**, `tick()` early-return tas pats).
- **Bridge:** ištrintas `#if BIMBIERAS_REASSERT` 250 ms persiuntimo blokas, `reassertTimer_` ir toggle'as; `BIMBIERAS_DEBUG_LOG`/`BIM_LOG` palikti; `FHD_KillIntCtrl` (`RemoveOut`/`SetOutCount`) lieka — tai legityvus FL link'ų valymas, ne E1 likutis.
- **Kodėl tikras offset neįmanomas (dokumentuota riba):** FL SDK neturi taikinio parametro reikšmės užklausos API, o `OnControllerChanged(HostTag, Index, Value)` perduoda **absoliučią** 0…2³⁰ reikšmę. Vadinasi „poslinkis nuo esamos reikšmės" įgyvendinamas tik FL pusėje (link'o diapazonas / kreivės forma); pirmas judesys po prijungimo vis tiek atneša absoliučią reikšmę.
- **Sąmoningas nuokrypis nuo SDK pavyzdžių:** `InternalController_VC`/ModulatorX kas tick siunčia ir `0` neaktyviems outams (`SDK-RESEARCH.md` 1 skyrius) — Bimbieras nesiunčia nieko nei neaktyviam, nei ką tik įgytam maitinimui.
- **Laukia vartotojo FL 2026 patikros** (`README.md` checklist „LED + freeze (E2) + emisija (#8)"): prijungus makro prie jau sukonfigūruoto parametro taikinys **nejuda** tol, kol macro nejuda; antras šaltinis į aktyvų out'ą sujuda iškart; `.flp` įkėlimas po pilno FL uždarymo taikinių neperkėlia; standby ~0 % CPU. Issue **#8 lieka atidarytas** iki to patvirtinimo (kaip #9).

# ISSUE_PLAN vykdymas — #5 kreivės galiniai taškai (2026-12-23)

Šaltinis: GitHub issue #5 + `ISSUE_PLAN.md` rev 2 (P1, `qwen3.8-flash`). Issue reikalavimas: **abu galiniai Y tempiami patikimai**, o spragtelėjus/pritraukus prie vertikalios ribos galo X privalo būti **tiksliai** 0 / 1 — anksčiau matytas „antras galas", kuris atrodo priklijuotas prie ašies, bet turi nemažą X atstumą → outo šuolis range gale.

## Šakninė priežastis (patikrinta kode)

Dvi nepriklausomos priežastys, kurios abi kuria tą patį simptomą:
1. `CurveEditor::mouseDown` pirmiausia tikrino `plot_.contains(e.getPosition())`. `plot_` yra sveikaskaitis `Rectangle`, o JUCE `contains()` dešinės/apatinės kraštinės **neįtraukia**; galiniai kvadratėliai piešiami tiksliai ant tų kraštinių (pusė žymeklio yra už plotės). Todėl klikas ant galo būdavo „ne čia" → toje vietoje vykdavo **vidinio taško įterpimas** beveik prie krašto.
2. Įterptas ar atsitiktinai sukurtas vidinis taškas galėjo atsidurti per `mouseDrag` ribų klampą (`hi = galo X − 0.001f`) arba per grid snap'ą ties **0.999 / 0.001** — tai sub-pikselio atstumas (~0.7 px 700 px plotėje): taškas vizualiai = galas, realiai = rezidualus segmentas, todėl `applyCurvePoints` pačiame range gale šoka į suvirinto galo Y.

## Vykdymo sprendimai (be vartotojo įsikišimo)

- **Vienas normalizatorius visiems šaltiniams:** naujas `Curve.h/.cpp` `normalizeCurvePoints(pts, n)` (grąžina `bool changed`) + `kCurveBoundaryGap = 1/32`. Taikomas `Engine` `SetCurvePoints`, `Persistence::treeToState`, `CurvePresets::parse`/`addOrReplace`, `CurveEditor::open` (jei pakeitė → `sendPoints()`) ir `applySelectedPreset`. Anksčiau kiekvienas šaltinis pats dėjo `pts[0].x = 0` / `pts[n-1].x = 1` ir vidinių tarpo nekontroliavo.
- **Kodėl 1/32:** lygus smulkiausiam galimam grid žingsniui (`gridDivisions` max 32) → snap'inimo niekada neblokuoja, o atstumas 700 px plotėje ≈ 22 px, t. y. taškas nebeužkloja kito žymeklio ir nebeatrodo kaip galas. **Reguliuojama vienoje konstantoje**, jei FL praktikoje pasirodys per daug/mažai.
- **Clamp, ne trynimas:** vidinis taškas krašto juostoje yra **priartinamas** prie `kCurveBoundaryGap`, ne išmetamas — Y (vartotojo forma) išlieka, o `pointCount` nesikeičia, todėl UI ir variklio būsenos sutampa.
- **Hit-test'as prieš ribas + galų prieva:** `hitPoint(p, endpointPriority)` su `kGrabRadius = 8 px` ir `kEndpointGrab = 4 px` prieva galams; dvigubam klikui (trynimui) prieva **netaikoma**, kad šalia galo esantis vidinis taškas vis tiek ištrintų save, o ne „nieko". Įterpimas atmetamas, jei po grid snap'o X patenka į krašto juostą.
- **Tempiant vidinį tašką: clamp → grid → clamp.** Tvarka svarbi: vienas klampas prieš snap'ą leistų suapvalintą reikšmę vėl išstumti ant 0 / 1.

## #5 rezultatas (2026-12-23) — ĮGYVENDINTA

- `build.bat` žalias; `BimbierasTests.exe` **1903 patikros / 0 klaidų** (buvo 1865; nauja `testCurveBoundarySnap`: asertai **`==`**, ne `approx` — tikslumas yra dalyko esmė; dengia komandą su 0.001/0.9995/−0.5/1.4, `.flp` įkėlimą iš rankiniu būdu surinkto `ValueTree`, presetų banką, `generatePresetPoints` ir `normalizeCurvePoints` idempotiškumą).
- `BimbierasPreview.exe` → **`User/ui-check-r13-5-boundary-760.png`** (naujas failo vardas, kad media cache nerodytų seno kadro): į variklį siunčiami `{0,1}`, `{0.9995,0.15}`, `{1,0}` → kadre abu kvadratėliai tiksliai kampuose, vidinis taškas matomu segmentu nuo dešinės sienos.
- **Nepaliesta:** D6/D7 semantika (Y laisvas, min/max nėra), kreivės piešimas, presetų banko formatas („BRPS" v1), `kStateVersion = 4` (jokių naujų laukų → #5 grynai elgsenos/normalizacijos pataisymas), #6 (preset'ų taikymas pasirinkus + INIT) — ten `CurveEditor.cpp` persirašys šią hit-test'io logiką, todėl #6 daromas **po** #5.
- **Laukia vartotojo FL 2026 patikros** (`README.md` checklist „Kreivė + presetai (E3) + galų tikslumas (#5)"): ar abu galai tempiami nuo pat plotės krašto, ar po Grid snap'o galas lieka tiksliai kampe, ar invertavimas be šuolio, ar miniatiūra vis dar sutampa su editoriumi. Issue **#5 lieka atidarytas** iki to patvirtinimo (kaip #8/#9).


# ISSUE_PLAN vykdymas — #5 FL patikra + R13 krašto juosta (2026-12-23)

## Vartotojo FL 2026 patikra (19:09 kadras, `User/2026-12-23_19-09.png`)

**Patvirtinta:** galų Y drag veikia — kvadratėliai sugriebiami ant pat plotės, **invertavimas ir diapazonas veikia** („juda normaliai, viskas ok"). Issue #5 pradinė pretenzija uždaryta behavior'iškai.

**Likusi pretenzija:** `1/32` juosta prie vertikalių sienų buvo **negyva** — klikas joje nedaro nieko, o vidinis taškas sustojo tiksliai ties 0.03125 / 0.96875 (kadre matyti du „prišlieję" taškai su kaku segmentu iki kampo). Vartotojas tai interpretavo kaip „negalima padėti taško ant vertikalios kraštinės".

## Diagnozė (ne spėjimas — offscreen pelės zondas)

Prieš keičiant elgseną buvo pastatytas sintetinis `CurveEditor` gestų zondas (`Tests/UiPreview.cpp`: tikri `juce::MouseEvent` → `mouseDown/mouseDrag/mouseUp`, koordinatės pagal realią `plot_` = 10,30,740,670). Rezultatas: **galų tempimas kode veikia** (2 taškai `{0,0}{1,1}` → `{0,1}{1,0}` per du grip'us), todėl kaltė buvo ne hit-test'e, o tame, kad juosta tyčia grąžindavo `return` be jokio veiksmo. Kadras tai patvirtino: pikselių nuskaitymas (774×797 PNG) — oranžinė linija eina x 16..755, t. y. abu galai tiksliai ant sienų, vidiniai taškai ties 39 px ir 732 px = lygiai `1/32` ir `31/32`.

## R13 sprendimas (vartotojo pasirinkimas)

Klikas vertikalioje krašto juostoje **grobia artimiausią galą** ir tempia jo Y (variantas „Tempia artimiausią galą", ne „susiliejimas su vidiniu tašku"). Invariantas nepažeistas: vidinis taškas vis tiek nesileidžia arčiau nei `kCurveBoundaryGap`, todėl „pseudo-galo" su rezidualiu segmentu grėsmė išlieka nuginkluota, o negyva zona dingo. Užuomina apačioje pakeista į `edges: Y only`.

## R13 rezultatas (2026-12-23)

- `build.bat` žalias; `BimbierasTests.exe` **1903 / 0** (jokių engine pakeitimų — #5 antra dalis yra UI-only).
- `BimbierasPreview.exe` tapo **gestų regresija**: 7 patikros (`left square on the floor -> top`, `right square on the wall -> floor`, `left strip -> floor`, `right strip -> ceiling`, `click mid-plot adds`, `interior dragged to the wall`, `double-click deletes interior`) — visos `ok`, klaida grąžina nefailų skaičių exit code'u. Asertai lygina **variklio** būseną po gesto, ne tik editoriaus lokalią.
- **BAIGTA 2026-12-23:** FL 2026 pakartotina patikra praėjo sėkmingai — klikas į vertikalų plotės kraštą (ne į kvadratėlį) pradeda to galo tempimą. Deploy patvirtintas: FL'e `Bimbieras_x64.dll` 20:11, `fc /b` su `build\dist` — no differences. GitHub issue **#5 uždarytas** su statuso komentaru (`https://github.com/eigulys/Bimbieras/issues/5#issuecomment-8003834437`).

# ISSUE_PLAN vykdymas — #4 Spin/Inertia redesign + v5 (2026-12-23)

## Sprendimai (ISSUE_PLAN rev 2, vartotojo užfiksuoti)

- Remiamasi **atnaujintu GitHub issue #4 tekstu** (senas checklist užrašas „bounce neveikia" pasenęs — atsimušimai veikia, blogos buvo Spin/Inertia semantikos).
- **Spin** = ištisinis lenktos trajektorijos formavimas (log/eksponentinės formos posūkio greitis, ± kryptis), ne tik pasukimas atsimušimo metu.
- **Inertia** = fizikinis greičio decay/growth **po kiekvieno atsimušimo** (± reikšmės); prie sienos **niekada nelimpa** (senas bug'as: krypties glodinimas ties 1 → wall-stick).
- **0–100 UI skalė** — UI-only (variklis laiko fizikinius vienetus); issue jos prašo, todėl įgyvendinta iškart.
- **`.flp v5`** (D6 v4 lock'as atšauktas rev 2 sprendimu 1): neišleistas prototipas, migracijų nėra, v1–v4 → default per esamą version check. **D9 semantika perrašyta** (skaičiai-default'ai tie patys: Speed 0.25, Inertia 0.5, Spin 0).

## Vykdymo sprendimai (be vartotojo įsikišimo)

- **Variklio vienetai:** `autoSpin` = **°/s** (−360…360, ištisinis krypties sukimas kas tick'ą; + = CCW/kairėn), `autoInertia` = **−1…1** bedimensis swing'as, `autoSpeed` lieka 0.05–2 u/s.
- **Inertia modelis:** atsimušimas perstato greičio taikinį į `autoSpeed·(1−0.8·inertia)`; taikinys relaksuoja atgal į bazinį greitį (τ 0.6 s), faktinis greitis glid'ina paskui taikinį (τ 0.2 s) → po **kiekvieno** atsimušimo matomas laipsniškas sulėtėjimas/pagreitėjimas ir atsistatymas. Swing'as matematiškai ribotas [0.2, 1.8]× bazinio greičio → maksimumas nelimpa; atsimušimas **kietas** (krypties komponentės atspindys, jokio heading glodinimo).
- **UI mapping'as (tik MorphPanel):** Speed 0–100 → `0.05·40^(u/100)` (eksponentinis, smulkus valdymas lėtame gale; default 0.25 ≈ 44), Spin −100…100 → `±360·(e^(3|u|/100)−1)/(e³−1)` (eksponentinis; 25 °/s ≈ 28), Inertia −100…100 → tiesinis ±1. ValueBox range'ai 0–100 / −100–100, sens 0.5/px, precision 0.
- **Greičio būsena** `ballSpeed_/ballSpeedTarget_` seed'inama iš `autoSpeed` `init()`, `.flp` perėmime ir Auto įjungime; nustatymų keitimas veikiant prisitaiko glid'u (be šuolio).
- **Testų steko spąstas:** `Engine` ≈ 168 KB (`kCommandRingSize = 512`), 6 varikliai viename teste viršijo 1 MB steką (0xC00000FD) — spin/inertia scenarijai **pernaudoja tą patį `Engine` per `init()`** (pilnas atstatymas).

## #4 rezultatas (2026-12-23) — ĮGYVENDINTA (laukia vartotojo FL 2026 pojūčio patikros)

- `build.bat` žalias; `BimbierasTests.exe` **1921 / 0** (buvo 1903): `testAutoBall` perrašytas — pastovus greitis be inertia, **kreivumas be atsimušimo** (90 °/s @ 0.25 u/s → 45° per 0.5 s, ± kryptis), **+1 dip'as ir atsistatymas** (min žingsnis < 0.8×, vėlyvas > 0.85× bazinio), **−1 boost'as** (> 1.1×), **20 s @ speed 2 / inertia 1: ≥15 atsimušimų, juda pabaigoje** (nelimpa), clamp'ai (inertia ±2 → ±1, spin −900 → −360), Matrix/standby/drag regresijos lieka. `testSerialization` — v5 antraštė + neigiamos inercijos roundtrip; `testLegacyVersionsRefused` — **v1–v4** → default.
- `BimbierasPreview.exe` — **`User/ui-check-r14-4-auto-760.png`** (auto juosta rodo 56/60/28 vietoj 0.40/0.60/25) + **4 naujos gestų patikros** (`probeAutoScale`): 0–100 atvaizdavimas iš variklio fizikinių vienetų ir ValueBox drag'ų rašymas atgal į variklį (spin +20 ui → 60.75 °/s, speed −10 ui → 0.2728 u/s, inertia −30 ui → 0.3) — visos `ok`; kreivės gestai (7) irgi `ok`.
- **Serializacija v5:** `kStateVersion = 5`, `treeToState` clamp'ai inertia −1…1 / spin −360…360; v4 failai atmetami → default (jokios migracijos).
- **Nepaliesta:** emisijos sutartis (#8), D3 freeze, real-time keliai, standby fast path (Auto OFF = jokių papildomų tick'ų), likę 8 locked checklist punktai.
- **BAIGTA 2026-12-23:** vartotojo FL 2026 patikra sėkminga („viskas veikia"), deploy patvirtintas (`Get-FileHash` — FL'e DLL identiškas `build\dist`). GitHub issue **#4 uždarytas** su statuso komentaru (`issues/4#issuecomment-8005035852`). Checklist „Kamuoliukas" + „.flp v5" pažymėti `[x]`.

# ISSUE_PLAN vykdymas — #7 režimų perjungimų glide'as (2026-12-23)

## Sprendimai (ISSUE_PLAN rev 2, vartotojo užfiksuoti)

- **Scope (sprendimas 5):** glodinami **tik Free↔Matrix vaizdo perjungimai ir Auto on/off**. A/B faderis ir macro rankenėlės lieka griežtai real-time ir bet kurį glide'ą nutraukia. (Issue antraštė mini „AB", bet vartotojo sprendimas 5 faderį iš scope'o išmeta.)
- **Taikiniai:** Matrix→Free = paviršiaus evaluacija ties esamu žymekliu; Free→Matrix = laiko esamas macro reikšmes (D5 lieka šiai krypčiai); Auto ON Free režime = glide'as, jei macro drive'as keičiasi. **D5 „perjungus vaizdą macro nekinta" perrašomas Matrix→Free krypčiai** (naujesnis vartotojo sprendimas).
- Glide'as — per `smoothingMs` (0 = instant), smoothstep kaip note morph'as; prasideda nuo **esamų efektyvių** reikšmių (issue reikalavimas).

## Vykdymo sprendimai (be vartotojo įsikišimo)

- **Nauja transient būsena** `modeGlideActive_/From_[10]/To_[10]/Elapsed_/Duration_` — atskira nuo note morph'o (abi pusės viena kitą atšaukia starto metu; note morph'as ir recall perima **be šuolio** nuo esamų reikšmių, tiesioginiai rašymai — **su šuoliu į taikinį** kaip `cancelMorphGlide`).
- **Auto kamuoliukas palaukia** ties žymekliu, kol glide'as veikia (`tickAutoBall` praleidžiamas) — kitaip glide'o pabaigoje kamuoliukas būtų nuskridęs ir įvyktų šuolis. Jei macro jau ties taikiniu (`maxDelta < kSmoothEps`), glide'as praleidžiamas ir kamuoliukas startuoja iškart.
- **Auto OFF glide'o nesukelia** (drive'as tampa „hold", taikinys = esamos reikšmės); Auto ON Matrix režime irgi ne (D5 — juda tik žymeklis).
- **Tiesioginis valdymas nutraukia:** macro/fader/scenos input'ai (`cancelModeGlide` šalia `cancelMorphGlide`), žymeklio drag'as, `applyFader` (padengia SetFaderAB + armed note kelią), struktūriniai snapshotų edit'ai (Add/Remove/SetSnapshotPos — deactivate + instant evaluate). `FPD_Flush` ir `.flp` load atstato.
- `evaluateSurface()` refactor'inta į `surfaceValues(x, y, out[]) const` — taikinio skaičiavimas be rašymo į būseną.
- **Testų spąstai (R14):** Delaunay kvadrato centras yra ant įstrižainės → evaluacija lygi kampos reikšmei (ne bilinearinei); parkavimo cursor glide'as (one-pole, tau 500 ms) per 600 ms dar nebūdingęs ir Matrix'e toliau vertintų matricos paviršių → testas parkuoja su smoothing 0, tada įjungia 500 ms.

## #7 rezultatas (2026-12-23) — ĮGYVENDINTA (laukia vartotojo FL 2026 patikros)

- `build.bat` žalias; `BimbierasTests.exe` **1999 / 0** (buvo 1921). Nauja `testModeTransitionGlide`: Matrix→Free glide'as (startas ≈ esama reikšmė, vidurys ~pusė, nusistovi ties paviršiumi), smoothing 0 = instant, Free→Matrix hold, knob takeover mid-glide, note morph handoff, Auto ON glide'as, Auto OFF hold, Auto ON Matrix = tik žymeklis. `testMatrixView` atnaujintas pagal naują Matrix→Free semantiką.
- `BimbierasPreview.exe` — visos 11 gestų patikrų `ok` (UI nepaliesta, naujų PNG nereikia).
- **Nepaliesta:** serializacija (transient, `kStateVersion = 5`), #8 emisija, D3 freeze, standby fast path (glide'as = work, konvergavęs = standby).

## #7 papildymas — A/B ↔ Free/Matrix takeover (2026-12-23, vartotojo scope extension)

**Vartotojas po FL patikros:** „smooth perėjimas turėtų būti ir pereinant nuo free ar matrix prie morph A-B (ir atvirkščiai) — buvau tai minėjęs, bet agentas į planą neįtraukė". Issue #7 antraštė („switching between AB and Free/Matrix") tai ir apėmė; **rev 2 sprendimas 5 („A/B faderis griežtai real-time") per siaurai apibrėžė scope'ą ir tą dalį išmetė — vartotojas ją grąžina.**

**Sprendimas (vartotojas, ask_user_question):**
- **Faderis perėmimo metu glid'ina ir vejasi taikinį** (retarget, keep elapsed), o nusistovėjus tampa real-time. Simetriškai Free/Matrix perėmimui.
- **Macro rankenėlės (knobs) visada instant** ir nutraukia glide'ą (sprendimas 5 knobbams nepaliestas).

**Įgyvendinimas:**
- **Drive šaltinio sekimas** `enum Drive { None, Surface, AB, Note, Knob }` + `drive_`. Centrinis rašytojas `writeMacros(target, src)`: kito šaltinio takeover → glide'as nuo esamų efektyvių reikšmių į taikinį per `smoothingMs`; vykstant glide'ui tas pats šaltinis **retarget'ina** (vejasi judantį faderį/žymeklį, laikas išlaikomas); steady-state tas pats šaltinis = instant. `applyFader` → `writeMacros(AB)`, `evaluateSurface` → `writeMacros(Surface)`.
- **Unifikuota su #7 glide'u** — ball-hold pašalintas: Auto ON / view-switch glide'ą dabar irgi retarget'ina skrendantis kamuoliukas (`evaluateSurface`), todėl **kamuoliukas skrenda iškart be pauzės ir be šuolio pabaigoje** (anksčiau laukdavo). `startModeGlide` lieka view-switch/Auto-ON iniciacijai (fiksuotas startas nuo esamų reikšmių).
- **Knobs** input bloke: `cancelModeGlide()` (snap) + `drive_ = Knob` + instant write. Faderis/scenos/žymeklio input'ai glide'o nesnap'ina — `writeMacros` perima. Note morph/recall: `drive_ = Note`, handoff be snap.
- **Testai:** `testRealtimeMacroFaderRecall` perrašytas (faderis takeover glid'ina, po to real-time; knobs instant), `testModeTransitionGlide` fader/Auto-ON dalys atnaujintos, nauja `testAbSurfaceTakeover` (abi kryptys Surface↔AB + steady-state real-time). **1999 / 0.**
- **Pastaba:** faderio reikšmė = crossfade pozicija (A=1, B=0 → macro = 1−t), ne macro reikšmė (testų spąstas).
- **Liko vartotojui:** `install-admin.bat` (UAC) + FL 2026 patikra: Matrix→Free, Auto ON **ir A/B ↔ Free/Matrix** su 500–3000 ms be šuolio; knobs instant; faderis steady-state instant. Po patvirtinimo — issue #7 uždarymas.




