#include "mxvk.h"
#include <mxvm/icode.hpp>
#include <stdexcept>

using mxvm::Operand;
using mxvm::Program;

static mxvm::Variable &var(Program *p, const Operand &o) {
    if (!p->isVariable(o.op))
        throw mx::Exception("MXVK interpreter argument must be a variable: " + o.op);
    return p->getVariable(o.op);
}
static int64_t integer(Program *p, const Operand &o) {
    return p->isVariable(o.op) ? var(p, o).var_value.int_value : o.op_value;
}
static double real(Program *p, const Operand &o) {
    if (!p->isVariable(o.op)) return static_cast<double>(o.op_value);
    auto &v = var(p, o);
    return v.type == mxvm::VarType::VAR_FLOAT ? v.var_value.float_value : static_cast<double>(v.var_value.int_value);
}
static const char *text(Program *p, const Operand &o) {
    auto &v = var(p, o);
    if (v.type == mxvm::VarType::VAR_STRING) return v.var_value.str_value.c_str();
    if (v.var_value.ptr_value) return static_cast<const char *>(v.var_value.ptr_value);
    throw mx::Exception("MXVK interpreter string argument is null");
}
static void result_int(Program *p, int64_t value) {
    auto &r = p->vars["%rax"]; r.type = r.var_value.type = mxvm::VarType::VAR_INTEGER; r.var_value.int_value = value;
}
static void result_real(Program *p, double value) {
    auto &r = p->vars["%rax"]; r.type = r.var_value.type = mxvm::VarType::VAR_FLOAT; r.var_value.float_value = value;
}
static void result_ptr(Program *p, void *value) {
    auto &r = p->vars["%rax"]; r.type = r.var_value.type = mxvm::VarType::VAR_POINTER; r.var_value.ptr_value = value;
}

extern "C" void mxvm_mxvk_mxvk_open_window(Program *p, std::vector<Operand> &a) { result_int(p, mxvk_open_window(text(p,a[0]), integer(p,a[1]), integer(p,a[2]), integer(p,a[3]), integer(p,a[4]))); }
extern "C" void mxvm_mxvk_mxvk_close(Program *, std::vector<Operand> &) { mxvk_close(); }
extern "C" void mxvm_mxvk_mxvk_running(Program *p, std::vector<Operand> &) { result_int(p, mxvk_running()); }
extern "C" void mxvm_mxvk_mxvk_clear_color(Program *p, std::vector<Operand> &a) { result_int(p, mxvk_clear_color(integer(p,a[0]), integer(p,a[1]), integer(p,a[2]), integer(p,a[3]))); }
extern "C" void mxvm_mxvk_mxvk_present(Program *p, std::vector<Operand> &) { result_int(p, mxvk_present()); }
extern "C" void mxvm_mxvk_mxvk_width(Program *p, std::vector<Operand> &) { result_int(p, mxvk_width()); }
extern "C" void mxvm_mxvk_mxvk_font(Program *p, std::vector<Operand> &a) { result_int(p, mxvk_font(text(p,a[0]), integer(p,a[1]))); }
extern "C" void mxvm_mxvk_mxvk_text_width(Program *p, std::vector<Operand> &a) { result_int(p, mxvk_text_width(text(p,a[0]))); }
extern "C" void mxvm_mxvk_mxvk_model_load_ex(Program *p, std::vector<Operand> &a) { result_int(p, mxvk_model_load_ex(text(p,a[0]),text(p,a[1]),text(p,a[2]),text(p,a[3]),text(p,a[4]),integer(p,a[5]),integer(p,a[6]))); }
extern "C" void mxvm_mxvk_mxvk_model_params(Program *p, std::vector<Operand> &a) { result_int(p, mxvk_model_params(integer(p,a[0]),real(p,a[1]),real(p,a[2]),real(p,a[3]),real(p,a[4]))); }
extern "C" void mxvm_mxvk_mxvk_model_draw(Program *p, std::vector<Operand> &a) { result_int(p, mxvk_model_draw(integer(p,a[0]),real(p,a[1]),real(p,a[2]),real(p,a[3]),real(p,a[4]),real(p,a[5]),real(p,a[6]),real(p,a[7]))); }
extern "C" void mxvm_mxvk_mxvk_post_shader(Program *p, std::vector<Operand> &a) { result_int(p, mxvk_post_shader(text(p,a[0]))); }
extern "C" void mxvm_mxvk_mxvk_post_time(Program *p, std::vector<Operand> &a) { result_int(p, mxvk_post_time(integer(p,a[0]))); }
extern "C" void mxvm_mxvk_mxvk_camera(Program *p, std::vector<Operand> &a) { result_int(p, mxvk_camera(real(p,a[0]),real(p,a[1]),real(p,a[2]),real(p,a[3]),real(p,a[4]),real(p,a[5]),real(p,a[6]),real(p,a[7]),real(p,a[8]))); }
extern "C" void mxvm_mxvk_mxvk_text(Program *p, std::vector<Operand> &a) { result_int(p, mxvk_text(text(p,a[0]),integer(p,a[1]),integer(p,a[2]),integer(p,a[3]),integer(p,a[4]),integer(p,a[5]),integer(p,a[6]))); }
extern "C" void mxvm_mxvk_mxvk_mouse_x(Program *p, std::vector<Operand> &) { result_real(p, mxvk_mouse_x()); }
extern "C" void mxvm_mxvk_mxvk_mouse_y(Program *p, std::vector<Operand> &) { result_real(p, mxvk_mouse_y()); }
extern "C" void mxvm_mxvk_mxvk_mouse_wheel_y(Program *p, std::vector<Operand> &) { result_real(p, mxvk_mouse_wheel_y()); }
extern "C" void mxvm_mxvk_mxvk_mouse_button_down(Program *p, std::vector<Operand> &a) { result_int(p, mxvk_mouse_button_down(integer(p,a[0]))); }
extern "C" void mxvm_mxvk_mxvk_ticks(Program *p, std::vector<Operand> &) { result_int(p, static_cast<int64_t>(mxvk_ticks())); }
