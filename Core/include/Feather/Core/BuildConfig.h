#pragma once

// Platform Detection
#if defined(_WIN32) || defined(_WIN64)
#define FEATHER_PLATFORM_WINDOWS
#elif defined(__linux__)
#define FEATHER_PLATFORM_LINUX
#elif defined(__APPLE__)
#define FEATHER_PLATFORM_MAC
#else
#error "Unsupported platform!"
#endif

// Build Mode (only define if not already defined)
#ifndef FEATHER_DEBUG
#ifdef _DEBUG
#define FEATHER_DEBUG 1
#else
#define FEATHER_DEBUG 0
#endif
#endif