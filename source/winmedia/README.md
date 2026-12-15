# Windows media boundary

Run `python3 winmedia/check.py /path/to/STUNT.EXE` from the project root. The isolated test substitutes x86 file services, registry, formatting and dialog calls, allocation release, and DirectSound methods. Portable code uses the C library and typed host callbacks. The host reports zero for successful device operations. The registry adapter reports nonzero on success and supplies a terminated string. No Windows host services are invoked.

All 14 entries in the local map have behavioral comparisons. Names other than listing labels are descriptive inferences. No byte matches are claimed. The original compiler and line records were unavailable.

Differences and remaining checks

- PCX output zeroes unused header bytes. The original leaves some bytes dependent on stack contents. Tests compare complete output with that stack area zeroed and dimensions in range. Native checks reject zero width and test failed writes using /dev/full when available. The portable writer rejects dimensions outside 1 through 65535 and reports write and close errors.
- Registry strings use caller storage, avoiding the original returned pointer into expired stack storage. The adapter handles machine key access. Formatted dialogs limit output to 511 characters and a terminator. Tests cover a decimal argument.
- Sound methods assume non-reentrant host callbacks. A successful lock with invalid spans is unlocked without copying. Native handles, last HRESULT and COM ownership are abstracted. The file-format read rejects lengths beyond the available format storage. The fallback format is 22050 Hz mono 16-bit PCM. The reader is reset before creating a buffer as in the executable. Release files and buffers through the shutdown path before replacing them.
- The two allocation fields represent distinct owned allocations for this interface. Aliased free behavior is outside the tests. Port integration, live devices and Watcom byte verification remain open.
