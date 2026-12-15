# Menu, media and race transitions

Use C11 and link mid.c with ../../race/race.c and libm. Run python3 check.py /path/to/STUNT.EXE here with Unicorn installed. The test builds temporary binaries under this directory. It compares 256 indexed blits and 108 stream modes to the disc executable, then uses scripted clock, audio and input fixtures for race transitions.

This module uses Race from the existing portable implementation. The structures at the top of each section describe host calls and data ownership. Host callbacks provide the decoded menu records and assets, joystick driver, disk, profile and rendering services. The original data must have valid dimensions, track indices and terminated paths. The waits expect a running clock. Resource callbacks must return memory compatible with the supplied release function. The disc icon pointer is cleared after release and invalid configuration files are rewritten once to avoid the original repeated close path. See map.tsv for partial translations. This is a recovery module and has not been integrated into the live game.

## Additional executable comparisons

The same check also exercises 96 transitions from the menu through the race and back, 40 configuration scenarios and all nine original menu pages under two directory prefixes. It uses the original page and button tables from STUNT.EXE. The x86 runner records path, audio and palette calls with synthetic decode results. No user saves are read or modified. Failed media decoding and physical force feedback remain unverified. Configuration state and final file bytes are compared separately from handle lifetime. The port avoids the original duplicate close on invalid configuration and bounds retries after repair.
