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

## Kommande steg

2. CUT/COPY/PASTE som pekarklipp, ersätter `edits.bin`; UNDO återställer tagningslistan.
3. B-sidan: position och ×N, pekarfärg, gruppering, highlight, rattar på valt klipp.
4. REP och DUP.
5. Skydd vid radering (Del, Clean up).
6. EXPORT och FADE.
