// Plays the ward greybox outside Unreal: a fake street of static boxes, an AKCWardVolume over it, its crowd, and the
// console commands. Uses the real KC sources against UEStub.h.
#include "UEStub.h"
#define protected public
#define private public
#include "KC/KCWardVolume.h"
#include "KC/KCCrowdAgent.h"
#include "KC/KCWorldSimSubsystem.h"
#include "morpheus/Simulation.h"
#undef protected
#undef private

static int Fails = 0, Checks = 0;
#define EXPECT(cond, what) do { ++Checks; if (!(cond)) { ++Fails; std::printf("  FAIL: %s\n", what); } } while (0)

struct FPlace { double X, Y, Z; std::string Title; };

static bool InsideBuilding(const UWorld& W, const FVector& P) {
    for (size_t i = 1; i < W.Statics.size(); ++i) {  // [0] is the ground
        const FBoxStatic& B = W.Statics[i];
        if (P.X > B.Min.X && P.X < B.Max.X && P.Y > B.Min.Y && P.Y < B.Max.Y && P.Z - 90 < B.Max.Z && P.Z + 90 > B.Min.Z) return true;
    }
    return false;
}

static std::vector<AKCCrowdAgent*> Crowd(AKCWardVolume& V) {
    std::vector<AKCCrowdAgent*> Out;
    for (AKCCrowdAgent* A : V.Agents) if (IsValid(A)) Out.push_back(A);
    return Out;
}

static void Run(const char* Cmd, UWorld* W, std::vector<const char*> Args = {}) {
    TArray<FString> A;
    for (const char* S : Args) A.Add(FString(S));
    std::printf("> %s %s\n", Cmd, Args.empty() ? "" : Args[0]);
    Commands().at(Cmd)(A, W);
}

static void LookAt(const AKCCrowdAgent* A) {
    // Stand 3 m west of them and look east.
    TheCamera().Loc = A->GetActorLocation() + FVector(-300, 0, 70);
    TheCamera().Rot = FRotator(-13.f, 0.f, 0.f);
}

int main() {
    UWorld World;
    UGameInstance Game;
    World.Game = &Game;
    // Greybox street along X: ground, two rows of buildings with 1 m gaps, a cross street at X 0, a back lane each side,
    // and a hanging sign over the street (its top has open sky, but it isn't street).
    World.Statics.push_back({FVector(-6500, -6000, -50), FVector(6500, 6000, 0)});
    for (double X = -6000; X < 6000; X += 700) {
        if (X > -400 && X < 300) continue;  // cross street
        for (double Side : {1.0, -1.0}) {
            World.Statics.push_back({FVector(X, Side > 0 ? 400 : -2200, 0), FVector(X + 600, Side > 0 ? 2200 : -400, 3200)});
            World.Statics.push_back({FVector(X, Side > 0 ? 2600 : -5200, 0), FVector(X + 600, Side > 0 ? 5200 : -2600, 4200)});
        }
    }
    World.Statics.push_back({FVector(1000, 250, 400), FVector(1400, 400, 450)});  // sign

    AKCWardVolume Volume;
    Volume.StubWorld = &World;
    Volume.Name = "WardVolume";
    World.Actors.push_back(&Volume);
    Volume.OnConstruction(FTransform{});
    Volume.BeginPlay();
    EXPECT(Volume.GetWard().Id >= 0 && Volume.GetWard().bPopulated, "the volume becomes a populated Foundation ward");
    EXPECT(Crowd(Volume).empty(), "the crowd waits a tick for the street to be built");
    World.Timers.RunNext();

    // 1. The crowd stands in the street.
    std::vector<AKCCrowdAgent*> People = Crowd(Volume);
    const int Want = std::min(60, int(std::lround(30 * Volume.GetWard().CrowdScale)));
    std::printf("ward %s, crowd scale %.2f, %zu of %d placed\n", *Volume.GetWard().Code, Volume.GetWard().CrowdScale, People.size(), Want);
    EXPECT(int(People.size()) >= Want * 9 / 10 && int(People.size()) <= Want, "nearly every crowd slot finds a street spot");
    int InStreet = 0, OnSign = 0;
    std::map<int, FPlace> First;
    for (AKCCrowdAgent* A : People) {
        const FVector P = A->GetActorLocation();
        const bool Ok = !InsideBuilding(World, P) && std::abs(P.Z - 92) < 1;
        InStreet += Ok;
        if (!Ok) std::printf("  off street: slot %d at %.0f %.0f %.0f\n", A->GetSlot(), P.X, P.Y, P.Z);
        OnSign += P.Z > 300;
        First[A->GetSlot()] = {P.X, P.Y, P.Z, A->GetReadout().Title.S};
        EXPECT(A->Label->bHidden, "strangers show no label until scanned");
        EXPECT(A->GetReadout().Title.S.find(", no record") != std::string::npos, "strangers scan as a type with no record");
    }
    EXPECT(InStreet == int(People.size()), "everyone stands on the street, outside the buildings");
    EXPECT(OnSign == 0, "nobody stands on top of the hanging sign");

    // 2. The same slots are the same people in the same places when the area loads again.
    Volume.SpawnCrowd();
    int Same = 0;
    for (AKCCrowdAgent* A : Crowd(Volume)) {
        const FPlace& F = First[A->GetSlot()];
        const FVector P = A->GetActorLocation();
        Same += F.Title == A->GetReadout().Title.S && std::abs(F.X - P.X) < 1e-6 && std::abs(F.Y - P.Y) < 1e-6;
    }
    EXPECT(Same == int(People.size()), "reloading gives the same people in the same spots");
    People = Crowd(Volume);

    // 3. They walk the street for a minute and never end up inside a building.
    std::vector<FVector> Start;
    for (AKCCrowdAgent* A : People) Start.push_back(A->GetActorLocation());
    int Inside = 0;
    for (int Frame = 0; Frame < 1800; ++Frame)
        for (AKCCrowdAgent* A : People) {
            A->Tick(1.f / 30.f);
            Inside += InsideBuilding(World, A->GetActorLocation());
        }
    int Moved = 0;
    double Walked = 0;
    for (size_t i = 0; i < People.size(); ++i) {
        const double D = (People[i]->GetActorLocation() - Start[i]).Size2D();
        Moved += D > 100;
        Walked += D;
    }
    std::printf("after 60 s: %d of %zu moved more than 1 m (average %.1f m from where they started)\n", Moved, People.size(), Walked / People.size() / 100);
    EXPECT(Inside == 0, "nobody walks into a building");
    EXPECT(Moved * 2 >= int(People.size()), "at least half the crowd has walked somewhere");

    // 4. Ren helps one of them: promoted, with name, job, ward and memory. A second promotion this shift is refused.
    LookAt(People[0]);
    Run("KC.Ward.Interact", &World, {"helped"});
    AKCCrowdAgent* Helped = nullptr;
    for (AKCCrowdAgent* A : People) if (A->GetReadout().bKnown) Helped = A;
    EXPECT(Helped != nullptr, "helped: someone in view is promoted to a resident");
    if (!Helped) return 1;
    EXPECT((Helped->GetActorLocation() - TheCamera().Loc).Size() <= 1500, "it's someone within 15 m of the camera");
    EXPECT(Helped->GetReadout().Title.S.find("no record") == std::string::npos, "they show a name now");
    EXPECT(Helped->GetReadout().Memory.S == "You helped me out once.", "and remember being helped");
    EXPECT(!Helped->Label->bHidden && Helped->Label->Colour.R == 255, "with a gold label");
    std::printf("label: %s\n", Helped->Label->Text.c_str());

    AKCCrowdAgent* Second = nullptr;
    for (AKCCrowdAgent* A : People) if (A != Helped && (A->GetActorLocation() - Helped->GetActorLocation()).Size() > 2000) { Second = A; break; }
    LookAt(Second);
    Run("KC.Ward.Interact", &World, {"scanned"});
    int Known = 0, Scanned = 0;
    for (AKCCrowdAgent* A : People) { Known += A->GetReadout().bKnown; Scanned += !A->Label->bHidden && !A->GetReadout().bKnown; }
    EXPECT(Known == 1, "a second promotion in the same ward and shift is refused");
    EXPECT(Scanned == 1, "the refused one still shows their scan");

    // Nobody in view: nothing happens.
    TheCamera().Loc = FVector(0, 0, 50000);
    Run("KC.Ward.Interact", &World);

    // 5. Next shift, and the next time the area loads: the helped one is a known face from the start.
    Game.GetSubsystem<UKCWorldSimSubsystem>()->Sim().AdvanceShift();
    Volume.SpawnCrowd();
    for (AKCCrowdAgent* A : Crowd(Volume))
        if (A->GetSlot() == Helped->GetSlot()) {
            EXPECT(A->GetReadout().bKnown && !A->Label->bHidden, "a promoted person shows as known when the area loads again");
            LookAt(A);
        }
    Run("KC.Ward.Interact", &World, {"questioned"});
    Run("KC.Ward.Known", &World);
    EXPECT(Game.GetSubsystem<UKCWorldSimSubsystem>()->GetKnownFaces().size() == 1, "one Known face");

    // 6. Where am I, and the ward list.
    TheCamera().Loc = FVector(0, 0, 170);
    Run("KC.Ward.Where", &World);
    TheCamera().Loc = FVector(500000, 0, 170);
    Run("KC.Ward.Where", &World);
    Run("KC.World.Advance", &World, {"3"});
    TArray<FString> Lines = Game.GetSubsystem<UKCWorldSimSubsystem>()->DescribeWards(EKCLevel::Foundation);
    EXPECT(Lines.Num() > 10, "the ward list has the Foundation's wards");
    std::printf("first ward line: %s\n", *Lines[0]);

    // 7. A volume that names a ward gets it; a second volume on the same ward is warned about.
    AKCWardVolume Named;
    Named.StubWorld = &World;
    Named.Name = "NamedVolume";
    Named.WardCode = Volume.GetWard().Code;
    World.Actors.push_back(&Named);
    Named.OnConstruction(FTransform{});
    Named.BeginPlay();
    EXPECT(Named.GetWard().Id == Volume.GetWard().Id, "a named ward code is used");
    Named.EndPlay(EEndPlayReason::Destroyed);
    Volume.EndPlay(EEndPlayReason::Destroyed);
    EXPECT(Crowd(Volume).empty(), "the crowd goes when the volume ends");

    std::printf("\n%d checks, %d failed\n", Checks, Fails);
    return Fails ? 1 : 0;
}
