# Markers

8 per projekt. Knapparna sitter på EDIT-sidans nedersta rad
(`EDIT_PAGE.md`). Transportsidan arbetar i **hela takter**: Rikards maskiner
går på bluebox MIDI-klocka, så uppspelning ska alltid hamna i takt.

- **MARK** sätter en marker på närmaste hela takt vid uppspelningspositionen.
  Står man på en marker (samma takt) tas den bort. Med 8 markers händer inget
  förrän en tas bort.
- **<** / **>**:
  - *Stilla:* markören flyttas direkt till föregående/nästa marker (< utan
    marker före: början), samma väg som en touch på tidslinjen (`0x08125440`).
  - *Under uppspelning:* hoppet görs av M7 när positionen lämnar den takt man
    tryckte i, till måltakten **på samma ställe i takten**, så taktslag och
    klocka löper vidare. < går till markern före den aktuella takten (eller
    början), > till nästa marker.
- IN/OUT-rattarna stegar hela takter (EDIT_PAGE.md).

## Lagring

Projektets transportinställningar (typ 8, samma som Punch och Loop), två
markers per inställning: bit 0–14 och 15–29 = slag+1 (0 = tom), upp till
8191 takter. Slag sparas så att finare markers (edit-sidan) kan komma senare;
transportsidan sätter bara hela takter.

| id | nyckel | markers |
|---|---|---|
| 0x17e | `transmark12` | 1, 2 |
| 0x17f | `transmark34` | 3, 4 |
| 0x181 | `transmark56` | 5, 6 |
| 0x189 | `transmark78` | 7, 8 |

Id:n är lediga i stock och Cobalt och hamnar i M7-transportnodens
standardfall (hopptabellen 0x08057870), så ett värde som skickas dit
ignoreras. (0x18d–0x198 är upptagna av DJ-EQ.) Definitioner och
standardvärden läggs till i `loop_m4.h`.

Uppspelningsposition: under uppspelning motorns (`*(0x3000a894)+0x78b0`,
`session+0x7408` satt, som stockens läsare 0x08121fc4), annars markören
`session+0x73e0`.

## Hopp under uppspelning (M4 → M7)

Loop-raden i backup-SRAM (`loop_params.h`): `jump_to` = måltakt+1 (0 = inget),
`jump_from` = takten man tryckte i.
- M4 (`edit_page_m4.c`) skriver begäran.
- M7 (`loop_m7.c`, `marker_jump` i transportsteget, före loopen): när
  blockets tick lämnar `jump_from` flyttas positionen med stockens seek till
  `måltakt + tick % takt`. Bara ett hopp, även innan M4 hunnit ta bort
  begäran (takten den kommer från är aldrig `jump_from` igen förrän efter
  minst en takt).
- M4 (`loop_sync` i huvudloopen) tar bort begäran när positionen är i en
  annan takt än `jump_from` eller transporten står still.
- Ett hopp och loopens slut i samma taktgräns: hoppet vinner.

## Kod

`src/markers_params.h` (id, nycklar), `src/markers_m4.h` (läsa, skriva,
sätta/ta bort, nästa/föregående, rattsteg), hoppet i `src/loop_m7.c`.
Test i `tests/test_edit_page.py` (M4) och `tests/test_loop.py` (M7-hoppet).

## Ej byggt

- Markers ritas inte på tidslinjen än (kräver spårning av tidslinjens skala).
- Finare markers / snap (edit-sidan), MIDI-styrning.

## Teststeg på maskinen

1. MARK under uppspelning och stilla; MARK igen på samma takt tar bort.
2. < och > stilla: markören flyttas direkt.
3. < och > under uppspelning med en maskin på MIDI-klocka: hoppet sker vid
   nästa taktslag 1 och maskinen fortsätter i takt.
4. Spara, ladda om: markers finns kvar.
