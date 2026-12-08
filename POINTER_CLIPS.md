# Pekarklipp

Klipp är vanliga stock-tagningar (assets) med två extra fält. Inga WAV-filer
skrivs vid redigering; EXPORT (senare) skriver en projektkopia med riktiga
filer. Design: `EDIT_PAGE.md` ("klipp som pekare") och samtalet om B-sidan.

## Steg 1: klippfälten (klart i emulatorn)

| Fält | Id | assets.xml | Betyder |
|---|---|---|---|
| Start i filen | 0x86 | `trackofs` | var i filen tagningen börjar spela, ticks (0 = början, som stock) |
| Loop | 0x87 | `trackloop` | bit 0–29: loop-längd i ticks (0 = spelar igenom); bit 30: pekarklipp (egen färg) |

- **Plats:** stock återställer alla 1024 tagningar med plats för 68 fält när
  ett projekt laddas (`0x08122ea0` → `0x081202b8` typ 6), och fyller i
  standardvärdena *innan* `assets.xml` läses. Vi grenar stockens
  standardvärden (`0x081209d4`) till `clip_take_defaults`, som lägger till
  de två fälten. Stocks egen kod sparar och läser dem då.
- **Fil:** varje tagning har sitt eget filnamn (`+16` i tagningen). Ett klipp
  är en tagning med samma filnamn som originalet. Inget källfält behövs.
- **Spellistan** (`clip_list`, via resolver-kroken i `0x08124030`): när ett
  spår har en tagning med start i filen, loop eller delad fil byggs listan
  från tagningarna: varje tagning från sin start i filen, varv för varv vid
  loop, prioritet = tagningsnummer som i stock.
- **Strömmar:** stock har 64 strömmar för hela projektet, en per tagning på
  ett spår (`0x08124004`). Klipp ur samma fil på samma spår delar ström:
  segmenten pekar på filens första tagning på spåret, och de andras
  lane-poster tas bort innan stock öppnar strömmar för dem. Play ändras inte.
- **Utan klippfält** är allt som i stock (testat).

**Att prova på maskinen:** hopp inom samma ström vid klippkanter och varv
(övertoningen 5 ms och om SD-läsningen hinner med). Fungerar det inte kan
klippen få två växelvisa strömmar per fil.

Test: `tests/test_clip_fields.py`. Kod: `src/clip_m4.c` (avsnittet
"clip fields"), `src/clip_params.h`, krok i `tools/make_release.py`.

## Steg 2: CUT, COPY, PASTE, UNDO på tagningarna (klart i emulatorn)

Ersätter ändringslistan i `edits.bin` (borttagen). Valt spår, IN–OUT,
transporten stoppad.

- **COPY** sparar det som *hörs* på spåret mellan IN och OUT som bitar av
  filer (filnamn, start i filen, längd). Varv av ett loopat klipp som börjar
  på ett varv blir en loopad bit.
- **CUT** gör COPY och tar sedan bort IN–OUT ur alla tagningar med Play på
  spåret. **En inspelad tagning ändras aldrig** (steg 6): den stängs av
  (Play av) och ett pekarklipp med hela tagningen tar dess plats, och det är
  klippet som klipps. Ligger tagningen helt inne i området stängs den bara
  av. Slår man på originalet igen hörs det i hålen (klippen ligger med samma
  tagningsnummer ovanpå och spelar samma ljud där de finns). För klipp:
  - klipp över hela området: slutet blir IN, och resten efter OUT blir ett
    nytt klipp av samma fil, med samma tagningsnummer så att det ligger kvar
    på samma lager;
  - bara slutet eller början inne i området: tagningen kortas (början flyttas
    med start i filen, så ljudet ligger kvar på sin plats);
  - hela tagningen inne i området: den tas bort ur listan med stockens egen
    funktion (`0x08126194`, stänger strömmen, filen ligger kvar);
  - i ett loopat klipp: resten av ett varv blir en egen bit, sedan hela varv.
- **PASTE** lägger varje bit som en ny tagning vid markören, med nästa
  tagningsnummer (överst), pekarflagga och rätt start i filen. CUT + PASTE
  flyttar.
- **UNDO** återställer tagningarna som den senaste ändringen rörde (namn och
  fält), och tar bort de som den skapade. Upp till 256 ändrade tagningar
  bakåt, bara i RAM: historiken och klippbordet töms när ett annat projekt
  laddas.
- Efter varje ändring byggs spåren om, projektet markeras som ändrat och
  stock sparar `assets.xml` (`0x08123454`), precis som efter en inspelning.
- Nya tagningar tas från stocks lediga platser (tomt filnamn,
  `0x08123218`), högst 1024 per projekt.

Test: `tests/test_clip.py` (22 kontroller).

## Steg 3: B-sidans lista (klart i emulatorn)

Stockens Edit Configuration-lista (`0x081293ac`) har tre kolumner: spårnamn
(på spårets första rad), tagningens namn och ACTIVE. Fyra krokar:

- **Ordning** (`b_takes`, efter `0x08121f4c`): spårets tagningar grupperas
  per fil, i den ordning filerna först dyker upp, och sorteras efter start
  inom filen. Ett klipp hamnar alltså direkt under sitt original.
- **Namn** (`b_name`, efter `0x081233b0`): pekarklipp dras in två steg; efter
  namnet står var tagningen spelar, `9:1-13:1`, och `x4` för ett loopat
  klipp (antal varv).
- **Färg** (`b_color`, i stället för `0x0813f950`): pekarklipp i färg 23
  (turkos), tagningar som stock (20). Under uppspelning blir det som *hörs*
  vitt (15).
- **Highlight** (`clip_tick`, från huvudloopen i `pc_m4.c`): när B-sidan
  visas kollas tio gånger i sekunden vilken tagning som hörs på varje spår.
  När något ändras sätts stockens flagga för att bygga om listan
  (`view+0x1a30`), och den ritas med de nya färgerna.

**Att prova på maskinen:** att namn + position får plats i kolumnen (annars
kortar stock texten), att färgerna syns bra, och att listan inte hoppar
eller tappar markeringen när den byggs om under uppspelning.

Test: `tests/test_bpage.py` (9 kontroller, stockens listbygge körs).

## Steg 4: rattarna på vald tagning i B-listan (klart i emulatorn)

Stock låter alla fyra rattar flytta markeringen i listan (händelse 50); den
valda tagningen finns i `view+0x1a2c`. Med en tagning vald och transporten
stoppad (`b_notify`, i stället för stockens `0x08129a08`):

| Ratt | Gör |
|---|---|
| 0 | väljer rad, som i stock |
| 1 | **REP**: varv +/−. En tagning som inte loopar börjar loopa hela sin längd (2 varv vid första steget åt höger); minst 1 varv |
| 2 | flyttar tagningen, med samma längd, i SNAP-steg |
| 3 | flyttar slutet i SNAP-steg |

SNAP är EDIT-sidans (Off = 1/64). Vridningar på samma ratt och tagning
inom 1,5 s blir ett UNDO-steg (UNDO på EDIT sida 2). Efter varje vridning
byggs spåret om, `assets.xml` sparas och listan visar de nya värdena.
Under uppspelning gör rattarna som i stock.

**Ändrat mot designen:** ratt 0 behöll stockens radval (annars går det inte
att bläddra i listan med ratt), så *start* har ingen egen ratt. Början
kortas med SEL + IN/OUT + CUT på EDIT. DUP är inte byggd än: samma sak går
med SEL, COPY och PASTE på EDIT.

Test: `tests/test_bpage.py` (17 kontroller).

## Steg 5: skydd vid radering (klart i emulatorn)

Stock raderar en ljudfil på ett enda ställe: **Del** på B-sidan
(`0x08126378`, som anropar `0x0810a5d8` för filen och sedan tar bort
tagningen). Raderingen går först hit (`clip_delete`): om någon annan
tagning, på vilket spår som helst och med Play på eller av, har samma
filnamn, ligger filen kvar och bara den valda raden försvinner. Annars
raderas filen som i stock.

**Inte ändrat:** filbläddrarens "Del unused WAVs?". Den jämför troligen mot
projektets tagningar, och klippen står där med sitt filnamn, så deras filer
räknas som använda. Det bör kontrolleras på maskinen innan den används på
ett projekt med klipp.

Test: `tests/test_bpage.py` (19 kontroller).

## Steg 6: originalet ligger kvar (klart i emulatorn)

En edit ändrar aldrig en inspelad tagning, bara pekarklipp (`to_clip`):

- **CUT** mitt i en tagning: originalet stängs av och två nya klipp gör
  delarna före och efter. Över en hel tagning: originalet stängs bara av.
- **Rattarna på B-sidan** på en inspelad tagning: originalet stängs av, ett
  klipp med hela tagningen skapas och väljs, och det är klippet som ändras.
- I listan blir originalet gruppens huvudrad (utan ACTIVE) med klippen
  indragna under. Att slå på det igen fungerar som en ångra som sparas med
  projektet.
- UNDO återställer originalet (Play på) och tar bort klippen.

Test: `tests/test_clip.py` (23), `tests/test_bpage.py` (19).

## Steg 7: Sort på B-sidan (klart i emulatorn)

B-sidans **File**-meny (stock: Add, Remove, Rename, Delete, byggd med
`0x0813dd90`) får ett femte val, **Sort** (händelse 0x12b, `b_menu` på
anropet för Delete vid `0x08129c66`). Valet når B-vyns händelsehanterare
(vtable `0x0814b540`, stock `0x08129790`) via `b_event`, som växlar:

- **Take** (standard): klipp grupperade under sin fil, sorterade efter start.
- **Time**: en platt lista per spår efter start, utan indrag; vid samma
  start står den nyaste (den som hörs) först.

Inställningen sparas med projektet (transportinställning 0x18a,
`transsort`). Menyn stängs och listan byggs om som efter stockens val.
Menytexten är alltid "Sort"; listan visar vilket läge som gäller.

Test: `tests/test_bpage.py` (26).

## Steg 8: Delete behåller ett original som klipp spelar (klart i emulatorn)

Delete på B-sidan (anropet vid `0x081299da` till stockens `0x08126378`) går
först till `clip_del`: är raden en inspelad tagning och spelar något
pekarklipp samma fil, stängs den bara av (Play av, spåret byggs om,
`assets.xml` sparas). Raden och filen ligger kvar som klippens huvudrad.
När inget klipp längre använder filen raderas originalet som i stock.
Annars (klipp, eller original utan klipp) som stock.

Test: `tests/test_bpage.py` (28).

## Strukna eller vilande

- **DUP**: stryks, COPY + PASTE och REP täcker det.
- **FADE**: stryks. Stocks övertoning vid skarvar har fast längd (256 steg,
  cirka 5 ms, rampen i `0x0805cfb0`/`0x0805cfd0` i spelaren `0x08056e34`).
  Längre fades per klipp skulle kräva en egen volymramp i M7-uppspelningen,
  vilket bedömdes som för riskabelt för nyttan.
- **Export**: behövs inte som egen funktion. Stock spelar redan in
  huvudmixen (spår 12, "Main", med alla effekter) och FX1/FX2 (Rec FX WAV).
  En stamexport i ett svep kan byggas på det om det behövs.

## Del unused WAVs (stock, projektmenyn)

Stock har rensningen redan: projektmenyn, "Del unused WAVs?" (`0x0813e51e`,
bekräftelse id 330, `0x08122478` lägger kommando 36 i filkön
`0x30016fd0`). Själva jämförelsen körs i filkön och är inte spårad.
Pekarklipp bär samma filnamn som sin originaltagning, och originalet ligger
kvar (inaktivt) så länge ett klipp spelar filen, så en fil som något klipp
använder står alltid i projektets tagningslista. Ingen egen Clean up i
TOOLS behövs. Prova ändå på en kopia av ett projekt först på maskinen:
spela in, klipp, stäng av originalet, kör rensningen, kontrollera att
klippen spelar.

## Steg 9: start, slut och flytta på rattarna, REP som knappar (klart i emulatorn)

B-sidans rattar på vald tagning (transporten stoppad): 0 väljer rad (stock),
1 **start**, 2 **slut**, 3 **flytta**. Start och slut flyttar kanten,
ljudet ligger still: start läser filen längre in (`trackofs`) och går
aldrig före filens början. På ett loopande klipp går start i hela varv, så
varven ligger kvar på sina platser. En inspelad tagning blir först ett
klipp, som förut.

REP sitter i stockens knapprad (38 px hög, överst): File 0–64, **−**
64–112, **xN** 112–176, **+** 176–224, Learn 224–320 (File och Learn
smalnas av efter stockens layout, händelse 212). xN visar varven på vald
tagning, tomt utan vald tagning. Tryck på samma knapp och tagning är ett
UNDO-steg, liksom vridningar på samma ratt.

Test: `tests/test_bpage.py` (34 kontroller).

## Steg 10: Make WAV

**File → Make WAV** på B-sidan, på ett valt pekarklipp, med transporten
stoppad:

- Biten av filen som klippet spelar (ett varv om klippet loopar) kopieras
  till `<fil>-L<n>.wav` i projektmappen, första lediga n. Stockens
  512-bytes huvud (fmt från källan, JUNK till 504, data vid 512).
- Ticks räknas om till samplingar med projektets tempo (0x85 i setet på
  session+0xe68), som uppspelningen: rate / (bpm · 16).
- Klippet spelar sedan den nya filen från början: vanlig tagning, vanlig
  färg, inget indrag. Ett loopande klipp behåller sina varv (xN).
- UNDO ger tillbaka pekarklippet. Den nya filen ligger kvar tills
  *Del unused WAVs*.
- När inga klipp längre pekar in i en lång inspelning tar Delete bort den
  från kortet, som i stock.

Kod: `src/wav_m4.c` (egen payload `wav4` på 0x0809D000, kopieringen med
stockens FatFs: f_open 0x0811a190, f_read 0x0811a4ac, f_write 0x0811a64c,
f_lseek 0x0811a9dc, f_close 0x0811a86e) och `make_wav` i `src/clip_m4.c`
(menyval 0x1b3, uppdaterar tagningen). M4 har ingen RTOS; huvudloopen kör
gränssnitt och filarbete efter varandra, så anropen krockar inte med
stockens. Test: `tests/test_make_wav.py` (SD-kortet simulerat).

Att prova på maskinen: att filen skrivs och spelar likadant som klippet,
hur lång väntan blir (uppskattat ~1 s per 10 s stereo), att projektet
laddas om med den nya filen, och att Del unused WAVs inte tar den.
