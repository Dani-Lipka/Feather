#pragma once

#include <cstdint>
#include <algorithm>
#include <array>

namespace Feather::Core
{
    struct ColorRGB
    {
        uint8_t R, G, B;

        constexpr ColorRGB() noexcept : R(0), G(0), B(0) {}
        constexpr ColorRGB(uint8_t r_, uint8_t g_, uint8_t b_) noexcept
            : R(r_), G(g_), B(b_) {}

        auto operator<=>(const ColorRGB&) const noexcept = default;
    };

    struct ColorRGBA
    {
        uint8_t B, G, R, A;

        constexpr ColorRGBA() noexcept : R(0), G(0), B(0), A(255) {}
        constexpr ColorRGBA(uint8_t r, uint8_t g, uint8_t b, uint8_t a) noexcept
            : R(r), G(g), B(b), A(a) {}

        auto operator<=>(const ColorRGBA&) const noexcept = default;
    };

    struct HSV
    {
        double H, S, V;

        constexpr HSV() noexcept : H(0.0), S(0.0), V(0.0) {}
        constexpr HSV(double h, double s, double v) noexcept : H(h), S(s), V(v) {}

        auto operator<=>(const HSV&) const noexcept = default;
    };

    struct Color
    {

// nonstandard extension used: nameless struct/union -- Bogus error btw shoutout msvc!!!!
#pragma warning( push )
#pragma warning( disable : 4201 )
        union {
            struct {
                uint8_t B, G, R, A;
            };
            uint32_t Value;
        };
#pragma warning( pop )


        constexpr Color() noexcept : B(0), G(0), R(0), A(255) {}
        
        constexpr Color(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) noexcept
            : B(b), G(g), R(r), A(a) {}
        
        constexpr Color(const ColorRGB& rgb, uint8_t a = 255) noexcept
            : B(rgb.B), G(rgb.G), R(rgb.R), A(a) {}

        constexpr Color(const ColorRGBA& rgba) noexcept
            : B(rgba.B), G(rgba.G), R(rgba.R), A(rgba.A) {}

        constexpr Color(uint32_t packed) noexcept : Value(packed) {}

        [[nodiscard]] constexpr ColorRGB ToRGB(this const Color& self) noexcept
        {
            return { self.R, self.G, self.B };
        }

        [[nodiscard]] constexpr ColorRGBA ToRGBA(this const Color& self) noexcept
        {
            return { self.R, self.G, self.B, self.A };
        }

        [[nodiscard]] constexpr HSV ToHSV(this const Color& self) noexcept
        {
            const double r_norm = static_cast<double>(self.R) / 255.0;
            const double g_norm = static_cast<double>(self.G) / 255.0;
            const double b_norm = static_cast<double>(self.B) / 255.0;

            const double cmax = std::max({ r_norm, g_norm, b_norm });
            const double cmin = std::min({ r_norm, g_norm, b_norm });
            const double delta = cmax - cmin;

            double h = 0.0;
            double s = 0.0;
            const double v = cmax;

            if (delta != 0.0) {
                if (cmax == r_norm) {
                    h = 60.0 * (ConstexprFmod((g_norm - b_norm) / delta, 6.0));
                }
                else if (cmax == g_norm) {
                    h = 60.0 * (((b_norm - r_norm) / delta) + 2.0);
                }
                else {
                    h = 60.0 * (((r_norm - g_norm) / delta) + 4.0);
                }

                if (cmax != 0.0) {
                    s = delta / cmax;
                }
            }

            if (h < 0.0) h += 360.0;
            return { h, s, v };
        }

        // Constexpr helper functions
        [[nodiscard]] static constexpr double ConstexprAbs(double x) noexcept
        {
            return x < 0.0 ? -x : x;
        }

        [[nodiscard]] static constexpr double ConstexprFmod(double x, double y) noexcept
        {
            return x - static_cast<long long>(x / y) * y;
        }

        [[nodiscard]] static constexpr Color FromHSV(const HSV& hsv, uint8_t alpha = 255) noexcept
        {
            const double c = hsv.V * hsv.S;
            const double x = c * (1.0 - ConstexprAbs(ConstexprFmod(hsv.H / 60.0, 2.0) - 1.0));
            const double m = hsv.V - c;

            double r_prime = 0.0, g_prime = 0.0, b_prime = 0.0;

            if (hsv.H < 60.0) {
                r_prime = c; g_prime = x; b_prime = 0.0;
            }
            else if (hsv.H < 120.0) {
                r_prime = x; g_prime = c; b_prime = 0.0;
            }
            else if (hsv.H < 180.0) {
                r_prime = 0.0; g_prime = c; b_prime = x;
            }
            else if (hsv.H < 240.0) {
                r_prime = 0.0; g_prime = x; b_prime = c;
            }
            else if (hsv.H < 300.0) {
                r_prime = x; g_prime = 0.0; b_prime = c;
            }
            else {
                r_prime = c; g_prime = 0.0; b_prime = x;
            }

            const auto r_val = static_cast<uint8_t>((r_prime + m) * 255.0 + 0.5);
            const auto g_val = static_cast<uint8_t>((g_prime + m) * 255.0 + 0.5);
            const auto b_val = static_cast<uint8_t>((b_prime + m) * 255.0 + 0.5);

            return Color(r_val, g_val, b_val, alpha);
        }

        // Component modification (PascalCase) - these create new colors with one component changed
        [[nodiscard]] constexpr Color WithAlpha(this const Color& self, uint8_t new_a) noexcept
        {
            Color result = self;
            result.A = new_a;
            return result;
        }

        [[nodiscard]] constexpr Color WithRed(this const Color& self, uint8_t new_r) noexcept
        {
            Color result = self;
            result.R = new_r;
            return result;
        }

        [[nodiscard]] constexpr Color WithGreen(this const Color& self, uint8_t new_g) noexcept
        {
            Color result = self;
            result.G = new_g;
            return result;
        }

        [[nodiscard]] constexpr Color WithBlue(this const Color& self, uint8_t new_b) noexcept
        {
            Color result = self;
            result.B = new_b;
            return result;
        }

        [[nodiscard]] constexpr bool IsOpaque(this const Color& self) noexcept
        {
            return self.A == 255;
        }

        [[nodiscard]] constexpr bool IsTransparent(this const Color& self) noexcept
        {
            return self.A == 0;
        }

        // Blend operations
        [[nodiscard]] static constexpr Color Lerp(const Color& from, const Color& to, double t) noexcept
        {
            t = std::clamp(t, 0.0, 1.0);
            const double inv_t = 1.0 - t;

            return Color(
                static_cast<uint8_t>(from.R * inv_t + to.R * t + 0.5),
                static_cast<uint8_t>(from.G * inv_t + to.G * t + 0.5),
                static_cast<uint8_t>(from.B * inv_t + to.B * t + 0.5),
                static_cast<uint8_t>(from.A * inv_t + to.A * t + 0.5)
            );
        }

        // BlendOver = Alpha compositing - blends this color over a background
        // Takes alpha into account for proper transparency blending
        [[nodiscard]] constexpr Color BlendOver(this const Color& self, const Color& background) noexcept
        {
            if (self.IsOpaque()) return self;
            if (self.IsTransparent()) return background;

            const double src_alpha = self.A / 255.0;
            const double inv_alpha = 1.0 - src_alpha;

            return Color(
                static_cast<uint8_t>(self.R * src_alpha + background.R * inv_alpha + 0.5),
                static_cast<uint8_t>(self.G * src_alpha + background.G * inv_alpha + 0.5),
                static_cast<uint8_t>(self.B * src_alpha + background.B * inv_alpha + 0.5),
                static_cast<uint8_t>(self.A + background.A * inv_alpha + 0.5)
            );
        }

        [[nodiscard]] constexpr std::array<float, 4> ToFloatArray(this const Color& self) noexcept
        {
            return {
                self.R / 255.0f,
                self.G / 255.0f,
                self.B / 255.0f,
                self.A / 255.0f
            };
        }
    
        // Operators
        constexpr bool operator==(const Color& other) const noexcept
        {
            return Value == other.Value;
        }

        constexpr bool operator!=(const Color& other) const noexcept
        {
            return Value != other.Value;
        }

        auto operator<=>(const Color& other) const noexcept
        {
            return Value <=> other.Value;
        }

        constexpr explicit operator uint32_t(this const Color& self) noexcept { return self.Value; }
    };

    namespace Colors 
    {
        // Basic colors
        inline constexpr Color Black{ 0, 0, 0 };
        inline constexpr Color White{ 255, 255, 255 };
        inline constexpr Color Red{ 255, 0, 0 };
        inline constexpr Color Green{ 0, 255, 0 };
        inline constexpr Color Blue{ 0, 0, 255 };
        inline constexpr Color Yellow{ 255, 255, 0 };
        inline constexpr Color Cyan{ 0, 255, 255 };
        inline constexpr Color Magenta{ 255, 0, 255 };

        // Grayscale
        inline constexpr Color Gray{ 128, 128, 128 };
        inline constexpr Color DarkGray{ 64, 64, 64 };
        inline constexpr Color LightGray{ 192, 192, 192 };
        inline constexpr Color Silver{ 192, 192, 192 };

        // Extended colors
        inline constexpr Color Orange{ 255, 165, 0 };
        inline constexpr Color Purple{ 128, 0, 128 };
        inline constexpr Color Pink{ 255, 192, 203 };
        inline constexpr Color Brown{ 165, 42, 42 };
        inline constexpr Color Lime{ 0, 255, 0 };
        inline constexpr Color Navy{ 0, 0, 128 };
        inline constexpr Color Maroon{ 128, 0, 0 };
        inline constexpr Color Olive{ 128, 128, 0 };
        inline constexpr Color Teal{ 0, 128, 128 };
        inline constexpr Color Aqua{ 0, 255, 255 };
        inline constexpr Color Fuchsia{ 255, 0, 255 };

        // Transparency
        inline constexpr Color Transparent{ 0, 0, 0, 0 };

        // Popular web colors
        inline constexpr Color Gold{ 255, 215, 0 };
        inline constexpr Color Indigo{ 75, 0, 130 };
        inline constexpr Color Violet{ 238, 130, 238 };
        inline constexpr Color Coral{ 255, 127, 80 };
        inline constexpr Color Salmon{ 250, 128, 114 };
        inline constexpr Color Khaki{ 240, 230, 140 };
        inline constexpr Color Plum{ 221, 160, 221 };
        inline constexpr Color Turquoise{ 64, 224, 208 };
        inline constexpr Color SkyBlue{ 135, 206, 235 };
        inline constexpr Color ForestGreen{ 34, 139, 34 };
        inline constexpr Color Crimson{ 220, 20, 60 };
        inline constexpr Color SlateGray{ 112, 128, 144 };
    }
}

namespace Feather
{
	using Core::ColorRGBA;
    using Core::ColorRGB;
	using Core::HSV;
    using Core::Color;
	using namespace Core::Colors;
}

/*
Usage Examples:

// Predefined colors (namespace)
Color red = Feather::Core::Colors::Red;
Color blue = Feather::Core::Colors::Blue;
Color transparent_blue = Feather::Core::Colors::Blue.WithAlpha(128);

// Or with using directive
using namespace Feather::Core::Colors;
Color purple = Purple;
Color orange = Orange;

// Direct component access
Color custom(255, 128, 64);
custom.R = 200;              // Direct modification
custom.Alpha = 128;          // Using explicit name

// Conversions
ColorRGB rgb = custom.ToRGB();      // Extract RGB (loses alpha)
ColorRGBA rgba = custom.ToRGBA();   // Extract RGBA (keeps all)
HSV hsv = custom.ToHSV();           // Convert to HSV

// Color manipulation
Color darker = Colors::Red.WithAlpha(128);     // Semi-transparent red
Color blended = Color::Lerp(Colors::Red, Colors::Blue, 0.5);  // Purple
Color composite = Colors::Red.BlendOver(Colors::White);       // Red on white background

// Direct access
uint32_t packed = static_cast<uint32_t>(custom);  // Get packed value
Color from_packed(0xFF0080FF);  // Create from packed ARGB

*/