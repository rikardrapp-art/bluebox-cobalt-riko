# Export Stems (vilande)

TOOLS → **Export Stems**. Spelar låten en gång per spår och spelar in Main
(stockens spår 12, huvudmixen med alla effekter), med bara det spåret
hörbart. Varje stam får sitt eget FX1/FX2-eko inbakat (val b): en stam
låter som spåret i mixen. Ett sista varv spelar in hela mixen som referens.

Med linjära effekter (delay, reverb) blir summan av stammarna mixen. Med
nivå- eller slumpberoende effekter (Tape, Ducked, Granulr, Spectral,
FX-duckingen) låter varje stam rätt men summan avviker något, och
modulering hamnar inte i samma fas mellan varven.

## Stock (spårat)

- Parametrar per kanal: Mute `0x160 chmute`, Solo `0x161 chsolo`,
  FX1/FX2 send `0xda fx1send` / `0xdb fx2send`, sendläge (Pre/Post)
  `0x170 fx1mixtype` / `0x171 fx2mixtype`. Sätts med `0x08124b44`
  (samma väg som Auto Disarm), som skickar till M7.
- M7 tar emot dem i kanalnoden (beskrivare runt `0x0805372a`); hur Solo
  påverkar andra kanalers sends är inte spårat. Därför används inte Solo:
  under ett varv får alla andra spår Mute på **och** sina sends satta till
  0, så att inget läcker till FX oavsett hur Mute och Pre-fader-sends
  samverkar. Värdena sparas och återställs efteråt.
- Inspelning: start `0x08123694(session, &pos)` sätter `0x73d7`/`0x73d9`
  och skapar tagningar för armade kanaler (`0x08123218`); stopp
  `0x08125fe8`. Main är kanal 12 (filnamnet får "Main", `0x081233b0`).
- Spelposition: `*(0x3000a894)+0x78b0` (ticks).

## Flöde (plan)

1. Kräver stoppad transport. Låtens slut = senaste slut bland aktiva
   tagningar på spår 0–11.
2. Spara arm, mute och sends för alla kanaler. Avarma allt, arma Main.
3. För varje spår med aktiva tagningar: mute av på spåret, mute på och
   sends 0 på de andra; markören till 1:1; starta inspelning + uppspelning;
   vid låtens slut stoppa. Den nya Main-tagningen stängs av (annars spelar
   den med i nästa varv) och får ett namn efter spåret (stockens Rename,
   B-sidans händelse 0x129, inte spårad).
4. Sista varvet: inget mutat, hela mixen.
5. Återställ allt.

Avbryts med Stop: det pågående varvet kastas och allt återställs.

## Öppet innan bygge

- Programmatisk start av inspelning + uppspelning (vägen från REC-knappen).
- Rename av tagningens fil (namn per stam), eller en egen mapp.
- Att Main faktiskt spelar in huvudmixen efter master-effekterna (provas på
  maskinen med stock först: arma Main, spela in).

## Vilande: Main spelar inte in uppspelningen

Manualen: "These WAV files will not be recorded in the Main Mix." Main-
inspelningen tar bara ingångarna genom mixern. Spårat på M7 (de fyra
anropen av punch-grinden `0x08058868`):

- spårspelaren (`0x08057208`, vtable `0x0806b5a4`): spelar WAV och spelar
  in spårets ingång;
- inspelarnod typ 66 (`0x08055958`, vtable `0x0806b470`): spelar in de tolv
  ingångsbuffertarna (grafbuffert 0–11, `0x0805331c`);
- mixernod typ 46 (`0x0804fbac`, konstruktor `0x0804f674`, 12 kanalremsor à
  304 byte): varje remsa (`0x0804f774`) spelar in före/efter fader.

Ingen tar en summa där uppspelningen ingår, och var Main tas är inte hittat
(grafen byggs ur data). Troligen läggs uppspelningen till efter den punkten:
att få ut den kräver en egen kopia av slutmixen till inspelaren i M7:s
heta väg. Skjuts upp. Under tiden: USB Send = MAIN och inspelning i en DAW.

### Andra försöket (2026-12-07)

Letade efter Main-inspelaren via skrivningen till kortet ("sink"-objekt,
vtable-anrop `blx` efter punch-grinden):

- mixernodens remsor skriver till sinken `[mixer+0xe60]` med id `[remsa+4]`,
  grindat av `[mixer+0xe65]` och remsans arm `[remsa+9]`; ljudet är remsans
  egen buffert (före/efter fader);
- inspelarnod 66 läser grafbuffert 0..`[nod+88]`; kanal 12-parametrarna
  `0x113` (antal) och `0x18b` (`[nod+84]`, stänger av inspelningen) går hit.

Ingen av dem läser huvudutgången. Varje nod har sin utbuffert i `[nod+30]`
och grafen (vilken nod läser vilken buffert) byggs ur data som inte är
hittad. Utan den går det inte att avgöra om Main kan pekas om till
huvudutgången. Fortfarande vilande.

## Reserv: USB-export med datorapp ("Bluebox Stem Export")

Om Main inte kan pekas om: exporten går i realtid över USB-ljud (USB Send =
MAIN, 2 kanaler 24 bit 48 kHz) och en app på datorn klipper upp den.

- Bluebox spelar stammarna en i taget (varje spår solo med sina effekter
  och sitt FX-eko), sist hela mixen, från takt 1 till låtens slut.
- Styrning och märkning över USB-MIDI med SysEx (Cobalt hanterar redan
  SysEx i `pc_m4.c`): handskakning, "start stam N <namn>" och "slut" med
  samplenoggrann position. Appen klipper på märkena, inte på tystnad, så
  tysta partier i en stam och tysta stammar blir rätt. 10 s tystnad mellan
  varven behövs då inte, men kan vara kvar som marginal.
- Appen: ansluter, visar projekt och spår, man väljer stammar, Main och
  hela låten eller IN–OUT, klickar Import; ut kommer färdiga WAV-filer med
  spårnamn, alla lika långa och i fas.
- Att välja projekt från datorn kräver att bluebox kan ladda projekt på
  begäran via SysEx; görs först sist, i början väljs projektet på bluebox.
- Okänt: att USB-ljud och USB-MIDI fungerar samtidigt, och latensen mellan
  dem (kalibreras med en klick i början av varje varv).
