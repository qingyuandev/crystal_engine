#pragma once
#include <windows.h>

class Window
{
public:
    static constexpr int Width = 960;
    static constexpr int Height = 540;
    explicit Window(HINSTANCE instance);
    ~Window();
    HWND Handle() const { return handle; }
    bool ProcessMessages() const;
private:
    HWND handle = nullptr;
};
