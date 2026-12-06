# EDIT-sidan

Spårningen står i `EDIT_SPARNING.md`, markers i `MARKERS.md`, loopen i
`LOOP.md`.

## Design (beslut 2026-12-06)

Två sidor med samma uppbyggnad: vänster = Play From / markören, höger =
området **IN–OUT**, nederst = markers. IN och OUT är ett gemensamt område
som PUNCH, LOOP och (sida 2) COPY, CUT och FADE använder.

```
 Sida 1: TRANSPORT (byggd)          Sida 2: EDIT (inte byggd)
   PLAY FROM ┃   IN       OUT                  ┃   IN       OUT
 [  9:1   ]  ┃ [17:1 ]  [25:1 ]       [ UNDO ] ┃ [17:1 ]  [25:1 ]
 [ Enable ]  ┃ [PUNCH]  [LOOP ]       [PASTE ] ┃ [COPY][CUT][FADE]
 [   <    ][  MARK  ][   >   ]       [   <    ][  MARK  ][   >   ]
```

Rader på cirka 42 px (9 mm). Sidbyte med A (eller en flik i rubrikraden om
A är upptagen) kommer med sida 2. Flatten och Clean up hör till stockens B-sida.

Beslutat för sida 2 (inte byggt): **SNAP** (Bar, 1/4, 1/8, 1/16, Off) styr
IN/OUT-rattarna där; slås LOOP eller PUNCH på med IN/OUT mitt i en takt
avrundas de till närmaste takt. Edit gäller **stockens valda spår** (det
man väljer på mixern), markerat i tidslinjen (`TIMELINE.md`).

## Sida 1

- **IN / OUT** är stockens Punch In / Punch Out (`session+0x73f0/0x73f8`,
  id 0x184/0x185). Rubrikerna byts till IN och OUT. Rattarna (2, 3) tar lika
  många steg som stock men stegar **hela takter från där punkten står**
  (stock sätter värdet till rattens eget taktantal). Hela sidan är i hela
  takter, för maskiner på MIDI-klocka; finare steg (snap) kommer på sida 2.
- **PUNCH** slår av/på båda stockens punch-enable (0x187/0x188) och lyser
  när någon av dem är på. Stockens två Enable-knappar kopplas loss från sina
  kolumner (ritas inte, kan inte tryckas).
- **LOOP** slår av/på Loop On (0x17d), som tidigare.
- **< MARK >**: se `MARKERS.md`.
- Play From-kolumnen är oförändrad (värde, Enable, ratt 0/1).

## Kod

- `src/edit_page_m4.c` + `src/edit4.ld` (0x0809A800, 0x1000 byte): ersätter
  den tidigare LOOP-knappen (`loop_edit_m4.c`).
- Vyn byggs av 0x08130bbc in i UI-roten (+0x126000, 0x4538 byte, ingen plats
  kvar): de fem knapparna (160 byte var, 0x08138154) allokeras i ett block ur
  den permanenta arenan; blocket ligger i `LOOP_LINE->ui_button`.
- Patchar: bygget (anrop vid 0x08134a98), layouten (vid 0x08130f20),
  vtabellen 0x0814b9cc plats 12 (knappar) och 13 (rattar, uppdatering
  107/108/212). Knapp-id 0x178 LOOP, 0x179 PUNCH, 0x17a <, 0x17b MARK, 0x17c >.
- Transporten läses med 0x08122418 och skrivs med 0x08125440 (sparar, skickar
  till M7, uppdaterar sidan), samma väg som stockens knappar.
- Test: `tests/test_edit_page.py` (28 kontroller), förhandsbild
  `tests/edit-page-preview.png` (ignoreras av git). Rubrikerna (6 px) ritas
  inte av testriggen.

## Teststeg på maskinen (`~/bluebox/steg/4-edit-markers`)

1. Sidan ser ut som skissen; knapparna är lätta att träffa; rubrikerna
   visar PLAY FROM, IN, OUT.
2. PUNCH: lyser, punch-inspelning fungerar som förut. LOOP som förut.
3. IN/OUT-rattarna stegar en takt i taget från där punkten står.

## Sida 2: EDIT (A växlar)

Tryck **A** på EDIT för att byta mellan sida 1 och 2 (stock gör inget med A
på EDIT, sida 29). Hittills finns det som fungerar:

```
 SNAP        ┃      IN            OUT
 [ 1/16 ]    ┃  [ 17:1  ]     [ 25:1  ]
 [ UNDO ]    ┃  [COPY] [ CUT ] [PASTE]
 [  <   ]    [   MARK   ]     [   >   ]
```

COPY, CUT, PASTE och UNDO: se `CLIP.md`. FADE kommer på B-sidan.

- **SNAP**: Bar, 1/4, 1/8, 1/16, Off. Tryck på den eller vrid ratt 0/1.
  Sparas i projektet (`transsnap`, id 0x180). Off = steg om 1/64 not, utan rutnät.
- **IN/OUT-rattarna** stegar enligt SNAP på sida 2 (hela takter på sida 1).
- **LOOP och PUNCH är alltid på hela takter**: slår du på någon av dem, eller
  går tillbaka till sida 1 med någon av dem på, flyttas IN och OUT till
  närmaste takt (OUT minst en takt efter IN).
- Värdena visas som takt:slag som i stock; ett läge mellan slag syns inte i
  texten (bara på tidslinjen).

Teknik: PLAY FROM-värdet och dess Enable, PUNCH och LOOP kopplas ur vyn på
sida 2, SNAP på sida 1 (samma sätt som stockens punch-Enable). Sidläget ligger
efter knapparna i samma minnesblock. `pc_button_a` (pc_m4.c) anropar
`edit_page_flip` via `LOOP_LINE->spare[0]` och visar sedan vyn igen
(UI-händelse 0xce) så att den ritas om.

Plats: edit4 använder 4088 av 4096 byte (fullt); klippen ligger i eget
område clip4 (0x0809E000, cue4-området krympt till 0x2000, inget borttaget).
