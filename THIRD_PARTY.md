# Third-party components

MinPocket UI itself is licensed under the GNU Lesser General Public License version 2.1 only (`LICENSE`).
It includes the following components under their own licences. Their licence files are installed to
`share/doc/minpocket-ui/`.

| Component | Version | Licence | Where | Use |
|---|---|---|---|---|
| [Clay](https://github.com/nicbarker/clay) by Nic Barker | 0.14, modified: the MinPocket fork [minpocket-clay](https://github.com/mriverodorta/minpocket-clay) (see `vendor/clay/README.md`) | zlib (`vendor/clay/LICENSE.md`) | `vendor/clay/` | Private flex layout solver, compiled into the library. Not part of the API or ABI |
| [Monogram](https://datagoblin.itch.io/monogram) by Vinícius Menézio | 1.1.0 | CC0 1.0 Universal (`fonts/monogram/CC0-1.0.txt`) | `fonts/monogram/` | Default bitmap font, compiled into the library |
| [Pixelarticons](https://github.com/halfmage/pixelarticons) by Gerrit Halfmann | 2.4.2, 16 of the SVGs (see `vendor/pixelarticons/README.md`) | MIT (`vendor/pixelarticons/LICENSE`) | `vendor/pixelarticons/` | Icons, rasterised at build time to 1-bit masks compiled into the library |

The A/B/X/Y/L/R/Start/Select button glyphs (`icons/glyphs.txt`) are original to this project and covered by its own
licence.

Build and test tools that are not distributed (Meson, Python, SDL2 for the optional desktop backend) keep their own
licences. SDL2 (zlib) is linked only into the desktop backend and examples, never into the device library.
