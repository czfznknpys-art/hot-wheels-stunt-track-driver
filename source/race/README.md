# Race mechanics

This module contains 36 C11 translations from the supplied STUNT.EXE.
Addresses in race.h identify globals in that build. Names and interpretations
are inferred. Register inputs become explicit arguments. One turn is 4096
angular units. Positions and speed use 256 units per displayed unit.

## Calling the routines

- Supply the current track row from 005d3d68 + 48 × frame, its next event
  code, and the first signed word of rows 2, 4 and 6 ahead in ahead[3].
  Keep thrust and ramp_scale positive. The original divides by these values.
  Keep game values within their ordinary signed 32-bit arithmetic ranges.
- race_start takes a null-terminated track_name of at most 23 characters.
  It resets the car, both effect pools, race counters and the track message.
- race_input combines keyboard, pad and mouse input. It consumes delta_x
  and delta_y, swaps pitch and roll in the ground control mode and exits
  the demo on input.
- race_motion calls race_control and race_engine before applying lane
  correction, ramp launch, gravity and landing. race_control handles steering,
  orientation, track contact, time, track events and trail spawning.
  Callers supply input and advance the track frame separately.
- race_orient samples the stunt state before adjusting the angles. While
  airborne it resets quadrant tracking at frame two and samples again after
  the controls move the car. Grounded two-wheel driving uses a 32-frame
  oscillation table from 00487e20.
- race_contact averages four curve values and tests the car's outside edges.
  The left wall corrects half the overlap while the right corrects all of it.
  The speed penalty depends on overlap, held controls and thrust. Both
  effect pools have 16 slots. The third word of a slot holds its lifetime.
  This module allocates and clears the slots. Drawing is external.

The host supplies ticks and sound_result. The tests intercept time, audio
and input effects at their service boundaries. They compare sound and
effect IDs, engine channel, frequency and call order. They do not exercise
DirectSound playback, controller hardware, full effect parameters or the
elapsed time between two reads of the clock.

## Verification

From this directory with Python 3 and Unicorn 2 installed, run

```sh
cc -std=c11 -pedantic -O2 -Wall -Wextra -Werror -fPIC -shared race.c -o /tmp/race.so
python3 check.py /path/to/STUNT.EXE /tmp/race.so
python3 check.py /path/to/STUNT.EXE /tmp/race.so /path/to/lifted.so
```

The last command uses the generated instruction-level C library via
../lift/race_adapter.py. The same 1,024 seeded cases per entry in map.tsv
run against each backend. Cases include full pools, last free slots, every
pad mask, wall and steering thresholds and two-wheel landing boundaries.
The harness compares both pages from 005f6000 through 005f7fff, other mapped
fields, host events and selected returns. Both backends passed 36,864
comparisons with GCC undefined-behavior checks enabled on race.c. These are
component tests. They do not establish complete race playback or a binary
match.

## Stunt scoring

`race_sample` checks the current angle and its midpoint with the previous
sample. Spin completion requires the three outer quadrants and yaw in
either [−128, 128) or [384, 640) modulo 4096. Flip and roll completion
require all four quadrants. The order is spin, flip, then roll. Each
completed turn earns two points plus the cumulative counts on the other
two axes, including earlier completions on the same call.

`race_land` calls `race_score` after more than eight airborne frames when
the pre-landing y position is below 102400 in fixed-point units. This
precedes the roll, pitch and missed-jump crash checks. Three outstanding
outer quadrants give two points on each axis. Spin alone gets credit for
fewer outer quadrants if quadrant zero was visited. Each marked outer
quadrant then counts once. The original checks each flag for a nonzero
value on this branch. Ordinary sampling only writes zero or one.

The landing total enters the combo counter and adds 1280 speed units per
point without the normal throttle cap. The landing award tests run in
order. A roll sets 11, a score above 12 sets 5, and a combined flip and
spin sets 3. Race mode, timed play or an occupied award slot suppress
these assignments. Later control calls transfer one combo point at a time
into the trick total. Each transfer resets the trail delay to five frames.

Run the focused checks with the same libraries as above.

```sh
python3 score_check.py /path/to/STUNT.EXE /tmp/race.so
python3 score_check.py /path/to/STUNT.EXE /tmp/race.so /path/to/lifted.so
```

Each backend passed 13,984 additional comparisons. These include all
4,096 binary quadrant masks, nonbinary marks, a full turn of yaw angles,
landing boundaries, award and sound thresholds, signed arithmetic limits
and 42 linked sequences. Those sequences inject angles, then check each
call from reset through sampling, landing, combo payout and results.
They use synthetic track inputs and do not simulate a complete course.
