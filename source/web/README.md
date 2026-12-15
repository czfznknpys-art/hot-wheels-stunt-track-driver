# Play in a browser

Install Emscripten, Node.js, GNU Make and Python 3. From the repository root, run

```sh
make browser
python3 -m http.server 8088 --bind 127.0.0.1 --directory build/browser
```

Open [localhost:8088](http://localhost:8088) and select your [prepared STUNT folder](../../README.md#get-the-files-from-your-disc).

The [browser files](browser/) run the game locally with WebAssembly. The optional [Linux streaming server](streaming.md) uses server.py and the index.html in this directory.
