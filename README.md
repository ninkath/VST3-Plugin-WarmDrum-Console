# WarmDrum Console

Varm, analog-aktig kanalstripe og buss-kompressor for trommer (VST3 for Windows). Utseendet er en 3U rackenhet i dieselblått i 50/60-talls kringkastingsstil. Laget med JUCE.

Pluginen har **null latens**. Den bruker ingen oversampling, ingen lookahead og ingen lineærfase-filtre, så den kan brukes under innspilling og på parallelle trommespor uten forsinkelse.

## Signalvei

INPUT og fasevending, så TUBE WARMTH, VCA-kompressoren, TAPE GLUE, MIX og til slutt OUTPUT med valgfri soft clip.

## Kontroller

| Kontroll | Hva den gjør |
|---|---|
| **INPUT** | -18 til +18 dB inn i rør, kompressor og tape. |
| **PHASE Ø** | Snur fasen (INV). |
| **TUBE WARMTH** | Triode-metning, mest 2. harmoniske. Har også en svak demping over 16 kHz, som en trafo. 0 er helt rent. |
| **THRESHOLD** | -30 til 0 dB. |
| **RATIO** | 1.5:1, 2:1, 4:1 eller 10:1. |
| **ATTACK** | 0.1, 0.3, 1, 3, 10 eller 30 ms. |
| **RELEASE** | 0.1, 0.3, 0.6 eller 1.2 s, eller A (auto). Auto slipper raskt etter korte slag og sakte etter lang kompresjon. |
| **MAKEUP** | 0 til +15 dB etter kompressoren. |
| **SC HPF** | Høypass på sidechain (av, 60, 90 eller 120 Hz). Da pumper ikke kompressoren på basstromma. |
| **TAPE GLUE** | Drive inn i tape-trinnet. Gir myk metning (mest 3. harmoniske) og et "head bump" på +1.5 dB i bassen. Diskanten blir litt mykere på kraftige slag. |
| **TAPE IPS** | 15 IPS har bumpen rundt 65 Hz. 30 IPS er renere, og bumpen ligger rundt 110 Hz. |
| **MIX** | Parallellkompresjon, fra DRY til WET. |
| **OUTPUT** | -18 til +18 dB. |
| **SOFT CLIP** | Myk sikkerhetsgrense på -0.3 dBFS. |
| **METER** | VU-meterne viser IN, OUT eller GR (gain reduction). I GR-modus hviler nålen på 0 og slår til venstre. |
| **0 VU CAL** | 0 VU = -18, -14 eller -12 dBFS. |
| **POWER** | OFF slår av hele enheten (bypass). Den følger også bypass-knappen i Cubase. Juvelen lyser når enheten er på. |

Dobbeltklikk på en knott for å sette den tilbake til standard. Vinduet kan gjøres større og mindre.

## Bygging med GitHub (som før)

1. Lag et nytt, tomt repository på GitHub.
2. Last opp alle filene. Mappen `.github/workflows/` må ligge i roten av repoet.
3. Gå til **Actions**, vent på grønt merke og last ned **WarmDrum-Console-Windows**.

## Bygge selv på Windows

Med Visual Studio Community ("Desktop development with C++") og Git, i **Developer PowerShell for VS**:

```powershell
cmake -B build -A x64
cmake --build build --config Release --target WarmDrum_VST3 WarmDrum_Standalone
```

## Installere i Cubase

Kopier mappen **WarmDrum Console.vst3** til `C:\Program Files\Common Files\VST3\` og start Cubase. Den ligger under produsenten "Homebrew" og kategorien Dynamics.

## Tekniske detaljer

- **Anti-aliasing uten latens:** Rør- og tape-trinnene bruker ADAA (antiderivative anti-aliasing). Bare forvrengningsdelen av signalet går gjennom ADAA. Det rene signalet går rett gjennom, uten forsinkelse og uten diskanttap.
- **Fasekorrekt MIX:** Med WARMTH og GLUE på 0 er det våte signalet bit-likt det tørre, bortsett fra kompressorens gain. Med mer farge legger rør- og tape-filtrene til små faseforskjeller i bunn og topp. Det gir ingen hørbar kamfiltrering.
- **Filtre:** Alle filtre er minimumfase (IIR-biquads og TPT state-variable-filtre).
- **VU-metere:** Ballistikken følger IEC 60268-17, med 99 % utslag på 300 ms og om lag 1,3 % oversving.

## Filer

- `Source/DSP/`: lydmotoren (`DrumEngine`), kompressoren (`BusCompressor`) og ADAA-formerne (`Adaa.h`)
- `Source/GUI/`: knotter (`VintageLookAndFeel`), VU-metere og vippebrytere (`Components`)
- `Source/PluginProcessor.*`, `Source/PluginEditor.*`: parametere, kobling mot Cubase og rackpanelet
- `tests/`: målinger og skjermbilde (`-DWARMDRUM_BUILD_TESTS=ON`)

## Lisens

JUCE er gratis under AGPLv3 eller med en egen JUCE-lisens. Til eget bruk er dette uproblematisk. Utseendet er inspirert av gammelt kringkastingsutstyr, og pluginen har ingen tilknytning til noen produsent.
