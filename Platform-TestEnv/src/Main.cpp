#include "Feather/Core/Application.h"
#include "Feather/Platform/EntryPoint.h"
#include "Feather/Platform/Window.h"
#include "Feather/Core/Logger.h"

using namespace Feather;
using namespace Feather::Platform;

class MyWindow : public Feather::Platform::Window
{
	using Feather::Platform::Window::Window; // inherit constructor

	void OnInitialize() override
	{
		this->RegisterCallback(Platform::WindowEvent::Initialize, [this]()
		{
			FEATHER_LOG_TRACE("Window Create");
		});

		//this->RegisterCallback(Platform::WindowEvent::Update, [this]()
		//{
		//	FEATHER_WARN("Window Update");
		//});

		this->RegisterCallback(Platform::WindowEvent::Shutdown, [this]()
		{
			FEATHER_LOG_TRACE("Window Close");
		});

		this->RegisterCallback(Platform::WindowEvent::FocusGained, [this]()
		{
			FEATHER_LOG_TRACE("Window Focus Gain");
		});

		this->RegisterCallback(Platform::WindowEvent::FocusLost, [this]()
		{
			FEATHER_LOG_TRACE("Window Focus Lost");
		});

		this->RegisterCallback(Platform::WindowEvent::Minimize, [this]()
		{
			FEATHER_LOG_TRACE("Window Minimize");
		});

		this->RegisterCallback(Platform::WindowEvent::Maximize, [this]()
		{
			FEATHER_LOG_TRACE("Window Maximize");
		});

		this->RegisterCallback(Platform::WindowEvent::Resizing, [this]()
		{
			FEATHER_LOG_TRACE("Window Resize");
		});

		this->RegisterCallback(Platform::WindowEvent::Resize, [this]()
		{
			FEATHER_LOG_TRACE("Window Resized");
		});

		this->RegisterCallback(Platform::WindowEvent::Moving, [this]()
		{
			FEATHER_LOG_TRACE("Window Move");
		});

		this->RegisterCallback(Platform::WindowEvent::Move, [this]()
		{
			FEATHER_LOG_TRACE("Window Moved");
		});
	}

	void OnUpdate() override
	{

	}

private:
};

class DesktopApp : public Core::BaseApplication
{
public:
	DesktopApp(const Core::AppSpec& spec) : BaseApplication(spec)
	{
	}

	~DesktopApp()
	{
	}

	void OnInitialize() override
	{
		Core::Logger::Init();

		auto consoleWndSpec = WindowSpec();
		consoleWndSpec.Title = "Console Window";

		m_ConsoleWnd = new ConsoleWindow(consoleWndSpec);

		[[maybe_unused]] auto handle = this->RegisterCallback(Core::AppEvent::Initialize, [this]()
		{
			FEATHER_LOG_INFO("Application Initialized");
		});

		auto mainWndSpec = WindowSpec();
		mainWndSpec.Title = "Desktop App";
		mainWndSpec.Width = 400;
		mainWndSpec.Height = 400;
		mainWndSpec.Resizable = true;
		m_MainWnd = new MyWindow(mainWndSpec);
	}

	void OnUpdate() override
	{
		if (m_MainWnd->IsFinished())
			this->Stop();

		//m_MainWnd->SetSize(1220, 1080);
		// or any other command that enqueues a commands
	}

	void OnShutdown() override
	{
		delete m_MainWnd;
		delete m_ConsoleWnd;
	}

	MyWindow* m_MainWnd = nullptr;
	ConsoleWindow* m_ConsoleWnd = nullptr;
};

Core::BaseApplication* Feather::Platform::CreateApplication(int /*argc*/, char** /*argv*/)
{
	Core::AppSpec spec{
		.Name = "Test Runtime App"
	};

	return new DesktopApp(spec);
}