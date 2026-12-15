# Scripted playback

verify_all.py runs check.py twice, once against the x86 routines under Unicorn and once against the generated C. Both use the same disc. The test enters the game loop with a scripted host, selects each of seven tracks, triggers race command 100, processes keyboard state, advances motion and crash updates, computes results, ranks times and reloads temporary saves. State and ordered events are compared after every race invocation. The garage has no event 14 and runs separately without a finish claim.

The script feeds each matching DAT record and JAM frame in sequence, uses a fixed clock, and supplies a representative car profile. It compares decoded hashes against the x86 reader results and records regression hashes for the reduced RGB backgrounds, soundtrack and resulting times file. The RGB and soundtrack hashes check repeatability of these C outputs. They are not captured from a Windows screen or speaker. The test uses synthetic menu records, fixed audio slots and controller callbacks. The car overlay and native controls are tested separately. The live session uses per-car tuning, a different frame scheduler, 640 by 480 output and its own menu.

Run via verify_all.py. The expected transcript in expected.txt makes any changes to these test cases visible.
