# Play in a browser

Install Emscripten, Node.js, GNU Make and Python 3. From the repository root, run

```sh
make browser
python3 -m http.server 8088 --bind 127.0.0.1 --directory build/browser
```

Open [localhost:8088](http://localhost:8088) and select your [prepared STUNT folder](../../README.md#get-the-files-from-your-disc).

The [browser files](browser/) run the game locally with WebAssembly. The optional [Linux streaming server](streaming.md) uses server.py and the index.html in this directory.

## Controls and screen layout

Use Enter to select, arrows or WASD to drive, Z/X or Q/E to roll and Escape to pause. Keyboard input stays available in every layout.

Auto layout checks screen segments and device posture. On a folded display, the game sits above the controls. If your browser hides the fold, choose Folded for a half-screen split. Standard restores the usual touch or keyboard view. The browser remembers your selection. See [Safari feature flags](https://webkit.org/blog/18486/webkit-features-for-safari-27-1/) for Device Posture and Viewport Segments on iPhone Duo.

With the local server running and Playwright, Chromium and WebKit installed, run `node source/web/tests/layout.cjs` from the repository root. These layout tests use simulated segments and require no disc files.
