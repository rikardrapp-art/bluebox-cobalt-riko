# Testplan på maskinen

Varje firmware i `~/bluebox/steg/<n-namn>/BLUEBOX.BIN` innehåller allt i
stegen före. Installera med `tools/flash.sh <steg>` (t.ex. `tools/flash.sh 21`, `tools/flash.sh original` för att gå tillbaka) med kortet i datorns kortläsare: kopierar, kontrollerar och matar ut; den gamla filen sparas i `~/bluebox/kort-backup/`. Sätt i kortet och starta.
Ha en kopia av officiella `~/bluebox/BLUEBOX.BIN` till hands för att gå
tillbaka, och prova klipp och rensning på en **kopia** av ett projekt.

Gång: testa steg 1, 2 och 3 för sig, sedan steg 23 för allt annat. Fungerar
något inte i steg 23, gå bakåt i tabellen för att se i vilket steg det kom.
Rapportera som "steg 23, B-sidan punkt 3".

| Steg | Nytt | Detaljerade teststeg |
|---|---|---|
| 1-duck | FX-ducking | DUCK.md |
| 2-duck-loop | Loop mellan Punch In/Out | LOOP.md |
| 3-duck-loop-disarm | Auto Disarm (TOOLS → User Settings) | DISARM.md |
| 4-edit-markers | EDIT sida 1: IN/OUT, PUNCH, LOOP, MARK, < > | MARKERS.md, EDIT_PAGE.md |
| 5-edit-timeline | Flaggor, IN–OUT-band, valt spår | TIMELINE.md |
| 6-edit-page2-snap | Sida 2 med A, SNAP | EDIT_PAGE.md |
| 7, 8 | Äldre klippversion (edits.bin), ersatt; hoppa över | – |
| 9-edit-sel-zoom | SEL, tryck på tider sätter från markören, zoom | EDIT_PAGE.md |
| 10-edit-knobs | Ratt 2 spår, ratt 3 flyttar IN–OUT, SNAP i hörnet | EDIT_PAGE.md |
| 11-edit-accel-zoom | Acceleration efter zoom | EDIT_PAGE.md |
| 12–16 | Pekarklipp steg 1–5 (fält, edits, B-listan, rattar, Del) | POINTER_CLIPS.md |
| 17-clip-keep-original | CUT/rattar ändrar aldrig en inspelad tagning | POINTER_CLIPS.md |
| 18-bpage-sort | B-sidan File → Sort (Take/Time) | POINTER_CLIPS.md |
| 19-punch-take-end | Punch slutar vid OUT, fortsätter spela, Auto Disarm | DISARM.md |
| 20-delete-keeps-original | Delete på original som klipp spelar stänger bara av | POINTER_CLIPS.md |
| 21-bpage-start-rep | B-sidan: ratt 1 start, 2 slut, 3 flytta; REP − xN + i knappraden | POINTER_CLIPS.md steg 9 |
| 22-timeline-laps | Streck vid varje varv på upprepade klipp i tidslinjen | TIMELINE.md |
| 23-make-wav | B-sidan File → Make WAV: pekarklipp blir egen fil | POINTER_CLIPS.md steg 10 |

## Titta extra på

1. **Ducking** (steg 1): pumpar rätt, inget sprak, CPU-mätaren.
2. **Loop** (steg 2): skarven vid OUT → IN hörs inte; MIDI-klockan till
   externa maskiner håller takten varv efter varv.
3. **Punch + loop** (steg 2/19): inspelning startad mitt i loopen börjar
   nästa varv; tagningen går exakt IN–OUT; med Punch av skriver varje varv
   över.
4. **Markers-hopp under uppspelning** (steg 4): sker på nästa ettslag, klockan
   håller.
5. **Knappstorlek och rubriker** (steg 4/9): går SEL och tiderna att träffa,
   syns PLAY FROM / IN / OUT i det lilla typsnittet.
6. **Rattarna** (steg 11): långsamt = ett SNAP-steg, snabbt = lika fort på
   skärmen oavsett zoom. Gränserna är gissade, säg hur det känns.
7. **Klipp** (steg 23): CUT mitt i, PASTE, REP (− och + i B-sidans knapprad), start/slut/flytta (ratt 1–3), UNDO; skarvar
   och varv i upprepade klipp hörs inte; spara, ladda om projektet, allt
   ligger kvar. Make WAV på ett klipp: låter likadant, väntan, laddas om.
8. **Del unused WAVs** (projektmenyn, stock) på en kopia: klippen spelar
   efteråt.
9. **Export** (stock, för planen i EXPORT.md): arma Main, spela in med
   uppspelning; tas WAV-uppspelningen med eller inte? Slå på Rec FX WAV och
   se vad FX1/FX2-filerna innehåller.
