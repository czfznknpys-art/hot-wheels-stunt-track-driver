# Build on macOS

You can use the same SDL2 target as the Linux build to compile a native Mac executable.

Open Terminal and run `xcode-select --install` if you don't already have Apple's Command Line Tools. Once the installer finishes, install [Homebrew](https://brew.sh/) if you need it, then grab the build tools.

```sh
brew install make pkgconf sdl2 python
```

If you've already downloaded the source, open the repo folder in Terminal and skip the first two commands below. Keep the project in a path without spaces so Make can find the files.

```sh
git clone https://github.com/czfznknpys-art/hot-wheels-stunt-track-driver.git
cd hot-wheels-stunt-track-driver
gmake -j4 mac
```

Homebrew calls GNU Make `gmake`. Run that last command again whenever you change the C code. It builds `build/mac/stunt`, which you launch from Terminal.

If the build can't find `SDL.h`, point `pkg-config` at Homebrew's SDL2 installation and try again.

```sh
export PKG_CONFIG_PATH="$(brew --prefix sdl2)/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
gmake -j4 mac
```

Once you've [prepared the game data](../../README.md#get-the-files-from-your-disc), run `./build/mac/stunt "$PWD/STUNT"` from the repo root.

## Install the Mac application

Place your prepared DATA, MENUDATA and SAVES directories in
`~/Library/Application Support/StuntTrackDriver/`. Run `sh source/mac/install.sh`
from the repository root with Homebrew SDL2 and GNU Make installed.
Open **Hot Wheels - Stunt Track Driver** in your user Applications folder.

The Mac target uses its own keyboard prompts. Use the arrow keys and Return
to choose a mode, Esc to go back, Delete to open trophies from the title
screen, and T to select Wire in Practice once unlocked. Space pauses a race.
The Vita controls and display settings stay on the handheld.

### Mouse controls

Click a mode, course or car to select it. Click the race button or car
preview to start. Click the trophy banner to view progress and click again
to close it. Right-click to go back. Use the scroll wheel to cycle choices.

Hold the left mouse button to accelerate. Move into the left or right
side of the window to steer and return to the middle to straighten out.
Hold the right button to brake. Click the middle button to pause, or use
Space. In the editor, click a piece and use the bottom action bar to add,
undo, save and race, or go back.

Run `gmake -C source/mac test-mouse` after preparing your local data to
exercise mouse input with synthetic SDL events.
