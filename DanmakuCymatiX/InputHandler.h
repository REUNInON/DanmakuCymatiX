#pragma once
#pragma comment(lib, "SDL3.lib")

#include <array>
#include <cstdint>
#include <vector>
#include <SDL3/SDL.h>

// ==============================================================================
// DATA TYPES & ENUMS
// ==============================================================================

// ALL GAME ACTIONS
enum class GameAction : uint8_t
{

	// ADD NEW ACTIONS HERE (before Count) AND UPDATE JSON SERIALIZATION IN InputHandler.cpp

    MoveUp,
    MoveDown,
    MoveLeft,
    MoveRight,
    Focus,
    Pause,
    Count // Sentinel for compile-time array resizing (Max 32 actions for uint32_t bitmask)
	// Do not add any new actions after Count!
};

// INPUT DEVICE TYPES
enum class InputDevice : uint8_t
{
    Keyboard,
    Gamepad
};

// GAMEPAD BUTTONS
enum class GamepadInput : int16_t
{
    Invalid = SDL_GAMEPAD_BUTTON_INVALID,
    South = SDL_GAMEPAD_BUTTON_SOUTH,         // Xbox A / PS Cross
    East = SDL_GAMEPAD_BUTTON_EAST,           // Xbox B / PS Circle
    West = SDL_GAMEPAD_BUTTON_WEST,           // Xbox X / PS Square
    North = SDL_GAMEPAD_BUTTON_NORTH,         // Xbox Y / PS Triangle
    Back = SDL_GAMEPAD_BUTTON_BACK,
    Guide = SDL_GAMEPAD_BUTTON_GUIDE,
    Start = SDL_GAMEPAD_BUTTON_START,
    LeftStick = SDL_GAMEPAD_BUTTON_LEFT_STICK,
    RightStick = SDL_GAMEPAD_BUTTON_RIGHT_STICK,
    LeftShoulder = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
    RightShoulder = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
    DPadUp = SDL_GAMEPAD_BUTTON_DPAD_UP,
    DPadDown = SDL_GAMEPAD_BUTTON_DPAD_DOWN,
    DPadLeft = SDL_GAMEPAD_BUTTON_DPAD_LEFT,
    DPadRight = SDL_GAMEPAD_BUTTON_DPAD_RIGHT,

    // Virtual digital buttons from analog trigger axes
    LeftTrigger = 100,
    RightTrigger = 101
};

// MOVE AXIS (Y-UP WORLD SPACE)
struct MoveAxis
{
    float x = 0.0f;
	float y = 0.0f; // Y-Up world space (Up = +1, Down = -1)
};

// SDL SCANCODE ACTION BINDING
struct ActionBinding
{
	// SDL_Scancode maps to physical USB HID positions (AZERTY/QWERTZ/Steam Deck Proton safe). UI display names are translated at render time via SDL_GetKeyFromScancode / SDL_GetKeyName.
    static constexpr size_t KEY_SLOTS = 2; // 0 = Primary, 1 = Secondary

	// Invalid scancode is SDL_SCANCODE_UNKNOWN (0) and invalid gamepad input is GamepadInput::Invalid (-1)
    std::array<SDL_Scancode, KEY_SLOTS> keys = { SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_UNKNOWN };
    GamepadInput gamepadInput = GamepadInput::Invalid;
};

// ==============================================================================
// INPUT HANDLER CLASS
// ==============================================================================

class InputHandler
{
public:
    static constexpr size_t ACTION_COUNT = static_cast<size_t>(GameAction::Count);
    static_assert(ACTION_COUNT <= 32, "GameAction count exceeds 32-bit bitmask capacity.");

	static constexpr float MIN_DEADZONE_GAP = 0.05f; // Analog inner/outer deadzone gap

    InputHandler() = default;
    ~InputHandler() { Shutdown(); }

    // Prevent copying (owns SDL_Gamepad* handles and subsystem lifecycle)
    InputHandler(const InputHandler&) = delete;
    InputHandler& operator=(const InputHandler&) = delete;

    bool Initialize();
    void Shutdown();

    // TODO: [Decision] Event-driven input via centralized Application SDL_PollEvent pump with multi-gamepad auto-switching. [Notes] Guards against SDL_SCANCODE_UNKNOWN (0) and invalid gamepad buttons. Automatically switches m_activeGamepadId when another connected pad receives intentional input (button press or axis past inner deadzone / trigger threshold).
    void HandleEvent(const SDL_Event& event);

    // TODO: [Decision] Clear pressed/released latches at the end of each simulation step. [Notes] Must stay synchronized with the unified fixed-timestep loop in Application so ultra-fast taps between ticks are latched and never dropped.
    void Update();

    // TODO: [Decision] Explicit state flush on window focus loss or ImGui keyboard capture. [Notes] Zeroes source masks, latches, triggers, and analog stick axes to prevent stuck-key bugs on Alt+Tab.
    void ClearStates();

    // TODO: [Decision] Branchless 32-bit bitmask queries with rising/falling edge latches. [Notes] Down reflects live held state; Pressed/Released read latched transitions so sub-frame taps never evaporate.
    bool IsActionDown(GameAction action) const;
    bool IsActionPressed(GameAction action) const;
    bool IsActionReleased(GameAction action) const;

    // TODO: [Decision] Y-Up world-space movement vector combining keyboard + D-Pad + analog stick with inner/outer radial deadzone and unit-circle clamping. [Notes] Matches DanmakuCS.hlsl / Main.cpp Y-Up convention (Up = +1, Down = -1). Outer deadzone ensures worn sticks still reach full 1.0 speed.
    MoveAxis GetMoveAxis() const;

    // Raw Y-Up analog stick vector (before deadzone) for live preview in the Settings UI
    MoveAxis GetRawAnalogAxis() const { return { m_analogX, -m_analogY }; }

    // TODO: [Decision] Auto-clear conflicting keybinds and return displaced GameAction for UI feedback. [Notes] Clears duplicate slot on the same action silently without reporting false self-displacement; returns GameAction::Count if no other action was displaced.
    GameAction BindKey(GameAction action, SDL_Scancode key, size_t slot = 0);
    GameAction BindGamepadInput(GameAction action, GamepadInput input);

    const ActionBinding& GetBinding(GameAction action) const;
    void ResetToDefaults();

    InputDevice GetLastActiveDevice() const { return m_lastActiveDevice; }

    // TODO: [Decision] Expose inner/outer deadzone and trigger threshold controls for Settings menu and JSON persistence. [Notes] Enforces inner <= outer - MIN_DEADZONE_GAP to guarantee safe normalization without division by zero. Use SetDeadzones() when loading both values from JSON to avoid order-dependent clamping.
    void SetInnerDeadzone(float deadzone);
    void SetOuterDeadzone(float deadzone);
    void SetDeadzones(float inner, float outer);
    void SetTriggerThreshold(float threshold);

    float GetInnerDeadzone() const { return m_innerDeadzone; }
    float GetOuterDeadzone() const { return m_outerDeadzone; }
    float GetTriggerThreshold() const { return m_triggerThreshold; }

private:
    struct GamepadEntry
    {
        SDL_JoystickID id = 0;
        SDL_Gamepad* handle = nullptr;
    };

    static constexpr uint32_t ActionBit_(GameAction action)
    {
        return 1u << static_cast<uint32_t>(action);
    }

    static GamepadInput GamepadInputFromSDLButton_(uint8_t sdlButton);

    // [Decision] Separate raw source masks OR'd into m_currentMask with optional edge latching. [Notes] Prevents releasing W from cancelling MoveUp while Up Arrow or Gamepad is held. Pass latchTransitions = false during rebinding to avoid spurious gameplay triggers.
    void RebuildCurrentMask_(bool latchTransitions = true);
    void ApplyGamepadInput_(GamepadInput input, bool isDown);

	// GAMEPAD MANAGEMENT
    void OpenAllGamepads_();
    void CloseAllGamepads_();
    SDL_Gamepad* FindGamepad_(SDL_JoystickID id) const;
    void SwitchActiveGamepad_(SDL_JoystickID newId);

    std::array<ActionBinding, ACTION_COUNT> m_bindings{};

    uint32_t m_kbPrimaryMask = 0;
    uint32_t m_kbSecondaryMask = 0;
    uint32_t m_gamepadMask = 0;

    uint32_t m_currentMask = 0;
    uint32_t m_pressedLatch = 0;
    uint32_t m_releasedLatch = 0;

    std::vector<GamepadEntry> m_gamepads;
    SDL_JoystickID m_activeGamepadId = 0;

    float m_analogX = 0.0f;
    float m_analogY = 0.0f; // Stored in raw SDL Y-Down; inverted to Y-Up in getters
    bool m_leftTriggerDown = false;
    bool m_rightTriggerDown = false;

    float m_innerDeadzone = 0.15f;
    float m_outerDeadzone = 0.92f;
    float m_triggerThreshold = 0.35f;

    InputDevice m_lastActiveDevice = InputDevice::Keyboard;
    bool m_isInitialized = false;
};