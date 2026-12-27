// A tiny stand-in for the parts of Unreal the ward code uses, so it can compile and run outside the engine.
// It checks the code's own logic and syntax, not the real Unreal API. The world is a list of static boxes.
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#define UCLASS(...)
#define USTRUCT(...)
#define UENUM(...)
#define UPROPERTY(...)
#define UFUNCTION(...)
#define KITHCOLLATERAL_API
#define GENERATED_SUPER UObject
#define GENERATED_BODY() public: using Super = GENERATED_SUPER; static UClass* StaticClass() { static UClass C; return &C; } public:
#define TEXT(x) x
#define THIRD_PARTY_INCLUDES_START
#define THIRD_PARTY_INCLUDES_END
#define UE_BUILD_SHIPPING 0
#define SCENE_QUERY_STAT(x) #x
#define UTF8_TO_TCHAR(x) (x)
#define TCHAR_TO_UTF8(x) (x)
#define UE_LOG(Cat, Verb, Fmt, ...) (std::printf("[%s] " Fmt "\n", #Verb, ##__VA_ARGS__))
#define check(x) do { if (!(x)) std::abort(); } while (0)
using TCHAR = char;
using int32 = int32_t; using int64 = long long; using uint8 = uint8_t; using uint32 = uint32_t; using uint64 = uint64_t;  // int64 as Unreal defines it
constexpr int32 MAX_int32 = 2147483647;

struct UClass {};
template <class T> struct TObjectPtr {
    T* P = nullptr;
    TObjectPtr() {}
    TObjectPtr(T* In) : P(In) {}
    operator T*() const { return P; }
    T* operator->() const { return P; }
    explicit operator bool() const { return P != nullptr; }
};
template <class T> struct TSubclassOf {
    UClass* C = nullptr;
    TSubclassOf() {}
    TSubclassOf(UClass* In) : C(In) {}
    operator UClass*() const { return C; }
    bool operator!() const { return !C; }
};
template <class T> struct TArray : std::vector<T> {
    using std::vector<T>::vector;
    int32 Num() const { return int32(this->size()); }
    void Add(const T& V) { this->push_back(V); }
    void Reset() { this->clear(); }
};
template <class T, class D = std::default_delete<T>> struct TUniquePtr : std::unique_ptr<T, D> {
    void Reset(T* P = nullptr) { this->reset(P); }
};

struct FString {
    std::string S;
    FString() {}
    FString(const char* C) : S(C ? C : "") {}
    FString(const std::string& In) : S(In) {}
    const char* operator*() const { return S.c_str(); }
    bool IsEmpty() const { return S.empty(); }
    FString ToLower() const { std::string L = S; for (char& c : L) c = char(std::tolower(c)); return L; }
    bool operator==(const FString& O) const { return S == O.S; }
    bool operator!=(const FString& O) const { return S != O.S; }
    FString& operator+=(const FString& O) { S += O.S; return *this; }
    friend FString operator+(const FString& A, const FString& B) { return A.S + B.S; }
    friend FString operator+(const char* A, const FString& B) { return std::string(A) + B.S; }
    static FString Printf(const char* Fmt, ...) {
        char Buf[2048]; va_list A; va_start(A, Fmt); std::vsnprintf(Buf, sizeof Buf, Fmt, A); va_end(A); return FString(Buf);
    }
};
struct FText { std::string S; static FText FromString(const FString& In) { return FText{In.S}; } };
struct FCString { static int32 Atoi(const char* C) { return std::atoi(C); } static int64 Atoi64(const char* C) { return std::atoll(C); } };

struct FVector;
struct FRotator { float Pitch = 0, Yaw = 0, Roll = 0; FRotator() {} FRotator(float P, float Y, float R) : Pitch(P), Yaw(Y), Roll(R) {} FVector Vector() const; };
struct FVector {
    double X = 0, Y = 0, Z = 0;
    FVector() {}
    FVector(double In) : X(In), Y(In), Z(In) {}
    FVector(double InX, double InY, double InZ) : X(InX), Y(InY), Z(InZ) {}
    static const FVector ZeroVector;
    FVector operator+(const FVector& O) const { return {X + O.X, Y + O.Y, Z + O.Z}; }
    FVector operator-(const FVector& O) const { return {X - O.X, Y - O.Y, Z - O.Z}; }
    FVector operator*(double S) const { return {X * S, Y * S, Z * S}; }
    FVector operator/(double S) const { return {X / S, Y / S, Z / S}; }
    double Size() const { return std::sqrt(X * X + Y * Y + Z * Z); }
    double Size2D() const { return std::sqrt(X * X + Y * Y); }
    FVector GetSafeNormal() const { const double L = Size(); return L > 1e-8 ? *this / L : FVector(); }
    FVector GetSafeNormal2D() const { const double L = Size2D(); return L > 1e-8 ? FVector(X / L, Y / L, 0) : FVector(); }
    FRotator Rotation() const { return FRotator(0.f, float(std::atan2(Y, X) * 57.29577951), 0.f); }
    static double DotProduct(const FVector& A, const FVector& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
};
inline const FVector FVector::ZeroVector(0.0);
inline FVector FRotator::Vector() const {
    const double P = Pitch / 57.29577951, Yw = Yaw / 57.29577951;
    return FVector(std::cos(P) * std::cos(Yw), std::cos(P) * std::sin(Yw), std::sin(P));
}
struct FVector2D { double X = 0, Y = 0; FVector2D() {} FVector2D(double InX, double InY) : X(InX), Y(InY) {} };
/** Translation only: the test never rotates or scales the volume. */
struct FTransform {
    FVector T;
    FVector TransformPosition(const FVector& P) const { return P + T; }
    FVector InverseTransformPosition(const FVector& P) const { return P - T; }
};
struct FLinearColor { float R = 0, G = 0, B = 0; FLinearColor(float InR, float InG, float InB) : R(InR), G(InG), B(InB) {} };
struct FColor { uint8 R = 0, G = 0, B = 0; FColor(uint8 InR, uint8 InG, uint8 InB) : R(InR), G(InG), B(InB) {} };

namespace FMath {
template <class T> T Max(T A, T B) { return A > B ? A : B; }
template <class T> T Min(T A, T B) { return A < B ? A : B; }
template <class T> T Clamp(T V, T Lo, T Hi) { return V < Lo ? Lo : V > Hi ? Hi : V; }
template <class T> T Abs(T V) { return V < 0 ? -V : V; }
inline int32 RoundToInt(double V) { return int32(std::lround(V)); }
}
inline uint32 GetTypeHash(int32 V) { return uint32(V); }
inline uint32 HashCombine(uint32 A, uint32 B) { return A ^ (B + 0x9e3779b9u + (A << 6) + (A >> 2)); }
struct FRandomStream {
    uint32 Seed = 0;
    void Initialize(int32 In) { Seed = uint32(In); }
    float FRand() { Seed = Seed * 196314165u + 907633515u; return float(Seed >> 8) / float(1u << 24); }
    float FRandRange(double Lo, double Hi) { return float(Lo + (Hi - Lo) * FRand()); }
};

enum class ECollisionEnabled { NoCollision, QueryOnly, QueryAndPhysics };
enum ECollisionChannel { ECC_WorldStatic };
enum EHorizTextAligment { EHTA_Center };
enum EObjectFlags { RF_NoFlags = 0, RF_Transient = 1 };
inline EObjectFlags& operator|=(EObjectFlags& A, EObjectFlags B) { A = EObjectFlags(A | B); return A; }
enum class ESpawnActorCollisionHandlingMethod { AlwaysSpawn, AdjustIfPossibleButDontSpawnIfColliding };
namespace EEndPlayReason { enum Type { Destroyed, EndPlayInEditor }; }
struct UCollisionProfile { static constexpr const char* Pawn_ProfileName = "Pawn"; static constexpr const char* BlockAll_ProfileName = "BlockAll"; };

class UObject { public: virtual ~UObject() {} };
class UStaticMesh : public UObject {};
class UMaterialInterface : public UObject {};
class UMaterialInstanceDynamic : public UMaterialInterface {
public:
    std::map<std::string, FLinearColor> Vectors;
    void SetVectorParameterValue(const char* Name, const FLinearColor& C) { Vectors.erase(Name); Vectors.emplace(Name, C); }
};
namespace ConstructorHelpers {
template <class T> struct FObjectFinder { T* Object; FObjectFinder(const char*) { static T Shared; Object = &Shared; } bool Succeeded() const { return true; } };
}

class AActor;
class USceneComponent : public UObject {
public:
    AActor* Owner = nullptr;
    USceneComponent* Parent = nullptr;
    FVector Relative;
    bool bHidden = false;
    void SetupAttachment(USceneComponent* P) { Parent = P; }
    void SetRelativeLocation(const FVector& L) { Relative = L; }
    void SetRelativeScale3D(const FVector&) {}
    void SetHiddenInGame(bool B) { bHidden = B; }
    void SetCollisionEnabled(ECollisionEnabled) {}
    void SetCollisionProfileName(const char*) {}
    FTransform GetComponentTransform() const;
};
class UBoxComponent : public USceneComponent { public: FVector Extent; void SetBoxExtent(const FVector& E) { Extent = E; } };
class UCapsuleComponent : public USceneComponent {
public:
    float Radius = 0, HalfHeight = 0;
    void InitCapsuleSize(float R, float H) { Radius = R; HalfHeight = H; }
    float GetScaledCapsuleHalfHeight() const { return HalfHeight; }
};
class UStaticMeshComponent : public USceneComponent {
public:
    UStaticMesh* Mesh = nullptr;
    UMaterialInstanceDynamic Dynamic;
    void SetStaticMesh(UStaticMesh* M) { Mesh = M; }
    UMaterialInterface* GetMaterial(int32) { return Mesh ? &Dynamic : nullptr; }
    UMaterialInstanceDynamic* CreateDynamicMaterialInstance(int32) { return &Dynamic; }
};
class UTextRenderComponent : public USceneComponent {
public:
    std::string Text; FColor Colour{0, 0, 0};
    void SetHorizontalAlignment(EHorizTextAligment) {}
    void SetWorldSize(float) {}
    void SetText(const FText& T) { Text = T.S; }
    void SetTextRenderColor(const FColor& C) { Colour = C; }
};

struct FQuat { static const FQuat Identity; };
inline const FQuat FQuat::Identity{};
struct FCollisionShape { float R = 0, H = 0; static FCollisionShape MakeCapsule(float InR, float InH) { return {InR, InH}; } };
struct FHitResult { bool bBlockingHit = false; FVector ImpactPoint; FVector ImpactNormal; };
struct FCollisionQueryParams {
    std::vector<const AActor*> Ignored;
    FCollisionQueryParams(const char*, bool, const AActor* Ignore) { Ignored.push_back(Ignore); }
    void AddIgnoredActor(const AActor* A) { Ignored.push_back(A); }
};
struct FActorSpawnParameters { AActor* Owner = nullptr; EObjectFlags ObjectFlags = RF_NoFlags; ESpawnActorCollisionHandlingMethod SpawnCollisionHandlingOverride{}; };

class UGameInstance;
struct FBoxStatic { FVector Min, Max; };
class FTimerManager {
public:
    std::vector<std::function<void()>> Next;
    template <class T> void SetTimerForNextTick(T* Obj, void (T::*Fn)()) { Next.push_back([Obj, Fn] { (Obj->*Fn)(); }); }
    void RunNext() { auto Now = std::move(Next); Next.clear(); for (auto& F : Now) F(); }
};
class UWorld : public UObject {
public:
    std::vector<FBoxStatic> Statics;
    std::vector<AActor*> Actors;
    UGameInstance* Game = nullptr;
    FTimerManager Timers;
    UGameInstance* GetGameInstance() const { return Game; }
    /** First static box the segment enters; hits from inside a box are ignored, as in Unreal. */
    bool LineTraceSingleByChannel(FHitResult& Hit, const FVector& A, const FVector& B, ECollisionChannel, const FCollisionQueryParams&) const {
        double Best = 2.0;
        FVector Normal;
        const double D[3] = {B.X - A.X, B.Y - A.Y, B.Z - A.Z}, O[3] = {A.X, A.Y, A.Z};
        for (const FBoxStatic& Box : Statics) {
            const double Lo[3] = {Box.Min.X, Box.Min.Y, Box.Min.Z}, Hi[3] = {Box.Max.X, Box.Max.Y, Box.Max.Z};
            double T0 = 0, T1 = 1; int Axis = -1; double Sign = 0; bool Inside = true, Miss = false;
            for (int i = 0; i < 3 && !Miss; ++i) {
                if (O[i] < Lo[i] || O[i] > Hi[i]) Inside = false;
                if (std::abs(D[i]) < 1e-12) { if (O[i] < Lo[i] || O[i] > Hi[i]) Miss = true; continue; }
                double Ta = (Lo[i] - O[i]) / D[i], Tb = (Hi[i] - O[i]) / D[i];
                double S = -1;
                if (Ta > Tb) { std::swap(Ta, Tb); S = 1; }
                if (Ta > T0) { T0 = Ta; Axis = i; Sign = D[i] > 0 ? -1 : 1; (void)S; }
                T1 = std::min(T1, Tb);
                if (T0 > T1) Miss = true;
            }
            if (Miss || Inside || Axis < 0 || T0 >= Best) continue;
            Best = T0;
            Normal = FVector(Axis == 0 ? Sign : 0, Axis == 1 ? Sign : 0, Axis == 2 ? Sign : 0);
        }
        if (Best > 1.0) return false;
        Hit.bBlockingHit = true;
        Hit.ImpactPoint = A + (B - A) * Best;
        Hit.ImpactNormal = Normal;
        return true;
    }
    /** The capsule as a box: true if it overlaps any static box. */
    bool OverlapAnyTestByChannel(const FVector& P, const FQuat&, ECollisionChannel, const FCollisionShape& C, const FCollisionQueryParams&) const {
        for (const FBoxStatic& B : Statics)
            if (P.X + C.R > B.Min.X && P.X - C.R < B.Max.X && P.Y + C.R > B.Min.Y && P.Y - C.R < B.Max.Y && P.Z + C.H > B.Min.Z && P.Z - C.H < B.Max.Z) return true;
        return false;
    }
    template <class T> T* SpawnActor(UClass*, const FVector& Where, const FRotator&, const FActorSpawnParameters&);
};

class AActor : public UObject {
public:
    struct FTick { bool bCanEverTick = false; float TickInterval = 0; } PrimaryActorTick;
    USceneComponent* RootComponent = nullptr;
    UWorld* StubWorld = nullptr;
    std::string Name = "Actor";
    FVector Location;
    bool bDestroyed = false;
    std::vector<std::unique_ptr<USceneComponent>> Owned;
    using Super = UObject;
    static UClass* StaticClass() { static UClass C; return &C; }
    template <class T> T* CreateDefaultSubobject(const char*) { auto P = std::make_unique<T>(); P->Owner = this; T* Raw = P.get(); Owned.push_back(std::move(P)); return Raw; }
    UWorld* GetWorld() const { return StubWorld; }
    UGameInstance* GetGameInstance() const { return StubWorld ? StubWorld->Game : nullptr; }
    FTimerManager& GetWorldTimerManager() const { return StubWorld->Timers; }
    FVector GetActorLocation() const { return Location; }
    FTransform GetActorTransform() const { return FTransform{Location}; }
    bool SetActorRotation(const FRotator&) { return true; }
    /** Sweeps a 35 cm wide point: blocked if the new spot is inside a static box. */
    bool SetActorLocation(const FVector& To, bool bSweep, FHitResult* Hit) {
        if (bSweep && StubWorld)
            for (const FBoxStatic& B : StubWorld->Statics)
                if (To.X > B.Min.X - 35 && To.X < B.Max.X + 35 && To.Y > B.Min.Y - 35 && To.Y < B.Max.Y + 35 && To.Z - 90 < B.Max.Z - 1 && To.Z + 90 > B.Min.Z) {
                    if (Hit) Hit->bBlockingHit = true;
                    return false;
                }
        Location = To;
        return true;
    }
    FString GetName() const { return FString(Name); }
    void Destroy() { bDestroyed = true; }
    virtual void OnConstruction(const FTransform&) {}
    virtual void BeginPlay() {}
    virtual void EndPlay(const EEndPlayReason::Type) {}
    virtual void Tick(float) {}
};
inline FTransform USceneComponent::GetComponentTransform() const { return FTransform{(Owner ? Owner->Location : FVector()) + Relative}; }
inline bool IsValid(const AActor* A) { return A && !A->bDestroyed; }

template <class T> T* UWorld::SpawnActor(UClass*, const FVector& Where, const FRotator&, const FActorSpawnParameters&) {
    T* A = new T();
    A->StubWorld = this;
    A->Location = Where;
    A->Name = "Agent" + std::to_string(Actors.size());
    Actors.push_back(A);
    return A;
}
template <class T> class TActorIterator {
    std::vector<T*> Found; size_t I = 0;
public:
    explicit TActorIterator(UWorld* W) { for (AActor* A : W->Actors) if (T* C = dynamic_cast<T*>(A)) if (!A->bDestroyed) Found.push_back(C); }
    explicit operator bool() const { return I < Found.size(); }
    void operator++() { ++I; }
    T* operator*() const { return Found[I]; }
    T* operator->() const { return Found[I]; }
};

class USubsystem : public UObject { public: virtual void Deinitialize() {} };
class UGameInstanceSubsystem : public USubsystem {};
class UGameInstance : public UObject {
public:
    std::vector<std::unique_ptr<USubsystem>> Subs;
    template <class T> T* GetSubsystem() { for (auto& S : Subs) if (T* C = dynamic_cast<T*>(S.get())) return C; Subs.push_back(std::make_unique<T>()); return static_cast<T*>(Subs.back().get()); }
};
class APlayerCameraManager : public UObject {
public:
    FVector Loc; FRotator Rot;
    FVector GetCameraLocation() const { return Loc; }
    FRotator GetCameraRotation() const { return Rot; }
};
inline APlayerCameraManager& TheCamera() { static APlayerCameraManager C; return C; }
struct UGameplayStatics { static APlayerCameraManager* GetPlayerCameraManager(const UObject*, int32) { return &TheCamera(); } };

// Console commands: kept by name so the test can run them.
using FConsoleCommandWithWorldAndArgsFn = std::function<void(const TArray<FString>&, UWorld*)>;
using FConsoleCommandWithWorldFn = std::function<void(UWorld*)>;
inline std::map<std::string, FConsoleCommandWithWorldAndArgsFn>& Commands() { static std::map<std::string, FConsoleCommandWithWorldAndArgsFn> M; return M; }
struct FConsoleCommandWithWorldAndArgsDelegate { FConsoleCommandWithWorldAndArgsFn F; template <class L> static FConsoleCommandWithWorldAndArgsDelegate CreateLambda(L In) { return {In}; } };
struct FConsoleCommandWithWorldDelegate { FConsoleCommandWithWorldFn F; template <class L> static FConsoleCommandWithWorldDelegate CreateLambda(L In) { return {In}; } };
struct FAutoConsoleCommandWithWorldAndArgs { FAutoConsoleCommandWithWorldAndArgs(const char* N, const char*, FConsoleCommandWithWorldAndArgsDelegate D) { Commands()[N] = D.F; } };
struct FAutoConsoleCommandWithWorld { FAutoConsoleCommandWithWorld(const char* N, const char*, FConsoleCommandWithWorldDelegate D) { auto F = D.F; Commands()[N] = [F](const TArray<FString>&, UWorld* W) { F(W); }; } };
