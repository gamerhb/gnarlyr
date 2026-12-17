#pragma once

#if defined(ECHO_DEVICE_OVERLAYS) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("Oz")
#endif
