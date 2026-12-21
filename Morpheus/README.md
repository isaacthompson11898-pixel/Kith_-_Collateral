# Morpheus — emergent world engine for Kith & Collateral

A headless, deterministic simulation of Mirethe's vertical city: people, an economy, factions, relationships and rumours that change without the player. A quest generator turns what happens into **validated bounty contracts** for Ren's board. A narrative director picks which ones surface.

The design, the milestone plan and the open decisions are in [`PLAN.md`](PLAN.md).
NPC dialogue (barks and set conversations written by a swappable local model while the character is away from Ren) is designed in [`VOICE.md`](VOICE.md). `morpheus_voice` and `tools/voice_run.py` test real model lines as text; the commands are in VOICE.md section 14.

## Build and run (no Unreal needed)

```bash
cmake -S Morpheus -B build/morpheus && cmake --build build/morpheus -j
build/morpheus/morpheus_tests                       # 46 tests: rules, storylines, wards, determinism, performance
build/morpheus/morpheus_cli --days 120 --seed 11 --play --levels 2
build/morpheus/morpheus_cli --profile war --days 90 # director profiles: kith (default), sandbox, war, cosy
build/morpheus/morpheus_cli --tuning Morpheus/data/tuning.json --chronicle all
build/morpheus/morpheus_cli --wards --days 30         # wards per level: codes, buildings, residents, promoted
build/morpheus/morpheus_season --days 90 --levels 2  # text test: a scripted season of promotions and stories (STREAMING.md 11)
```

`--play` adds a stand-in Ren who takes the best-paying contract on unlocked levels each day and closes it with a spread of outcomes (alive, dead, escaped, bribed). That makes consequences show up in the chronicle: grudges, rumours, standing. The output covers the chronicle, the state of each level, the factions, the longest storylines, the board, what each level thinks of Ren, and why candidates were refused.

On Windows: `cmake -S Morpheus -B build/morpheus -G "Visual Studio 17 2022"`, then build the `morpheus_tests` target.

## Layout

| Path | What |
| --- | --- |
| `include/morpheus/Simulation.h` | The public surface: advance time, board, accept, resolve, leads, reputation, encounters |
| `include/morpheus/World.h` | The single authoritative world state every engine reads and writes |
| `include/morpheus/Tuning.h` | Every number, in one X-macro list (name, default, doc). Mirrors `DA_Tuning` |
| `include/morpheus/Rng.h` | PCG32: the same sequence on MSVC, clang and gcc |
| `src/Genesis.cpp` | Population, the six authored organisations, the protected named cast, the social network |
| `src/Economy.cpp` | Production, consumption, purifiers, prices, trade, hoarding; then wages, food, debt, grievance |
| `src/Society.cpp` | Each persona picks one action per shift; meetings move affinity and carry rumours; arrivals |
| `src/Factions.cpp` | Dues, territory, cohesion, recruitment, emergent founding, fracture, succession, disputes, sabotage |
| `src/Bounties.cpp` | World events → contract candidates → validation → director → board lifecycle |
| `src/Simulation.cpp` | Tick order, resolving contracts and their consequences, leads, opinion, state hash |
| `data/tuning.json` | The defaults as data (`morpheus_cli --dump-tuning`); load with `--tuning` |
| `tests/morpheus_tests.cpp` | Rule, storyline, determinism and performance tests |

## Rules the code keeps

- **One world state.** Engines hold no state of their own, so the world can be saved, dumped and replayed.
- **Deterministic.** The project's own RNG, `std::map` (never `unordered_map`), no `-ffast-math`. A test checks that the same seed plus the same player calls gives the same state hash.
- **Numbers in tuning.** Every rate, price and threshold is a `Tuning` field. The few content tables still in code (job mix, self-sufficiency, fragment words, wage multipliers) are marked `shortcut:` and move to DataTables with the M1 schema.
- **Nothing reaches the board unchecked.** `Validate` refuses a contract if the mark is not at large, is protected canon or already has a contract. It also refuses one whose description is colour-only (GDD fairness rule), that has fewer than `min_decoys` look-alikes in the crowd (Pillar 1), whose requester cannot pay, or whose requester is the mark's own faction.
- **No clock on Ren.** Time advances in shifts when the game says so, never in real time. Once Ren accepts a contract it is frozen: no expiry, no rival steals it, and the mark stays put.
- **Authored story stays authored.** Brask, Tamsin Kell, Halvard Crane, Auden Pryce, Matron Ossery, Dex Harrow, Sela Quill and Corvin Ash are protected. The simulation never removes them, never posts a generated contract on them, and never has them swear vengeance.
- **Unity-build safe.** No two source files share an internal name, so UE can compile `src/` as one unity file.

Checked here: gcc 13 and clang 18 with `-Wall -Wextra -Wpedantic` (no warnings), gcc with AddressSanitizer, UBSan and debug containers (no errors), and the CLI under sanitizers for 8 seeds × 200 days. A world year with about 365 people takes about 0.5 s.
