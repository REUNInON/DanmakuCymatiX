#pragma once
#pragma comment(lib, "SDL3.lib")

#include <string>
#include <SDL3/SDL.h>

// Forward declaration for the native window handle type (platform-specific)
struct HWND__;
using HWND = HWND__*;

struct WindowConfig
{
    std::string title = "Danmaku CymatiX"; // GAME TITLE
    int width = 1600; // GAME WINDOW WIDTH
    int height = 1600; // GAME WINDOW HEIGHT

	// TODO: Consider adding high DPI support.
};

class WindowManager
{
public:
    WindowManager() = default;
    ~WindowManager() { Shutdown(); }

	// Prevent copying to ensure only one instance of WindowManager exists.
    WindowManager(const WindowManager&) = delete;
    WindowManager& operator=(const WindowManager&) = delete;

	// INITIALIZATION WITH CONFIG AND SHUTDOWN
    bool Initialize(const WindowConfig& config = WindowConfig());
    void Shutdown();

	// Handle SDL events: 
    void HandleEvent(const SDL_Event& event);

    bool ShouldClose() const { return m_shouldClose; }
    HWND GetWindowHandle() const;
	SDL_Window* GetSDLWindow() const { return m_window; } // FOR DEAR IMGUI

    int Width() const { return m_width; }
    int Height() const { return m_height; }

private:
    SDL_Window* m_window = nullptr;
    int m_width = 0;
    int m_height = 0;
    bool m_shouldClose = false;
    bool m_isInitialized = false;
};