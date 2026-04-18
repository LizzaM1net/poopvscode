#ifdef __COSMOPOLITAN__
#define _COSMO_SOURCE
#include <libc/dce.h>
#else
    #if defined(_WIN32) || defined(_WIN64)
        #define IsWindows() (1)
    #else
        #define IsWindows() (0)
    #endif

    // Linux
    #if defined(__linux__)
        #define IsLinux() (1)
    #else
        #define IsLinux() (0)
    #endif

    // Apple (macOS / iOS = XNU kernel)
    #if defined(__APPLE__) && defined(__MACH__)
        #define IsXnu() (1)
    #else
        #define IsXnu() (0)
    #endif
#endif