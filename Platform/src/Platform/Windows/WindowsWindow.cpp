#include "Feather/Platform/WindowsWindow.h"

#ifdef FEATHER_PLATFORM_WINDOWS

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <timeapi.h>
#pragma comment(lib, "winmm.lib")

#include "Feather/Core/Logger.h"

const char* GetWMName(UINT msg);

inline static std::string GetLastErrorAsString()
{
    DWORD code = ::GetLastError();
    if (!code) return "";
    LPSTR buf = nullptr;
    DWORD len = ::FormatMessageA(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        (LPSTR)&buf, 0, nullptr);

    std::string msg = buf ? std::string(buf, len).erase(std::find_if(buf, buf + len, [](char c) {return c == '\r' || c == '\n'; }) - buf)
        : "Unknown error";

    ::LocalFree(buf);
    std::ostringstream os; os << code << ": " << msg;
    return os.str();
}

inline static std::string WideToUTF8(const std::wstring& wide) 
{
    if (wide.empty()) return {};
    int size = ::WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(), nullptr, 0, nullptr, nullptr);
    std::string result(size, 0);
    ::WideCharToMultiByte(CP_UTF8, 0, wide.data(), (int)wide.size(), result.data(), size, nullptr, nullptr);
    return result;
}

namespace Feather::Platform 
{
    LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT CALLBACK InitialProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

	WindowsWindow::WindowsWindow(const WindowSpec& spec) : SystemWindow(spec)
	{        
	}

    void WindowsWindow::InitializePlatformWindow()
    {
        m_ClassName = L"Feather-WindowClass-" + std::to_wstring(GetInstanceID().Index);
        const std::wstring& windowClassName = m_ClassName;

        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.style = CS_CLASSDC;
        wc.lpfnWndProc = InitialProc;
        wc.hInstance = ::GetModuleHandle(nullptr);
        wc.lpszClassName = windowClassName.c_str();

        if (!::RegisterClassExW(&wc))
        {
            FEATHER_LOG_ERROR("RegisterClassEx failed: {}", GetLastErrorAsString());
            return;
        }

        std::wstring windowTitle(m_Specification.Title.begin(), m_Specification.Title.end());

        DWORD style = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
        if (!m_Specification.Resizable)
            style &= ~WS_THICKFRAME;

        DWORD exStyle = 0;

        RECT rect = {
            static_cast<LONG>(m_Specification.PosX),
            static_cast<LONG>(m_Specification.PosY),
            static_cast<LONG>(m_Specification.PosX + m_Specification.Width),
            static_cast<LONG>(m_Specification.PosY + m_Specification.Height)
        };

        if (!::AdjustWindowRectEx(&rect, style, FALSE, exStyle))
        {
            FEATHER_LOG_ERROR("AdjustWindowRectEx failed: {}", GetLastErrorAsString());
            rect.right = rect.left + m_Specification.Width;
            rect.bottom = rect.top + m_Specification.Height;
        }

        LONG width = rect.right - rect.left;
        LONG height = rect.bottom - rect.top;

        m_WindowHandle = ::CreateWindowExW(
            exStyle,
            windowClassName.c_str(),
            windowTitle.c_str(),
            style,
            m_Specification.PosX == 0 ? CW_USEDEFAULT : m_Specification.PosX,
            m_Specification.PosY == 0 ? CW_USEDEFAULT : m_Specification.PosY,
            width, height,
            nullptr, nullptr, wc.hInstance, this
        );

        if (!m_WindowHandle)
        {
            FEATHER_LOG_ERROR("CreateWindowEx failed: {}", GetLastErrorAsString());
            return;
        }

        ::ShowWindow(m_WindowHandle, SW_SHOW);
        ::UpdateWindow(m_WindowHandle);

        RECT windowRect = {}, clientRect = {};
        ::GetWindowRect(m_WindowHandle, &windowRect);
        ::GetClientRect(m_WindowHandle, &clientRect);

        m_Data.Title = m_Specification.Title;
        m_Data.PosX = windowRect.left;
        m_Data.PosY = windowRect.top;
        m_Data.WindowWidth = windowRect.right - windowRect.left;
        m_Data.WindowHeight = windowRect.bottom - windowRect.top;
        m_Data.ClientWidth = clientRect.right;
        m_Data.ClientHeight = clientRect.bottom;

        FEATHER_LOG_TRACE("Created window: ({}, {}) {}x{}", m_Data.PosX, m_Data.PosY, m_Data.WindowWidth, m_Data.WindowHeight);

        DispatchOnInitialize();
    }

    void WindowsWindow::ShutdownPlatformWindow()
    {
        if (!m_ClassName.empty())
        {
            if (!::UnregisterClassW(m_ClassName.c_str(), ::GetModuleHandle(nullptr)))
            {
                FEATHER_LOG_ERROR("UnregisterClass failed: {}", GetLastErrorAsString());
            }
            else
            {
                FEATHER_LOG_TRACE(L"Unregistered window class: {}", m_ClassName);
            }
            m_ClassName.clear();
        }
    }

    void WindowsWindow::ThreadEntry()
    {
        timeBeginPeriod(1);
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);

        InitializePlatformWindow();

        MSG msg = {};
        while (m_Running.load())
        {
            while (::PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
            {
                if (msg.message == WM_QUIT)
                {
                    m_Running.store(false, std::memory_order_relaxed);
                    goto exit_loops;
                }

                ::TranslateMessage(&msg);
                ::DispatchMessageW(&msg);
            }

            /*
            if (::IsIconic(m_WindowHandle))  // IsIconic returns true if minimized
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(16)); // ~60fps when restored
                continue; // Skip all processing
            }
            */

            ExecutePendingCommands();
            DispatchOnUpdate();
            //std::this_thread::sleep_for(std::chrono::milliseconds(1)); // avoid 100% CPU
        }
        exit_loops:
        ShutdownPlatformWindow();

        timeEndPeriod(1);
    }

    void WindowsWindow::EnqueueCommand(Command cmd)
    {
        std::lock_guard lock(m_CommandMutex);
        m_CommandQueue.push(std::move(cmd));
    }

    void WindowsWindow::ExecutePendingCommands()
    {
        std::queue<Command> localQueue;

        {
            std::lock_guard lock(m_CommandMutex);
            std::swap(localQueue, m_CommandQueue); // avoids holding lock during execution
        }

        while (!localQueue.empty())
        {
            localQueue.front()();
            localQueue.pop();
        }
    }

    void WindowsWindow::Close()
    {
        EnqueueCommand([this]()
        {
            if (m_WindowHandle && ::IsWindow(m_WindowHandle))
            {
                ::PostMessageW(m_WindowHandle, WM_CLOSE, 0, 0);
            }
        });
    }

    void WindowsWindow::Show()
    {
        EnqueueCommand([this]()
        {
            if (m_WindowHandle)
                ::ShowWindow(m_WindowHandle, SW_SHOW);
        });
    }

    void WindowsWindow::Hide()
    {
        EnqueueCommand([this]()
        {
            if (m_WindowHandle)
                ::ShowWindow(m_WindowHandle, SW_HIDE);
        });
    }
    
    void WindowsWindow::Minimize()
    {
        EnqueueCommand([this]()
        {
            if (m_WindowHandle)
                ::ShowWindow(m_WindowHandle, SW_MINIMIZE);
        });
    }

    void WindowsWindow::Maximize()
    {
        EnqueueCommand([this]()
        {
            if (m_WindowHandle)
                ::ShowWindow(m_WindowHandle, SW_MAXIMIZE);
        });
    }

    void WindowsWindow::SetTitle(const std::string& title) 
    {
        EnqueueCommand([this, title]()
        {
            if (m_WindowHandle)
            {
                m_Data.Title = title;
                const std::wstring wtitle(title.begin(), title.end());
                ::SetWindowTextW(m_WindowHandle, wtitle.c_str());
            }
        });
    }

    void WindowsWindow::SetIcon(const std::filesystem::path& iconPath)
    {
        EnqueueCommand([this, iconPath]()
        {
            if (!m_WindowHandle)
                return;

            // TODO: Implement actual icon loading
            FEATHER_LOG_WARN("SetIcon not yet implemented. Path: {}", iconPath.string());
        });
    }

    void WindowsWindow::SetPosition(int32_t x, int32_t y) 
    {
        EnqueueCommand([this, x, y]()
        {
            if (!m_WindowHandle)
                return;

            SetWindowPos(m_WindowHandle, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

            m_Data.PosX = x;
            m_Data.PosY = y;
        });
    }

    void WindowsWindow::SetSize(uint32_t width, uint32_t height)
    {
        EnqueueCommand([this, width, height]()
        {
            if (!m_WindowHandle)
                return;

            DWORD style = static_cast<DWORD>(::GetWindowLongPtrW(m_WindowHandle, GWL_STYLE));
            DWORD exStyle = static_cast<DWORD>(::GetWindowLongPtrW(m_WindowHandle, GWL_EXSTYLE));
            RECT rect = { 0, 0, static_cast<LONG>(width), static_cast<LONG>(height) };

            if (!::AdjustWindowRectEx(&rect, style, FALSE, exStyle))
            {
                FEATHER_LOG_ERROR("AdjustWindowRectEx failed: {}", GetLastErrorAsString());

                ::SetWindowPos(m_WindowHandle, nullptr,0, 0, width, height,SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
                return;
            }

            const int outerWidth = rect.right - rect.left;
            const int outerHeight = rect.bottom - rect.top;

            if (!::SetWindowPos(m_WindowHandle, nullptr,0, 0, outerWidth, outerHeight,SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE))
            {
                FEATHER_LOG_ERROR("SetWindowPos failed: {}", GetLastErrorAsString());
                return;
            }

            m_Data.WindowWidth = outerWidth;
            m_Data.WindowHeight = outerHeight;
            m_Data.ClientWidth = width;
            m_Data.ClientHeight = height;
        });
    }

    void WindowsWindow::SetResizable(bool resizable) 
    {
        EnqueueCommand([this, resizable]()
        {
            if (!m_WindowHandle)
                return;

            m_Data.Resizable = resizable;

            LONG_PTR style = GetWindowLongPtrW(m_WindowHandle, GWL_STYLE);

            if (resizable) 
            {
                style |= WS_THICKFRAME | WS_MAXIMIZEBOX;
            }
            else 
            {
                style &= ~WS_THICKFRAME;
                style &= ~WS_MAXIMIZEBOX;
            }

            SetWindowLongPtrW(m_WindowHandle, GWL_STYLE, style);

            SetWindowPos(m_WindowHandle, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
        });
    }

    void WindowsWindow::SetFullscreen(bool fullscreen) 
    {
        EnqueueCommand([this, fullscreen]()
        {
            if (!m_WindowHandle)
                return;

            static thread_local WINDOWPLACEMENT wp = { sizeof(wp) }; // make it thread-local or store as member

            if (fullscreen && !m_Data.Fullscreen)
            {
                GetWindowPlacement(m_WindowHandle, &wp);

                MONITORINFO mi = { sizeof(mi) };
                HMONITOR monitor = MonitorFromWindow(m_WindowHandle, MONITOR_DEFAULTTOPRIMARY);
                GetMonitorInfoW(monitor, &mi);

                SetWindowLongPtrW(m_WindowHandle, GWL_STYLE, WS_POPUP);
                SetWindowPos(m_WindowHandle, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);

                m_Data.Fullscreen = true;
            }
            else if (!fullscreen && m_Data.Fullscreen)
            {
                SetWindowLongPtrW(m_WindowHandle, GWL_STYLE, WS_OVERLAPPEDWINDOW);
                SetWindowPlacement(m_WindowHandle, &wp);
                SetWindowPos(m_WindowHandle, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

                m_Data.Fullscreen = false;
            }
        });
    }

    void* WindowsWindow::GetNativeHandle()
    { 
        return reinterpret_cast<void*>(m_WindowHandle);
    }

    LRESULT WindowsWindow::HandleWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        DispatchWndProcEvent(reinterpret_cast<uintptr_t>(hwnd), static_cast<uint32_t>(msg), static_cast<uint64_t>(wParam), static_cast<int64_t>(lParam));

        switch (msg)
        {
        case WM_CLOSE:     
            break;
        case WM_DESTROY:
            ::PostQuitMessage(0);
            return TRUE;
        case WM_NCDESTROY:
            DispatchOnShutdown();
            break;     
        case WM_SETCURSOR:    
            if (LOWORD(lParam) == HTCLIENT)
            {
                ::SetCursor(::LoadCursor(nullptr, IDC_ARROW));
                return TRUE;
            }
            break;
        case WM_SETFOCUS:
            DispatchOnFocusGained();
            return TRUE;
        case WM_KILLFOCUS: 
            DispatchOnFocusLost();
            return TRUE;
        case WM_ENTERSIZEMOVE:  
            m_IsMoving = m_IsSizing = false;
            break;
        case WM_EXITSIZEMOVE: 
            if (m_IsMoving)
                DispatchOnMove();
            else if (m_IsSizing)
                DispatchOnResize();

            switch (m_SizingEdge)
            {
            case WMSZ_LEFT:
            case WMSZ_TOPLEFT:
            case WMSZ_BOTTOMLEFT:
            case WMSZ_TOP:
            case WMSZ_TOPRIGHT:
                DispatchOnMove();
            }

            m_IsSizing = m_IsMoving = false;
            break;
        case WM_MOVING:  
            m_IsMoving = true;
            break;
        case WM_SIZING:
            m_IsSizing = true;
            m_SizingEdge = wParam;
            break;
        case WM_WINDOWPOSCHANGED:
        {
            auto wp = reinterpret_cast<WINDOWPOS*>(lParam);

            if (!(wp->flags & SWP_NOMOVE))
            {
                m_Data.PosX = wp->x;
                m_Data.PosY = wp->y;
                //FEATHER_INFO("Window moved to X: {}, Y: {}", wp->x, wp->y);
            }

            if (!(wp->flags & SWP_NOSIZE))
            {
                m_Data.WindowWidth = wp->cx;
                m_Data.WindowHeight = wp->cy;
                //FEATHER_INFO("Window outer size changed to {}x{}", wp->cx, wp->cy);
            }
            break;
        }
        case WM_SIZE:
        {
            UINT state = static_cast<UINT>(wParam);

            ULONG w = LOWORD(lParam), h = HIWORD(lParam);

            m_Data.ClientWidth = w;
            m_Data.ClientHeight = h;

            //FEATHER_INFO("Client area resized to {}x{}", m_Data.ClientWidth, m_Data.ClientHeight);

            DispatchOnResizing();

            switch (state)
            {
            case SIZE_MINIMIZED:
                DispatchOnResize();
                DispatchOnMinimize();
                break;
            case SIZE_MAXIMIZED:
                DispatchOnResize();
                DispatchOnMaximize();
                break;
            case SIZE_RESTORED:
                if (!m_IsSizing)
                    DispatchOnResize();
                break;
            }
            break;
        }
        case WM_MOVE:
            DispatchOnMoving();

            if (!m_IsMoving && !m_IsSizing)
                DispatchOnMove();
            break;
        }

        return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    
    LRESULT CALLBACK InitialProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) 
    {
        if (msg == WM_NCCREATE)
        {
            auto cs = reinterpret_cast<CREATESTRUCT*>(lp);
            auto pThis = static_cast<WindowsWindow*>(cs->lpCreateParams);

            if (!pThis)
                return FALSE;

            ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pThis));
            ::SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(WindowProc));

            return pThis->HandleWindowProc(hwnd, msg, wp, lp);
        }

        return ::DefWindowProcW(hwnd, msg, wp, lp);
    }

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        auto pThis = reinterpret_cast<WindowsWindow*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (pThis)
            return pThis->HandleWindowProc(hwnd, msg, wp, lp);

        return ::DefWindowProcW(hwnd, msg, wp, lp);
    }
}

static const std::unordered_map<UINT, const char*> WMMessageNames = 
{
    { WM_NULL,                         "WM_NULL"                         },
    { WM_CREATE,                       "WM_CREATE"                       },
    { WM_DESTROY,                      "WM_DESTROY"                      },
    { WM_MOVE,                         "WM_MOVE"                         },
    { WM_SIZE,                         "WM_SIZE"                         },
    { WM_ACTIVATE,                     "WM_ACTIVATE"                     },
    { WM_SETFOCUS,                     "WM_SETFOCUS"                     },
    { WM_KILLFOCUS,                    "WM_KILLFOCUS"                    },
    { WM_ENABLE,                       "WM_ENABLE"                       },
    { WM_SETREDRAW,                    "WM_SETREDRAW"                    },
    { WM_SETTEXT,                      "WM_SETTEXT"                      },
    { WM_GETTEXT,                      "WM_GETTEXT"                      },
    { WM_GETTEXTLENGTH,                "WM_GETTEXTLENGTH"                },
    { WM_PAINT,                        "WM_PAINT"                        },
    { WM_CLOSE,                        "WM_CLOSE"                        },
    { WM_QUERYENDSESSION,              "WM_QUERYENDSESSION"              },
    { WM_QUIT,                         "WM_QUIT"                         },
    { WM_QUERYOPEN,                    "WM_QUERYOPEN"                    },
    { WM_ERASEBKGND,                   "WM_ERASEBKGND"                   },
    { WM_SYSCOLORCHANGE,               "WM_SYSCOLORCHANGE"               },
    { WM_ENDSESSION,                   "WM_ENDSESSION"                   },
    { WM_SHOWWINDOW,                   "WM_SHOWWINDOW"                   },
    { WM_WININICHANGE,                 "WM_WININICHANGE"                 },
    { WM_SETTINGCHANGE,                "WM_SETTINGCHANGE"                },
    { WM_DEVMODECHANGE,                "WM_DEVMODECHANGE"                },
    { WM_ACTIVATEAPP,                  "WM_ACTIVATEAPP"                  },
    { WM_FONTCHANGE,                   "WM_FONTCHANGE"                   },
    { WM_TIMECHANGE,                   "WM_TIMECHANGE"                   },
    { WM_CANCELMODE,                   "WM_CANCELMODE"                   },
    { WM_SETCURSOR,                    "WM_SETCURSOR"                    },
    { WM_MOUSEACTIVATE,                "WM_MOUSEACTIVATE"                },
    { WM_CHILDACTIVATE,                "WM_CHILDACTIVATE"                },
    { WM_QUEUESYNC,                    "WM_QUEUESYNC"                    },
    { WM_GETMINMAXINFO,                "WM_GETMINMAXINFO"                },
    { WM_PAINTICON,                    "WM_PAINTICON"                    },
    { WM_ICONERASEBKGND,               "WM_ICONERASEBKGND"               },
    { WM_NEXTDLGCTL,                   "WM_NEXTDLGCTL"                   },
    { WM_SPOOLERSTATUS,                "WM_SPOOLERSTATUS"                },
    { WM_DRAWITEM,                     "WM_DRAWITEM"                     },
    { WM_MEASUREITEM,                  "WM_MEASUREITEM"                  },
    { WM_DELETEITEM,                   "WM_DELETEITEM"                   },
    { WM_VKEYTOITEM,                   "WM_VKEYTOITEM"                   },
    { WM_CHARTOITEM,                   "WM_CHARTOITEM"                   },
    { WM_SETFONT,                      "WM_SETFONT"                      },
    { WM_GETFONT,                      "WM_GETFONT"                      },
    { WM_SETHOTKEY,                    "WM_SETHOTKEY"                    },
    { WM_GETHOTKEY,                    "WM_GETHOTKEY"                    },
    { WM_QUERYDRAGICON,                "WM_QUERYDRAGICON"                },
    { WM_COMPAREITEM,                  "WM_COMPAREITEM"                  },
    { WM_GETOBJECT,                    "WM_GETOBJECT"                    },
    { WM_COMPACTING,                   "WM_COMPACTING"                   },
    { WM_WINDOWPOSCHANGING,            "WM_WINDOWPOSCHANGING"            },
    { WM_WINDOWPOSCHANGED,             "WM_WINDOWPOSCHANGED"             },
    { WM_POWER,                        "WM_POWER"                        },
    { WM_COPYDATA,                     "WM_COPYDATA"                     },
    { WM_CANCELJOURNAL,                "WM_CANCELJOURNAL"                },
    { WM_NOTIFY,                       "WM_NOTIFY"                       },
    { WM_INPUTLANGCHANGEREQUEST,       "WM_INPUTLANGCHANGEREQUEST"       },
    { WM_INPUTLANGCHANGE,              "WM_INPUTLANGCHANGE"              },
    { WM_TCARD,                        "WM_TCARD"                        },
    { WM_HELP,                         "WM_HELP"                         },
    { WM_USERCHANGED,                  "WM_USERCHANGED"                  },
    { WM_NOTIFYFORMAT,                 "WM_NOTIFYFORMAT"                 },
    { WM_CONTEXTMENU,                  "WM_CONTEXTMENU"                  },
    { WM_STYLECHANGING,                "WM_STYLECHANGING"                },
    { WM_STYLECHANGED,                 "WM_STYLECHANGED"                 },
    { WM_DISPLAYCHANGE,                "WM_DISPLAYCHANGE"                },
    { WM_GETICON,                      "WM_GETICON"                      },
    { WM_SETICON,                      "WM_SETICON"                      },
    { WM_NCCREATE,                     "WM_NCCREATE"                     },
    { WM_NCDESTROY,                    "WM_NCDESTROY"                    },
    { WM_NCCALCSIZE,                   "WM_NCCALCSIZE"                   },
    { WM_NCHITTEST,                    "WM_NCHITTEST"                    },
    { WM_NCPAINT,                      "WM_NCPAINT"                      },
    { WM_NCACTIVATE,                   "WM_NCACTIVATE"                   },
    { WM_GETDLGCODE,                   "WM_GETDLGCODE"                   },
    { WM_SYNCPAINT,                    "WM_SYNCPAINT"                    },
    { WM_NCMOUSEMOVE,                  "WM_NCMOUSEMOVE"                  },
    { WM_NCLBUTTONDOWN,                "WM_NCLBUTTONDOWN"                },
    { WM_NCLBUTTONUP,                  "WM_NCLBUTTONUP"                  },
    { WM_NCLBUTTONDBLCLK,              "WM_NCLBUTTONDBLCLK"              },
    { WM_NCRBUTTONDOWN,                "WM_NCRBUTTONDOWN"                },
    { WM_NCRBUTTONUP,                  "WM_NCRBUTTONUP"                  },
    { WM_NCRBUTTONDBLCLK,              "WM_NCRBUTTONDBLCLK"              },
    { WM_NCMBUTTONDOWN,                "WM_NCMBUTTONDOWN"                },
    { WM_NCMBUTTONUP,                  "WM_NCMBUTTONUP"                  },
    { WM_NCMBUTTONDBLCLK,              "WM_NCMBUTTONDBLCLK"              },
    { WM_NCXBUTTONDOWN,                "WM_NCXBUTTONDOWN"                },
    { WM_NCXBUTTONUP,                  "WM_NCXBUTTONUP"                  },
    { WM_NCXBUTTONDBLCLK,              "WM_NCXBUTTONDBLCLK"              },
    { WM_INPUT,                        "WM_INPUT"                        },
    { WM_KEYDOWN,                      "WM_KEYDOWN"                      },
    { WM_KEYUP,                        "WM_KEYUP"                        },
    { WM_CHAR,                         "WM_CHAR"                         },
    { WM_DEADCHAR,                     "WM_DEADCHAR"                     },
    { WM_SYSKEYDOWN,                   "WM_SYSKEYDOWN"                   },
    { WM_SYSKEYUP,                     "WM_SYSKEYUP"                     },
    { WM_SYSCHAR,                      "WM_SYSCHAR"                      },
    { WM_SYSDEADCHAR,                  "WM_SYSDEADCHAR"                  },
    { WM_UNICHAR,                      "WM_UNICHAR"                      },
    { WM_IME_STARTCOMPOSITION,         "WM_IME_STARTCOMPOSITION"         },
    { WM_IME_ENDCOMPOSITION,           "WM_IME_ENDCOMPOSITION"           },
    { WM_IME_COMPOSITION,              "WM_IME_COMPOSITION"              },
    { WM_IME_KEYLAST,                  "WM_IME_KEYLAST"                  },
    { WM_INITDIALOG,                   "WM_INITDIALOG"                   },
    { WM_COMMAND,                      "WM_COMMAND"                      },
    { WM_SYSCOMMAND,                   "WM_SYSCOMMAND"                   },
    { WM_TIMER,                        "WM_TIMER"                        },
    { WM_HSCROLL,                      "WM_HSCROLL"                      },
    { WM_VSCROLL,                      "WM_VSCROLL"                      },
    { WM_INITMENU,                     "WM_INITMENU"                     },
    { WM_INITMENUPOPUP,                "WM_INITMENUPOPUP"                },
    { WM_GESTURE,                      "WM_GESTURE"                      },
    { WM_GESTURENOTIFY,                "WM_GESTURENOTIFY"                },
    { WM_MENUSELECT,                   "WM_MENUSELECT"                   },
    { WM_MENUCHAR,                     "WM_MENUCHAR"                     },
    { WM_ENTERIDLE,                    "WM_ENTERIDLE"                    },
    { WM_MENURBUTTONUP,                "WM_MENURBUTTONUP"                },
    { WM_MENUDRAG,                     "WM_MENUDRAG"                     },
    { WM_MENUGETOBJECT,                "WM_MENUGETOBJECT"                },
    { WM_UNINITMENUPOPUP,              "WM_UNINITMENUPOPUP"              },
    { WM_MENUCOMMAND,                  "WM_MENUCOMMAND"                  },
    { WM_CHANGEUISTATE,                "WM_CHANGEUISTATE"                },
    { WM_UPDATEUISTATE,                "WM_UPDATEUISTATE"                },
    { WM_QUERYUISTATE,                 "WM_QUERYUISTATE"                 },
    { WM_CTLCOLORMSGBOX,               "WM_CTLCOLORMSGBOX"               },
    { WM_CTLCOLOREDIT,                 "WM_CTLCOLOREDIT"                 },
    { WM_CTLCOLORLISTBOX,              "WM_CTLCOLORLISTBOX"              },
    { WM_CTLCOLORBTN,                  "WM_CTLCOLORBTN"                  },
    { WM_CTLCOLORDLG,                  "WM_CTLCOLORDLG"                  },
    { WM_CTLCOLORSCROLLBAR,            "WM_CTLCOLORSCROLLBAR"            },
    { WM_CTLCOLORSTATIC,               "WM_CTLCOLORSTATIC"               },
    { WM_MOUSEMOVE,                    "WM_MOUSEMOVE"                    },
    { WM_LBUTTONDOWN,                  "WM_LBUTTONDOWN"                  },
    { WM_LBUTTONUP,                    "WM_LBUTTONUP"                    },
    { WM_LBUTTONDBLCLK,                "WM_LBUTTONDBLCLK"                },
    { WM_RBUTTONDOWN,                  "WM_RBUTTONDOWN"                  },
    { WM_RBUTTONUP,                    "WM_RBUTTONUP"                    },
    { WM_RBUTTONDBLCLK,                "WM_RBUTTONDBLCLK"                },
    { WM_MBUTTONDOWN,                  "WM_MBUTTONDOWN"                  },
    { WM_MBUTTONUP,                    "WM_MBUTTONUP"                    },
    { WM_MBUTTONDBLCLK,                "WM_MBUTTONDBLCLK"                },
    { WM_MOUSEWHEEL,                   "WM_MOUSEWHEEL"                   },
    { WM_XBUTTONDOWN,                  "WM_XBUTTONDOWN"                  },
    { WM_XBUTTONUP,                    "WM_XBUTTONUP"                    },
    { WM_XBUTTONDBLCLK,                "WM_XBUTTONDBLCLK"                },
    { WM_MOUSEHWHEEL,                  "WM_MOUSEHWHEEL"                  },
    { WM_TOUCH,                        "WM_TOUCH"                        },
    { WM_TABLET_FIRST,                 "WM_TABLET_FIRST"                 },
    { WM_TABLET_LAST,                  "WM_TABLET_LAST"                  },
    { WM_CUT,                          "WM_CUT"                          },
    { WM_COPY,                         "WM_COPY"                         },
    { WM_PASTE,                        "WM_PASTE"                        },
    { WM_CLEAR,                        "WM_CLEAR"                        },
    { WM_UNDO,                         "WM_UNDO"                         },
    { WM_RENDERFORMAT,                 "WM_RENDERFORMAT"                 },
    { WM_RENDERALLFORMATS,             "WM_RENDERALLFORMATS"             },
    { WM_DESTROYCLIPBOARD,             "WM_DESTROYCLIPBOARD"             },
    { WM_DRAWCLIPBOARD,                "WM_DRAWCLIPBOARD"                },
    { WM_PAINTCLIPBOARD,               "WM_PAINTCLIPBOARD"               },
    { WM_VSCROLLCLIPBOARD,             "WM_VSCROLLCLIPBOARD"             },
    { WM_SIZECLIPBOARD,                "WM_SIZECLIPBOARD"                },
    { WM_ASKCBFORMATNAME,              "WM_ASKCBFORMATNAME"              },
    { WM_CHANGECBCHAIN,                "WM_CHANGECBCHAIN"                },
    { WM_HSCROLLCLIPBOARD,             "WM_HSCROLLCLIPBOARD"             },
    { WM_QUERYNEWPALETTE,              "WM_QUERYNEWPALETTE"              },
    { WM_PALETTEISCHANGING,            "WM_PALETTEISCHANGING"            },
    { WM_PALETTECHANGED,               "WM_PALETTECHANGED"               },
    { WM_HOTKEY,                       "WM_HOTKEY"                       },
    { WM_PRINT,                        "WM_PRINT"                        },
    { WM_PRINTCLIENT,                  "WM_PRINTCLIENT"                  },
    { WM_APPCOMMAND,                   "WM_APPCOMMAND"                   },
    { WM_THEMECHANGED,                 "WM_THEMECHANGED"                 },
    { WM_CLIPBOARDUPDATE,              "WM_CLIPBOARDUPDATE"              },
    { WM_DWMCOLORIZATIONCOLORCHANGED,  "WM_DWMCOLORIZATIONCOLORCHANGED"  },
    { WM_GETTITLEBARINFOEX,            "WM_GETTITLEBARINFOEX"            },
    { WM_HANDHELDFIRST,                "WM_HANDHELDFIRST"                },
    { WM_HANDHELDLAST,                 "WM_HANDHELDLAST"                 },
    { WM_AFXFIRST,                     "WM_AFXFIRST"                     },
    { WM_AFXLAST,                      "WM_AFXLAST"                      },
    { WM_PENWINFIRST,                  "WM_PENWINFIRST"                  },
    { WM_PENWINLAST,                   "WM_PENWINLAST"                   },
    { WM_APP,                          "WM_APP"                          },
    { WM_USER,                         "WM_USER"                         }
};

const char* GetWMName(UINT msg) 
{
    auto it = WMMessageNames.find(msg);
    return it != WMMessageNames.end() ? it->second : "WM_UNKNOWN";
}

#endif