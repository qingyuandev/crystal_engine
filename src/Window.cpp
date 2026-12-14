#include "Window.h"
#include "Check.h"

static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_CLOSE)
    {
        PostQuitMessage(0); // Keep the window alive until GPU shutdown is complete.
        return 0;
    }
    return DefWindowProc(hwnd, message, wParam, lParam);
}

Window::Window(HINSTANCE instance)
{
    WNDCLASS wc{};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"CrystalEngineWindow";
    if (!RegisterClass(&wc))
        Check(HRESULT_FROM_WIN32(GetLastError()), "RegisterClass");

    constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rect{0, 0, Width, Height};
    if (!AdjustWindowRect(&rect, style, FALSE))
        Check(HRESULT_FROM_WIN32(GetLastError()), "AdjustWindowRect");
    handle = CreateWindow(wc.lpszClassName, L"Crystal Engine", style, CW_USEDEFAULT, CW_USEDEFAULT,
        rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr, instance, nullptr);
    if (!handle)
        Check(HRESULT_FROM_WIN32(GetLastError()), "CreateWindow");
    ShowWindow(handle, SW_SHOW);
}

Window::~Window()
{
    DestroyWindow(handle);
}

bool Window::ProcessMessages() const
{
    MSG msg{};
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
    {
        if (msg.message == WM_QUIT)
            return false;
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return true;
}
