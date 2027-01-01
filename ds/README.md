# DS games in Alizé

`build.sh OUT` fetches [melonDS](https://melonds.kuribo64.net) 1.1 (GPLv3), uses it **unchanged**, and builds
`libalizeds.so` for Android around it. Alizé isn't affiliated with melonDS.

- `src/console` runs one console on its own thread: its pace, its sound, its save (written beside the old one,
  then in its place), its moments kept and taken back.
- `src/platform` is what melonDS asks of the system. No file of a real console is needed or included: melonDS has
  free ones of its own.
- `src/picture` is the HD picture: the rules of MMPX (Morgan McGuire and Mara Gagiu, MIT).
- `src/sound` and `src/jni` are for Android; the app's side is `org.citra.citra_emu.ds` in `emulator/alize.patch`.
- `tests/run.sh` tries all that on a computer with `tests/rom`, a small DS program of ours. No game is included.

These files are under the GPLv3 or any later version, as the library is.
