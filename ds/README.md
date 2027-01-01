# DS games in Alizé

`build.sh OUT` fetches [melonDS](https://melonds.kuribo64.net) 1.1 (GPLv3), uses it **unchanged**, and builds
`libalizeds.so` for Android around it. Alizé isn't affiliated with melonDS.

- `src/console` runs one console on its own thread: its pace, its sound, its save (written beside the old one,
  then in its place), its moments kept and taken back.
- `src/platform` is what melonDS asks of the system. No file of a real console is needed or included: melonDS has
  free ones of its own.
- `src/scene` is a 3D renderer of our own, for the graphics card: two to eight times finer than the console's, with
  the textures smoothed. It follows melonDS's for the order of things, and leaves to melonDS's software one what a
  game takes back into the console's memory. `src/stage` puts both screens together around it, `src/larger` and
  `src/gl` are what they draw with.
- `src/picture` is the HD picture without it: the rules of MMPX (Morgan McGuire and Mara Gagiu, MIT), as in `larger`.
- `src/sound` and `src/jni` are for Android; the app's side is `org.citra.citra_emu.ds` in `emulator/alize.patch`.
- `tests/run.sh` tries all that on a computer with `tests/rom`, two small DS programs of ours: one to play
  with, one that shows each thing the 3D can do, which both renderers must draw alike. No game is included.

These files are under the GPLv3 or any later version, as the library is.
