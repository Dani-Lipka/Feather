#include "Feather/Core/Application.h"
#include "Feather/Core/Logger.h"
#include "Feather/Platform/Window.h"
#include "Feather/Platform/EntryPoint.h"
#include "Feather/Rendering/FontAtlas.h"
#include "Feather/Renderer.h"

#include <memory>
#include <array>

using namespace Feather;
using namespace Feather::Core;
using namespace Feather::Platform;
using namespace Feather::Rendering;

class DesktopApp;

class MyWindow : public Window, public std::enable_shared_from_this<Window>
{
public:
	using Window::Window; // inherit constructor

	void OnInitialize() override
	{
		auto& renderer = Renderer::Instance();
		[[maybe_unused]] ResourceManager& rm = renderer.GetResourceManager();

		auto result = renderer.CreateRenderingContext(shared_from_this());
		
		if (!result.has_value())
		{
			FEATHER_LOG_TRACE("Failed to create rendering context: {}", static_cast<int>(result.error()));
			return;
		}

		m_RC = *result;

		const ViewportSpec vpSpec
		{
			.X = 0.f,
			.Y = 0.f,
			.Width = static_cast<float>(GetWidth()),
			.Height = static_cast<float>(GetHeight()),
			.ScaleWithWindow = true
		};
	
		m_MainVP = m_RC->CreateViewport(vpSpec)->GetInstanceID();

		const std::vector<uint8_t> pixels = { 
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0x00, 0xFF, 0xFF,
			0xFF, 0x00, 0x00, 0x00, 0xFF,
			0xFF, 0xFF, 0x00, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF
		};

		const std::array<uint8_t, 25> pixels2 = {
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0x00, 0xFF, 0xFF,
			0xFF, 0x00, 0x00, 0x00, 0xFF,
			0xFF, 0xFF, 0x00, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF
		};

		const uint8_t pixels3[] = {
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0x00, 0xFF, 0xFF,
			0xFF, 0x00, 0x00, 0x00, 0xFF,
			0xFF, 0xFF, 0x00, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF 
		};

		const Vec2T<uint32_t> textureSize = {5, 5};

		auto textureLoadResult1 = Resources::LoadTextureFromData(pixels, textureSize.X, textureSize.Y, 1,
			PixelFormat::R8, TextureFilter::Linear, TextureWrap::Repeat, TextureWrap::Repeat, false);

		auto textureLoadResult2 = Resources::LoadTextureFromData(pixels2.data(), pixels2.size(), textureSize.X, textureSize.Y, 1,
			PixelFormat::R8, TextureFilter::Linear, TextureWrap::Repeat, TextureWrap::Repeat, false);

		auto textureLoadResult3 = Resources::LoadTextureFromData(pixels3, textureSize.X, textureSize.Y, 1,
			PixelFormat::R8, TextureFilter::Linear, TextureWrap::Repeat, TextureWrap::Repeat, false);
	
		auto textureLoadResult4 = Resources::LoadTextureFromFile("C:\\test2.png", PixelFormat::RGBA8, TextureFilter::Linear, TextureWrap::Repeat, TextureWrap::Repeat, false);
		//auto textureHandle5 = Resources::LoadTextureFromFile("C:\\test.png", TextureFormat::RGBA8, TextureFilter::Linear, TextureWrap::Repeat, TextureWrap::Repeat, false);

		auto getTextureHandle = [](FResult<TextureHandle, RendererError> textureResult) -> TextureHandle {
			if (!textureResult)
			{
				FEATHER_LOG_ERROR("Failed to create texture: {}", static_cast<int>(textureResult.error()));
				return {};
			}

			auto textureResult2 = Resources::GetTexture(*textureResult);
			if (!textureResult2)
			{
				FEATHER_LOG_ERROR("Failed to retrieve texture: {}", static_cast<int>(textureResult2.error()));
				return {};
			}

			auto texture = *textureResult2;
			FEATHER_LOG_TRACE("Texture Created: ID: {}, Width: {}, Height: {}", texture->GetInstanceID(), texture->GetWidth(), texture->GetHeight());

			return *textureResult;
		};

		m_TextureFromData = getTextureHandle(textureLoadResult1);

		[[maybe_unused]] auto textureHandle2 = getTextureHandle(textureLoadResult2);
		[[maybe_unused]] auto textureHandle3 = getTextureHandle(textureLoadResult3);

		m_TextureFromFile = getTextureHandle(textureLoadResult4);
	}

	void OnUpdate() override
	{
		m_RC->BeginFrame();
		m_RC->Begin2D();

		if (auto textureResult = Resources::GetTexture(m_TextureFromData))
		{
			auto texture = *textureResult;
			const Vec2 topLeft = { 10, 10 };
			const Vec2 botRight = topLeft + texture->GetSize();
			m_RC->DrawImage(texture.get(), topLeft, botRight, Color(255, 255, 255));
		}

		if (auto textureResult = Resources::GetTexture(m_TextureFromFile))
		{
			auto texture = *textureResult;
			const Vec2 topLeft = { 20, 10 };
			const Vec2f size = texture->GetSize().As<float>() * 0.5f;
			const Vec2 botRight = topLeft + size;

			m_RC->DrawImage(texture.get(), topLeft, botRight, Color(255, 255, 255));
		}

		Vec2 origin{ 68.f, 87.f };

			// Horizontal line
		m_RC->DrawLine(origin + Vec2(0, 0), origin + Vec2(200, 0), 1.0f, { 255, 255, 255, 255 });
		// Vertical line
		m_RC->DrawLine(origin + Vec2(0, 20), origin + Vec2(0, 220), 1.0f, {0, 255, 0, 255});

		// Diagonal - almost horizontal
		m_RC->DrawLine(origin + Vec2(0, 240), origin + Vec2(200, 241), 1.0f, Color(255, 255, 255, 255));

		// Diagonal - shallow
		m_RC->DrawLine(origin + Vec2(0, 270), origin + Vec2(200, 310), 1.0f, Color(255, 0, 0, 255));

		// Diagonal - steep
		m_RC->DrawLine(origin + Vec2(0, 330), origin + Vec2(40, 530), 1.0f, Color(0, 0, 255, 255));

		// Overlapping test
		m_RC->DrawLine(origin + Vec2(50, 100), origin + Vec2(250, 200), 2.0f, Color(255, 255, 0, 255));
		m_RC->DrawLine(origin + Vec2(70, 120), origin + Vec2(270, 220), 2.0f, Color(0, 255, 255, 255));

		// Thickness test
		m_RC->DrawLine(origin + Vec2(0, 560), origin + Vec2(200, 560), 0.5f, Color(255, 255, 255, 255));
		m_RC->DrawLine(origin + Vec2(0, 580), origin + Vec2(200, 580), 1.0f, Color(255, 255, 255, 255));
		m_RC->DrawLine(origin + Vec2(0, 600), origin + Vec2(200, 600), 2.5f, Color(255, 255, 255, 255));

		// Zero-length test
		m_RC->DrawLine(origin + Vec2(300, 300), origin + Vec2(300, 300), 1.0f, Color(255, 0, 255, 255));

		// Subpixel diagonal
		m_RC->DrawLine(origin + Vec2(300.5f, 320.5f), origin + Vec2(500.5f, 321.5f), 1.0f, Color(255, 255, 255, 255));

		m_RC->End2D();
		m_RC->EndFrame();

		m_RC->Render();
	}

private:
	TextureHandle 				m_TextureFromData;
	TextureHandle				m_TextureFromFile;
	FontHandle					m_DefaultFont;
	uint32_t					m_MainVP;
	Shared<RenderingContext>	m_RC = nullptr;

	FontAtlas					m_Atlas;
};

class DesktopApp : public Core::BaseApplication
{
public:
	DesktopApp(const Core::AppSpec & config) : BaseApplication(config) {}
	~DesktopApp() = default;

	void OnInitialize() override
	{
		m_ConsoleWindow = MakeShared<ConsoleWindow>(WindowSpec{ .Title = "Console Window" });
		
		Logger::Config config{
			.MinLevel = LogLevel::Trace,
			.Output = LogOutput::Console,
			//.LogFilePath = "app.log",
			.ShowSourceLocation = true
		};
		Logger::Init(config);

		[[maybe_unused]] auto createResult = Renderer::Create(GraphicsAPI::DirectX11);

		WindowSpec mainWndSpec
		{
			.Title = "Desktop App",
			.Width = 1264,
			.Height = 761,
			.Resizable = true
		};

		m_MainWindow = MakeShared<MyWindow>(mainWndSpec);
	}

	void OnUpdate() override
	{
		[[maybe_unused]] auto executeResult = Renderer::Instance().ExecuteRenderCommands();
		
		std::this_thread::sleep_for(std::chrono::milliseconds(16));
	}

	void OnShutdown() override
	{
		auto destroyResult = Renderer::Destroy();
	}

	Shared<MyWindow>						m_MainWindow;
	Shared<ConsoleWindow>					m_ConsoleWindow = nullptr;
	//std::array<Shared<MyWindow>, 1>		m_Windows{};
};

Core::BaseApplication* Feather::Platform::CreateApplication(int /*argc*/, char** /*argv*/)
{
	return new DesktopApp({ .Name = "Renderer Test Runtime App" });
}

//m_Windows[0] = MakeShared<MyWindow>(mainWndSpec);
/*
m_MainWindow = m_Windows[0];

for (int i = 1; i < m_Windows.size(); i++)
{
	WindowSpec wndSpec
	{
		.Title = "Window " + std::to_string(i),
		.Width = 800,
		.Height = 600,
		.Resizable = true,
	};
	m_Windows[i] = MakeShared<MyWindow>(wndSpec);
}
*/

//FEATHER_INFO("Feather Engine - Window Created");

//m_DefaultFont = rm.LoadSystemFont("Verdana", 9, FontQuality::Aliased);
//auto textures = m_Atlas.GetAtlasTextures();
//m_EmptyAtlasTexture = textures[0];

//m_Atlas.PreloadASCII(m_DefaultFont);
//m_Atlas.UpdateTextures(&rm);
/*
m_DefaultFont = GetResourceManager().LoadSystemFont("Verdana", 9, FontQuality::NonAntialiased, (unsigned long long)FontStyle::Normal);
//m_DefaultFont = GetResourceManager().LoadSystemFont("Verdana", 12, FontQuality::NonAntialiased, (unsigned long long)FontStyle::Normal).lock().get();
//m_DefaultFont = GetResourceManager().LoadSystemFont("Arial", 16, FontQuality::NonAntialiased, (unsigned long long)FontStyle::Normal).lock().get();
//m_DefaultFont = GetResourceManager().LoadSystemFont("Calibri", 32, FontQuality::NonAntialiased, (unsigned long long)FontStyle::Normal).lock().get();
std::vector<uint32_t> codepoints =
{
	32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
	48, 49, 50, 51, 52, 53, 54, 55, 56, 57,
	65, 66, 67, 68, 69, 70, 71, 72, 73,
	74, 75, 76, 77, 78, 79, 80,
	81, 82, 83, 84, 85,
	86, 87, 88,
	89,
	90
};

//m_Atlas.AddFont(std::shared_ptr(m_DefaultFont), codepoints);
//m_Atlas.Bake();
//m_Atlas.UploadToTexture(&GetResourceManager());
*/

//m_Renderer->ExecuteRenderCommands();
//Unique<Renderer>					m_Renderer = nullptr;
//		m_Renderer = MakeUnique<Renderer>(GraphicsAPI::DirectX11);

//m_EmptyAtlasTexture = GetResourceManager().CreateTextureFromBuffer(pixels.data(), pixels.size(), width, height, PixelFormat::RGBA).lock().get();
//m_DefaultFont = GetResourceManager().LoadSystemFont("Verdana", 9, FontQuality::NonAntialiased, (unsigned long long)FontStyle::Normal).lock().get();
//m_DefaultFont = GetResourceManager().LoadSystemFont("Verdana", 12, FontQuality::NonAntialiased, (unsigned long long)FontStyle::Normal).lock().get();
//m_DefaultFont = GetResourceManager().LoadSystemFont("Arial", 16, FontQuality::NonAntialiased, (unsigned long long)FontStyle::Normal).lock().get();
//m_DefaultFont = GetResourceManager().LoadSystemFont("Calibri", 32, FontQuality::NonAntialiased, (unsigned long long)FontStyle::Normal).lock().get();
//m_Atlas.AddFont(m_DefaultFont, GetAsciiCodepoints());
//m_Atlas.Bake();
//m_Atlas.UploadToTexture(&GetResourceManager());

//this->SetFullscreen(true);
//this->SetTitle("Feather Engine - Test Runtime");
//this->SetResizable(true);
//this->SetPosition(0, 0);
//this->SetSize(1280, 720);

//m_RC->DrawFilledRectangle({ 0.f, 150.f }, { 50.f, 200.f }, Color(255, 0, 0));
/*
//m_RC->SetActiveViewport(m_MainVpID);
m_RC->SetActiveDrawLayer(DrawLayer::Foreground);
m_RC->DrawFilledRectangle({ 0.f, 150.f }, { 50.f, 200.f }, Color(255, 0, 0));
m_RC->SetActiveDrawLayer(DrawLayer::Background);
m_RC->DrawFilledRectangle({ 25.f, 175.f }, { 75.f, 225.f });

m_RC->DrawLine({ 100.f, 150.f }, { 100.f, 225.f }, 5.f);
m_RC->DrawGradient({ 120.f, 150.f }, { 170.f, 200.f }, Graphics2D::Vertical, Color(255, 255, 255), Color(255, 0, 0));
m_RC->DrawGradient({ 180.f, 150.f }, { 230.f, 200.f }, Graphics2D::Horizontal, Color(255, 255, 255), Color(255, 0, 0));
m_RC->DrawTriangle({ 240.f, 200.f }, { 265.f, 150.f }, { 290.f, 200.f }, Color(0, 255, 0));
*/