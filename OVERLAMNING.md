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

1. Få alla tester gröna och provkör på maskinen.
2. **Markers:** att spara transportpositionen är enkelt (tick 960/fjärdedel, se `clock_m7.h`). Att hoppa till en position kräver att stockens locate/seek-funktion spåras i BLUEBOX.BIN.
3. **Grov edit** (copy/cut/paste/repeat i takter): spåra filhanteringen (WAV på SD) från inspelningshooken i `pcm24_m4.h`. Börja med destruktiv copy/paste och repeat med undo, och ta cut/insert sist.

Arbetssätt: håll varje funktion separat och lätt att backa ur (egna filer och egna commits), och dokumentera i en egen `.md` per funktion.
