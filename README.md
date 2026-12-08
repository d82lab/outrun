# .D82 SUNSET RUN

OutRun-hangulatú, színes pszeudo-3D autós játék **M5Stack Cardputer**-re (ESP32-S3, 240×135).

## Jellemzők
- Könnyű irányítás: alapból **automata gáz**, elég kormányozni
- 5 pálya-téma, CHECKPOINT kapuknál váltanak: napfényes part, naplemente, sivatag, neon város, havas hegyek
- Visszaszámláló idő, kapuknál plusz idő, forgalom, ütközés, letérés az útról
- Motorhang és effektek, mentett legjobb pontszám (HI-SCORE)

## Irányítás
| Gomb | Funkció |
|---|---|
| `,` / `A` | balra |
| `/` / `D` | jobbra |
| `;` / `W` | gáz |
| `.` / `S` | fék |
| `G` | automata gáz be/ki |
| `M` | hang be/ki |
| `P` | szünet |
| `ENTER` / G0 gomb | start |
| `` ` `` (ESC) | vissza a menübe |

## Telepítés (Arduino IDE)
1. Alaplap-kezelőben: **M5Stack** csomag telepítése
2. Könyvtárkezelőben: **M5Cardputer** könyvtár telepítése
3. Nyisd meg a `D82_Sunset_Run/D82_Sunset_Run.ino` fájlt
4. Alaplap: **M5Cardputer**, majd feltöltés

---
© 2026 Dudik László – [d82lab.hu](https://d82lab.hu) · Ingyenes, nem üzleti célú alkotás.
