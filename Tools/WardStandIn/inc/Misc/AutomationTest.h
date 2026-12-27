// Stand-in for Unreal's automation test macros: just enough to run KCWardTests.cpp outside the engine.
#pragma once
#include "ue_macros.h"
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
#undef TEXT
#define TEXT(x) x
#define WITH_DEV_AUTOMATION_TESTS 1
struct FString { std::string S; FString() {} FString(const char* c) : S(c) {} };
namespace FMath { template <class T> T Abs(T v) { return v < 0 ? -v : v; } }
namespace EAutomationTestFlags { enum { EditorContext = 1, EngineFilter = 2 }; }
struct FAutoTest {
    const char* Name; int Fails = 0, Checks = 0;
    explicit FAutoTest(const char* N) : Name(N) {}
    virtual ~FAutoTest() {}
    virtual bool RunTest(const FString&) = 0;
    void TestTrue(const char* What, bool B) { ++Checks; if (!B) { ++Fails; std::printf("  FAIL %s: %s\n", Name, What); } }
    void TestFalse(const char* What, bool B) { TestTrue(What, !B); }
    template <class A, class B> void TestEqual(const char* What, const A& a, const B& b) { TestTrue(What, a == b); }
};
inline std::vector<FAutoTest*>& AllTests() { static std::vector<FAutoTest*> v; return v; }
#define IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, Name, Flags) \
    struct Class : FAutoTest { Class() : FAutoTest(Name) { AllTests().push_back(this); } bool RunTest(const FString&) override; }; \
    static Class Class##Instance;
