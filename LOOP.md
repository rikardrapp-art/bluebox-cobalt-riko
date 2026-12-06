# Loop

Spårningen står i `EDIT_SPARNING.md`.

## Design (beslut 2026-12-06)

- Loopen använder **Punch In och Punch Out**, inga egna looppunkter.
- En knapp, **LOOP**, slår loopen på/av. Den sitter under PUNCH IN/OUT på
  EDIT, eftersom den använder samma punkter.
- **Loop On** spelar mellan Punch In och Punch Out, även när Punch Enable är
  av.
- **Inspelning med Punch på** (Punch In eller Out Enable):
  - startar man före Punch In börjar inspelningen vid Punch In;
  - startar man mitt i loopen väntar inspelningen till nästa varv;
  - ett varv spelas in, sedan bara uppspelning (en tagning).
- **Inspelning med Punch av:** varje varv ska skriva över det förra i takt
  med spelhuvudet. **Inte byggt:** filen skrivs rakt fram på M4 och måste
  spolas tillbaka vid hoppet. Nästa spårningssteg. Tills dess spelar
  inspelningen in allt, som stock.
- Tidigare L2 (LOOP-kolumn med egna Från/Till, commit `fb1f658`) är ersatt.

## Läge

Byggt och emulatortestat (`tests/test_loop.py`, `tests/test_loop_edit.py`),
ingen hårdvarutest. Filer:
- `src/loop_params.h`: id, M4→M7-raden, uppslag av transportsetet.
- `src/loop_m7.c` + `src/loop7.ld` (0x0809A000, 0x800 byte): hopp och punch.
- `src/loop_m4.h` (i `pc_m4.c`): definition, standardvärde, synk till M7.
- `src/loop_edit_m4.c` + `src/loop4.ld` (0x0809A800): LOOP-knappen.

## Parameter

| id | nyckel (projekt-XML) | värde |
|---|---|---|
| 0x17d | `transloopen` | 0/1 |

Ledig i stock och Cobalt. Definieras på M4 (`loop_defs`) och läggs sist i
transportsetet (typ 8) av `loop_set_defaults`, kedjad på stockens sista
standardvärde (Clk Out R, 0x081209ce). Sparas och läses av stockens kod.
`loop_sync` i PC-mappens huvudloop skriver den till backup-SRAM 0x38800ee0.

## M7: hoppet

- Stockens transportsteg per block (0x08058230, anropas vid 0x08051ec4 innan
  noderna) går via `loop_step`. Spelar transporten, är Loop On och
  Punch In < Punch Out (T+0x168 / T+0x170, ticks, satta av nodens id
  0x184/0x185) och har blocket passerat Punch Out, flyttas positionen med
  stockens seek (0x08058718), samma hopp som en touch på tidslinjen.
  Tickarna förbi slutet följer med.
- Seek ignorerar ett mål lika med förra (`T+0x158`) under uppspelning:
  målet nollställs före hoppet.
- Bara ett slut som passeras i blocket loopar (fönster 16 ticks): står
  markören efter Punch Out spelar den vidare.
- Precision: hoppet sker på blockgräns. Vid 120 BPM är ett takt-varv exakt
  3000 block; vid 127 BPM 2835 mot 2834,65.

## M7: inspelning med Punch

Stock (spårat):
- `T+0x179/0x17a` Punch In/Out Enable (id 0x187/0x188), `T+0x17b` = någon av
  dem.
- Vid start (0x080585fc med inräkning, 0x080589f0) räknas sampel till Punch
  In (`T+0x180`) och Punch Out (`T+0x184`); steget räknar ner dem varje block
  under inspelning (`T+0x143/0x144`).
- Inspelarna frågar grinden 0x08058868 varje block (4 anrop): inget före
  Punch In, inget efter Punch Out.
- Räknarna följer spelad tid, inte position: efter ett hopp tickar de
  vidare, så det blir en tagning och sedan uppspelning.

Loopen lägger till (bara med Loop On och Punch på):
- `loop_start` (efter stockens lagring av `T+0x184` i båda starterna):
  startat mitt i fönstret parkeras båda räknarna (LOOP_WAIT) och sätts vid
  nästa hopp, så inspelningen börjar på Punch In nästa varv.
- Vid hoppet avslutas en pågående tagning: den blir exakt det varv som
  spelades (varvet är hela block; Punch Outs räknare kan annars hamna några
  sampel in i nästa varv).
- `loop_gate`: båda punkterna gäller även om bara den ena Enable är på.
- Loop Off: allt är stock (testat mot stock-avbildningen).

## EDIT (M4)

```
 PLAY FROM    PUNCH IN     PUNCH OUT
 [  9:1   ]  [  17:1   ]  [  25:1   ]
 [        ]  [ Enable  ]  [ Enable  ]
 [ Enable ]  [         LOOP          ]
```

- Stockens tre kolumner behåller bredd och texter. PUNCH IN/OUT:s Enable
  får övre halvan av sin plats; LOOP tar nedre halvan över båda.
- LOOP lyser när Loop är på; ett tryck växlar och markerar projektet som
  ändrat (`session+0x73a1`).
- Vyn byggs av 0x08130bbc in i UI-roten (+0x126000, 0x4538 byte, ingen plats
  kvar): knappen (160 byte, 0x08138154) allokeras en gång ur den permanenta
  arenan (0x08103129) när vyn byggs (anropet vid 0x08134a98). Layouten
  0x08130e24 (anrop vid 0x08130f20) och sedan delas Enable-platsen.
- Vtabellen 0x0814b9cc: plats 12 (knappar) och 13 (uppdatering 107/108/212)
  går via loop-knappen. Knapp-id 0x178.
- Emulatortestet ritar vyn med stockens ritkod (`tests/loop-edit-preview.png`,
  ignoreras av git). Rubrikerna (6 px-typsnittet) ritas inte av testriggen.

## Öppet

1. **Överskrivning per varv utan Punch:** spåra M4:s WAV-skrivare
   (inspelningsström till SD) och hur den kan spola tillbaka vid hoppet.
2. **Glapp:** provas först med stock: rör tidslinjen under uppspelning.
3. **Växla till play efter tagningen:** nu slutar inspelningen skriva men
   transporten står kvar i inspelningsläge (som stockens Punch Out). Att
   byta till play kräver M4-sidan.
4. Extern klocka (`T+0x2c68` ≠ 0) är inte provad.

## Teststeg på maskinen (`~/bluebox/steg/2-duck-loop`)

1. Stock-firmware: rör tidslinjen under uppspelning. Glapp eller inte?
2. Sätt Punch In/Out, tryck LOOP: loopen spelar mellan dem, rätt ljud efter
   hoppet, takten håller över många varv, CPU-mätaren.
3. Punch Enable på, spela in från före Punch In: ett varv spelas in, sedan
   uppspelning. Samma, startat mitt i loopen: väntar ett varv.
4. Loop av: Punch fungerar som förut. LOOP finns kvar efter spara/ladda om.
