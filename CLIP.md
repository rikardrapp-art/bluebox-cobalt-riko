# Klipp: COPY, CUT, PASTE, UNDO (EDIT sida 2)

Gäller **valt spår** (stockens, det du väljer på mixern; markerat i
tidslinjen) och området **IN–OUT**. Bara när transporten står still.

| Knapp | Gör |
|---|---|
| COPY | Kommer ihåg valt spår och IN–OUT. |
| CUT | Tystnad över IN–OUT på valt spår. |
| PASTE | Det kopierade läggs på valt spår vid markören, ovanpå det som finns. |
| UNDO | Tar bort den senaste ändringen (på det spår den gjordes). |

## Hur det fungerar: inga WAV-filer ändras

Stock bygger varje spårs spellista i `0x08124030(session, &spår)`: varje
tagning (asset-set vid session+0xef8, 20 byte, 1024 st: Track ID 0x164,
Start/End Time 0x166/0x167 i ticks, tagningsnummer 0x169, Play 0x16d) blir
ett segment `{start, slut, filoffset, prioritet = tagning, asset}` i listan
vid session+0x740c (högst 255). Resolvern `0x0811fe7e` klipper bort det som
ligger under en nyare tagning och sorterar; varje segment skickas till M7 med
sin strömslot (64 totalt).

Anropet till resolvern (0x081241e4) går först till `clip_resolve`
(`src/clip_m4.c`, eget område 0x0809E000), som lägger till projektets
ändringar för spåret som segment ovanför alla tagningar, i ordning:

- **CUT**: ett tyst segment över IN–OUT; efter resolvern tas tysta segment
  bort ur ordningen, så det blir ett hål.
- **PASTE**: källspårets tagningar mellan dess IN och OUT, flyttade till
  markören, plus källspårets tidigare CUT. Tagningar från ett annat spår får
  en post i spårets lane (fil öppnas i egen strömslot).
- Lane-poster för tagningar som en ändring täcker, och för andra spårs
  tagningar, markeras använda: annars sätter stock deras Play till 0 och UNDO
  kunde inte få tillbaka dem.

UNDO tömmer den sista ändringen och bygger om spåret.

## Sparas i projektet

15 ändringar per projekt, 3 inställningar var i transportsetet (id
0x86–0xb2, XML-nycklar `transedit00a`–`transedit14c`). Positioner i enheter
om 15 ticks (1/64 not). Ordet: `IN|typ<<26`, `OUT|spår<<26`, `MÅL|källa<<26`.
Id 0xe0.. gick inte: stockens transportset använder 0xf7/0xf8 utan
definition.

## Begränsningar (v1)

- Högst 15 ändringar per projekt; sedan gör CUT/PASTE inget. (Flatten på
  B-sidan blir sättet att "baka in" och frigöra.)
- PASTE tar med källspårets inspelade tagningar och dess CUT, inte sådant som
  tidigare klistrats in på källspåret.
- En klistrad tagning från ett annat spår behåller sin strömslot tills
  projektet laddas om (även efter UNDO).
- Ingen bekräftelse på skärmen än: om tidslinjen inte ritar om direkt syns
  ändringen efter nästa uppdatering.

## Teststeg på maskinen (`~/bluebox/steg/7-edit-clips`)

1. Spela in en tagning på spår 1. Välj spår 1, sätt IN/OUT på sida 2, CUT:
   tyst där, resten spelar som förut.
2. COPY ett område, välj spår 2, sätt markören, PASTE: spelas på spår 2.
3. PASTE ovanpå en tagning: inklistringen hörs, tagningen före/efter.
4. UNDO stegvis tillbaka; spara, ladda om projektet: ändringarna kvar.
5. Lyssna efter glapp vid klippgränserna (stockens strömbyte mellan segment).
