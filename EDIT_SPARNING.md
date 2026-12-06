# Spårning: EDIT-skärmen, positionshopp och markören (stock 1.5.2)

Underlag för markers och loop (`OVERLAMNING.md`). Adresser är körningsadresser
(filoffset 0 = 0x08040000). Ingenting här är patchat än.

## Enheter

Alla positioner är **int64 i ticks, 960 per fjärdedelsnot** (samma som
transportens tick vid `T+0x30` som Cobalt redan läser). EDIT visar takt.slag
med `ticks/960` → `/4 + 1` och `%4 + 1` (0x081232f0, alltid 4/4).
Encodrarna på PLAY FROM / PUNCH stegar hela takter: `n*4*960 + 0.5`
(0x08131072, float 960.0 vid 0x08131208).

## Parametrar (definitionstabellen)

| id | namn | M7: transport T |
|---|---|---|
| 0x182 | `transcursorpos` (Cursor Pos) | **seek**: `0x08058718(T, &pos)` |
| 0x183 | `transplayfrom` | `T+0x160` (int64) |
| 0x184 | `transpunchin` | `T+0x168` |
| 0x185 | `transpunchout` | `T+0x170` |
| 0x186 | `transplayfromen` | `T+0x178` (byte) |
| 0x187 | `transpunchinen` | `T+0x179`; `T+0x17b` = in ∨ out |
| 0x188 | `transpunchouten` | `T+0x17a` |
| 0x17c | (okänt namn) | `T+0x150` (int64) |

## M4: SessionMgr (`PC_SESSION`, 0x300173d0)

- Transportblock vid `session+0x73e0`: cursor, play from, punch in, punch out
  (4 × int64), sedan enable-byte `+0x7400..0x7402`.
- `0x08122418(session, &t)` läser blocket till en lokal struct
  (samma layout: `+0,+8,+16,+24` int64, `+32..+34` enable).
- `0x08125440(session, &t)` skriver blocket: uppdaterar parameterlagret
  (`0x08120264`, `session+0xe48`), skickar varje id till M7 med
  `0x08108784(*(0x3000a894), 24, id, value)` och postar UI-händelse 0x6b.
  **Det är den funktion en marker/loop på M4 ska anropa** för att flytta
  markören exakt som stock.
- Spelhuvudet under uppspelning läses från motorn (`PC_ENGINE`+0x78b0/0x78b8,
  läsare 0x08121fc4; Cobalts `pc_playing` använder det redan).

## M4: EDIT-skärmen

- Byggare 0x08130bbc: tidslinjewidget (0x0812ff14, 400 px bred), tre
  kolumngrupper (0x08130b20), etiketterna PLAY FROM / PUNCH IN / PUNCH OUT
  (0x0813fe4a), värde "00:00" och Enable-knappar (0x0813820c) med
  händelse-id 0x170..0x175.
- Händelsemetod 0x0813041c (vtabellslot 0x0814b9fc): läser transporten,
  - händelse **0x176 = touch på tidslinjen**: `t.cursor = event+12` → `0x08125440`.
    Det är "rör tidslinjen"-hoppet.
  - Enable-växlingar 0x0813055e..0x0813059a.
- Encoder/knappar för Play From, Punch In/Out: 0x08131040..0x081311de
  (avrundning via 0x081300f8).
- Edit Configuration (filer per spår, ACTIVE, "(NO FILES)"): 0x08129664.

## M7: transportnoden

- Process 0x080577fc: läser händelsekön, typ 0x39 med id 0x17c..0x19b går
  via hopptabellen 0x08057870. Transporten `T = *(node+32)`.
- `T+0x30` tick (int64), `T+0x38` spelar, `T+0x13c` tempo (float),
  `T+0x158` mål/vilande cursor (int64), `T+0x2c68` klockläge (0/1/2:
  intern / extern varianter).
- **Seek `0x08058718(T, int64 *pos)`**:
  - stoppad (eller samma mål): sparar bara `T+0x158`;
  - spelar: räknar om tick och tidsbas (0x0804ca10, 0x0804cb18), skriver
    `T+0x30`, `T+0x38=1`, `T+0x14c=0`, `T+0x17c=1` (nystart/relokering, läses
    av metronomen 0x0804ed48), `T+0x158=pos`.
- Start: 0x080584d4. Punch-fönster per block: 0x08058868 (läser `+0x179..0x17b`
  och sample-offseten `+0x180/+0x184`).

## Öppet (nästa spårningssteg)

1. **Glappfritt hopp?** WAV-strömmarna läses på M4 ("not enough streams",
   SessionMgr). Det återstår att se hur strömmen märker en ny `T+0x30`
   (diskontinuitet i motorpositionen) och hur långt den buffrar framåt. Om
   den bara fyller på efter hoppet blir det ett glapp; då kan loopen
   behöva förladda början (egen ström eller ett kort RAM-klipp).
2. Var loopens kontroll ska sitta: billigast i M7-noden efter händelseloopen
   (`T+0x30 >= slut` → seek till start), samma väg som id 0x182. Alternativt
   på M4 via `0x08125440` (enklare, men en UI-tick sent).
3. Projektets XML för transporten (sparas markers på samma sätt?) och
   fillistan per spår (ACTIVE, startposition, lager).
