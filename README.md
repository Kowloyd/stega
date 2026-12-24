# STREGA TRIPLE

![Interfejs](Docs/gui.png)

Eksperimentalni polifoni sintisajzer: 16 nezavisnih glasova, 4 nezavisna drone generatora, tri modula (Tone Engine, Time Experiment, Agitation Engine), matrica od 16 slotova, arpeđator, sekvencer do 32 koraka sa 4 modulacione trake, RANDOMIZE i 200 fabričkih preseta.

C++20, JUCE 8.0.9, CMake. Formati: VST3 i Standalone svuda, AU na macOS-u.

## Kako do gotovog plugina

### A) Bez instaliranja alata: GitHub Actions
Svaki push pokreće **Build (Windows)**, a može i ručno na kartici **Actions**. Iz završenog builda preuzmi `STREGA-TRIPLE-Windows`: unutra su installer i sam `.vst3`.

Automatski se gradi samo Windows. Kod podržava i macOS (VST3, AU), ali se tamo gradi ručno, kao u tački B.

Installer nije potpisan, pa će Windows SmartScreen upozoriti pri prvom otvaranju.

### B) Na svom računaru
Treba ti CMake 3.22+, Git i Visual Studio 2022 (Windows) ili Xcode (macOS). JUCE se preuzima sam.

    cmake -B build -DCMAKE_BUILD_TYPE=Release -DSTREGA_INSTALL_AFTER_BUILD=ON
    cmake --build build --config Release --parallel
    ctest --test-dir build -C Release --output-on-failure

`STREGA_INSTALL_AFTER_BUILD=ON` kopira plugin u tvoj folder za pluginove. Na Windows-u za to pokreni terminal kao administrator. Zatim u DAW-u ponovo skeniraj pluginove.

### C) Preko Claude Code-a
Otvori folder u Claude Code-u i napiši npr. „izgradi i instaliraj plugin". `CLAUDE.md` sadrži sve što mu treba.

### Folderi za pluginove
| | VST3 | AU |
|---|---|---|
| Windows | `C:\Program Files\Common Files\VST3` | |
| macOS | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/Components` |

## Rad sa instrumentom
- **Kontrole:** povlačenje mijenja vrijednost, Shift usporava, dvoklik vraća početnu, točkić pomjera. Desni klik otvara: upis vrijednosti, zaključavanje za RANDOMIZE, MIDI learn.
- **RANDOMIZE:** 8 režima i 4 jačine. Osim u Subtle režimu, polazna tačka je uvijek učitani preset, pa isti preset + režim + jačina + seed daju isti zvuk. Undo pamti 32 koraka.
- **Sekvencer, Trigger:** `Free run` svira sam, `Key transpose` svira dok držiš tipku i transponuje se po njoj, `Key + live` uz to pušta i tvoje note.
- **Clock:** `Auto` prati DAW dok svira, a inače ide slobodno u njegovom tempu.
- **Feedback** i **Back to tone** rade samo u Feedback rutingu.

Korisnički preseti: `%APPDATA%\Strega Triple\Presets` (Windows), `~/Library/Application Support/Strega Triple/Presets` (macOS).

## Struktura
    Source/Parameters   tabela svih 417 parametara, jedini izvor istine
    Source/DSP          engine bez JUCE-a: glasovi, drone, time, agitation, matrica, ruting, efekti
    Source/Sequencer    clock, arpeđator, sekvencer, paterni
    Source/Presets      fabrička biblioteka, zapis preseta, randomizer, korisnički preseti
    Source/GUI          paneli i kontrole
    Tests               testovi enginea, plugina i mali host koji učitava gotov .vst3
    Docs                originalna specifikacija (STREGA.docx) i slika interfejsa
    Tools/PresetLab.cpp mjeri glasnoću preseta i pravi FactoryTrims.inc

Fabrički preseti su čitljiv tekst u `Source/Presets/FactoryLibrary.inc`; jezik recepata je opisan na vrhu `FactoryPresets.cpp`.

## Tehničke odluke
- Glasovi i drone rade na 2x oversamplingu ispod 80 kHz, a na 1x iznad toga. Kašnjenje je 12 semplova i prijavljuje se DAW-u.
- Matrica se računa oko 3000 puta u sekundi. Modulacija u audio opsegu (FM, cross mod, ring, filter FM, Agitation ring) ima zasebne puteve po semplu.
- Koraci i trake sekvencera nisu parametri za automatizaciju nego podaci paterna; čuvaju se u presetu i projektu. Izbor paterna i sve ostalo može da se automatizuje.
- Snimanje automatizacije u trake: `Rec. wheel` upisuje mod točak u traku. Opšte snimanje pokreta radi sam DAW.
- Dokument na jednom mjestu traži 300, a u obaveznom dodatku tačno 200 preseta. Urađeno je 200.

## Ime i licence
- **Strega** je naziv proizvoda firme Make Noise. Za ličnu upotrebu to nije tehnički problem, ali prije objavljivanja ili prodaje promijeni ime: `STREGA_PRODUCT_NAME` u `CMakeLists.txt` i natpis u `Source/GUI/HeaderBar.cpp`. Kod, preseti i grafika su originalni.
- **JUCE** je pod dvojnom licencom (AGPLv3 ili komercijalna). Za zatvoreni kod provjeri uslove na juce.com.
- Font Fira Sans je pod SIL Open Font licencom (`Assets/FiraSans-OFL.txt`).
