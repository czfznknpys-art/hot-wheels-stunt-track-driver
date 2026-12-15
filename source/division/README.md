# Register division

The table at 00489a5c maps 64 selectors to the x87 helper at 004394ef. Low bits 1 and 3 in each group of eight select a three-byte stack adjustment followed by INT 6. They restore the 44-byte scratch allocation and leave the caller's return address untouched. There is no ordinary return through that path in the observed run.

The portable entry point divide_registers80 accepts eight physical registers. Each register has an explicit 64-bit significand m and a 16-bit sign and exponent se. These fields are values, so callers should not treat the host structure as a serialized ten-byte record. The integer implementation includes the Watcom FDIV scaling workaround, underflow, overflow and nearest-even rounding at full precision. The original divide_registers interface converts native long double arguments and results. Its range and precision depend on the host.

Run from the project root with Unicorn installed.

```sh
cc -std=c11 -O2 -shared -fPIC division/division.c -lm -o /tmp/stunt-div.so
PYTHONPATH=/tmp/isomod python3 division/check.py /tmp/STUNT.EXE /tmp/stunt-div.so
```

The raw comparison executes 3,108 cases in retail x86, comparing the entire significand and sign/exponent of each live result. It covers every selector and rotation, scaling patterns, subnormals, infinities and signed zeros. Passing the generated lift library before the division library also runs 512 legacy comparisons, including 128 INT 6 boundaries. The interface does not model x87 status flags, arbitrary precision-control modes, invalid encodings, NaN payload selection or Windows exception delivery.
