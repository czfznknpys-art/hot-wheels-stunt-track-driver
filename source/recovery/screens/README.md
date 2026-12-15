# Screen and race service recovery

Run `python3 check.py /path/to/STUNT.EXE` here with Python, Unicorn and a C11 compiler. Tests build temporary binaries. The original executable is read into an isolated x86 emulator. File and device services are replaced with call recorders. No saves are opened. The timing, audio, model and palette interfaces are synchronous.

The x86 comparisons exercise 512 input cases, 140 pairs of course unlock and reset calls, 156 time editor updates, 16 startup cases, 64 car wheel cases and a 192 by 150 thumbnail. The time editor fixtures cover successive writes and open failure. The timed wheel fixtures exercise an event loop with scripted ticks. The geometry lookup is folded into the object creation callback. Input tests check the wall toggle state and service order, not the model data. Version display, preview parsing, garage initialization and race entry do not have full differential tests.

The asset tests caught an incorrect branch in the earlier C recovery. The 320-wide display loads menu320.asp. Standard resolution loads menu.asp. This recovery library is independent of the running web and Vita applications. The two one-byte RET entries 0041a318 and 0041c1e4 have no state or return-value change.
