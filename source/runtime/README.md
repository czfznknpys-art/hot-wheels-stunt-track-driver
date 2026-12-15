# Runtime library comparisons

Run `PYTHONPATH=/tmp/isomod python3 source/runtime/check.py /tmp/STUNT.EXE`. The table records behavior comparisons only. The Watcom compiler and a verified byte comparison are unavailable. No exact matches are claimed. Names describe observed behavior.

Console handles, memory allocation, stack limits and x87 state use injected host services. The stack helper models the saved limit and excludes host lookup side effects. Logarithm selectors and stack wrappers share the same C entry points. Their tests exercise positive finite values with the host math library. Domain handling is delegated to a caller callback. Floating-point last-bit differences can occur. Formatting assumes valid digit strings, sufficient writable space and ordinary decimal exponents. Numeric bit helpers assume binary64.

Open addresses are listed in open.tsv. The floating-point parser and formatter, runtime error policy and thread lifecycle need further recovery.
