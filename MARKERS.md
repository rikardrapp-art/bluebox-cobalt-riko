# Markers

8 per projekt, på hela slag. Knapparna sitter på EDIT-sidans nedersta rad
(`EDIT_PAGE.md`).

- **MARK** sätter en marker på närmaste slag vid uppspelningspositionen.
  Står man på en marker (samma slag) tas den bort. Med 8 markers händer
  inget förrän en tas bort.
- **<** hoppar till föregående marker. Inom ett halvt slag efter en marker
  räknas den som passerad (så att < under uppspelning går bakåt). Finns
  ingen före går < till början.
- **>** hoppar till nästa marker; finns ingen händer inget.
- Hoppen är samma som en touch på tidslinjen (`0x08125440`), både stilla och
  under uppspelning.
- **IN/OUT-rattarna** stannar på varje marker utöver varje hel takt, så att
  loop- och punch-området ställs mellan markers.

## Lagring

Projektets transportinställningar (typ 8, samma som Punch och Loop), två
markers per inställning: bit 0–14 och 15–29 = slag+1 (0 = tom), upp till
8191 takter.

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

## Kod

`src/markers_params.h` (id, nycklar), `src/markers_m4.h` (läsa, skriva,
sätta/ta bort, nästa/föregående, rattsteg). Test i `tests/test_edit_page.py`.

## Ej byggt

- Markers ritas inte på tidslinjen än (kräver spårning av tidslinjens skala).
- MIDI-styrning.

## Teststeg på maskinen

1. MARK under uppspelning och stilla; MARK igen på samma ställe tar bort.
2. < och > stilla och under uppspelning; ljudet hoppar rätt.
3. IN/OUT-rattarna stannar på markers. Spara, ladda om: markers finns kvar.
