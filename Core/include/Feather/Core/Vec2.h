#pragma once

#include <cmath>
#include <compare>
#include <concepts>
#include <type_traits>
#include <algorithm>

namespace Feather::Core 
{
    template<typename T = float>
        requires std::floating_point<T> || std::integral<T>
    struct Vec2T
    {
        T X, Y;

        // Default constructor - zero initialize
        constexpr Vec2T() noexcept : X(T{}), Y(T{}) {}
        // Value constructor with automatic type deduction
        template<typename U, typename V>
            requires std::convertible_to<U, T>&& std::convertible_to<V, T>
        constexpr Vec2T(U x_, V y_) noexcept : X(static_cast<T>(x_)), Y(static_cast<T>(y_)) {}

        template<typename U>
            requires std::convertible_to<U, T>
        constexpr explicit Vec2T(U value) noexcept : X(static_cast<T>(value)), Y(static_cast<T>(value)) {}

        // Copy constructor from different type
        template<typename U>
            requires std::convertible_to<U, T>
        constexpr Vec2T(const Vec2T<U>& other) noexcept : X(static_cast<T>(other.X)), Y(static_cast<T>(other.Y)) {}

        // Assignment from different type
        template<typename U>
            requires std::convertible_to<U, T>
        constexpr Vec2T& operator=(const Vec2T<U>& other) noexcept
        {
            X = static_cast<T>(other.X);
            Y = static_cast<T>(other.Y);
            return *this;
        }

        [[nodiscard]] constexpr Vec2T operator+(this const Vec2T& self, const Vec2T& other) noexcept
        {
            return Vec2T(self.X + other.X, self.Y + other.Y);
        }

        [[nodiscard]] constexpr Vec2T operator-(this const Vec2T& self, const Vec2T& other) noexcept
        {
            return Vec2T(self.X - other.X, self.Y - other.Y);
        }

        [[nodiscard]] constexpr Vec2T operator*(this const Vec2T& self, T scalar) noexcept
        {
            return Vec2T(self.X * scalar, self.Y * scalar);
        }

        [[nodiscard]] constexpr Vec2T operator/(this const Vec2T& self, T scalar) noexcept
        {
            if constexpr (std::floating_point<T>) {
                T inv = T{ 1 } / scalar;
                return Vec2T(self.X * inv, self.Y * inv);
            }
            else {
                return Vec2T(self.X / scalar, self.Y / scalar);
            }
        }

        // Unary operators
        [[nodiscard]] constexpr Vec2T operator-(this const Vec2T& self) noexcept
        {
            return Vec2T(-self.X, -self.Y);
        }

        // Compound assignment operators
        constexpr Vec2T& operator+=(this Vec2T& self, const Vec2T& other) noexcept
        {
            self.X += other.X;
            self.Y += other.Y;
            return self;
        }

        constexpr Vec2T& operator-=(this Vec2T& self, const Vec2T& other) noexcept
        {
            self.X -= other.X;
            self.Y -= other.Y;
            return self;
        }

        constexpr Vec2T& operator*=(this Vec2T& self, T scalar) noexcept
        {
            self.X *= scalar;
            self.Y *= scalar;
            return self;
        }

        constexpr Vec2T& operator/=(this Vec2T& self, T scalar) noexcept
        {
            if constexpr (std::floating_point<T>) {
                T inv = T{ 1 } / scalar;
                self.X *= inv;
                self.Y *= inv;
            }
            else {
                self.X /= scalar;
                self.Y /= scalar;
            }
            return self;
        }

        // Comparison operators (C++20 spaceship)
        constexpr auto operator<=>(this const Vec2T& self, const Vec2T& other) noexcept
        {
            if (auto cmp = self.X <=> other.X; cmp != 0) return cmp;
            return self.Y <=> other.Y;
        }

        constexpr bool operator==(this const Vec2T& self, const Vec2T& other) noexcept
        {
            if constexpr (std::floating_point<T>) {
                // For floating point, consider using epsilon comparison in real code
                return self.X == other.X && self.Y == other.Y;
            }
            else {
                return self.X == other.X && self.Y == other.Y;
            }
        }

        // Vector operations
        [[nodiscard]] constexpr T Dot(this const Vec2T& self, const Vec2T& other) noexcept
        {
            return self.X * other.X + self.Y * other.Y;
        }

        [[nodiscard]] constexpr T Cross(this const Vec2T& self, const Vec2T& other) noexcept
        {
            return self.X * other.Y - self.Y * other.X;
        }

        [[nodiscard]] constexpr T LengthSquared(this const Vec2T& self) noexcept
        {
            return self.X * self.X + self.Y * self.Y;
        }

        // Length requires sqrt, so only available for floating point types
        [[nodiscard]] T Length(this const Vec2T& self) noexcept
            requires std::floating_point<T>
        {
            return std::sqrt(self.LengthSquared());
        }

        [[nodiscard]] Vec2T Normalized(this const Vec2T& self) noexcept
            requires std::floating_point<T>
        {
            T len = self.Length();
            if (len == T{ 0 }) return Vec2T{};
            return self / len;
        }

        constexpr Vec2T& Normalize(this Vec2T& self) noexcept
            requires std::floating_point<T>
        {
            T len = self.Length();
            if (len != T{ 0 }) {
                self /= len;
            }
            return self;
        }

        // Distance functions
        [[nodiscard]] constexpr T DistanceSquared(this const Vec2T& self, const Vec2T& other) noexcept
        {
            return (self - other).LengthSquared();
        }

        [[nodiscard]] T Distance(this const Vec2T& self, const Vec2T& other) noexcept
            requires std::floating_point<T>
        {
            return (self - other).Length();
        }

        // Utility functions
        [[nodiscard]] constexpr Vec2T Perpendicular(this const Vec2T& self) noexcept
        {
            return Vec2T(-self.Y, self.X);
        }

        [[nodiscard]] constexpr Vec2T Abs(this const Vec2T& self) noexcept
        {
            return Vec2T(std::abs(self.X), std::abs(self.Y));
        }

        [[nodiscard]] constexpr Vec2T Min(this const Vec2T& self, const Vec2T& other) noexcept
        {
            return Vec2T(std::min(self.X, other.X), std::min(self.Y, other.Y));
        }

        [[nodiscard]] constexpr Vec2T Max(this const Vec2T& self, const Vec2T& other) noexcept
        {
            return Vec2T(std::max(self.X, other.X), std::max(self.Y, other.Y));
        }

        [[nodiscard]] constexpr Vec2T Clamp(this const Vec2T& self, const Vec2T& min_val, const Vec2T& max_val) noexcept
        {
            return Vec2T(std::clamp(self.X, min_val.X, max_val.X),
                std::clamp(self.Y, min_val.Y, max_val.Y));
        }

        // Linear interpolation
        [[nodiscard]] static constexpr Vec2T Lerp(const Vec2T& from, const Vec2T& to, T t) noexcept
            requires std::floating_point<T>
        {
            return from + (to - from) * t;
        }

        // Component access with bounds checking in debug
        [[nodiscard]] constexpr T& operator[](this Vec2T& self, size_t index) noexcept
        {
            return index == 0 ? self.X : self.Y;
        }

        [[nodiscard]] constexpr const T& operator[](this const Vec2T& self, size_t index) noexcept
        {
            return index == 0 ? self.X : self.Y;
        }

        // Conversion to different types
        template<typename U>
        [[nodiscard]] constexpr Vec2T<U> As() const noexcept
        {
            return Vec2T<U>(static_cast<U>(X), static_cast<U>(Y));
        }
    };

    // scalar * vector
    template<typename T, typename U>
        requires std::convertible_to<U, T>
    [[nodiscard]] constexpr Vec2T<T> operator*(U scalar, const Vec2T<T>& vec) noexcept
    {
        return vec * static_cast<T>(scalar);
    }

    // Deduction guides for automatic type deduction
    template<typename T = float, typename U = float>
    Vec2T(T, U) -> Vec2T<std::common_type_t<T, U>>;

    // Single value deduction guide
    template<typename T = float>
    Vec2T(T) -> Vec2T<T>;
}

namespace Feather
{
    using Vec2 = Core::Vec2T<float>;        // Default float version
    using Vec2f = Core::Vec2T<float>;
    using Vec2i = Core::Vec2T<int>;
    using Vec2d = Core::Vec2T<double>;
}

/*
Usage Examples:

// Automatic type deduction
Vec2 int_vec(1, 2);           // Vec2<int> - deduced from integer literals
Vec2 float_vec(1.0f, 2.0f);   // Vec2<float> - deduced from float literals
Vec2 double_vec(1.0, 2.0);    // Vec2<double> - deduced from double literals
Vec2 mixed(1, 2.0f);          // Vec2<float> - common type of int and float

// Even simpler - just numbers without suffixes
Vec2 simple_int(5, 10);       // Vec2<int> - integers deduce to int
Vec2 simple_float(5.5, 10.2); // Vec2<double> - decimals deduce to double

// Explicit types when you need them
Vec2f position(100.0f, 50.0f);
Vec2i pixel_coord(640, 480);
Vec2d precise_pos(3.14159, 2.71828);

// Type conversion
Vec2i int_pos(100, 200);
Vec2f float_pos = int_pos.As<float>();   // Convert to float

// Vector operations
Vec2f velocity(10.0f, 5.0f);
Vec2f acceleration(0.0f, -9.8f);
Vec2f new_velocity = velocity + acceleration * 0.016f;  // dt = 16ms

// Chaining operations
Vec2f normalized = velocity.Normalized();
float distance = position.Distance(target);
Vec2f clamped = position.Clamp(ZeroF, OneF);
*/