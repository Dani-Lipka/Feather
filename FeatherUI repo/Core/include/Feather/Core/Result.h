#pragma once

#include <expected>

namespace Feather::Core
{
    // Generic reusable alias
    template<typename T, typename E>
    using FResult = std::expected<T, E>;
}