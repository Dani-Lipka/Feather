#pragma once

#include "Vec2.h"

namespace Feather::Core
{
    template<typename T = float>
        requires std::floating_point<T> || std::integral<T>
    struct RectT
    {
        Vec2T<T> Min, Max;

        // Constructors
        constexpr RectT() noexcept : Min{}, Max{} {}

        constexpr RectT(const Vec2T<T>& min, const Vec2T<T>& max) noexcept : Min(min), Max(max) {}

        template<typename U, typename V, typename W, typename X>
            requires std::convertible_to<U, T>&& std::convertible_to<V, T>&&
        std::convertible_to<W, T>&& std::convertible_to<X, T>
            constexpr RectT(U x1, V y1, W x2, X y2) noexcept
            : Min(static_cast<T>(x1), static_cast<T>(y1)),
            Max(static_cast<T>(x2), static_cast<T>(y2)) {
        }

        // Position and size constructor
        template<typename U, typename V>
            requires std::convertible_to<U, T>&& std::convertible_to<V, T>
        constexpr RectT(const Vec2T<T>& position, U width, V height) noexcept
            : Min(position),
            Max(position.X + static_cast<T>(width), position.Y + static_cast<T>(height)) {
        }

        // Copy constructor from different type
        template<typename U>
            requires std::convertible_to<U, T>
        constexpr RectT(const RectT<U>& other) noexcept
            : Min(other.Min), Max(other.Max) {
        }

        // Factory methods for different creation patterns
        [[nodiscard]] static constexpr RectT FromPositionSize(const Vec2T<T>& position, const Vec2T<T>& size) noexcept
        {
            return RectT(position, position + size);
        }

        [[nodiscard]] static constexpr RectT FromCenterSize(const Vec2T<T>& center, const Vec2T<T>& size) noexcept
        {
            Vec2T<T> half_size = size / T{ 2 };
            return RectT(center - half_size, center + half_size);
        }

        [[nodiscard]] static constexpr RectT FromPoints(const Vec2T<T>& p1, const Vec2T<T>& p2) noexcept
        {
            return RectT(
                Vec2T<T>(std::min(p1.X, p2.X), std::min(p1.Y, p2.Y)),
                Vec2T<T>(std::max(p1.X, p2.X), std::max(p1.Y, p2.Y))
            );
        }

        // Properties
        [[nodiscard]] constexpr Vec2T<T> Size(this const RectT& self) noexcept
        {
            return self.Max - self.Min;
        }

        [[nodiscard]] constexpr T Width(this const RectT& self) noexcept
        {
            return self.Max.X - self.Min.X;
        }

        [[nodiscard]] constexpr T Height(this const RectT& self) noexcept
        {
            return self.Max.Y - self.Min.Y;
        }

        [[nodiscard]] constexpr Vec2T<T> Center(this const RectT& self) noexcept
        {
            return (self.Min + self.Max) / T{ 2 };
        }

        [[nodiscard]] constexpr T Area(this const RectT& self) noexcept
        {
            Vec2T<T> size = self.Size();
            return size.X * size.Y;
        }

        [[nodiscard]] constexpr T Perimeter(this const RectT& self) noexcept
        {
            Vec2T<T> size = self.Size();
            return T{ 2 } *(size.X + size.Y);
        }

        // Corner access
        [[nodiscard]] constexpr Vec2T<T> TopLeft(this const RectT& self) noexcept
        {
            return Vec2T<T>(self.Min.X, self.Max.Y);
        }

        [[nodiscard]] constexpr Vec2T<T> TopRight(this const RectT& self) noexcept
        {
            return self.Max;
        }

        [[nodiscard]] constexpr Vec2T<T> BottomLeft(this const RectT& self) noexcept
        {
            return self.Min;
        }

        [[nodiscard]] constexpr Vec2T<T> BottomRight(this const RectT& self) noexcept
        {
            return Vec2T<T>(self.Max.X, self.Min.Y);
        }

        // Validation and normalization
        [[nodiscard]] constexpr bool IsValid(this const RectT& self) noexcept
        {
            return self.Min.X <= self.Max.X && self.Min.Y <= self.Max.Y;
        }

        [[nodiscard]] constexpr bool IsEmpty(this const RectT& self) noexcept
        {
            return self.Min.X >= self.Max.X || self.Min.Y >= self.Max.Y;
        }

        [[nodiscard]] constexpr RectT Normalized(this const RectT& self) noexcept
        {
            return RectT::FromPoints(self.Min, self.Max);
        }

        constexpr RectT& Normalize(this RectT& self) noexcept
        {
            if (self.Min.X > self.Max.X) std::swap(self.Min.X, self.Max.X);
            if (self.Min.Y > self.Max.Y) std::swap(self.Min.Y, self.Max.Y);
            return self;
        }

        // Containment tests
        [[nodiscard]] constexpr bool Contains(this const RectT& self, const Vec2T<T>& point) noexcept
        {
            return point.X >= self.Min.X && point.X <= self.Max.X &&
                point.Y >= self.Min.Y && point.Y <= self.Max.Y;
        }

        [[nodiscard]] constexpr bool Contains(this const RectT& self, const RectT& other) noexcept
        {
            return self.Contains(other.Min) && self.Contains(other.Max);
        }

        [[nodiscard]] constexpr bool Intersects(this const RectT& self, const RectT& other) noexcept
        {
            return !(self.Max.X < other.Min.X || self.Min.X > other.Max.X ||
                self.Max.Y < other.Min.Y || self.Min.Y > other.Max.Y);
        }

        // RectTangle operations
        [[nodiscard]] constexpr RectT Union(this const RectT& self, const RectT& other) noexcept
        {
            return RectT(
                Vec2T<T>(std::min(self.Min.X, other.Min.X), std::min(self.Min.Y, other.Min.Y)),
                Vec2T<T>(std::max(self.Max.X, other.Max.X), std::max(self.Max.Y, other.Max.Y))
            );
        }

        [[nodiscard]] constexpr RectT Intersection(this const RectT& self, const RectT& other) noexcept
        {
            RectT result(
                Vec2T<T>(std::max(self.Min.X, other.Min.X), std::max(self.Min.Y, other.Min.Y)),
                Vec2T<T>(std::min(self.Max.X, other.Max.X), std::min(self.Max.Y, other.Max.Y))
            );
            return result.IsValid() ? result : RectT{};
        }

        // Transformation methods
        [[nodiscard]] constexpr RectT Translate(this const RectT& self, const Vec2T<T>& offset) noexcept
        {
            return RectT(self.Min + offset, self.Max + offset);
        }

        [[nodiscard]] constexpr RectT Scale(this const RectT& self, T factor) noexcept
        {
            Vec2T<T> center = self.Center();
            Vec2T<T> size = self.Size() * factor;
            return RectT::FromCenterSize(center, size);
        }

        [[nodiscard]] constexpr RectT Scale(this const RectT& self, const Vec2T<T>& factors) noexcept
        {
            Vec2T<T> center = self.Center();
            Vec2T<T> size = Vec2T<T>(self.Width() * factors.X, self.Height() * factors.Y);
            return RectT::FromCenterSize(center, size);
        }

        [[nodiscard]] constexpr RectT Expand(this const RectT& self, T amount) noexcept
        {
            return RectT(self.Min - Vec2T<T>(amount, amount), self.Max + Vec2T<T>(amount, amount));
        }

        [[nodiscard]] constexpr RectT Expand(this const RectT& self, const Vec2T<T>& amount) noexcept
        {
            return RectT(self.Min - amount, self.Max + amount);
        }

        [[nodiscard]] constexpr RectT Contract(this const RectT& self, T amount) noexcept
        {
            return self.Expand(-amount);
        }

        [[nodiscard]] constexpr RectT Contract(this const RectT& self, const Vec2T<T>& amount) noexcept
        {
            return self.Expand(-amount);
        }

        // Clamping
        [[nodiscard]] constexpr Vec2T<T> ClampPoint(this const RectT& self, const Vec2T<T>& point) noexcept
        {
            return Vec2T<T>(
                std::clamp(point.X, self.Min.X, self.Max.X),
                std::clamp(point.Y, self.Min.Y, self.Max.Y)
            );
        }

        // Distance functions (for floating point only)
        [[nodiscard]] T DistanceToPoint(this const RectT& self, const Vec2T<T>& point) noexcept
            requires std::floating_point<T>
        {
            if (self.Contains(point)) return T{ 0 };

            Vec2T<T> clamped = self.ClampPoint(point);
            return point.Distance(clamped);
        }

        // Comparison operators
        constexpr auto operator<=>(this const RectT& self, const RectT& other) noexcept
        {
            if (auto cmp = self.Min <=> other.Min; cmp != 0) return cmp;
            return self.Max <=> other.Max;
        }

        constexpr bool operator==(this const RectT& self, const RectT& other) noexcept
        {
            return self.Min == other.Min && self.Max == other.Max;
        }

        // Conversion to different types
        template<typename U>
        [[nodiscard]] constexpr RectT<U> As() const noexcept
        {
            return RectT<U>(Min.template As<U>(), Max.template As<U>());
        }
    };

    template<typename T, typename U, typename V, typename W>
    RectT(T, U, V, W) -> RectT<std::common_type_t<T, U, V, W>>;

    template<typename T>
    RectT(const Vec2T<T>&, const Vec2T<T>&) -> RectT<T>;
}

namespace Feather
{
    using Rect = Core::RectT<float>;        // Default float version
    using Rectf = Core::RectT<float>;
    using Recti = Core::RectT<int>;
    using Rectd = Core::RectT<double>;
}

/*
Usage Examples:

// Automatic type deduction
Rect int_rect(0, 0, 100, 200);           // Rect<int>
Rect float_rect(0.0f, 0.0f, 100.5f, 200.7f);  // Rect<float>

// Explicit types
Rectf window_rect(100.0f, 50.0f, 800.0f, 600.0f);
Recti pixel_rect(10, 20, 110, 120);

// Factory methods
Rectf centered = Rectf::FromCenterSize({400, 300}, {200, 100});
Rectf from_pos_size = Rectf::FromPositionSize({50, 50}, {150, 100});

// Properties
Vec2f size = window_rect.Size();
float area = window_rect.Area();
Vec2f center = window_rect.Center();

// Containment and intersection
bool contains_point = window_rect.Contains({150, 75});
bool intersects = window_rect.Intersects(other_rect);
Rectf union_rect = window_rect.Union(other_rect);
Rectf intersection = window_rect.Intersection(other_rect);

// Transformations
Rectf moved = window_rect.Translate({10, 10});
Rectf scaled = window_rect.Scale(2.0f);
Rectf expanded = window_rect.Expand(5.0f);

// Corner access
Vec2f top_left = window_rect.TopLeft();
Vec2f bottom_right = window_rect.BottomRight();

// Predefined rectangles
using namespace Feather::Core::Rectangles;
Rectf unit_square = UnitF;
Recti screen_area = ScreenI;

// Type conversion
Recti int_version = window_rect.As<int>();
*/