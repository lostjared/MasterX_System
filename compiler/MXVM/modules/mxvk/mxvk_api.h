#ifndef MXVM_MXVK_API_H
#define MXVM_MXVK_API_H

/* This list mirrors MXParser/examples/mxvk/mxvk.ls-h. */
#define MXVK_API_RET(X) \
 X(int, mxvk_open, (const char *title, int width, int height), (title, width, height)) \
 X(int, mxvk_open_window, (const char *title, int width, int height, int fullscreen, int vsync), (title, width, height, fullscreen, vsync)) \
 X(int, mxvk_open_headless, (int width, int height), (width, height)) \
 X(int, mxvk_running, (void), ()) \
 X(int, mxvk_console_attach, (const char *font, int size, const char *prompt), (font, size, prompt)) \
 X(int, mxvk_console_attach_layout, (const char *font, int size, const char *prompt, int fullscreen), (font, size, prompt, fullscreen)) \
 X(int, mxvk_console_set_font_size, (int size), (size)) \
 X(int, mxvk_console_visible, (void), ()) \
 X(int, mxvk_console_print, (const char *text), (text)) \
 X(int, mxvk_console_log, (const char *text), (text)) \
 X(int, mxvk_console_read, (void), ()) \
 X(int, mxvk_console_wait_for_source, (const char *source, int continuing, int blank), (source, continuing, blank)) \
 X(int, mxvk_console_eval, (const char *source, int background), (source, background)) \
 X(int, mxvk_console_background_load, (const char *path, const char *directory), (path, directory)) \
 X(int, mxvk_console_background_draw, (int sprite, float elapsed, int width, int height), (sprite, elapsed, width, height)) \
 X(int, mxvk_clear_color, (int red, int green, int blue, int alpha), (red, green, blue, alpha)) \
 X(int, mxvk_present, (void), ()) \
 X(int, mxvk_headless, (void), ()) \
 X(int, mxvk_width, (void), ()) \
 X(int, mxvk_height, (void), ()) \
 X(int, mxvk_render_size, (int width, int height), (width, height)) \
 X(int, mxvk_window_title, (const char *title), (title)) \
 X(int, mxvk_window_resizable, (int enabled), (enabled)) \
 X(int, mxvk_window_fullscreen, (int enabled), (enabled)) \
 X(int, mxvk_cursor, (int visible), (visible)) \
 X(int, mxvk_key, (void), ()) \
 X(int, mxvk_key_down, (int key), (key)) \
 X(int, mxvk_mouse_button, (void), ()) \
 X(int, mxvk_mouse_button_down, (int button), (button)) \
 X(float, mxvk_mouse_wheel_y, (void), ()) \
 X(float, mxvk_mouse_x, (void), ()) \
 X(float, mxvk_mouse_y, (void), ()) \
 X(unsigned long long, mxvk_ticks, (void), ()) \
 X(int, mxvk_gamepads, (void), ()) \
 X(int, mxvk_gamepad_open, (int index), (index)) \
 X(int, mxvk_gamepad_button, (int button), (button)) \
 X(int, mxvk_gamepad_axis, (int axis), (axis)) \
 X(int, mxvk_snapshot, (const char *path), (path)) \
 X(int, mxvk_readback, (int enabled), (enabled)) \
 X(long long, mxvk_pixel, (int x, int y), (x, y)) \
 X(int, mxvk_font, (const char *path, int size), (path, size)) \
 X(int, mxvk_font_default, (int size), (size)) \
 X(int, mxvk_preview_font, (const char *path, int size), (path, size)) \
 X(int, mxvk_text, (const char *text, int x, int y, int red, int green, int blue, int alpha), (text, x, y, red, green, blue, alpha)) \
 X(int, mxvk_preview_text, (const char *text, int x, int y, int red, int green, int blue, int alpha), (text, x, y, red, green, blue, alpha)) \
 X(int, mxvk_text_width, (const char *text), (text)) \
 X(int, mxvk_text_height, (const char *text), (text)) \
 X(int, mxvk_sprite_load, (const char *path, const char *vertex_shader, const char *fragment_shader), (path, vertex_shader, fragment_shader)) \
 X(int, mxvk_sprite_load_layers, (int sprite, const char *directory, const char *filenames, const char *fragment_shader), (sprite, directory, filenames, fragment_shader)) \
 X(int, mxvk_sprite_create, (int width, int height, const char *vertex_shader, const char *fragment_shader), (width, height, vertex_shader, fragment_shader)) \
 X(int, mxvk_sprite_destroy, (int sprite), (sprite)) \
 X(int, mxvk_sprite_width, (int sprite), (sprite)) \
 X(int, mxvk_sprite_height, (int sprite), (sprite)) \
 X(int, mxvk_sprite_draw, (int sprite, int x, int y, int width, int height), (sprite, x, y, width, height)) \
 X(int, mxvk_sprite_rotate, (int sprite, int x, int y, float scale_x, float scale_y, float radians), (sprite, x, y, scale_x, scale_y, radians)) \
 X(int, mxvk_sprite_fill, (int sprite, int red, int green, int blue, int alpha), (sprite, red, green, blue, alpha)) \
 X(int, mxvk_sprite_upload_hex, (int sprite, int width, int height, const char *rgba), (sprite, width, height, rgba)) \
 X(int, mxvk_sprite_filter, (int sprite, int linear), (sprite, linear)) \
 X(int, mxvk_sprite_params, (int sprite, float p1, float p2, float p3, float p4), (sprite, p1, p2, p3, p4)) \
 X(int, mxvk_sprite_effects, (int sprite, int enabled), (sprite, enabled)) \
 X(int, mxvk_video_sprite_create, (const char *directory), (directory)) \
 X(int, mxvk_video_shader_step, (int sprite, int direction), (sprite, direction)) \
 X(int, mxvk_video_shader_frame, (int sprite, float elapsed, float delta, float fps, unsigned int frame), (sprite, elapsed, delta, fps, frame)) \
 X(int, mxvk_post_shader, (const char *fragment_shader), (fragment_shader)) \
 X(int, mxvk_post_params, (float p1, float p2, float p3, float p4), (p1, p2, p3, p4)) \
 X(int, mxvk_post_time, (int enabled), (enabled)) \
 X(int, mxvk_post_clear, (void), ()) \
 X(int, mxvk_camera, (float x, float y, float z, float target_x, float target_y, float target_z, float fov, float near_clip, float far_clip), (x, y, z, target_x, target_y, target_z, fov, near_clip, far_clip)) \
 X(int, mxvk_sprite3d_load, (const char *path, const char *vertex_shader, const char *fragment_shader), (path, vertex_shader, fragment_shader)) \
 X(int, mxvk_sprite3d_draw, (int sprite, float x, float y, float z, float width, float height, float radians, int red, int green, int blue, int alpha), (sprite, x, y, z, width, height, radians, red, green, blue, alpha)) \
 X(int, mxvk_sprite3d_depth, (int sprite, int test, int write), (sprite, test, write)) \
 X(int, mxvk_sprite3d_destroy, (int sprite), (sprite)) \
 X(int, mxvk_model_load, (const char *path, const char *vertex_shader, const char *fragment_shader, const char *texture_manifest, const char *texture_base), (path, vertex_shader, fragment_shader, texture_manifest, texture_base)) \
 X(int, mxvk_model_load_ex, (const char *path, const char *vertex_shader, const char *fragment_shader, const char *texture_manifest, const char *texture_base, int alpha_blending, int normalize), (path, vertex_shader, fragment_shader, texture_manifest, texture_base, alpha_blending, normalize)) \
 X(int, mxvk_model_params, (int model, float p1, float p2, float p3, float p4), (model, p1, p2, p3, p4)) \
 X(int, mxvk_model_draw, (int model, float x, float y, float z, float rotate_x, float rotate_y, float rotate_z, float scale), (model, x, y, z, rotate_x, rotate_y, rotate_z, scale)) \
 X(int, mxvk_model_destroy, (int model), (model)) \
 X(int, mxvk_has_cuda, (void), ()) \
 X(int, mxvk_has_capture, (void), ()) \
 X(int, mxvk_has_audio, (void), ()) \
 X(int, mxvk_has_recording, (void), ()) \
 X(int, mxvk_record_start, (const char *path, float fps, const char *codec), (path, fps, codec)) \
 X(int, mxvk_record_start_options, (const char *path, float fps, const char *codec, const char *encoder_options, int manual), (path, fps, codec, encoder_options, manual)) \
 X(int, mxvk_record_present, (void), ()) \
 X(int, mxvk_record_stop, (void), ()) \
 X(int, mxvk_capture_file, (const char *path), (path)) \
 X(int, mxvk_capture_camera, (int device), (device)) \
 X(int, mxvk_capture_read, (int capture, int sprite, int flip_y), (capture, sprite, flip_y)) \
 X(double, mxvk_capture_get, (int capture, int property), (capture, property)) \
 X(int, mxvk_capture_close, (int capture), (capture)) \
 X(int, mxvk_audio_load, (const char *path, int music), (path, music)) \
 X(int, mxvk_audio_play, (int id, int music, int loops), (id, music, loops)) \
 X(int, mxvk_audio_playing, (int id, int music), (id, music)) \
 X(int, mxvk_audio_stop_music, (void), ())

#define MXVK_API_VOID(X) \
 X(mxvk_close, (void), ()) \
 X(mxvk_delay, (unsigned int milliseconds), (milliseconds)) \
 X(mxvk_gamepad_close, (void), ())

/* Functions exposed to the MXVM interpreter and language frontends. */
#define MXVK_VM_FUNCTIONS(X) \
 X(mxvk_open_window) \
 X(mxvk_open_headless) \
 X(mxvk_close) \
 X(mxvk_running) \
 X(mxvk_clear_color) \
 X(mxvk_readback) \
 X(mxvk_snapshot) \
 X(mxvk_present) \
 X(mxvk_width) \
 X(mxvk_height) \
 X(mxvk_font) \
 X(mxvk_font_default) \
 X(mxvk_text_width) \
 X(mxvk_text_height) \
 X(mxvk_model_load_ex) \
 X(mxvk_model_params) \
 X(mxvk_model_draw) \
 X(mxvk_post_shader) \
 X(mxvk_post_time) \
 X(mxvk_camera) \
 X(mxvk_sprite3d_load) \
 X(mxvk_sprite3d_draw) \
 X(mxvk_sprite3d_depth) \
 X(mxvk_sprite3d_destroy) \
 X(mxvk_text) \
 X(mxvk_mouse_x) \
 X(mxvk_mouse_y) \
 X(mxvk_mouse_wheel_y) \
 X(mxvk_mouse_button_down) \
 X(mxvk_ticks) \
 X(mxvk_delay) \
 X(mxvk_key) \
 X(mxvk_key_down) \
 X(mxvk_mouse_button) \
 X(mxvk_gamepads) \
 X(mxvk_gamepad_open) \
 X(mxvk_gamepad_button) \
 X(mxvk_gamepad_axis) \
 X(mxvk_gamepad_close) \
 X(mxvk_sprite_load) \
 X(mxvk_sprite_load_layers) \
 X(mxvk_sprite_upload_hex) \
 X(mxvk_sprite_destroy) \
 X(mxvk_sprite_draw) \
 X(mxvk_sprite_create) \
 X(mxvk_sprite_fill) \
 X(mxvk_sprite_params) \
 X(mxvk_sprite_effects) \
 X(mxvk_sprite_rotate) \
 X(mxvk_sprite_width) \
 X(mxvk_sprite_height) \
 X(mxvk_post_params) \
 X(mxvk_post_clear) \
 X(mxvk_has_audio) \
 X(mxvk_audio_load) \
 X(mxvk_audio_play) \
 X(mxvk_console_attach) \
 X(mxvk_console_attach_layout) \
 X(mxvk_console_visible) \
 X(mxvk_console_read) \
 X(mxvk_console_line) \
 X(mxvk_console_text_equal) \
 X(mxvk_console_print) \
 X(mxvk_console_log)

#endif
