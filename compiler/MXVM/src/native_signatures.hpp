#pragma once

#include "../modules/mxvk/mxvk_api.h"
#include <cstdint>
#include <string>
#include <type_traits>
#include <unordered_map>

namespace mxvm::native {
struct NativeSignature {
    const char *module;
    const char *result;
    const char *parameters;
    const char *return_slot;
    const char *link_name = nullptr;
};

template <typename T>
constexpr const char *mxvk_return_slot = std::is_floating_point_v<T> ? "f" : "i";

// Native helpers with fixed C ABI signatures.
inline const std::unordered_map<std::string, NativeSignature> native_signatures = {
    {"cstd_ready", {"cstd", "int", "void", "i"}},
    {"cstd_dir_path_text", {"cstd", "const char *", "unsigned long long, int", "p"}},
#define CSTD_API(result, name, params, args, slot) {#name, {"cstd", #result, #params, slot}},
#include "../modules/cstd/api.def"
#undef CSTD_API
#define GFX_API(result, name, params, args, slot) {#name, {"gfx", #result, #params, slot}},
#include "../modules/gfx/api.def"
#undef GFX_API
#define LSC_API(result, name, args, slot) {#name, {"lsc", #result, #args, slot}},
#include "../modules/lsc/api.def"
#undef LSC_API
    {"argc", {"std", "int", "void", "i"}},
    {"argv", {"std", "const char *", "int", "p"}},
    {"set_program_args", {"std", "void", "int, const char **", nullptr}},
    {"free_program_args", {"std", "void", "void", nullptr}},
    {"release", {"std", "void", "void *", nullptr}},
    {"float_to_int", {"std", "int64_t", "double", "i"}},
    {"int_to_float", {"std", "double", "int64_t", "f"}},
    {"fsize", {"io", "int64_t", "FILE *", "i"}},
    {"mxvm_fgets", {"io", "char *", "FILE *", "p"}},
    {"seed_random", {"io", "int64_t", "void", "i"}},
    {"rand_number", {"io", "int64_t", "int64_t", "i"}},
    {"strfind", {"string", "int64_t", "const char *, const char *, long", "i"}},
    {"substr", {"string", "int64_t", "char *, int64_t, const char *, int64_t, int64_t", "i"}},
    {"strat", {"string", "int64_t", "const char *, int64_t", "i"}},
    {"pos", {"string", "int64_t", "const char *, const char *", "i"}},
    {"inttostr", {"string", "char *", "int64_t", "p"}},
    {"realtostr", {"string", "char *", "double", "p"}},
    {"copy", {"string", "char *", "const char *, int64_t, int64_t", "p"}},
    {"insert", {"string", "char *", "const char *, const char *, int64_t", "p"}},
    {"delete", {"string", "char *", "const char *, int64_t, int64_t", "p", "delete_str"}},
    {"delete_str", {"string", "char *", "const char *, int64_t, int64_t", "p"}},
    {"strtoint", {"string", "int64_t", "const char *", "i"}},
    {"init", {"sdl", "int64_t", "void", "i"}},
    {"quit", {"sdl", "void", "void", nullptr}},
    {"create_window", {"sdl", "int64_t", "const char *, int64_t, int64_t, int64_t, int64_t, int64_t", "i"}},
    {"set_window_title", {"sdl", "void", "int64_t, const char *", nullptr}},
    {"set_window_position", {"sdl", "void", "int64_t, int64_t, int64_t", nullptr}},
    {"get_window_size", {"sdl", "void", "int64_t, int64_t *, int64_t *", nullptr}},
    {"set_window_fullscreen", {"sdl", "void", "int64_t, int64_t", nullptr}},
    {"set_window_icon", {"sdl", "void", "uint64_t, const char *", nullptr}},
    {"create_renderer", {"sdl", "int64_t", "int64_t, int64_t, int64_t", "i"}},
    {"get_renderer_output_size", {"sdl", "void", "int64_t, int64_t *, int64_t *", nullptr}},
    {"destroy_window", {"sdl", "void", "int64_t", nullptr}},
    {"destroy_renderer", {"sdl", "void", "int64_t", nullptr}},
    {"destroy_texture", {"sdl", "void", "int64_t", nullptr}},
    {"load_texture", {"sdl", "int64_t", "int64_t, const char *", "i"}},
    {"load_texture_color_key", {"sdl", "int64_t", "int64_t, const char *", "i"}},
    {"load_texture_color_key_rgb", {"sdl", "int64_t", "int64_t, const char *, int64_t, int64_t, int64_t", "i"}},
    {"init_text", {"sdl", "int64_t", "void", "i"}},
    {"quit_text", {"sdl", "void", "void", nullptr}},
    {"load_font", {"sdl", "int64_t", "const char *, int64_t", "i"}},
    {"draw_text", {"sdl", "void", "int64_t, int64_t, const char *, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"set_draw_color", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"draw_point", {"sdl", "void", "int64_t, int64_t, int64_t", nullptr}},
    {"draw_line", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"draw_rect", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"fill_rect", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"render_texture", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"fill_noise_texture", {"sdl", "int64_t", "int64_t", "i"}},
    {"update_texture", {"sdl", "int64_t", "int64_t, const void *, int64_t", "i"}},
    {"lock_texture", {"sdl", "int64_t", "int64_t, void **, int64_t *", "i"}},
    {"unlock_texture", {"sdl", "void", "int64_t", nullptr}},
    {"create_render_target", {"sdl", "int64_t", "int64_t, int64_t, int64_t", "i"}},
    {"set_render_target", {"sdl", "void", "int64_t, int64_t", nullptr}},
    {"destroy_render_target", {"sdl", "void", "int64_t", nullptr}},
    {"present_scaled", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"present_stretched", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"clear", {"sdl", "void", "int64_t", nullptr}},
    {"present", {"sdl", "void", "int64_t", nullptr}},
    {"get_ticks", {"sdl", "int64_t", "void", "i"}},
    {"delay", {"sdl", "void", "int64_t", nullptr}},
    {"open_audio", {"sdl", "int64_t", "int64_t, int64_t, int64_t, int64_t", "i"}},
    {"close_audio", {"sdl", "void", "void", nullptr}},
    {"pause_audio", {"sdl", "void", "int64_t", nullptr}},
    {"load_wav", {"sdl", "int64_t", "const char *, int64_t *, int64_t *, int64_t *", "i"}},
    {"free_wav", {"sdl", "void", "int64_t", nullptr}},
    {"queue_audio", {"sdl", "int64_t", "const void *, int64_t", "i"}},
    {"get_queued_audio_size", {"sdl", "int64_t", "void", "i"}},
    {"clear_queued_audio", {"sdl", "void", "void", nullptr}},
    {"create_rgb_surface", {"sdl", "int64_t", "int64_t, int64_t, int64_t", "i"}},
    {"free_surface", {"sdl", "void", "int64_t", nullptr}},
    {"blit_surface", {"sdl", "int64_t", "int64_t, int64_t, int64_t, int64_t", "i"}},
    {"get_mouse_buttons", {"sdl", "int64_t", "void", "i"}},
    {"get_relative_mouse_x", {"sdl", "int64_t", "void", "i"}},
    {"get_relative_mouse_y", {"sdl", "int64_t", "void", "i"}},
    {"get_relative_mouse_buttons", {"sdl", "int64_t", "void", "i"}},
    {"get_num_keys", {"sdl", "int64_t", "void", "i"}},
    {"set_clipboard_text", {"sdl", "void", "const char *", nullptr}},
    {"get_clipboard_text", {"sdl", "const char *", "void", "p"}},
    {"show_cursor", {"sdl", "void", "int64_t", nullptr}},
    {"create_texture", {"sdl", "int64_t", "int64_t, int64_t, int64_t, int64_t, int64_t", "i"}},
    {"poll_event", {"sdl", "int64_t", "void", "i"}},
    {"get_event_type", {"sdl", "int64_t", "void", "i"}},
    {"get_key_code", {"sdl", "int64_t", "void", "i"}},
    {"get_mouse_button", {"sdl", "int64_t", "void", "i"}},
    {"get_mouse_x", {"sdl", "int64_t", "void", "i"}},
    {"get_mouse_y", {"sdl", "int64_t", "void", "i"}},
    {"get_mouse_state", {"sdl", "int64_t", "int64_t *, int64_t *", "i"}},
    {"get_relative_mouse_state", {"sdl", "int64_t", "int64_t *, int64_t *", "i"}},
    {"get_keyboard_state", {"sdl", "int64_t", "int64_t *", "i"}},
    {"is_key_pressed", {"sdl", "int64_t", "int64_t", "i"}},
    {"bind_gamepad", {"sdl", "void", "int64_t, int64_t", nullptr}},
#define MXVK_SIGNATURE(ret, name, args, call_args) {#name, {"mxvk", #ret, #args, mxvk_return_slot<ret>}},
    MXVK_API_RET(MXVK_SIGNATURE)
#undef MXVK_SIGNATURE
#define MXVK_SIGNATURE(name, args, call_args) {#name, {"mxvk", "void", #args, nullptr}},
    MXVK_API_VOID(MXVK_SIGNATURE)
#undef MXVK_SIGNATURE
    {"mxvk_console_line", {"mxvk", "char *", "void", "p"}},
    {"mxvk_console_text_equal", {"mxvk", "int", "const char *, const char *", "i"}},
};
} // namespace mxvm::native
