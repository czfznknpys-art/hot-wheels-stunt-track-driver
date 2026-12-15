# Results and effects

Run `python3 check.py /path/to/STUNT.EXE` with Python 3.10+, Unicorn and a C11 compiler.
The checker requires the English PE digest named in the script. It builds in a
temporary directory, then compares 34 routines over 381 deterministic cases.
These are behavioral comparisons, with no claim of instruction or binary identity.

The caller supplies the selected track's three record times in seconds and
decoded page fields. Sprite banks contain opaque 32-bit handles. The draw
service uses a mask of 15 and the caller's current target, including the
destination originally passed in EAX for the three panels. Supply valid
indices, dimensions and ordinary game coordinates. The award loop needs an
advancing millisecond clock and audio playback that eventually completes.

The harness compares state, ordered calls and selected buffers. PCX path
construction, file I/O, image decoding, error dialogs, sound, drawing,
track editor hit testing and placement, and the renderer are host services.
Vehicle preview tests cover selection, angle progression and high-level command
ordering. The render service owns model handles, palette setup and native
transforms. Preview calls group multiple engine operations together.

Trick and crash phases and particle creation and integration are tested
separately from their dispatchers. Supply a stable, preallocated particle
array with room for all new particles, a positive frame rate, and a scripted
15-bit random source. GROW_LIST announces the required byte count.
The checker sets x87 precision to extended for particle calculations.
Piece placement assumes valid screen coordinates and a positive y in
reverse layouts. The source excludes incidental register contents.
