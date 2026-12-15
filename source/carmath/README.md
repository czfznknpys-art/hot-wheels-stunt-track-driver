# Sound bank and DirectSound buffer routines

The assigned address interval contains audio routines. The file operations
use stdio. BufferOps exposes the five relevant DirectSound calls and
normalizes the lock outputs into two spans. The host supplies valid handles
and frees both pointer arrays after releasing the buffers.

Run `PYTHONPATH=/tmp/isomod python3 carmath/check.py /tmp/STUNT.EXE`
from the project root. The script compiles a temporary C11 library and
compares 96 scenarios with Unicorn executing the English retail instructions.
It supplies file operations, decimal formatting and conversion, allocation,
memory clearing and DirectSound methods to the original. The comparisons
include the file positions, decoded fields, sample registration, slot
lifetime, ordered buffer operations and both lock spans. One scenario crosses the signed 32-bit sample identifier boundary. Seek arithmetic and sample identifiers explicitly wrap at 32 bits. See map.tsv for
the tested scope per routine. No live sound device is opened.

## Evidence and limits

- 00416140 and 004161cc request four bytes per slot on x86. The host uses
  native pointers and one extra null element because 004162a4 and 00416754
  accept an index equal to the count. Tests include the inclusive boundary
  with a zero word after the original allocation. Allocation failure and
  nonzero adjacent storage were not compared.
- 00416430 reads twelve-byte labels and uses characters 4 through 7 as
  decimal group and variant. The test uses synthetic banks with valid
  labels. The host models only the clip and count fields. It rejects
  oversized tables and bounds format blocks to the 24 bytes before the
  next original global. Comparisons exclude invalid names and failed opens.
- 00416930 reads an uninitialized second byte count when the lock has only
  one region. The test clears the x86 stack before each call. The C version
  supplies zero in this case. Other initial stack contents may differ.
- Function names describe observed behavior and follow existing audio
  terminology. Only create_sound_buffer had an existing listing name.
  These are behavioral comparisons. No Watcom byte matches are claimed.
