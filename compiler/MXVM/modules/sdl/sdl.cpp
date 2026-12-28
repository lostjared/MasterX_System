/**
 * @file sdl.cpp
 * @brief SDL3 module C++ runtime bindings for the MXVM interpreter
 * @author Jared Bruni
 */
#include "mx_sdl.h"
#include "../native_call.hpp"

using mxvm::native::call_c;

// Window management functions
static void mxvm_sdl_get_window_size(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 3) {
        throw mx::Exception("sdl_get_window_size requires 3 arguments (window_id, w_var, h_var).");
    }

    int64_t window_id = program->isVariable(operand[0].op) ? program->getVariable(operand[0].op).var_value.int_value : operand[0].op_value;

    int64_t w = 0, h = 0;
    call_c(&get_window_size, window_id, &w, &h);

    // Store width in the second operand variable
    if (program->isVariable(operand[1].op)) {
        mxvm::Variable &w_var = program->getVariable(operand[1].op);
        w_var.type = mxvm::VarType::VAR_INTEGER;
        w_var.var_value.type = mxvm::VarType::VAR_INTEGER;
        w_var.var_value.int_value = w;
    }

    // Store height in the third operand variable
    if (program->isVariable(operand[2].op)) {
        mxvm::Variable &h_var = program->getVariable(operand[2].op);
        h_var.type = mxvm::VarType::VAR_INTEGER;
        h_var.var_value.type = mxvm::VarType::VAR_INTEGER;
        h_var.var_value.int_value = h;
    }
}

static void mxvm_sdl_get_renderer_output_size(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 3) {
        throw mx::Exception("sdl_get_renderer_output_size requires 3 arguments (renderer_id, w_var, h_var).");
    }

    int64_t renderer_id = program->isVariable(operand[0].op) ? program->getVariable(operand[0].op).var_value.int_value : operand[0].op_value;

    int64_t w = 0, h = 0;
    call_c(&get_renderer_output_size, renderer_id, &w, &h);

    // Store width in the second operand variable
    if (program->isVariable(operand[1].op)) {
        mxvm::Variable &w_var = program->getVariable(operand[1].op);
        w_var.type = mxvm::VarType::VAR_INTEGER;
        w_var.var_value.type = mxvm::VarType::VAR_INTEGER;
        w_var.var_value.int_value = w;
    }

    // Store height in the third operand variable
    if (program->isVariable(operand[2].op)) {
        mxvm::Variable &h_var = program->getVariable(operand[2].op);
        h_var.type = mxvm::VarType::VAR_INTEGER;
        h_var.var_value.type = mxvm::VarType::VAR_INTEGER;
        h_var.var_value.int_value = h;
    }
}

// Mouse functions
static void mxvm_sdl_get_mouse_state(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 2) {
        throw mx::Exception("sdl_get_mouse_state requires 2 arguments (x_var, y_var).");
    }

    int64_t x, y;
    int64_t result = call_c(&get_mouse_state, &x, &y);

    // Store x in the first operand variable
    if (program->isVariable(operand[0].op)) {
        mxvm::Variable &x_var = program->getVariable(operand[0].op);
        x_var.type = mxvm::VarType::VAR_INTEGER;
        x_var.var_value.type = mxvm::VarType::VAR_INTEGER;
        x_var.var_value.int_value = x;
    }

    // Store y in the second operand variable
    if (program->isVariable(operand[1].op)) {
        mxvm::Variable &y_var = program->getVariable(operand[1].op);
        y_var.type = mxvm::VarType::VAR_INTEGER;
        y_var.var_value.type = mxvm::VarType::VAR_INTEGER;
        y_var.var_value.int_value = y;
    }

    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = result;
}

static void mxvm_sdl_get_relative_mouse_state(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 2) {
        throw mx::Exception("sdl_get_relative_mouse_state requires 2 arguments (x_var, y_var).");
    }

    int64_t x, y;
    int64_t result = call_c(&get_relative_mouse_state, &x, &y);

    // Store x in the first operand variable
    if (program->isVariable(operand[0].op)) {
        mxvm::Variable &x_var = program->getVariable(operand[0].op);
        x_var.type = mxvm::VarType::VAR_INTEGER;
        x_var.var_value.type = mxvm::VarType::VAR_INTEGER;
        x_var.var_value.int_value = x;
    }

    // Store y in the second operand variable
    if (program->isVariable(operand[1].op)) {
        mxvm::Variable &y_var = program->getVariable(operand[1].op);
        y_var.type = mxvm::VarType::VAR_INTEGER;
        y_var.var_value.type = mxvm::VarType::VAR_INTEGER;
        y_var.var_value.int_value = y;
    }

    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = result;
}

// Keyboard functions
static void mxvm_sdl_get_keyboard_state(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 1) {
        throw mx::Exception("sdl_get_keyboard_state requires 1 argument (numkeys_var).");
    }

    int64_t numkeys;
    int64_t result = call_c(&get_keyboard_state, &numkeys);

    // Store numkeys in the operand variable
    if (program->isVariable(operand[0].op)) {
        mxvm::Variable &nk_var = program->getVariable(operand[0].op);
        nk_var.type = mxvm::VarType::VAR_INTEGER;
        nk_var.var_value.type = mxvm::VarType::VAR_INTEGER;
        nk_var.var_value.int_value = numkeys;
    }

    mxvm::native::set_pointer_result(program->vars["%rax"],
                                     reinterpret_cast<void *>(static_cast<uintptr_t>(result)));
}

// Audio functions
static void mxvm_sdl_load_wav(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 4) {
        throw mx::Exception("sdl_load_wav requires 4 arguments (file_path, audio_buf_var, audio_len_var, audio_spec_var).");
    }

    std::string file_path;
    if (program->isVariable(operand[0].op)) {
        mxvm::Variable &var = program->getVariable(operand[0].op);
        if (var.type == mxvm::VarType::VAR_STRING) {
            file_path = var.var_value.str_value;
        } else if (var.type == mxvm::VarType::VAR_POINTER) {
            file_path = std::string(reinterpret_cast<const char *>(var.var_value.ptr_value));
        }
    } else {
        file_path = operand[0].op;
    }

    int64_t audio_buf = 0, audio_len = 0, audio_spec = 0;
    int64_t result = call_c(&load_wav, file_path.c_str(), &audio_buf, &audio_len, &audio_spec);

    // Store results in variables
    if (program->isVariable(operand[1].op)) {
        mxvm::Variable &buf_var = program->getVariable(operand[1].op);
        buf_var.type = mxvm::VarType::VAR_INTEGER;
        buf_var.var_value.type = mxvm::VarType::VAR_INTEGER;
        buf_var.var_value.int_value = audio_buf;
    }

    if (program->isVariable(operand[2].op)) {
        mxvm::Variable &len_var = program->getVariable(operand[2].op);
        len_var.type = mxvm::VarType::VAR_INTEGER;
        len_var.var_value.type = mxvm::VarType::VAR_INTEGER;
        len_var.var_value.int_value = audio_len;
    }

    if (program->isVariable(operand[3].op)) {
        mxvm::Variable &spec_var = program->getVariable(operand[3].op);
        spec_var.type = mxvm::VarType::VAR_INTEGER;
        spec_var.var_value.type = mxvm::VarType::VAR_INTEGER;
        spec_var.var_value.int_value = audio_spec;
    }

    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = result;
}

static void mxvm_sdl_queue_audio(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 2) {
        throw mx::Exception("sdl_queue_audio requires 2 arguments (data, len).");
    }

    void *data = nullptr;
    if (program->isVariable(operand[0].op)) {
        mxvm::Variable &var = program->getVariable(operand[0].op);
        if (var.type == mxvm::VarType::VAR_POINTER) {
            data = var.var_value.ptr_value;
        }
    } else {
        data = reinterpret_cast<void *>(static_cast<uintptr_t>(operand[0].op_value));
    }

    int64_t len = program->isVariable(operand[1].op) ? program->getVariable(operand[1].op).var_value.int_value : operand[1].op_value;

    int64_t result = call_c(&queue_audio, data, len);
    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = result;
}

// Texture functions
static void mxvm_sdl_update_texture(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 3) {
        throw mx::Exception("sdl_update_texture requires 3 arguments (texture_id, pixels, pitch).");
    }

    int64_t texture_id = program->isVariable(operand[0].op) ? program->getVariable(operand[0].op).var_value.int_value : operand[0].op_value;

    void *pixels = nullptr;
    if (program->isVariable(operand[1].op)) {
        mxvm::Variable &var = program->getVariable(operand[1].op);
        if (var.type == mxvm::VarType::VAR_POINTER) {
            pixels = var.var_value.ptr_value;
        }
    } else {
        pixels = reinterpret_cast<void *>(static_cast<uintptr_t>(operand[1].op_value));
    }

    int64_t pitch = program->isVariable(operand[2].op) ? program->getVariable(operand[2].op).var_value.int_value : operand[2].op_value;

    int64_t result = call_c(&update_texture, texture_id, pixels, pitch);
    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = result;
}

static void mxvm_sdl_lock_texture(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 3) {
        throw mx::Exception("sdl_lock_texture requires 3 arguments (texture_id, pixels_var, pitch_var).");
    }

    int64_t texture_id = program->isVariable(operand[0].op) ? program->getVariable(operand[0].op).var_value.int_value : operand[0].op_value;

    void *pixels = nullptr;
    int64_t pitch = 0;
    int64_t result = call_c(&lock_texture, texture_id, &pixels, &pitch);

    // Store results in variables
    if (program->isVariable(operand[1].op)) {
        mxvm::native::set_pointer_result(program->getVariable(operand[1].op), pixels);
    }

    if (program->isVariable(operand[2].op)) {
        mxvm::Variable &pitch_var = program->getVariable(operand[2].op);
        pitch_var.type = mxvm::VarType::VAR_INTEGER;
        pitch_var.var_value.type = mxvm::VarType::VAR_INTEGER;
        pitch_var.var_value.int_value = pitch;
    }

    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = result;
}

extern "C" mxvm::NativeInvoke mxvm_native_lookup_v1(const char *name) noexcept {
    using namespace mxvm::native;
    static constexpr Export exports[] = {
        bind<init, Arguments::sdl>("mxvm_sdl_init"),
        bind<quit, Arguments::sdl>("mxvm_sdl_quit"),
        bind<create_window, Arguments::sdl>("mxvm_sdl_create_window"),
        bind<destroy_window, Arguments::sdl>("mxvm_sdl_destroy_window"),
        bind<set_window_title, Arguments::sdl>("mxvm_sdl_set_window_title"),
        bind<set_window_position, Arguments::sdl>("mxvm_sdl_set_window_position"),
        bind<set_window_fullscreen, Arguments::sdl>("mxvm_sdl_set_window_fullscreen"),
        bind<set_window_icon, Arguments::sdl>("mxvm_sdl_set_window_icon"),
        bind<create_renderer, Arguments::sdl>("mxvm_sdl_create_renderer"),
        bind<destroy_renderer, Arguments::sdl>("mxvm_sdl_destroy_renderer"),
        bind<set_draw_color, Arguments::sdl>("mxvm_sdl_set_draw_color"),
        bind<clear, Arguments::sdl>("mxvm_sdl_clear"),
        bind<present, Arguments::sdl>("mxvm_sdl_present"),
        bind<draw_point, Arguments::sdl>("mxvm_sdl_draw_point"),
        bind<draw_line, Arguments::sdl>("mxvm_sdl_draw_line"),
        bind<draw_rect, Arguments::sdl>("mxvm_sdl_draw_rect"),
        bind<fill_rect, Arguments::sdl>("mxvm_sdl_fill_rect"),
        bind<poll_event, Arguments::sdl>("mxvm_sdl_poll_event"),
        bind<get_event_type, Arguments::sdl>("mxvm_sdl_get_event_type"),
        bind<get_key_code, Arguments::sdl>("mxvm_sdl_get_key_code"),
        bind<get_mouse_x, Arguments::sdl>("mxvm_sdl_get_mouse_x"),
        bind<get_mouse_y, Arguments::sdl>("mxvm_sdl_get_mouse_y"),
        bind<get_mouse_button, Arguments::sdl>("mxvm_sdl_get_mouse_button"),
        bind<get_mouse_buttons, Arguments::sdl>("mxvm_sdl_get_mouse_buttons"),
        bind<get_relative_mouse_x, Arguments::sdl>("mxvm_sdl_get_relative_mouse_x"),
        bind<get_relative_mouse_y, Arguments::sdl>("mxvm_sdl_get_relative_mouse_y"),
        bind<get_relative_mouse_buttons, Arguments::sdl>("mxvm_sdl_get_relative_mouse_buttons"),
        bind<create_rgb_surface, Arguments::sdl, Result::pointer_handle>("mxvm_sdl_create_rgb_surface"),
        bind<free_surface, Arguments::sdl>("mxvm_sdl_free_surface"),
        bind<blit_surface, Arguments::sdl>("mxvm_sdl_blit_surface"),
        bind<is_key_pressed, Arguments::sdl>("mxvm_sdl_is_key_pressed"),
        bind<bind_gamepad, Arguments::sdl>("mxvm_sdl_bind_gamepad"),
        bind<get_num_keys, Arguments::sdl>("mxvm_sdl_get_num_keys"),
        bind<set_clipboard_text, Arguments::sdl>("mxvm_sdl_set_clipboard_text"),
        bind<get_clipboard_text, Arguments::sdl>("mxvm_sdl_get_clipboard_text"),
        bind<show_cursor, Arguments::sdl>("mxvm_sdl_show_cursor"),
        bind<create_texture, Arguments::sdl>("mxvm_sdl_create_texture"),
        bind<destroy_texture, Arguments::sdl>("mxvm_sdl_destroy_texture"),
        bind<load_texture, Arguments::sdl>("mxvm_sdl_load_texture"),
        bind<load_texture_color_key, Arguments::sdl>("mxvm_sdl_load_texture_color_key"),
        bind<load_texture_color_key_rgb, Arguments::sdl>("mxvm_sdl_load_texture_color_key_rgb"),
        bind<render_texture, Arguments::sdl>("mxvm_sdl_render_texture"),
        bind<fill_noise_texture, Arguments::sdl>("mxvm_sdl_fill_noise_texture"),
        bind<unlock_texture, Arguments::sdl>("mxvm_sdl_unlock_texture"),
        bind<get_ticks, Arguments::sdl>("mxvm_sdl_get_ticks"),
        bind<delay, Arguments::sdl>("mxvm_sdl_delay"),
        bind<open_audio, Arguments::sdl>("mxvm_sdl_open_audio"),
        bind<close_audio, Arguments::sdl>("mxvm_sdl_close_audio"),
        bind<pause_audio, Arguments::sdl>("mxvm_sdl_pause_audio"),
        bind<free_wav, Arguments::sdl>("mxvm_sdl_free_wav"),
        bind<get_queued_audio_size, Arguments::sdl>("mxvm_sdl_get_queued_audio_size"),
        bind<clear_queued_audio, Arguments::sdl>("mxvm_sdl_clear_queued_audio"),
        bind<init_text, Arguments::sdl>("mxvm_sdl_init_text"),
        bind<quit_text, Arguments::sdl>("mxvm_sdl_quit_text"),
        bind<load_font, Arguments::sdl>("mxvm_sdl_load_font"),
        bind<draw_text, Arguments::sdl>("mxvm_sdl_draw_text"),
        bind<create_render_target, Arguments::sdl>("mxvm_sdl_create_render_target"),
        bind<set_render_target, Arguments::sdl>("mxvm_sdl_set_render_target"),
        bind<destroy_render_target, Arguments::sdl>("mxvm_sdl_destroy_render_target"),
        bind<present_scaled, Arguments::sdl>("mxvm_sdl_present_scaled"),
        bind<present_stretched, Arguments::sdl>("mxvm_sdl_present_stretched"),
        bind_adapter<&mxvm_sdl_get_window_size>("mxvm_sdl_get_window_size"),
        bind_adapter<&mxvm_sdl_get_renderer_output_size>("mxvm_sdl_get_renderer_output_size"),
        bind_adapter<&mxvm_sdl_get_mouse_state>("mxvm_sdl_get_mouse_state"),
        bind_adapter<&mxvm_sdl_get_relative_mouse_state>("mxvm_sdl_get_relative_mouse_state"),
        bind_adapter<&mxvm_sdl_get_keyboard_state>("mxvm_sdl_get_keyboard_state"),
        bind_adapter<&mxvm_sdl_load_wav>("mxvm_sdl_load_wav"),
        bind_adapter<&mxvm_sdl_queue_audio>("mxvm_sdl_queue_audio"),
        bind_adapter<&mxvm_sdl_update_texture>("mxvm_sdl_update_texture"),
        bind_adapter<&mxvm_sdl_lock_texture>("mxvm_sdl_lock_texture"),
    };
    return find_export(name, exports);
}
