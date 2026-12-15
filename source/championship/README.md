# Championship and wheel rewards

The five full entries in map.tsv operate on logical 32-bit state and the original twelve 20-byte wheel records. Use valid zero-based slot IDs. The original saves directory holds wheel.dat in little-endian order. A request marks a pending slot. The table is enabled when the reveal ends, including when the save fails. Call update_reward only during the reveal and finish_reward only with a valid pending slot. The initial duration at 0048111c is 5000 ms. The early effect uses a second clock sample and a strict 2500 ms cutoff.

RewardServices supplies the original synchronous call boundaries. REWARD_CLOCK returns milliseconds. REWARD_SOUND and REWARD_RELEASE take the sound ID and asset handle respectively. REWARD_OPEN takes borrowed path and mode strings, returning zero on failure. REWARD_WRITE takes borrowed table pointer, byte length and stream. REWARD_CLOSE takes the stream.

## Additional checked branches

These helpers isolate specific behavior from larger routines. They do not add full entries to map.tsv.

| Routine or branch | Original range | Behavior |
|---|---|---|
| race_reward | 0041ad85 to 0041ada8 | A successful championship race requests the slot in TrackConfig.parameter. Stages 1 through 6 request slots 8, 0, 4, 7, 5 and 2. |
| stunt_reward | 0042a91a to 0042a973 | Untimed standard track, no active award. Rolls, points above 12, and flips combined with spins are tested in that order. The last matching condition wins. |
| two_wheel_reward | 0042afa8 to 0042afcd | On a successful two-wheel landing the untimed car with no active award needs a wheel timer above 4. |
| championship_result_state | 004249fa to 00424b3f | Six-stage result and unlock state. Failure resets results and stage. Permanent unlocks survive. A successful stage returns 1 when the original would save onoff.dat. Ranking and persistence live in scenes.c. |
| championship_won | 0041fe57 to 0041fe64 | Unsigned stage above six enters the victory sequence. |
| wire_selected | 00420e7c via 00425964 and 004240fc | On page 4 with no delayed action, a secondary press inside item 6 selects track 7 if switch 5 is set. |

Run `python check.py /path/to/STUNT.EXE` with Unicorn and a C11 compiler. There are 1680 full-entry comparisons, 1008 reward branch comparisons, 48 progression cases, 392 hotspot cases and seven victory comparisons. The hotspot test reads the actual object from the executable, isolates it from neighboring controls and runs the original hover, input and activation path. Service calls replace audio, drawing, ranking, file operations and track loading. This test does not run a race or construct a game.
