# Export Stems (planerad, inte byggd)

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
