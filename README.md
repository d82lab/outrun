# .D82 SUNSET RUN

**English** · [Magyar](#magyar)

A colorful, OutRun-style pseudo-3D racing game for the **M5Stack Cardputer** and **Cardputer ADV** (ESP32-S3, 240×135).

## Features
- Easy to play: **auto-gas** is ON by default – you only need to steer
- 5 stages that change at every CHECKPOINT gate: sunny beach, sunset, desert, neon city, snowy peaks
- Countdown timer with time bonus at checkpoints, traffic, crashes, off-road slowdown
- Engine sound and effects, saved high score
- English and Hungarian language (press `L`)

## Controls
| Key | Action |
|---|---|
| `Z` (or `,` / `A`) | steer left |
| `/` / `D` | steer right |
| `;` / `W` | gas |
| `.` / `S` | brake |
| `G` | auto-gas on/off |
| `M` | sound on/off |
| `P` | pause |
| `R` | rotate screen 180° |
| `L` | language: English / Magyar |
| `ENTER` / G0 button | start |
| `` ` `` (ESC) | back to menu |

## Install
Ready-made firmware is built automatically on every update – see **Releases → firmware**:
- `D82_Sunset_Run_Cardputer_FULL_0x0.bin` – full firmware, write to address **0x0** (M5Burner, web flasher, esptool)
- `D82_Sunset_Run_Cardputer_APP.bin` – app only, for SD-card launchers (e.g. M5Launcher)

Build it yourself (Arduino IDE): install the **M5Stack** board package and the **M5Cardputer** library, open `D82_Sunset_Run/D82_Sunset_Run.ino`, select board **M5Cardputer**, upload.

---

<a name="magyar"></a>
## Magyar

Színes, OutRun-hangulatú pszeudo-3D autós játék **M5Stack Cardputer**-re és **Cardputer ADV**-re.

- Könnyű irányítás: alapból **automata gáz**, elég kormányozni
- 5 pálya-téma, a CHECKPOINT kapuknál váltanak: napfényes part, naplemente, sivatag, neon város, havas hegyek
- Visszaszámláló idő, kapuknál plusz idő, forgalom, ütközés, letérés az útról
- Motorhang és effektek, mentett legjobb pontszám
- Angol és magyar nyelv (`L` gomb)

**Irányítás:** `Z` `/` kormány · `;` gáz · `.` fék · `G` automata gáz · `M` hang · `P` szünet · `R` kép forgatása 180° · `L` nyelv · `ENTER` start · `` ` `` menü

**Telepítés:** a kész `.bin` fájlok a **Releases → firmware** oldalon vannak. A `FULL_0x0.bin` az M5Burnerhez / flasherhez (0x0 cím), az `APP.bin` SD-kártyás launcherhez (pl. M5Launcher).

---
© 2026 Dudik László · [d82lab.hu](https://d82lab.hu) · Free, non-commercial project / Ingyenes, nem üzleti célú alkotás.
