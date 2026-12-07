# EDIT-sidan

Spårningen står i `EDIT_SPARNING.md`, markers i `MARKERS.md`, loopen i
`LOOP.md`.

## Design (beslut 2026-12-06, ändrad samma kväll)

```
 Sida 1: TRANSPORT                    Sida 2: EDIT (A växlar)
   PLAY FROM ┃  IN    S    OUT           SNAP  ┃  IN    S    OUT
 [  9:1   ]  ┃ [17:1] [E] [25:1]      [ BAR ]  ┃ [17:1] [E] [25:1]
 [ Enable ]  ┃ [PUNCH]    [LOOP]      [UNDO][COPY][CUT][PASTE]
 [   <    ][  MARK  ][   >   ]        [   <   ][  MARK  ][   >   ]
```

- **Exakta tider överallt.** Inget tvingas till hela takter längre (Rikards
  beslut: klipp ska kunna väljas exakt; SNAP = Bar ger hela takter ändå).
  LOOP och PUNCH avrundar inte. Markers-hoppen under uppspelning väntar
  fortfarande till taktgränsen.
- **SNAP** (Bar, 1/4, 1/8, 1/16, Off; id 0x180) gäller båda sidorna:
  rattarna, tryck på tiderna och MARK. Ställs med tryck på SNAP (sida 2).
- **Tryck på en tid** (PLAY FROM 0x170, IN 0x171, OUT 0x172): sätts till
  spelpositionen på SNAP-rutnätet. Stockens ruta för att skriva in tid
  används inte längre.
- **SEL** (id 0x17d) står mellan IN och OUT över värde- och rubrikraden
  (cirka 40 × 57 px, 9 × 13 mm): IN och OUT sätts exakt till kanterna på
  tagningen som hörs vid spelpositionen på valt spår (nyaste med Play på;
  för ett redigerat spår den bit det spelar). IN- och OUT-rutorna lämnar 20
  px var.
- **Acceleration i skärmpixlar** (2026-12-07): rattens hastighet (råenheter
  per ms, utjämnad; paus över 250 ms eller byte av riktning nollställer) ger
  pixlar per rattsteg: 0 under 1,5 enheter/ms, sedan 0,75·(v−1)², högst 48 px
  (en sjättedel av tidslinjen). Pixlarna räknas om till ticks med
  tidslinjens skala (omfång / bredd), så en vridning känns likadan vid varje
  zoom. Är steget mindre än rutnätet, eller vridningen långsam, flyttas ett
  SNAP-steg; snabbare steg landar på SNAP-rutnätet. Konstanterna (1,5, 0,75,
  48) justeras på maskinen.
- **Rattarna** (båda sidorna): 0 zoom (hela låten, 64, 32, 16, 8, 4 takter;
  vyn börjar en fjärdedel före spelpositionen, på en taktgräns), 1 markören
  i SNAP-steg, 2 spår (stockens val, 0x08121c90, ett per steg), 3 flyttar
  hela IN–OUT i SNAP-steg med samma längd. IN och OUT ställs i övrigt med
  tryck och SEL. SNAP är alltså markörrattens upplösning; värdet visas
  alltid i tidslinjens nedre högra hörn (3×5-typsnitt). Acceleration: snabb
  vridning ger 2, 4, 8, 16 steg per rattsteg (som `gate_ux.h`, stockens
  ms-klocka 0x3001eb3c); paus över 250 ms eller byte av riktning börjar om.
- **Zoom**: stock sätter alltid tidslinjen från 0 till låtens slut (minst 30
  takter) i `0x0812fcf4`; kroken vid 0x08130764 (`edit_timeline_range`)
  sätter start/omfång när zoom är på. Touch räknar med samma fält.
- Edit gäller **stockens valda spår** (mixern), markerat i tidslinjen.

### Planerat: klipp som pekare (inte byggt)

Ersätter ändringslistan i `edits.bin` (`CLIP.md`). Varje klipp är en
tagning i stock med två extra fält: källa (10 bitar) + loop-längd (22 bitar)
i ett fält, och startpunkt i filen. CUT mitt i ett klipp ger två klipp, CUT
som täcker ett klipp tar bort det, PASTE ger ett nytt klipp överst, CUT
lägger också i klippbordet (CUT + PASTE = flytta). Inga WAV-filer skrivs;
EXPORT (bland projektfunktionerna) skriver en kopia av projektet med riktiga
filer. B-sidan (stockens Edit Configuration) visar klippen: orörda tagningar
som en rad, klipp ur samma fil grupperade under filen (SORT: TAKE / TIME),
pekarklipp i egen färg, ×N för upprepning, highlight på det som hörs. Vald
rad: rattarna styr position, REP (varv), start och slut; knappar ACTIVE,
DUP, SORT, FADE, Clean up. Först spåras B-sidan.

## Kod

- `src/edit_page_m4.c` + `src/edit4.ld` (0x0809A800, 0x1800 byte; Auto
  Disarm flyttad till slutet av cue4-området, 0x0809DC00, cue4 krympt till
  0x1C00 där under 0x700 används). Använder 5212 byte.
- Vyn byggs av 0x08130bbc in i UI-roten (+0x126000, 0x4538 byte, ingen plats
  kvar): de elva knapparna (160 byte var, 0x08138154) och sidans tillstånd
  (`struct edit_state`, `clip_params.h`) allokeras i ett block ur den
  permanenta arenan; blocket ligger i `LOOP_LINE->ui_button`.
- Patchar: bygget (anrop vid 0x08134a98), layouten (vid 0x08130f20),
  vtabellen 0x0814b9cc plats 12 (knappar) och 13 (rattar, uppdatering
  107/108/212), tidslinjens klipprutor (0x081306be) och omfång (0x08130764).
- Knapp-id: 0x178 LOOP, 0x179 PUNCH, 0x17a <, 0x17b MARK, 0x17c >, 0x17d SEL,
  0x17e SNAP, 0x17f COPY, 0x180 CUT, 0x181 PASTE, 0x182 UNDO. Stockens
  värderutor 0x170–0x172 fångas (tryck = spelpositionen).
- Transporten läses med 0x08122418 och skrivs med 0x08125440 (sparar, skickar
  till M7, uppdaterar sidan), samma väg som stockens knappar.
- Sidbyte: `pc_button_a` (pc_m4.c) anropar `edit_page_flip` via
  `LOOP_LINE->spare[0]` och visar vyn igen (UI-händelse 0xce). PLAY FROM-värdet
  och dess Enable, PUNCH och LOOP kopplas ur vyn på sida 2, SNAP och
  edit-knapparna på sida 1. Stockens två punch-Enable är alltid urkopplade.
- Test: `tests/test_edit_page.py` (57 kontroller), förhandsbilder
  `tests/edit-page-preview.png` och `edit-page2-preview.png` (ignoreras av
  git). Rubrikerna (6 px) ritas inte av testriggen.

## Teststeg på maskinen (`~/bluebox/steg/10-edit-knobs`)

1. Sidorna ser ut som skissen; SEL går att träffa; rubrikerna IN och OUT
   syns bredvid SEL.
2. Tryck på IN, OUT och PLAY FROM: sätts där markören står (stillastående)
   eller där det spelar, på SNAP-rutnätet. Ingen inmatningsruta.
3. SEL på en tagning: IN och OUT hamnar exakt på dess kanter.
4. Ratt 1 flyttar markören, ratt 2 väljer spår (vita linjer följer), ratt 3
   flyttar hela IN–OUT (även medan loopen spelar); vrid snabbt: större steg.
   SNAP syns nere till höger i tidslinjen.
5. Ratt 0 zoomar tidslinjen; vyn följer markören; tryck på tidslinjen
   träffar rätt även inzoomat.
6. LOOP/PUNCH med IN/OUT mitt i en takt: inget flyttas.
