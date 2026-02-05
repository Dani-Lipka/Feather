#include "Feather/Core/Application.h"

using namespace Feather::Core;

void BaseApplication::Stop()
{
    m_Running = false;
}

void BaseApplication::Run() 
{
    m_Running = true;
    m_Initialized = true;

    InternalOnInitialize();  // calls virtual OnInitialize() + triggers callbacks

    while (m_Running) 
    {
        InternalOnUpdate();  // calls virtual OnUpdate() + triggers callbacks
        // TODO:
        // optionally sleep or yield
    }

    InternalOnShutdown();    // calls virtual OnShutdown() + triggers callbacks
}
