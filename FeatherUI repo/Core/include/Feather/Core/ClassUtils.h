#pragma once

#include <memory>

#define FEATHER_DISABLE_COPY(ClassName) \
    ClassName(const ClassName&) = delete; \
    ClassName& operator=(const ClassName&) = delete

// Disable move constructor and move assignment  
#define FEATHER_DISABLE_MOVE(ClassName) \
    ClassName(ClassName&&) = delete; \
    ClassName& operator=(ClassName&&) = delete

// Disable both copy and move (most restrictive)
#define FEATHER_DISABLE_COPY_AND_MOVE(ClassName) \
    FEATHER_DISABLE_COPY(ClassName); \
    FEATHER_DISABLE_MOVE(ClassName)