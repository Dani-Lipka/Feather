#include "Feather/Platform/SystemWindow.h"

using namespace Feather::Platform;

SystemWindow::SystemWindow(const WindowSpec& spec) : BaseWindow(spec)
{
	StartThread();
}

SystemWindow::~SystemWindow()
{
	StopThread();
}

void SystemWindow::StartThread()
{
	if (m_Running)
		return;

	m_Running = true;
	m_WindowThread = std::thread([this]()
	{
		m_WindowThreadID = std::this_thread::get_id();
		ThreadEntry();
		m_Running = false;
	});
}

void SystemWindow::StopThread()
{
	if (m_WindowThread.joinable())
		m_WindowThread.join();

	m_WindowThreadID = std::thread::id();
}