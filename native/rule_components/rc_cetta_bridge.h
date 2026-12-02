/* rc_cetta_bridge.h - Generic CeTTa Atom <-> rulec rc_atoms (T *) bridge.
 *
 * Included inside a rulec module instance translation unit AFTER rc_rt.c,
 * rc_atoms.c, and the generated module C file (whose global names are isolated
 * by tools/rulec/instance_names.sh).  Provides O(1) lossless conversion between
 * CeTTa Atoms (int64, BigInt, float64, bool, string, symbol, expression) and
 * rulec's atoms representation (T *), plus uniform constructor/expression
 * helpers for C realizations of moded external capabilities (rc_ext_*).
 */
#ifndef RC_CETTA_BRIDGE_H
#define RC_CETTA_BRIDGE_H

#include "src/atom.h"
#include "src/decimal_integer.h"
#include "src/eval.h"
#include "src/petta_semantics.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    SymbolId sym;
    uint32_t arity;
    uint8_t is_expr;
    int ctor;
} RcBridgeSlot;

static bool rc_bridge_ready;
static int rc_bridge_c_int = -1;
static int rc_bridge_c_string = -1;
static int rc_bridge_c_symbol = -1;
static int rc_bridge_c_expression = -1;
static int rc_bridge_c_yes = -1;
static int rc_bridge_s_term = -1;
static SymbolId *rc_bridge_ctor_sym;
static uint8_t *rc_bridge_ctor_is_expr;
static RcBridgeSlot *rc_bridge_map;
static size_t rc_bridge_map_mask;

static inline uint64_t rc_bridge_hash_key(SymbolId sym, uint32_t arity, uint8_t is_expr) {
    uint64_t h = ((uint64_t)sym * UINT64_C(0x9e3779b97f4a7c15)) ^
                 ((uint64_t)arity * UINT64_C(0xbf58476d1ce4e5b9)) ^
                 ((uint64_t)is_expr * UINT64_C(0x94d049bb133111eb));
    h ^= h >> 30;
    h *= UINT64_C(0xbf58476d1ce4e5b9);
    h ^= h >> 27;
    h *= UINT64_C(0x94d049bb133111eb);
    return h ^ (h >> 31);
}

static inline int rc_bridge_lookup(SymbolId sym, uint32_t arity, uint8_t is_expr) {
    if (!rc_bridge_map) return -1;
    size_t i = (size_t)rc_bridge_hash_key(sym, arity, is_expr) & rc_bridge_map_mask;
    for (;;) {
        const RcBridgeSlot *s = &rc_bridge_map[i];
        if (s->ctor == 0) return -1;
        if (s->sym == sym && s->arity == arity && s->is_expr == is_expr)
            return s->ctor - 1;
        i = (i + 1u) & rc_bridge_map_mask;
    }
}

static void rc_bridge_insert(SymbolId sym, uint32_t arity, uint8_t is_expr, int ctor) {
    size_t i = (size_t)rc_bridge_hash_key(sym, arity, is_expr) & rc_bridge_map_mask;
    for (;;) {
        RcBridgeSlot *s = &rc_bridge_map[i];
        if (s->ctor == 0) {
            s->sym = sym;
            s->arity = arity;
            s->is_expr = is_expr;
            s->ctor = ctor + 1;
            return;
        }
        i = (i + 1u) & rc_bridge_map_mask;
    }
}

static void rc_bridge_init(void) {
    if (rc_bridge_ready) return;
    rc_components_init();
    for (int c = 0; c < rc_nctors; c++) {
        if (rc_ctor_judgment[c]) continue;
        const char *nm = rc_ctor_name[c];
        if (!strcmp(nm, "other integer")) rc_bridge_c_int = c;
        else if (!strcmp(nm, "other string")) rc_bridge_c_string = c;
        else if (!strcmp(nm, "other symbol")) rc_bridge_c_symbol = c;
        else if (!strcmp(nm, "other expression")) rc_bridge_c_expression = c;
        else if (!strcmp(nm, "yes") && !strcmp(rc_sort_name[rc_ctor_sort[c]], "Unit")) rc_bridge_c_yes = c;
    }
    rc_bridge_s_term = rc_bridge_c_int >= 0 ? rc_ctor_sort[rc_bridge_c_int] : 0;

    rc_bridge_ctor_sym = (SymbolId *)calloc((size_t)(rc_nctors > 0 ? rc_nctors : 1), sizeof(SymbolId));
    rc_bridge_ctor_is_expr = (uint8_t *)calloc((size_t)(rc_nctors > 0 ? rc_nctors : 1), sizeof(uint8_t));
    size_t cap = 64u;
    while (cap < (size_t)rc_nctors * 4u) cap *= 2u;
    rc_bridge_map = (RcBridgeSlot *)calloc(cap, sizeof(RcBridgeSlot));
    rc_bridge_map_mask = cap - 1u;

    for (int c = 0; c < rc_nctors; c++) {
        if (rc_ctor_judgment[c] || rc_ctor_sort[c] != rc_bridge_s_term) continue;
        if (c == rc_bridge_c_int || c == rc_bridge_c_string ||
            c == rc_bridge_c_symbol || c == rc_bridge_c_expression)
            continue;
        const char *nm = rc_ctor_name[c];
        size_t n = strlen(nm);
        if (n >= 2 && nm[0] == '"' && nm[n - 1] == '"') continue; /* string literal */
        if (n >= 1 && ((nm[0] >= '0' && nm[0] <= '9') ||
                       (nm[0] == '-' && n >= 2 && nm[1] >= '0' && nm[1] <= '9'))) {
            char *end = NULL;
            (void)strtoll(nm, &end, 10);
            if (end && *end == '\0') continue; /* int literal */
        }
        if (nm[0] == '(') {
            const char *sp = strrchr(nm, ' ');
            if (sp && sp > nm + 1) {
                SymbolId sym = symbol_intern_bytes(g_symbols, (const uint8_t *)(nm + 1),
                                                   (uint32_t)(sp - (nm + 1)));
                rc_bridge_ctor_sym[c] = sym;
                rc_bridge_ctor_is_expr[c] = 1u;
                rc_bridge_insert(sym, (uint32_t)rc_ctor_arity[c], 1u, c);
            }
        } else {
            SymbolId sym = symbol_intern_bytes(g_symbols, (const uint8_t *)nm, (uint32_t)n);
            rc_bridge_ctor_sym[c] = sym;
            rc_bridge_ctor_is_expr[c] = 0u;
            rc_bridge_insert(sym, 0u, 0u, c);
        }
    }
    rc_bridge_ready = true;
}

static inline int rc_bridge_judgment_of(const char *mode) {
    for (int c = 0; c < rc_nctors; c++)
        if (rc_ctor_judgment[c] && strcmp(rc_ctor_name[c], mode) == 0)
            return c;
    return -1;
}

static inline T *rc_bridge_mk_int(int64_t v) {
    return rc_atoms_int((uint16_t)rc_bridge_c_int, v);
}

static inline T *rc_bridge_mk_float(double v) {
    return rc_atoms_float((uint16_t)rc_bridge_c_int, v);
}

static inline T *rc_bridge_mk_bigint_bytes(const char *s, size_t len) {
    return rc_atoms_bigint((uint16_t)rc_bridge_c_int, (const uint8_t *)s, len);
}

static inline T *rc_bridge_mk_bigint_cstr(const char *s) {
    return rc_bridge_mk_bigint_bytes(s, strlen(s));
}

static inline T *rc_bridge_mk_bool(bool v) {
    return rc_atoms_bool((uint16_t)rc_bridge_c_int, v);
}

/* An integer term, machine or big (a bool as 0 or 1 when `bools`), as an
 * exact integer of decimal_integer.h; false for any other term. */
static inline bool rc_bridge_decint_of(const T *x, bool bools, CettaDecInt *out) {
    int64_t iv;
    bool bv;
    const uint8_t *bb;
    size_t bn;
    if (rc_atoms_int_of(x, (uint16_t)rc_bridge_c_int, &iv))
        return cetta_decint_set_i64(out, iv);
    if (bools && rc_atoms_bool_of(x, &bv))
        return cetta_decint_set_i64(out, bv ? 1 : 0);
    if (!rc_atoms_bigint_of(x, &bb, &bn))
        return false;
    char *text = (char *)malloc(bn + 1u);
    if (!text)
        abort();
    memcpy(text, bb, bn);
    text[bn] = '\0';
    bool ok = cetta_decint_set_text(out, text);
    free(text);
    return ok;
}

/* An exact integer as a term: a machine integer when it fits. */
static inline T *rc_bridge_mk_decint(const CettaDecInt *x) {
    int64_t small;
    if (cetta_decint_fits_i64(x, &small))
        return rc_bridge_mk_int(small);
    char *text = cetta_decint_text(x);
    if (!text)
        abort();
    T *r = rc_bridge_mk_bigint_cstr(text);
    free(text);
    return r;
}

static inline T *rc_bridge_mk_str(const char *s, size_t len) {
    return rc_atoms_bytes((uint16_t)rc_bridge_c_string, (const uint8_t *)s, len);
}

static inline T *rc_bridge_mk_cstr(const char *s) {
    return rc_bridge_mk_str(s, strlen(s));
}

static inline T *rc_bridge_mk_sym_id(SymbolId sym) {
    int c = rc_bridge_lookup(sym, 0u, 0u);
    if (c >= 0) return RC_NUL_symbolic(c);
    const char *b = symbol_bytes(g_symbols, sym);
    uint32_t n = symbol_len(g_symbols, sym);
    return rc_atoms_bytes((uint16_t)rc_bridge_c_symbol, (const uint8_t *)b, n);
}

static inline T *rc_bridge_mk_sym(const char *name) {
    return rc_bridge_mk_sym_id(symbol_intern_cstr(g_symbols, name));
}

static inline T *rc_bridge_mk_expr_id(SymbolId head, uint32_t arity, T *const *args) {
    int c = rc_bridge_lookup(head, arity, 1u);
    if (c >= 0) {
        if (arity == 0u || !args) return RC_NUL_symbolic(c);
        return rc_mkv((uint16_t)c, arity, args);
    }
    T *head_t = rc_bridge_mk_sym_id(head);
    T *stack_buf[16];
    T **buf = (arity + 1u <= 16u) ? stack_buf : (T **)malloc((size_t)(arity + 1u) * sizeof(T *));
    if (!buf) abort();
    buf[0] = head_t;
    if (arity && args) memcpy(buf + 1, args, (size_t)arity * sizeof(T *));
    T *res = rc_mkv((uint16_t)rc_bridge_c_expression, arity + 1u, buf);
    if (buf != stack_buf) free(buf);
    return res;
}

static inline T *rc_bridge_mk_expr0(SymbolId head) {
    return rc_bridge_mk_expr_id(head, 0u, NULL);
}

static inline T *rc_bridge_mk_expr1(SymbolId head, T *a0) {
    T *args[1] = {a0};
    return rc_bridge_mk_expr_id(head, 1u, args);
}

static inline T *rc_bridge_mk_expr2(SymbolId head, T *a0, T *a1) {
    T *args[2] = {a0, a1};
    return rc_bridge_mk_expr_id(head, 2u, args);
}

static inline T *rc_bridge_mk_expr3(SymbolId head, T *a0, T *a1, T *a2) {
    T *args[3] = {a0, a1, a2};
    return rc_bridge_mk_expr_id(head, 3u, args);
}

static inline T *rc_bridge_mk_expr4(SymbolId head, T *a0, T *a1, T *a2, T *a3) {
    T *args[4] = {a0, a1, a2, a3};
    return rc_bridge_mk_expr_id(head, 4u, args);
}

static inline T *rc_bridge_mk_flat_expr(uint32_t len, T *const *elems) {
    if (len > 0u && RC_IS_HEAP(elems[0])) {
        const T *h = elems[0];
        SymbolId sym = SYMBOL_ID_NONE;
        if (!(h->flags & RC_FLAG_BYTES) && h->n == 0u && !rc_bridge_ctor_is_expr[h->tag]) {
            sym = rc_bridge_ctor_sym[h->tag];
        } else if ((h->flags & RC_FLAG_BYTES) && !(h->flags & RC_FLAG_ATOM_SUBTYPE) &&
                   h->tag == (uint16_t)rc_bridge_c_symbol) {
            sym = symbol_intern_bytes(g_symbols, rc_bytes(h), h->n);
        }
        if (sym != SYMBOL_ID_NONE) {
            int c = rc_bridge_lookup(sym, len - 1u, 1u);
            if (c >= 0) {
                if (len == 1u) return RC_NUL_symbolic(c);
                return rc_mkv((uint16_t)c, len - 1u, elems + 1);
            }
        }
    }
    return rc_mkv((uint16_t)rc_bridge_c_expression, len, elems);
}

static inline bool rc_bridge_str_of(const T *x, const char **out, size_t *len) {
    if (!RC_IS_HEAP(x) || !(x->flags & RC_FLAG_BYTES) || (x->flags & RC_FLAG_ATOM_SUBTYPE))
        return false;
    if (x->tag != (uint16_t)rc_bridge_c_string) return false;
    *out = (const char *)rc_bytes(x);
    *len = x->n;
    return true;
}

static inline bool rc_bridge_sym_of(const T *x, SymbolId *out) {
    if (!RC_IS_HEAP(x)) return false;
    if (x->flags & RC_FLAG_BYTES) {
        if ((x->flags & RC_FLAG_ATOM_SUBTYPE) || x->tag != (uint16_t)rc_bridge_c_symbol)
            return false;
        *out = symbol_intern_bytes(g_symbols, rc_bytes(x), x->n);
        return true;
    }
    if (x->n == 0u && !rc_bridge_ctor_is_expr[x->tag] && rc_bridge_ctor_sym[x->tag] != SYMBOL_ID_NONE) {
        *out = rc_bridge_ctor_sym[x->tag];
        return true;
    }
    return false;
}

/* Unpacks a symbol-headed expression (whether a compiled constructor (OP N)
 * or an other-expression node).  Sets *head_sym, *arity, *args. */
static inline bool rc_bridge_is_expr(const T *x, SymbolId *head_sym, uint32_t *arity, T *const **args) {
    if (!RC_IS_HEAP(x) || (x->flags & RC_FLAG_BYTES)) return false;
    if (x->tag == (uint16_t)rc_bridge_c_expression) {
        if (x->n == 0u) return false;
        SymbolId sym = SYMBOL_ID_NONE;
        if (!rc_bridge_sym_of(x->k[0], &sym)) return false;
        *head_sym = sym;
        *arity = x->n - 1u;
        *args = x->k + 1;
        return true;
    }
    if (rc_bridge_ctor_is_expr[x->tag]) {
        *head_sym = rc_bridge_ctor_sym[x->tag];
        *arity = x->n;
        *args = x->k;
        return true;
    }
    return false;
}

/* Unpacks ANY expression (including empty () or non-symbol-headed lists). */
static inline bool rc_bridge_flat_elems(const T *x, T *const **elems_out, uint32_t *len_out, T **tmp_head_out) {
    *tmp_head_out = NULL;
    if (!RC_IS_HEAP(x) || (x->flags & RC_FLAG_BYTES)) return false;
    if (x->tag == (uint16_t)rc_bridge_c_expression) {
        *elems_out = x->k;
        *len_out = x->n;
        return true;
    }
    if (rc_bridge_ctor_is_expr[x->tag]) {
        *tmp_head_out = rc_bridge_mk_sym_id(rc_bridge_ctor_sym[x->tag]);
        *elems_out = x->k;
        *len_out = x->n;
        return true;
    }
    return false;
}

static inline T *rc_bridge_from_atom(const Atom *a) {
    if (!a) return NULL;
    switch (a->kind) {
    case ATOM_SYMBOL:
        return rc_bridge_mk_sym_id(atom_symbol_current_id(a));
    case ATOM_GROUNDED:
        switch (a->ground.gkind) {
        case GV_INT:
            return rc_bridge_mk_int(a->ground.ival);
        case GV_FLOAT:
            return rc_bridge_mk_float(a->ground.fval);
        case GV_BOOL:
            return rc_bridge_mk_bool(a->ground.bval);
        case GV_STRING:
            return rc_bridge_mk_str(a->ground.sval, a->ground.slen);
        case GV_BIGINT: {
            const char *cs = atom_bigint_cstr(a);
            return rc_bridge_mk_bigint_cstr(cs ? cs : "0");
        }
        default:
            return rc_bridge_mk_sym("?grounded");
        }
    case ATOM_EXPR: {
        uint32_t len = (uint32_t)a->expr.len;
        if (len > 0u && a->expr.elems[0]->kind == ATOM_SYMBOL) {
            SymbolId head = atom_symbol_current_id(a->expr.elems[0]);
            uint32_t arity = len - 1u;
            int c = rc_bridge_lookup(head, arity, 1u);
            if (c >= 0) {
                if (arity == 0u) return RC_NUL_symbolic(c);
                T *stack_k[16];
                T **k = arity <= 16u ? stack_k : (T **)malloc((size_t)arity * sizeof(T *));
                if (!k) abort();
                for (uint32_t i = 0u; i < arity; i++) k[i] = rc_bridge_from_atom(a->expr.elems[i + 1u]);
                T *res = rc_mkv((uint16_t)c, arity, k);
                if (k != stack_k) free(k);
                return res;
            }
        }
        if (len == 0u) return rc_mk((uint16_t)rc_bridge_c_expression, 0u);
        T *stack_k[16];
        T **k = len <= 16u ? stack_k : (T **)malloc((size_t)len * sizeof(T *));
        if (!k) abort();
        for (uint32_t i = 0u; i < len; i++) k[i] = rc_bridge_from_atom(a->expr.elems[i]);
        T *res = rc_mkv((uint16_t)rc_bridge_c_expression, len, k);
        if (k != stack_k) free(k);
        return res;
    }
    case ATOM_VAR:
        return rc_bridge_mk_sym_id(atom_symbol_current_id(a));
    }
    return NULL;
}

static inline Atom *rc_bridge_to_atom(Arena *arena, const T *x) {
    if (!x) return NULL;
    int64_t iv;
    if (rc_atoms_int_of(x, (uint16_t)rc_bridge_c_int, &iv))
        return atom_int(arena, iv);
    double fv;
    if (rc_atoms_float_of(x, &fv))
        return atom_float(arena, fv);
    bool bv;
    if (rc_atoms_bool_of(x, &bv))
        return eval_current_language_id() == CETTA_LANGUAGE_PETTA
            ? petta_semantics_boolean_value(arena, bv)
            : atom_bool(arena, bv);
    const uint8_t *bb;
    size_t bn;
    if (rc_atoms_bigint_of(x, &bb, &bn)) {
        char stack_s[128];
        char *buf = (bn + 1u <= sizeof stack_s) ? stack_s : (char *)malloc(bn + 1u);
        if (!buf) abort();
        memcpy(buf, bb, bn);
        buf[bn] = '\0';
        Atom *res = atom_bigint(arena, buf);
        if (buf != stack_s) free(buf);
        return res;
    }
    if (RC_IS_HEAP(x) && (x->flags & RC_FLAG_BYTES)) {
        if (x->tag == (uint16_t)rc_bridge_c_string)
            return atom_string_n(arena, (const char *)rc_bytes(x), x->n);
        SymbolId sym = symbol_intern_bytes(g_symbols, rc_bytes(x), x->n);
        return atom_symbol_id(arena, sym);
    }
    if (x->tag == (uint16_t)rc_bridge_c_expression) {
        if (x->n == 0u) return atom_expr(arena, NULL, 0u);
        Atom *stack_e[16];
        Atom **elems = x->n <= 16u ? stack_e : (Atom **)malloc((size_t)x->n * sizeof(Atom *));
        if (!elems) abort();
        for (uint32_t i = 0u; i < x->n; i++) elems[i] = rc_bridge_to_atom(arena, x->k[i]);
        Atom *res = atom_expr(arena, elems, x->n);
        if (elems != stack_e) free(elems);
        return res;
    }
    if (rc_bridge_ctor_is_expr[x->tag]) {
        uint32_t len = x->n + 1u;
        Atom *stack_e[16];
        Atom **elems = len <= 16u ? stack_e : (Atom **)malloc((size_t)len * sizeof(Atom *));
        if (!elems) abort();
        elems[0] = atom_symbol_id(arena, rc_bridge_ctor_sym[x->tag]);
        for (uint32_t i = 0u; i < x->n; i++) elems[i + 1u] = rc_bridge_to_atom(arena, x->k[i]);
        Atom *res = atom_expr(arena, elems, len);
        if (elems != stack_e) free(elems);
        return res;
    }
    if (rc_bridge_ctor_sym[x->tag] != SYMBOL_ID_NONE)
        return atom_symbol_id(arena, rc_bridge_ctor_sym[x->tag]);
    return atom_symbol(arena, rc_ctor_name[x->tag]);
}

#endif /* RC_CETTA_BRIDGE_H */
