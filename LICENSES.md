# Licences

VoxBox is free software under the **GNU Affero General Public License, version 3 or later** (`LICENSE`). It comes with no warranty. The AGPL was chosen because JUCE, which the app and plug-in are built on, is free to use under AGPLv3.

It includes work by other people, which keeps its own licence:

| What | Where | Licence |
|---|---|---|
| Chip behaviour and tables from **MAME** | `web/src/chips.js`, `web/src/tables.js` | BSD 3-Clause, `LICENSES/MAME-BSD-3-Clause.txt` |
| uPD7752 engine after **cisc**, altered | `web/src/chips.js` | zlib-style, `LICENSES/cisc-uPD7752.txt` |
| **CMU Pronouncing Dictionary**, altered | `web/dict.csv`, `ui/dict.csv` | BSD-style, `LICENSES/CMUdict.txt` |
| **Saira** typefaces | `ui/*.woff2` | SIL Open Font License 1.1, `ui/OFL.txt` |
| **Letters of Otolum**, redrawn from C. S. Rafinesque's table of 1832 | `web/otolum/` | the original is public domain; the redrawing is AGPL like the rest |
| **Runes** of the parchment in Jules Verne's novel of 1864, redrawn | `web/otolum/` | the same |
| **Noto Sans Runic** typeface, also merged into `otolum.woff2` | `web/otolum/*.woff2` | SIL Open Font License 1.1, `web/otolum/noto-runic-OFL.txt` |
| **JUCE 8**, with the VST3 and Audio Unit kits inside it | downloaded at build time | AGPLv3 or the JUCE licence; its own list is in JUCE's `LICENSE.md` |
| **WebView2** loader, Windows only | downloaded at build time | Microsoft's licence in that package |

## Not included

No chip ROMs, original speech recordings or original vocabularies are in this repository, because they are copyrighted. Please do not add any. Chip and company names are used only to say what is being emulated. VoxBox is not connected to or endorsed by any of those companies.
