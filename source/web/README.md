# Play in a browser

Install Emscripten, Node.js, GNU Make and Python 3. From the repository root, run

```sh
make browser
python3 build/browser/play.py "/path/to/StuntTrackDriver"
```

The launcher opens the game automatically at [127.0.0.1](http://127.0.0.1:8197/). Supply the path to your [prepared STUNT folder](../../README.md#get-the-files-from-your-disc). On macOS, double-click Play.command in the extracted web build to use the existing ~/Library/Application Support/StuntTrackDriver folder.

Keep the launcher running while playing. The player reads assets from the loopback server and requests each JAM video when needed. Progress is saved in IndexedDB for this browser, origin and folder name. Original files stay read-only. No internet connection is required after setup. The ZIP contains no disc files.

The [browser files](browser/) run the game locally with WebAssembly. The optional [Linux streaming server](streaming.md) uses server.py and the index.html in this directory.

## Controls and screen layout

Use Enter to select, arrows or WASD to drive, Z/X or Q/E to roll and Escape to pause. Keyboard input stays available in every layout.

Auto layout checks screen segments and device posture. On a folded display, the game sits above the controls. If your browser hides the fold, choose Folded for a half-screen split. Standard restores the usual touch or keyboard view. The browser remembers your selection. See [Safari feature flags](https://webkit.org/blog/18486/webkit-features-for-safari-27-1/) for Device Posture and Viewport Segments on iPhone Duo.

With the local server running and Playwright, Chromium, Firefox and WebKit installed, run `node source/web/tests/layout.cjs` from the repository root. These layout tests use simulated segments and require no disc files.
