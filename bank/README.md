# The Bank

Moves Pokémon between saved games, with the engine of [PKHeX](https://github.com/kwsch/PKHeX) (GPLv3 or later),
compiled ahead of time into `libalizebank.so` for Android.

- `shims/`: SHA-1, SHA-256, MD5 and AES in plain C#, since .NET's own need a library that Android doesn't have.
  Added to PKHeX.Core when it is built; nothing of PKHeX's own code is changed.
- `engine/`: what the app asks of it, as JSON, and the bank's own file.
- `tests/`: run at each build, on blank saves made by PKHeX.

`build.sh` fetches PKHeX at the version it names, runs the tests, then builds the library.
