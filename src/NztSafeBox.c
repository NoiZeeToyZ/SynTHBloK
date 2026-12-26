#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <setjmp.h>
#include <time.h>
#include "py/compile.h"
#include "py/gc.h"
#include "py/runtime.h"
#include "py/stackctrl.h"
#include "py/cstack.h"
#include "py/mphal.h"
#include "py/objstr.h"
#include "py/objmodule.h"
#include "shared/runtime/gchelper.h"
#include "NztSafeBox.h"
#include "NztSafeBoxPrelude.h"

#if defined(_WIN32)
#include <windows.h>
#define NZT_SETJMP(b) __builtin_setjmp(b)
#define NZT_LONGJMP(b) __builtin_longjmp(b, 1)
typedef void* nzt_jmp[5];
static LONG nzt_busy = 0;
static int nzt_try_lock(void) { return InterlockedCompareExchange(&nzt_busy, 1, 0) == 0; }
static void nzt_unlock(void) { InterlockedExchange(&nzt_busy, 0); }
#else
#include <pthread.h>
#define NZT_SETJMP(b) setjmp(b)
#define NZT_LONGJMP(b) longjmp(b, 1)
typedef jmp_buf nzt_jmp;
static pthread_mutex_t nzt_mu = PTHREAD_MUTEX_INITIALIZER;
static int nzt_try_lock(void) { return pthread_mutex_trylock(&nzt_mu) == 0; }
static void nzt_unlock(void) { pthread_mutex_unlock(&nzt_mu); }
#endif

static nzt_jmp nzt_abort_jmp;
static volatile int nzt_stop_flag = 0;
static volatile int nzt_running = 0;
static int nzt_hard_reason = 0;
static const nzt_py_sink* nzt_sink = NULL;
static size_t nzt_midi_total = 0;
static int nzt_midi_count = 0;
static char nzt_out[512];
static size_t nzt_out_len = 0;

#define NZT_MIDI_MAX_BYTES (8u * 1024u * 1024u)
#define NZT_MIDI_MAX_SAVES 32

void nzt_py_stop(void) { nzt_stop_flag = 1; }

void nzt_py_hook(void) {
    if (nzt_stop_flag && nzt_running) {
        nzt_hard_reason = NZT_PY_TIMEOUT;
        NZT_LONGJMP(nzt_abort_jmp);
    }
}

unsigned int nzt_py_seed(void) {
    unsigned int s = (unsigned int) time(NULL);
    s ^= (unsigned int) clock() * 2654435761u;
    s ^= (unsigned int) (uintptr_t) &s;
    return s ? s : 1u;
}

void mp_hal_stdout_tx_strn_cooked(const char* str, size_t len) {
    for (size_t i = 0; i < len; i++) {
        char c = str[i];
        if (c == '\r') continue;
        if (nzt_out_len + 1 >= sizeof(nzt_out)) {
            memmove(nzt_out, nzt_out + 256, nzt_out_len - 256);
            nzt_out_len -= 256;
        }
        nzt_out[nzt_out_len++] = c;
    }
    nzt_out[nzt_out_len] = 0;
}

mp_uint_t mp_hal_stdout_tx_strn(const char* str, size_t len) { mp_hal_stdout_tx_strn_cooked(str, len); return len; }

void gc_collect(void) {
    gc_collect_start();
    gc_helper_collect_regs_and_stack();
    gc_collect_end();
}

void nlr_jump_fail(void* val) {
    (void) val;
    nzt_hard_reason = NZT_PY_ERROR;
    NZT_LONGJMP(nzt_abort_jmp);
}

static mp_obj_t nzt_midi_fn(mp_obj_t name_in, mp_obj_t data_in) {
    mp_buffer_info_t bi;
    mp_get_buffer_raise(data_in, &bi, MP_BUFFER_READ);
    const char* name = mp_obj_str_get_str(name_in);
    if (bi.len < 14 || memcmp(bi.buf, "MThd", 4) != 0) {
        mp_raise_ValueError(MP_ERROR_TEXT("not MIDI data"));
    }
    if (nzt_midi_count >= NZT_MIDI_MAX_SAVES || nzt_midi_total + bi.len > NZT_MIDI_MAX_BYTES) {
        nzt_hard_reason = NZT_PY_TOOBIG;
        NZT_LONGJMP(nzt_abort_jmp);
    }
    nzt_midi_count++;
    nzt_midi_total += bi.len;
    if (nzt_sink && nzt_sink->midi) nzt_sink->midi(nzt_sink->user, name, (const uint8_t*) bi.buf, bi.len);
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(nzt_midi_obj, nzt_midi_fn);

static void nzt_exec_in(mp_obj_dict_t* globals, const char* src, size_t len, qstr name) {
    mp_obj_dict_t* old_g = mp_globals_get();
    mp_obj_dict_t* old_l = mp_locals_get();
    mp_globals_set(globals);
    mp_locals_set(globals);
    mp_lexer_t* lex = mp_lexer_new_from_str_len(name, src, len, 0);
    qstr source_name = lex->source_name;
    mp_parse_tree_t pt = mp_parse(lex, MP_PARSE_FILE_INPUT);
    mp_obj_t fun = mp_compile(&pt, source_name, false);
    mp_call_function_0(fun);
    mp_globals_set(old_g);
    mp_locals_set(old_l);
}

static mp_obj_dict_t* nzt_new_module(const char* name) {
    mp_obj_t m = mp_obj_new_module(qstr_from_str(name));
    return mp_obj_module_get_globals(m);
}

static void nzt_err_text(mp_obj_t exc, char* msg, size_t msgLen) {
    vstr_t v;
    vstr_init(&v, 256);
    mp_print_t pr = { &v, (mp_print_strn_t) vstr_add_strn };
    mp_obj_print_exception(&pr, exc);
    const char* s = vstr_null_terminated_str(&v);
    long line = -1;
    const char* p = s;
    while ((p = strstr(p, "File \"script\", line ")) != NULL) {
        line = strtol(p + 20, NULL, 10);
        p += 20;
    }
    const char* last = s;
    const char* q = s;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == ' ')) n--;
    for (q = s; q < s + n; q++) if (*q == '\n') last = q + 1;
    if (line >= 0) snprintf(msg, msgLen, "line %ld: %.*s", line, (int) (s + n - last), last);
    else snprintf(msg, msgLen, "%.*s", (int) (s + n - last), last);
    vstr_clear(&v);
}

int nzt_py_run(const char* code, size_t len, size_t heapBytes, const nzt_py_sink* sink,
               char* msg, size_t msgLen, char* out, size_t outLen) {
    if (msg && msgLen) msg[0] = 0;
    if (out && outLen) out[0] = 0;
    if (!nzt_try_lock()) {
        if (msg) snprintf(msg, msgLen, "another script is running");
        return NZT_PY_BUSY;
    }
    if (heapBytes < (1u << 20)) heapBytes = 1u << 20;
    void* heap = malloc(heapBytes);
    if (!heap) {
        nzt_unlock();
        if (msg) snprintf(msg, msgLen, "not enough memory");
        return NZT_PY_NOMEM;
    }
    volatile int rc = NZT_PY_OK;
    nzt_sink = sink;
    nzt_midi_total = 0;
    nzt_midi_count = 0;
    nzt_out_len = 0;
    nzt_out[0] = 0;
    nzt_hard_reason = 0;
    nzt_stop_flag = 0;
    int stack_top_marker = 0;
    MP_STATE_THREAD(nlr_top) = NULL;
    mp_stack_set_top(&stack_top_marker);
    mp_stack_set_limit(192 * 1024);
    gc_init(heap, (uint8_t*) heap + heapBytes);
    mp_init();
    nzt_running = 1;
    if (NZT_SETJMP(nzt_abort_jmp) == 0) {
        nlr_buf_t nlr;
        if (nlr_push(&nlr) == 0) {
            mp_obj_dict_t* lib = nzt_new_module("_nzt");
            mp_obj_dict_store(MP_OBJ_FROM_PTR(lib), MP_OBJ_NEW_QSTR(qstr_from_str("midi")), MP_OBJ_FROM_PTR(&nzt_midi_obj));
            mp_obj_dict_store(MP_OBJ_FROM_PTR(lib), MP_OBJ_NEW_QSTR(qstr_from_str("brandom")), mp_module_get_builtin(qstr_from_str("random"), true));
            mp_obj_dict_store(MP_OBJ_FROM_PTR(lib), MP_OBJ_NEW_QSTR(qstr_from_str("bcollections")), mp_module_get_builtin(qstr_from_str("collections"), true));
            for (size_t i = 0; nzt_prelude[i].name; i++) {
                mp_obj_dict_t* g = nzt_new_module(nzt_prelude[i].name);
                nzt_exec_in(g, nzt_prelude[i].src, strlen(nzt_prelude[i].src), qstr_from_str(nzt_prelude[i].name));
            }
            {
                mp_obj_t osm = mp_import_name(qstr_from_str("os"), mp_const_none, MP_OBJ_NEW_SMALL_INT(0));
                mp_obj_dict_store(MP_OBJ_FROM_PTR(&MP_STATE_VM(mp_loaded_modules_dict)), MP_OBJ_NEW_QSTR(qstr_from_str("os.path")), mp_load_attr(osm, qstr_from_str("path")));
            }
            mp_obj_dict_t* main_g = mp_obj_module_get_globals(mp_obj_new_module(MP_QSTR___main__));
            mp_obj_t shim = mp_import_name(qstr_from_str("_nzt_main"), mp_const_none, MP_OBJ_NEW_SMALL_INT(0));
            mp_obj_dict_t* sg = mp_obj_module_get_globals(shim);
            mp_obj_dict_store(MP_OBJ_FROM_PTR(main_g), MP_OBJ_NEW_QSTR(qstr_from_str("open")), mp_obj_dict_get(MP_OBJ_FROM_PTR(sg), MP_OBJ_NEW_QSTR(qstr_from_str("open"))));
            nzt_exec_in(main_g, code, len, qstr_from_str("script"));
            mp_obj_t fin = mp_obj_dict_get(MP_OBJ_FROM_PTR(sg), MP_OBJ_NEW_QSTR(qstr_from_str("finish")));
            mp_call_function_0(fin);
            nlr_pop();
        } else {
            mp_obj_t exc = MP_OBJ_FROM_PTR(nlr.ret_val);
            if (mp_obj_is_subclass_fast(MP_OBJ_FROM_PTR(mp_obj_get_type(exc)), MP_OBJ_FROM_PTR(&mp_type_SystemExit))) {
                nlr_buf_t nlr2;
                if (nlr_push(&nlr2) == 0) {
                    mp_obj_t shim = mp_import_name(qstr_from_str("_nzt_main"), mp_const_none, MP_OBJ_NEW_SMALL_INT(0));
                    mp_obj_t fin = mp_obj_dict_get(MP_OBJ_FROM_PTR(mp_obj_module_get_globals(shim)), MP_OBJ_NEW_QSTR(qstr_from_str("finish")));
                    mp_call_function_0(fin);
                    nlr_pop();
                } else {
                    rc = NZT_PY_ERROR;
                    if (msg) nzt_err_text(MP_OBJ_FROM_PTR(nlr2.ret_val), msg, msgLen);
                }
            } else {
                rc = mp_obj_is_subclass_fast(MP_OBJ_FROM_PTR(mp_obj_get_type(exc)), MP_OBJ_FROM_PTR(&mp_type_MemoryError)) ? NZT_PY_NOMEM : NZT_PY_ERROR;
                if (msg) nzt_err_text(exc, msg, msgLen);
            }
        }
    } else {
        rc = nzt_hard_reason ? nzt_hard_reason : NZT_PY_ERROR;
        if (msg) {
            if (rc == NZT_PY_TIMEOUT) snprintf(msg, msgLen, "stopped: ran too long");
            else if (rc == NZT_PY_TOOBIG) snprintf(msg, msgLen, "stopped: too much MIDI");
            else snprintf(msg, msgLen, "stopped");
        }
    }
    nzt_running = 0;
    nzt_stop_flag = 0;
    MP_STATE_THREAD(nlr_top) = NULL;
    if (out && outLen) snprintf(out, outLen, "%s", nzt_out);
    nzt_sink = NULL;
    free(heap);
    nzt_unlock();
    return rc;
}

static mp_obj_t nzt_no_open(size_t n_args, const mp_obj_t* args, mp_map_t* kw) {
    (void) n_args; (void) args; (void) kw;
    mp_raise_OSError(1);
}
MP_DEFINE_CONST_FUN_OBJ_KW(mp_builtin_open_obj, 1, nzt_no_open);
