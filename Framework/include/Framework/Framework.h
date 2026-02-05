#pragma once

#include "Feather/Core/Color.h"
#include "Feather/Core/Rect.h"
#include "Feather/Core/SmartPointers.h"
#include "Feather/Platform/SystemWindow.h"
#include "Feather/Rendering/RenderingContext.h"

#include <functional>
#include <string>
#include <vector>

namespace Feather::Framework::UI
{
    struct InputState
    {
        Vec2 MousePosition{};
        bool MouseDown = false;
        bool MousePressed = false;
        bool MouseReleased = false;
    };

    class InputHandler
    {
    public:
        using CallbackHandle = Platform::NativeCallbackHandle;
        ~InputHandler();

        void AttachWindow(Platform::SystemWindow& window);
        void DetachWindow();
        void BeginFrame();

        [[nodiscard]] const InputState& GetState() const noexcept { return m_State; }

    private:
        void HandleWndProcEvent();

    private:
        Platform::SystemWindow* m_Window = nullptr;
        CallbackHandle m_WndProcHook = Platform::SystemWindow::INVALID_NATIVE_HANDLE;
        InputState m_State{};
    };

    struct WidgetStyle
    {
        Color Background = Color(43, 47, 54, 255);
        Color Hovered = Color(58, 64, 72, 255);
        Color Active = Color(78, 84, 92, 255);
        Color Border = Color(118, 128, 140, 255);
        Color Accent = Color(80, 160, 255, 255);
        Color Text = Color(228, 232, 240, 255);
    };

    class Widget
    {
    public:
        explicit Widget(std::string id, Rect bounds);
        virtual ~Widget() = default;

        virtual void Update(const InputState& input) = 0;
        virtual void Draw(Rendering::RenderingContext& renderingContext, const WidgetStyle& style) const = 0;

        [[nodiscard]] const std::string& GetID() const noexcept { return m_ID; }
        [[nodiscard]] bool IsVisible() const noexcept { return m_Visible; }
        [[nodiscard]] bool IsEnabled() const noexcept { return m_Enabled; }
        void SetVisible(bool visible) noexcept { m_Visible = visible; }
        void SetEnabled(bool enabled) noexcept { m_Enabled = enabled; }

    protected:
        [[nodiscard]] bool IsHovered(const InputState& input) const;

    protected:
        std::string m_ID;
        Rect m_Bounds;
        bool m_Visible = true;
        bool m_Enabled = true;
    };

    class Label final : public Widget
    {
    public:
        Label(std::string id, Rect bounds, std::string text);

        void SetText(std::string text);
        void Update(const InputState& input) override;
        void Draw(Rendering::RenderingContext& renderingContext, const WidgetStyle& style) const override;

    private:
        std::string m_Text;
    };

    class Button final : public Widget
    {
    public:
        using ClickCallback = std::function<void()>;

        Button(std::string id, Rect bounds, std::string text, ClickCallback onClick = {});

        void Update(const InputState& input) override;
        void Draw(Rendering::RenderingContext& renderingContext, const WidgetStyle& style) const override;

    private:
        std::string m_Text;
        ClickCallback m_OnClick;
        bool m_Pressed = false;
        bool m_Hovered = false;
    };

    class Checkbox final : public Widget
    {
    public:
        Checkbox(std::string id, Rect bounds, std::string text, bool initialValue = false);

        [[nodiscard]] bool IsChecked() const noexcept { return m_Checked; }

        void Update(const InputState& input) override;
        void Draw(Rendering::RenderingContext& renderingContext, const WidgetStyle& style) const override;

    private:
        std::string m_Text;
        bool m_Checked = false;
        bool m_Hovered = false;
    };

    class Slider final : public Widget
    {
    public:
        Slider(std::string id, Rect bounds, float minValue, float maxValue, float initialValue);

        [[nodiscard]] float GetValue() const noexcept { return m_Value; }

        void Update(const InputState& input) override;
        void Draw(Rendering::RenderingContext& renderingContext, const WidgetStyle& style) const override;

    private:
        void SetFromMouse(const Vec2& mousePosition);

    private:
        float m_Min = 0.0f;
        float m_Max = 1.0f;
        float m_Value = 0.0f;
        bool m_Hovered = false;
        bool m_Dragging = false;
    };

    class Window final : public Widget
    {
    public:
        Window(std::string id, Rect bounds, std::string title);

        template<typename WidgetT, typename... Args>
        WidgetT& EmplaceChild(Args&&... args)
        {
            auto widget = std::make_unique<WidgetT>(std::forward<Args>(args)...);
            WidgetT* widgetPtr = widget.get();
            m_Children.emplace_back(std::move(widget));
            return *widgetPtr;
        }

        void Update(const InputState& input) override;
        void Draw(Rendering::RenderingContext& renderingContext, const WidgetStyle& style) const override;

    private:
        std::string m_Title;
        std::vector<Core::Unique<Widget>> m_Children;
    };

    class UIContext
    {
    public:
        explicit UIContext(Rendering::RenderingContext& renderingContext);

        Window& CreateWindow(std::string id, Rect bounds, std::string title);

        void Update(const InputState& input);
        void Draw();

    private:
        Rendering::RenderingContext* m_RenderingContext = nullptr;
        WidgetStyle m_Style;
        std::vector<Core::Unique<Window>> m_Windows;
    };
}
