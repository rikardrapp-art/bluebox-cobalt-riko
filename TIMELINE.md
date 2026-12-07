# Tidslinjen på EDIT

Ritas ovanpå stockens tidslinje (`src/timeline_m4.h`, del av edit4-koden):

- **IN–OUT**: ett 2 px band längs överkanten och en linje vid IN och vid
  OUT. Cyan när LOOP är på, rött när PUNCH är på, grått annars.
- **Markers**: en liten gul flagga (5×7 px) i överkant med markerns nummer,
  1–8 från vänster till höger. Ingen linje, så de tar lite uppmärksamhet.
- **SNAP** visas nere till höger (vit 3×5-text på svart).
- **Valt spår**: vit linje över och under spårets rad.

## Valt spår

Edit-funktionerna (sida 2) gäller ett spår: **stockens valda spår**
(`session+0x7398`, sätts av `0x08121c90`, som skickar notis 0x63 till alla
sidor), alltså spåret man väljer på mixern. Det markeras i tidslinjen.

Stockens rader är bara **4 px höga med 6 px mellan** (cirka 1 mm), för
smala att sikta på. Ett tryck på en rad väljer ändå det spåret (bonus); sedan
flyttar stockens touch markören som förut (till närmaste takt). Den röda
rutan till vänster om raderna är stockens **arm**-markering, inte val.

## Stock (spårat)

Tidslinjewidget: EDIT-vyn +0x98, byggs av 0x0812ff14, vtabell 0x0814b94c
(bara EDIT). Rektangel +4 {x, y nerifrån, b, h}. Synligt område: start
+0x30c0, längd +0x30c8 (int64 ticks); en tick ritas vid
`x = rect.x+10 + (tick-start)/längd*(rect.b-15)` (rita 0x0812f720, touch
0x0812f9a4). Rader: antal +0x30d8 (spårantalet), höjd +0x30dc, rad i vid
`y = topp-(i+1)*(höjd+2)`, arm-flaggor +0x30e0+i. +0x30d0/+0x30d1 = rita om.
Färgindex: 1 grå linje, 4 rosa (klipp), 5 cyan, 6 röd, 9 grå, 15 vit,
20 gul. Fyllning `0x0813647e(rect, färg, yta)`. Touch-punkten är {x, y} i
samma koordinater.

Patchar: vtabell plats 1 (rita, 0x0814b950) och 5 (touch, 0x0814b960).

## Teststeg på maskinen (`~/bluebox/steg/5-edit-timeline`)

1. Markers syns som små numrerade flaggor, IN–OUT som band; färgen följer LOOP/PUNCH.
2. Välj ett spår på mixern, gå till EDIT: raden är markerad.
3. Tryck på en rad i tidslinjen: markören flyttas som förut (och spåret
   väljs om man träffar).

## Varv på upprepade klipp

Ett loopande klipp (Play på) får ett svart streck tvärs över sin rad vid
varje varv, så att det syns att det är upprepat. Ligger varven tätare än 3
px (utzoomat) ritas vart k:te. Strecken ritas även där en nyare tagning
döljer klippet. Test: `tests/test_edit_page.py`.
