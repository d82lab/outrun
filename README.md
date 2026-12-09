# .D82 SUNSET RUN

**English** · [Magyar](#magyar)

A colorful, OutRun-style pseudo-3D racing game for the **M5Stack Cardputer** and **Cardputer ADV** (ESP32-S3, 240×135).

## Features
- **Reach the GOAL in 5 stages** before time runs out
- **Route choice** before every checkpoint: LEFT = EASY, RIGHT = HARD (bad weather, slippery road, more traffic – but 1.5× points and more bonus time)
- **Weather:** rain with lightning, snow, fog, sandstorm
- **Power-ups:** coin (points), clock (+5 s), NITRO (turbo), SHIELD (smash through traffic)
- **Spin-outs** on high-speed crashes, points for overtaking
- Results at the goal: time, passes, coins, rank (S/A/B/C), saved high score and best time
- Easy to play: **auto-gas** is ON by default – you only need to steer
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

- **5 szakaszon át érj célba**, mielőtt lejár az idő
- **Útválasztás** minden kapu előtt: BALRA = KÖNNYŰ, JOBBRA = NEHÉZ út (rossz idő, csúszós út, több forgalom – de 1,5× pont és több plusz idő)
- **Időjárás:** eső villámlással, hó, köd, homokvihar
- **Power-upok:** érme (pont), óra (+5 mp), NITRO (turbó), PAJZS (átgázolsz a forgalmon)
- **Kipörgés** nagy sebességű ütközésnél, pont az előzésekért
- A célban: idő, előzések, érmék, rang (S/A/B/C), mentett rekord és legjobb idő
- Könnyű irányítás: alapból **automata gáz**, elég kormányozni
- Angol és magyar nyelv (`L` gomb)

**Irányítás:** `Z` `/` kormány · `;` gáz · `.` fék · `G` automata gáz · `M` hang · `P` szünet · `R` kép forgatása 180° · `L` nyelv · `ENTER` start · `` ` `` menü

**Telepítés:** a kész `.bin` fájlok a **Releases → firmware** oldalon vannak. A `FULL_0x0.bin` az M5Burnerhez / flasherhez (0x0 cím), az `APP.bin` SD-kártyás launcherhez (pl. M5Launcher).

---
© 2026 Dudik László · [d82lab.hu](https://d82lab.hu) · Free, non-commercial project / Ingyenes, nem üzleti célú alkotás.
