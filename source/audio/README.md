# Audio recovery

Run `python3 audio/check.py /path/to/STUNT.EXE /path/to/extracted-root` from the project root. The extracted root must contain the disc’s DATA folder. Alternatively, use `python3 audio/check.py /path/to/disc.iso` with pycdlib. Both modes require Unicorn and a C11 compiler named cc. The script builds an isolated shared library in a temporary directory. Use `--quick` to skip the full decoder and bank payload comparison.

## Disc formats

The 23 SIG/SAG streams have SLAG magic and a 44-byte WAVE-style header describing mono 16-bit PCM. The length at byte 40 counts decoded bytes. Divide by four, rounding down, to find the physical payload. Some files declare one more sample than can be represented by the bytes present. The reader returns only available pairs. Start each track with zeroed predictor and step index. IMA ADPCM codes arrive high nibble first. State persists across reads. The x86 comparison checks every PCM sample from both copies of the decoder and state after each 64 KiB chunk.

The 43 TID/TAD banks have a little-endian count at 124 and absolute offsets beginning at 128. Each TR record contains a 12-byte name at 16, length at 28 and embedded WAVE at 32. All 544 clips have mono PCM at 11025, 16000 or 22050 Hz. Views borrow the original byte buffer. Parsing is limited to the fixed headers found on this disc. Python wave provides an independent comparison for the embedded payloads and formats.

## Playback boundary

The host owns buffer handles and implements the callbacks. `AudioEffect` represents the sample and last channel fields of a resolved bank entry. Playback reuses the first inactive unreserved channel, duplicates the sample, starts playback and applies frequency, pan and master-adjusted volume in that order. Stopping a channel leaves its buffer allocated. The callback tests compare against x86 with simulated DirectSound methods, including duplicate and play failures.

The C code enforces a strict channel count even where standalone x86 functions accept the one-past-end index. It avoids the original write to the word preceding the timer array on allocation failure. Diagnostic counters, tick reads, the stream wrapper's incidental return word, file handle management, streaming worker, DirectSound device initialization and hardware output remain outside this module.

## DirectSound buffer setup

The separate setup.h interface preserves the original host parsing APIs. Compile setup.c with audio.c, ../stream/stream.c and libm. The caller supplies a device context and callbacks. Lock returns nonzero on success. The staging array holds native signed samples. Buffer uploads use little-endian bytes even for a lock split within a sample. An invalid span is unlocked without a copy. Create receives a borrowed 16-byte PCM format, static storage and volume, frequency and pan controls. The caller owns the destination handle array and releases its handles. A failed lock skips the upload and leaves the new handle in place, as in the executable.

The quick check also runs the original setup routines with simulated DirectSound, file services and the memory loader. It compares all 544 disc effects and all 23 initial stream uploads, including split locks, plus failure fixtures and a synthetic short stream and packed bank entry. For packed bank entries the original decodes one sample per four declared bytes. The portable code silences the remaining uninitialized allocation. Stream setup uses an existing buffer and the memory path. Raw file mode, optional file-prefix skipping and native device creation are outside these comparisons. Null second regions have zero length in the portable API, ignoring an incidental x86 stack value.
