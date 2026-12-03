/* py_ast_host.c - Native C realizations of AstHost.metta's 16 moded external
 * capabilities for rulec-compiled Ast.module (included by py_ast_instance.c
 * after rc_rt.c, rc_atoms.c, ast_v1.generated.c, and rc_cetta_bridge.h).
 *
 * Exact semantics of langdef/python/host_literals.metta. */

#include "native/python/py_compiled_stages.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if CETTA_BUILD_WITH_GMP
#include <gmp.h>
#endif

static bool py_ast_syms_ready;
static SymbolId sym_py_None, sym_py_True, sym_py_False, sym_py_Bytes, sym_py_Complex;
static SymbolId sym_py_Text, sym_py_Empty, sym_py_tstr, sym_py_fstr;
static SymbolId sym_py_zero, sym_py_one, sym_py_three, sym_py_minus_one, sym_py_repr, sym_py_star;
static int py_ast_entry_j = -1;

static void py_ast_init(void) {
    if (py_ast_syms_ready) return;
    rc_bridge_init();
    sym_py_None = symbol_intern_cstr(g_symbols, "py:None");
    sym_py_True = symbol_intern_cstr(g_symbols, "py:True");
    sym_py_False = symbol_intern_cstr(g_symbols, "py:False");
    sym_py_Bytes = symbol_intern_cstr(g_symbols, "py:Bytes");
    sym_py_Complex = symbol_intern_cstr(g_symbols, "py:Complex");
    sym_py_Text = symbol_intern_cstr(g_symbols, "py:Text");
    sym_py_Empty = symbol_intern_cstr(g_symbols, "py:Empty");
    sym_py_tstr = symbol_intern_cstr(g_symbols, "py:tstr");
    sym_py_fstr = symbol_intern_cstr(g_symbols, "py:fstr");
    sym_py_zero = symbol_intern_cstr(g_symbols, "py:zero");
    sym_py_one = symbol_intern_cstr(g_symbols, "py:one");
    sym_py_three = symbol_intern_cstr(g_symbols, "py:three");
    sym_py_minus_one = symbol_intern_cstr(g_symbols, "py:minus-one");
    sym_py_repr = symbol_intern_cstr(g_symbols, "py:repr");
    sym_py_star = symbol_intern_cstr(g_symbols, "py:star");
    py_ast_entry_j = rc_bridge_judgment_of("python-ast:rewrite:10");
    py_ast_syms_ready = true;
}

typedef struct {
    char *data;
    size_t len, cap;
} PyAstBuf;

static void py_ast_buf_reserve(PyAstBuf *b, size_t extra) {
    if (b->len + extra + 1u <= b->cap) return;
    size_t cap = b->cap ? b->cap * 2u : 64u;
    while (cap < b->len + extra + 1u) cap *= 2u;
    char *p = (char *)realloc(b->data, cap);
    if (!p) abort();
    b->data = p;
    b->cap = cap;
}

static void py_ast_buf_put(PyAstBuf *b, const char *s, size_t n) {
    py_ast_buf_reserve(b, n);
    if (n) memcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = '\0';
}

static void py_ast_buf_putc(PyAstBuf *b, char c) {
    py_ast_buf_reserve(b, 1u);
    b->data[b->len++] = c;
    b->data[b->len] = '\0';
}

/* Generalized UTF-8 (admits lone surrogates 0xD800..0xDFFF, matching
 * str:from-codepoints-generalized in host_literals.metta). */
static void py_ast_buf_put_cp(PyAstBuf *b, uint32_t cp) {
    char tmp[4];
    size_t n = 0;
    if (cp <= 0x7Fu) {
        tmp[n++] = (char)cp;
    } else if (cp <= 0x7FFu) {
        tmp[n++] = (char)(0xC0u | (cp >> 6));
        tmp[n++] = (char)(0x80u | (cp & 0x3Fu));
    } else if (cp <= 0xFFFFu) {
        tmp[n++] = (char)(0xE0u | (cp >> 12));
        tmp[n++] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        tmp[n++] = (char)(0x80u | (cp & 0x3Fu));
    } else if (cp <= 0x10FFFFu) {
        tmp[n++] = (char)(0xF0u | (cp >> 18));
        tmp[n++] = (char)(0x80u | ((cp >> 12) & 0x3Fu));
        tmp[n++] = (char)(0x80u | ((cp >> 6) & 0x3Fu));
        tmp[n++] = (char)(0x80u | (cp & 0x3Fu));
    }
    py_ast_buf_put(b, tmp, n);
}

static int py_ast_hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

static T *py_ast_parse_int_base(const char *digits, size_t len, int base) {
    /* Fast path for small integers that fit in signed 64-bit */
    uint64_t acc = 0;
    bool overflow = false;
    uint64_t lim = (uint64_t)INT64_MAX / (uint64_t)base;
    for (size_t i = 0; i < len; i++) {
        int d = py_ast_hex_val(digits[i]);
        if (d < 0 || d >= base) return NULL;
        if (!overflow) {
            if (acc > lim || acc * (uint64_t)base > (uint64_t)INT64_MAX - (uint64_t)d)
                overflow = true;
            else
                acc = acc * (uint64_t)base + (uint64_t)d;
        }
    }
    if (!overflow) return rc_bridge_mk_int((int64_t)acc);
#if CETTA_BUILD_WITH_GMP
    char *tmp = (char *)malloc(len + 1u);
    if (!tmp) abort();
    memcpy(tmp, digits, len);
    tmp[len] = '\0';
    mpz_t z;
    mpz_init(z);
    int rc = mpz_set_str(z, tmp, base);
    free(tmp);
    if (rc != 0) { mpz_clear(z); return NULL; }
    char *dec = mpz_get_str(NULL, 10, z);
    mpz_clear(z);
    T *res = rc_bridge_mk_bigint_cstr(dec);
    free(dec);
    return res;
#else
    /* The digits, checked above, read as an exact integer. */
    CettaDecInt value, b, d;
    cetta_decint_init(&value);
    cetta_decint_init(&b);
    cetta_decint_init(&d);
    bool ok = cetta_decint_set_i64(&value, 0) && cetta_decint_set_i64(&b, base);
    for (size_t i = 0; ok && i < len; i++)
        ok = cetta_decint_set_i64(&d, py_ast_hex_val(digits[i])) &&
             cetta_decint_mul(&value, &value, &b) && cetta_decint_add(&value, &value, &d);
    T *res = ok ? rc_bridge_mk_decint(&value) : NULL;
    cetta_decint_free(&value);
    cetta_decint_free(&b);
    cetta_decint_free(&d);
    return res;
#endif
}

static double py_ast_parse_double(const char *s, size_t len) {
    char stack_b[128];
    char *buf = (len + 1u <= sizeof stack_b) ? stack_b : (char *)malloc(len + 1u);
    if (!buf) abort();
    memcpy(buf, s, len);
    buf[len] = '\0';
    errno = 0;
    char *end = NULL;
    double v = strtod(buf, &end);
    if (errno == ERANGE && fabs(v) >= HUGE_VAL) v = copysign(INFINITY, v);
    if (buf != stack_b) free(buf);
    return v;
}

static bool py_ast_is_float_literal(const char *s, size_t len) {
    for (size_t i = 0; i < len; i++)
        if (s[i] == '.' || s[i] == 'e' || s[i] == 'E') return true;
    return false;
}

T *rc_ext_py_number_10(T *text) {
    const char *s = NULL;
    size_t n = 0;
    if (!rc_bridge_str_of(text, &s, &n)) return NULL;
    PyAstBuf b = {0};
    py_ast_buf_reserve(&b, n);
    for (size_t i = 0; i < n; i++)
        if (s[i] != '_') py_ast_buf_putc(&b, s[i]);
    const char *t = b.data ? b.data : "";
    size_t tn = b.len;
    T *res = NULL;
    if (tn >= 2u && t[0] == '0' && (t[1] == 'x' || t[1] == 'X')) {
        res = py_ast_parse_int_base(t + 2, tn - 2u, 16);
    } else if (tn >= 2u && t[0] == '0' && (t[1] == 'o' || t[1] == 'O')) {
        res = py_ast_parse_int_base(t + 2, tn - 2u, 8);
    } else if (tn >= 2u && t[0] == '0' && (t[1] == 'b' || t[1] == 'B')) {
        res = py_ast_parse_int_base(t + 2, tn - 2u, 2);
    } else if (tn >= 1u && (t[tn - 1u] == 'j' || t[tn - 1u] == 'J')) {
        double imag = py_ast_parse_double(t, tn - 1u);
        res = rc_bridge_mk_expr2(sym_py_Complex, rc_bridge_mk_float(0.0), rc_bridge_mk_float(imag));
    } else if (py_ast_is_float_literal(t, tn)) {
        res = rc_bridge_mk_float(py_ast_parse_double(t, tn));
    } else {
        res = py_ast_parse_int_base(t, tn, 10);
    }
    free(b.data);
    return res;
}

static size_t py_ast_utf8_step(const char *s, size_t n, size_t i) {
    uint8_t c = (uint8_t)s[i];
    if (c < 0x80u) return 1u;
    size_t w = (c >> 5) == 6u ? 2u : (c >> 4) == 14u ? 3u : (c >> 3) == 30u ? 4u : 1u;
    return (i + w <= n) ? w : 1u;
}

static void py_ast_unescape(PyAstBuf *out, const char *s, size_t n, bool is_bytes) {
    size_t i = 0;
    while (i < n) {
        if (s[i] != '\\') {
            py_ast_buf_putc(out, s[i++]);
            continue;
        }
        i++;
        if (i >= n) { py_ast_buf_putc(out, '\\'); break; }
        char e = s[i++];
        if (!is_bytes && e == 'u' && i + 4u <= n) {
            uint32_t cp = 0;
            for (size_t k = 0; k < 4u; k++) cp = (cp << 4) | (uint32_t)py_ast_hex_val(s[i + k]);
            i += 4u;
            py_ast_buf_put_cp(out, cp);
        } else if (!is_bytes && e == 'U' && i + 8u <= n) {
            uint32_t cp = 0;
            for (size_t k = 0; k < 8u; k++) cp = (cp << 4) | (uint32_t)py_ast_hex_val(s[i + k]);
            i += 8u;
            py_ast_buf_put_cp(out, cp);
        } else if (e == 'x' && i + 2u <= n) {
            uint32_t cp = ((uint32_t)py_ast_hex_val(s[i]) << 4) | (uint32_t)py_ast_hex_val(s[i + 1u]);
            i += 2u;
            py_ast_buf_put_cp(out, cp);
        } else if (e == '\n') {
            /* line continuation */
        } else if (e == '\\' || e == '\'' || e == '"') {
            py_ast_buf_putc(out, e);
        } else if (e == 'a') { py_ast_buf_putc(out, 7);
        } else if (e == 'b') { py_ast_buf_putc(out, 8);
        } else if (e == 'f') { py_ast_buf_putc(out, 12);
        } else if (e == 'n') { py_ast_buf_putc(out, 10);
        } else if (e == 'r') { py_ast_buf_putc(out, 13);
        } else if (e == 't') { py_ast_buf_putc(out, 9);
        } else if (e == 'v') { py_ast_buf_putc(out, 11);
        } else if (e >= '0' && e <= '7') {
            uint32_t cp = (uint32_t)(e - '0');
            for (int k = 1; k < 3 && i < n && s[i] >= '0' && s[i] <= '7'; k++)
                cp = (cp << 3) | (uint32_t)(s[i++] - '0');
            py_ast_buf_put_cp(out, cp);
        } else {
            /* Keep backslash + full UTF-8 codepoint after it */
            size_t start = i - 1u;
            size_t step = py_ast_utf8_step(s, n, start);
            py_ast_buf_putc(out, '\\');
            py_ast_buf_put(out, s + start, step);
            i = start + step;
        }
    }
}

T *rc_ext_py_string_10(T *text) {
    const char *s = NULL;
    size_t n = 0;
    if (!rc_bridge_str_of(text, &s, &n)) return NULL;
    size_t qpos = 0;
    bool is_bytes = false, is_raw = false;
    while (qpos < n && s[qpos] != '\'' && s[qpos] != '"') {
        char c = s[qpos++];
        if (c == 'b' || c == 'B') is_bytes = true;
        else if (c == 'r' || c == 'R') is_raw = true;
    }
    if (qpos >= n) return NULL;
    size_t qlen = n - qpos;
    bool triple = (qlen >= 6u) &&
                  ((s[qpos] == '\'' && s[qpos + 1] == '\'' && s[qpos + 2] == '\'') ||
                   (s[qpos] == '"' && s[qpos + 1] == '"' && s[qpos + 2] == '"'));
    size_t pad = triple ? 3u : 1u;
    if (qlen < 2u * pad) return NULL;
    const char *body = s + qpos + pad;
    size_t blen = qlen - 2u * pad;
    if (is_bytes) {
        for (size_t i = 0; i < blen; i++)
            if ((uint8_t)body[i] >= 0x80u) return NULL;
    }
    T *str_val = NULL;
    if (is_raw) {
        str_val = rc_bridge_mk_str(body, blen);
    } else {
        PyAstBuf out = {0};
        py_ast_unescape(&out, body, blen, is_bytes);
        str_val = rc_bridge_mk_str(out.data ? out.data : "", out.len);
        free(out.data);
    }
    return is_bytes ? rc_bridge_mk_expr1(sym_py_Bytes, str_val) : str_val;
}

T *rc_ext_py_string_kind_10(T *text) {
    const char *s = NULL;
    size_t n = 0;
    if (!rc_bridge_str_of(text, &s, &n)) return NULL;
    for (size_t i = 0; i < n && s[i] != '\'' && s[i] != '"'; i++)
        if (s[i] == 'u' || s[i] == 'U') return rc_bridge_mk_str("u", 1u);
    return rc_bridge_mk_expr0(sym_py_None);
}

T *rc_ext_py_concat_110(T *a, T *b) {
    SymbolId ha = SYMBOL_ID_NONE, hb = SYMBOL_ID_NONE;
    uint32_t aa = 0, ab = 0;
    T *const *ka = NULL, *const *kb = NULL;
    bool ba = rc_bridge_is_expr(a, &ha, &aa, &ka) && ha == sym_py_Bytes && aa == 1u;
    bool bb = rc_bridge_is_expr(b, &hb, &ab, &kb) && hb == sym_py_Bytes && ab == 1u;
    if (ba != bb) return NULL;
    const char *sa = NULL, *sb = NULL;
    size_t la = 0, lb = 0;
    if (!rc_bridge_str_of(ba ? ka[0] : a, &sa, &la) ||
        !rc_bridge_str_of(bb ? kb[0] : b, &sb, &lb))
        return NULL;
    PyAstBuf out = {0};
    py_ast_buf_reserve(&out, la + lb);
    py_ast_buf_put(&out, sa, la);
    py_ast_buf_put(&out, sb, lb);
    T *joined = rc_bridge_mk_str(out.data ? out.data : "", out.len);
    free(out.data);
    return ba ? rc_bridge_mk_expr1(sym_py_Bytes, joined) : joined;
}

T *rc_ext_py_fstring_raw_10(T *start) {
    const char *s = NULL;
    size_t n = 0;
    if (!rc_bridge_str_of(start, &s, &n)) return NULL;
    for (size_t i = 0; i < n; i++)
        if (s[i] == 'r' || s[i] == 'R') return rc_bridge_mk_expr0(sym_py_True);
    return rc_bridge_mk_expr0(sym_py_False);
}

T *rc_ext_py_fstring_kind_10(T *start) {
    const char *s = NULL;
    size_t n = 0;
    if (!rc_bridge_str_of(start, &s, &n)) return NULL;
    for (size_t i = 0; i < n; i++)
        if (s[i] == 't' || s[i] == 'T') return rc_bridge_mk_expr0(sym_py_tstr);
    return rc_bridge_mk_expr0(sym_py_fstr);
}

T *rc_ext_py_strip_comments_10(T *text) {
    const char *s = NULL;
    size_t n = 0;
    if (!rc_bridge_str_of(text, &s, &n)) return NULL;
    PyAstBuf out = {0};
    py_ast_buf_reserve(&out, n);
    size_t i = 0;
    while (i < n) {
        char c = s[i];
        if (c == '#') {
            i++;
            while (i < n && s[i] != '\n') i++;
            if (i < n && s[i] == '\n') py_ast_buf_putc(&out, s[i++]);
        } else if (c == '\'' || c == '"') {
            char q = c;
            bool triple = (i + 2u < n && s[i + 1u] == q && s[i + 2u] == q);
            if (triple) {
                py_ast_buf_put(&out, s + i, 3u);
                i += 3u;
            } else {
                py_ast_buf_putc(&out, s[i++]);
            }
            while (i < n) {
                if (s[i] == '\\') {
                    py_ast_buf_putc(&out, s[i++]);
                    if (i < n) {
                        size_t w = py_ast_utf8_step(s, n, i);
                        py_ast_buf_put(&out, s + i, w);
                        i += w;
                    }
                } else if (s[i] == q) {
                    if (triple) {
                        if (i + 2u < n && s[i + 1u] == q && s[i + 2u] == q) {
                            py_ast_buf_put(&out, s + i, 3u);
                            i += 3u;
                            break;
                        }
                        py_ast_buf_putc(&out, s[i++]);
                    } else {
                        py_ast_buf_putc(&out, s[i++]);
                        break;
                    }
                } else {
                    py_ast_buf_putc(&out, s[i++]);
                }
            }
        } else {
            py_ast_buf_putc(&out, s[i++]);
        }
    }
    T *res = rc_bridge_mk_str(out.data ? out.data : "", out.len);
    free(out.data);
    return res;
}

T *rc_ext_py_debug_text_10(T *text) {
    const char *s = NULL;
    size_t n = 0;
    if (!rc_bridge_str_of(text, &s, &n)) return NULL;
    size_t pos = n;
    for (size_t i = n; i > 0u; i--) {
        if (s[i - 1u] == '=') { pos = i - 1u; break; }
    }
    if (pos == n) return rc_bridge_mk_str("", 0u);
    return rc_bridge_mk_str(s, pos);
}

T *rc_ext_py_fstring_middle_110(T *text, T *raw) {
    const char *s = NULL;
    size_t n = 0;
    if (!rc_bridge_str_of(text, &s, &n)) return NULL;
    if (n >= 2u && ((s[n - 2u] == '{' && s[n - 1u] == '{') ||
                    (s[n - 2u] == '}' && s[n - 1u] == '}')))
        n -= 1u;
    SymbolId h = SYMBOL_ID_NONE;
    uint32_t ar = 0;
    T *const *ka = NULL;
    bool is_raw = rc_bridge_is_expr(raw, &h, &ar, &ka) && h == sym_py_True && ar == 0u;
    T *res = NULL;
    if (is_raw) {
        res = (n == 0u) ? rc_bridge_mk_expr0(sym_py_Empty)
                        : rc_bridge_mk_expr1(sym_py_Text, rc_bridge_mk_str(s, n));
    } else {
        PyAstBuf out = {0};
        py_ast_unescape(&out, s, n, false);
        res = (out.len == 0u) ? rc_bridge_mk_expr0(sym_py_Empty)
                              : rc_bridge_mk_expr1(sym_py_Text, rc_bridge_mk_str(out.data, out.len));
        free(out.data);
    }
    return res;
}

T *rc_ext_py_conversion_10(T *letter) {
    const char *s = NULL;
    size_t n = 0;
    if (!rc_bridge_str_of(letter, &s, &n) || n != 1u) return NULL;
    if (s[0] == 'r') return rc_bridge_mk_int(114);
    if (s[0] == 's') return rc_bridge_mk_int(115);
    if (s[0] == 'a') return rc_bridge_mk_int(97);
    return NULL;
}

T *rc_ext_py_const_10(T *name) {
    SymbolId h = SYMBOL_ID_NONE;
    uint32_t ar = 0;
    T *const *ka = NULL;
    if (!rc_bridge_is_expr(name, &h, &ar, &ka) || ar != 0u) return NULL;
    if (h == sym_py_zero) return rc_bridge_mk_int(0);
    if (h == sym_py_one) return rc_bridge_mk_int(1);
    if (h == sym_py_three) return rc_bridge_mk_int(3);
    if (h == sym_py_minus_one) return rc_bridge_mk_int(-1);
    if (h == sym_py_repr) return rc_bridge_mk_int(114);
    if (h == sym_py_star) return rc_bridge_mk_str("*", 1u);
    return NULL;
}

T *rc_ext_py_capture_10(T *t) {
    const char *s = NULL;
    size_t n = 0;
    if (rc_bridge_str_of(t, &s, &n) && n == 1u && s[0] == '_')
        return rc_bridge_mk_expr0(sym_py_None);
    return t;
}

T *rc_ext_py_is_empty_10(T *v) {
    const char *s = NULL;
    size_t n = 0;
    if (rc_bridge_str_of(v, &s, &n) && n == 0u)
        return rc_bridge_mk_expr0(sym_py_True);
    return rc_bridge_mk_expr0(sym_py_False);
}

T *rc_ext_py_is_future_10(T *m) {
    const char *s = NULL;
    size_t n = 0;
    if (rc_bridge_str_of(m, &s, &n) && n == 10u && memcmp(s, "__future__", 10u) == 0)
        return rc_bridge_mk_expr0(sym_py_True);
    return rc_bridge_mk_expr0(sym_py_False);
}

T *rc_ext_py_add_110(T *a, T *b) {
    int64_t ia = 0, ib = 0;
    if (rc_atoms_int_of(a, (uint16_t)rc_bridge_c_int, &ia) &&
        rc_atoms_int_of(b, (uint16_t)rc_bridge_c_int, &ib)) {
        __int128 sum = (__int128)ia + (__int128)ib;
        if (sum >= INT64_MIN && sum <= INT64_MAX)
            return rc_bridge_mk_int((int64_t)sum);
    }
#if CETTA_BUILD_WITH_GMP
    mpz_t za, zb, zs;
    mpz_init(za); mpz_init(zb); mpz_init(zs);
    const uint8_t *bb = NULL;
    size_t bn = 0;
    bool oka = false, okb = false;
    if (rc_atoms_int_of(a, (uint16_t)rc_bridge_c_int, &ia)) {
        char buf[32]; snprintf(buf, sizeof buf, "%lld", (long long)ia);
        mpz_set_str(za, buf, 10); oka = true;
    } else if (rc_atoms_bigint_of(a, &bb, &bn)) {
        char *buf = (char *)malloc(bn + 1u); memcpy(buf, bb, bn); buf[bn] = '\0';
        oka = (mpz_set_str(za, buf, 10) == 0); free(buf);
    }
    if (rc_atoms_int_of(b, (uint16_t)rc_bridge_c_int, &ib)) {
        char buf[32]; snprintf(buf, sizeof buf, "%lld", (long long)ib);
        mpz_set_str(zb, buf, 10); okb = true;
    } else if (rc_atoms_bigint_of(b, &bb, &bn)) {
        char *buf = (char *)malloc(bn + 1u); memcpy(buf, bb, bn); buf[bn] = '\0';
        okb = (mpz_set_str(zb, buf, 10) == 0); free(buf);
    }
    T *res = NULL;
    if (oka && okb) {
        mpz_add(zs, za, zb);
        char *dec = mpz_get_str(NULL, 10, zs);
        int64_t fit = 0;
        if (cetta_bigint_text_fits_i64(dec, &fit)) res = rc_bridge_mk_int(fit);
        else res = rc_bridge_mk_bigint_cstr(dec);
        free(dec);
    }
    mpz_clear(za); mpz_clear(zb); mpz_clear(zs);
    return res;
#else
    CettaDecInt za, zb;
    cetta_decint_init(&za);
    cetta_decint_init(&zb);
    T *res = rc_bridge_decint_of(a, false, &za) && rc_bridge_decint_of(b, false, &zb) &&
             cetta_decint_add(&za, &za, &zb)
        ? rc_bridge_mk_decint(&za) : NULL;
    cetta_decint_free(&za);
    cetta_decint_free(&zb);
    return res;
#endif
}

T *rc_ext_py_dotted_110(T *a, T *b) {
    const char *sa = NULL, *sb = NULL;
    size_t la = 0, lb = 0;
    if (!rc_bridge_str_of(a, &sa, &la) || !rc_bridge_str_of(b, &sb, &lb)) return NULL;
    PyAstBuf out = {0};
    py_ast_buf_reserve(&out, la + 1u + lb);
    py_ast_buf_put(&out, sa, la);
    py_ast_buf_putc(&out, '.');
    py_ast_buf_put(&out, sb, lb);
    T *res = rc_bridge_mk_str(out.data, out.len);
    free(out.data);
    return res;
}

Atom *cetta_py_ast_rewrite(Arena *arena, const Atom *input) {
    static RC_HEAP_LOCAL bool heap_ready = false;
    if (!heap_ready) { rc_runtime_init(0); heap_ready = true; }
    py_ast_init();
    if (py_ast_entry_j < 0) return NULL;
    rc_runtime_reset();
    T *arg = rc_bridge_from_atom(input);
    T *args[1] = {arg};
    T *ans = rc_call(py_ast_entry_j, args);
    if (!ans) return NULL;
    return rc_bridge_to_atom(arena, ans);
}
