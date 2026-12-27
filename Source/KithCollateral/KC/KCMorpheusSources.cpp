// Compiles the Morpheus world engine (Morpheus/src) into this module, so there is one copy of its sources and
// no new module or .uproject change (Morpheus/PLAN.md D5 asks Isaac before adding a module).
// The headless CMake build in Morpheus/ compiles the same files; keep both building.
//
// Checked outside Unreal (27 Dec 2026): these sources compile as one file with Unreal's macros already defined,
// with no exceptions and no RTTI, under clang and gcc with -Wshadow-all -Wundef -Werror, and give the same
// state hash as the CMake build. MSVC under Unreal is not checked yet.
#include "CoreMinimal.h"

// Morpheus is plain C++17 with its own warning settings; don't hold it to the engine's.
THIRD_PARTY_INCLUDES_START
#include "../../../Morpheus/src/Common.cpp"
#include "../../../Morpheus/src/Genesis.cpp"
#include "../../../Morpheus/src/Economy.cpp"
#include "../../../Morpheus/src/Society.cpp"
#include "../../../Morpheus/src/Factions.cpp"
#include "../../../Morpheus/src/Bounties.cpp"
#include "../../../Morpheus/src/Simulation.cpp"
#include "../../../Morpheus/src/Voice.cpp"
#include "../../../Morpheus/src/Story.cpp"
#include "../../../Morpheus/src/Wards.cpp"
THIRD_PARTY_INCLUDES_END
