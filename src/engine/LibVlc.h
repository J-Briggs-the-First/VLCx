#pragma once

// The one way into libVLC's C API (guardrails/05: only src/engine and the thumbnailer include it).
// MSVC has no ssize_t, which libvlc_media.h uses; MinGW, Linux and Android have it.

#if defined(_MSC_VER) && !defined(VLCX_SSIZE_T_DEFINED)
#define VLCX_SSIZE_T_DEFINED
#include <BaseTsd.h>
typedef SSIZE_T ssize_t;
#endif

#include <vlc/vlc.h>
