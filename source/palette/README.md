# Display palette lifecycle

Run `python3 verify.py /path/to/game.iso` with pycdlib, Unicorn and a C11 compiler. This builds the C implementation with the adjacent video and assets modules in temporary storage.

The menu branches at `0041f256` and `0041f391` both request `garage.alf`. The existing `asset_alf` routine supplies the 1 MiB blend lookup for `SpriteSurface.blend`. Verification compares all 1,048,576 bytes against the result at `004b4478` after the original loader runs with simulated file I/O. The separate sprite tests use this same disc file.

Initialize a `DisplayPalette` with a null handle and all four callbacks. The host supplies the drawing device, front surface, cache storage, and the file as an `Asset`. The callbacks receive the native flags and palette data with one zero byte after each RGB triple. They must consume the data before returning. The first update creates a palette with flags 0x44 and attaches it to the front surface. Later updates reuse that handle. Failed creation or attachment releases any returned handle. SetEntries failure leaves the handle installed and the routine reports success, as observed in the original code. A blackout uploads zeros without overwriting the cache. The host releases any live handle at shutdown.

The tests compare return values, handle state, all 1,024 cached bytes and complete callback traces against x86. They passed for 58 ASP files alternating between initial and retained state, plus 11 synthetic blackout, lifecycle and error cases. The test harness replaces CRT and DirectDraw calls. Hardware presentation is outside its scope.

The original `004156c8` allocated 1,032 bytes on demand and used the middle 1,024 bytes for the palette. The C interface embeds those entries and leaves the platform's memory failure and shutdown behavior to the host. It also guards against a null handle on creation failure.
