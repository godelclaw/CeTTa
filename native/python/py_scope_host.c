/* py_scope_host.c - Native C realizations of ScopeHost.metta's 33 moded
 * external capabilities for rulec-compiled Scope.module (included by
 * py_scope_instance.c after rc_rt.c, rc_atoms.c, scope_v1.generated.c, and
 * rc_cetta_bridge.h).
 *
 * Exact semantics of langdef/python/host_scope.metta. */

#include "native/python/py_compiled_stages.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool py_scope_syms_ready;
static int py_scope_entry_j = -1;

/* Interned symbols used by ScopeHost */
static SymbolId ss_LCons, ss_LNil;
static SymbolId ss_py_None, ss_py_True, ss_py_False, ss_py_Tuple;
static SymbolId ss_py_zero, ss_py_one, ss_py_three, ss_py_minus_one, ss_py_repr, ss_py_star;
static SymbolId ss_py_fun, ss_py_mod, ss_py_none;
static SymbolId ss_py_Import, ss_py_ImportFrom, ss_py_FunctionDef, ss_py_AsyncFunctionDef;
static SymbolId ss_py_ClassDef, ss_py_For, ss_py_AsyncFor, ss_py_While, ss_py_If;
static SymbolId ss_py_With, ss_py_AsyncWith, ss_py_Try, ss_py_TryStar, ss_py_Match;
static SymbolId ss_py_ExceptHandler, ss_py_match_case, ss_py_AnnAssign, ss_py_Expr, ss_py_Constant, ss_py_alias;
static SymbolId ss_st_ev, ss_st_sym, ss_st_asym, ss_st_fsym, ss_st_esc, ss_st_pos, ss_st_at;
static SymbolId ss_st_bad, ss_st_bad_at, ss_st_err, ss_st_directive;
static SymbolId ss_st_lazy_no, ss_st_lazy_yes, ss_st_lazy_try, ss_st_late_future;
static SymbolId ss_st_to_function, ss_st_to_module;
static SymbolId ss_st_global, ss_st_local, ss_st_param, ss_st_nonlocal, ss_st_use;
static SymbolId ss_st_free, ss_st_free_class, ss_st_import, ss_st_annot, ss_st_comp_iter;
static SymbolId ss_st_type_param, ss_st_comp_cell, ss_st_walrus;
static SymbolId ss_st_scope_none, ss_st_scope_local, ss_st_scope_global_explicit;
static SymbolId ss_st_scope_global_implicit, ss_st_scope_free, ss_st_scope_cell;
static SymbolId ss_st_n_class, ss_st_n_classdict, ss_st_n_annotate, ss_st_n_dot_format;
static SymbolId ss_st_n_super, ss_st_n_dot0, ss_st_n_type_params, ss_st_n_generic_base;
static SymbolId ss_st_n_defaults, ss_st_n_kwdefaults, ss_st_n_dunder_type_params;
static SymbolId ss_st_n_lambda, ss_st_n_listcomp, ss_st_n_genexpr, ss_st_n_setcomp;
static SymbolId ss_st_n_dictcomp, ss_st_n_top, ss_st_n_star, ss_st_n_cond_annotations;
static SymbolId ss_st_w_named, ss_st_w_yield, ss_st_w_await;
static SymbolId ss_st_i_bound, ss_st_i_constraint, ss_st_i_typevar_default;
static SymbolId ss_st_i_typevartuple_default, ss_st_i_paramspec_default;
static SymbolId ss_st_d_annot, ss_st_d_param, ss_st_d_use, ss_st_d_local;
static SymbolId ss_st_lz_import, ss_st_lz_from;
static SymbolId ss_st_m_decl, ss_st_m_dup_arg, ss_st_m_dup_tp, ss_st_m_inner_loop;
static SymbolId ss_st_m_import_star, ss_st_m_walrus_class, ss_st_m_walrus_typevar;
static SymbolId ss_st_m_lazy_try, ss_st_m_lazy_function, ss_st_m_lazy_class;
static SymbolId ss_st_m_lazy_star, ss_st_m_late_future, ss_st_m_walrus_typealias;
static SymbolId ss_st_m_walrus_typeparam, ss_st_m_walrus_conflict, ss_st_m_walrus_iter;
static SymbolId ss_st_m_in_annotation, ss_st_m_in_typevar, ss_st_m_in_alias;
static SymbolId ss_st_m_in_generic, ss_st_m_reserved, ss_st_m_yield_comp;
static SymbolId ss_st_m_nonlocal_global, ss_st_m_nonlocal_module, ss_st_m_no_binding, ss_st_m_nonlocal_tp;

#define SINTERN(var, lit) ((var) = symbol_intern_cstr(g_symbols, (lit)))

static void py_scope_init(void) {
    if (py_scope_syms_ready) return;
    rc_bridge_init();
    SINTERN(ss_LCons, "LCons"); SINTERN(ss_LNil, "LNil");
    SINTERN(ss_py_None, "py:None"); SINTERN(ss_py_True, "py:True");
    SINTERN(ss_py_False, "py:False"); SINTERN(ss_py_Tuple, "py:Tuple");
    SINTERN(ss_py_zero, "py:zero"); SINTERN(ss_py_one, "py:one");
    SINTERN(ss_py_three, "py:three"); SINTERN(ss_py_minus_one, "py:minus-one");
    SINTERN(ss_py_repr, "py:repr"); SINTERN(ss_py_star, "py:star");
    SINTERN(ss_py_fun, "py:fun"); SINTERN(ss_py_mod, "py:mod"); SINTERN(ss_py_none, "py:none");
    SINTERN(ss_py_Import, "py:Import"); SINTERN(ss_py_ImportFrom, "py:ImportFrom");
    SINTERN(ss_py_FunctionDef, "py:FunctionDef"); SINTERN(ss_py_AsyncFunctionDef, "py:AsyncFunctionDef");
    SINTERN(ss_py_ClassDef, "py:ClassDef"); SINTERN(ss_py_For, "py:For");
    SINTERN(ss_py_AsyncFor, "py:AsyncFor"); SINTERN(ss_py_While, "py:While");
    SINTERN(ss_py_If, "py:If"); SINTERN(ss_py_With, "py:With");
    SINTERN(ss_py_AsyncWith, "py:AsyncWith"); SINTERN(ss_py_Try, "py:Try");
    SINTERN(ss_py_TryStar, "py:TryStar"); SINTERN(ss_py_Match, "py:Match");
    SINTERN(ss_py_ExceptHandler, "py:ExceptHandler"); SINTERN(ss_py_match_case, "py:match_case");
    SINTERN(ss_py_AnnAssign, "py:AnnAssign"); SINTERN(ss_py_Expr, "py:Expr");
    SINTERN(ss_py_Constant, "py:Constant"); SINTERN(ss_py_alias, "py:alias");
    SINTERN(ss_st_ev, "st:ev"); SINTERN(ss_st_sym, "st:sym");
    SINTERN(ss_st_asym, "st:asym"); SINTERN(ss_st_fsym, "st:fsym");
    SINTERN(ss_st_esc, "st:esc"); SINTERN(ss_st_pos, "st:pos");
    SINTERN(ss_st_at, "st:at"); SINTERN(ss_st_bad, "st:bad");
    SINTERN(ss_st_bad_at, "st:bad-at"); SINTERN(ss_st_err, "st:err");
    SINTERN(ss_st_directive, "st:directive");
    SINTERN(ss_st_lazy_no, "st:lazy-no"); SINTERN(ss_st_lazy_yes, "st:lazy-yes");
    SINTERN(ss_st_lazy_try, "st:lazy-try"); SINTERN(ss_st_late_future, "st:late-future");
    SINTERN(ss_st_to_function, "st:to-function"); SINTERN(ss_st_to_module, "st:to-module");
    SINTERN(ss_st_global, "st:global"); SINTERN(ss_st_local, "st:local");
    SINTERN(ss_st_param, "st:param"); SINTERN(ss_st_nonlocal, "st:nonlocal");
    SINTERN(ss_st_use, "st:use"); SINTERN(ss_st_free, "st:free");
    SINTERN(ss_st_free_class, "st:free-class"); SINTERN(ss_st_import, "st:import");
    SINTERN(ss_st_annot, "st:annot"); SINTERN(ss_st_comp_iter, "st:comp-iter");
    SINTERN(ss_st_type_param, "st:type-param"); SINTERN(ss_st_comp_cell, "st:comp-cell");
    SINTERN(ss_st_walrus, "st:walrus");
    SINTERN(ss_st_scope_none, "st:scope-none"); SINTERN(ss_st_scope_local, "st:scope-local");
    SINTERN(ss_st_scope_global_explicit, "st:scope-global-explicit");
    SINTERN(ss_st_scope_global_implicit, "st:scope-global-implicit");
    SINTERN(ss_st_scope_free, "st:scope-free"); SINTERN(ss_st_scope_cell, "st:scope-cell");
    SINTERN(ss_st_n_class, "st:n-class"); SINTERN(ss_st_n_classdict, "st:n-classdict");
    SINTERN(ss_st_n_annotate, "st:n-annotate"); SINTERN(ss_st_n_dot_format, "st:n-dot-format");
    SINTERN(ss_st_n_super, "st:n-super"); SINTERN(ss_st_n_dot0, "st:n-dot0");
    SINTERN(ss_st_n_type_params, "st:n-type-params"); SINTERN(ss_st_n_generic_base, "st:n-generic-base");
    SINTERN(ss_st_n_defaults, "st:n-defaults"); SINTERN(ss_st_n_kwdefaults, "st:n-kwdefaults");
    SINTERN(ss_st_n_dunder_type_params, "st:n-dunder-type-params");
    SINTERN(ss_st_n_lambda, "st:n-lambda"); SINTERN(ss_st_n_listcomp, "st:n-listcomp");
    SINTERN(ss_st_n_genexpr, "st:n-genexpr"); SINTERN(ss_st_n_setcomp, "st:n-setcomp");
    SINTERN(ss_st_n_dictcomp, "st:n-dictcomp"); SINTERN(ss_st_n_top, "st:n-top");
    SINTERN(ss_st_n_star, "st:n-star"); SINTERN(ss_st_n_cond_annotations, "st:n-cond-annotations");
    SINTERN(ss_st_w_named, "st:w-named"); SINTERN(ss_st_w_yield, "st:w-yield"); SINTERN(ss_st_w_await, "st:w-await");
    SINTERN(ss_st_i_bound, "st:i-bound"); SINTERN(ss_st_i_constraint, "st:i-constraint");
    SINTERN(ss_st_i_typevar_default, "st:i-typevar-default");
    SINTERN(ss_st_i_typevartuple_default, "st:i-typevartuple-default");
    SINTERN(ss_st_i_paramspec_default, "st:i-paramspec-default");
    SINTERN(ss_st_d_annot, "st:d-annot"); SINTERN(ss_st_d_param, "st:d-param");
    SINTERN(ss_st_d_use, "st:d-use"); SINTERN(ss_st_d_local, "st:d-local");
    SINTERN(ss_st_lz_import, "st:lz-import"); SINTERN(ss_st_lz_from, "st:lz-from");
    SINTERN(ss_st_m_decl, "st:m-decl"); SINTERN(ss_st_m_dup_arg, "st:m-dup-arg");
    SINTERN(ss_st_m_dup_tp, "st:m-dup-tp"); SINTERN(ss_st_m_inner_loop, "st:m-inner-loop");
    SINTERN(ss_st_m_import_star, "st:m-import-star"); SINTERN(ss_st_m_walrus_class, "st:m-walrus-class");
    SINTERN(ss_st_m_walrus_typevar, "st:m-walrus-typevar"); SINTERN(ss_st_m_lazy_try, "st:m-lazy-try");
    SINTERN(ss_st_m_lazy_function, "st:m-lazy-function"); SINTERN(ss_st_m_lazy_class, "st:m-lazy-class");
    SINTERN(ss_st_m_lazy_star, "st:m-lazy-star"); SINTERN(ss_st_m_late_future, "st:m-late-future");
    SINTERN(ss_st_m_walrus_typealias, "st:m-walrus-typealias");
    SINTERN(ss_st_m_walrus_typeparam, "st:m-walrus-typeparam");
    SINTERN(ss_st_m_walrus_conflict, "st:m-walrus-conflict");
    SINTERN(ss_st_m_walrus_iter, "st:m-walrus-iter");
    SINTERN(ss_st_m_in_annotation, "st:m-in-annotation");
    SINTERN(ss_st_m_in_typevar, "st:m-in-typevar"); SINTERN(ss_st_m_in_alias, "st:m-in-alias");
    SINTERN(ss_st_m_in_generic, "st:m-in-generic"); SINTERN(ss_st_m_reserved, "st:m-reserved");
    SINTERN(ss_st_m_yield_comp, "st:m-yield-comp"); SINTERN(ss_st_m_nonlocal_global, "st:m-nonlocal-global");
    SINTERN(ss_st_m_nonlocal_module, "st:m-nonlocal-module"); SINTERN(ss_st_m_no_binding, "st:m-no-binding");
    SINTERN(ss_st_m_nonlocal_tp, "st:m-nonlocal-tp");
    py_scope_entry_j = rc_bridge_judgment_of("python-scope:rewrite:10");
    py_scope_syms_ready = true;
}

#undef SINTERN

/* ── Helpers over T * terms ─────────────────────────────────────────────── */

static inline bool sc_is_head0(const T *x, SymbolId sym) {
    SymbolId h; uint32_t ar; T *const *k;
    return rc_bridge_is_expr(x, &h, &ar, &k) && h == sym && ar == 0u;
}

static inline bool sc_is_none(const T *x) { return sc_is_head0(x, ss_py_None); }

static inline T *sc_bool(bool v) { return rc_bridge_mk_expr0(v ? ss_py_True : ss_py_False); }

static inline bool sc_lcons(const T *l, T **head, T **tail) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(l, &h, &ar, &k) && h == ss_LCons && ar == 2u) {
        *head = k[0]; *tail = k[1]; return true;
    }
    return false;
}

/* Total order on T * terms (for sorted unique sets of strings / flags / events). */
static int sc_term_cmp(const T *a, const T *b) {
    if (a == b) return 0;
    const char *sa = NULL, *sb = NULL;
    size_t la = 0, lb = 0;
    bool isa = rc_bridge_str_of(a, &sa, &la), isb = rc_bridge_str_of(b, &sb, &lb);
    if (isa && isb) {
        size_t m = la < lb ? la : lb;
        int c = m ? memcmp(sa, sb, m) : 0;
        if (c != 0) return c;
        return la < lb ? -1 : la > lb ? 1 : 0;
    }
    if (isa != isb) return isa ? -1 : 1;
    int64_t ia = 0, ib = 0;
    bool ina = rc_atoms_int_of(a, (uint16_t)rc_bridge_c_int, &ia);
    bool inb = rc_atoms_int_of(b, (uint16_t)rc_bridge_c_int, &ib);
    if (ina && inb) return ia < ib ? -1 : ia > ib ? 1 : 0;
    if (ina != inb) return ina ? -1 : 1;
    SymbolId sya = SYMBOL_ID_NONE, syb = SYMBOL_ID_NONE;
    bool isyma = rc_bridge_sym_of(a, &sya), isymb = rc_bridge_sym_of(b, &syb);
    if (isyma && isymb) return symbol_compare(g_symbols, sya, syb);
    if (isyma != isymb) return isyma ? -1 : 1;
    SymbolId ha = SYMBOL_ID_NONE, hb = SYMBOL_ID_NONE;
    uint32_t aa = 0, ab = 0;
    T *const *ka = NULL, *const *kb = NULL;
    bool iea = rc_bridge_is_expr(a, &ha, &aa, &ka);
    bool ieb = rc_bridge_is_expr(b, &hb, &ab, &kb);
    if (iea && ieb) {
        int c = symbol_compare(g_symbols, ha, hb);
        if (c != 0) return c;
        uint32_t m = aa < ab ? aa : ab;
        for (uint32_t i = 0; i < m; i++) {
            c = sc_term_cmp(ka[i], kb[i]);
            if (c != 0) return c;
        }
        return aa < ab ? -1 : aa > ab ? 1 : 0;
    }
    return a < b ? -1 : 1;
}

static int sc_qsort_cmp(const void *pa, const void *pb) {
    return sc_term_cmp(*(T *const *)pa, *(T *const *)pb);
}

/* Unpacks a flat set (an expression of elements: either c_expression with n items
 * or a compiled ctor (OP k) whose full flat list is [sym(OP), k0..]). */
typedef struct {
    T **items;
    size_t len, cap;
} ScVec;

static void sc_vec_push(ScVec *v, T *x) {
    if (v->len == v->cap) {
        size_t cap = v->cap ? v->cap * 2u : 16u;
        T **p = (T **)realloc(v->items, cap * sizeof(T *));
        if (!p) abort();
        v->items = p;
        v->cap = cap;
    }
    v->items[v->len++] = x;
}

static void sc_unpack_flat(const T *set, ScVec *out) {
    T *const *elems = NULL;
    uint32_t len = 0;
    T *head = NULL;
    if (!rc_bridge_flat_elems(set, &elems, &len, &head)) return;
    if (head) sc_vec_push(out, head);
    for (uint32_t i = 0; i < len; i++) sc_vec_push(out, elems[i]);
}

static T *sc_pack_sorted_unique(ScVec *v) {
    if (v->len == 0u) return rc_mk((uint16_t)rc_bridge_c_expression, 0u);
    if (v->len > 1u) qsort(v->items, v->len, sizeof(T *), sc_qsort_cmp);
    size_t w = 0;
    for (size_t i = 0; i < v->len; i++) {
        if (w == 0u || !rc_atoms_equal(v->items[w - 1u], v->items[i]))
            v->items[w++] = v->items[i];
    }
    return rc_bridge_mk_flat_expr((uint32_t)w, v->items);
}

static bool sc_flat_contains(const T *set, const T *x) {
    T *const *elems = NULL;
    uint32_t len = 0;
    T *head = NULL;
    if (!rc_bridge_flat_elems(set, &elems, &len, &head)) return false;
    if (head && rc_atoms_equal(head, x)) return true;
    for (uint32_t i = 0; i < len; i++)
        if (rc_atoms_equal(elems[i], x)) return true;
    return false;
}

static T *sc_set_add_t(T *set, T *x) {
    ScVec v = {0};
    sc_unpack_flat(set, &v);
    sc_vec_push(&v, x);
    T *res = sc_pack_sorted_unique(&v);
    free(v.items);
    return res;
}

/* ── Mangling ───────────────────────────────────────────────────────────── */

static T *sc_mangle(T *cls, T *name) {
    if (sc_is_none(cls)) return name;
    const char *cs = NULL, *ns = NULL;
    size_t cl = 0, nl = 0;
    if (!rc_bridge_str_of(cls, &cs, &cl) || !rc_bridge_str_of(name, &ns, &nl))
        return name;
    if (nl < 2u || ns[0] != '_' || ns[1] != '_') return name;
    if (nl >= 2u && ns[nl - 2u] == '_' && ns[nl - 1u] == '_') return name;
    if (memchr(ns, '.', nl) != NULL) return name;
    size_t off = 0;
    while (off < cl && cs[off] == '_') off++;
    if (off == cl) return name;
    size_t sl = cl - off;
    char *buf = (char *)malloc(1u + sl + nl + 1u);
    if (!buf) abort();
    buf[0] = '_';
    memcpy(buf + 1u, cs + off, sl);
    memcpy(buf + 1u + sl, ns, nl);
    buf[1u + sl + nl] = '\0';
    T *res = rc_bridge_mk_str(buf, 1u + sl + nl);
    free(buf);
    return res;
}

T *rc_ext_py_maybe_mangle_1110(T *cls, T *mangled, T *name) {
    if (sc_is_none(mangled) || sc_flat_contains(mangled, name))
        return sc_mangle(cls, name);
    return name;
}

/* ── Sets & lists ───────────────────────────────────────────────────────── */

T *rc_ext_py_has_110(T *set, T *x) { return sc_bool(sc_flat_contains(set, x)); }

T *rc_ext_py_set_add_110(T *set, T *x) { return sc_set_add_t(set, x); }

T *rc_ext_py_set_union_110(T *a, T *b) {
    ScVec v = {0};
    sc_unpack_flat(a, &v);
    sc_unpack_flat(b, &v);
    T *res = sc_pack_sorted_unique(&v);
    free(v.items);
    return res;
}

T *rc_ext_py_set_diff_110(T *a, T *b) {
    ScVec va = {0}, out = {0};
    sc_unpack_flat(a, &va);
    for (size_t i = 0; i < va.len; i++)
        if (!sc_flat_contains(b, va.items[i])) sc_vec_push(&out, va.items[i]);
    T *res = rc_bridge_mk_flat_expr((uint32_t)out.len, out.items);
    free(va.items); free(out.items);
    return res;
}

T *rc_ext_py_set_remove_110(T *set, T *x) {
    ScVec va = {0}, out = {0};
    sc_unpack_flat(set, &va);
    for (size_t i = 0; i < va.len; i++)
        if (!rc_atoms_equal(va.items[i], x)) sc_vec_push(&out, va.items[i]);
    T *res = rc_bridge_mk_flat_expr((uint32_t)out.len, out.items);
    free(va.items); free(out.items);
    return res;
}

T *rc_ext_py_empty_set_0(void) { return rc_mk((uint16_t)rc_bridge_c_expression, 0u); }

T *rc_ext_py_set_list_10(T *set) {
    ScVec v = {0};
    sc_unpack_flat(set, &v);
    T *cur = rc_bridge_mk_expr0(ss_LNil);
    for (size_t i = v.len; i > 0u; i--)
        cur = rc_bridge_mk_expr2(ss_LCons, v.items[i - 1u], cur);
    free(v.items);
    return cur;
}

/* ── Grouping events & flag numbers ─────────────────────────────────────── */

static bool sc_is_flag_event(const T *ev, T **name_out, T **flag_out) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(ev, &h, &ar, &k) || h != ss_st_ev || ar != 2u) return false;
    SymbolId fh; uint32_t far; T *const *fk;
    if (!rc_bridge_is_expr(k[1], &fh, &far, &fk)) return false;
    if (fh == ss_st_directive) return false;
    if (far == 0u &&
        (fh == ss_st_local || fh == ss_st_param || fh == ss_st_global ||
         fh == ss_st_nonlocal || fh == ss_st_use || fh == ss_st_import ||
         fh == ss_st_annot || fh == ss_st_comp_iter || fh == ss_st_type_param ||
         fh == ss_st_walrus)) {
        *name_out = k[0];
        *flag_out = k[1];
        return true;
    }
    return false;
}

T *rc_ext_py_group_10(T *events) {
    ScVec evs = {0};
    T *hd = NULL, *tl = NULL;
    for (T *cur = events; sc_lcons(cur, &hd, &tl); cur = tl) {
        T *n = NULL, *f = NULL;
        if (sc_is_flag_event(hd, &n, &f)) sc_vec_push(&evs, hd);
    }
    if (evs.len == 0u) { free(evs.items); return rc_bridge_mk_expr0(ss_LNil); }
    qsort(evs.items, evs.len, sizeof(T *), sc_qsort_cmp);
    /* Group by name; group-sorted builds acc in reverse order of sorted names */
    ScVec syms = {0};
    size_t i = 0;
    while (i < evs.len) {
        T *n0 = NULL, *f0 = NULL;
        sc_is_flag_event(evs.items[i], &n0, &f0);
        ScVec flags = {0};
        sc_vec_push(&flags, f0);
        size_t j = i + 1u;
        while (j < evs.len) {
            T *nj = NULL, *fj = NULL;
            sc_is_flag_event(evs.items[j], &nj, &fj);
            if (!rc_atoms_equal(n0, nj)) break;
            sc_vec_push(&flags, fj);
            j++;
        }
        T *fset = sc_pack_sorted_unique(&flags);
        free(flags.items);
        sc_vec_push(&syms, rc_bridge_mk_expr2(ss_st_sym, n0, fset));
        i = j;
    }
    /* host_scope's group-add prepends each new name, so acc is reversed */
    T *res = rc_bridge_mk_expr0(ss_LNil);
    for (size_t k = 0; k < syms.len; k++)
        res = rc_bridge_mk_expr2(ss_LCons, syms.items[k], res);
    free(syms.items);
    free(evs.items);
    return res;
}

static int64_t sc_flag_value(const T *f) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(f, &h, &ar, &k) || ar != 0u) return 0;
    if (h == ss_st_global) return 1;
    if (h == ss_st_local) return 2;
    if (h == ss_st_param) return 4;
    if (h == ss_st_nonlocal) return 8;
    if (h == ss_st_use) return 16;
    if (h == ss_st_free) return 32;
    if (h == ss_st_free_class) return 64;
    if (h == ss_st_import) return 128;
    if (h == ss_st_annot) return 256;
    if (h == ss_st_comp_iter) return 512;
    if (h == ss_st_type_param) return 1024;
    if (h == ss_st_comp_cell) return 2048;
    return 0;
}

static int64_t sc_scope_value(const T *s) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(s, &h, &ar, &k) || ar != 0u) return 0;
    if (h == ss_st_scope_none) return 0;
    if (h == ss_st_scope_local) return 1;
    if (h == ss_st_scope_global_explicit) return 2;
    if (h == ss_st_scope_global_implicit) return 3;
    if (h == ss_st_scope_free) return 4;
    if (h == ss_st_scope_cell) return 5;
    return 0;
}

T *rc_ext_py_flags_number_110(T *flags, T *scope) {
    int64_t acc = 4096 * sc_scope_value(scope);
    ScVec v = {0};
    sc_unpack_flat(flags, &v);
    for (size_t i = 0; i < v.len; i++) acc += sc_flag_value(v.items[i]);
    free(v.items);
    return rc_bridge_mk_int(acc);
}

T *rc_ext_py_dotted_head_10(T *name) {
    const char *s = NULL; size_t n = 0;
    if (!rc_bridge_str_of(name, &s, &n)) return NULL;
    const char *dot = (const char *)memchr(s, '.', n);
    if (!dot) return name;
    return rc_bridge_mk_str(s, (size_t)(dot - s));
}

/* ── Names & constants ──────────────────────────────────────────────────── */

static const char *sc_name_cstr(const T *tag) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(tag, &h, &ar, &k) || ar != 0u) return NULL;
    if (h == ss_st_n_class) return "__class__";
    if (h == ss_st_n_classdict) return "__classdict__";
    if (h == ss_st_n_annotate) return "__annotate__";
    if (h == ss_st_n_dot_format) return ".format";
    if (h == ss_st_n_super) return "super";
    if (h == ss_st_n_dot0) return ".0";
    if (h == ss_st_n_type_params) return ".type_params";
    if (h == ss_st_n_generic_base) return ".generic_base";
    if (h == ss_st_n_defaults) return ".defaults";
    if (h == ss_st_n_kwdefaults) return ".kwdefaults";
    if (h == ss_st_n_dunder_type_params) return "__type_params__";
    if (h == ss_st_n_lambda) return "<lambda>";
    if (h == ss_st_n_listcomp) return "<listcomp>";
    if (h == ss_st_n_genexpr) return "<genexpr>";
    if (h == ss_st_n_setcomp) return "<setcomp>";
    if (h == ss_st_n_dictcomp) return "<dictcomp>";
    if (h == ss_st_n_top) return "top";
    if (h == ss_st_n_star) return "*";
    if (h == ss_st_n_cond_annotations) return "__conditional_annotations__";
    return NULL;
}

T *rc_ext_py_name_10(T *tag) {
    const char *s = sc_name_cstr(tag);
    return s ? rc_bridge_mk_cstr(s) : NULL;
}

T *rc_ext_py_name_is_110(T *name, T *tag) {
    const char *want = sc_name_cstr(tag);
    const char *s = NULL; size_t n = 0;
    if (!want || !rc_bridge_str_of(name, &s, &n)) return sc_bool(false);
    return sc_bool(n == strlen(want) && memcmp(s, want, n) == 0);
}

T *rc_ext_py_const_10(T *name) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(name, &h, &ar, &k) || ar != 0u) return NULL;
    if (h == ss_py_zero) return rc_bridge_mk_int(0);
    if (h == ss_py_one) return rc_bridge_mk_int(1);
    if (h == ss_py_three) return rc_bridge_mk_int(3);
    if (h == ss_py_minus_one) return rc_bridge_mk_int(-1);
    if (h == ss_py_repr) return rc_bridge_mk_int(114);
    if (h == ss_py_star) return rc_bridge_mk_str("*", 1u);
    return NULL;
}

/* ── Import marking & future/annotation scans ───────────────────────────── */

typedef struct { int64_t l, c, el, ec; } ScFutLoc;

static T *sc_skip_docstring(T *body) {
    T *hd = NULL, *tl = NULL;
    if (!sc_lcons(body, &hd, &tl)) return body;
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == ss_py_Expr && ar == 5u) {
        SymbolId ch; uint32_t car; T *const *ck;
        if (rc_bridge_is_expr(k[0], &ch, &car, &ck) && ch == ss_py_Constant && car == 6u) {
            const char *sv = NULL; size_t sl = 0;
            if (rc_bridge_str_of(ck[0], &sv, &sl)) return tl;
        }
    }
    return body;
}

static bool sc_is_future_str(const T *x) {
    const char *s = NULL; size_t n = 0;
    return rc_bridge_str_of(x, &s, &n) && n == 10u && memcmp(s, "__future__", 10u) == 0;
}

static bool sc_int_eq(const T *x, int64_t want) {
    int64_t v = 0;
    return rc_atoms_int_of(x, (uint16_t)rc_bridge_c_int, &v) && v == want;
}

static ScFutLoc sc_future_location(T *body) {
    ScFutLoc loc = {-1, -1, -1, -1};
    T *cur = sc_skip_docstring(body);
    T *hd = NULL, *tl = NULL;
    while (sc_lcons(cur, &hd, &tl)) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == ss_py_ImportFrom && ar == 8u &&
            sc_is_future_str(k[0]) && sc_int_eq(k[2], 0)) {
            rc_atoms_int_of(k[4], (uint16_t)rc_bridge_c_int, &loc.l);
            rc_atoms_int_of(k[5], (uint16_t)rc_bridge_c_int, &loc.c);
            rc_atoms_int_of(k[6], (uint16_t)rc_bridge_c_int, &loc.el);
            rc_atoms_int_of(k[7], (uint16_t)rc_bridge_c_int, &loc.ec);
            cur = tl;
        } else {
            break;
        }
    }
    return loc;
}

static T *sc_mark_stmts(T *ss, bool intry, ScFutLoc fut);

static T *sc_mark_handlers(T *hs, ScFutLoc fut) {
    T *hd = NULL, *tl = NULL;
    if (!sc_lcons(hs, &hd, &tl)) return hs;
    T *r2 = sc_mark_handlers(tl, fut);
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == ss_py_ExceptHandler && ar == 7u) {
        T *nk[7];
        memcpy(nk, k, sizeof nk);
        nk[2] = sc_mark_stmts(k[2], true, fut);
        hd = rc_bridge_mk_expr_id(ss_py_ExceptHandler, 7u, nk);
    }
    return rc_bridge_mk_expr2(ss_LCons, hd, r2);
}

static T *sc_mark_cases(T *cs, bool intry, ScFutLoc fut) {
    T *hd = NULL, *tl = NULL;
    if (!sc_lcons(cs, &hd, &tl)) return cs;
    T *r2 = sc_mark_cases(tl, intry, fut);
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == ss_py_match_case && ar == 3u) {
        T *b2 = sc_mark_stmts(k[2], intry, fut);
        hd = rc_bridge_mk_expr3(ss_py_match_case, k[0], k[1], b2);
    }
    return rc_bridge_mk_expr2(ss_LCons, hd, r2);
}

static T *sc_mark_stmt(T *s, bool intry, ScFutLoc fut) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(s, &h, &ar, &k)) return s;
    if (h == ss_py_Import && ar == 6u) {
        T *nk[6]; memcpy(nk, k, sizeof nk);
        if (!sc_int_eq(k[1], 0) && intry) nk[1] = rc_bridge_mk_expr0(ss_st_lazy_try);
        return rc_bridge_mk_expr_id(h, 6u, nk);
    }
    if (h == ss_py_ImportFrom && ar == 8u) {
        T *nk[8]; memcpy(nk, k, sizeof nk);
        if (sc_is_future_str(k[0]) && sc_int_eq(k[2], 0)) {
            int64_t l = 0, c = 0;
            rc_atoms_int_of(k[4], (uint16_t)rc_bridge_c_int, &l);
            rc_atoms_int_of(k[5], (uint16_t)rc_bridge_c_int, &c);
            if (l > fut.l || (l == fut.el && c > fut.ec))
                nk[0] = rc_bridge_mk_expr0(ss_st_late_future);
        }
        if (!sc_int_eq(k[3], 0) && intry) nk[3] = rc_bridge_mk_expr0(ss_st_lazy_try);
        return rc_bridge_mk_expr_id(h, 8u, nk);
    }
    if ((h == ss_py_FunctionDef || h == ss_py_AsyncFunctionDef) && ar == 11u) {
        T *nk[11]; memcpy(nk, k, sizeof nk);
        nk[2] = sc_mark_stmts(k[2], false, fut);
        return rc_bridge_mk_expr_id(h, 11u, nk);
    }
    if (h == ss_py_ClassDef && ar == 10u) {
        T *nk[10]; memcpy(nk, k, sizeof nk);
        nk[3] = sc_mark_stmts(k[3], false, fut);
        return rc_bridge_mk_expr_id(h, 10u, nk);
    }
    if ((h == ss_py_For || h == ss_py_AsyncFor) && ar == 9u) {
        T *nk[9]; memcpy(nk, k, sizeof nk);
        nk[2] = sc_mark_stmts(k[2], intry, fut);
        nk[3] = sc_mark_stmts(k[3], intry, fut);
        return rc_bridge_mk_expr_id(h, 9u, nk);
    }
    if ((h == ss_py_While || h == ss_py_If) && ar == 7u) {
        T *nk[7]; memcpy(nk, k, sizeof nk);
        nk[1] = sc_mark_stmts(k[1], intry, fut);
        nk[2] = sc_mark_stmts(k[2], intry, fut);
        return rc_bridge_mk_expr_id(h, 7u, nk);
    }
    if ((h == ss_py_With || h == ss_py_AsyncWith) && ar == 7u) {
        T *nk[7]; memcpy(nk, k, sizeof nk);
        nk[1] = sc_mark_stmts(k[1], intry, fut);
        return rc_bridge_mk_expr_id(h, 7u, nk);
    }
    if ((h == ss_py_Try || h == ss_py_TryStar) && ar == 8u) {
        T *nk[8]; memcpy(nk, k, sizeof nk);
        nk[0] = sc_mark_stmts(k[0], true, fut);
        nk[1] = sc_mark_handlers(k[1], fut);
        nk[2] = sc_mark_stmts(k[2], true, fut);
        nk[3] = sc_mark_stmts(k[3], true, fut);
        return rc_bridge_mk_expr_id(h, 8u, nk);
    }
    if (h == ss_py_Match && ar == 6u) {
        T *nk[6]; memcpy(nk, k, sizeof nk);
        nk[1] = sc_mark_cases(k[1], intry, fut);
        return rc_bridge_mk_expr_id(h, 6u, nk);
    }
    return s;
}

static T *sc_mark_stmts(T *ss, bool intry, ScFutLoc fut) {
    T *hd = NULL, *tl = NULL;
    if (!sc_lcons(ss, &hd, &tl)) return ss;
    T *s2 = sc_mark_stmt(hd, intry, fut);
    T *r2 = sc_mark_stmts(tl, intry, fut);
    return rc_bridge_mk_expr2(ss_LCons, s2, r2);
}

T *rc_ext_py_mark_imports_10(T *body) {
    return sc_mark_stmts(body, false, sc_future_location(body));
}

T *rc_ext_py_lazy_kind_10(T *lz) {
    if (sc_is_head0(lz, ss_st_lazy_try)) return lz;
    return rc_bridge_mk_expr0(sc_int_eq(lz, 0) ? ss_st_lazy_no : ss_st_lazy_yes);
}

T *rc_ext_py_lazy_star_110(T *lk, T *ns) {
    if (sc_is_head0(lk, ss_st_lazy_no)) return sc_bool(false);
    T *hd = NULL, *tl = NULL;
    for (T *cur = ns; sc_lcons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        const char *s = NULL; size_t n = 0;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == ss_py_alias && ar == 6u &&
            rc_bridge_str_of(k[0], &s, &n) && n == 1u && s[0] == '*')
            return sc_bool(true);
    }
    return sc_bool(false);
}

T *rc_ext_py_late_future_10(T *m) { return sc_bool(sc_is_head0(m, ss_st_late_future)); }

static bool sc_ann_in_stmts(T *ss, bool cond);

static bool sc_ann_in_stmt(T *s, bool cond) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(s, &h, &ar, &k)) return false;
    if (h == ss_py_AnnAssign && ar == 8u) return cond;
    if ((h == ss_py_For || h == ss_py_AsyncFor) && ar == 9u)
        return sc_ann_in_stmts(k[2], true) || sc_ann_in_stmts(k[3], true);
    if ((h == ss_py_While || h == ss_py_If) && ar == 7u)
        return sc_ann_in_stmts(k[1], true) || sc_ann_in_stmts(k[2], true);
    if ((h == ss_py_With || h == ss_py_AsyncWith) && ar == 7u)
        return sc_ann_in_stmts(k[1], true);
    if ((h == ss_py_Try || h == ss_py_TryStar) && ar == 8u) {
        if (sc_ann_in_stmts(k[0], true)) return true;
        T *hd = NULL, *tl = NULL;
        for (T *cur = k[1]; sc_lcons(cur, &hd, &tl); cur = tl) {
            SymbolId hh; uint32_t har; T *const *hk;
            if (rc_bridge_is_expr(hd, &hh, &har, &hk) && hh == ss_py_ExceptHandler && har == 7u &&
                sc_ann_in_stmts(hk[2], true))
                return true;
        }
        return sc_ann_in_stmts(k[2], true) || sc_ann_in_stmts(k[3], true);
    }
    if (h == ss_py_Match && ar == 6u) {
        T *hd = NULL, *tl = NULL;
        for (T *cur = k[1]; sc_lcons(cur, &hd, &tl); cur = tl) {
            SymbolId ch; uint32_t car; T *const *ck;
            if (rc_bridge_is_expr(hd, &ch, &car, &ck) && ch == ss_py_match_case && car == 3u &&
                sc_ann_in_stmts(ck[2], true))
                return true;
        }
    }
    return false;
}

static bool sc_ann_in_stmts(T *ss, bool cond) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = ss; sc_lcons(cur, &hd, &tl); cur = tl)
        if (sc_ann_in_stmt(hd, cond)) return true;
    return false;
}

T *rc_ext_py_any_annotation_10(T *body) { return sc_bool(sc_ann_in_stmts(body, true)); }
T *rc_ext_py_cond_annotations_10(T *body) { return sc_bool(sc_ann_in_stmts(body, false)); }

T *rc_ext_py_future_annotations_10(T *body) {
    T *cur = sc_skip_docstring(body);
    T *hd = NULL, *tl = NULL;
    while (sc_lcons(cur, &hd, &tl)) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == ss_py_ImportFrom && ar == 8u &&
            sc_is_future_str(k[0]) && sc_int_eq(k[2], 0) && sc_int_eq(k[3], 0)) {
            T *ah = NULL, *at = NULL;
            for (T *ac = k[1]; sc_lcons(ac, &ah, &at); ac = at) {
                SymbolId ah2; uint32_t aar; T *const *ak;
                const char *s = NULL; size_t n = 0;
                if (rc_bridge_is_expr(ah, &ah2, &aar, &ak) && ah2 == ss_py_alias && aar == 6u &&
                    rc_bridge_str_of(ak[0], &s, &n) && n == 11u && memcmp(s, "annotations", 11u) == 0)
                    return sc_bool(true);
            }
            cur = tl;
        } else {
            break;
        }
    }
    return sc_bool(false);
}

/* ── Lookups & queries ──────────────────────────────────────────────────── */

T *rc_ext_py_lookup_110(T *syms, T *name) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = syms; sc_lcons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) &&
            ((h == ss_st_sym && ar == 2u) || ((h == ss_st_asym || h == ss_st_fsym) && ar == 3u))) {
            if (rc_atoms_equal(k[0], name)) return k[1];
        }
    }
    return rc_bridge_mk_expr0(ss_py_None);
}

T *rc_ext_py_add_flag_1110(T *syms, T *name, T *flag) {
    T *hd = NULL, *tl = NULL;
    if (!sc_lcons(syms, &hd, &tl)) return syms;
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(hd, &h, &ar, &k) && (h == ss_st_fsym || h == ss_st_asym) && ar == 3u) {
        if (rc_atoms_equal(k[0], name)) {
            T *nf = sc_set_add_t(k[1], flag);
            return rc_bridge_mk_expr2(ss_LCons, rc_bridge_mk_expr3(h, k[0], nf, k[2]), tl);
        }
        return rc_bridge_mk_expr2(ss_LCons, hd, rc_ext_py_add_flag_1110(tl, name, flag));
    }
    return syms;
}

T *rc_ext_py_lookup_scope_110(T *syms, T *name) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = syms; sc_lcons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == ss_st_fsym && ar == 3u &&
            rc_atoms_equal(k[0], name))
            return k[2];
    }
    return rc_bridge_mk_expr0(ss_py_None);
}

T *rc_ext_py_expr_pos_10(T *e) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(e, &h, &ar, &k) || ar < 4u) return NULL;
    return rc_bridge_mk_expr2(ss_st_pos, k[ar - 4u], k[ar - 3u]);
}

T *rc_ext_py_is_none_10(T *x) { return sc_bool(sc_is_none(x)); }
T *rc_ext_py_truthy_10(T *x) { return sc_bool(!sc_int_eq(x, 0)); }

T *rc_ext_py_flags_now_11110(T *ev, T *es, T *mode, T *name) {
    ScVec acc = {0};
    T *hd = NULL, *tl = NULL;
    for (T *cur = ev; sc_lcons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == ss_st_ev && ar == 2u &&
            rc_atoms_equal(k[0], name)) {
            SymbolId fh; uint32_t far; T *const *fk;
            if (!(rc_bridge_is_expr(k[1], &fh, &far, &fk) && fh == ss_st_directive))
                sc_vec_push(&acc, k[1]);
        }
    }
    SymbolId target = ss_py_None;
    if (sc_is_head0(mode, ss_py_fun)) target = ss_st_to_function;
    else if (sc_is_head0(mode, ss_py_mod)) target = ss_st_to_module;
    for (T *cur = es; sc_lcons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == ss_st_esc && ar == 3u &&
            sc_is_head0(k[0], target) && rc_atoms_equal(k[1], name)) {
            SymbolId fh; uint32_t far; T *const *fk;
            if (!(rc_bridge_is_expr(k[2], &fh, &far, &fk) && fh == ss_st_directive))
                sc_vec_push(&acc, k[2]);
        }
    }
    T *res = sc_pack_sorted_unique(&acc);
    free(acc.items);
    return res;
}

T *rc_ext_py_comp_iters_10(T *ev) {
    ScVec acc = {0};
    T *hd = NULL, *tl = NULL;
    for (T *cur = ev; sc_lcons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == ss_st_ev && ar == 2u &&
            sc_is_head0(k[1], ss_st_comp_iter))
            sc_vec_push(&acc, k[0]);
    }
    T *res = sc_pack_sorted_unique(&acc);
    free(acc.items);
    return res;
}

T *rc_ext_py_directive_110(T *ev, T *name) {
    T *found = rc_bridge_mk_expr0(ss_py_None);
    T *hd = NULL, *tl = NULL;
    for (T *cur = ev; sc_lcons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == ss_st_ev && ar == 2u &&
            rc_atoms_equal(k[0], name)) {
            SymbolId dh; uint32_t dar; T *const *dk;
            if (rc_bridge_is_expr(k[1], &dh, &dar, &dk) && dh == ss_st_directive && dar == 4u)
                found = rc_bridge_mk_expr4(ss_st_at, dk[0], dk[1], dk[2], dk[3]);
        }
    }
    return found;
}

T *rc_ext_py_first_bad_110(T *asyms, T *ev) {
    T *best = rc_bridge_mk_expr0(ss_py_None);
    int64_t best_pos = -1;
    T *hd = NULL, *tl = NULL;
    for (T *cur = asyms; sc_lcons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == ss_st_asym && ar == 3u) {
            SymbolId bh; uint32_t bar; T *const *bk;
            if (rc_bridge_is_expr(k[2], &bh, &bar, &bk) && bh == ss_st_bad && bar == 1u) {
                int64_t idx = 0, last = -1;
                T *eh = NULL, *et = NULL;
                for (T *ec = ev; sc_lcons(ec, &eh, &et); ec = et, idx++) {
                    SymbolId evh; uint32_t evar; T *const *evk;
                    if (rc_bridge_is_expr(eh, &evh, &evar, &evk) && evh == ss_st_ev && evar == 2u &&
                        rc_atoms_equal(evk[0], k[0]))
                        last = idx;
                }
                if (last > best_pos) {
                    best_pos = last;
                    best = rc_bridge_mk_expr2(ss_st_bad_at, k[0], bk[0]);
                }
            }
        }
    }
    return best;
}

T *rc_ext_py_bound_info_10(T *b) {
    SymbolId h; uint32_t ar; T *const *k;
    bool is_tup = rc_bridge_is_expr(b, &h, &ar, &k) && h == ss_py_Tuple;
    return rc_bridge_mk_expr0(is_tup ? ss_st_i_constraint : ss_st_i_bound);
}

/* ── Error messages & future errors ─────────────────────────────────────── */

static const char *sc_what_str(const T *w) {
    if (sc_is_head0(w, ss_st_w_named)) return "named expression";
    if (sc_is_head0(w, ss_st_w_yield)) return "yield expression";
    if (sc_is_head0(w, ss_st_w_await)) return "await expression";
    return "";
}

static const char *sc_info_str(const T *info) {
    if (sc_is_head0(info, ss_st_i_bound)) return "a TypeVar bound";
    if (sc_is_head0(info, ss_st_i_constraint)) return "a TypeVar constraint";
    if (sc_is_head0(info, ss_st_i_typevar_default)) return "a TypeVar default";
    if (sc_is_head0(info, ss_st_i_typevartuple_default)) return "a TypeVarTuple default";
    if (sc_is_head0(info, ss_st_i_paramspec_default)) return "a ParamSpec default";
    return "";
}

static T *sc_fmt(const char *prefix, const char *mid, size_t mid_len, const char *suffix) {
    size_t lp = strlen(prefix), ls = strlen(suffix);
    char *buf = (char *)malloc(lp + mid_len + ls + 1u);
    if (!buf) abort();
    memcpy(buf, prefix, lp);
    if (mid_len) memcpy(buf + lp, mid, mid_len);
    memcpy(buf + lp + mid_len, suffix, ls);
    buf[lp + mid_len + ls] = '\0';
    T *res = rc_bridge_mk_str(buf, lp + mid_len + ls);
    free(buf);
    return res;
}

T *rc_ext_py_message_1110(T *tag, T *a, T *b) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(tag, &h, &ar, &k)) return NULL;
    const char *as = "", *bs = "";
    size_t al = 0, bl = 0;
    (void)rc_bridge_str_of(a, &as, &al);
    (void)rc_bridge_str_of(b, &bs, &bl);
    if (h == ss_st_m_decl && ar == 2u) {
        const char *dw = sc_is_head0(k[0], ss_st_global) ? "global" : "nonlocal";
        if (sc_is_head0(k[1], ss_st_d_annot)) {
            char suf[64]; snprintf(suf, sizeof suf, "' can't be %s", dw);
            return sc_fmt("annotated name '", as, al, suf);
        }
        if (sc_is_head0(k[1], ss_st_d_param)) {
            char suf[64]; snprintf(suf, sizeof suf, "' is parameter and %s", dw);
            return sc_fmt("name '", as, al, suf);
        }
        if (sc_is_head0(k[1], ss_st_d_use)) {
            char suf[64]; snprintf(suf, sizeof suf, "' is used prior to %s declaration", dw);
            return sc_fmt("name '", as, al, suf);
        }
        if (sc_is_head0(k[1], ss_st_d_local)) {
            char suf[64]; snprintf(suf, sizeof suf, "' is assigned to before %s declaration", dw);
            return sc_fmt("name '", as, al, suf);
        }
    }
    if (h == ss_st_m_dup_arg) return sc_fmt("duplicate argument '", as, al, "' in function definition");
    if (h == ss_st_m_dup_tp) return sc_fmt("duplicate type parameter '", as, al, "'");
    if (h == ss_st_m_inner_loop) return sc_fmt("comprehension inner loop cannot rebind assignment expression target '", as, al, "'");
    if (h == ss_st_m_import_star) return rc_bridge_mk_cstr("import * only allowed at module level");
    if (h == ss_st_m_walrus_class) return rc_bridge_mk_cstr("assignment expression within a comprehension cannot be used in a class body");
    if (h == ss_st_m_walrus_typevar) return rc_bridge_mk_cstr("assignment expression within a comprehension cannot be used in a TypeVar bound");
    if (h == ss_st_m_lazy_try) return rc_bridge_mk_cstr(sc_is_head0(a, ss_st_lz_import) ? "lazy import not allowed inside try/except blocks" : "lazy from ... import not allowed inside try/except blocks");
    if (h == ss_st_m_lazy_function) return rc_bridge_mk_cstr(sc_is_head0(a, ss_st_lz_import) ? "lazy import not allowed inside functions" : "lazy from ... import not allowed inside functions");
    if (h == ss_st_m_lazy_class) return rc_bridge_mk_cstr(sc_is_head0(a, ss_st_lz_import) ? "lazy import not allowed inside classes" : "lazy from ... import not allowed inside classes");
    if (h == ss_st_m_lazy_star) return rc_bridge_mk_cstr("lazy from ... import * is not allowed");
    if (h == ss_st_m_late_future) return rc_bridge_mk_cstr("from __future__ imports must occur at the beginning of the file");
    if (h == ss_st_m_walrus_typealias) return rc_bridge_mk_cstr("assignment expression within a comprehension cannot be used in a type alias");
    if (h == ss_st_m_walrus_typeparam) return rc_bridge_mk_cstr("assignment expression within a comprehension cannot be used within the definition of a generic");
    if (h == ss_st_m_walrus_conflict) return sc_fmt("assignment expression cannot rebind comprehension iteration variable '", as, al, "'");
    if (h == ss_st_m_walrus_iter) return rc_bridge_mk_cstr("assignment expression cannot be used in a comprehension iterable expression");
    if (h == ss_st_m_in_annotation) return sc_fmt(sc_what_str(a), "", 0u, " cannot be used within an annotation");
    if (h == ss_st_m_in_typevar) {
        const char *w = sc_what_str(a), *in = sc_info_str(b);
        return sc_fmt(w, " cannot be used within ", 23u, in);
    }
    if (h == ss_st_m_in_alias) return sc_fmt(sc_what_str(a), "", 0u, " cannot be used within a type alias");
    if (h == ss_st_m_in_generic) return sc_fmt(sc_what_str(a), "", 0u, " cannot be used within the definition of a generic");
    if (h == ss_st_m_reserved) return sc_fmt("reserved name '", as, al, "' cannot be used for type parameter");
    if (h == ss_st_m_yield_comp) {
        if (sc_is_head0(a, ss_st_n_listcomp)) return rc_bridge_mk_cstr("'yield' inside list comprehension");
        if (sc_is_head0(a, ss_st_n_setcomp)) return rc_bridge_mk_cstr("'yield' inside set comprehension");
        if (sc_is_head0(a, ss_st_n_dictcomp)) return rc_bridge_mk_cstr("'yield' inside dict comprehension");
        if (sc_is_head0(a, ss_st_n_genexpr)) return rc_bridge_mk_cstr("'yield' inside generator expression");
    }
    if (h == ss_st_m_nonlocal_global) return sc_fmt("name '", as, al, "' is nonlocal and global");
    if (h == ss_st_m_nonlocal_module) return rc_bridge_mk_cstr("nonlocal declaration not allowed at module level");
    if (h == ss_st_m_no_binding) return sc_fmt("no binding for nonlocal '", as, al, "' found");
    if (h == ss_st_m_nonlocal_tp) return sc_fmt("nonlocal binding not allowed for type parameter '", as, al, "'");
    return NULL;
}

static bool sc_future_known(const char *s, size_t n) {
    static const char *const known[] = {
        "nested_scopes", "generators", "division", "absolute_import", "with_statement",
        "print_function", "unicode_literals", "barry_as_FLUFL", "generator_stop", "annotations"
    };
    for (size_t i = 0; i < sizeof known / sizeof *known; i++)
        if (strlen(known[i]) == n && memcmp(known[i], s, n) == 0) return true;
    return false;
}

static T *sc_future_text(const char *s, size_t n) {
    if (n == 6u && memcmp(s, "braces", 6u) == 0)
        return rc_bridge_mk_cstr("not a chance");
    char cut[110];
    size_t cl = n;
    if (n > 100u) {
        /* Cut at 100 bytes; if the cut splits a multi-byte UTF-8 sequence, replace tail with U+FFFD */
        size_t i = 0, good = 0;
        while (i < 100u) {
            uint8_t c = (uint8_t)s[i];
            size_t w = c < 0x80u ? 1u : (c >> 5) == 6u ? 2u : (c >> 4) == 14u ? 3u : (c >> 3) == 30u ? 4u : 1u;
            if (i + w > 100u) break;
            i += w;
            good = i;
        }
        memcpy(cut, s, good);
        cl = good;
        if (good < 100u) {
            cut[cl++] = (char)0xEF;
            cut[cl++] = (char)0xBF;
            cut[cl++] = (char)0xBD;
        }
        s = cut;
    }
    return sc_fmt("future feature ", s, cl, " is not defined");
}

T *rc_ext_py_future_error_10(T *body) {
    T *cur = sc_skip_docstring(body);
    T *hd = NULL, *tl = NULL;
    while (sc_lcons(cur, &hd, &tl)) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == ss_py_ImportFrom && ar == 8u &&
            sc_is_future_str(k[0]) && sc_int_eq(k[2], 0) && sc_int_eq(k[3], 0)) {
            T *ah = NULL, *at = NULL;
            for (T *ac = k[1]; sc_lcons(ac, &ah, &at); ac = at) {
                SymbolId ah2; uint32_t aar; T *const *ak;
                const char *s = NULL; size_t n = 0;
                if (rc_bridge_is_expr(ah, &ah2, &aar, &ak) && ah2 == ss_py_alias && aar == 6u &&
                    rc_bridge_str_of(ak[0], &s, &n) && !sc_future_known(s, n)) {
                    T *msg = sc_future_text(s, n);
                    T *ea[5] = {msg, ak[2], ak[3], ak[4], ak[5]};
                    return rc_bridge_mk_expr_id(ss_st_err, 5u, ea);
                }
            }
            cur = tl;
        } else {
            break;
        }
    }
    return rc_bridge_mk_expr0(ss_py_None);
}

Atom *cetta_py_scope_rewrite(Arena *arena, const Atom *input) {
    static RC_HEAP_LOCAL bool heap_ready = false;
    if (!heap_ready) { rc_runtime_init(0); heap_ready = true; }
    py_scope_init();
    if (py_scope_entry_j < 0) return NULL;
    rc_runtime_reset();
    T *arg = rc_bridge_from_atom(input);
    T *args[1] = {arg};
    T *ans = rc_call(py_scope_entry_j, args);
    if (!ans) return NULL;
    return rc_bridge_to_atom(arena, ans);
}
