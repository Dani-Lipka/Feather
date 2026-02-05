#include "Framework/Framework.h"

#include <algorithm>

#ifdef FEATHER_PLATFORM_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#endif

namespace Feather::Framework::UI
{
    namespace
    {
        constexpr float kHeaderHeight = 28.0f;

        void DrawWidgetTextStub(Rendering::RenderingContext& rc, const Rect& bounds, const Color& color)
        {
            // TODO: replace this with renderer text drawing once available.
            const Vec2 p0 = { bounds.Min.X + 6.0f, bounds.Min.Y + 8.0f };
            const Vec2 p1 = { std::min(bounds.Max.X - 6.0f, bounds.Min.X + 96.0f), bounds.Min.Y + 8.0f };
            rc.DrawLine(p0, p1, 1.0f, color.WithAlpha(140));
        }
    }

    InputHandler::~InputHandler()
    {
        DetachWindow();
    }

    void InputHandler::AttachWindow(Platform::SystemWindow& window)
    {
        DetachWindow();

        m_Window = &window;
        m_WndProcHook = m_Window->RegisterCallback<Platform::NativeEvent::WndProc>([this]()
        {
            HandleWndProcEvent();
        });
    }

    void InputHandler::DetachWindow()
    {
        if (!m_Window)
            return;

        if (m_WndProcHook != Platform::SystemWindow::INVALID_NATIVE_HANDLE)
        {
            m_Window->UnregisterCallback<Platform::NativeEvent::WndProc>(m_WndProcHook);
            m_WndProcHook = Platform::SystemWindow::INVALID_NATIVE_HANDLE;
        }

        m_Window = nullptr;
    }

    void InputHandler::BeginFrame()
    {
        m_State.MousePressed = false;
        m_State.MouseReleased = false;
    }

    void InputHandler::HandleWndProcEvent()
    {
        if (!m_Window)
            return;

        const auto eventData = m_Window->GetLastWndProcEventData();

#ifdef FEATHER_PLATFORM_WINDOWS
        switch (eventData.Message)
        {
        case WM_MOUSEMOVE:
            m_State.MousePosition = {
                static_cast<float>(GET_X_LPARAM(eventData.LParam)),
                static_cast<float>(GET_Y_LPARAM(eventData.LParam))
            };
            break;
        case WM_LBUTTONDOWN:
            m_State.MouseDown = true;
            m_State.MousePressed = true;
            break;
        case WM_LBUTTONUP:
            m_State.MouseDown = false;
            m_State.MouseReleased = true;
            break;
        default:
            break;
        }
#else
        (void)eventData;
#endif
    }

    Widget::Widget(std::string id, Rect bounds) : m_ID(std::move(id)), m_Bounds(bounds)
    {
    }

    bool Widget::IsHovered(const InputState& input) const
    {
        return m_Visible && m_Enabled && m_Bounds.Contains(input.MousePosition);
    }

    Label::Label(std::string id, Rect bounds, std::string text)
        : Widget(std::move(id), bounds), m_Text(std::move(text))
    {
    }

    void Label::SetText(std::string text)
    {
        m_Text = std::move(text);
    }

    void Label::Update(const InputState&)
    {
    }

    void Label::Draw(Rendering::RenderingContext& rc, const WidgetStyle& style) const
    {
        if (!m_Visible)
            return;

        DrawWidgetTextStub(rc, m_Bounds, style.Text);
    }

    Button::Button(std::string id, Rect bounds, std::string text, ClickCallback onClick)
        : Widget(std::move(id), bounds), m_Text(std::move(text)), m_OnClick(std::move(onClick))
    {
    }

    void Button::Update(const InputState& input)
    {
        m_Hovered = IsHovered(input);

        if (m_Hovered && input.MousePressed)
            m_Pressed = true;

        if (m_Pressed && input.MouseReleased)
        {
            if (m_Hovered && m_OnClick)
                m_OnClick();

            m_Pressed = false;
        }

        if (!input.MouseDown)
            m_Pressed = false;
    }

    void Button::Draw(Rendering::RenderingContext& rc, const WidgetStyle& style) const
    {
        if (!m_Visible)
            return;

        const Color color = m_Pressed ? style.Active : (m_Hovered ? style.Hovered : style.Background);
        rc.DrawFilledRectangle(m_Bounds.Min, m_Bounds.Max, color);
        rc.DrawRectangle(m_Bounds.Min, m_Bounds.Max, 1.0f, style.Border);
        DrawWidgetTextStub(rc, m_Bounds, style.Text);
    }

    Checkbox::Checkbox(std::string id, Rect bounds, std::string text, bool initialValue)
        : Widget(std::move(id), bounds), m_Text(std::move(text)), m_Checked(initialValue)
    {
    }

    void Checkbox::Update(const InputState& input)
    {
        m_Hovered = IsHovered(input);
        if (m_Hovered && input.MousePressed)
            m_Checked = !m_Checked;
    }

    void Checkbox::Draw(Rendering::RenderingContext& rc, const WidgetStyle& style) const
    {
        if (!m_Visible)
            return;

        const float boxSize = m_Bounds.Height();
        const Vec2 boxMin = m_Bounds.Min;
        const Vec2 boxMax = { boxMin.X + boxSize, m_Bounds.Max.Y };

        rc.DrawFilledRectangle(boxMin, boxMax, m_Hovered ? style.Hovered : style.Background);
        rc.DrawRectangle(boxMin, boxMax, 1.0f, style.Border);

        if (m_Checked)
        {
            const Vec2 markA = { boxMin.X + 4.0f, boxMin.Y + boxSize * 0.55f };
            const Vec2 markB = { boxMin.X + boxSize * 0.45f, boxMin.Y + boxSize - 4.0f };
            const Vec2 markC = { boxMax.X - 4.0f, boxMin.Y + 4.0f };
            rc.DrawLine(markA, markB, 2.0f, style.Accent);
            rc.DrawLine(markB, markC, 2.0f, style.Accent);
        }

        const Rect labelRect{ boxMax.X + 6.0f, m_Bounds.Min.Y, m_Bounds.Max.X, m_Bounds.Max.Y };
        DrawWidgetTextStub(rc, labelRect, style.Text);
    }

    Slider::Slider(std::string id, Rect bounds, float minValue, float maxValue, float initialValue)
        : Widget(std::move(id), bounds), m_Min(minValue), m_Max(maxValue), m_Value(std::clamp(initialValue, minValue, maxValue))
    {
    }

    void Slider::Update(const InputState& input)
    {
        m_Hovered = IsHovered(input);

        if (m_Hovered && input.MousePressed)
        {
            m_Dragging = true;
            SetFromMouse(input.MousePosition);
        }

        if (m_Dragging && input.MouseDown)
            SetFromMouse(input.MousePosition);

        if (input.MouseReleased)
            m_Dragging = false;
    }

    void Slider::Draw(Rendering::RenderingContext& rc, const WidgetStyle& style) const
    {
        if (!m_Visible)
            return;

        const float t = (m_Max > m_Min) ? ((m_Value - m_Min) / (m_Max - m_Min)) : 0.0f;
        const Vec2 trackMin{ m_Bounds.Min.X, m_Bounds.Min.Y + (m_Bounds.Height() * 0.4f) };
        const Vec2 trackMax{ m_Bounds.Max.X, m_Bounds.Min.Y + (m_Bounds.Height() * 0.6f) };
        const Vec2 fillMax{ m_Bounds.Min.X + (m_Bounds.Width() * t), trackMax.Y };

        rc.DrawFilledRectangle(trackMin, trackMax, style.Background);
        rc.DrawFilledRectangle(trackMin, fillMax, style.Accent);
        rc.DrawRectangle(trackMin, trackMax, 1.0f, style.Border);

        const float knobX = m_Bounds.Min.X + (m_Bounds.Width() * t);
        rc.DrawFilledRectangle({ knobX - 6.0f, m_Bounds.Min.Y }, { knobX + 6.0f, m_Bounds.Max.Y }, m_Dragging ? style.Active : style.Hovered);
    }

    void Slider::SetFromMouse(const Vec2& mousePosition)
    {
        const float width = std::max(1.0f, m_Bounds.Width());
        const float localX = std::clamp(mousePosition.X - m_Bounds.Min.X, 0.0f, width);
        const float t = localX / width;
        m_Value = m_Min + ((m_Max - m_Min) * t);
    }

    Window::Window(std::string id, Rect bounds, std::string title)
        : Widget(std::move(id), bounds), m_Title(std::move(title))
    {
    }

    void Window::Update(const InputState& input)
    {
        if (!m_Visible)
            return;

        for (auto& child : m_Children)
            child->Update(input);
    }

    void Window::Draw(Rendering::RenderingContext& rc, const WidgetStyle& style) const
    {
        if (!m_Visible)
            return;

        rc.DrawFilledRectangle(m_Bounds.Min, m_Bounds.Max, style.Background.WithAlpha(220));
        rc.DrawRectangle(m_Bounds.Min, m_Bounds.Max, 1.0f, style.Border);

        const Rect header{ m_Bounds.Min.X, m_Bounds.Min.Y, m_Bounds.Max.X, m_Bounds.Min.Y + kHeaderHeight };
        rc.DrawFilledRectangle(header.Min, header.Max, style.Hovered);
        rc.DrawRectangle(header.Min, header.Max, 1.0f, style.Border);
        DrawWidgetTextStub(rc, header, style.Text);

        for (const auto& child : m_Children)
            child->Draw(rc, style);
    }

    UIContext::UIContext(Rendering::RenderingContext& renderingContext)
        : m_RenderingContext(&renderingContext)
    {
    }

    Window& UIContext::CreateWindow(std::string id, Rect bounds, std::string title)
    {
        auto window = std::make_unique<Window>(std::move(id), bounds, std::move(title));
        Window* windowPtr = window.get();
        m_Windows.emplace_back(std::move(window));
        return *windowPtr;
    }

    void UIContext::Update(const InputState& input)
    {
        for (auto& window : m_Windows)
            window->Update(input);
    }

    void UIContext::Draw()
    {
        if (!m_RenderingContext)
            return;

        for (const auto& window : m_Windows)
            window->Draw(*m_RenderingContext, m_Style);
    }
}
