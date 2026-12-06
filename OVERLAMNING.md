# Överlämning – bluebox Cobalt-mod (Rikard)

Fork: `rikardrapp-art/bluebox-cobalt-riko`, branch `duck` (bygger på Cobalt 1.3, commit 908073b).
Maskin: 1010music bluebox **desktop**, firmware 1.5.2. Teknisk beskrivning av duckingen: `DUCK.md`.

## Bygga och testa (Fedora)

```sh
T=~/tools/arm-gnu-toolchain-13.2.Rel1-x86_64-arm-none-eabi/bin
ARM_CC=$T/arm-none-eabi-gcc ARM_OBJCOPY=$T/arm-none-eabi-objcopy ARM_NM=$T/arm-none-eabi-nm \
  sh build.sh ~/bluebox/BLUEBOX.BIN
python3 tests/run_checks.py ~/bluebox/BLUEBOX.BIN
```

Officiell firmware: `~/bluebox/BLUEBOX.BIN` (committas aldrig). Värdtestet för ducking-DSP:n: `tests/duck_host.c`.

## Läge

- **Ducking på FX1 (delay) och FX2 (reverb):** skriven. Bygget går igenom. Ingen hårdvarutest än.
- **Senaste testkörning** (före commit a8d0108) föll i 8 tester. Alla är åtgärdade i a8d0108 men inte omkörda:
  - `test_delay_ui`, `test_insert_drive`, `test_midi_map`, `test_s9b_midi_map`, `test_scenes`: förväntningarna uppdaterade (47 delay-standardvärden, 285 patchar, duck-id:n i vitlistorna).
  - `test_granular`: allokeringen vägrar nu en gräns bortom SDRAM.
  - `test_exp5_skip`, `test_insert_shared`: instruktionsbudget. En avstängd ducking kostar nu två läsningar per block (flaggor i backup-SRAM, `duck_flags()`). Om de fortfarande faller: jämför siffrorna i felraden och minska overhead i `gate_m7.c` / `delay_m7.c` (`duck_fx1_idle`).
- **Duck-id:n:** FX1 0x1e1–0x1e5 och 0x1f5, FX2 0x1f6, 0x151–0x154 och 0x156. Lediga i stock enligt `tools/duck_free_ids.py`. 0x1f2–0x209 är till största delen upptagna i stock.
- **Regler från testerna:** `cm7.bin` och flera andra hårdvarutestade delar måste vara byte-identiska. Lägg ny kod i egna områden (duck-motorn ligger i 0x0808A100–0x0808C000, `src/duck7.ld`). Det är bara cirka 250 byte ledigt i delay-området (0x080A8000).

## Kvar att kontrollera på hårdvaran

1. Att A på FX1/FX2 öppnar Duck-sidan och att A tar dig tillbaka.
2. Ljudet: Track-, Clock- och MIDI-källor på båda FX, inga klick, CPU-mätaren.
3. Att scenerna sparar och läser tillbaka duck-inställningarna.

## Nästa steg

1. Få alla tester gröna och provkör duckingen på maskinen.
2. Bygg tids- och editfunktionerna enligt designen nedan, i den ordning som står där.

## Design: markers, loop och edit (beslutad med Rikard 2026-12-06)

Allt utgår från stockens **EDIT-skärm**. Den har redan tidslinjen (spår uppifrån och ned, tid åt höger, rosa staplar för aktiva WAV-filer, en markör som flyttas genom att röra tidslinjen), kolumnerna PLAY FROM och PUNCH IN/OUT i takter, samt Edit Configuration (B) med filer per spår och en ACTIVE-kolumn. Rikard spelar **alltid in mot blueboxens klocka**, så alla positioner räknas i takter och slag från projektets BPM.

### Så fungerar stock (enligt manualen)
- Varje inspelning ger en egen WAV-fil per armat spår (till exempel `02-DRUMS-003`). Mixen sparas som `13-Main` och listas inte i EDIT.
- Ett spår kan ha flera AKTIVA filer. Där de överlappar spelas den nyaste och de äldre tystas. En punch-in ger en ny fil ovanpå originalet.
- Punch In/Out finns redan, per hel takt. Play From finns också. Två tryck på STOP går till början.
- Det finns **ingen** A–B-loop, inga markers, ingen spolning och ingen städning av oanvända filer.

### Funktioner, i byggordning
1. **Markers:** 8 per projekt, avrundade till närmaste slag. Sätt en marker vid markören och hoppa till den. En marker ska också kunna sätta Loop-, Punch- och editområdet. Sparas i projektets XML (som Cobalts scener).
2. **Loop (viktigast för Rikard):** en LOOP-kolumn på EDIT (av/på, från takt, till takt). När markören når slutet hoppar den till början med samma positionshopp som stock använder när man rör tidslinjen. Undersök om hoppet blir glappfritt (filströmning från SD). Loop och Punch fungerar tillsammans och ger en ny fil (tagning) per varv.
3. **Copy, Cut, Paste med undo, som nya lager:**
   - Området är från–till (takt eller marker). Spåren är de armade, eller alla om inget är armat.
   - **Copy** läser det som faktiskt hörs i området (det översta aktiva lagret på varje ställe) till ett klippbord, i form av temporära filer på SD-kortet.
   - **Cut** lägger en ny tyst fil över området. Inget dras ihop.
   - **Paste** lägger en ny fil med klippbordet vid markören och flyttar markören till slutet av det inklistrade. Upprepning görs genom att trycka igen. Repeat×N, riktig cut och insert behövs inte.
   - **Undo** inaktiverar och raderar den senaste edit-filen.
   - Befintliga filer skrivs aldrig om. Edits skriver bara områdets längd.
4. **Flatten track:** räknar ut det som hörs till en fil och tar bort de gamla lagren från projektet. **Clean up:** raderar oanvända WAV-filer i projektmappen efter en bekräftelse med antal filer och storlek.
5. **Fade In / Fade Out** över området, som en ny lagerfil (om det går utan krångel).

### Regler
- Edits görs bara när transporten står still. Ljudet tystas medan en edit pågår och en förloppsindikator visas.
- Kontrollera ledigt utrymme innan något skrivs. Spara projektet efter varje edit.
- Mikrofades på 3–5 ms i varje skarv.
- `13-Main` påverkas inte av edits.
- Senare, när funktionerna finns: MIDI-styrning av loop och markers.

### Att spåra i BLUEBOX.BIN
- EDIT-skärmens sida och kolumner (för att lägga till LOOP och edit-raden).
- Hur positionen flyttas när man rör tidslinjen (seek/locate) och var markören ligger.
- Projektets fillista: aktiva filer, deras startpositioner och lagerordning. Hur WAV-filer skapas, skrivs och registreras (utgå från inspelningshooken i `pcm24_m4.h`) och hur projektet sparas.

Arbetssätt: håll varje funktion separat och lätt att backa ur (egna filer och egna commits), och dokumentera i en egen `.md` per funktion.
