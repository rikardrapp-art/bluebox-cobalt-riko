# Auto Disarm

TOOLS → **User Settings** → **Auto Disarm** (`Off` som standard, `On`).
Med `On` avarmas alla armade spår när en inspelning stoppas, så att nästa
tryck på Play inte spelar in igen. Inställningen är global (settings.tml,
nyckel `autodisarm`), inte per projekt.

## Läge

Byggt och emulatortestat (`tests/test_disarm.py`, 9 kontroller), ingen
hårdvarutest. Filer:
- `src/disarm_params.h`: id 0x157 (ledigt i stock och Cobalt, utanför
  transportens id 0x17c–0x19b).
- `src/disarm_m4.c` + `src/disarm4.ld` (0x0809B800, 0x800 byte; loop-knappens
  gap 0x0809A800 krympt till 0x1000).
- `src/pc_m4.c`: definition, standardvärde, rad på User Settings, dold i
  Tools-listan.

## Stock (spårat)

- Arm är kanalparametern `0x162 chrecenable` (spår 0–11 i
  `session+0xc08+ch*48`, ingångar 12–14 i `session+0xe78+(ch-12)*16`).
- Parametersättaren `0x08124b44(session, &kanal, id, värde, 0)` (samma väg
  som ett tryck på arm): sparar värdet, skickar det till M7 och uppdaterar
  skärmarna. Den vägrar ändra arm medan inspelning pågår
  (`session+0x73d7`).
- `0x08126160(session, spelar)` är transportens play/stop. När uppspelningen
  stoppas under inspelning anropar den inspelningsstoppet `0x08125fe8` (vid
  0x08126188), som stänger filerna och nollar inspelningsflaggan.
- Ett andra stopp, `0x08122cf8`, är ett avbrott (projektladdning,
  SD-fel). Det rörs inte.

## Patch

Anropet vid 0x08126188 går till `disarm_rec_stop`: först stockens stopp,
sedan, med Auto Disarm `On`, sätts varje armad kanal till 0 genom
sättaren.

## Punch-tagning klar: inspelning av, uppspelning fortsätter

Med Punch på (In eller Out Enable) slutar M7 skriva vid Punch Out, eller vid
loopens hopp efter ett varv, men stock står kvar i inspelningsläge tills
man trycker Stop. `disarm_tick` (från M4:s huvudloop i `pc_m4.c`) läser
M7-transportens räknare (T = motorn + 0x7880, motorn i `*0x3000a894`; samma
minne som spelpositionen M4 redan läser vid T+0x30): när båda räknarna
till Punch In (T+0x180) och Punch Out (T+0x184) är ≤ 0 under inspelning och
uppspelning är tagningen klar. Då körs stockens inspelningsstopp
(`0x08125fe8`) medan transporten spelar vidare, och sedan Auto Disarm om
den är On. Stockens stopp sätter tagningens slut till spelpositionen; en
klar tagning slutar alltid vid Punch Out, så slutet sätts dit och spåret
byggs om.

- En tagning som väntar på nästa varv (loopen, startad mitt i fönstret)
  har räknarna parkerade långt fram och påverkas inte.
- Punch av: som stock, inspelningen pågår tills Stop.
- **Att prova på maskinen:** att T-adressen stämmer (räknarna läses rätt),
  att inspelningsstoppet under uppspelning inte stoppar transporten eller
  ger ett hack, och att tagningen får rätt längd.

## Teststeg på maskinen

1. User Settings visar Auto Disarm (Off). Sätt On; finns kvar efter omstart.
2. Arma två spår, spela in, stoppa: båda avarmas, armknapparna släcks.
3. Off: spåren förblir armade, som stock.
4. Punch på, spela in från före Punch In: vid Punch Out släcks
   inspelningen och låten spelar vidare; med Auto Disarm On avarmas spåren
   där. Tagningen går från Punch In till Punch Out.
5. Loop + Punch: efter ett varv släcks inspelningen, loopen spelar vidare.
