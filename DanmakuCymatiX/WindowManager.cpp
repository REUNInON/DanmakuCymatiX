#include "WindowManager.h"
#include <iostream>

bool WindowManager::Initialize(const WindowConfig& config)
{
	// 0. Check initialization
    if (m_isInitialized)
        return true;

	// 1. Initialize SDL video subsystem
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
    {
        std::cerr << "[ERROR] SDL_InitSubSystem(VIDEO) failed: " << SDL_GetError() << "\n";
        return false;
    }
    
	// 2. Create the window according to WindowConfig
    m_window = SDL_CreateWindow(config.title.c_str(), config.width, config.height, 0);
    if (!m_window)
    {
        std::cerr << "[ERROR] SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        return false;
    }

    m_width = config.width;
    m_height = config.height;
    m_shouldClose = false;
    m_isInitialized = true;

    return true;
}

void WindowManager::Shutdown()
{
	// 0. Check initialization
    if (!m_isInitialized)
        return;

	// 1. Destroy the SDL window and clean up SDL video subsystem
    if (m_window)
    {
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
    }

    SDL_QuitSubSystem(SDL_INIT_VIDEO);

    m_width = 0;
    m_height = 0;
    m_shouldClose = false;
    m_isInitialized = false;
}

void WindowManager::HandleEvent(const SDL_Event& event)
{
	// Handle window close events to set the shouldClose flag
    switch (event.type)
    {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        m_shouldClose = true;
        break;

    default:
        break;
    }
}

/// <summary>
/// Native window handle for Windows.
/// </summary>
/// <returns></returns>
HWND WindowManager::GetWindowHandle() const
{
    if (!m_window)
        return nullptr;

	// Retrieve the native window handle (HWND) from the SDL window
    SDL_PropertiesID props = SDL_GetWindowProperties(m_window);
    return static_cast<HWND>(SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
}