# Loop

Beslut 2026-12-06: loop före markers, med en LOOP-kolumn på EDIT. Spårningen
står i `EDIT_SPARNING.md`; här är planen och det som återstår.

## Läge

- **L1, motor + parametrar + sparning: byggd** (emulatortestad, `tests/test_loop.py`,
  ingen hårdvarutest). Filer: `src/loop_params.h`, `src/loop_m7.c` + `src/loop7.ld`
  (0x0809A000), `src/loop_m4.h` (inkluderad i `pc_m4.c`).
- **L2, LOOP-kolumnen på EDIT: inte byggd.** Tills den finns kan loopen slås på
  genom att ändra projektets XML (`transloopen`, `transloopfrom`, `transloopto`).

## Så fungerar L1

- M7: stockens transportsteg per block (0x08058230, anropas vid 0x08051ec4 innan
  noderna körs) går via `loop_step`. Spelar transporten, är loopen på och har
  blocket passerat Till, flyttas positionen med stockens seek (0x08058718), samma
  hopp som en touch på tidslinjen. Tickarna förbi slutet följer med.
- Seek ignorerar ett mål lika med förra (`T+0x158`) under uppspelning, och varje
  varv landar ofta på samma tick: målet nollställs före hoppet.
- Bara ett slut som passeras i blocket loopar (fönster 16 ticks): står markören
  redan efter slutet spelar den vidare.
- M4: `loop_sync` i huvudloopen (`pc_main`) kopierar transportsetets tre värden
  till backup-SRAM 0x38800ee0 när de ändras; M7 invaliderar cacheraden och läser.
- Precision: hoppet sker på blockgräns och seek tar hela ticks. Vid 120 BPM är
  ett varv exakt 3000 block; vid 127 BPM 2835 block mot 2834,65 (≈0,2 ms per
  varv, växer inte inom loopen eftersom varje varv startar om på Från).
- Kostnad när loopen är av: stockens steg + en byte-läsning (spelar inte) eller
  några läsningar (spelar).
- Extern klocka (MIDI/USB-sync, `T+0x2c68` ≠ 0) är inte provad: hoppet kan
  krocka med den externa positionen.

## Parametrar

| id | nyckel (projekt-XML) | värde |
|---|---|---|
| 0x17d | `transloopen` | 0/1 |
| 0x17e | `transloopfrom` | takt (1..999), start = (takt-1)·4·960 ticks |
| 0x17f | `transloopto` | takt, slut = (takt-1)·4·960 ticks (exklusive) |

Lediga i stock och Cobalt (`tools/duck_free_ids.py`). Definieras på M4
(`loop_defs`) och läggs sist i transportsetet (typ 8) av `loop_set_defaults`,
kedjad på stockens sista standardvärde (Clk Out R, 0x081209ce). Då sparas och
läses de i projektet av stockens egen kod. Standard: Off, takt 1..5.

## EDIT-kolumnen (M4)

EDIT-vyn har plats för exakt tre kolumngrupper (0x3188, 0x338c, 0x3590 i vyn,
516 byte var: titel, värdeknapp "00:00", Enable-knapp; händelser 0x170..0x175).
En fjärde grupp behöver eget minne och läggs till som barn (`0x0813a344`).
Värdet ritas som takt.slag på samma sätt som PUNCH (0x081232b0). Från/Till
ändras med encodern i hela takter (som 0x08131040). Layouten verifieras med
emulatorns skärmrendering (som `gate-ui-preview.png`) innan maskinen finns.

## Öppet

1. **Följer filströmmarna ett hopp som görs på M7?** Troligen ja: markörvärdet
   i SessionMgr läses bara av UI:t (0x08122418) och 0x6b är en UI-händelse i
   UI-rotens kö; inget på M4 omplacerar strömmar vid en touch. Bekräftas på
   maskinen (teststeg 2).
2. **Glapp:** provas först med stock: rör tidslinjen under uppspelning och
   lyssna. Hörs inget glapp blir loopen glappfri med samma hopp.
3. Loop + Punch (ny tagning per varv) och loop under inspelning: senare steg.

## Teststeg på maskinen

1. Stock-firmware: rör tidslinjen under uppspelning. Glapp eller inte?
2. L1 (via projektets XML): loopen spelar Från–Till, rätt ljud efter hoppet
   (strömmarna följer), takten håller över många varv, CPU-mätaren.
3. L2: LOOP-kolumnen syns, värden ändras och sparas i projektet (ladda om).
