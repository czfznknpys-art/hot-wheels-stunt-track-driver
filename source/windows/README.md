# Build on Windows

Open the UCRT64 terminal from [MSYS2](https://www.msys2.org/). Install the compiler, build tools and SDL2.

```sh
pacman -S --needed git make mingw-w64-ucrt-x86_64-{gcc,pkgconf,SDL2}
git clone https://github.com/czfznknpys-art/hot-wheels-stunt-track-driver.git
cd hot-wheels-stunt-track-driver
make windows
```

If you already have the source, skip the clone and change into your existing repo. Use a path without spaces. Put your [prepared game folder](../../README.md#get-the-files-from-your-disc) in the repo root and launch from UCRT64 so the SDL2 and compiler DLLs are on your PATH.

```sh
./build/windows/stunt.exe STUNT
```

Press Backspace to view trophies at the title screen. Click to select, right-click to go back, or use arrows and Enter.

This builds the shared [SDL2 port](../portable/sdl/). I haven't tested it on Windows yet. The [match records](windows-matches.tsv) describe the separate [Windows reconstruction](../../README.md#decompilation).
