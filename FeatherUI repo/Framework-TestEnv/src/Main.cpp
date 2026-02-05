#include "Feather/Core/Application.h"
#include "Feather/Core/Logger.h"
#include "Feather/Platform/EntryPoint.h"
#include "Feather/Platform/Window.h"
#include "Feather/Renderer.h"
#include "Framework/Framework.h"

#include <memory>

using namespace Feather;
using namespace Feather::Core;
using namespace Feather::Platform;
using namespace Feather::Rendering;
using Feather::Framework::UI::Button;
using Feather::Framework::UI::Checkbox;
using Feather::Framework::UI::InputHandler;
using Feather::Framework::UI::Label;
using Feather::Framework::UI::Slider;
using Feather::Framework::UI::UIContext;

class FrameworkTestWindow : public Window, public std::enable_shared_from_this<FrameworkTestWindow>
{
public:
    using Window::Window;

    void OnInitialize() override
    {
        auto& renderer = Renderer::Instance();
        auto contextResult = renderer.CreateRenderingContext(shared_from_this());
        if (!contextResult)
        {
            FEATHER_LOG_ERROR("Failed to create rendering context: {}", static_cast<int>(contextResult.error()));
            return;
        }

        m_RenderingContext = *contextResult;

        const ViewportSpec viewportSpec
        {
            .X = 0.f,
            .Y = 0.f,
            .Width = static_cast<float>(GetWidth()),
            .Height = static_cast<float>(GetHeight()),
            .ScaleWithWindow = true
        };

        m_RenderingContext->CreateViewport(viewportSpec);

        m_UI = std::make_unique<UIContext>(*m_RenderingContext);
        m_Input.AttachWindow(*this);

        auto& uiWindow = m_UI->CreateWindow("main-window", Rect(30.f, 30.f, 420.f, 280.f), "Framework Test");
        uiWindow.EmplaceChild<Label>("title", Rect(50.f, 74.f, 230.f, 96.f), "Label");
        uiWindow.EmplaceChild<Button>("button", Rect(50.f, 110.f, 220.f, 142.f), "Button", []()
        {
            FEATHER_LOG_INFO("Button pressed from Framework-TestEnv");
        });
        uiWindow.EmplaceChild<Checkbox>("checkbox", Rect(50.f, 152.f, 250.f, 176.f), "Checkbox", true);
        uiWindow.EmplaceChild<Slider>("slider", Rect(50.f, 188.f, 280.f, 212.f), 0.0f, 100.0f, 45.0f);
    }

    void OnUpdate() override
    {
        if (!m_RenderingContext || !m_UI)
            return;

        m_RenderingContext->BeginFrame();
        m_RenderingContext->Begin2D();

        m_UI->Update(m_Input.GetState());
        m_UI->Draw();

        m_Input.BeginFrame();

        m_RenderingContext->End2D();
        m_RenderingContext->EndFrame();
        m_RenderingContext->Render();
    }

private:
    Renderer::ContextPtr m_RenderingContext;
    InputHandler m_Input;
    Unique<UIContext> m_UI;
};

class FrameworkTestApp : public BaseApplication
{
public:
    FrameworkTestApp(const Core::AppSpec& config) : BaseApplication(config) {}
    ~FrameworkTestApp() = default;

    void OnInitialize() override
    {
        Logger::Config config{
            .MinLevel = LogLevel::Trace,
            .Output = LogOutput::Console,
            .ShowSourceLocation = true
        };
        Logger::Init(config);

        auto rendererResult = Renderer::Create(GraphicsAPI::DirectX11);
        if (!rendererResult)
            return;

        //Renderer& renderer = (*rendererResult).get();
        
        m_MainWindow = std::make_shared<FrameworkTestWindow>(WindowSpec{
            .Title = "Framework Test Environment",
            .Width = 1280,
            .Height = 720,
            .Resizable = true
        });
    }

    void OnUpdate() override
    {
        if (m_MainWindow->IsFinished())
            this->Stop();
        
        [[maybe_unused]] auto executeResult = Renderer::Instance().ExecuteRenderCommands();

        Logger::Shutdown();
    }



private:

    Shared<Window> m_MainWindow;
};

Core::BaseApplication* Feather::Platform::CreateApplication(int /*argc*/, char** /*argv*/)
{
    return new FrameworkTestApp({ .Name = "Renderer Test Runtime App" });
}
