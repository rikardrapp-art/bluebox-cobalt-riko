# Loop

Beslut 2026-12-06: loop före markers, med en LOOP-kolumn på EDIT. Spårningen
står i `EDIT_SPARNING.md`; här är planen och det som återstår.

## Läge

- **L1, motor + parametrar + sparning: byggd** (emulatortestad, `tests/test_loop.py`,
  ingen hårdvarutest). Filer: `src/loop_params.h`, `src/loop_m7.c` + `src/loop7.ld`
  (0x0809A000), `src/loop_m4.h` (inkluderad i `pc_m4.c`).
- **L2, LOOP-kolumnen på EDIT: byggd** (emulatortestad, `tests/test_loop_edit.py`,
  ingen hårdvarutest). Fil: `src/loop_edit_m4.c` + `src/loop4.ld` (0x0809A800).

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

## EDIT-kolumnen (M4, L2)

Beslut 2026-12-06: Loop ställs som Punch, med samma rattar.

- **Fyra kolumner:** PLAY FROM, PUNCH IN, PUNCH OUT och LOOP, 73 px isär
  (stock: tre på 96 px). Alla fyra knappar heter **On** i stället för
  Enable; "Enable" är 72 px i stockens typsnitt och fyller annars kolumnen.
- **LOOP-kolumnen:** värdet visar `Från-Till` i takter. Ett tryck på värdet
  slår **LOOP-läget** på/av (värdet lyser). On-knappen slår loopen på/av.
- **I LOOP-läget** heter PUNCH IN/OUT **LOOP FROM / LOOP TO**:
  - ratt 2 och 3 ställer Från och Till i hela takter, med samma steg som
    Punch (400 råenheter per takt, som stockens rattmodell);
  - Till hålls minst en takt efter Från (Från knuffar Till framför sig), och
    gränserna är takt 1..999;
  - värdena visas som stockens position (`takt:slag`);
  - deras On-knappar är också Loop On;
  - tryck på värdena gör ingenting (ingen punch-editor).
- Tryck på LOOP igen: tillbaka till PUNCH, orört.
- En ändring markerar projektet som ändrat (`session+0x73a1`, som stockens
  transportsetter gör) och sparas med projektet.
- LOOP-värdet får plats med 5 tecken (`17-33`); längre (`100-104`) kapas av
  stockens textritning.

Hur det sitter i stock:
- Vyn byggs av 0x08130bbc in i UI-roten (+0x126000, exakt 0x4538 byte, ingen
  plats kvar). Den fjärde gruppen (516 byte, 0x08130b20) allokeras en gång ur
  den permanenta arenan (0x08103129) när vyn byggs (anropet vid 0x08134a98).
- Layouten 0x08130e24 (anrop vid 0x08130f20) placerar om alla fyra.
- Vtabellen 0x0814b9cc: plats 12 (knappar, 0x0813041c) och plats 13 (rattar
  typ 50, uppdatering typ 107/108/212, 0x08130ed8) går via loop-kolumnen.
- Gruppen: rubrik +0x34, värdeknapp +0xc4 (id +0xd8), On-knapp +0x164 (id
  +0x178). Nya knapp-id: 0x177 (LOOP-värdet), 0x178 (LOOP On).
- Gruppens adress, LOOP-läget och rattarnas rester ligger i loop-raden i
  backup-SRAM (`ui_group`, `ui_mode`, `ui_knobs`); M7 läser dem inte.
- Emulatortestet ritar vyn med stockens ritkod (`tests/loop-edit-preview.png`,
  ignoreras av git). Rubrikerna (6 px-typsnittet) ritas inte av testriggen.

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
2. L1 (`steg/2-duck-loop`, loopen slås på i projektets XML): loopen spelar
   Från–Till, rätt ljud efter hoppet (strömmarna följer), takten håller över
   många varv, CPU-mätaren.
3. L2 (`steg/3-duck-loop-edit`): fyra kolumner syns och texterna får plats,
   LOOP-läget växlar rubrikerna, rattarna stegar som Punch, On slår på
   loopen, och allt finns kvar efter spara/ladda om projektet. Punch fungerar
   som förut utanför LOOP-läget.
