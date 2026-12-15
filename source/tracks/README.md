# Original custom course compiler

Routine 00425180 takes the placed piece list at 005fa140 and produces the sequence used by the custom branch of 0042974c. The text save stores the editor IDs, so a U Turn remains 11 on disk. During compilation an orientation of 0 or 3 selects segment 16 for that piece. Other orientations retain segment 11. Segment 17 is the finish. A following byte of 255 terminates playback.

The game adds descriptor durations in single precision and adds four seconds for the finish. The first three times for slot 0 through 3 live in ranking groups 8 through 11. For a changed course or a negative time it resets all three times to the truncated total plus zero, five and ten seconds. Otherwise it replaces individual 300 placeholders. It caps each value at 599. The other fields remain intact.

The C entry compile_garage uses the recovered Garage descriptors. The caller owns the output and supplies an optional audio service callback. The output needs two bytes beyond the number of pieces. Pass that byte array to Driver.pieces. Disk operations and frame presentation remain separate.

check_compile.py compares sequence bytes, the full 480-byte ranking table and audio call counts for 256 inputs against the game executable. The allocator and sound call are substituted. Sixteen additional round trips use original piece definitions and the four ranking slots. Those round trips check data flow only.
