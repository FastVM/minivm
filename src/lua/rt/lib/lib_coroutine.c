
#include "../api/std.h"
#include "../coro.h"

const mx_std_reg_t mx_std_coroutine_regs[] = {
    (mx_std_reg_t) { .name = "create", .fn = mx_coro_create, .ffi = mx_ffi_coro_create },
    (mx_std_reg_t) { .name = "resume", .fn = mx_coro_resume, .ffi = mx_ffi_coro_resume },
    (mx_std_reg_t) { .name = "yield", .fn = mx_coro_yield, .ffi = mx_ffi_coro_yield },
    (mx_std_reg_t) { .name = "status", .fn = mx_coro_status, .ffi = mx_ffi_coro_status },
    (mx_std_reg_t) { .name = "running", .fn = mx_coro_running },
    (mx_std_reg_t) { .name = "isyieldable", .fn = mx_coro_isyieldable },
    (mx_std_reg_t) { .name = "close", .fn = mx_coro_close },
    (mx_std_reg_t) { .name = "wrap", .fn = mx_coro_wrap, .ffi = mx_ffi_coro_wrap },
    (mx_std_reg_t) {},
};

void mx_std_open_coroutine(mx_std_state_t *ls) {
    mx_std_newlib(ls, "coroutine", mx_std_coroutine_regs);
    mx_std_pop(ls, 1);
}
