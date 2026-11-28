#pragma once

#include <string>
#include <SDL3/SDL.h>
#include <windows.h>

/***
 * Window Configuration Struct
 ***/
struct WindowConfig
{
    std::string title = "Danmaku CymatiX Project";
    int width = 1600;
    int height = 900;
};

class WindowManager
{
public:
    WindowManager() = default;
    ~WindowManager() { Shutdown(); }

    bool Initialize(const WindowConfig& config = WindowConfig());

    void Shutdown();

    // OS Event Listener
    void ProcessEvents();

	// Signal to the main loop that the window should close
    bool ShouldClose() const { return m_shouldClose; }

	// Return window size
    void GetSize(int& width, int& height) const;

	// DX12 Window Handle Getter for SwapChain Creation
    HWND GetWindowHandle() const;

private:
    SDL_Window* m_window = nullptr;
    int m_width = 0;
    int m_height = 0;
    bool m_shouldClose = false;
};