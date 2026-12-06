# FX return ducking: implementation notes

Branch `duck`. Self-contained so it can be reverted as one commit.

## Files

| File | Role |
|---|---|
| `src/duck_params.h` | Parameter ids (FX1 0x1e1..0x1e5, 0x1f5; FX2 0x1f6, 0x151..0x154, 0x156), source list, ranges, defaults |
| `src/duck.h` | DSP: envelope (linear attack, hold, exponential release), gain ramp per block. No hardware access |
| `src/duck_m7.h` | M7 glue shared by the payloads: state layout, backup-SRAM link, key / MIDI helpers |
| `src/duck_engine_m7.c` | Engine called by the delay payload: settings, allocation, FX1 duck, FX2 proxy node. Own M7 payload (`src/duck7.ld`, 0x0808A100) |
| `tools/duck_free_ids.py` | Lists parameter ids free in stock and Cobalt |
| `tests/duck_host.c` | Host test of the DSP (run by `tests/run_checks.py`) |

## Hooks (no new patch points)

All inside functions Cobalt already owns:

- `dly_process` (delay7): FX1 duck events; `duck_fx1` before the node calls its next node (both the plain Delay path and the full path).
- `delay_reverb_process` (delay7): `duck_reverb` reads FX2 duck events and, while FX2 ducks, links a proxy node in the reverb's `obj+8` so the reverb's bus is ducked after the reverb (stock styles and Gazer), as the DJ EQ does on tracks.
- `dly_construct` (delay7): `duck_allocate`, one SDRAM block from the stock bump allocator.
- `gate_process` (gate7): measures a key track's peak (the Gate's scan).
- `synth_midi_dispatch` (synth7): counts note-ons per channel.
- `learn_m7.h`: MIDI learn ranges for the twelve ids.

M4: `pc_m4.c` (definitions, Duck pages as edit-page cells 0x1d / 0x1e, A on FX pages 14..17), `sat_m4.h` (FX1 / FX2 defaults), `delay_m4.h` (duck ids kept off the FX knob panels).

## Idle cost

- `duck_flags()` is one halfword load from the backup-SRAM link, without a
  magic check. Each flag only gates a call that validates the link and the
  bank itself (`duck_peak`, `duck_fx1`), so stale bits after a cold boot cost
  at most a scan, never wrong audio; `duck_allocate` clears them.
- The gate node reads the key bit at an offset (0xa68) from the gate-bank
  pointer it already holds (`ng_duck_key`), after the Gate/metering tests:
  four instructions per track and block when the Gate is off.
- `test_insert_shared` (real stereo, CLIP 35 %): 3429 instructions against a
  limit of 3430 (I4 3331 × 1.03). Little headroom: any new work in
  `gate_process` must be paid for elsewhere.

## Cost against the stock track duck (tools/duck_cost.py)

Executed instructions per 32-frame block under Unicorn, same settings
(Track 1 key, Depth 80 % = -14 dB dip in both):

| | Cobalt duck | stock duck node (0x0804dc80) |
|---|---|---|
| Off / Bypass | 5 + 4 per track in the gate node | 53 per node |
| Active, Track key, Gate off on the key | 569 + 482 (gate scan) = 1051 | 914 |

A block is ~320k cycles at 480 MHz, so either is about 0.3 % CPU per FX;
the difference is ~0.04 %. Stock is a little cheaper while ducking (it scans
the key itself), Cobalt while idle. Clock and MIDI sources not measured.

## Memory

- Backup SRAM line 0xe60..0xe7f (M7 only): link + a copy of the twelve settings, so a cleared SDRAM block is set up again.
- SDRAM: `struct duck_bank`, about 250 bytes.
- Flash: engine in its own cave 0x0808A100..0x0808C000 (zero in stock), about 3 KB; delay7 and gate7 grow by about 30 and 330 bytes (clang estimate). The cm7 payload is untouched (tests pin it).

## To check on the official image / hardware

1. `tests/run_checks.py`: duck ids free in stock (new check in `test_saturation.py`), defaults, cave sizes.
2. A on FX1 / FX2 opens the Duck page and A returns (stock may already use A there; then the page needs another way in).
3. Scenes capacity (`SC_MAX` 768) still holds all items with the twelve new ones.
4. Sound: Track, Clock and MIDI sources on both FX; no clicks; CPU meter.
