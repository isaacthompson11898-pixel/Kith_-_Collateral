#include "Misc/AutomationTest.h"
int main() {
    int fails = 0, checks = 0;
    for (FAutoTest* t : AllTests()) { t->RunTest(FString()); std::printf("%s %s (%d checks)\n", t->Fails ? "FAIL" : "ok  ", t->Name, t->Checks); fails += t->Fails; checks += t->Checks; }
    std::printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
