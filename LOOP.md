# Loop (plan, inget byggt än)

Beslut 2026-12-06: loop före markers, med en LOOP-kolumn på EDIT. Spårningen
står i `EDIT_SPARNING.md`; här är planen och det som återstår.

## Parametrar

| id | nyckel (projekt-XML) | värde |
|---|---|---|
| 0x17d | `transloopen` | 0/1 |
| 0x17e | `transloopfrom` | takt (1..999), start = (takt-1)·4·960 ticks |
| 0x17f | `transloopto` | takt, slut = (takt-1)·4·960 ticks (exklusive) |

Lediga i stock och Cobalt (`tools/duck_free_ids.py`) och inne i M7-transport-
nodens hopptabell (0x17c..0x19b), där stock ignorerar dem. Definieras på M4
med `STOCK_DEF` och läggs i transportcellens initierare (0x08120932..0x081209d2,
efter Clk Out R 0x111) med `STOCK_ADD`, som Cobalt gör för andra celler. Då
sparas och läses de i projektet av stockens egen kod. De skickas till M7 som
övriga transportvärden: `0x08108785(ipc, 24, id, value)` (24 = transporten).

## Motor (M7, egen payload)

Wrapper på transportnodens process (vtabell 0x0806b610, slot +12 = 0x0806b61c,
stock 0x080577fd):

1. läs id 0x17d..0x17f ur nodens kö (kanal `node+24`) till ett eget tillstånd
   (backup-SRAM-rad, som duck-länken);
2. kör stock;
3. om loop på, transporten spelar (`T+0x38`) och `T+0x30 >= slut`:
   seek `0x08058718(T, start + (tick - slut))`. Överskottet följer med, så
   varven håller takten även om blocket passerar slutet mitt i.

Kostnad: några läsningar per block när loopen är av.

## EDIT-kolumnen (M4)

EDIT-vyn har plats för exakt tre kolumngrupper (0x3188, 0x338c, 0x3590 i vyn,
516 byte var: titel, värdeknapp "00:00", Enable-knapp; händelser 0x170..0x175).
En fjärde grupp behöver eget minne och läggs till som barn (`0x0813a344`).
Värdet ritas som takt.slag på samma sätt som PUNCH (0x081232b0). Från/Till
ändras med encodern i hela takter (som 0x08131040). Layouten verifieras med
emulatorns skärmrendering (som `gate-ui-preview.png`) innan maskinen finns.

## Öppet

1. **Följer filströmmarna ett hopp som görs på M7?** En touch på tidslinjen
   skickar bara 0x182 till M7 och postar UI-händelse 0x6b. Antingen följer
   strömmarna M7:s position av sig själva (då fungerar motorn ovan direkt),
   eller så gör M4 något vid 0x6b (då postar loopen samma händelse efter
   hoppet). Konsumenten av händelsekön (`session+0xc04`) är inte spårad än.
2. **Glapp:** provas först med stock: rör tidslinjen under uppspelning och
   lyssna. Hörs inget glapp blir loopen glappfri med samma hopp.
3. Loop + Punch (ny tagning per varv) och loop under inspelning: senare steg.

## Teststeg på maskinen

1. Stock-firmware: rör tidslinjen under uppspelning. Glapp eller inte?
2. L1+L2: LOOP-kolumnen syns, värden ändras och sparas i projektet (ladda om).
3. Loopen spelar från–till, takten håller över många varv, CPU-mätaren.
