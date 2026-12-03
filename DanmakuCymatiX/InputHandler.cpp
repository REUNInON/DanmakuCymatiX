#include "InputHandler.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>

bool InputHandler::Initialize()
{
	// 0. Check if already initialized
    if (m_isInitialized)
        return true;

    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
    {
        std::cerr << "[ERROR] SDL_InitSubSystem(GAMEPAD) failed: " << SDL_GetError() << "\n";
        return false;
    }

	// 1. Reset all bindings to default values, clear all input states, and open all connected gamepads
    ResetToDefaults();
    ClearStates();
    OpenAllGamepads_();

    m_isInitialized = true;
    return true;
}

void InputHandler::Shutdown()
{
	// 0. Check if already uninitialized
    if (!m_isInitialized)
        return;

	// 1. Close all gamepads and quit the SDL gamepad subsystem
    CloseAllGamepads_();
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);

	// 2. Clear all input states
    ClearStates();
    m_isInitialized = false;
}

void InputHandler::HandleEvent(const SDL_Event& event)
{
    switch (event.type)
    {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
    {
        if (event.key.repeat || event.key.scancode == SDL_SCANCODE_UNKNOWN)
            break;

        const bool isDown = (event.type == SDL_EVENT_KEY_DOWN);
        const SDL_Scancode scancode = event.key.scancode;

        if (isDown)
            m_lastActiveDevice = InputDevice::Keyboard;

        bool changed = false;
        for (size_t i = 0; i < ACTION_COUNT; ++i)
        {
            const uint32_t bit = 1u << static_cast<uint32_t>(i);

            if (m_bindings[i].keys[0] == scancode)
            {
                if (isDown) m_kbPrimaryMask |= bit;
                else        m_kbPrimaryMask &= ~bit;
                changed = true;
            }
            if (m_bindings[i].keys[1] == scancode)
            {
                if (isDown) m_kbSecondaryMask |= bit;
                else        m_kbSecondaryMask &= ~bit;
                changed = true;
            }
        }

        if (changed)
            RebuildCurrentMask_(true);
        break;
    }

    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
    {
        const GamepadInput input = GamepadInputFromSDLButton_(event.gbutton.button);
        if (input == GamepadInput::Invalid)
            break;

        const bool isDown = (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN);
        const SDL_JoystickID padId = event.gbutton.which;

        if (padId != m_activeGamepadId)
        {
            if (!isDown || !FindGamepad_(padId))
                break;
            SwitchActiveGamepad_(padId);
        }

        if (isDown)
            m_lastActiveDevice = InputDevice::Gamepad;

        ApplyGamepadInput_(input, isDown);
        break;
    }

    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
    {
        const uint8_t axis = event.gaxis.axis;
        const bool isLeftStick = (axis == SDL_GAMEPAD_AXIS_LEFTX || axis == SDL_GAMEPAD_AXIS_LEFTY);
        const bool isTrigger = (axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
        if (!isLeftStick && !isTrigger)
            break;

        const SDL_JoystickID padId = event.gaxis.which;

        if (isLeftStick)
        {
            const float normalized = std::clamp(static_cast<float>(event.gaxis.value) / 32767.0f, -1.0f, 1.0f);

            if (padId != m_activeGamepadId)
            {
                if (std::abs(normalized) <= m_innerDeadzone || !FindGamepad_(padId))
                    break;
                SwitchActiveGamepad_(padId);
            }

            if (axis == SDL_GAMEPAD_AXIS_LEFTX) m_analogX = normalized;
            else                                m_analogY = normalized;

            if ((m_analogX * m_analogX + m_analogY * m_analogY) > (m_innerDeadzone * m_innerDeadzone))
                m_lastActiveDevice = InputDevice::Gamepad;
        }
        else // Trigger axis (0 .. 32767)
        {
            const float value = std::clamp(static_cast<float>(event.gaxis.value) / 32767.0f, 0.0f, 1.0f);

            if (padId != m_activeGamepadId)
            {
                if (value < m_triggerThreshold || !FindGamepad_(padId))
                    break;
                SwitchActiveGamepad_(padId);
            }

            const float releaseThreshold = std::max(0.01f, m_triggerThreshold - 0.05f);
            bool& triggerState = (axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) ? m_leftTriggerDown : m_rightTriggerDown;
            const GamepadInput triggerInput = (axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER)
                ? GamepadInput::LeftTrigger
                : GamepadInput::RightTrigger;

            if (!triggerState && value >= m_triggerThreshold)
            {
                triggerState = true;
                m_lastActiveDevice = InputDevice::Gamepad;
                ApplyGamepadInput_(triggerInput, true);
            }
            else if (triggerState && value < releaseThreshold)
            {
                triggerState = false;
                ApplyGamepadInput_(triggerInput, false);
            }
        }
        break;
    }

    case SDL_EVENT_GAMEPAD_ADDED:
    {
        const SDL_JoystickID id = event.gdevice.which;
        if (FindGamepad_(id))
            break;

        SDL_Gamepad* pad = SDL_OpenGamepad(id);
        if (pad)
        {
            m_gamepads.push_back({ id, pad });
            if (m_activeGamepadId == 0)
                m_activeGamepadId = id;
        }
        break;
    }

    case SDL_EVENT_GAMEPAD_REMOVED:
    {
        const SDL_JoystickID removedId = event.gdevice.which;
        for (auto it = m_gamepads.begin(); it != m_gamepads.end(); ++it)
        {
            if (it->id == removedId)
            {
                SDL_CloseGamepad(it->handle);
                m_gamepads.erase(it);
                break;
            }
        }

        if (m_activeGamepadId == removedId)
        {
            m_activeGamepadId = m_gamepads.empty() ? 0 : m_gamepads.front().id;
            m_gamepadMask = 0;
            m_analogX = 0.0f;
            m_analogY = 0.0f;
            m_leftTriggerDown = false;
            m_rightTriggerDown = false;
            RebuildCurrentMask_(true);
        }
        break;
    }

    case SDL_EVENT_WINDOW_FOCUS_LOST:
        ClearStates();
        break;

    default:
        break;
    }
}

void InputHandler::Update()
{
    m_pressedLatch = 0;
    m_releasedLatch = 0;
}

void InputHandler::ClearStates()
{
    m_kbPrimaryMask = 0;
    m_kbSecondaryMask = 0;
    m_gamepadMask = 0;
    m_currentMask = 0;
    m_pressedLatch = 0;
    m_releasedLatch = 0;
    m_analogX = 0.0f;
    m_analogY = 0.0f;
    m_leftTriggerDown = false;
    m_rightTriggerDown = false;
}

bool InputHandler::IsActionDown(GameAction action) const
{
    if (action >= GameAction::Count) return false;
    return (m_currentMask & ActionBit_(action)) != 0;
}

bool InputHandler::IsActionPressed(GameAction action) const
{
    if (action >= GameAction::Count) return false;
    return (m_pressedLatch & ActionBit_(action)) != 0;
}

bool InputHandler::IsActionReleased(GameAction action) const
{
    if (action >= GameAction::Count) return false;
    return (m_releasedLatch & ActionBit_(action)) != 0;
}

MoveAxis InputHandler::GetMoveAxis() const
{
    // 1. Digital input in Y-Up world space (Up = +1, Down = -1)
    float digitalX = 0.0f;
    float digitalY = 0.0f;

    if (IsActionDown(GameAction::MoveRight)) digitalX += 1.0f;
    if (IsActionDown(GameAction::MoveLeft))  digitalX -= 1.0f;
    if (IsActionDown(GameAction::MoveUp))    digitalY += 1.0f;
    if (IsActionDown(GameAction::MoveDown))  digitalY -= 1.0f;

    // 2. Scaled radial deadzone (inner -> outer) converted from SDL Y-Down to Y-Up
    float analogX = 0.0f;
    float analogY = 0.0f;
    const float rawX = m_analogX;
    const float rawY = -m_analogY;
    const float analogLen = std::sqrt(rawX * rawX + rawY * rawY);

    if (analogLen > m_innerDeadzone)
    {
        const float range = m_outerDeadzone - m_innerDeadzone; // Guaranteed >= MIN_DEADZONE_GAP
        const float scaled = std::clamp((analogLen - m_innerDeadzone) / range, 0.0f, 1.0f);
        analogX = (rawX / analogLen) * scaled;
        analogY = (rawY / analogLen) * scaled;
    }

    // 3. Combine & radial clamp (prevents diagonal sqrt(2) and hybrid 2x speed exploits)
    float finalX = digitalX + analogX;
    float finalY = digitalY + analogY;

    const float finalLenSq = finalX * finalX + finalY * finalY;
    if (finalLenSq > 1.0f)
    {
        const float invLen = 1.0f / std::sqrt(finalLenSq);
        finalX *= invLen;
        finalY *= invLen;
    }

    return { finalX, finalY };
}

GameAction InputHandler::BindKey(GameAction action, SDL_Scancode key, size_t slot)
{
    if (action >= GameAction::Count || slot >= ActionBinding::KEY_SLOTS)
        return GameAction::Count;

    const size_t targetIdx = static_cast<size_t>(action);
    GameAction displaced = GameAction::Count;

    if (key != SDL_SCANCODE_UNKNOWN)
    {
        for (size_t i = 0; i < ACTION_COUNT; ++i)
        {
            for (size_t s = 0; s < ActionBinding::KEY_SLOTS; ++s)
            {
                if (i == targetIdx && s == slot)
                    continue;

                if (m_bindings[i].keys[s] == key)
                {
                    m_bindings[i].keys[s] = SDL_SCANCODE_UNKNOWN;
                    const uint32_t bit = 1u << static_cast<uint32_t>(i);
                    if (s == 0) m_kbPrimaryMask &= ~bit;
                    else        m_kbSecondaryMask &= ~bit;

                    if (i != targetIdx)
                        displaced = static_cast<GameAction>(i);
                }
            }
        }
    }

    m_bindings[targetIdx].keys[slot] = key;
    const uint32_t targetBit = ActionBit_(action);
    if (slot == 0) m_kbPrimaryMask &= ~targetBit;
    else           m_kbSecondaryMask &= ~targetBit;

    RebuildCurrentMask_(false);
    return displaced;
}

GameAction InputHandler::BindGamepadInput(GameAction action, GamepadInput input)
{
    if (action >= GameAction::Count)
        return GameAction::Count;

    const size_t targetIdx = static_cast<size_t>(action);
    GameAction displaced = GameAction::Count;

    if (input != GamepadInput::Invalid)
    {
        for (size_t i = 0; i < ACTION_COUNT; ++i)
        {
            if (i == targetIdx)
                continue;

            if (m_bindings[i].gamepadInput == input)
            {
                m_bindings[i].gamepadInput = GamepadInput::Invalid;
                m_gamepadMask &= ~(1u << static_cast<uint32_t>(i));
                displaced = static_cast<GameAction>(i);
            }
        }
    }

    m_bindings[targetIdx].gamepadInput = input;
    m_gamepadMask &= ~ActionBit_(action);

    RebuildCurrentMask_(false);
    return displaced;
}

const ActionBinding& InputHandler::GetBinding(GameAction action) const
{
    assert(action < GameAction::Count && "GetBinding called with invalid GameAction!");
    const size_t idx = (action < GameAction::Count) ? static_cast<size_t>(action) : 0;
    return m_bindings[idx];
}

// IF ACTION IS ADDED TO GameAction ENUM, UPDATE ResetToDefaults() AND ACTION_COUNT ASSERT IN InputHandler.h
void InputHandler::ResetToDefaults()
{
    m_bindings[static_cast<size_t>(GameAction::MoveUp)] = { { SDL_SCANCODE_W,      SDL_SCANCODE_UP }, GamepadInput::DPadUp };
    m_bindings[static_cast<size_t>(GameAction::MoveDown)] = { { SDL_SCANCODE_S,      SDL_SCANCODE_DOWN }, GamepadInput::DPadDown };
    m_bindings[static_cast<size_t>(GameAction::MoveLeft)] = { { SDL_SCANCODE_A,      SDL_SCANCODE_LEFT }, GamepadInput::DPadLeft };
    m_bindings[static_cast<size_t>(GameAction::MoveRight)] = { { SDL_SCANCODE_D,      SDL_SCANCODE_RIGHT }, GamepadInput::DPadRight };
    m_bindings[static_cast<size_t>(GameAction::Focus)] = { { SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT }, GamepadInput::LeftTrigger };
    m_bindings[static_cast<size_t>(GameAction::Pause)] = { { SDL_SCANCODE_ESCAPE, SDL_SCANCODE_UNKNOWN }, GamepadInput::Start };

    ClearStates();
}

void InputHandler::SetInnerDeadzone(float deadzone)
{
    m_innerDeadzone = std::clamp(deadzone, 0.0f, m_outerDeadzone - MIN_DEADZONE_GAP);
}

void InputHandler::SetOuterDeadzone(float deadzone)
{
    m_outerDeadzone = std::clamp(deadzone, m_innerDeadzone + MIN_DEADZONE_GAP, 1.0f);
}

void InputHandler::SetDeadzones(float inner, float outer)
{
    const float clampedOuter = std::clamp(outer, MIN_DEADZONE_GAP, 1.0f);
    const float clampedInner = std::clamp(inner, 0.0f, clampedOuter - MIN_DEADZONE_GAP);
    m_innerDeadzone = clampedInner;
    m_outerDeadzone = clampedOuter;
}

void InputHandler::SetTriggerThreshold(float threshold)
{
    m_triggerThreshold = std::clamp(threshold, 0.05f, 0.95f);
}

GamepadInput InputHandler::GamepadInputFromSDLButton_(uint8_t sdlButton)
{
    if (sdlButton >= SDL_GAMEPAD_BUTTON_COUNT)
        return GamepadInput::Invalid;
    return static_cast<GamepadInput>(sdlButton);
}

void InputHandler::RebuildCurrentMask_(bool latchTransitions)
{
    const uint32_t nextMask = m_kbPrimaryMask | m_kbSecondaryMask | m_gamepadMask;
    if (latchTransitions)
    {
        m_pressedLatch |= (nextMask & ~m_currentMask);
        m_releasedLatch |= (~nextMask & m_currentMask);
    }
    m_currentMask = nextMask;
}

void InputHandler::ApplyGamepadInput_(GamepadInput input, bool isDown)
{
    if (input == GamepadInput::Invalid)
        return;

    bool changed = false;
    for (size_t i = 0; i < ACTION_COUNT; ++i)
    {
        if (m_bindings[i].gamepadInput == input)
        {
            const uint32_t bit = 1u << static_cast<uint32_t>(i);
            if (isDown) m_gamepadMask |= bit;
            else        m_gamepadMask &= ~bit;
            changed = true;
        }
    }

    if (changed)
        RebuildCurrentMask_(true);
}

void InputHandler::OpenAllGamepads_()
{
	// Open all connected gamepads and store their SDL_Gamepad* handles in m_gamepads. If no active gamepad is set, use the first one found.
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (!ids)
        return;

    for (int i = 0; i < count; ++i)
    {
        if (FindGamepad_(ids[i]))
            continue;

        SDL_Gamepad* pad = SDL_OpenGamepad(ids[i]);
        if (pad)
        {
            m_gamepads.push_back({ ids[i], pad });
            if (m_activeGamepadId == 0)
                m_activeGamepadId = ids[i];
        }
    }

    SDL_free(ids);
}

void InputHandler::CloseAllGamepads_()
{
	// Close all open gamepad handles and clear the list
    for (auto& entry : m_gamepads)
    {
        if (entry.handle)
            SDL_CloseGamepad(entry.handle);
    }
    m_gamepads.clear();
    m_activeGamepadId = 0;
}

SDL_Gamepad* InputHandler::FindGamepad_(SDL_JoystickID id) const
{
	// Search for a gamepad with SDL_JoystickID and return its SDL_Gamepad* handle, or nullptr if not found
    for (const auto& entry : m_gamepads)
    {
        if (entry.id == id)
            return entry.handle;
    }
    return nullptr;
}

void InputHandler::SwitchActiveGamepad_(SDL_JoystickID newId)
{
	// Switch the active gamepad to the one with SDL_JoystickID newId, resetting analog and trigger states
    m_activeGamepadId = newId;
    m_gamepadMask = 0;
    m_leftTriggerDown = false;
    m_rightTriggerDown = false;

	// Update analog stick values based on the new active gamepad
    if (SDL_Gamepad* pad = FindGamepad_(newId))
    {
        m_analogX = std::clamp(static_cast<float>(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX)) / 32767.0f, -1.0f, 1.0f);
        m_analogY = std::clamp(static_cast<float>(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY)) / 32767.0f, -1.0f, 1.0f);
    }
    else
    {
        m_analogX = 0.0f;
        m_analogY = 0.0f;
    }

    RebuildCurrentMask_(false);
}