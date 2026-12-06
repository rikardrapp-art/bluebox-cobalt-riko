# Klipp: COPY, CUT, PASTE, UNDO (EDIT sida 2)

Gäller **valt spår** (stockens, det du väljer på mixern; markerat i
tidslinjen) och området **IN–OUT**. Bara när transporten står still.

| Knapp | Gör |
|---|---|
| COPY | Kommer ihåg valt spår och IN–OUT. |
| CUT | Tar bort IN–OUT på valt spår: ett hål, ingen tyst tagning. |
| PASTE | Det som det kopierade området *spelar* (även tidigare inklistringar) läggs på valt spår vid markören, ovanpå det som finns. |
| UNDO | Tar bort den senaste ändringen (på det spår den gjordes). |

Inget är destruktivt: WAV-filerna ändras aldrig. (Flatten på B-sidan, senare,
blir det enda som skriver om filer, för att städa bort tagningar.)

## Lager

Varje spår är en stapel lager, nyast överst:

- en **tagning** har prioritet (tagningsnummer + 1) × 1024 och spelar sin fil;
- en **CUT** är tystnad;
- en **PASTE** spelar det källspåret lät som när den gjordes (källspårets
  lager *under* inklistringen), flyttat till sin plats.

En ändring får prioritet strax under nästa tagning (tagningsräknaren 0x165 ×
1024 − 1000, sedan i ordning), så tagningar som spelas in *efter* en ändring
hamnar ovanpå den.

## Hur det fungerar

Stock bygger varje spårs spellista i `0x08124030(session, &spår)`: varje
tagning (asset-set vid session+0xef8, 20 byte, 1024 st: Track ID 0x164,
Start/End Time 0x166/0x167 i ticks, tagningsnummer 0x169, Play 0x16d) blir
ett segment `{start, slut, filoffset, prioritet, asset}` i listan vid
session+0x740c (högst 255). Resolvern `0x0811fe7e` klipper bort det som
ligger under en nyare tagning och sorterar; varje segment skickas till M7 med
sin strömslot.

Anropet till resolvern (0x081241e4) går först till `clip_resolve`
(`src/clip_m4.c`, eget område 0x0809E000). Ett spår utan ändringar byggs som
stock. Annars töms listan och `visible()` fyller den från lagren, uppifrån
(målarens ordning, allt disjunkt; inklistringar i inklistringar följs 8
nivåer). Tagningar från ett annat spår får en post i spårets lane (egen
strömslot). Lane-poster för ett redigerat spårs tagningar och för andra spårs
tagningar markeras använda, annars sätter stock deras Play till 0 och UNDO
kunde inte få tillbaka dem.

**Microfade:** stockens spelare på M7 (`0x08056e34`/`0x0805ce20`) korstonar
över 256 sampel (5,3 ms) vid varje byte av segment, med två röster och
linjära rampar. Klippgränserna är segmentbyten, så de får samma övertoning
utan extra kod. (Läst ur disassemblyn; bekräftas på maskinen.)

## Sparas i projektet

`Projects/<projekt>/edits.bin`: magic `BBED`, antal, sedan 20 byte per
ändring `{typ, spår, källa, -, in, ut, mål, prioritet}` (ticks). Skrivs vid
varje ändring (stockens FatFs, `f_open`/`f_write`/`f_close` på stockens FIL),
och efter att projektet sparats (krok i `pc_project_save`), så att Spara som
tar med listan. Listan läses när ett spår byggs för ett annat projekt än det
som ligger i minnet. RAM-kopian (`struct clip_store`, cirka 16 KB) ligger i
SDRAM och skapas med EDIT-sidan. Högst 512 ändringar per projekt.

## Tidslinjen

Stock ritar en ruta per tagning (`0x0812fe42(tidslinje, rad, &start, &slut)`
från EDIT-uppdateringen `0x081305cc`). För ett redigerat spår hoppas de
anropen över (krok 0x081306be), och det som faktiskt spelas läggs till innan
uppdateringen sätter skalan (krok 0x08130764). Efter CUT/PASTE/UNDO ritas
sidan om direkt.

## Begränsningar

- En klistrad tagning från ett annat spår behåller sin strömslot tills
  projektet laddas om (även efter UNDO).
- Högst 64 rutor per redigerat spår i tidslinjen (det som spelas påverkas
  inte).
- Det som visas för ett redigerat spår är det som byggdes senast; byte av
  projekt fräschas upp när spåren byggs.

## Teststeg på maskinen (`~/bluebox/steg/8-edit-clips-file`)

1. Spela in en tagning på spår 1. Välj spår 1, sätt IN/OUT på sida 2, CUT:
   ett hål i tidslinjen och i ljudet, resten spelar som förut.
2. COPY ett område, välj spår 2, sätt markören, PASTE: syns och spelas på
   spår 2.
3. Kopiera spår 2 (med inklistringen) till spår 3: inklistringen följer med.
4. Spela in en ny tagning över ett klipp: den nya hörs.
5. Lyssna efter klick vid klippgränserna.
6. Spara, byt projekt, ladda tillbaka: ändringarna kvar (`edits.bin` i
   projektmappen). Gör flera än 15 ändringar.
7. UNDO stegvis tillbaka till början.
