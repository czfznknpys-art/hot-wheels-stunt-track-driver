# Garage editor state and indexed playback

Run `python3 check.py "/path/to/disc.iso"` with pycdlib, Unicorn and a C11 compiler. The test compares the C editor state and playback routines with the retail x86 functions using in-memory file and runtime services. It performs no writes to the user's save files. The address map lists coverage.

The original editor defines 16 piece descriptors at 0x487848 and four connection records per piece. garage_init reads these directly from the supplied English STUNT.EXE image. Placed records keep their incoming orientation even when the next connector changes the editor's facing. Set mask and mask_length to the decoded 640 by 480 GARAGE.MAP byte plane when the original menu map is active. The endpoint check calls undo on failure before incrementing the placed count, preserving the original removal behavior. Undo on an empty editor is guarded here. Host code supplies the contents of the text files and handles opening and closing. Serializer output includes DOS line endings. Invalid IDs, truncated buffers and out-of-range mask reads are guarded.

For playback, open a fresh JAM stream before garage_scan. A cache hit still reads and presents frame zero. A missing index triggers a sequential scan, presenting every eighth frame. The callback receives the stream and an event. GARAGE_WRITE requests that the caller persist the first 2048 offsets as little-endian words. The test checks the entire reconstructed index against x86, including the EOF cursor entry. garage_frame selects the original seek reader only for mode 1. The mode and frame number come from the race driver. The piece sequence and race timing reside in separate modules.

This module recovers editor data operations and stream access. It does not draw the editor interface or provide a replacement game loop.

With extracted data, run `python3 garage/check.py STUNT.EXE EXTRACTED_ROOT` from the source directory. The root contains DATA, MENUDATA and SAVES. Both garage_init and the portable editor decode the same little-endian piece and connection fields. The portable GAR1 file also contains signed 16-bit sprite bounds.
