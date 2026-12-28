#include "../modules/sdl/mx_sdl.h"
#include <SDL3/SDL.h>
#include <stdio.h>

static int events(Uint32 type, SDL_Keycode key) {
    int count = 0;
    while (poll_event()) {
        if (get_event_type() == type && get_key_code() == key) ++count;
    }
    return count;
}

static int exercise(void) {
    if (init() != 0) return 1;
    if (create_window("Gamepad", 0, 0, 32, 32, 0) < 0) return 2;
    bind_gamepad(SDL_GAMEPAD_BUTTON_SOUTH, SDL_SCANCODE_SPACE);
    bind_gamepad(-1, SDL_SCANCODE_RETURN);
    bind_gamepad(SDL_GAMEPAD_BUTTON_SOUTH, SDL_SCANCODE_COUNT);

    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
    if (!id) return 3;
    events(SDL_EVENT_KEY_DOWN, SDLK_SPACE);
    SDL_Joystick *stick = SDL_GetJoystickFromID(id);
    if (!stick || !SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_SOUTH, true)) return 4;
    if (events(SDL_EVENT_KEY_DOWN, SDLK_SPACE) != 1 || !is_key_pressed(SDL_SCANCODE_SPACE)) return 5;
    if (events(SDL_EVENT_KEY_DOWN, SDLK_SPACE) != 0) return 6;
    if (!SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_SOUTH, false)) return 7;
    if (events(SDL_EVENT_KEY_UP, SDLK_SPACE) != 1 || is_key_pressed(SDL_SCANCODE_SPACE)) return 8;
    if (!SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTX, -32000)) return 9;
    if (events(SDL_EVENT_KEY_DOWN, SDLK_LEFT) != 1 || !is_key_pressed(SDL_SCANCODE_LEFT)) return 10;
    if (!SDL_DetachVirtualJoystick(id)) return 11;
    if (events(SDL_EVENT_KEY_UP, SDLK_LEFT) != 1 || is_key_pressed(SDL_SCANCODE_LEFT)) return 12;
    return 0;
}

int main(void) {
    int status = exercise();
    if (status) fprintf(stderr, "Gamepad check %d failed: %s\n", status, SDL_GetError());
    quit();
    return status;
}
