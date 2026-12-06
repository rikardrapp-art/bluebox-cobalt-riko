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

## Teststeg på maskinen

1. User Settings visar Auto Disarm (Off). Sätt On; finns kvar efter omstart.
2. Arma två spår, spela in, stoppa: båda avarmas, armknapparna släcks.
3. Off: spåren förblir armade, som stock.
4. Inspelning med Loop och Punch: stoppa efter tagningen, spåren avarmas.
