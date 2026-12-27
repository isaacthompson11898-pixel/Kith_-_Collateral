// Stand-ins for the Unreal macros a unity blob defines before any Morpheus code.
#define check(expr) do { if (!(expr)) __builtin_trap(); } while (0)
#define checkf(expr, ...) check(expr)
#define verify(expr) check(expr)
#define ensure(expr) (!!(expr))
#define PI (3.1415926535897932f)
#define HALF_PI (1.57079632679f)
#define TEXT(x) u##x
#define FORCEINLINE inline __attribute__((always_inline))
#define INDEX_NONE (-1)
#define MAX_int32 (2147483647)
#define UE_LOG(...)
#define LIKELY(x) (x)
#define UNLIKELY(x) (x)
#define CONSTEXPR constexpr
#define DEPRECATED(...)
#define PLATFORM_WINDOWS 0
#define PLATFORM_LINUX 1
#define WITH_EDITOR 1
#define UE_BUILD_SHIPPING 0
