# Asset readers

Run `python3 verify.py "/path/to/disc.iso"` with pycdlib, Unicorn 2 and a C11 compiler. The verifier checks the executable digest, compiles assets.c in temporary storage and compares output to the original Watcom x86 routines in Unicorn. It substitutes file operations and allocation in memory. It never writes into the ISO. The map gives comparison counts and names partial recoveries.

## Calling from a host

Pass an immutable byte view and separate caller-owned output storage. Functions return 1 on success and 0 for invalid data or insufficient space, except texture_nearest which returns an index. Discard partial output on error. Capacities count bytes except model_faces which counts ModelFace objects. Keep archive bytes alive and unchanged while using Asp and frame views. Call asp_open before asp_frame. A zero-length slot is empty. The 969 populated frames retain their sprite headers and compressed bytes.

The PCX loader follows the game's single flat stream for both PCX and MAP. The texture loader accepts the disc's 256-wide indexed images. The three other BMP files serve as palettes. Color matching excludes entry zero. Palette slices from ASP, MAP and PCX preserve the stored channel values. BMP palettes are converted to six-bit RGB.

## Scope

Host code supplies file bytes, storage and lifetime. Additional bounds checks reject malformed files. Differential coverage concerns valid disc resources. asset_scn covers the cache read through 0x41c4a4. The test also walks GARG.JAM and checks each frame position. Cache rebuild, scanning and playback remain outside this reader. model_faces covers the loop from 0x430999 to 0x430abf. It recovers both signed coordinate arrays from binary32 values with truncation toward zero. Model slot allocation, texture binding, remaining face fields and optional SHR processing are outside that loop.
