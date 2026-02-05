#pragma once
#include <type_traits>
#include <compare>
#include <concepts>

namespace Feather::Core
{
    template<typename EnumType>
    concept FlagEnum = std::is_enum_v<EnumType>;

    template<FlagEnum T>
    using FlagType = std::underlying_type_t<T>;

    // Base flag operations for enum values
    template<FlagEnum T>
    [[nodiscard]] constexpr FlagType<T> operator|(T lhs, T rhs) noexcept
    {
        return static_cast<FlagType<T>>(lhs) | static_cast<FlagType<T>>(rhs);
    }

    template<FlagEnum T>
    [[nodiscard]] constexpr FlagType<T> operator&(T lhs, T rhs) noexcept
    {
        return static_cast<FlagType<T>>(lhs) & static_cast<FlagType<T>>(rhs);
    }

    template<FlagEnum T>
    [[nodiscard]] constexpr FlagType<T> operator^(T lhs, T rhs) noexcept
    {
        return static_cast<FlagType<T>>(lhs) ^ static_cast<FlagType<T>>(rhs);
    }

    template<FlagEnum T>
    [[nodiscard]] constexpr FlagType<T> operator~(T flag) noexcept
    {
        return ~static_cast<FlagType<T>>(flag);
    }

    // Mixed operations (FlagType with enum)
    template<FlagEnum T>
    [[nodiscard]] constexpr FlagType<T> operator|(FlagType<T> lhs, T rhs) noexcept
    {
        return lhs | static_cast<FlagType<T>>(rhs);
    }

    template<FlagEnum T>
    [[nodiscard]] constexpr FlagType<T> operator|(T lhs, FlagType<T> rhs) noexcept
    {
        return static_cast<FlagType<T>>(lhs) | rhs;
    }

    template<FlagEnum T>
    [[nodiscard]] constexpr FlagType<T> operator&(FlagType<T> lhs, T rhs) noexcept
    {
        return lhs & static_cast<FlagType<T>>(rhs);
    }

    template<FlagEnum T>
    [[nodiscard]] constexpr FlagType<T> operator&(T lhs, FlagType<T> rhs) noexcept
    {
        return static_cast<FlagType<T>>(lhs) & rhs;
    }

    template<FlagEnum T>
    [[nodiscard]] constexpr FlagType<T> operator^(FlagType<T> lhs, T rhs) noexcept
    {
        return lhs ^ static_cast<FlagType<T>>(rhs);
    }

    template<FlagEnum T>
    [[nodiscard]] constexpr FlagType<T> operator^(T lhs, FlagType<T> rhs) noexcept
    {
        return static_cast<FlagType<T>>(lhs) ^ rhs;
    }

    // Flag utility class
    template<FlagEnum T>
    class Flags
    {
    public:
        using ValueType = FlagType<T>;
        using EnumType = T;

        // Constructors
        constexpr Flags() noexcept = default;
        constexpr Flags(T flag) noexcept : Value(static_cast<ValueType>(flag)) {}
        constexpr Flags(ValueType value) noexcept : Value(value) {}

        // Variadic constructor for multiple flags
        template<typename... Args>
            requires (std::same_as<Args, T> && ...)
        constexpr Flags(T first, Args... rest) noexcept
            : Value(static_cast<ValueType>(first) | (static_cast<ValueType>(rest) | ...)) {
        }

        // Query operations
        [[nodiscard]] constexpr bool HasFlag(this const Flags& self, T flag) noexcept
        {
            return (self.Value & static_cast<ValueType>(flag)) != 0;
        }

        [[nodiscard]] constexpr bool HasAnyFlag(this const Flags& self, ValueType flags) noexcept
        {
            return (self.Value & flags) != 0;
        }

        [[nodiscard]] constexpr bool HasAnyFlag(this const Flags& self, const Flags& other) noexcept
        {
            return (self.Value & other.Value) != 0;
        }

        [[nodiscard]] constexpr bool HasAllFlags(this const Flags& self, ValueType flags) noexcept
        {
            return (self.Value & flags) == flags;
        }

        [[nodiscard]] constexpr bool HasAllFlags(this const Flags& self, const Flags& other) noexcept
        {
            return (self.Value & other.Value) == other.Value;
        }

        [[nodiscard]] constexpr bool IsEmpty(this const Flags& self) noexcept
        {
            return self.Value == 0;
        }

        [[nodiscard]] constexpr bool IsSet(this const Flags& self) noexcept
        {
            return self.Value != 0;
        }

        // Modification operations
        constexpr Flags& SetFlag(this Flags& self, T flag) noexcept
        {
            self.Value |= static_cast<ValueType>(flag);
            return self;
        }

        constexpr Flags& SetFlags(this Flags& self, const Flags& other) noexcept
        {
            self.Value |= other.Value;
            return self;
        }

        constexpr Flags& ClearFlag(this Flags& self, T flag) noexcept
        {
            self.Value &= ~static_cast<ValueType>(flag);
            return self;
        }

        constexpr Flags& ClearFlags(this Flags& self, const Flags& other) noexcept
        {
            self.Value &= ~other.Value;
            return self;
        }

        constexpr Flags& ToggleFlag(this Flags& self, T flag) noexcept
        {
            self.Value ^= static_cast<ValueType>(flag);
            return self;
        }

        constexpr Flags& ToggleFlags(this Flags& self, const Flags& other) noexcept
        {
            self.Value ^= other.Value;
            return self;
        }

        constexpr Flags& Clear(this Flags& self) noexcept
        {
            self.Value = 0;
            return self;
        }

        // Non-modifying operations that return new Flags
        [[nodiscard]] constexpr Flags WithFlag(this const Flags& self, T flag) noexcept
        {
            return Flags(self.Value | static_cast<ValueType>(flag));
        }

        [[nodiscard]] constexpr Flags WithoutFlag(this const Flags& self, T flag) noexcept
        {
            return Flags(self.Value & ~static_cast<ValueType>(flag));
        }

        [[nodiscard]] constexpr Flags Inverted(this const Flags& self) noexcept
        {
            return Flags(~self.Value);
        }

        // Access
        [[nodiscard]] constexpr ValueType GetValue(this const Flags& self) noexcept
        {
            return self.Value;
        }

        // Operators
        constexpr Flags& operator|=(this Flags& self, T flag) noexcept
        {
            return self.SetFlag(flag);
        }

        constexpr Flags& operator|=(this Flags& self, const Flags& other) noexcept
        {
            return self.SetFlags(other);
        }

        constexpr Flags& operator&=(this Flags& self, T flag) noexcept
        {
            self.Value &= static_cast<ValueType>(flag);
            return self;
        }

        constexpr Flags& operator&=(this Flags& self, const Flags& other) noexcept
        {
            self.Value &= other.Value;
            return self;
        }

        constexpr Flags& operator^=(this Flags& self, T flag) noexcept
        {
            return self.ToggleFlag(flag);
        }

        constexpr Flags& operator^=(this Flags& self, const Flags& other) noexcept
        {
            return self.ToggleFlags(other);
        }

        // Binary operators
        [[nodiscard]] constexpr Flags operator|(this const Flags& self, T flag) noexcept
        {
            return Flags(self.Value | static_cast<ValueType>(flag));
        }

        [[nodiscard]] constexpr Flags operator|(this const Flags& self, const Flags& other) noexcept
        {
            return Flags(self.Value | other.Value);
        }

        [[nodiscard]] constexpr Flags operator&(this const Flags& self, T flag) noexcept
        {
            return Flags(self.Value & static_cast<ValueType>(flag));
        }

        [[nodiscard]] constexpr Flags operator&(this const Flags& self, const Flags& other) noexcept
        {
            return Flags(self.Value & other.Value);
        }

        [[nodiscard]] constexpr Flags operator^(this const Flags& self, T flag) noexcept
        {
            return Flags(self.Value ^ static_cast<ValueType>(flag));
        }

        [[nodiscard]] constexpr Flags operator^(this const Flags& self, const Flags& other) noexcept
        {
            return Flags(self.Value ^ other.Value);
        }

        [[nodiscard]] constexpr Flags operator~(this const Flags& self) noexcept
        {
            return Flags(~self.Value);
        }

        // Comparison operators
        constexpr auto operator<=>(this const Flags& self, const Flags& other) noexcept
        {
            return self.Value <=> other.Value;
        }

        constexpr bool operator==(this const Flags& self, const Flags& other) noexcept
        {
            return self.Value == other.Value;
        }

        // Conversion operators
        constexpr explicit operator bool(this const Flags& self) noexcept
        {
            return self.IsSet();
        }

        constexpr explicit operator ValueType(this const Flags& self) noexcept
        {
            return self.Value;
        }

        // Public member for direct access (following your PascalCase convention)
        ValueType Value = 0;
    };

    // Helper function to create flags from multiple enum values
    template<FlagEnum T, typename... Args>
        requires (std::same_as<Args, T> && ...)
    [[nodiscard]] constexpr Flags<T> MakeFlags(T first, Args... rest) noexcept
    {
        return Flags<T>(first, rest...);
    }

    // Helper to check if a value has a specific flag (works with raw values too)
    template<FlagEnum T>
    [[nodiscard]] constexpr bool HasFlag(FlagType<T> value, T flag) noexcept
    {
        return (value & static_cast<FlagType<T>>(flag)) != 0;
    }
}

/*
Usage Examples:

// Define your enum
enum class FileAccess : uint32_t
{
    None = 0,
    Read = 1 << 0,
    Write = 1 << 1,
    Execute = 1 << 2,
    Delete = 1 << 3
};

// Basic usage
Flags<FileAccess> permissions;
permissions.SetFlag(FileAccess::Read);
permissions.SetFlag(FileAccess::Write);

// Or construct with multiple flags
Flags<FileAccess> readWrite(FileAccess::Read, FileAccess::Write);

// Or using helper function
auto allAccess = MakeFlags(FileAccess::Read, FileAccess::Write, FileAccess::Execute, FileAccess::Delete);

// Query operations
bool canRead = permissions.HasFlag(FileAccess::Read);
bool hasAny = permissions.HasAnyFlag(readWrite);
bool hasAll = permissions.HasAllFlags(readWrite);

// Fluent operations
auto newPerms = permissions.WithFlag(FileAccess::Execute).WithoutFlag(FileAccess::Write);

// Operator usage
permissions |= FileAccess::Execute;
permissions &= FileAccess::Read | FileAccess::Write;
permissions ^= FileAccess::Delete;

// Direct value access
uint32_t rawValue = permissions.Value;
bool isSet = static_cast<bool>(permissions);

// Free function usage
bool hasReadFlag = HasFlag(rawValue, FileAccess::Read);
*/