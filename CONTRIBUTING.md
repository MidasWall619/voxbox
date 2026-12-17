# Helping with VoxBox

The most useful things right now:

1. **Build it on a Mac or on Windows** and report what happens. Nobody has yet.
2. **Try it in your DAW** and say which one and which version.
3. **Datasheets.** The Chip census tab lists chips that still need one.
4. **Recordings of real chips**, so the emulations can be compared. Share only what you have the right to share.

## Changing the engine or interface

```
cd web
node build.js      # makes web/dist
node test.js       # checks every chip
cd .. && ./sync-ui.sh web/dist    # copies it into the app
```

Commit the changed `ui/` files too, so the app can be built without Node.

## Adding a chip

Add a decoder to `web/src/chips.js`, its tables to `web/src/tables.js` and its entry to `web/src/census.js`. Say where the behaviour comes from: a datasheet, a patent, or other code and its licence.

## Please do not add

- ROM dumps, original speech recordings or original vocabularies
- Code or tables whose licence is unknown or does not fit the AGPL

By contributing you agree that your work is released under AGPL-3.0-or-later.
