# VoxBox

Vintage voice chips that speak, sing and imitate sounds, as an app, a DAW instrument and a web page.

- **Speak:** type text and hear it through 31 speech-chip engines, from 1975 onward. Letter keys say their own names, and Spell it spells a word out.
- **Sing:** a piano roll with lyrics. Songs start flat. Auto shape adds slides, vibrato and falls, or drag the pitch line yourself.
- **Otolum letters:** switch the keys to the 16 characters of C. S. Rafinesque's 1832 table of "American" letters, reprinted in Priest's *American Antiquities* (1833), and build words from them. His reading of these Maya carvings was wrong, and the app says so. It is here as a curiosity of its time, not as a Native language.
- **Verne's runes:** the 18 letters on the parchment in *Voyage au centre de la Terre*, from the first printing (Hetzel, 1864), read with Norse or Latin sounds. Decode it solves the message the way the book does.
- **Runes, all 89:** the oldest, Viking, medieval, English and rare runes, read with reconstructed Norse sounds, with real inscriptions to try.
- **Teach me:** for any set of old letters, it says a sound and you find the character.
- **Match a sound:** drop in a sample and let one or several chips rebuild it.

VoxBox builds its own speech data from your text and plays it through each chip's decoder. You hear the chip's voice, not its original vocabulary.

## Status

| | App | VST3 | Audio Unit |
|---|---|---|---|
| Mac (Apple silicon and Intel) | opens | works in a small test host | builds, not opened yet |
| Windows (64-bit) | opens | works in a small test host | |
| Linux (x86-64) | works | works in a small test host | |

The test host opens the plug-in's window, plays a song in time, saves and reloads. GitHub repeats this on all three systems for every change. The Mac tests run on an Intel machine, so the Apple silicon half is built but has not been run by the tests.

It has not been tried in Ableton Live or any other DAW yet. Reports are very welcome. To record what the window is doing for a bug report, set the environment variable `VOXBOX_LOG` to a file name before starting VoxBox or your DAW.

## Try it without building

With [Node](https://nodejs.org): `cd web && node build.js`, then serve `web/dist` with any web server, for example `python3 -m http.server -d dist`, and open the address it prints.

## Build the app and plug-in

You need CMake 3.22 or later and Git. JUCE is downloaded for you; to use a copy you already have, add `-DJUCE_PATH=/path/to/JUCE`.

- **Mac:** in Terminal, `bash build-mac.command`. Needs Apple's command line tools. Installs the plug-ins and app for your user.
- **Windows:** `build-windows.ps1` in PowerShell. Needs Visual Studio 2022 with C++.
- **Linux:** `./build-linux.sh`. The packages it needs are listed at the top of that file.

### Let GitHub build all three

`.github/workflows/build.yml` builds, tests and packs VoxBox for Mac, Windows and Linux. It runs on every push to `main`, or from **Actions > Build > Run workflow**, where you can pick one system. The downloads are at the bottom of the run's page, with install notes inside. Publish a release with a tag such as `v0.5.0` and, once all three pass, the downloads are attached to it.

Each run plays the finished plug-in in a small stand-in DAW (`tests/Host.cpp`): it opens the window, sings in time, saves and reloads. A picture of the window and the recordings are in the `checks` downloads.

There are also recipes for GitLab (`.gitlab-ci.yml`) and Codemagic (`codemagic.yaml`). Neither has been run yet.

## In a DAW

VoxBox is an instrument, so put it on a MIDI track.

- **Sing** follows the play head and tempo. Beat 1 of the piano roll is bar 1 of the project.
- **Catch notes from the DAW:** switch it on and play a MIDI clip into VoxBox. The notes land in the piano roll.
- **Put on MIDI keys** renders your phrase at every key from C2 to C5, so you can play chords with it.
- **Drag this onto a track** exports the last thing you heard as a WAV.

Sing also opens MIDI, Vocaloid VSQX and VPR, Synthesizer V SVP, UTAU UST and MusicXML (notes, lyrics and tempo). These readers have only been tested on small hand-made files.

## Where things are

- `web/src/` the speech engine: text to phonemes (`front.js`), vocal tract (`tract.js`), chips (`chips.js`, `tables.js`), matching (`match.js`), singing (`song.js`), runes (`runes.js`), and the chip list (`census.js`)
- `web/otolum/` the script that draws the 1832 letters and Verne's runes, and the font it makes
- `web/ui.js`, `web/page.head.html` the interface
- `Source/` the native app and plug-in
- `ui/` the built interface that goes into the app. Do not edit it by hand

See [CONTRIBUTING.md](CONTRIBUTING.md) to help.

## How it was made

Most of this code was written with Claude, an AI assistant by Anthropic, directed and tested by a person. Some code hosts do not accept projects like that, so check before mirroring it.

## Licence

AGPL-3.0-or-later. VoxBox includes work from MAME, cisc, Carnegie Mellon University and the Saira type project; see [LICENSES.md](LICENSES.md).
