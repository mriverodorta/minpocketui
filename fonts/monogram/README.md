# Monogram

Monogram is the default font of MinPocket UI.

- Creator: Vinícius Menézio (datagoblin), <https://datagoblin.itch.io/monogram>
- Version: 1.1.0 (upstream `monogram.zip`)
- Licence: **CC0 1.0 Universal** (`CC0-1.0.txt`). The creator dedicated the font to the public domain, so it can be
  redistributed and modified freely. No attribution is required; we credit the creator anyway.
- `upstream-credits.txt` is the creator's own credits file, kept for provenance.
- `provenance.json` lists the SHA-256 of the upstream files. The upstream PNG preview is not included here; the JSON is
  the bitmap source.

## Files

- `monogram-bitmap.json`: the upstream bitmap glyphs (390 glyphs, 12 rows each, bit 0 is the leftmost pixel).
- `monogram-data.h`: the C table generated from the JSON and compiled into the library. Do not edit it by hand.
- `generate.py`: regenerates `monogram-data.h`; `python3 fonts/monogram/generate.py --check` verifies it is current
  (also run by `meson test`).

## Metrics

Normal glyphs are five columns wide and twelve rows tall with a six-pixel advance. Five accented or extended glyphs
overhang into column seven; keep their bits. Capital letters and digits occupy seven rows starting at row three.
Render only at whole-number scales so the pixel art stays crisp.
