#include "WindowManager.h"
#include <iostream>

bool WindowManager::Initialize(const WindowConfig& config)
{
	// 1. Start the SDL video subsystem.
	// Only video (window) subsystem is needed. Audio, gamepad etc. might get added later. 
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
    {
        std::cerr << "[ERROR] SDL Video Initialization Failed: " << SDL_GetError() << "\n";
        return false;
    }

	// 2. Create the SDL window with the specified configuration.
    m_window = SDL_CreateWindow
    (
        config.title.c_str(),
        config.width,
        config.height,
		SDL_WINDOW_RESIZABLE // Window can be resized while running.
    );

    if (!m_window)
    {
        std::cerr << "[ERROR] SDL Window Creation Failed: " << SDL_GetError() << "\n";
        return false;
    }

    m_width = config.width;
    m_height = config.height;
    m_shouldClose = false;

    return true;
}

void WindowManager::Shutdown()
{
    if (m_window)
    {
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
    }

    // Yalnzca bizim başlattığımız alt sistemi kapat
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

void WindowManager::ProcessEvents()
{
    SDL_Event event;

    // İletim sisteminden gelen tm mesajlar kuyruktan çek
    while (SDL_PollEvent(&event))
    {
        switch (event.type)
        {
        case SDL_EVENT_QUIT:
            // Penceredeki 'X' tuuna basld
            m_shouldClose = true;
            break;

        case SDL_EVENT_WINDOW_RESIZED:
            // Ekran yeniden boyutlandnda boyutlar gncelle
            // (leride Renderer'daki Swapchain'i gncellemek iin bir event frlatacaz)
            m_width = event.window.data1;
            m_height = event.window.data2;
            break;

            // TODO: Klavye ve Mouse (Input) eventleri buraya decek,
            // bunlar InputHandler sfna paslayacaoz.
        }
    }
}

void WindowManager::GetSize(int& width, int& height) const
{
    width = m_width;
    height = m_height;
}

HWND WindowManager::GetWindowHandle() const
{
    // SDL3'ün yeni Properties API'si. Platform bamsz pencereden
    // dorudan Windows'a zel HWND değerini gvenle ekmemizi salar.
    SDL_PropertiesID props = SDL_GetWindowProperties(m_window);
    return (HWND)SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
}