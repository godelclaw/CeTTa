/* py_core_host.c - Native C realizations of CoreHost.metta's 68 capabilities
 * (plus the 7 shared AstHost/ScopeHost capabilities used by Core.module) and
 * the outer core.metta pre/post passes (finally-warnings, future-module,
 * import-modes, core-warnings, without-warnings, first-error, merge-const-sets,
 * interned strings, with-file).
 *
 * Included by py_core_instance.c after rc_rt.c, rc_atoms.c,
 * core_v1.generated.c, and rc_cetta_bridge.h.
 *
 * Exact semantics of langdef/python/host_core.metta and langdef/python/core.metta. */

#include "native/python/py_compiled_stages.h"
#include "src/float_natives.h"
#include "src/str_natives.h"

#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if CETTA_BUILD_WITH_GMP
#include <gmp.h>
#endif

#include "runtime/generated/python/interned_strings_v1.inc"

static bool py_core_syms_ready;
static int py_core_entry_j = -1;
static RC_HEAP_LOCAL Arena *py_core_cur_arena;

/* ── Interned symbols ───────────────────────────────────────────────────── */
static SymbolId cs_LCons, cs_LNil;
static SymbolId cs_py_None, cs_py_True, cs_py_False, cs_py_Ellipsis, cs_py_NotImplemented;
static SymbolId cs_py_Bytes, cs_py_Complex, cs_py_tuple, cs_py_type, cs_py_nan_key;
static SymbolId cs_inf, cs_type, cs_StopAsyncIteration;
static SymbolId cs_py_zero, cs_py_one, cs_py_three, cs_py_minus_one, cs_py_repr, cs_py_star;
static SymbolId cs_py_Module, cs_py_FunctionDef, cs_py_AsyncFunctionDef, cs_py_ClassDef;
static SymbolId cs_py_Return, cs_py_Delete, cs_py_Assign, cs_py_AugAssign, cs_py_AnnAssign;
static SymbolId cs_py_For, cs_py_AsyncFor, cs_py_While, cs_py_If, cs_py_With, cs_py_AsyncWith;
static SymbolId cs_py_Match, cs_py_Raise, cs_py_Try, cs_py_TryStar, cs_py_Assert;
static SymbolId cs_py_Import, cs_py_ImportFrom, cs_py_Expr, cs_py_Break, cs_py_Continue;
static SymbolId cs_py_ExceptHandler, cs_py_match_case, cs_py_arguments, cs_py_arg, cs_py_keyword, cs_py_alias, cs_py_comprehension;
static SymbolId cs_py_BoolOp, cs_py_NamedExpr, cs_py_BinOp, cs_py_UnaryOp, cs_py_Lambda;
static SymbolId cs_py_IfExp, cs_py_Dict, cs_py_Set, cs_py_ListComp, cs_py_SetComp;
static SymbolId cs_py_DictComp, cs_py_GeneratorExp, cs_py_Await, cs_py_Yield, cs_py_YieldFrom;
static SymbolId cs_py_Compare, cs_py_Call, cs_py_FormattedValue, cs_py_Interpolation;
static SymbolId cs_py_JoinedStr, cs_py_TemplateStr, cs_py_Constant, cs_py_Attribute;
static SymbolId cs_py_Subscript, cs_py_Starred, cs_py_Name, cs_py_List, cs_py_Tuple, cs_py_Slice;
static SymbolId cs_py_Load, cs_py_Store;
static SymbolId cs_py_And, cs_py_Or;
static SymbolId cs_py_Add, cs_py_Sub, cs_py_Mult, cs_py_MatMult, cs_py_Div, cs_py_Mod;
static SymbolId cs_py_Pow, cs_py_LShift, cs_py_RShift, cs_py_BitOr, cs_py_BitXor, cs_py_BitAnd, cs_py_FloorDiv;
static SymbolId cs_py_Invert, cs_py_Not, cs_py_UAdd, cs_py_USub;
static SymbolId cs_py_Eq, cs_py_NotEq, cs_py_Lt, cs_py_LtE, cs_py_Gt, cs_py_GtE;
static SymbolId cs_py_Is, cs_py_IsNot, cs_py_In, cs_py_NotIn;
static SymbolId cs_py_MatchAs, cs_py_MatchStar, cs_py_MatchSequence, cs_py_MatchMapping;
static SymbolId cs_py_MatchClass, cs_py_MatchOr;

static SymbolId cs_st_table, cs_st_inlined, cs_st_fsym, cs_st_pos, cs_st_annotation;
static SymbolId cs_st_local, cs_st_param, cs_st_nonlocal, cs_st_free_class;
static SymbolId cs_st_scope_local, cs_st_scope_global_explicit, cs_st_scope_free, cs_st_scope_cell;

static SymbolId cs_CModule, cs_Error, cs_python_core, cs_python_syntax_error;
static SymbolId cs_c_code, cs_c_line, cs_c_src, cs_c_const, cs_c_const_set, cs_c_const_set_rebuilt;
static SymbolId cs_c_syntax_warning, cs_c_syntax_error, cs_c_no_error;
static SymbolId cs_c_layout, cs_c_args, cs_c_comp_names, cs_c_renamed, cs_c_cell, cs_c_no_cell;
static SymbolId cs_c_tmp, cs_c_assign, cs_c_new_cell, cs_c_atom, cs_c_class, cs_c_module;
static SymbolId cs_c_class_cells, cs_c_doc, cs_c_no_doc, cs_c_shape_ex, cs_c_shape_method, cs_c_shape_function;
static SymbolId cs_c_kwv, cs_c_pre, cs_c_local, cs_c_global, cs_c_common_expr, cs_c_cc_not_implemented_error;
static SymbolId cs_c_deferred, cs_c_dann, cs_c_simple, cs_c_future, cs_c_future_complex;
static SymbolId cs_c_register, cs_c_no_register, cs_c_future_store;
static SymbolId cs_c_imp_lazy, cs_c_imp_maybe, cs_c_imp_eager;
static SymbolId cs_c_genexp_body, cs_c_conv_str, cs_c_conv_repr, cs_c_conv_ascii, cs_c_conv_none;
static SymbolId cs_c_bind_top, cs_c_bind_as, cs_c_from_parts, cs_c_star, cs_c_from;
static SymbolId cs_c_constants, cs_c_display, cs_c_folded_set;
static SymbolId cs_c_exact, cs_c_many_stars, cs_c_too_many_stars;
static SymbolId cs_c_seq_shape, cs_c_len, cs_c_len_any, cs_c_only_wildcards, cs_c_subscripts;
static SymbolId cs_c_unpack_by, cs_c_front, cs_c_back, cs_c_map_empty, cs_c_map;
static SymbolId cs_c_control, cs_c_store, cs_c_span, cs_c_no_span, cs_c_plain;
static SymbolId cs_c_no_bound, cs_c_constraints, cs_c_bound, cs_c_first, cs_c_unpack_one;

static SymbolId cs_c_n_module, cs_c_n_empty, cs_c_n_lambda, cs_c_n_annotate, cs_c_n_annotate_func;
static SymbolId cs_c_n_cond_annotations, cs_c_n_dunder_module, cs_c_n_dunder_name;
static SymbolId cs_c_n_dunder_qualname, cs_c_n_dunder_firstlineno, cs_c_n_dunder_doc;
static SymbolId cs_c_n_dunder_annotations, cs_c_n_genexpr, cs_c_n_dot0;
static SymbolId cs_c_n_dunder_static_attributes, cs_c_n_dunder_classcell;
static SymbolId cs_c_n_dot_defaults, cs_c_n_dot_kwdefaults, cs_c_n_dot_type_params;
static SymbolId cs_c_n_dunder_type_params, cs_c_n_dot_generic_base, cs_c_n_dunder_classdictcell;
static SymbolId cs_c_e_break, cs_c_e_continue, cs_c_e_return, cs_c_e_starred_target;
static SymbolId cs_c_e_starred_here, cs_c_e_many_starred, cs_c_e_too_many_starred;
static SymbolId cs_c_e_yield, cs_c_e_yield_from, cs_c_e_yield_from_async;
static SymbolId cs_c_e_await, cs_c_e_await_sync, cs_c_e_async_for, cs_c_e_async_with;
static SymbolId cs_c_e_return_async_gen, cs_c_e_async_comp;
static SymbolId cs_c_t_false, cs_c_t_true, cs_c_t_type, cs_c_t_stop_async_iteration;

#define CINTERN(var, lit) ((var) = symbol_intern_cstr(g_symbols, (lit)))

static void py_core_init(void) {
    if (py_core_syms_ready) return;
    rc_bridge_init();
    CINTERN(cs_LCons, "LCons"); CINTERN(cs_LNil, "LNil");
    CINTERN(cs_py_None, "py:None"); CINTERN(cs_py_True, "py:True");
    CINTERN(cs_py_False, "py:False"); CINTERN(cs_py_Ellipsis, "py:Ellipsis");
    CINTERN(cs_py_NotImplemented, "py:NotImplemented");
    CINTERN(cs_py_Bytes, "py:Bytes"); CINTERN(cs_py_Complex, "py:Complex");
    CINTERN(cs_py_tuple, "py:tuple"); CINTERN(cs_py_type, "py:type");
    CINTERN(cs_py_nan_key, "py:nan-key");
    CINTERN(cs_inf, "inf"); CINTERN(cs_type, "type");
    CINTERN(cs_StopAsyncIteration, "StopAsyncIteration");
    CINTERN(cs_py_zero, "py:zero"); CINTERN(cs_py_one, "py:one");
    CINTERN(cs_py_three, "py:three"); CINTERN(cs_py_minus_one, "py:minus-one");
    CINTERN(cs_py_repr, "py:repr"); CINTERN(cs_py_star, "py:star");

    CINTERN(cs_py_Module, "py:Module"); CINTERN(cs_py_FunctionDef, "py:FunctionDef");
    CINTERN(cs_py_AsyncFunctionDef, "py:AsyncFunctionDef"); CINTERN(cs_py_ClassDef, "py:ClassDef");
    CINTERN(cs_py_Return, "py:Return"); CINTERN(cs_py_Delete, "py:Delete");
    CINTERN(cs_py_Assign, "py:Assign"); CINTERN(cs_py_AugAssign, "py:AugAssign");
    CINTERN(cs_py_AnnAssign, "py:AnnAssign"); CINTERN(cs_py_For, "py:For");
    CINTERN(cs_py_AsyncFor, "py:AsyncFor"); CINTERN(cs_py_While, "py:While");
    CINTERN(cs_py_If, "py:If"); CINTERN(cs_py_With, "py:With");
    CINTERN(cs_py_AsyncWith, "py:AsyncWith"); CINTERN(cs_py_Match, "py:Match");
    CINTERN(cs_py_Raise, "py:Raise"); CINTERN(cs_py_Try, "py:Try");
    CINTERN(cs_py_TryStar, "py:TryStar"); CINTERN(cs_py_Assert, "py:Assert");
    CINTERN(cs_py_Import, "py:Import"); CINTERN(cs_py_ImportFrom, "py:ImportFrom");
    CINTERN(cs_py_Expr, "py:Expr"); CINTERN(cs_py_Break, "py:Break");
    CINTERN(cs_py_Continue, "py:Continue"); CINTERN(cs_py_ExceptHandler, "py:ExceptHandler");
    CINTERN(cs_py_match_case, "py:match_case"); CINTERN(cs_py_arguments, "py:arguments");
    CINTERN(cs_py_arg, "py:arg"); CINTERN(cs_py_keyword, "py:keyword");
    CINTERN(cs_py_alias, "py:alias"); CINTERN(cs_py_comprehension, "py:comprehension");
    CINTERN(cs_py_BoolOp, "py:BoolOp"); CINTERN(cs_py_NamedExpr, "py:NamedExpr");
    CINTERN(cs_py_BinOp, "py:BinOp"); CINTERN(cs_py_UnaryOp, "py:UnaryOp");
    CINTERN(cs_py_Lambda, "py:Lambda"); CINTERN(cs_py_IfExp, "py:IfExp");
    CINTERN(cs_py_Dict, "py:Dict"); CINTERN(cs_py_Set, "py:Set");
    CINTERN(cs_py_ListComp, "py:ListComp"); CINTERN(cs_py_SetComp, "py:SetComp");
    CINTERN(cs_py_DictComp, "py:DictComp"); CINTERN(cs_py_GeneratorExp, "py:GeneratorExp");
    CINTERN(cs_py_Await, "py:Await"); CINTERN(cs_py_Yield, "py:Yield");
    CINTERN(cs_py_YieldFrom, "py:YieldFrom"); CINTERN(cs_py_Compare, "py:Compare");
    CINTERN(cs_py_Call, "py:Call"); CINTERN(cs_py_FormattedValue, "py:FormattedValue");
    CINTERN(cs_py_Interpolation, "py:Interpolation"); CINTERN(cs_py_JoinedStr, "py:JoinedStr");
    CINTERN(cs_py_TemplateStr, "py:TemplateStr"); CINTERN(cs_py_Constant, "py:Constant");
    CINTERN(cs_py_Attribute, "py:Attribute"); CINTERN(cs_py_Subscript, "py:Subscript");
    CINTERN(cs_py_Starred, "py:Starred"); CINTERN(cs_py_Name, "py:Name");
    CINTERN(cs_py_List, "py:List"); CINTERN(cs_py_Tuple, "py:Tuple");
    CINTERN(cs_py_Slice, "py:Slice"); CINTERN(cs_py_Load, "py:Load");
    CINTERN(cs_py_Store, "py:Store");
    CINTERN(cs_py_And, "py:And"); CINTERN(cs_py_Or, "py:Or");
    CINTERN(cs_py_Add, "py:Add"); CINTERN(cs_py_Sub, "py:Sub");
    CINTERN(cs_py_Mult, "py:Mult"); CINTERN(cs_py_MatMult, "py:MatMult");
    CINTERN(cs_py_Div, "py:Div"); CINTERN(cs_py_Mod, "py:Mod");
    CINTERN(cs_py_Pow, "py:Pow"); CINTERN(cs_py_LShift, "py:LShift");
    CINTERN(cs_py_RShift, "py:RShift"); CINTERN(cs_py_BitOr, "py:BitOr");
    CINTERN(cs_py_BitXor, "py:BitXor"); CINTERN(cs_py_BitAnd, "py:BitAnd");
    CINTERN(cs_py_FloorDiv, "py:FloorDiv"); CINTERN(cs_py_Invert, "py:Invert");
    CINTERN(cs_py_Not, "py:Not"); CINTERN(cs_py_UAdd, "py:UAdd");
    CINTERN(cs_py_USub, "py:USub");
    CINTERN(cs_py_Eq, "py:Eq"); CINTERN(cs_py_NotEq, "py:NotEq");
    CINTERN(cs_py_Lt, "py:Lt"); CINTERN(cs_py_LtE, "py:LtE");
    CINTERN(cs_py_Gt, "py:Gt"); CINTERN(cs_py_GtE, "py:GtE");
    CINTERN(cs_py_Is, "py:Is"); CINTERN(cs_py_IsNot, "py:IsNot");
    CINTERN(cs_py_In, "py:In"); CINTERN(cs_py_NotIn, "py:NotIn");
    CINTERN(cs_py_MatchAs, "py:MatchAs"); CINTERN(cs_py_MatchStar, "py:MatchStar");
    CINTERN(cs_py_MatchSequence, "py:MatchSequence"); CINTERN(cs_py_MatchMapping, "py:MatchMapping");
    CINTERN(cs_py_MatchClass, "py:MatchClass"); CINTERN(cs_py_MatchOr, "py:MatchOr");

    CINTERN(cs_st_table, "st:table"); CINTERN(cs_st_inlined, "st:inlined");
    CINTERN(cs_st_fsym, "st:fsym"); CINTERN(cs_st_pos, "st:pos");
    CINTERN(cs_st_annotation, "st:annotation");
    CINTERN(cs_st_local, "st:local"); CINTERN(cs_st_param, "st:param");
    CINTERN(cs_st_nonlocal, "st:nonlocal"); CINTERN(cs_st_free_class, "st:free-class");
    CINTERN(cs_st_scope_local, "st:scope-local");
    CINTERN(cs_st_scope_global_explicit, "st:scope-global-explicit");
    CINTERN(cs_st_scope_free, "st:scope-free"); CINTERN(cs_st_scope_cell, "st:scope-cell");

    CINTERN(cs_CModule, "CModule"); CINTERN(cs_Error, "Error");
    CINTERN(cs_python_core, "python:core"); CINTERN(cs_python_syntax_error, "python:syntax-error");
    CINTERN(cs_c_code, "c:code"); CINTERN(cs_c_line, "c:line"); CINTERN(cs_c_src, "c:src");
    CINTERN(cs_c_const, "c:const"); CINTERN(cs_c_const_set, "c:const-set");
    CINTERN(cs_c_const_set_rebuilt, "c:const-set-rebuilt");
    CINTERN(cs_c_syntax_warning, "c:syntax-warning"); CINTERN(cs_c_syntax_error, "c:syntax-error");
    CINTERN(cs_c_no_error, "c:no-error");
    CINTERN(cs_c_layout, "c:layout"); CINTERN(cs_c_args, "c:args");
    CINTERN(cs_c_comp_names, "c:comp-names"); CINTERN(cs_c_renamed, "c:renamed");
    CINTERN(cs_c_cell, "c:cell"); CINTERN(cs_c_no_cell, "c:no-cell");
    CINTERN(cs_c_tmp, "c:tmp"); CINTERN(cs_c_assign, "c:assign");
    CINTERN(cs_c_new_cell, "c:new-cell"); CINTERN(cs_c_atom, "c:atom");
    CINTERN(cs_c_class, "c:class"); CINTERN(cs_c_module, "c:module");
    CINTERN(cs_c_class_cells, "c:class-cells"); CINTERN(cs_c_doc, "c:doc");
    CINTERN(cs_c_no_doc, "c:no-doc");
    CINTERN(cs_c_shape_ex, "c:shape-ex"); CINTERN(cs_c_shape_method, "c:shape-method");
    CINTERN(cs_c_shape_function, "c:shape-function");
    CINTERN(cs_c_kwv, "c:kwv"); CINTERN(cs_c_pre, "c:pre");
    CINTERN(cs_c_local, "c:local"); CINTERN(cs_c_global, "c:global");
    CINTERN(cs_c_common_expr, "c:common-expr");
    CINTERN(cs_c_cc_not_implemented_error, "c:cc-not-implemented-error");
    CINTERN(cs_c_deferred, "c:deferred"); CINTERN(cs_c_dann, "c:dann");
    CINTERN(cs_c_simple, "c:simple"); CINTERN(cs_c_future, "c:future");
    CINTERN(cs_c_future_complex, "c:future-complex");
    CINTERN(cs_c_register, "c:register"); CINTERN(cs_c_no_register, "c:no-register");
    CINTERN(cs_c_future_store, "c:future-store");
    CINTERN(cs_c_imp_lazy, "c:imp-lazy"); CINTERN(cs_c_imp_maybe, "c:imp-maybe");
    CINTERN(cs_c_imp_eager, "c:imp-eager");
    CINTERN(cs_c_genexp_body, "c:genexp-body");
    CINTERN(cs_c_conv_str, "c:conv-str"); CINTERN(cs_c_conv_repr, "c:conv-repr");
    CINTERN(cs_c_conv_ascii, "c:conv-ascii"); CINTERN(cs_c_conv_none, "c:conv-none");
    CINTERN(cs_c_bind_top, "c:bind-top"); CINTERN(cs_c_bind_as, "c:bind-as");
    CINTERN(cs_c_from_parts, "c:from-parts"); CINTERN(cs_c_star, "c:star");
    CINTERN(cs_c_from, "c:from");
    CINTERN(cs_c_constants, "c:constants"); CINTERN(cs_c_display, "c:display");
    CINTERN(cs_c_folded_set, "c:folded-set");
    CINTERN(cs_c_exact, "c:exact"); CINTERN(cs_c_many_stars, "c:many-stars");
    CINTERN(cs_c_too_many_stars, "c:too-many-stars");
    CINTERN(cs_c_seq_shape, "c:seq-shape"); CINTERN(cs_c_len, "c:len");
    CINTERN(cs_c_len_any, "c:len-any"); CINTERN(cs_c_only_wildcards, "c:only-wildcards");
    CINTERN(cs_c_subscripts, "c:subscripts"); CINTERN(cs_c_unpack_by, "c:unpack-by");
    CINTERN(cs_c_front, "c:front"); CINTERN(cs_c_back, "c:back");
    CINTERN(cs_c_map_empty, "c:map-empty"); CINTERN(cs_c_map, "c:map");
    CINTERN(cs_c_control, "c:control"); CINTERN(cs_c_store, "c:store");
    CINTERN(cs_c_span, "c:span"); CINTERN(cs_c_no_span, "c:no-span");
    CINTERN(cs_c_plain, "c:plain");
    CINTERN(cs_c_no_bound, "c:no-bound"); CINTERN(cs_c_constraints, "c:constraints");
    CINTERN(cs_c_bound, "c:bound"); CINTERN(cs_c_first, "c:first");
    CINTERN(cs_c_unpack_one, "c:unpack-one");

    CINTERN(cs_c_n_module, "c:n-module"); CINTERN(cs_c_n_empty, "c:n-empty");
    CINTERN(cs_c_n_lambda, "c:n-lambda"); CINTERN(cs_c_n_annotate, "c:n-annotate");
    CINTERN(cs_c_n_annotate_func, "c:n-annotate-func");
    CINTERN(cs_c_n_cond_annotations, "c:n-cond-annotations");
    CINTERN(cs_c_n_dunder_module, "c:n-dunder-module");
    CINTERN(cs_c_n_dunder_name, "c:n-dunder-name");
    CINTERN(cs_c_n_dunder_qualname, "c:n-dunder-qualname");
    CINTERN(cs_c_n_dunder_firstlineno, "c:n-dunder-firstlineno");
    CINTERN(cs_c_n_dunder_doc, "c:n-dunder-doc");
    CINTERN(cs_c_n_dunder_annotations, "c:n-dunder-annotations");
    CINTERN(cs_c_n_genexpr, "c:n-genexpr"); CINTERN(cs_c_n_dot0, "c:n-dot0");
    CINTERN(cs_c_n_dunder_static_attributes, "c:n-dunder-static-attributes");
    CINTERN(cs_c_n_dunder_classcell, "c:n-dunder-classcell");
    CINTERN(cs_c_n_dot_defaults, "c:n-dot-defaults");
    CINTERN(cs_c_n_dot_kwdefaults, "c:n-dot-kwdefaults");
    CINTERN(cs_c_n_dot_type_params, "c:n-dot-type-params");
    CINTERN(cs_c_n_dunder_type_params, "c:n-dunder-type-params");
    CINTERN(cs_c_n_dot_generic_base, "c:n-dot-generic-base");
    CINTERN(cs_c_n_dunder_classdictcell, "c:n-dunder-classdictcell");

    CINTERN(cs_c_e_break, "c:e-break"); CINTERN(cs_c_e_continue, "c:e-continue");
    CINTERN(cs_c_e_return, "c:e-return"); CINTERN(cs_c_e_starred_target, "c:e-starred-target");
    CINTERN(cs_c_e_starred_here, "c:e-starred-here");
    CINTERN(cs_c_e_many_starred, "c:e-many-starred");
    CINTERN(cs_c_e_too_many_starred, "c:e-too-many-starred");
    CINTERN(cs_c_e_yield, "c:e-yield"); CINTERN(cs_c_e_yield_from, "c:e-yield-from");
    CINTERN(cs_c_e_yield_from_async, "c:e-yield-from-async");
    CINTERN(cs_c_e_await, "c:e-await"); CINTERN(cs_c_e_await_sync, "c:e-await-sync");
    CINTERN(cs_c_e_async_for, "c:e-async-for"); CINTERN(cs_c_e_async_with, "c:e-async-with");
    CINTERN(cs_c_e_return_async_gen, "c:e-return-async-gen");
    CINTERN(cs_c_e_async_comp, "c:e-async-comp");

    CINTERN(cs_c_t_false, "c:t-false"); CINTERN(cs_c_t_true, "c:t-true");
    CINTERN(cs_c_t_type, "c:t-type");
    CINTERN(cs_c_t_stop_async_iteration, "c:t-stop-async-iteration");

    py_core_entry_j = rc_bridge_judgment_of("python-core:rewrite:10");
    py_core_syms_ready = true;
}

#undef CINTERN

/* ── Growable buffers & vectors ─────────────────────────────────────────── */

typedef struct { char *data; size_t len, cap; } CcBuf;
typedef struct { T **items; size_t len, cap; } CcVec;

static void cc_buf_res(CcBuf *b, size_t extra) {
    if (b->len + extra + 1u <= b->cap) return;
    size_t cap = b->cap ? b->cap * 2u : 64u;
    while (cap < b->len + extra + 1u) cap *= 2u;
    char *p = (char *)realloc(b->data, cap);
    if (!p) abort();
    b->data = p; b->cap = cap;
}
static void cc_buf_put(CcBuf *b, const char *s, size_t n) {
    cc_buf_res(b, n);
    if (n) memcpy(b->data + b->len, s, n);
    b->len += n;
    b->data[b->len] = '\0';
}
static void cc_buf_puts(CcBuf *b, const char *s) { cc_buf_put(b, s, strlen(s)); }
static void cc_buf_putc(CcBuf *b, char c) {
    cc_buf_res(b, 1u);
    b->data[b->len++] = c;
    b->data[b->len] = '\0';
}
static void cc_buf_put_cp(CcBuf *b, uint32_t cp) {
    char tmp[4]; size_t n = 0;
    if (cp <= 0x7Fu) { tmp[n++] = (char)cp; }
    else if (cp <= 0x7FFu) { tmp[n++] = (char)(0xC0u | (cp >> 6)); tmp[n++] = (char)(0x80u | (cp & 0x3Fu)); }
    else if (cp <= 0xFFFFu) { tmp[n++] = (char)(0xE0u | (cp >> 12)); tmp[n++] = (char)(0x80u | ((cp >> 6) & 0x3Fu)); tmp[n++] = (char)(0x80u | (cp & 0x3Fu)); }
    else if (cp <= 0x10FFFFu) { tmp[n++] = (char)(0xF0u | (cp >> 18)); tmp[n++] = (char)(0x80u | ((cp >> 12) & 0x3Fu)); tmp[n++] = (char)(0x80u | ((cp >> 6) & 0x3Fu)); tmp[n++] = (char)(0x80u | (cp & 0x3Fu)); }
    cc_buf_put(b, tmp, n);
}
static void cc_vec_push(CcVec *v, T *x) {
    if (v->len == v->cap) {
        size_t cap = v->cap ? v->cap * 2u : 16u;
        T **p = (T **)realloc(v->items, cap * sizeof(T *));
        if (!p) abort();
        v->items = p; v->cap = cap;
    }
    v->items[v->len++] = x;
}

/* ── Term predicates & list helpers ─────────────────────────────────────── */

static inline bool cc_is_head0(const T *x, SymbolId sym) {
    SymbolId h; uint32_t ar; T *const *k;
    return rc_bridge_is_expr(x, &h, &ar, &k) && h == sym && ar == 0u;
}
static inline bool cc_is_none(const T *x) { return cc_is_head0(x, cs_py_None); }
static inline T *cc_pybool(bool v) { return rc_bridge_mk_expr0(v ? cs_py_True : cs_py_False); }
static inline T *cc_lnil(void) { return rc_bridge_mk_expr0(cs_LNil); }
static inline T *cc_lcons(T *hd, T *tl) { return rc_bridge_mk_expr2(cs_LCons, hd, tl); }

static inline bool cc_uncons(const T *l, T **hd, T **tl) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(l, &h, &ar, &k) && h == cs_LCons && ar == 2u) {
        *hd = k[0]; *tl = k[1]; return true;
    }
    return false;
}

static size_t cc_lcount(const T *l) {
    size_t n = 0;
    T *hd = NULL, *tl = NULL;
    for (const T *cur = l; cc_uncons(cur, &hd, &tl); cur = tl) n++;
    return n;
}

static T *cc_lrev(const T *l, T *tail) {
    T *hd = NULL, *tl = NULL;
    for (const T *cur = l; cc_uncons(cur, &hd, &tl); cur = tl)
        tail = cc_lcons(hd, tail);
    return tail;
}

static T *cc_lappend(T *a, T *b) {
    T *rev = cc_lrev(a, cc_lnil());
    return cc_lrev(rev, b);
}

static T *cc_vec_to_lcons(const CcVec *v) {
    T *cur = cc_lnil();
    for (size_t i = v->len; i > 0u; i--) cur = cc_lcons(v->items[i - 1u], cur);
    return cur;
}

static bool cc_in_lcons(const T *x, const T *l) {
    T *hd = NULL, *tl = NULL;
    for (const T *cur = l; cc_uncons(cur, &hd, &tl); cur = tl)
        if (rc_atoms_equal(x, hd)) return true;
    return false;
}

static bool cc_int_eq(const T *x, int64_t want) {
    int64_t v = 0;
    return rc_atoms_int_of(x, (uint16_t)rc_bridge_c_int, &v) && v == want;
}

static bool cc_is_int(const T *x) {
    int64_t iv; const uint8_t *bb; size_t bn;
    return rc_atoms_int_of(x, (uint16_t)rc_bridge_c_int, &iv) || rc_atoms_bigint_of(x, &bb, &bn);
}

static bool cc_is_bool(const T *x) {
    bool bv; return rc_atoms_bool_of(x, &bv);
}

static bool cc_is_intish(const T *x) {
    return cc_is_int(x) || cc_is_bool(x);
}

static bool cc_is_float(const T *x) {
    double fv; return rc_atoms_float_of(x, &fv);
}

static bool cc_is_str(const T *x) {
    const char *s; size_t n; return rc_bridge_str_of(x, &s, &n);
}

static bool cc_str_eq(const T *x, const char *lit) {
    const char *s = NULL; size_t n = 0;
    size_t l = strlen(lit);
    return rc_bridge_str_of(x, &s, &n) && n == l && memcmp(s, lit, l) == 0;
}

static bool cc_is_bytes(const T *x, const char **s_out, size_t *n_out) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(x, &h, &ar, &k) && h == cs_py_Bytes && ar == 1u) {
        if (s_out && n_out) return rc_bridge_str_of(k[0], s_out, n_out);
        return true;
    }
    return false;
}

static bool cc_is_tuple(const T *x, uint32_t *ar_out, T *const **k_out) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(x, &h, &ar, &k) && h == cs_py_tuple) {
        if (ar_out) *ar_out = ar;
        if (k_out) *k_out = k;
        return true;
    }
    return false;
}

static bool cc_flat_contains(const T *set, const T *x) {
    T *const *elems = NULL; uint32_t len = 0; T *head = NULL;
    if (!rc_bridge_flat_elems(set, &elems, &len, &head)) return false;
    if (head && rc_atoms_equal(head, x)) return true;
    for (uint32_t i = 0; i < len; i++)
        if (rc_atoms_equal(elems[i], x)) return true;
    return false;
}

static int cc_str_term_cmp(const void *pa, const void *pb) {
    const T *a = *(T *const *)pa, *b = *(T *const *)pb;
    const char *sa = "", *sb = "";
    size_t la = 0, lb = 0;
    rc_bridge_str_of(a, &sa, &la);
    rc_bridge_str_of(b, &sb, &lb);
    size_t m = la < lb ? la : lb;
    int c = m ? memcmp(sa, sb, m) : 0;
    if (c != 0) return c;
    return la < lb ? -1 : la > lb ? 1 : 0;
}

static T *cc_cat2(const char *a, size_t la, const char *b, size_t lb) {
    char *buf = (char *)malloc(la + lb + 1u);
    if (!buf) abort();
    if (la) memcpy(buf, a, la);
    if (lb) memcpy(buf + la, b, lb);
    buf[la + lb] = '\0';
    T *res = rc_bridge_mk_str(buf, la + lb);
    free(buf);
    return res;
}

static T *cc_cat3(const char *a, const char *b, size_t lb, const char *c) {
    size_t la = strlen(a), lc = strlen(c);
    char *buf = (char *)malloc(la + lb + lc + 1u);
    if (!buf) abort();
    memcpy(buf, a, la);
    if (lb) memcpy(buf + la, b, lb);
    memcpy(buf + la + lb, c, lc);
    buf[la + lb + lc] = '\0';
    T *res = rc_bridge_mk_str(buf, la + lb + lc);
    free(buf);
    return res;
}

/* Generalized UTF-8 decoder (handles lone surrogates too). */
static size_t cc_utf8_next(const char *s, size_t len, size_t i, uint32_t *cp) {
    uint8_t b0 = (uint8_t)s[i];
    if (b0 < 0x80u) { *cp = b0; return i + 1u; }
    if ((b0 & 0xE0u) == 0xC0u && i + 1u < len) {
        *cp = ((uint32_t)(b0 & 0x1Fu) << 6) | ((uint32_t)((uint8_t)s[i + 1u] & 0x3Fu));
        return i + 2u;
    }
    if ((b0 & 0xF0u) == 0xE0u && i + 2u < len) {
        *cp = ((uint32_t)(b0 & 0x0Fu) << 12) |
              ((uint32_t)((uint8_t)s[i + 1u] & 0x3Fu) << 6) |
              ((uint32_t)((uint8_t)s[i + 2u] & 0x3Fu));
        return i + 3u;
    }
    if ((b0 & 0xF8u) == 0xF0u && i + 3u < len) {
        *cp = ((uint32_t)(b0 & 0x07u) << 18) |
              ((uint32_t)((uint8_t)s[i + 1u] & 0x3Fu) << 12) |
              ((uint32_t)((uint8_t)s[i + 2u] & 0x3Fu) << 6) |
              ((uint32_t)((uint8_t)s[i + 3u] & 0x3Fu));
        return i + 4u;
    }
    *cp = b0;
    return i + 1u;
}

static size_t cc_utf8_cp_count(const char *s, size_t len) {
    size_t n = 0, i = 0;
    while (i < len) { uint32_t cp; i = cc_utf8_next(s, len, i, &cp); n++; }
    return n;
}

/* ── Shared AstHost / ScopeHost helpers ─────────────────────────────────── */

static T *cc_mangle(T *cls, T *name) {
    if (cc_is_none(cls)) return name;
    const char *cs = NULL, *ns = NULL;
    size_t cl = 0, nl = 0;
    if (!rc_bridge_str_of(cls, &cs, &cl) || !rc_bridge_str_of(name, &ns, &nl)) return name;
    if (nl < 2u || ns[0] != '_' || ns[1] != '_') return name;
    if (ns[nl - 2u] == '_' && ns[nl - 1u] == '_') return name;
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
    if (cc_is_none(mangled) || cc_flat_contains(mangled, name))
        return cc_mangle(cls, name);
    return name;
}

T *rc_ext_py_lookup_scope_110(T *syms, T *name) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = syms; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_st_fsym && ar == 3u &&
            rc_atoms_equal(k[0], name))
            return k[2];
    }
    return rc_bridge_mk_expr0(cs_py_None);
}

T *rc_ext_py_const_10(T *name) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(name, &h, &ar, &k) || ar != 0u) return NULL;
    if (h == cs_py_zero) return rc_bridge_mk_int(0);
    if (h == cs_py_one) return rc_bridge_mk_int(1);
    if (h == cs_py_three) return rc_bridge_mk_int(3);
    if (h == cs_py_minus_one) return rc_bridge_mk_int(-1);
    if (h == cs_py_repr) return rc_bridge_mk_int(114);
    if (h == cs_py_star) return rc_bridge_mk_str("*", 1u);
    return NULL;
}

T *rc_ext_py_add_110(T *a, T *b) {
    int64_t ia = 0, ib = 0;
    if (rc_atoms_int_of(a, (uint16_t)rc_bridge_c_int, &ia) &&
        rc_atoms_int_of(b, (uint16_t)rc_bridge_c_int, &ib)) {
        __int128 sum = (__int128)ia + (__int128)ib;
        if (sum >= INT64_MIN && sum <= INT64_MAX) return rc_bridge_mk_int((int64_t)sum);
    }
#if CETTA_BUILD_WITH_GMP
    mpz_t ma, mb;
    mpz_init(ma); mpz_init(mb);
    const uint8_t *ba; size_t na;
    if (rc_atoms_int_of(a, (uint16_t)rc_bridge_c_int, &ia)) mpz_set_si(ma, (long)ia);
    else if (rc_atoms_bigint_of(a, &ba, &na)) {
        char *s = (char *)malloc(na + 1u); memcpy(s, ba, na); s[na] = '\0';
        mpz_set_str(ma, s, 10); free(s);
    }
    if (rc_atoms_int_of(b, (uint16_t)rc_bridge_c_int, &ib)) mpz_set_si(mb, (long)ib);
    else if (rc_atoms_bigint_of(b, &ba, &na)) {
        char *s = (char *)malloc(na + 1u); memcpy(s, ba, na); s[na] = '\0';
        mpz_set_str(mb, s, 10); free(s);
    }
    mpz_add(ma, ma, mb);
    T *res;
    if (mpz_fits_slong_p(ma)) res = rc_bridge_mk_int((int64_t)mpz_get_si(ma));
    else { char *s = mpz_get_str(NULL, 10, ma); res = rc_bridge_mk_bigint_cstr(s); free(s); }
    mpz_clear(ma); mpz_clear(mb);
    return res;
#else
    CettaDecInt ma, mb;
    cetta_decint_init(&ma);
    cetta_decint_init(&mb);
    T *res = rc_bridge_decint_of(a, false, &ma) && rc_bridge_decint_of(b, false, &mb) &&
             cetta_decint_add(&ma, &ma, &mb)
        ? rc_bridge_mk_decint(&ma) : NULL;
    cetta_decint_free(&ma);
    cetta_decint_free(&mb);
    return res;
#endif
}

T *rc_ext_py_is_none_10(T *x) { return cc_pybool(cc_is_none(x)); }
T *rc_ext_py_truthy_10(T *x) { return cc_pybool(!cc_int_eq(x, 0)); }

static bool cc_ann_in_stmts(T *ss, bool cond);
static bool cc_ann_in_stmt(T *s, bool cond) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(s, &h, &ar, &k)) return false;
    if (h == cs_py_AnnAssign && ar == 8u) return cond;
    if ((h == cs_py_For || h == cs_py_AsyncFor) && ar == 9u)
        return cc_ann_in_stmts(k[2], true) || cc_ann_in_stmts(k[3], true);
    if ((h == cs_py_While || h == cs_py_If) && ar == 7u)
        return cc_ann_in_stmts(k[1], true) || cc_ann_in_stmts(k[2], true);
    if ((h == cs_py_With || h == cs_py_AsyncWith) && ar == 7u)
        return cc_ann_in_stmts(k[1], true);
    if ((h == cs_py_Try || h == cs_py_TryStar) && ar == 8u) {
        if (cc_ann_in_stmts(k[0], true)) return true;
        T *hd = NULL, *tl = NULL;
        for (T *cur = k[1]; cc_uncons(cur, &hd, &tl); cur = tl) {
            SymbolId hh; uint32_t har; T *const *hk;
            if (rc_bridge_is_expr(hd, &hh, &har, &hk) && hh == cs_py_ExceptHandler && har == 7u &&
                cc_ann_in_stmts(hk[2], true)) return true;
        }
        return cc_ann_in_stmts(k[2], true) || cc_ann_in_stmts(k[3], true);
    }
    if (h == cs_py_Match && ar == 6u) {
        T *hd = NULL, *tl = NULL;
        for (T *cur = k[1]; cc_uncons(cur, &hd, &tl); cur = tl) {
            SymbolId ch; uint32_t car; T *const *ck;
            if (rc_bridge_is_expr(hd, &ch, &car, &ck) && ch == cs_py_match_case && car == 3u &&
                cc_ann_in_stmts(ck[2], true)) return true;
        }
    }
    return false;
}
static bool cc_ann_in_stmts(T *ss, bool cond) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = ss; cc_uncons(cur, &hd, &tl); cur = tl)
        if (cc_ann_in_stmt(hd, cond)) return true;
    return false;
}
T *rc_ext_py_any_annotation_10(T *body) { return cc_pybool(cc_ann_in_stmts(body, true)); }

/* ── Core constants, names, slots ───────────────────────────────────────── */

T *rc_ext_py_core_value_10(T *v) {
    if (cc_is_head0(v, cs_py_True)) return rc_bridge_mk_bool(true);
    if (cc_is_head0(v, cs_py_False)) return rc_bridge_mk_bool(false);
    SymbolId sym;
    if (rc_bridge_sym_of(v, &sym) && sym == cs_inf)
        return rc_bridge_mk_float(INFINITY);
    return v;
}

T *rc_ext_py_core_none_0(void) { return rc_bridge_mk_expr0(cs_py_None); }

T *rc_ext_py_core_name_10(T *tag) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(tag, &h, &ar, &k) || ar != 0u) return NULL;
    if (h == cs_c_n_module) return rc_bridge_mk_cstr("<module>");
    if (h == cs_c_n_empty) return rc_bridge_mk_str("", 0u);
    if (h == cs_c_n_lambda) return rc_bridge_mk_cstr("<lambda>");
    if (h == cs_c_n_annotate) return rc_bridge_mk_cstr("__annotate__");
    if (h == cs_c_n_annotate_func) return rc_bridge_mk_cstr("__annotate_func__");
    if (h == cs_c_n_cond_annotations) return rc_bridge_mk_cstr("__conditional_annotations__");
    if (h == cs_c_n_dunder_module) return rc_bridge_mk_cstr("__module__");
    if (h == cs_c_n_dunder_name) return rc_bridge_mk_cstr("__name__");
    if (h == cs_c_n_dunder_qualname) return rc_bridge_mk_cstr("__qualname__");
    if (h == cs_c_n_dunder_firstlineno) return rc_bridge_mk_cstr("__firstlineno__");
    if (h == cs_c_n_dunder_doc) return rc_bridge_mk_cstr("__doc__");
    if (h == cs_c_n_dunder_annotations) return rc_bridge_mk_cstr("__annotations__");
    if (h == cs_c_n_genexpr) return rc_bridge_mk_cstr("<genexpr>");
    if (h == cs_c_n_dot0) return rc_bridge_mk_cstr(".0");
    if (h == cs_c_n_dunder_static_attributes) return rc_bridge_mk_cstr("__static_attributes__");
    if (h == cs_c_n_dunder_classcell) return rc_bridge_mk_cstr("__classcell__");
    if (h == cs_c_n_dot_defaults) return rc_bridge_mk_cstr(".defaults");
    if (h == cs_c_n_dot_kwdefaults) return rc_bridge_mk_cstr(".kwdefaults");
    if (h == cs_c_n_dot_type_params) return rc_bridge_mk_cstr(".type_params");
    if (h == cs_c_n_dunder_type_params) return rc_bridge_mk_cstr("__type_params__");
    if (h == cs_c_n_dot_generic_base) return rc_bridge_mk_cstr(".generic_base");
    if (h == cs_c_n_dunder_classdictcell) return rc_bridge_mk_cstr("__classdictcell__");

    if (h == cs_c_e_break) return rc_bridge_mk_cstr("'break' outside loop");
    if (h == cs_c_e_continue) return rc_bridge_mk_cstr("'continue' not properly in loop");
    if (h == cs_c_e_return) return rc_bridge_mk_cstr("'return' outside function");
    if (h == cs_c_e_starred_target) return rc_bridge_mk_cstr("starred assignment target must be in a list or tuple");
    if (h == cs_c_e_starred_here) return rc_bridge_mk_cstr("can't use starred expression here");
    if (h == cs_c_e_many_starred) return rc_bridge_mk_cstr("multiple starred expressions in assignment");
    if (h == cs_c_e_too_many_starred) return rc_bridge_mk_cstr("too many expressions in star-unpacking assignment");
    if (h == cs_c_e_yield) return rc_bridge_mk_cstr("'yield' outside function");
    if (h == cs_c_e_yield_from) return rc_bridge_mk_cstr("'yield from' outside function");
    if (h == cs_c_e_yield_from_async) return rc_bridge_mk_cstr("'yield from' inside async function");
    if (h == cs_c_e_await) return rc_bridge_mk_cstr("'await' outside function");
    if (h == cs_c_e_await_sync) return rc_bridge_mk_cstr("'await' outside async function");
    if (h == cs_c_e_async_for) return rc_bridge_mk_cstr("'async for' outside async function");
    if (h == cs_c_e_async_with) return rc_bridge_mk_cstr("'async with' outside async function");
    if (h == cs_c_e_return_async_gen) return rc_bridge_mk_cstr("'return' with value in async generator");
    if (h == cs_c_e_async_comp) return rc_bridge_mk_cstr("asynchronous comprehension outside of an asynchronous function");

    if (h == cs_c_t_false) return rc_bridge_mk_bool(false);
    if (h == cs_c_t_true) return rc_bridge_mk_bool(true);
    if (h == cs_c_t_type) return rc_bridge_mk_expr1(cs_py_type, rc_bridge_mk_sym_id(cs_type));
    if (h == cs_c_t_stop_async_iteration)
        return rc_bridge_mk_expr1(cs_py_type, rc_bridge_mk_sym_id(cs_StopAsyncIteration));
    return NULL;
}

static int64_t cc_slot_index(const T *slots, const T *name) {
    int64_t i = 0;
    T *hd = NULL, *tl = NULL;
    for (const T *cur = slots; cc_uncons(cur, &hd, &tl); cur = tl, i++)
        if (rc_atoms_equal(hd, name)) return i;
    return -1;
}

T *rc_ext_py_slot_110(T *slots, T *name) {
    int64_t i = cc_slot_index(slots, name);
    return i >= 0 ? rc_bridge_mk_int(i) : NULL;
}

T *rc_ext_py_slot_count_10(T *slots) {
    return rc_bridge_mk_int((int64_t)cc_lcount(slots));
}

/* ── Code layouts, child tables, comprehensions, classes ────────────────── */

static T *cc_arg_names_mangled(T *args, T *priv) {
    CcVec v = {0};
    T *hd = NULL, *tl = NULL;
    for (T *cur = args; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_arg && ar == 7u)
            cc_vec_push(&v, cc_mangle(priv, k[0]));
    }
    T *res = cc_vec_to_lcons(&v);
    free(v.items);
    return res;
}

static T *cc_opt_arg_mangled(T *a, T *priv) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(a, &h, &ar, &k) && h == cs_py_arg && ar == 7u)
        return cc_lcons(cc_mangle(priv, k[0]), cc_lnil());
    return cc_lnil();
}

static T *cc_sorted_names_of_scope(T *syms, SymbolId scope_sym, T *exclude) {
    CcVec v = {0};
    T *hd = NULL, *tl = NULL;
    for (T *cur = syms; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_st_fsym && ar == 3u &&
            cc_is_head0(k[2], scope_sym) && !cc_in_lcons(k[0], exclude))
            cc_vec_push(&v, k[0]);
    }
    if (v.len > 1u) qsort(v.items, v.len, sizeof(T *), cc_str_term_cmp);
    T *res = cc_vec_to_lcons(&v);
    free(v.items);
    return res;
}

static T *cc_slots_of(T *names, T *slots) {
    CcVec v = {0};
    T *hd = NULL, *tl = NULL;
    for (T *cur = names; cc_uncons(cur, &hd, &tl); cur = tl) {
        int64_t idx = cc_slot_index(slots, hd);
        if (idx >= 0) cc_vec_push(&v, rc_bridge_mk_int(idx));
    }
    T *res = cc_vec_to_lcons(&v);
    free(v.items);
    return res;
}

T *rc_ext_py_code_layout_1110(T *args, T *table, T *priv) {
    SymbolId ah, th; uint32_t aar, tar; T *const *ak, *const *tk;
    if (!rc_bridge_is_expr(args, &ah, &aar, &ak) || ah != cs_py_arguments || aar != 7u) return NULL;
    if (!rc_bridge_is_expr(table, &th, &tar, &tk) || th != cs_st_table || tar != 5u) return NULL;
    T *syms = tk[3];
    T *posonly = cc_arg_names_mangled(ak[0], priv);
    T *pos = cc_arg_names_mangled(ak[1], priv);
    T *kwonly = cc_arg_names_mangled(ak[3], priv);
    T *star = cc_opt_arg_mangled(ak[2], priv);
    T *dstar = cc_opt_arg_mangled(ak[5], priv);
    T *params = cc_lappend(posonly, cc_lappend(pos, cc_lappend(kwonly, cc_lappend(star, dstar))));
    T *locals = cc_sorted_names_of_scope(syms, cs_st_scope_local, params);
    T *cellnames = cc_sorted_names_of_scope(syms, cs_st_scope_cell, params);
    T *freenames = cc_sorted_names_of_scope(syms, cs_st_scope_free, cc_lnil());
    T *slots = cc_lappend(params, cc_lappend(locals, cc_lappend(cellnames, freenames)));

    T *spec_k[6] = {
        rc_bridge_mk_int((int64_t)cc_lcount(posonly)),
        rc_bridge_mk_int((int64_t)cc_lcount(pos)),
        rc_bridge_mk_int((int64_t)cc_lcount(kwonly)),
        cc_pybool(!cc_is_head0(star, cs_LNil)),
        cc_pybool(!cc_is_head0(dstar, cs_LNil)),
        slots
    };
    T *spec = rc_bridge_mk_expr_id(cs_c_args, 6u, spec_k);

    CcVec cells = {0};
    int64_t i = 0;
    T *hd = NULL, *tl = NULL;
    for (T *cur = slots; cc_uncons(cur, &hd, &tl); cur = tl, i++) {
        T *sc = rc_ext_py_lookup_scope_110(syms, hd);
        if (cc_is_head0(sc, cs_st_scope_cell)) cc_vec_push(&cells, rc_bridge_mk_int(i));
    }
    T *cells_l = cc_vec_to_lcons(&cells);
    free(cells.items);
    T *frees_l = cc_slots_of(freenames, slots);
    T *lk[5] = {slots, spec, cells_l, frees_l, freenames};
    return rc_bridge_mk_expr_id(cs_c_layout, 5u, lk);
}

T *rc_ext_py_qualname_110(T *prefix, T *name) {
    const char *ps = "", *ns = ""; size_t pl = 0, nl = 0;
    if (!rc_bridge_str_of(prefix, &ps, &pl) || !rc_bridge_str_of(name, &ns, &nl)) return NULL;
    return cc_cat2(ps, pl, ns, nl);
}

T *rc_ext_py_qualname_inner_10(T *qn) {
    const char *s = ""; size_t n = 0;
    if (!rc_bridge_str_of(qn, &s, &n)) return NULL;
    return cc_cat2(s, n, ".<locals>.", 10u);
}

T *rc_ext_py_class_inner_10(T *qn) {
    const char *s = ""; size_t n = 0;
    if (!rc_bridge_str_of(qn, &s, &n)) return NULL;
    return cc_cat2(s, n, ".", 1u);
}

T *rc_ext_py_child_table_1110(T *tabs, T *kind, T *pos) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = tabs; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_st_table && ar == 5u &&
            rc_atoms_equal(k[0], kind) && rc_atoms_equal(k[2], pos))
            return hd;
    }
    return NULL;
}

T *rc_ext_py_child_table_nth_11110(T *tabs, T *kind, T *pos, T *nth) {
    if (!cc_is_head0(nth, cs_c_first)) return NULL;
    return rc_ext_py_child_table_1110(tabs, kind, pos);
}

T *rc_ext_py_comp_table_110(T *tabs, T *pos) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = tabs; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_st_inlined && ar == 1u) {
            SymbolId th; uint32_t tar; T *const *tk;
            if (rc_bridge_is_expr(k[0], &th, &tar, &tk) && th == cs_st_table && tar == 5u &&
                rc_atoms_equal(tk[2], pos))
                return k[0];
        }
    }
    return NULL;
}

T *rc_ext_py_comp_names_11110(T *kind, T *syms, T *slots, T *n_term) {
    int64_t n = 0;
    rc_atoms_int_of(n_term, (uint16_t)rc_bridge_c_int, &n);
    T *param_tag = rc_bridge_mk_expr0(cs_st_param);
    T *local_tag = rc_bridge_mk_expr0(cs_st_local);
    T *nonlocal_tag = rc_bridge_mk_expr0(cs_st_nonlocal);
    bool is_class = cc_is_head0(kind, cs_c_class);

    CcVec pvec = {0}, ivec = {0};
    T *hd = NULL, *tl = NULL;
    for (T *cur = syms; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (!rc_bridge_is_expr(hd, &h, &ar, &k) || h != cs_st_fsym || ar != 3u) continue;
        T *name = k[0], *f = k[1], *s = k[2];
        if (cc_flat_contains(f, param_tag)) continue;
        bool comp_own = cc_flat_contains(f, local_tag) && !cc_flat_contains(f, nonlocal_tag) &&
                        (cc_is_head0(s, cs_st_scope_local) || cc_is_head0(s, cs_st_scope_cell));
        if (comp_own) {
            int64_t slot = n++;
            if (cc_is_head0(s, cs_st_scope_cell)) {
                T *sc = rc_bridge_mk_expr1(cs_c_renamed, rc_bridge_mk_expr1(cs_c_cell, rc_bridge_mk_int(slot)));
                cc_vec_push(&pvec, rc_bridge_mk_expr3(cs_st_fsym, name, f, sc));
                cc_vec_push(&ivec, rc_bridge_mk_expr2(cs_c_assign, rc_bridge_mk_expr1(cs_c_tmp, rc_bridge_mk_int(slot)),
                                                      rc_bridge_mk_expr0(cs_c_new_cell)));
            } else {
                T *sc = rc_bridge_mk_expr1(cs_c_renamed, rc_bridge_mk_expr1(cs_c_tmp, rc_bridge_mk_int(slot)));
                cc_vec_push(&pvec, rc_bridge_mk_expr3(cs_st_fsym, name, f, sc));
            }
        } else if (is_class) {
            T *sc;
            if (cc_is_head0(s, cs_st_scope_free)) {
                int64_t idx = cc_slot_index(slots, name);
                sc = rc_bridge_mk_expr1(cs_c_renamed, rc_bridge_mk_expr1(cs_c_cell, rc_bridge_mk_int(idx)));
            } else {
                sc = rc_bridge_mk_expr0(cs_st_scope_global_explicit);
            }
            cc_vec_push(&pvec, rc_bridge_mk_expr3(cs_st_fsym, name, f, sc));
        }
    }
    T *res = rc_bridge_mk_expr3(cs_c_comp_names, cc_vec_to_lcons(&pvec), cc_vec_to_lcons(&ivec), rc_bridge_mk_int(n));
    free(pvec.items); free(ivec.items);
    return res;
}

static bool cc_children_use(T *tabs, const char *name_cstr) {
    T *nm = rc_bridge_mk_cstr(name_cstr);
    T *hd = NULL, *tl = NULL;
    for (T *cur = tabs; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_st_table && ar == 5u) {
            T *sc = rc_ext_py_lookup_scope_110(k[3], nm);
            if (cc_is_head0(sc, cs_st_scope_free)) return true;
        }
    }
    return false;
}

static T *cc_cell_of(T *slots, const char *name_cstr) {
    int64_t idx = cc_slot_index(slots, rc_bridge_mk_cstr(name_cstr));
    return idx >= 0 ? rc_bridge_mk_expr1(cs_c_cell, rc_bridge_mk_int(idx)) : rc_bridge_mk_expr0(cs_c_no_cell);
}

T *rc_ext_py_class_layout_110(T *table, T *body) {
    SymbolId th; uint32_t tar; T *const *tk;
    if (!rc_bridge_is_expr(table, &th, &tar, &tk) || th != cs_st_table || tar != 5u) return NULL;
    T *syms = tk[3], *tabs = tk[4];
    bool u_cls = cc_children_use(tabs, "__class__");
    bool u_cd = cc_children_use(tabs, "__classdict__");
    bool u_cond = cc_ann_in_stmts(body, false) || cc_children_use(tabs, "__conditional_annotations__");

    T *cellnames = cc_lnil();
    if (u_cond) cellnames = cc_lcons(rc_bridge_mk_cstr("__conditional_annotations__"), cellnames);
    if (u_cd) cellnames = cc_lcons(rc_bridge_mk_cstr("__classdict__"), cellnames);
    if (u_cls) cellnames = cc_lcons(rc_bridge_mk_cstr("__class__"), cellnames);

    T *fc_tag = rc_bridge_mk_expr0(cs_st_free_class);
    CcVec fv = {0};
    T *hd = NULL, *tl = NULL;
    for (T *cur = syms; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_st_fsym && ar == 3u &&
            (cc_is_head0(k[2], cs_st_scope_free) || cc_flat_contains(k[1], fc_tag)))
            cc_vec_push(&fv, k[0]);
    }
    if (fv.len > 1u) qsort(fv.items, fv.len, sizeof(T *), cc_str_term_cmp);
    T *freenames = cc_vec_to_lcons(&fv);
    free(fv.items);
    T *slots = cc_lappend(cellnames, freenames);
    T *sk[6] = {rc_bridge_mk_int(0), rc_bridge_mk_int(0), rc_bridge_mk_int(0),
                cc_pybool(false), cc_pybool(false), slots};
    T *spec = rc_bridge_mk_expr_id(cs_c_args, 6u, sk);
    T *lk[5] = {slots, spec, cc_slots_of(cellnames, slots), cc_slots_of(freenames, slots), freenames};
    return rc_bridge_mk_expr_id(cs_c_layout, 5u, lk);
}

T *rc_ext_py_class_cells_110(T *t, T *body) {
    T *ly = rc_ext_py_class_layout_110(t, body);
    SymbolId h; uint32_t ar; T *const *k;
    if (!ly || !rc_bridge_is_expr(ly, &h, &ar, &k) || h != cs_c_layout || ar != 5u) return NULL;
    T *slots = k[0];
    return rc_bridge_mk_expr3(cs_c_class_cells,
        cc_cell_of(slots, "__class__"),
        cc_cell_of(slots, "__classdict__"),
        cc_cell_of(slots, "__conditional_annotations__"));
}

T *rc_ext_py_closure_scope_1110(T *kind, T *syms, T *nm) {
    if (cc_is_head0(kind, cs_c_class) &&
        (cc_str_eq(nm, "__class__") || cc_str_eq(nm, "__classdict__") ||
         cc_str_eq(nm, "__conditional_annotations__")))
        return rc_bridge_mk_expr0(cs_py_None);
    return rc_ext_py_lookup_scope_110(syms, nm);
}

T *rc_ext_py_classdict_slot_10(T *slots) {
    return cc_cell_of(slots, "__classdict__");
}

T *rc_ext_py_docstring_10(T *body) {
    T *hd = NULL, *tl = NULL;
    if (cc_uncons(body, &hd, &tl)) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_Expr && ar == 5u) {
            SymbolId ch; uint32_t car; T *const *ck;
            if (rc_bridge_is_expr(k[0], &ch, &car, &ck) && ch == cs_py_Constant && car == 6u &&
                cc_is_str(ck[0]))
                return rc_bridge_mk_expr2(cs_c_doc, ck[0], tl);
        }
    }
    return rc_bridge_mk_expr0(cs_c_no_doc);
}

T *rc_ext_py_first_line_110(T *ds, T *l) {
    T *hd = NULL, *tl = NULL;
    if (cc_uncons(ds, &hd, &tl)) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && ar >= 4u)
            return k[ar - 4u];
    }
    return l;
}

/* __static_attributes__ */
static void cc_self_stores(const T *term, int mode, CcVec *acc) {
    /* mode: 0 = own, 1 = inner, 2 = classbody */
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(term, &h, &ar, &k)) {
        /* Also traverse non-symbol-headed flat expressions if any */
        if (RC_IS_HEAP(term) && !(term->flags & RC_FLAG_BYTES) &&
            term->tag == (uint16_t)rc_bridge_c_expression) {
            for (uint32_t i = 0; i < term->n; i++) cc_self_stores(term->k[i], mode, acc);
        }
        return;
    }
    if (h == cs_py_FunctionDef || h == cs_py_AsyncFunctionDef ||
        h == cs_py_Lambda || h == cs_py_GeneratorExp) {
        if (mode == 2) return;
        for (uint32_t i = 0; i < ar; i++) cc_self_stores(k[i], 1, acc);
        return;
    }
    if (h == cs_py_ClassDef) {
        if (mode == 2) return;
        for (uint32_t i = 0; i < ar; i++) cc_self_stores(k[i], 2, acc);
        return;
    }
    if (h == cs_py_AugAssign && ar == 7u) {
        SymbolId th; uint32_t tar; T *const *tk;
        if (rc_bridge_is_expr(k[0], &th, &tar, &tk) && th == cs_py_Attribute && tar == 7u)
            cc_self_stores(tk[0], mode, acc);
        else
            cc_self_stores(k[0], mode, acc);
        cc_self_stores(k[2], mode, acc);
        return;
    }
    if (h == cs_py_Attribute && ar == 7u) {
        cc_self_stores(k[0], mode, acc);
        if (mode != 0 && cc_is_head0(k[2], cs_py_Store)) {
            SymbolId vh; uint32_t var; T *const *vk;
            if (rc_bridge_is_expr(k[0], &vh, &var, &vk) && vh == cs_py_Name && var == 6u &&
                cc_str_eq(vk[0], "self"))
                cc_vec_push(acc, k[1]);
        }
        return;
    }
    for (uint32_t i = 0; i < ar; i++) cc_self_stores(k[i], mode, acc);
}

T *rc_ext_py_static_attributes_10(T *body) {
    CcVec v = {0};
    cc_self_stores(body, 0, &v);
    if (v.len > 1u) qsort(v.items, v.len, sizeof(T *), cc_str_term_cmp);
    size_t w = 0;
    for (size_t i = 0; i < v.len; i++) {
        if (w == 0u || !rc_atoms_equal(v.items[w - 1u], v.items[i]))
            v.items[w++] = v.items[i];
    }
    T *res = rc_bridge_mk_expr_id(cs_py_tuple, (uint32_t)w, v.items);
    free(v.items);
    return res;
}

/* ── Call shape & starred ───────────────────────────────────────────────── */

T *rc_ext_py_is_starred_10(T *e) {
    SymbolId h; uint32_t ar; T *const *k;
    return cc_pybool(rc_bridge_is_expr(e, &h, &ar, &k) && h == cs_py_Starred);
}

T *rc_ext_py_call_shape_1110(T *f, T *args, T *kws) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = args; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_Starred)
            return rc_bridge_mk_expr0(cs_c_shape_ex);
    }
    for (T *cur = kws; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_keyword && ar == 6u && cc_is_none(k[0]))
            return rc_bridge_mk_expr0(cs_c_shape_ex);
    }
    SymbolId fh; uint32_t far; T *const *fk;
    if (rc_bridge_is_expr(f, &fh, &far, &fk) && fh == cs_py_Attribute)
        return rc_bridge_mk_expr0(cs_c_shape_method);
    return rc_bridge_mk_expr0(cs_c_shape_function);
}

/* ── Annotations (PEP 649 & deferred) ───────────────────────────────────── */

static void cc_collect_arg_anns(T *args, T *priv, CcVec *out) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = args; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_arg && ar == 7u && !cc_is_none(k[1]))
            cc_vec_push(out, rc_bridge_mk_expr2(cs_c_kwv, cc_mangle(priv, k[0]), k[1]));
    }
}

static void cc_collect_opt_arg_ann(T *a, T *priv, CcVec *out) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(a, &h, &ar, &k) && h == cs_py_arg && ar == 7u && !cc_is_none(k[1]))
        cc_vec_push(out, rc_bridge_mk_expr2(cs_c_kwv, cc_mangle(priv, k[0]), k[1]));
}

static void cc_fn_ann_pairs(T *args, T *rt, T *priv, CcVec *out) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(args, &h, &ar, &k) || h != cs_py_arguments || ar != 7u) return;
    cc_collect_arg_anns(k[0], priv, out);
    cc_collect_arg_anns(k[1], priv, out);
    cc_collect_opt_arg_ann(k[2], priv, out);
    cc_collect_arg_anns(k[3], priv, out);
    cc_collect_opt_arg_ann(k[5], priv, out);
    if (!cc_is_none(rt))
        cc_vec_push(out, rc_bridge_mk_expr2(cs_c_kwv, rc_bridge_mk_cstr("return"), rt));
}

T *rc_ext_py_fn_has_annotations_110(T *args, T *rt) {
    CcVec v = {0};
    cc_fn_ann_pairs(args, rt, rc_bridge_mk_expr0(cs_py_None), &v);
    bool has = v.len > 0u;
    free(v.items);
    return cc_pybool(has);
}

T *rc_ext_py_annotate_qualname_10(T *qn) {
    const char *s = ""; size_t n = 0;
    if (!rc_bridge_str_of(qn, &s, &n)) return NULL;
    return cc_cat2(s, n, ".__annotate__", 13u);
}

T *rc_ext_py_annotate_args_10(T *pos) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(pos, &h, &ar, &k) || h != cs_st_pos || ar != 2u) return NULL;
    T *l = k[0], *c = k[1];
    T *none = rc_bridge_mk_expr0(cs_py_None);
    T *ak[7] = {rc_bridge_mk_cstr(".format"), none, none, l, c, l, c};
    T *arg0 = rc_bridge_mk_expr_id(cs_py_arg, 7u, ak);
    T *nil = cc_lnil();
    T *pk[7] = {cc_lcons(arg0, nil), nil, none, nil, nil, none, nil};
    return rc_bridge_mk_expr_id(cs_py_arguments, 7u, pk);
}

T *rc_ext_py_annotate_prologue_10(T *pos) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(pos, &h, &ar, &k) || h != cs_st_pos || ar != 2u) return NULL;
    T *l = k[0], *c = k[1];
    T *none = rc_bridge_mk_expr0(cs_py_None);
    T *nil = cc_lnil();
    T *lhs = rc_bridge_mk_expr1(cs_c_pre, rc_bridge_mk_expr1(cs_c_local, rc_bridge_mk_int(0)));
    T *ops = cc_lcons(rc_bridge_mk_expr0(cs_py_Gt), nil);
    T *ck[6] = {rc_bridge_mk_int(2), none, l, c, l, c};
    T *rhs = cc_lcons(rc_bridge_mk_expr_id(cs_py_Constant, 6u, ck), nil);
    T *cmpk[7] = {lhs, ops, rhs, l, c, l, c};
    T *cmp = rc_bridge_mk_expr_id(cs_py_Compare, 7u, cmpk);
    T *exc = rc_bridge_mk_expr1(cs_c_common_expr, rc_bridge_mk_expr0(cs_c_cc_not_implemented_error));
    T *rk[6] = {exc, none, l, c, l, c};
    T *raise_s = rc_bridge_mk_expr_id(cs_py_Raise, 6u, rk);
    T *ifk[7] = {cmp, cc_lcons(raise_s, nil), nil, l, c, l, c};
    return cc_lcons(rc_bridge_mk_expr_id(cs_py_If, 7u, ifk), nil);
}

T *rc_ext_py_annotate_body_11110(T *args, T *rt, T *priv, T *pos) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(pos, &h, &ar, &k) || h != cs_st_pos || ar != 2u) return NULL;
    T *l = k[0], *c = k[1];
    T *none = rc_bridge_mk_expr0(cs_py_None);
    CcVec pairs = {0}, keys = {0}, vals = {0};
    cc_fn_ann_pairs(args, rt, priv, &pairs);
    for (size_t i = 0; i < pairs.len; i++) {
        SymbolId ph; uint32_t par; T *const *pk;
        if (rc_bridge_is_expr(pairs.items[i], &ph, &par, &pk) && ph == cs_c_kwv && par == 2u) {
            T *ck[6] = {pk[0], none, l, c, l, c};
            cc_vec_push(&keys, rc_bridge_mk_expr_id(cs_py_Constant, 6u, ck));
            cc_vec_push(&vals, pk[1]);
        }
    }
    T *dk[6] = {cc_vec_to_lcons(&keys), cc_vec_to_lcons(&vals), l, c, l, c};
    T *dict = rc_bridge_mk_expr_id(cs_py_Dict, 6u, dk);
    free(pairs.items); free(keys.items); free(vals.items);
    T *retk[5] = {dict, l, c, l, c};
    T *ret = rc_bridge_mk_expr_id(cs_py_Return, 5u, retk);
    return cc_lappend(rc_ext_py_annotate_prologue_10(pos), cc_lcons(ret, cc_lnil()));
}

T *rc_ext_py_annotation_table_110(T *tabs, T *pos) {
    T *ann = rc_bridge_mk_expr0(cs_st_annotation);
    T *found = rc_ext_py_child_table_1110(tabs, ann, pos);
    if (found) return found;
    T *tk[5] = {ann, rc_bridge_mk_cstr("__annotate__"), pos, cc_lnil(), cc_lnil()};
    return rc_bridge_mk_expr_id(cs_st_table, 5u, tk);
}

T *rc_ext_py_annotate_spec_10(T *spec) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(spec, &h, &ar, &k) || h != cs_c_args || ar != 6u) return spec;
    T *names = k[5];
    T *hd = NULL, *tl = NULL;
    if (cc_uncons(names, &hd, &tl) && cc_str_eq(hd, ".format"))
        names = cc_lcons(rc_bridge_mk_cstr("format"), tl);
    T *nk[6] = {k[0], k[1], k[2], k[3], k[4], names};
    return rc_bridge_mk_expr_id(cs_c_args, 6u, nk);
}

static void cc_ann_subscr_collect(T *e, CcVec *out) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(e, &h, &ar, &k)) {
        if (h == cs_py_Slice && ar == 7u) {
            if (!cc_is_none(k[0])) cc_vec_push(out, k[0]);
            if (!cc_is_none(k[1])) cc_vec_push(out, k[1]);
            if (!cc_is_none(k[2])) cc_vec_push(out, k[2]);
            return;
        }
        if (h == cs_py_Tuple && ar == 6u) {
            T *hd = NULL, *tl = NULL;
            for (T *cur = k[0]; cc_uncons(cur, &hd, &tl); cur = tl)
                cc_ann_subscr_collect(hd, out);
            return;
        }
    }
    cc_vec_push(out, e);
}

T *rc_ext_py_ann_subscript_parts_10(T *e) {
    CcVec v = {0};
    cc_ann_subscr_collect(e, &v);
    T *res = cc_vec_to_lcons(&v);
    free(v.items);
    return res;
}

/* Deferred annotations walk */
typedef enum { CC_FB_LOOP = 0, CC_FB_FINALLY = 1, CC_FB_OTHER = 2 } CcFbKind;
typedef struct CcFb { CcFbKind kind; T *body; struct CcFb *next; } CcFb;
typedef struct { T *kind; T *priv; CcVec entries; int64_t next_idx; } CcDwState;

static bool cc_future_marked(const T *s) {
    return cc_is_head0(s, cs_c_future) || cc_is_head0(s, cs_c_future_complex);
}

static T *cc_dw_stmts(T *ss, CcDwState *st, CcFb *stack, bool cond);

static void cc_dw_unwind(CcFb *stack, CcDwState *st) {
    for (CcFb *f = stack; f; f = f->next) {
        if (f->kind == CC_FB_LOOP) return;
        if (f->kind == CC_FB_FINALLY) (void)cc_dw_stmts(f->body, st, f->next, true);
    }
}

static T *cc_dw_handlers(T *hs, CcDwState *st, CcFb *stack) {
    T *hd = NULL, *tl = NULL;
    if (!cc_uncons(hs, &hd, &tl)) return hs;
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_ExceptHandler && ar == 7u) {
        T *b2 = cc_dw_stmts(k[2], st, stack, true);
        T *nk[7]; memcpy(nk, k, sizeof nk); nk[2] = b2;
        hd = rc_bridge_mk_expr_id(cs_py_ExceptHandler, 7u, nk);
    }
    return cc_lcons(hd, cc_dw_handlers(tl, st, stack));
}

static T *cc_dw_cases(T *cs, CcDwState *st, CcFb *stack) {
    T *hd = NULL, *tl = NULL;
    if (!cc_uncons(cs, &hd, &tl)) return cs;
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_match_case && ar == 3u) {
        T *b2 = cc_dw_stmts(k[2], st, stack, true);
        hd = rc_bridge_mk_expr3(cs_py_match_case, k[0], k[1], b2);
    }
    return cc_lcons(hd, cc_dw_cases(tl, st, stack));
}

static T *cc_dw_stmt(T *s, CcDwState *st, CcFb *stack, bool cond) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(s, &h, &ar, &k)) return s;
    if (h == cs_py_AnnAssign && ar == 8u) {
        if (cc_int_eq(k[3], 0) || cc_future_marked(k[3])) return s;
        SymbolId th; uint32_t tar; T *const *tk;
        T *tname = (rc_bridge_is_expr(k[0], &th, &tar, &tk) && tar >= 1u) ? tk[0] : k[0];
        T *key = cc_mangle(st->priv, tname);
        int64_t idx = (cc_is_head0(st->kind, cs_c_module) || cond) ? st->next_idx++ : -1;
        T *dk[7] = {key, k[1], rc_bridge_mk_int(idx), k[4], k[5], k[6], k[7]};
        cc_vec_push(&st->entries, rc_bridge_mk_expr_id(cs_c_dann, 7u, dk));
        T *nk[8]; memcpy(nk, k, sizeof nk);
        nk[3] = rc_bridge_mk_expr1(cs_c_simple, rc_bridge_mk_int(idx));
        return rc_bridge_mk_expr_id(cs_py_AnnAssign, 8u, nk);
    }
    if ((h == cs_py_For || h == cs_py_AsyncFor) && ar == 9u) {
        CcFb fl = {CC_FB_LOOP, NULL, stack};
        T *b2 = cc_dw_stmts(k[2], st, &fl, true);
        T *o2 = cc_dw_stmts(k[3], st, stack, true);
        T *nk[9]; memcpy(nk, k, sizeof nk); nk[2] = b2; nk[3] = o2;
        return rc_bridge_mk_expr_id(h, 9u, nk);
    }
    if (h == cs_py_While && ar == 7u) {
        CcFb fl = {CC_FB_LOOP, NULL, stack};
        T *b2 = cc_dw_stmts(k[1], st, &fl, true);
        T *o2 = cc_dw_stmts(k[2], st, stack, true);
        T *nk[7]; memcpy(nk, k, sizeof nk); nk[1] = b2; nk[2] = o2;
        return rc_bridge_mk_expr_id(h, 7u, nk);
    }
    if (h == cs_py_If && ar == 7u) {
        T *b2 = cc_dw_stmts(k[1], st, stack, true);
        T *o2 = cc_dw_stmts(k[2], st, stack, true);
        T *nk[7]; memcpy(nk, k, sizeof nk); nk[1] = b2; nk[2] = o2;
        return rc_bridge_mk_expr_id(h, 7u, nk);
    }
    if ((h == cs_py_With || h == cs_py_AsyncWith) && ar == 7u) {
        CcFb fo = {CC_FB_OTHER, NULL, stack};
        T *b2 = cc_dw_stmts(k[1], st, &fo, true);
        T *nk[7]; memcpy(nk, k, sizeof nk); nk[1] = b2;
        return rc_bridge_mk_expr_id(h, 7u, nk);
    }
    if (h == cs_py_Match && ar == 6u) {
        T *c2 = cc_dw_cases(k[1], st, stack);
        T *nk[6]; memcpy(nk, k, sizeof nk); nk[1] = c2;
        return rc_bridge_mk_expr_id(h, 6u, nk);
    }
    if ((h == cs_py_Try || h == cs_py_TryStar) && ar == 8u) {
        bool star = (h == cs_py_TryStar);
        bool has_fin = !cc_is_head0(k[3], cs_LNil);
        CcFb ff = {CC_FB_FINALLY, k[3], stack};
        CcFb *inner = has_fin ? &ff : stack;
        CcFb fo_body = {CC_FB_OTHER, NULL, inner};
        T *b2 = cc_dw_stmts(k[0], st, &fo_body, true);
        T *hs2, *o2;
        if (star) {
            CcFb fo_h = {CC_FB_OTHER, NULL, inner};
            hs2 = cc_dw_handlers(k[1], st, &fo_h);
            o2 = cc_dw_stmts(k[2], st, inner, true);
        } else {
            o2 = cc_dw_stmts(k[2], st, inner, true);
            CcFb fo_h = {CC_FB_OTHER, NULL, inner};
            hs2 = cc_dw_handlers(k[1], st, &fo_h);
        }
        T *f2 = k[3];
        if (has_fin) {
            f2 = cc_dw_stmts(k[3], st, stack, true);
            CcFb fo_exc = {CC_FB_OTHER, NULL, stack};
            (void)cc_dw_stmts(k[3], st, &fo_exc, true);
        }
        T *nk[8]; memcpy(nk, k, sizeof nk);
        nk[0] = b2; nk[1] = hs2; nk[2] = o2; nk[3] = f2;
        return rc_bridge_mk_expr_id(h, 8u, nk);
    }
    if (h == cs_py_Break || h == cs_py_Continue) {
        cc_dw_unwind(stack, st);
        return s;
    }
    return s;
}

static T *cc_dw_stmts(T *ss, CcDwState *st, CcFb *stack, bool cond) {
    T *hd = NULL, *tl = NULL;
    if (!cc_uncons(ss, &hd, &tl)) return ss;
    T *s2 = cc_dw_stmt(hd, st, stack, cond);
    T *r2 = cc_dw_stmts(tl, st, stack, cond);
    return cc_lcons(s2, r2);
}

T *rc_ext_py_deferred_1110(T *kind, T *body, T *priv) {
    CcDwState st = {kind, priv, {0}, 0};
    T *b2 = cc_dw_stmts(body, &st, NULL, false);
    T *es = cc_vec_to_lcons(&st.entries);
    free(st.entries.items);
    return rc_bridge_mk_expr2(cs_c_deferred, es, b2);
}

T *rc_ext_py_ann_register_10(T *s) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(s, &h, &ar, &k)) {
        if (h == cs_c_simple && ar == 1u)
            return cc_int_eq(k[0], -1) ? rc_bridge_mk_expr0(cs_c_no_register)
                                       : rc_bridge_mk_expr1(cs_c_register, k[0]);
        if (h == cs_c_future && ar == 0u)
            return rc_bridge_mk_expr0(cs_c_future_store);
    }
    return rc_bridge_mk_expr0(cs_c_no_register);
}

static T *cc_first_ann_stmts(T *ss);
static T *cc_first_ann_stmt(T *s) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(s, &h, &ar, &k)) return NULL;
    if (h == cs_py_AnnAssign && ar == 8u) return s;
    if ((h == cs_py_For || h == cs_py_AsyncFor) && ar == 9u) {
        T *r = cc_first_ann_stmts(k[2]); return r ? r : cc_first_ann_stmts(k[3]);
    }
    if ((h == cs_py_While || h == cs_py_If) && ar == 7u) {
        T *r = cc_first_ann_stmts(k[1]); return r ? r : cc_first_ann_stmts(k[2]);
    }
    if ((h == cs_py_With || h == cs_py_AsyncWith) && ar == 7u)
        return cc_first_ann_stmts(k[1]);
    if (h == cs_py_Match && ar == 6u) {
        T *hd = NULL, *tl = NULL;
        for (T *cur = k[1]; cc_uncons(cur, &hd, &tl); cur = tl) {
            SymbolId ch; uint32_t car; T *const *ck;
            if (rc_bridge_is_expr(hd, &ch, &car, &ck) && ch == cs_py_match_case && car == 3u) {
                T *r = cc_first_ann_stmts(ck[2]); if (r) return r;
            }
        }
        return NULL;
    }
    if ((h == cs_py_Try || h == cs_py_TryStar) && ar == 8u) {
        T *r = cc_first_ann_stmts(k[0]); if (r) return r;
        T *hd = NULL, *tl = NULL;
        for (T *cur = k[1]; cc_uncons(cur, &hd, &tl); cur = tl) {
            SymbolId hh; uint32_t har; T *const *hk;
            if (rc_bridge_is_expr(hd, &hh, &har, &hk) && hh == cs_py_ExceptHandler && har == 7u) {
                r = cc_first_ann_stmts(hk[2]); if (r) return r;
            }
        }
        r = cc_first_ann_stmts(k[2]); if (r) return r;
        return cc_first_ann_stmts(k[3]);
    }
    return NULL;
}
static T *cc_first_ann_stmts(T *ss) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = ss; cc_uncons(cur, &hd, &tl); cur = tl) {
        T *r = cc_first_ann_stmt(hd); if (r) return r;
    }
    return NULL;
}

T *rc_ext_py_start_pos_10(T *e) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(e, &h, &ar, &k) || ar < 4u) return NULL;
    return rc_bridge_mk_expr2(cs_st_pos, k[ar - 4u], k[ar - 3u]);
}

T *rc_ext_py_first_annotation_pos_10(T *body) {
    T *s = cc_first_ann_stmts(body);
    SymbolId h; uint32_t ar; T *const *k;
    if (!s || !rc_bridge_is_expr(s, &h, &ar, &k) || ar < 2u) return NULL;
    return rc_ext_py_start_pos_10(k[1]);
}

T *rc_ext_py_setup_annotations_10(T *body) {
    T *s = cc_first_ann_stmts(body);
    SymbolId h; uint32_t ar; T *const *k;
    if (s && rc_bridge_is_expr(s, &h, &ar, &k) && h == cs_py_AnnAssign && ar == 8u)
        return cc_pybool(cc_future_marked(k[3]));
    return cc_pybool(false);
}

T *rc_ext_py_deferred_layout_111110(T *kind, T *es, T *args, T *t, T *priv) {
    T *ly = rc_ext_py_code_layout_1110(args, t, priv);
    if (!ly || !cc_is_head0(kind, cs_c_class)) return ly;
    bool any_cond = false;
    T *hd = NULL, *tl = NULL;
    for (T *cur = es; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_c_dann && ar == 7u && !cc_int_eq(k[2], -1)) {
            any_cond = true; break;
        }
    }
    if (!any_cond) return ly;
    SymbolId lh; uint32_t lar; T *const *lk;
    if (!rc_bridge_is_expr(ly, &lh, &lar, &lk) || lh != cs_c_layout || lar != 5u) return ly;
    T *name = rc_bridge_mk_cstr("__conditional_annotations__");
    if (cc_in_lcons(name, lk[4])) return ly;
    int64_t nslots = (int64_t)cc_lcount(lk[0]);
    T *slots2 = cc_lappend(lk[0], cc_lcons(name, cc_lnil()));
    SymbolId sh; uint32_t sar; T *const *sk;
    if (!rc_bridge_is_expr(lk[1], &sh, &sar, &sk) || sh != cs_c_args || sar != 6u) return ly;
    T *nsk[6] = {sk[0], sk[1], sk[2], sk[3], sk[4], slots2};
    T *spec2 = rc_bridge_mk_expr_id(cs_c_args, 6u, nsk);
    T *frees2 = cc_lappend(lk[3], cc_lcons(rc_bridge_mk_int(nslots), cc_lnil()));
    T *fnames2 = cc_lappend(lk[4], cc_lcons(name, cc_lnil()));
    T *nlk[5] = {slots2, spec2, lk[2], frees2, fnames2};
    return rc_bridge_mk_expr_id(cs_c_layout, 5u, nlk);
}

T *rc_ext_py_deferred_cond_110(T *kind, T *slots) {
    if (cc_is_head0(kind, cs_c_class))
        return cc_cell_of(slots, "__conditional_annotations__");
    return rc_bridge_mk_expr1(cs_c_global, rc_bridge_mk_cstr("__conditional_annotations__"));
}

T *rc_ext_py_deferred_stmts_1110(T *es, T *dict, T *ca) {
    CcVec out = {0};
    T *none = rc_bridge_mk_expr0(cs_py_None);
    T *nil = cc_lnil();
    T *store_ctx = rc_bridge_mk_expr0(cs_py_Store);
    T *in_op = rc_bridge_mk_expr0(cs_py_In);
    T *hd = NULL, *tl = NULL;
    for (T *cur = es; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (!rc_bridge_is_expr(hd, &h, &ar, &k) || h != cs_c_dann || ar != 7u) continue;
        T *key = k[0], *ann = k[1], *idx = k[2], *l = k[3], *c = k[4], *el = k[5], *ec = k[6];
        T *ck[6] = {key, none, l, c, el, ec};
        T *subk[7] = {rc_bridge_mk_expr1(cs_c_pre, dict), rc_bridge_mk_expr_id(cs_py_Constant, 6u, ck), store_ctx, l, c, el, ec};
        T *asgk[7] = {cc_lcons(rc_bridge_mk_expr_id(cs_py_Subscript, 7u, subk), nil), ann, none, l, c, el, ec};
        T *store = rc_bridge_mk_expr_id(cs_py_Assign, 7u, asgk);
        if (cc_int_eq(idx, -1)) {
            cc_vec_push(&out, store);
        } else {
            T *ick[6] = {idx, none, l, c, el, ec};
            T *cmpk[7] = {rc_bridge_mk_expr_id(cs_py_Constant, 6u, ick), cc_lcons(in_op, nil),
                          cc_lcons(rc_bridge_mk_expr1(cs_c_pre, ca), nil), l, c, el, ec};
            T *ifk[7] = {rc_bridge_mk_expr_id(cs_py_Compare, 7u, cmpk), cc_lcons(store, nil), nil, l, c, el, ec};
            cc_vec_push(&out, rc_bridge_mk_expr_id(cs_py_If, 7u, ifk));
        }
    }
    T *res = cc_vec_to_lcons(&out);
    free(out.items);
    return res;
}

/* ── Generators, conversions, imports, spans, templates, type params ────── */

static bool cc_yields(const T *t) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(t, &h, &ar, &k)) {
        if (RC_IS_HEAP(t) && !(t->flags & RC_FLAG_BYTES) &&
            t->tag == (uint16_t)rc_bridge_c_expression) {
            for (uint32_t i = 0; i < t->n; i++) if (cc_yields(t->k[i])) return true;
        }
        return false;
    }
    if (h == cs_py_Yield || h == cs_py_YieldFrom) return true;
    if ((h == cs_py_FunctionDef || h == cs_py_AsyncFunctionDef) && ar == 11u)
        return cc_yields(k[1]) || cc_yields(k[3]) || cc_yields(k[4]);
    if (h == cs_py_Lambda && ar == 6u) return cc_yields(k[0]);
    if (h == cs_py_ClassDef && ar == 10u)
        return cc_yields(k[1]) || cc_yields(k[2]) || cc_yields(k[4]);
    if (h == cs_py_GeneratorExp && ar == 6u) {
        T *gh = NULL, *gt = NULL;
        if (cc_uncons(k[1], &gh, &gt)) {
            SymbolId ch; uint32_t car; T *const *ck;
            if (rc_bridge_is_expr(gh, &ch, &car, &ck) && ch == cs_py_comprehension && car == 4u)
                return cc_yields(ck[1]);
        }
        return false;
    }
    for (uint32_t i = 0; i < ar; i++) if (cc_yields(k[i])) return true;
    return false;
}

T *rc_ext_py_has_yield_10(T *body) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(body, &h, &ar, &k) && h == cs_c_genexp_body && ar == 5u)
        return cc_pybool(true);
    return cc_pybool(cc_yields(body));
}

T *rc_ext_py_genexp_args_11110(T *l, T *c, T *el, T *ec) {
    T *none = rc_bridge_mk_expr0(cs_py_None);
    T *nil = cc_lnil();
    T *ak[7] = {rc_bridge_mk_cstr(".0"), none, none, l, c, el, ec};
    T *arg0 = rc_bridge_mk_expr_id(cs_py_arg, 7u, ak);
    T *pk[7] = {nil, cc_lcons(arg0, nil), none, nil, nil, none, nil};
    return rc_bridge_mk_expr_id(cs_py_arguments, 7u, pk);
}

T *rc_ext_py_conversion_kind_10(T *n) {
    if (cc_int_eq(n, 115)) return rc_bridge_mk_expr0(cs_c_conv_str);
    if (cc_int_eq(n, 114)) return rc_bridge_mk_expr0(cs_c_conv_repr);
    if (cc_int_eq(n, 97)) return rc_bridge_mk_expr0(cs_c_conv_ascii);
    return rc_bridge_mk_expr0(cs_c_conv_none);
}

T *rc_ext_py_import_mode_10(T *lz) {
    if (cc_is_head0(lz, cs_c_imp_lazy)) return lz;
    if (cc_is_head0(lz, cs_c_imp_maybe)) return lz;
    return rc_bridge_mk_expr0(cs_c_imp_eager);
}

T *rc_ext_py_import_binding_110(T *name, T *asname) {
    const char *s = ""; size_t n = 0;
    if (!rc_bridge_str_of(name, &s, &n)) return NULL;
    const char *dot = (const char *)memchr(s, '.', n);
    if (cc_is_none(asname)) {
        T *top = dot ? rc_bridge_mk_str(s, (size_t)(dot - s)) : name;
        return rc_bridge_mk_expr1(cs_c_bind_top, top);
    }
    CcVec parts = {0};
    if (dot) {
        const char *p = dot + 1;
        const char *end = s + n;
        for (;;) {
            const char *nx = (const char *)memchr(p, '.', (size_t)(end - p));
            if (!nx) { cc_vec_push(&parts, rc_bridge_mk_str(p, (size_t)(end - p))); break; }
            cc_vec_push(&parts, rc_bridge_mk_str(p, (size_t)(nx - p)));
            p = nx + 1;
        }
    }
    T *res = rc_bridge_mk_expr2(cs_c_bind_as, cc_vec_to_lcons(&parts), asname);
    free(parts.items);
    return res;
}

T *rc_ext_py_import_module_name_10(T *mod) {
    return cc_is_none(mod) ? rc_bridge_mk_str("", 0u) : mod;
}

T *rc_ext_py_import_from_parts_10(T *aliases) {
    CcVec names = {0}, parts = {0};
    T *hd = NULL, *tl = NULL;
    for (T *cur = aliases; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_alias && ar == 6u) {
            cc_vec_push(&names, k[0]);
            if (cc_str_eq(k[0], "*"))
                cc_vec_push(&parts, rc_bridge_mk_expr0(cs_c_star));
            else
                cc_vec_push(&parts, rc_bridge_mk_expr2(cs_c_from, k[0], cc_is_none(k[1]) ? k[0] : k[1]));
        }
    }
    T *tup = rc_bridge_mk_expr_id(cs_py_tuple, (uint32_t)names.len, names.items);
    T *res = rc_bridge_mk_expr2(cs_c_from_parts, tup, cc_vec_to_lcons(&parts));
    free(names.items); free(parts.items);
    return res;
}

T *rc_ext_py_pos_line_10(T *pos) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(pos, &h, &ar, &k) && h == cs_st_pos && ar == 2u) return k[0];
    return NULL;
}

T *rc_ext_py_node_span_10(T *e) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(e, &h, &ar, &k) && ar >= 4u && cc_is_int(k[ar - 4u]))
        return rc_bridge_mk_expr4(cs_c_span, k[ar - 4u], k[ar - 3u], k[ar - 2u], k[ar - 1u]);
    return rc_bridge_mk_expr0(cs_c_no_span);
}

T *rc_ext_py_comp_elt_10(T *e) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(e, &h, &ar, &k) && h == cs_py_Starred && ar == 6u)
        return rc_bridge_mk_expr1(cs_c_star, k[0]);
    return rc_bridge_mk_expr1(cs_c_plain, e);
}

T *rc_ext_py_template_strings_10(T *vs) {
    CcVec out = {0};
    bool after_interp = true;
    T *hd = NULL, *tl = NULL;
    for (T *cur = vs; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_Constant && ar == 6u) {
            cc_vec_push(&out, rc_ext_py_core_value_10(k[0]));
            after_interp = false;
        } else {
            if (after_interp) cc_vec_push(&out, rc_bridge_mk_str("", 0u));
            after_interp = true;
        }
    }
    if (after_interp) cc_vec_push(&out, rc_bridge_mk_str("", 0u));
    T *res = rc_bridge_mk_expr_id(cs_py_tuple, (uint32_t)out.len, out.items);
    free(out.items);
    return res;
}

static bool cc_has_await(const T *x) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(x, &h, &ar, &k)) {
        if (RC_IS_HEAP(x) && !(x->flags & RC_FLAG_BYTES) &&
            x->tag == (uint16_t)rc_bridge_c_expression) {
            for (uint32_t i = 0; i < x->n; i++) if (cc_has_await(x->k[i])) return true;
        }
        return false;
    }
    if (h == cs_py_Await) return true;
    if (h == cs_py_Lambda || h == cs_py_GeneratorExp || h == cs_py_FunctionDef ||
        h == cs_py_AsyncFunctionDef || h == cs_py_ClassDef)
        return false;
    for (uint32_t i = 0; i < ar; i++) if (cc_has_await(k[i])) return true;
    return false;
}

T *rc_ext_py_comp_async_1110(T *gs, T *e, T *v) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = gs; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_comprehension && ar == 4u &&
            cc_int_eq(k[3], 1))
            return cc_pybool(true);
    }
    if (cc_has_await(e) || cc_has_await(v)) return cc_pybool(true);
    bool first = true;
    for (T *cur = gs; cc_uncons(cur, &hd, &tl); cur = tl, first = false) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_comprehension && ar == 4u) {
            if (!first && cc_has_await(k[1])) return cc_pybool(true);
            if (cc_has_await(k[2])) return cc_pybool(true);
        }
    }
    return cc_pybool(false);
}

T *rc_ext_py_bound_kind_10(T *b) {
    if (cc_is_none(b)) return rc_bridge_mk_expr0(cs_c_no_bound);
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(b, &h, &ar, &k) && h == cs_py_Tuple)
        return rc_bridge_mk_expr0(cs_c_constraints);
    return rc_bridge_mk_expr0(cs_c_bound);
}

T *rc_ext_py_generic_name_10(T *nm) {
    const char *s = ""; size_t n = 0;
    if (!rc_bridge_str_of(nm, &s, &n)) return NULL;
    return cc_cat3("<generic parameters of ", s, n, ">");
}

T *rc_ext_py_kw_default_names_110(T *ko, T *kd) {
    CcVec out = {0};
    T *kh = NULL, *kt = NULL, *dh = NULL, *dt = NULL;
    for (T *ck = ko, *cd = kd; cc_uncons(ck, &kh, &kt) && cc_uncons(cd, &dh, &dt); ck = kt, cd = dt) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(kh, &h, &ar, &k) && h == cs_py_arg && ar == 7u && !cc_is_none(dh))
            cc_vec_push(&out, k[0]);
    }
    T *res = cc_vec_to_lcons(&out);
    free(out.items);
    return res;
}

T *rc_ext_py_tp_arguments_10(T *args) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(args, &h, &ar, &k) || h != cs_py_arguments || ar != 7u) return NULL;
    T *none = rc_bridge_mk_expr0(cs_py_None);
    T *nil = cc_lnil();
    T *z = rc_bridge_mk_int(0);
    CcVec params = {0};
    if (!cc_is_head0(k[6], cs_LNil)) {
        T *ak[7] = {rc_bridge_mk_cstr(".defaults"), none, none, z, z, z, z};
        cc_vec_push(&params, rc_bridge_mk_expr_id(cs_py_arg, 7u, ak));
    }
    if (!cc_is_head0(rc_ext_py_kw_default_names_110(k[3], k[4]), cs_LNil)) {
        T *ak[7] = {rc_bridge_mk_cstr(".kwdefaults"), none, none, z, z, z, z};
        cc_vec_push(&params, rc_bridge_mk_expr_id(cs_py_arg, 7u, ak));
    }
    T *pk[7] = {nil, cc_vec_to_lcons(&params), none, nil, nil, none, nil};
    free(params.items);
    return rc_bridge_mk_expr_id(cs_py_arguments, 7u, pk);
}

T *rc_ext_py_count_indexes_10(T *l) {
    size_t n = cc_lcount(l);
    T *cur = cc_lnil();
    for (size_t i = n; i > 0u; i--) cur = cc_lcons(rc_bridge_mk_int((int64_t)(i - 1u)), cur);
    return cur;
}

T *rc_ext_py_star_default_10(T *d) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(d, &h, &ar, &k) && h == cs_py_Starred && ar == 6u)
        return rc_bridge_mk_expr1(cs_c_unpack_one, k[0]);
    return d;
}

T *rc_ext_py_tp_default_error_10(T *nm) {
    const char *s = ""; size_t n = 0;
    if (!rc_bridge_str_of(nm, &s, &n)) return NULL;
    return cc_cat3("non-default type parameter '", s, n, "' follows default type parameter");
}

/* ── Unpacking & match shapes ───────────────────────────────────────────── */

T *rc_ext_py_unpack_shape_10(T *es) {
    int64_t n = 0, first = -1, stars = 0;
    T *hd = NULL, *tl = NULL;
    for (T *cur = es; cc_uncons(cur, &hd, &tl); cur = tl, n++) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_Starred && ar == 6u) {
            if (first < 0) first = n;
            stars++;
        }
    }
    if (first < 0) return rc_bridge_mk_expr1(cs_c_exact, rc_bridge_mk_int(n));
    if (stars > 1) return rc_bridge_mk_expr0(cs_c_many_stars);
    if (first >= 256) return rc_bridge_mk_expr0(cs_c_too_many_stars);
    return rc_bridge_mk_expr2(cs_c_star, rc_bridge_mk_int(first), rc_bridge_mk_int(n - first - 1));
}

static bool cc_is_wildcard(const T *p) {
    SymbolId h; uint32_t ar; T *const *k;
    return rc_bridge_is_expr(p, &h, &ar, &k) && h == cs_py_MatchAs && ar == 6u &&
           cc_is_none(k[0]) && cc_is_none(k[1]);
}
static bool cc_is_star_wildcard(const T *p) {
    SymbolId h; uint32_t ar; T *const *k;
    return rc_bridge_is_expr(p, &h, &ar, &k) && h == cs_py_MatchStar && ar == 5u && cc_is_none(k[0]);
}

T *rc_ext_py_sequence_shape_10(T *ps) {
    CcVec items = {0};
    int64_t star = -1;
    bool all_wc = true;
    T *hd = NULL, *tl = NULL;
    for (T *cur = ps; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (star < 0 && rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_MatchStar && ar == 5u)
            star = (int64_t)items.len;
        if (!cc_is_wildcard(hd) && !cc_is_star_wildcard(hd)) all_wc = false;
        cc_vec_push(&items, hd);
    }
    int64_t size = (int64_t)items.len;
    T *lc;
    if (star < 0)
        lc = rc_bridge_mk_expr2(cs_c_len, rc_bridge_mk_expr0(cs_py_Eq), rc_bridge_mk_int(size));
    else if (size > 1)
        lc = rc_bridge_mk_expr2(cs_c_len, rc_bridge_mk_expr0(cs_py_GtE), rc_bridge_mk_int(size - 1));
    else
        lc = rc_bridge_mk_expr0(cs_c_len_any);

    T *extract;
    if (all_wc) {
        extract = rc_bridge_mk_expr0(cs_c_only_wildcards);
    } else if (star >= 0 && cc_is_star_wildcard(items.items[star])) {
        CcVec plan = {0};
        for (int64_t i = 0; i < size; i++) {
            if (i == star || cc_is_wildcard(items.items[i])) continue;
            if (i < star)
                cc_vec_push(&plan, rc_bridge_mk_expr2(cs_c_front, rc_bridge_mk_int(i), items.items[i]));
            else
                cc_vec_push(&plan, rc_bridge_mk_expr2(cs_c_back, rc_bridge_mk_int(size - i), items.items[i]));
        }
        extract = rc_bridge_mk_expr1(cs_c_subscripts, cc_vec_to_lcons(&plan));
        free(plan.items);
    } else {
        T *sh = (star < 0)
            ? rc_bridge_mk_expr1(cs_c_exact, rc_bridge_mk_int(size))
            : rc_bridge_mk_expr2(cs_c_star, rc_bridge_mk_int(star), rc_bridge_mk_int(size - star - 1));
        extract = rc_bridge_mk_expr2(cs_c_unpack_by, sh, ps);
    }
    free(items.items);
    return rc_bridge_mk_expr2(cs_c_seq_shape, lc, extract);
}

T *rc_ext_py_mapping_shape_110(T *ks, T *rest) {
    int64_t size = (int64_t)cc_lcount(ks);
    if (size == 0 && cc_is_none(rest)) return rc_bridge_mk_expr0(cs_c_map_empty);
    T *lc = size > 0
        ? rc_bridge_mk_expr2(cs_c_len, rc_bridge_mk_expr0(cs_py_GtE), rc_bridge_mk_int(size))
        : rc_bridge_mk_expr0(cs_c_len_any);
    return rc_bridge_mk_expr1(cs_c_map, lc);
}

T *rc_ext_py_class_names_10(T *ka) {
    CcVec v = {0};
    T *hd = NULL, *tl = NULL;
    for (T *cur = ka; cc_uncons(cur, &hd, &tl); cur = tl) cc_vec_push(&v, hd);
    T *res = rc_bridge_mk_expr_id(cs_py_tuple, (uint32_t)v.len, v.items);
    free(v.items);
    return res;
}

T *rc_ext_py_or_control_110(T *stores, T *n_term) {
    int64_t n = 0;
    rc_atoms_int_of(n_term, (uint16_t)rc_bridge_c_int, &n);
    CcVec ctl = {0};
    T *hd = NULL, *tl = NULL;
    for (T *cur = stores; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_c_store && ar == 2u) {
            cc_vec_push(&ctl, rc_bridge_mk_expr2(cs_c_store, k[0], rc_bridge_mk_expr1(cs_c_tmp, rc_bridge_mk_int(n++))));
        }
    }
    T *res = rc_bridge_mk_expr2(cs_c_control, cc_vec_to_lcons(&ctl), rc_bridge_mk_int(n));
    free(ctl.items);
    return res;
}

T *rc_ext_py_or_assigns_110(T *ctl, T *stores) {
    if (cc_lcount(ctl) != cc_lcount(stores)) {
        T *ek[5] = {rc_bridge_mk_cstr("alternative patterns bind different names"),
                    rc_bridge_mk_int(1), rc_bridge_mk_int(0), rc_bridge_mk_int(1), rc_bridge_mk_int(0)};
        return cc_lcons(rc_bridge_mk_expr_id(cs_c_syntax_error, 5u, ek), cc_lnil());
    }
    CcVec asg = {0};
    T *hd = NULL, *tl = NULL;
    for (T *cur = ctl; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (!rc_bridge_is_expr(hd, &h, &ar, &k) || h != cs_c_store || ar != 2u) continue;
        T *found = NULL;
        T *sh = NULL, *st = NULL;
        for (T *sc = stores; cc_uncons(sc, &sh, &st); sc = st) {
            SymbolId s_h; uint32_t s_ar; T *const *s_k;
            if (rc_bridge_is_expr(sh, &s_h, &s_ar, &s_k) && s_h == cs_c_store && s_ar == 2u &&
                rc_atoms_equal(s_k[0], k[0])) { found = s_k[1]; break; }
        }
        if (!found) {
            free(asg.items);
            T *ek[5] = {rc_bridge_mk_cstr("alternative patterns bind different names"),
                        rc_bridge_mk_int(1), rc_bridge_mk_int(0), rc_bridge_mk_int(1), rc_bridge_mk_int(0)};
            return cc_lcons(rc_bridge_mk_expr_id(cs_c_syntax_error, 5u, ek), cc_lnil());
        }
        cc_vec_push(&asg, rc_bridge_mk_expr2(cs_c_assign, k[1], rc_bridge_mk_expr1(cs_c_atom, found)));
    }
    T *res = cc_vec_to_lcons(&asg);
    free(asg.items);
    return res;
}

/* ── Constant folding (Python/ast_opt.c) & Python constant repr ─────────── */

#if CETTA_BUILD_WITH_GMP
static bool cc_to_mpz(const T *x, mpz_t out) {
    int64_t iv; bool bv; const uint8_t *bb; size_t bn;
    if (rc_atoms_int_of(x, (uint16_t)rc_bridge_c_int, &iv)) { mpz_set_si(out, (long)iv); return true; }
    if (rc_atoms_bool_of(x, &bv)) { mpz_set_si(out, bv ? 1L : 0L); return true; }
    if (rc_atoms_bigint_of(x, &bb, &bn)) {
        char *s = (char *)malloc(bn + 1u); if (!s) abort();
        memcpy(s, bb, bn); s[bn] = '\0';
        int ok = mpz_set_str(out, s, 10);
        free(s);
        return ok == 0;
    }
    return false;
}

static T *cc_from_mpz(const mpz_t z) {
    if (mpz_fits_slong_p(z)) return rc_bridge_mk_int((int64_t)mpz_get_si(z));
    char *s = mpz_get_str(NULL, 10, z);
    T *r = rc_bridge_mk_bigint_cstr(s);
    free(s);
    return r;
}

static size_t cc_mpz_bit_length(const mpz_t z) {
    if (mpz_sgn(z) == 0) return 0u;
    return mpz_sizeinbase(z, 2);
}
#else
/* Without GMP: exact integers of decimal_integer.h. */
static bool cc_to_decint(const T *x, CettaDecInt *out) {
    return rc_bridge_decint_of(x, true, out);
}

/* An integer term's bit length, and whether it fits a machine integer. */
static uint64_t cc_term_bit_length(const T *x) {
    CettaDecInt z;
    cetta_decint_init(&z);
    uint64_t bits = cc_to_decint(x, &z) ? cetta_decint_bit_length(&z) : 0u;
    cetta_decint_free(&z);
    return bits;
}

static int cc_term_sign(const T *x, int64_t *small, bool *fits) {
    CettaDecInt z;
    cetta_decint_init(&z);
    int sign = cc_to_decint(x, &z) ? cetta_decint_sign(&z) : 0;
    *fits = cetta_decint_fits_i64(&z, small);
    cetta_decint_free(&z);
    return sign;
}
#endif

static bool cc_as_double(const T *x, double *out) {
    if (rc_atoms_float_of(x, out)) return true;
    int64_t iv; bool bv;
    if (rc_atoms_bool_of(x, &bv)) { *out = bv ? 1.0 : 0.0; return true; }
    if (rc_atoms_int_of(x, (uint16_t)rc_bridge_c_int, &iv)) { *out = (double)iv; return true; }
    const uint8_t *bb; size_t bn;
    if (rc_atoms_bigint_of(x, &bb, &bn) && py_core_cur_arena) {
        const CettaFloatNative *fn = cetta_float_native("from-int");
        if (!fn) return false;
        char *s = (char *)malloc(bn + 1u); if (!s) abort();
        memcpy(s, bb, bn); s[bn] = '\0';
        Atom *ia = atom_bigint(py_core_cur_arena, s);
        free(s);
        CettaFloatRefusal ref = {0};
        Atom *r = fn->fn(py_core_cur_arena, &ia, &ref);
        if (r && r->kind == ATOM_GROUNDED && r->ground.gkind == GV_FLOAT) {
            *out = r->ground.fval;
            return true;
        }
    }
    return false;
}

static bool cc_float_odd(double x) { return fmod(fabs(x), 2.0) == 1.0; }

static bool cc_float_pow_pos(double a, double b, bool negate, double *out) {
    if (a == 1.0) { *out = negate ? -1.0 : 1.0; return true; }
    if (!py_core_cur_arena) return false;
    const CettaFloatNative *fn = cetta_float_native("pow");
    if (!fn) return false;
    Atom *args[2] = {atom_float(py_core_cur_arena, a), atom_float(py_core_cur_arena, b)};
    CettaFloatRefusal ref = {0};
    Atom *r = fn->fn(py_core_cur_arena, args, &ref);
    if (!r || r->kind != ATOM_EXPR || r->expr.len != 3u) return false;
    if (r->expr.elems[1]->kind != ATOM_GROUNDED || r->expr.elems[1]->ground.gkind != GV_FLOAT) return false;
    double v = r->expr.elems[1]->ground.fval;
    if (atom_is_symbol(r->expr.elems[2], "ok")) { *out = negate ? -v : v; return true; }
    if (atom_is_symbol(r->expr.elems[2], "range") && v == 0.0) { *out = negate ? -v : v; return true; }
    return false;
}

static T *cc_fold_float_op(SymbolId op, double a, double b) {
    if (op == cs_py_Add) return rc_bridge_mk_float(a + b);
    if (op == cs_py_Sub) return rc_bridge_mk_float(a - b);
    if (op == cs_py_Mult) return rc_bridge_mk_float(a * b);
    if (op == cs_py_Div) return (b == 0.0) ? NULL : rc_bridge_mk_float(a / b);
    if (op == cs_py_Mod) {
        if (b == 0.0) return NULL;
        double m = fmod(a, b);
        if (m == 0.0) return rc_bridge_mk_float(copysign(0.0, b));
        return rc_bridge_mk_float(((b < 0.0) == (m < 0.0)) ? m : (m + b));
    }
    if (op == cs_py_FloorDiv) {
        if (b == 0.0) return NULL;
        double m = fmod(a, b);
        double d0 = (a - m) / b;
        double d = (m == 0.0 || ((b < 0.0) == (m < 0.0))) ? d0 : (d0 - 1.0);
        if (d == 0.0) return rc_bridge_mk_float(copysign(0.0, a / b));
        double f = floor(d);
        return rc_bridge_mk_float((d - f > 0.5) ? (f + 1.0) : f);
    }
    if (op == cs_py_Pow) {
        if (b == 0.0) return rc_bridge_mk_float(1.0);
        if (isnan(a)) return rc_bridge_mk_float(a);
        if (isnan(b)) return rc_bridge_mk_float(a == 1.0 ? 1.0 : b);
        if (isinf(b)) {
            double m = fabs(a);
            if (m == 1.0) return rc_bridge_mk_float(1.0);
            return rc_bridge_mk_float(((b < 0.0) == (m < 1.0)) ? fabs(b) : 0.0);
        }
        if (isinf(a)) {
            if (b < 0.0) return rc_bridge_mk_float(cc_float_odd(b) ? copysign(0.0, a) : 0.0);
            return rc_bridge_mk_float(cc_float_odd(b) ? a : fabs(a));
        }
        if (a == 0.0) {
            if (b < 0.0) return NULL;
            return rc_bridge_mk_float(cc_float_odd(b) ? a : 0.0);
        }
        if (a < 0.0) {
            if (b == floor(b)) {
                double r;
                return cc_float_pow_pos(-a, b, cc_float_odd(b), &r) ? rc_bridge_mk_float(r) : NULL;
            }
            /* Negative base to fractional power: returns complex, leave unfolded or complex */
            double r;
            if (!cc_float_pow_pos(-a, b, false, &r)) return NULL;
            double ang = b * 3.14159265358979323846;
            return rc_bridge_mk_expr2(cs_py_Complex, rc_bridge_mk_float(r * cos(ang)), rc_bridge_mk_float(r * sin(ang)));
        }
        double r;
        return cc_float_pow_pos(a, b, false, &r) ? rc_bridge_mk_float(r) : NULL;
    }
    return NULL;
}

static int64_t cc_tuple_complexity(const T *x, int64_t limit) {
    uint32_t ar = 0; T *const *k = NULL;
    if (!cc_is_tuple(x, &ar, &k)) return limit;
    limit -= (int64_t)ar;
    for (uint32_t i = 0; i < ar && limit >= 0; i++)
        limit = cc_tuple_complexity(k[i], limit);
    return limit;
}

static bool cc_repeat_within(const T *n_term, const T *s) {
#if CETTA_BUILD_WITH_GMP
    mpz_t nz; mpz_init(nz);
    if (!cc_to_mpz(n_term, nz)) { mpz_clear(nz); return false; }
    int sgn = mpz_sgn(nz);
    int64_t n = mpz_fits_slong_p(nz) ? (int64_t)mpz_get_si(nz) : (sgn < 0 ? -1 : INT64_MAX);
    mpz_clear(nz);
#else
    CettaDecInt nz;
    cetta_decint_init(&nz);
    if (!cc_to_decint(n_term, &nz)) { cetta_decint_free(&nz); return false; }
    int64_t n = 0;
    if (!cetta_decint_fits_i64(&nz, &n))
        n = cetta_decint_sign(&nz) < 0 ? -1 : INT64_MAX;
    cetta_decint_free(&nz);
#endif
    uint32_t tar = 0; T *const *tk = NULL;
    if (cc_is_tuple(s, &tar, &tk)) {
        if (tar == 0u) return true;
        if (n < 0) return false;
        if (n == 0) return true;
        if (n > 256 || n * (int64_t)tar > 256) return false;
        return cc_tuple_complexity(s, 1024 / n) >= 0;
    }
    const char *str = NULL; size_t slen = 0;
    if (rc_bridge_str_of(s, &str, &slen) || cc_is_bytes(s, &str, &slen)) {
        size_t sz = cc_utf8_cp_count(str, slen);
        if (sz == 0u) return true;
        if (n < 0) return false;
        if (n == 0) return true;
        return n <= 4096 && (uint64_t)n * (uint64_t)sz <= 4096u;
    }
    return true;
}

static bool cc_fold_within(SymbolId op, const T *x, const T *y) {
    if (op == cs_py_Mod) {
        if (cc_is_str(x) || cc_is_bytes(x, NULL, NULL)) return false;
        return true;
    }
    if (op == cs_py_Mult) {
        if (cc_is_intish(x) && cc_is_intish(y)) {
#if CETTA_BUILD_WITH_GMP
            mpz_t a, b; mpz_init(a); mpz_init(b);
            cc_to_mpz(x, a); cc_to_mpz(y, b);
            bool ok = (mpz_sgn(a) == 0 || mpz_sgn(b) == 0 ||
                       cc_mpz_bit_length(a) + cc_mpz_bit_length(b) <= 128u);
            mpz_clear(a); mpz_clear(b);
            return ok;
#else
            uint64_t ba = cc_term_bit_length(x), bb = cc_term_bit_length(y);
            return ba == 0u || bb == 0u || ba + bb <= 128u;
#endif
        }
        if (cc_is_intish(x)) return cc_repeat_within(x, y);
        if (cc_is_intish(y)) return cc_repeat_within(y, x);
        return true;
    }
    if (op == cs_py_Pow) {
        if (cc_is_intish(x) && cc_is_intish(y)) {
#if CETTA_BUILD_WITH_GMP
            mpz_t a, w; mpz_init(a); mpz_init(w);
            cc_to_mpz(x, a); cc_to_mpz(y, w);
            bool ok;
            if (mpz_sgn(a) == 0 || mpz_sgn(w) <= 0) ok = true;
            else if (!mpz_fits_ulong_p(w)) ok = false;
            else {
                unsigned long wu = mpz_get_ui(w);
                ok = wu <= 128u && cc_mpz_bit_length(a) * wu <= 128u;
            }
            mpz_clear(a); mpz_clear(w);
            return ok;
#else
            int64_t a0, w0;
            bool afits, wfits;
            int asign = cc_term_sign(x, &a0, &afits);
            int wsign = cc_term_sign(y, &w0, &wfits);
            if (asign == 0 || wsign <= 0) return true;
            if (!wfits) return false;
            return w0 <= 128 && cc_term_bit_length(x) * (uint64_t)w0 <= 128u;
#endif
        }
        return true;
    }
    if (op == cs_py_LShift) {
        if (cc_is_intish(x) && cc_is_intish(y)) {
#if CETTA_BUILD_WITH_GMP
            mpz_t a, w; mpz_init(a); mpz_init(w);
            cc_to_mpz(x, a); cc_to_mpz(y, w);
            bool ok;
            if (mpz_sgn(a) == 0 || mpz_sgn(w) == 0) ok = true;
            else if (mpz_sgn(w) < 0 || !mpz_fits_ulong_p(w)) ok = false;
            else {
                unsigned long wu = mpz_get_ui(w);
                ok = wu <= 128u && cc_mpz_bit_length(a) + wu <= 128u;
            }
            mpz_clear(a); mpz_clear(w);
            return ok;
#else
            int64_t a0, w0;
            bool afits, wfits;
            int asign = cc_term_sign(x, &a0, &afits);
            int wsign = cc_term_sign(y, &w0, &wfits);
            if (asign == 0 || wsign == 0) return true;
            if (wsign < 0 || !wfits) return false;
            return w0 <= 128 && cc_term_bit_length(x) + (uint64_t)w0 <= 128u;
#endif
        }
        return true;
    }
    return true;
}

static bool cc_truthy_const(const T *x) {
    if (cc_is_none(x)) return false;
    bool bv; if (rc_atoms_bool_of(x, &bv)) return bv;
    int64_t iv; if (rc_atoms_int_of(x, (uint16_t)rc_bridge_c_int, &iv)) return iv != 0;
    const uint8_t *bb; size_t bn;
    if (rc_atoms_bigint_of(x, &bb, &bn)) return !(bn == 1u && bb[0] == '0');
    double fv; if (rc_atoms_float_of(x, &fv)) return fv != 0.0;
    const char *s; size_t sl;
    if (rc_bridge_str_of(x, &s, &sl)) return sl > 0u;
    if (cc_is_bytes(x, &s, &sl)) return sl > 0u;
    uint32_t ar; T *const *k;
    if (cc_is_tuple(x, &ar, &k)) return ar > 0u;
    return true;
}

static T *cc_fold_repeat_str(const char *s, size_t n, int64_t count, bool as_bytes) {
    if (count <= 0 || n == 0u) {
        T *empty = rc_bridge_mk_str("", 0u);
        return as_bytes ? rc_bridge_mk_expr1(cs_py_Bytes, empty) : empty;
    }
    size_t tot = n * (size_t)count;
    char *buf = (char *)malloc(tot + 1u);
    if (!buf) abort();
    for (int64_t i = 0; i < count; i++) memcpy(buf + (size_t)i * n, s, n);
    buf[tot] = '\0';
    T *st = rc_bridge_mk_str(buf, tot);
    free(buf);
    return as_bytes ? rc_bridge_mk_expr1(cs_py_Bytes, st) : st;
}

static T *cc_fold_repeat_tuple(uint32_t ar, T *const *k, int64_t count) {
    if (count <= 0 || ar == 0u) return rc_bridge_mk_expr_id(cs_py_tuple, 0u, NULL);
    uint32_t tot = ar * (uint32_t)count;
    T **buf = (T **)malloc((size_t)tot * sizeof(T *));
    if (!buf) abort();
    for (int64_t i = 0; i < count; i++) memcpy(buf + (size_t)i * ar, k, (size_t)ar * sizeof(T *));
    T *res = rc_bridge_mk_expr_id(cs_py_tuple, tot, buf);
    free(buf);
    return res;
}

static bool cc_small_int_of(const T *x, int64_t *out) {
    bool bv;
    if (rc_atoms_bool_of(x, &bv)) { *out = bv ? 1 : 0; return true; }
    if (rc_atoms_int_of(x, (uint16_t)rc_bridge_c_int, out)) return true;
    return false;
}

static T *cc_fold_binop(SymbolId op, T *x, T *y) {
    if (!cc_fold_within(op, x, y)) return NULL;
    /* Float branch */
    if ((cc_is_float(x) && (cc_is_intish(y) || cc_is_float(y))) ||
        (cc_is_float(y) && cc_is_intish(x))) {
        double a, b;
        if (!cc_as_double(x, &a) || !cc_as_double(y, &b)) return NULL;
        return cc_fold_float_op(op, a, b);
    }
    /* Int / Bool branch */
    if (cc_is_intish(x) && cc_is_intish(y)) {
        if (cc_is_bool(x) && cc_is_bool(y) &&
            (op == cs_py_BitAnd || op == cs_py_BitOr || op == cs_py_BitXor)) {
            bool bx = false, by = false;
            rc_atoms_bool_of(x, &bx); rc_atoms_bool_of(y, &by);
            if (op == cs_py_BitAnd) return rc_bridge_mk_bool(bx && by);
            if (op == cs_py_BitOr) return rc_bridge_mk_bool(bx || by);
            return rc_bridge_mk_bool(bx != by);
        }
        if (op == cs_py_MatMult) return NULL;
#if CETTA_BUILD_WITH_GMP
        mpz_t a, b, r; mpz_init(a); mpz_init(b); mpz_init(r);
        cc_to_mpz(x, a); cc_to_mpz(y, b);
        T *res = NULL;
        if (op == cs_py_Add) { mpz_add(r, a, b); res = cc_from_mpz(r); }
        else if (op == cs_py_Sub) { mpz_sub(r, a, b); res = cc_from_mpz(r); }
        else if (op == cs_py_Mult) { mpz_mul(r, a, b); res = cc_from_mpz(r); }
        else if (op == cs_py_FloorDiv) {
            if (mpz_sgn(b) != 0) { mpz_fdiv_q(r, a, b); res = cc_from_mpz(r); }
        } else if (op == cs_py_Mod) {
            if (mpz_sgn(b) != 0) { mpz_fdiv_r(r, a, b); res = cc_from_mpz(r); }
        } else if (op == cs_py_Div) {
            if (mpz_sgn(b) != 0 && py_core_cur_arena) {
                const CettaFloatNative *fn = cetta_float_native("from-ratio");
                if (fn) {
                    Atom *args[2] = {rc_bridge_to_atom(py_core_cur_arena, cc_from_mpz(a)),
                                     rc_bridge_to_atom(py_core_cur_arena, cc_from_mpz(b))};
                    CettaFloatRefusal ref = {0};
                    Atom *fa = fn->fn(py_core_cur_arena, args, &ref);
                    if (fa && fa->kind == ATOM_GROUNDED && fa->ground.gkind == GV_FLOAT)
                        res = rc_bridge_mk_float(fa->ground.fval);
                }
            }
        } else if (op == cs_py_Pow) {
            if (mpz_sgn(b) >= 0) {
                if (mpz_fits_ulong_p(b)) { mpz_pow_ui(r, a, mpz_get_ui(b)); res = cc_from_mpz(r); }
            } else {
                double da, db;
                if (cc_as_double(x, &da) && cc_as_double(y, &db))
                    res = cc_fold_float_op(cs_py_Pow, da, db);
            }
        } else if (op == cs_py_LShift) {
            if (mpz_sgn(b) >= 0 && mpz_fits_ulong_p(b)) { mpz_mul_2exp(r, a, mpz_get_ui(b)); res = cc_from_mpz(r); }
        } else if (op == cs_py_RShift) {
            if (mpz_sgn(b) >= 0) {
                if (mpz_fits_ulong_p(b)) { mpz_fdiv_q_2exp(r, a, mpz_get_ui(b)); res = cc_from_mpz(r); }
                else res = rc_bridge_mk_int(mpz_sgn(a) < 0 ? -1 : 0);
            }
        } else if (op == cs_py_BitAnd) { mpz_and(r, a, b); res = cc_from_mpz(r); }
        else if (op == cs_py_BitOr) { mpz_ior(r, a, b); res = cc_from_mpz(r); }
        else if (op == cs_py_BitXor) { mpz_xor(r, a, b); res = cc_from_mpz(r); }
        mpz_clear(a); mpz_clear(b); mpz_clear(r);
        return res;
#else
        CettaDecInt a, b, r;
        cetta_decint_init(&a);
        cetta_decint_init(&b);
        cetta_decint_init(&r);
        (void)cc_to_decint(x, &a);
        (void)cc_to_decint(y, &b);
        T *res = NULL;
        int64_t bs = 0;
        bool bfits = cetta_decint_fits_i64(&b, &bs);
        int bsign = cetta_decint_sign(&b);
        if (op == cs_py_Add) { if (cetta_decint_add(&r, &a, &b)) res = rc_bridge_mk_decint(&r); }
        else if (op == cs_py_Sub) { if (cetta_decint_sub(&r, &a, &b)) res = rc_bridge_mk_decint(&r); }
        else if (op == cs_py_Mult) { if (cetta_decint_mul(&r, &a, &b)) res = rc_bridge_mk_decint(&r); }
        else if (op == cs_py_FloorDiv) {
            if (bsign != 0 && cetta_decint_fdivmod(&r, NULL, &a, &b)) res = rc_bridge_mk_decint(&r);
        } else if (op == cs_py_Mod) {
            if (bsign != 0 && cetta_decint_fdivmod(NULL, &r, &a, &b)) res = rc_bridge_mk_decint(&r);
        } else if (op == cs_py_Div) {
            if (bsign != 0 && py_core_cur_arena) {
                const CettaFloatNative *fn = cetta_float_native("from-ratio");
                if (fn) {
                    Atom *args[2] = {rc_bridge_to_atom(py_core_cur_arena, rc_bridge_mk_decint(&a)),
                                     rc_bridge_to_atom(py_core_cur_arena, rc_bridge_mk_decint(&b))};
                    CettaFloatRefusal ref = {0};
                    Atom *fa = fn->fn(py_core_cur_arena, args, &ref);
                    if (fa && fa->kind == ATOM_GROUNDED && fa->ground.gkind == GV_FLOAT)
                        res = rc_bridge_mk_float(fa->ground.fval);
                }
            }
        } else if (op == cs_py_Pow) {
            if (bsign >= 0) {
                if (bfits && cetta_decint_pow(&r, &a, (uint64_t)bs)) res = rc_bridge_mk_decint(&r);
            } else {
                double da, db;
                if (cc_as_double(x, &da) && cc_as_double(y, &db))
                    res = cc_fold_float_op(cs_py_Pow, da, db);
            }
        } else if (op == cs_py_LShift) {
            if (bsign >= 0 && bfits && cetta_decint_mul_2exp(&r, &a, (uint64_t)bs))
                res = rc_bridge_mk_decint(&r);
        } else if (op == cs_py_RShift) {
            if (bsign >= 0) {
                if (bfits) { if (cetta_decint_fdiv_2exp(&r, &a, (uint64_t)bs)) res = rc_bridge_mk_decint(&r); }
                else res = rc_bridge_mk_int(cetta_decint_sign(&a) < 0 ? -1 : 0);
            }
        } else if (op == cs_py_BitAnd) { if (cetta_decint_bitwise(&r, CETTA_DECINT_AND, &a, &b)) res = rc_bridge_mk_decint(&r); }
        else if (op == cs_py_BitOr) { if (cetta_decint_bitwise(&r, CETTA_DECINT_OR, &a, &b)) res = rc_bridge_mk_decint(&r); }
        else if (op == cs_py_BitXor) { if (cetta_decint_bitwise(&r, CETTA_DECINT_XOR, &a, &b)) res = rc_bridge_mk_decint(&r); }
        cetta_decint_free(&a);
        cetta_decint_free(&b);
        cetta_decint_free(&r);
        return res;
#endif
    }
    /* Str / Bytes / Tuple concat & repeat */
    const char *sx, *sy; size_t lx, ly;
    if (rc_bridge_str_of(x, &sx, &lx)) {
        if (op == cs_py_Add && rc_bridge_str_of(y, &sy, &ly)) return cc_cat2(sx, lx, sy, ly);
        int64_t n;
        if (op == cs_py_Mult && cc_small_int_of(y, &n)) return cc_fold_repeat_str(sx, lx, n, false);
        return NULL;
    }
    if (cc_is_bytes(x, &sx, &lx)) {
        if (op == cs_py_Add && cc_is_bytes(y, &sy, &ly))
            return rc_bridge_mk_expr1(cs_py_Bytes, cc_cat2(sx, lx, sy, ly));
        int64_t n;
        if (op == cs_py_Mult && cc_small_int_of(y, &n)) return cc_fold_repeat_str(sx, lx, n, true);
        return NULL;
    }
    uint32_t ax, ay; T *const *kx, *const *ky;
    if (cc_is_tuple(x, &ax, &kx)) {
        if (op == cs_py_Add && cc_is_tuple(y, &ay, &ky)) {
            uint32_t tot = ax + ay;
            T **buf = tot ? (T **)malloc((size_t)tot * sizeof(T *)) : NULL;
            if (ax && kx && buf) memcpy(buf, kx, (size_t)ax * sizeof(T *));
            if (ay && ky && buf) memcpy(buf + ax, ky, (size_t)ay * sizeof(T *));
            T *res = rc_bridge_mk_expr_id(cs_py_tuple, tot, buf);
            free(buf);
            return res;
        }
        int64_t n;
        if (op == cs_py_Mult && cc_small_int_of(y, &n)) return cc_fold_repeat_tuple(ax, kx, n);
        return NULL;
    }
    int64_t n;
    if (op == cs_py_Mult && cc_small_int_of(x, &n)) {
        if (rc_bridge_str_of(y, &sy, &ly)) return cc_fold_repeat_str(sy, ly, n, false);
        if (cc_is_bytes(y, &sy, &ly)) return cc_fold_repeat_str(sy, ly, n, true);
        if (cc_is_tuple(y, &ay, &ky)) return cc_fold_repeat_tuple(ay, ky, n);
    }
    return NULL;
}

static T *cc_fold_unary(SymbolId op, T *x) {
    if (op == cs_py_Not) return rc_bridge_mk_bool(!cc_truthy_const(x));
    if (op == cs_py_UAdd) {
        if (cc_is_float(x)) return x;
        if (cc_is_int(x)) return x;
        bool bv; if (rc_atoms_bool_of(x, &bv)) return rc_bridge_mk_int(bv ? 1 : 0);
        return NULL;
    }
    if (op == cs_py_USub) {
        double fv; if (rc_atoms_float_of(x, &fv)) return rc_bridge_mk_float(-fv);
        if (cc_is_intish(x)) {
#if CETTA_BUILD_WITH_GMP
            mpz_t z; mpz_init(z); cc_to_mpz(x, z); mpz_neg(z, z);
            T *r = cc_from_mpz(z); mpz_clear(z); return r;
#else
            CettaDecInt z;
            cetta_decint_init(&z);
            T *r = cc_to_decint(x, &z) && cetta_decint_neg(&z, &z) ? rc_bridge_mk_decint(&z) : NULL;
            cetta_decint_free(&z);
            return r;
#endif
        }
        return NULL;
    }
    if (op == cs_py_Invert) {
        /* ~bool returns (m:warn ...) in host_runtime, so it does NOT fold! */
        if (cc_is_bool(x)) return NULL;
        if (cc_is_int(x)) {
#if CETTA_BUILD_WITH_GMP
            mpz_t z; mpz_init(z); cc_to_mpz(x, z); mpz_com(z, z);
            T *r = cc_from_mpz(z); mpz_clear(z); return r;
#else
            /* ~x is minus x minus one. */
            CettaDecInt z, one;
            cetta_decint_init(&z);
            cetta_decint_init(&one);
            T *r = cc_to_decint(x, &z) && cetta_decint_set_i64(&one, 1) &&
                   cetta_decint_neg(&z, &z) && cetta_decint_sub(&z, &z, &one)
                ? rc_bridge_mk_decint(&z) : NULL;
            cetta_decint_free(&z);
            cetta_decint_free(&one);
            return r;
#endif
        }
        return NULL;
    }
    return NULL;
}

static T *cc_fold_subscript(T *x, T *i_term) {
    int64_t idx;
    if (!cc_small_int_of(i_term, &idx)) return NULL;
    uint32_t ar; T *const *k;
    if (cc_is_tuple(x, &ar, &k)) {
        if (idx < 0) idx += (int64_t)ar;
        if (idx < 0 || idx >= (int64_t)ar) return NULL;
        return k[idx];
    }
    const char *s; size_t sl;
    if (rc_bridge_str_of(x, &s, &sl)) {
        size_t n = cc_utf8_cp_count(s, sl);
        if (idx < 0) idx += (int64_t)n;
        if (idx < 0 || (size_t)idx >= n) return NULL;
        size_t pos = 0;
        for (int64_t j = 0; j < idx; j++) { uint32_t cp; pos = cc_utf8_next(s, sl, pos, &cp); }
        uint32_t cp; size_t end = cc_utf8_next(s, sl, pos, &cp);
        return rc_bridge_mk_str(s + pos, end - pos);
    }
    if (cc_is_bytes(x, &s, &sl)) {
        size_t n = cc_utf8_cp_count(s, sl);
        if (idx < 0) idx += (int64_t)n;
        if (idx < 0 || (size_t)idx >= n) return NULL;
        size_t pos = 0; uint32_t cp = 0;
        for (int64_t j = 0; j <= idx; j++) pos = cc_utf8_next(s, sl, pos, &cp);
        return rc_bridge_mk_int((int64_t)cp);
    }
    return NULL;
}

static T *cc_folded(T *e) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(e, &h, &ar, &k)) return NULL;
    if (h == cs_py_Constant && ar == 6u) return rc_ext_py_core_value_10(k[0]);
    if (h == cs_py_Name && ar == 6u && cc_str_eq(k[0], "__debug__") && cc_is_head0(k[1], cs_py_Load))
        return rc_bridge_mk_bool(true);
    if (h == cs_py_UnaryOp && ar == 6u) {
        T *a = cc_folded(k[1]);
        if (!a) return NULL;
        SymbolId oh; uint32_t oar; T *const *ok;
        if (!rc_bridge_is_expr(k[0], &oh, &oar, &ok)) return NULL;
        return cc_fold_unary(oh, a);
    }
    if (h == cs_py_BinOp && ar == 7u) {
        T *x = cc_folded(k[0]), *y = cc_folded(k[2]);
        if (!x || !y) return NULL;
        SymbolId oh; uint32_t oar; T *const *ok;
        if (!rc_bridge_is_expr(k[1], &oh, &oar, &ok)) return NULL;
        return cc_fold_binop(oh, x, y);
    }
    if (h == cs_py_Tuple && ar == 6u && cc_is_head0(k[1], cs_py_Load)) {
        CcVec vs = {0};
        T *hd = NULL, *tl = NULL;
        for (T *cur = k[0]; cc_uncons(cur, &hd, &tl); cur = tl) {
            T *fv = cc_folded(hd);
            if (!fv) { free(vs.items); return NULL; }
            cc_vec_push(&vs, fv);
        }
        T *res = rc_bridge_mk_expr_id(cs_py_tuple, (uint32_t)vs.len, vs.items);
        free(vs.items);
        return res;
    }
    if (h == cs_py_Subscript && ar == 7u && cc_is_head0(k[2], cs_py_Load)) {
        T *x = cc_folded(k[0]), *i = cc_folded(k[1]);
        if (!x || !i) return NULL;
        return cc_fold_subscript(x, i);
    }
    return NULL;
}

static bool cc_folded_all(T *es, T **out_lcons) {
    CcVec vs = {0};
    T *hd = NULL, *tl = NULL;
    for (T *cur = es; cc_uncons(cur, &hd, &tl); cur = tl) {
        T *fv = cc_folded(hd);
        if (!fv) { free(vs.items); return false; }
        cc_vec_push(&vs, fv);
    }
    *out_lcons = cc_vec_to_lcons(&vs);
    free(vs.items);
    return true;
}

T *rc_ext_py_set_display_10(T *es) {
    size_t n = cc_lcount(es);
    if (n > 2u && n <= 30u) {
        T *vs = NULL;
        if (cc_folded_all(es, &vs)) return rc_bridge_mk_expr1(cs_c_constants, vs);
    }
    return rc_bridge_mk_expr0(cs_c_display);
}

static T *cc_folded_set_operand(T *e) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(e, &h, &ar, &k) && h == cs_py_Set && ar == 5u && cc_lcount(k[0]) <= 30u) {
        T *vs = NULL;
        if (cc_folded_all(k[0], &vs)) return rc_bridge_mk_expr1(cs_c_folded_set, vs);
    }
    return e;
}

T *rc_ext_py_iter_operand_110(T *async_f, T *e) {
    return cc_is_head0(async_f, cs_py_False) ? cc_folded_set_operand(e) : e;
}

T *rc_ext_py_contains_operand_110(T *o, T *e) {
    if (cc_is_head0(o, cs_py_In) || cc_is_head0(o, cs_py_NotIn))
        return cc_folded_set_operand(e);
    return e;
}

/* ── Constant repr & float/str/bytes repr (for unparse & pattern errors) ── */

static void cc_append_float_repr(CcBuf *b, double x) {
    if (py_core_cur_arena) {
        const CettaFloatNative *fn = cetta_float_native("digits");
        if (fn) {
            Atom *fa = atom_float(py_core_cur_arena, x);
            CettaFloatRefusal ref = {0};
            Atom *r = fn->fn(py_core_cur_arena, &fa, &ref);
            if (r && r->kind == ATOM_EXPR && r->expr.len >= 2u) {
                if (atom_is_symbol(r->expr.elems[0], "FloatSpecial") &&
                    r->expr.elems[1]->kind == ATOM_GROUNDED && r->expr.elems[1]->ground.gkind == GV_STRING) {
                    cc_buf_put(b, r->expr.elems[1]->ground.sval, r->expr.elems[1]->ground.slen);
                    return;
                }
                if (atom_is_symbol(r->expr.elems[0], "FloatDigits") && r->expr.len == 4u &&
                    r->expr.elems[1]->kind == ATOM_GROUNDED && r->expr.elems[1]->ground.gkind == GV_STRING &&
                    r->expr.elems[2]->kind == ATOM_GROUNDED && r->expr.elems[2]->ground.gkind == GV_STRING &&
                    r->expr.elems[3]->kind == ATOM_GROUNDED && r->expr.elems[3]->ground.gkind == GV_INT) {
                    cc_buf_put(b, r->expr.elems[1]->ground.sval, r->expr.elems[1]->ground.slen);
                    const char *ds = r->expr.elems[2]->ground.sval;
                    size_t n = r->expr.elems[2]->ground.slen;
                    int64_t decpt = r->expr.elems[3]->ground.ival;
                    if (decpt <= -4 || decpt > 16) {
                        if (n == 1u) cc_buf_put(b, ds, 1u);
                        else { cc_buf_putc(b, ds[0]); cc_buf_putc(b, '.'); cc_buf_put(b, ds + 1, n - 1u); }
                        char ebuf[32];
                        int64_t e = decpt - 1;
                        int64_t ae = e < 0 ? -e : e;
                        snprintf(ebuf, sizeof ebuf, "e%c%02lld", e < 0 ? '-' : '+', (long long)ae);
                        cc_buf_puts(b, ebuf);
                    } else if (decpt <= 0) {
                        cc_buf_puts(b, "0.");
                        for (int64_t i = 0; i < -decpt; i++) cc_buf_putc(b, '0');
                        cc_buf_put(b, ds, n);
                    } else if ((size_t)decpt >= n) {
                        cc_buf_put(b, ds, n);
                        for (size_t i = n; i < (size_t)decpt; i++) cc_buf_putc(b, '0');
                        cc_buf_puts(b, ".0");
                    } else {
                        cc_buf_put(b, ds, (size_t)decpt);
                        cc_buf_putc(b, '.');
                        cc_buf_put(b, ds + decpt, n - (size_t)decpt);
                    }
                    return;
                }
            }
        }
    }
    char tmp[64];
    snprintf(tmp, sizeof tmp, "%.17g", x);
    cc_buf_puts(b, tmp);
}

static bool cc_printable_cp(uint32_t cp) {
    if (cp >= 32u && cp < 127u) return true;
    if (cp < 32u || cp == 127u) return false;
    if (py_core_cur_arena) {
        const CettaStrNative *fn = cetta_str_native("code-props");
        if (fn) {
            Atom *ca = atom_int(py_core_cur_arena, (int64_t)cp);
            CettaStrRefusal ref = {0};
            Atom *r = fn->fn(py_core_cur_arena, &ca, &ref);
            if (r && r->kind == ATOM_GROUNDED && r->ground.gkind == GV_INT)
                return ((uint64_t)r->ground.ival & 1069547520ull) == 0ull;
        }
    }
    return false;
}

static void cc_append_str_repr(CcBuf *b, const char *s, size_t n) {
    bool has_sq = false, has_dq = false;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '\'') has_sq = true;
        else if (s[i] == '"') has_dq = true;
    }
    uint32_t q = (has_sq && !has_dq) ? '"' : '\'';
    cc_buf_putc(b, (char)q);
    for (size_t i = 0; i < n; ) {
        uint32_t cp = 0;
        i = cc_utf8_next(s, n, i, &cp);
        if (cp == '\\') cc_buf_puts(b, "\\\\");
        else if (cp == q) { cc_buf_putc(b, '\\'); cc_buf_putc(b, (char)q); }
        else if (cp == '\n') cc_buf_puts(b, "\\n");
        else if (cp == '\r') cc_buf_puts(b, "\\r");
        else if (cp == '\t') cc_buf_puts(b, "\\t");
        else if (cp < 32u || cp == 127u) { char h[8]; snprintf(h, sizeof h, "\\x%02x", cp); cc_buf_puts(b, h); }
        else if (cp < 127u) cc_buf_putc(b, (char)cp);
        else if (cc_printable_cp(cp)) cc_buf_put_cp(b, cp);
        else if (cp <= 0xFFu) { char h[8]; snprintf(h, sizeof h, "\\x%02x", cp); cc_buf_puts(b, h); }
        else if (cp <= 0xFFFFu) { char h[8]; snprintf(h, sizeof h, "\\u%04x", cp); cc_buf_puts(b, h); }
        else { char h[16]; snprintf(h, sizeof h, "\\U%08x", cp); cc_buf_puts(b, h); }
    }
    cc_buf_putc(b, (char)q);
}

static void cc_append_bytes_repr(CcBuf *b, const char *s, size_t n) {
    bool has_sq = false, has_dq = false;
    for (size_t i = 0; i < n; ) {
        uint32_t cp = 0; i = cc_utf8_next(s, n, i, &cp);
        if (cp == '\'') has_sq = true;
        else if (cp == '"') has_dq = true;
    }
    uint32_t q = (has_sq && !has_dq) ? '"' : '\'';
    cc_buf_putc(b, 'b');
    cc_buf_putc(b, (char)q);
    for (size_t i = 0; i < n; ) {
        uint32_t cp = 0; i = cc_utf8_next(s, n, i, &cp);
        if (cp == '\\') cc_buf_puts(b, "\\\\");
        else if (cp == q) { cc_buf_putc(b, '\\'); cc_buf_putc(b, (char)q); }
        else if (cp == '\t') cc_buf_puts(b, "\\t");
        else if (cp == '\n') cc_buf_puts(b, "\\n");
        else if (cp == '\r') cc_buf_puts(b, "\\r");
        else if (cp < 32u || cp >= 127u) { char h[8]; snprintf(h, sizeof h, "\\x%02x", cp & 0xFFu); cc_buf_puts(b, h); }
        else cc_buf_putc(b, (char)cp);
    }
    cc_buf_putc(b, (char)q);
}

static void cc_append_const_repr(CcBuf *b, const T *v) {
    if (cc_is_none(v)) { cc_buf_puts(b, "None"); return; }
    if (cc_is_head0(v, cs_py_Ellipsis)) { cc_buf_puts(b, "Ellipsis"); return; }
    if (cc_is_head0(v, cs_py_True)) { cc_buf_puts(b, "True"); return; }
    if (cc_is_head0(v, cs_py_False)) { cc_buf_puts(b, "False"); return; }
    bool bv; if (rc_atoms_bool_of(v, &bv)) { cc_buf_puts(b, bv ? "True" : "False"); return; }
    int64_t iv;
    if (rc_atoms_int_of(v, (uint16_t)rc_bridge_c_int, &iv)) {
        char num[32]; snprintf(num, sizeof num, "%lld", (long long)iv);
        cc_buf_puts(b, num); return;
    }
    const uint8_t *bb; size_t bn;
    if (rc_atoms_bigint_of(v, &bb, &bn)) { cc_buf_put(b, (const char *)bb, bn); return; }
    double fv;
    if (rc_atoms_float_of(v, &fv)) { cc_append_float_repr(b, fv); return; }
    const char *s; size_t sl;
    if (rc_bridge_str_of(v, &s, &sl)) { cc_append_str_repr(b, s, sl); return; }
    if (cc_is_bytes(v, &s, &sl)) { cc_append_bytes_repr(b, s, sl); return; }
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(v, &h, &ar, &k)) {
        if (h == cs_py_tuple) {
            cc_buf_putc(b, '(');
            for (uint32_t i = 0; i < ar; i++) {
                if (i) cc_buf_puts(b, ", ");
                cc_append_const_repr(b, k[i]);
            }
            if (ar == 1u) cc_buf_putc(b, ',');
            cc_buf_putc(b, ')');
            return;
        }
        if (h == cs_py_Complex && ar == 2u) {
            double re = 0.0, im = 0.0;
            rc_atoms_float_of(k[0], &re); rc_atoms_float_of(k[1], &im);
            CcBuf ib = {0}; cc_append_float_repr(&ib, im);
            if (ib.len >= 2u && ib.data[ib.len - 2u] == '.' && ib.data[ib.len - 1u] == '0') ib.len -= 2u;
            if (re == 0.0 && !signbit(re)) {
                cc_buf_put(b, ib.data ? ib.data : "0", ib.len);
                cc_buf_putc(b, 'j');
            } else {
                CcBuf rb = {0}; cc_append_float_repr(&rb, re);
                if (rb.len >= 2u && rb.data[rb.len - 2u] == '.' && rb.data[rb.len - 1u] == '0') rb.len -= 2u;
                cc_buf_putc(b, '(');
                cc_buf_put(b, rb.data ? rb.data : "0", rb.len);
                if (im >= 0.0 || isnan(im)) cc_buf_putc(b, '+');
                cc_buf_put(b, ib.data ? ib.data : "0", ib.len);
                cc_buf_puts(b, "j)");
                free(rb.data);
            }
            free(ib.data);
            return;
        }
    }
    cc_buf_putc(b, '?');
}

/* ── Canonical constant key (for mapping dup-key & merge-const-sets) ────── */

static T *cc_float_key(double x) {
    if (isfinite(x)) {
        if (py_core_cur_arena) {
            const CettaFloatNative *f_to_int = cetta_float_native("to-int");
            const CettaFloatNative *f_cmp_int = cetta_float_native("compare-int");
            if (f_to_int && f_cmp_int) {
                Atom *fa = atom_float(py_core_cur_arena, x);
                CettaFloatRefusal ref = {0};
                Atom *ti = f_to_int->fn(py_core_cur_arena, &fa, &ref);
                if (ti) {
                    Atom *args[2] = {fa, ti};
                    Atom *cmp = f_cmp_int->fn(py_core_cur_arena, args, &ref);
                    if (cmp && cmp->kind == ATOM_GROUNDED && cmp->ground.gkind == GV_INT && cmp->ground.ival == 0)
                        return rc_bridge_from_atom(ti);
                }
            }
        }
        return rc_bridge_mk_float(x);
    }
    if (isnan(x)) return rc_bridge_mk_expr0(cs_py_nan_key);
    return rc_bridge_mk_float(x);
}

static T *cc_const_key(T *v) {
    bool bv; if (rc_atoms_bool_of(v, &bv)) return rc_bridge_mk_int(bv ? 1 : 0);
    if (cc_is_int(v) || cc_is_str(v) || cc_is_none(v)) return v;
    double fv; if (rc_atoms_float_of(v, &fv)) return cc_float_key(fv);
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(v, &h, &ar, &k)) {
        if (h == cs_py_Complex && ar == 2u) {
            double re = 0.0, im = 0.0;
            rc_atoms_float_of(k[0], &re); rc_atoms_float_of(k[1], &im);
            if (im == 0.0) return cc_float_key(re);
            if (isnan(re) || isnan(im)) {
                return rc_bridge_mk_expr2(cs_py_Complex,
                    isnan(re) ? rc_bridge_mk_expr0(cs_py_nan_key) : k[0],
                    isnan(im) ? rc_bridge_mk_expr0(cs_py_nan_key) : k[1]);
            }
            return v;
        }
        if (h == cs_py_tuple) {
            T **nk = ar ? (T **)malloc((size_t)ar * sizeof(T *)) : NULL;
            for (uint32_t i = 0; i < ar; i++) {
                nk[i] = cc_const_key(k[i]);
                if (!nk[i]) { free(nk); return NULL; }
            }
            T *res = rc_bridge_mk_expr_id(cs_py_tuple, ar, nk);
            free(nk);
            return res;
        }
    }
    return v;
}

/* ── Code generator SyntaxWarnings ──────────────────────────────────────── */

static const char *cc_constant_type_name(const T *v) {
    if (cc_is_none(v)) return "NoneType";
    if (cc_is_head0(v, cs_py_True) || cc_is_head0(v, cs_py_False) || cc_is_bool(v)) return "bool";
    if (cc_is_head0(v, cs_py_Ellipsis)) return "ellipsis";
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(v, &h, &ar, &k)) {
        if (h == cs_py_Complex && ar == 2u) return "complex";
        if (h == cs_py_Bytes && ar == 1u) return "bytes";
    }
    if (cc_is_str(v)) return "str";
    if (cc_is_int(v)) return "int";
    if (cc_is_float(v)) return "float";
    return NULL;
}

static const char *cc_inferred_type(const T *e) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(e, &h, &ar, &k)) return NULL;
    if (h == cs_py_Tuple) return "tuple";
    if (h == cs_py_List || h == cs_py_ListComp) return "list";
    if (h == cs_py_Dict || h == cs_py_DictComp) return "dict";
    if (h == cs_py_Set || h == cs_py_SetComp) return "set";
    if (h == cs_py_GeneratorExp) return "generator";
    if (h == cs_py_Lambda) return "function";
    if (h == cs_py_TemplateStr || h == cs_py_Interpolation) return "string.templatelib.Template";
    if (h == cs_py_JoinedStr || h == cs_py_FormattedValue) return "str";
    if (h == cs_py_Constant && ar == 6u) return cc_constant_type_name(k[0]);
    return NULL;
}

static bool cc_all_constants(const T *es) {
    T *hd = NULL, *tl = NULL;
    for (const T *cur = es; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (!rc_bridge_is_expr(hd, &h, &ar, &k) || h != cs_py_Constant || ar != 6u) return false;
    }
    return true;
}

static bool cc_is_arg_ok(const T *e) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(e, &h, &ar, &k)) return true;
    if (h == cs_py_Tuple && ar == 6u) return !cc_all_constants(k[0]);
    if (h == cs_py_Constant && ar == 6u)
        return cc_is_none(k[0]) || cc_is_head0(k[0], cs_py_True) ||
               cc_is_head0(k[0], cs_py_False) || cc_is_head0(k[0], cs_py_Ellipsis);
    return true;
}

static T *cc_warning_at(T *msg, const T *e) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(e, &h, &ar, &k) || ar < 4u) return NULL;
    T *wk[5] = {msg, k[ar - 4u], k[ar - 3u], k[ar - 2u], k[ar - 1u]};
    return rc_bridge_mk_expr_id(cs_c_syntax_warning, 5u, wk);
}

static T *cc_index_warning(const T *v, const T *s) {
    const char *it = cc_inferred_type(s);
    if (!it || strcmp(it, "int") == 0 || strcmp(it, "bool") == 0) return cc_lnil();
    SymbolId vh; uint32_t var; T *const *vk;
    bool seq = false;
    if (rc_bridge_is_expr(v, &vh, &var, &vk)) {
        if (vh == cs_py_Constant && var == 6u)
            seq = cc_is_bytes(vk[0], NULL, NULL) || cc_is_str(vk[0]);
        else if (vh == cs_py_Tuple || vh == cs_py_List || vh == cs_py_ListComp ||
                 vh == cs_py_JoinedStr || vh == cs_py_FormattedValue)
            seq = true;
    }
    if (!seq) return cc_lnil();
    const char *vt = cc_inferred_type(v);
    if (!vt) vt = "";
    CcBuf b = {0};
    cc_buf_puts(&b, vt);
    cc_buf_puts(&b, " indices must be integers or slices, not ");
    cc_buf_puts(&b, it);
    cc_buf_puts(&b, "; perhaps you missed a comma?");
    T *w = cc_warning_at(rc_bridge_mk_str(b.data, b.len), v);
    free(b.data);
    return cc_lcons(w, cc_lnil());
}

T *rc_ext_py_code_warnings_10(T *node) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(node, &h, &ar, &k)) return cc_lnil();
    if (h == cs_py_Compare && ar == 7u) {
        T *left = k[0];
        bool leftok = cc_is_arg_ok(left);
        T *oh = NULL, *ot = NULL, *ch = NULL, *ct = NULL;
        for (T *co = k[1], *cc = k[2]; cc_uncons(co, &oh, &ot) && cc_uncons(cc, &ch, &ct); co = ot, cc = ct) {
            bool rightok = cc_is_arg_ok(ch);
            bool is_op = cc_is_head0(oh, cs_py_Is);
            bool is_not = cc_is_head0(oh, cs_py_IsNot);
            if ((is_op || is_not) && (!leftok || !rightok)) {
                const char *tname = cc_inferred_type(leftok ? ch : left);
                if (!tname) tname = "";
                T *msg = is_op ? cc_cat3("\"is\" with '", tname, strlen(tname), "' literal. Did you mean \"==\"?")
                               : cc_cat3("\"is not\" with '", tname, strlen(tname), "' literal. Did you mean \"!=\"?");
                T *wk[5] = {msg, k[3], k[4], k[5], k[6]};
                return cc_lcons(rc_bridge_mk_expr_id(cs_c_syntax_warning, 5u, wk), cc_lnil());
            }
            left = ch; leftok = rightok;
        }
        return cc_lnil();
    }
    if (h == cs_py_Call && ar == 7u) {
        SymbolId fh; uint32_t far; T *const *fk;
        if (rc_bridge_is_expr(k[0], &fh, &far, &fk) &&
            (fh == cs_py_Constant || fh == cs_py_Tuple || fh == cs_py_List || fh == cs_py_ListComp ||
             fh == cs_py_Dict || fh == cs_py_DictComp || fh == cs_py_Set || fh == cs_py_SetComp ||
             fh == cs_py_GeneratorExp || fh == cs_py_JoinedStr || fh == cs_py_TemplateStr ||
             fh == cs_py_FormattedValue || fh == cs_py_Interpolation)) {
            const char *ft = cc_inferred_type(k[0]);
            if (!ft) ft = "";
            T *msg = cc_cat3("'", ft, strlen(ft), "' object is not callable; perhaps you missed a comma?");
            return cc_lcons(cc_warning_at(msg, k[0]), cc_lnil());
        }
        return cc_lnil();
    }
    if (h == cs_py_Subscript && ar == 7u) {
        T *v = k[0], *s = k[1];
        SymbolId vh; uint32_t var; T *const *vk;
        bool never_sub = false;
        if (rc_bridge_is_expr(v, &vh, &var, &vk)) {
            if (vh == cs_py_Constant && var == 6u) {
                T *x = vk[0];
                SymbolId xh; uint32_t xar; T *const *xk;
                never_sub = cc_is_none(x) || cc_is_head0(x, cs_py_Ellipsis) ||
                            cc_is_head0(x, cs_py_True) || cc_is_head0(x, cs_py_False) ||
                            (rc_bridge_is_expr(x, &xh, &xar, &xk) && xh == cs_py_Complex) ||
                            cc_is_int(x) || cc_is_float(x);
            } else if (vh == cs_py_Set || vh == cs_py_SetComp || vh == cs_py_GeneratorExp ||
                       vh == cs_py_TemplateStr || vh == cs_py_Interpolation || vh == cs_py_Lambda) {
                never_sub = true;
            }
        }
        T *iw = cc_index_warning(v, s);
        if (never_sub) {
            const char *vt = cc_inferred_type(v);
            if (!vt) vt = "";
            T *msg = cc_cat3("'", vt, strlen(vt), "' object is not subscriptable; perhaps you missed a comma?");
            return cc_lcons(cc_warning_at(msg, v), iw);
        }
        return iw;
    }
    if (h == cs_py_Assert && ar == 6u) {
        SymbolId th; uint32_t tar; T *const *tk;
        T *eh = NULL, *et = NULL;
        if (rc_bridge_is_expr(k[0], &th, &tar, &tk) && th == cs_py_Tuple && tar == 6u &&
            cc_uncons(tk[0], &eh, &et)) {
            T *wk[5] = {rc_bridge_mk_cstr("assertion is always true, perhaps remove parentheses?"),
                        k[2], k[3], k[4], k[5]};
            return cc_lcons(rc_bridge_mk_expr_id(cs_c_syntax_warning, 5u, wk), cc_lnil());
        }
        return cc_lnil();
    }
    return cc_lnil();
}

/* ── Match pattern errors ───────────────────────────────────────────────── */

static T *cc_pat_loc_err(T *msg, const T *p) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(p, &h, &ar, &k) || ar < 4u) return NULL;
    T *ek[5] = {msg, k[ar - 4u], k[ar - 3u], k[ar - 2u], k[ar - 1u]};
    return rc_bridge_mk_expr_id(cs_c_syntax_error, 5u, ek);
}

static T *cc_pat_store(T *nm, CcVec *stores, T *l, T *c, T *el, T *ec) {
    if (cc_is_none(nm)) return NULL;
    if (cc_str_eq(nm, "__debug__")) {
        T *ek[5] = {rc_bridge_mk_cstr("cannot assign to __debug__"), l, c, el, ec};
        return rc_bridge_mk_expr_id(cs_c_syntax_error, 5u, ek);
    }
    for (size_t i = 0; i < stores->len; i++) {
        if (rc_atoms_equal(stores->items[i], nm)) {
            const char *s = ""; size_t n = 0; rc_bridge_str_of(nm, &s, &n);
            T *msg = cc_cat3("multiple assignments to name '", s, n, "' in pattern");
            T *ek[5] = {msg, l, c, el, ec};
            return rc_bridge_mk_expr_id(cs_c_syntax_error, 5u, ek);
        }
    }
    cc_vec_push(stores, nm);
    return NULL;
}

static bool cc_vec_has(const CcVec *v, const T *x) {
    for (size_t i = 0; i < v->len; i++) if (rc_atoms_equal(v->items[i], x)) return true;
    return false;
}

static bool cc_same_names(const CcVec *a, const CcVec *b) {
    if (a->len != b->len) return false;
    for (size_t i = 0; i < a->len; i++) if (!cc_vec_has(b, a->items[i])) return false;
    return true;
}

static T *cc_pat_check(T *p, bool allow, CcVec *stores);

static T *cc_pats_check(T *ps, CcVec *stores) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = ps; cc_uncons(cur, &hd, &tl); cur = tl) {
        T *err = cc_pat_check(hd, true, stores);
        if (err) return err;
    }
    return NULL;
}

static T *cc_pat_check(T *p, bool allow, CcVec *stores) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(p, &h, &ar, &k)) return NULL;
    if (h == cs_py_MatchStar && ar == 5u)
        return cc_pat_store(k[0], stores, k[1], k[2], k[3], k[4]);
    if (h == cs_py_MatchAs && ar == 6u) {
        if (cc_is_none(k[0])) {
            if (allow) return cc_pat_store(k[1], stores, k[2], k[3], k[4], k[5]);
            T *msg;
            if (cc_is_none(k[1])) msg = rc_bridge_mk_cstr("wildcard makes remaining patterns unreachable");
            else {
                const char *s = ""; size_t n = 0; rc_bridge_str_of(k[1], &s, &n);
                msg = cc_cat3("name capture '", s, n, "' makes remaining patterns unreachable");
            }
            T *ek[5] = {msg, k[2], k[3], k[4], k[5]};
            return rc_bridge_mk_expr_id(cs_c_syntax_error, 5u, ek);
        }
        T *err = cc_pat_check(k[0], allow, stores);
        if (err) return err;
        return cc_pat_store(k[1], stores, k[2], k[3], k[4], k[5]);
    }
    if (h == cs_py_MatchSequence && ar == 5u) {
        int stars = 0;
        T *hd = NULL, *tl = NULL;
        for (T *cur = k[0]; cc_uncons(cur, &hd, &tl); cur = tl) {
            SymbolId sh; uint32_t sar; T *const *sk;
            if (rc_bridge_is_expr(hd, &sh, &sar, &sk) && sh == cs_py_MatchStar) stars++;
        }
        if (stars > 1) {
            T *ek[5] = {rc_bridge_mk_cstr("multiple starred names in sequence pattern"), k[1], k[2], k[3], k[4]};
            return rc_bridge_mk_expr_id(cs_c_syntax_error, 5u, ek);
        }
        return cc_pats_check(k[0], stores);
    }
    if (h == cs_py_MatchMapping && ar == 7u) {
        CcVec seen = {0};
        T *hd = NULL, *tl = NULL;
        for (T *cur = k[0]; cc_uncons(cur, &hd, &tl); cur = tl) {
            T *fv = cc_folded(hd);
            if (!fv) continue;
            T *ck = cc_const_key(fv);
            if (!ck) continue;
            if (cc_vec_has(&seen, ck)) {
                free(seen.items);
                CcBuf rb = {0};
                cc_buf_puts(&rb, "mapping pattern checks duplicate key (");
                cc_append_const_repr(&rb, fv);
                cc_buf_putc(&rb, ')');
                T *ek[5] = {rc_bridge_mk_str(rb.data, rb.len), k[3], k[4], k[5], k[6]};
                free(rb.data);
                return rc_bridge_mk_expr_id(cs_c_syntax_error, 5u, ek);
            }
            cc_vec_push(&seen, ck);
        }
        free(seen.items);
        T *err = cc_pats_check(k[1], stores);
        if (err) return err;
        return cc_pat_store(k[2], stores, k[3], k[4], k[5], k[6]);
    }
    if (h == cs_py_MatchClass && ar == 8u) {
        CcVec kas = {0}, kps = {0};
        T *hd = NULL, *tl = NULL;
        for (T *cur = k[2]; cc_uncons(cur, &hd, &tl); cur = tl) cc_vec_push(&kas, hd);
        for (T *cur = k[3]; cc_uncons(cur, &hd, &tl); cur = tl) cc_vec_push(&kps, hd);
        size_t m = kas.len < kps.len ? kas.len : kps.len;
        for (size_t i = 0; i < m; i++) {
            if (cc_str_eq(kas.items[i], "__debug__")) {
                T *err = cc_pat_loc_err(rc_bridge_mk_cstr("cannot assign to __debug__"), kps.items[i]);
                free(kas.items); free(kps.items); return err;
            }
            for (size_t j = i + 1u; j < m; j++) {
                if (rc_atoms_equal(kas.items[i], kas.items[j])) {
                    const char *s = ""; size_t n = 0; rc_bridge_str_of(kas.items[i], &s, &n);
                    T *msg = cc_cat2("attribute name repeated in class pattern: ", 42u, s, n);
                    T *err = cc_pat_loc_err(msg, kps.items[j]);
                    free(kas.items); free(kps.items); return err;
                }
            }
        }
        free(kas.items); free(kps.items);
        T *err = cc_pats_check(k[1], stores);
        if (err) return err;
        return cc_pats_check(k[3], stores);
    }
    if (h == cs_py_MatchOr && ar == 5u) {
        size_t sz = cc_lcount(k[0]);
        CcVec control = {0};
        bool have_control = false;
        size_t idx = 0;
        T *hd = NULL, *tl = NULL;
        for (T *cur = k[0]; cc_uncons(cur, &hd, &tl); cur = tl, idx++) {
            CcVec alt = {0};
            T *err = cc_pat_check(hd, (idx + 1u == sz) ? allow : false, &alt);
            if (err) { free(alt.items); free(control.items); return err; }
            if (!have_control) {
                control = alt;
                have_control = true;
            } else {
                if (!cc_same_names(&control, &alt)) {
                    free(alt.items); free(control.items);
                    T *ek[5] = {rc_bridge_mk_cstr("alternative patterns bind different names"), k[1], k[2], k[3], k[4]};
                    return rc_bridge_mk_expr_id(cs_c_syntax_error, 5u, ek);
                }
                free(alt.items);
            }
        }
        for (size_t i = 0; i < control.len; i++) {
            T *err = cc_pat_store(control.items[i], stores, k[1], k[2], k[3], k[4]);
            if (err) { free(control.items); return err; }
        }
        free(control.items);
        return NULL;
    }
    return NULL;
}

T *rc_ext_py_pattern_error_1110(T *p, T *guard, T *last) {
    bool allow = cc_is_head0(last, cs_py_True) || !cc_is_none(guard);
    CcVec stores = {0};
    T *err = cc_pat_check(p, allow, &stores);
    free(stores.items);
    return err ? err : rc_bridge_mk_expr0(cs_c_no_error);
}

/* ── Outer core.metta passes (in C directly over T *) ───────────────────── */

/* 1. Interned strings set: baked CPython 3.15 base + dynamic per-process set */
static int cc_base_intern_cmp(const void *key, const void *elem) {
    return strcmp((const char *)key, *(const char *const *)elem);
}

typedef struct { char **slots; size_t cap, count; } CcStrSet;
static CcStrSet py_intern_user;

static uint64_t cc_fnv1a(const char *s, size_t n) {
    uint64_t h = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < n; i++) { h ^= (uint8_t)s[i]; h *= UINT64_C(1099511628211); }
    return h;
}

static bool cc_intern_candidate(const char *s, size_t n) {
    if (n < 2u) return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
            return false;
    }
    return true;
}

static bool cc_user_intern_has(const char *s, size_t n) {
    if (!py_intern_user.cap) return false;
    size_t mask = py_intern_user.cap - 1u;
    size_t idx = (size_t)cc_fnv1a(s, n) & mask;
    for (;;) {
        char *cur = py_intern_user.slots[idx];
        if (!cur) return false;
        if (strlen(cur) == n && memcmp(cur, s, n) == 0) return true;
        idx = (idx + 1u) & mask;
    }
}

static void cc_user_intern_add(const char *s, size_t n) {
    if (!cc_intern_candidate(s, n)) return;
    if (py_intern_user.count * 2u >= py_intern_user.cap) {
        size_t ncap = py_intern_user.cap ? py_intern_user.cap * 2u : 256u;
        char **nslots = (char **)calloc(ncap, sizeof(char *));
        if (!nslots) abort();
        for (size_t i = 0; i < py_intern_user.cap; i++) {
            char *cur = py_intern_user.slots[i];
            if (!cur) continue;
            size_t j = (size_t)cc_fnv1a(cur, strlen(cur)) & (ncap - 1u);
            while (nslots[j]) j = (j + 1u) & (ncap - 1u);
            nslots[j] = cur;
        }
        free(py_intern_user.slots);
        py_intern_user.slots = nslots;
        py_intern_user.cap = ncap;
    }
    size_t mask = py_intern_user.cap - 1u;
    size_t idx = (size_t)cc_fnv1a(s, n) & mask;
    for (;;) {
        char *cur = py_intern_user.slots[idx];
        if (!cur) {
            char *dup = (char *)malloc(n + 1u); if (!dup) abort();
            memcpy(dup, s, n); dup[n] = '\0';
            py_intern_user.slots[idx] = dup;
            py_intern_user.count++;
            return;
        }
        if (strlen(cur) == n && memcmp(cur, s, n) == 0) return;
        idx = (idx + 1u) & mask;
    }
}

static bool cc_is_interned(const char *s, size_t n) {
    if (!cc_intern_candidate(s, n)) return false;
    if (cc_user_intern_has(s, n)) return true;
    char stack_b[128];
    char *z = (n + 1u <= sizeof stack_b) ? stack_b : (char *)malloc(n + 1u);
    if (!z) abort();
    memcpy(z, s, n); z[n] = '\0';
    bool found = bsearch(z, py_base_interned,
                         sizeof(py_base_interned) / sizeof(py_base_interned[0]),
                         sizeof(py_base_interned[0]), cc_base_intern_cmp) != NULL;
    if (z != stack_b) free(z);
    return found;
}

static void cc_intern_dotted(const char *s, size_t n) {
    const char *p = s, *end = s + n;
    for (;;) {
        const char *dot = (const char *)memchr(p, '.', (size_t)(end - p));
        if (!dot) { cc_user_intern_add(p, (size_t)(end - p)); return; }
        cc_user_intern_add(p, (size_t)(dot - p));
        p = dot + 1;
    }
}

static void cc_intern_names_walk(const T *t) {
    const char *s; size_t n;
    if (rc_bridge_str_of(t, &s, &n)) {
        if (memchr(s, '.', n)) cc_intern_dotted(s, n);
        else cc_user_intern_add(s, n);
        return;
    }
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(t, &h, &ar, &k)) {
        if (h == cs_py_Constant) return;
        if (h == cs_py_Interpolation && ar >= 2u) {
            cc_intern_names_walk(k[0]);
            for (uint32_t i = 2u; i < ar; i++) cc_intern_names_walk(k[i]);
            return;
        }
        for (uint32_t i = 0; i < ar; i++) cc_intern_names_walk(k[i]);
        return;
    }
    if (RC_IS_HEAP(t) && !(t->flags & RC_FLAG_BYTES) && t->tag == (uint16_t)rc_bridge_c_expression) {
        for (uint32_t i = 0; i < t->n; i++) cc_intern_names_walk(t->k[i]);
    }
}

static void cc_intern_constants_walk(const T *t) {
    const char *s; size_t n;
    if (rc_bridge_str_of(t, &s, &n)) { cc_user_intern_add(s, n); return; }
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(t, &h, &ar, &k)) {
        if (h == cs_c_const && ar >= 1u) {
            if (rc_bridge_str_of(k[0], &s, &n)) cc_user_intern_add(s, n);
            return;
        }
        for (uint32_t i = 0; i < ar; i++) cc_intern_constants_walk(k[i]);
        return;
    }
    if (RC_IS_HEAP(t) && !(t->flags & RC_FLAG_BYTES) && t->tag == (uint16_t)rc_bridge_c_expression) {
        for (uint32_t i = 0; i < t->n; i++) cc_intern_constants_walk(t->k[i]);
    }
}

/* 2. PEP 765 finally-warnings */
typedef struct CcFwCtx { bool fin, def, loop; struct CcFwCtx *next; } CcFwCtx;

static void cc_fw_stmts(T *ss, CcFwCtx *ctx, CcVec *acc);

static void cc_fw_exit(const char *kw, bool warns, T *l, T *c, T *el, T *ec, CcVec *acc) {
    if (!warns) return;
    T *msg = cc_cat3("'", kw, strlen(kw), "' in a 'finally' block");
    T *wk[5] = {msg, l, c, el, ec};
    cc_vec_push(acc, rc_bridge_mk_expr_id(cs_c_syntax_warning, 5u, wk));
}

static void cc_fw_stmt(T *s, CcFwCtx *ctx, CcVec *acc) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(s, &h, &ar, &k)) return;
    if (h == cs_py_Return && ar == 5u) {
        cc_fw_exit("return", ctx && ctx->fin && !ctx->def, k[1], k[2], k[3], k[4], acc);
        return;
    }
    if (h == cs_py_Break && ar == 4u) {
        cc_fw_exit("break", ctx && ctx->fin && !ctx->loop, k[0], k[1], k[2], k[3], acc);
        return;
    }
    if (h == cs_py_Continue && ar == 4u) {
        cc_fw_exit("continue", ctx && ctx->fin && !ctx->loop, k[0], k[1], k[2], k[3], acc);
        return;
    }
    if ((h == cs_py_FunctionDef || h == cs_py_AsyncFunctionDef) && ar == 11u) {
        CcFwCtx c2 = {false, true, false, ctx};
        cc_fw_stmts(k[2], &c2, acc);
        return;
    }
    if (h == cs_py_ClassDef && ar == 10u) { cc_fw_stmts(k[3], ctx, acc); return; }
    if ((h == cs_py_For || h == cs_py_AsyncFor) && ar == 9u) {
        CcFwCtx c2 = {false, false, true, ctx};
        cc_fw_stmts(k[2], &c2, acc);
        cc_fw_stmts(k[3], ctx, acc);
        return;
    }
    if (h == cs_py_While && ar == 7u) {
        CcFwCtx c2 = {false, false, true, ctx};
        cc_fw_stmts(k[1], &c2, acc);
        cc_fw_stmts(k[2], ctx, acc);
        return;
    }
    if (h == cs_py_If && ar == 7u) { cc_fw_stmts(k[1], ctx, acc); cc_fw_stmts(k[2], ctx, acc); return; }
    if ((h == cs_py_With || h == cs_py_AsyncWith) && ar == 7u) { cc_fw_stmts(k[1], ctx, acc); return; }
    if ((h == cs_py_Try || h == cs_py_TryStar) && ar == 8u) {
        cc_fw_stmts(k[0], ctx, acc);
        T *hd = NULL, *tl = NULL;
        for (T *cur = k[1]; cc_uncons(cur, &hd, &tl); cur = tl) {
            SymbolId hh; uint32_t har; T *const *hk;
            if (rc_bridge_is_expr(hd, &hh, &har, &hk) && hh == cs_py_ExceptHandler && har == 7u)
                cc_fw_stmts(hk[2], ctx, acc);
        }
        cc_fw_stmts(k[2], ctx, acc);
        CcFwCtx c2 = {true, false, false, ctx};
        cc_fw_stmts(k[3], &c2, acc);
        return;
    }
    if (h == cs_py_Match && ar == 6u) {
        T *hd = NULL, *tl = NULL;
        for (T *cur = k[1]; cc_uncons(cur, &hd, &tl); cur = tl) {
            SymbolId ch; uint32_t car; T *const *ck;
            if (rc_bridge_is_expr(hd, &ch, &car, &ck) && ch == cs_py_match_case && car == 3u)
                cc_fw_stmts(ck[2], ctx, acc);
        }
    }
}

static void cc_fw_stmts(T *ss, CcFwCtx *ctx, CcVec *acc) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = ss; cc_uncons(cur, &hd, &tl); cur = tl) cc_fw_stmt(hd, ctx, acc);
}

/* 3. AST unparser for from __future__ import annotations (PEP 563) */
static void cc_up(CcBuf *b, T *e, int lv);

static void cc_up_sep(CcBuf *b, T *es, const char *sep, int lv) {
    bool first = true;
    T *hd = NULL, *tl = NULL;
    for (T *cur = es; cc_uncons(cur, &hd, &tl); cur = tl, first = false) {
        if (!first) cc_buf_puts(b, sep);
        cc_up(b, hd, lv);
    }
}

static void cc_up_arg(CcBuf *b, T *a) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(a, &h, &ar, &k) || h != cs_py_arg || ar != 7u) return;
    const char *s = ""; size_t n = 0; rc_bridge_str_of(k[0], &s, &n);
    cc_buf_put(b, s, n);
    if (!cc_is_none(k[1])) { cc_buf_puts(b, ": "); cc_up(b, k[1], 1); }
}

static void cc_up_args(CcBuf *b, T *args) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(args, &h, &ar, &k) || h != cs_py_arguments || ar != 7u) return;
    CcVec pos = {0}, ds = {0};
    T *hd = NULL, *tl = NULL;
    size_t npo = cc_lcount(k[0]);
    for (T *cur = k[0]; cc_uncons(cur, &hd, &tl); cur = tl) cc_vec_push(&pos, hd);
    for (T *cur = k[1]; cc_uncons(cur, &hd, &tl); cur = tl) cc_vec_push(&pos, hd);
    for (T *cur = k[6]; cc_uncons(cur, &hd, &tl); cur = tl) cc_vec_push(&ds, hd);
    size_t first = pos.len >= ds.len ? pos.len - ds.len : 0u;
    bool need_sep = false;
    for (size_t i = 0; i < pos.len; i++) {
        if (need_sep) cc_buf_puts(b, ", ");
        need_sep = true;
        cc_up_arg(b, pos.items[i]);
        if (i >= first) { cc_buf_putc(b, '='); cc_up(b, ds.items[i - first], 1); }
        if (i + 1u == npo) cc_buf_puts(b, ", /");
    }
    free(pos.items); free(ds.items);
    if (!cc_is_none(k[2]) || !cc_is_head0(k[3], cs_LNil)) {
        if (need_sep) cc_buf_puts(b, ", ");
        need_sep = true;
        cc_buf_putc(b, '*');
        if (!cc_is_none(k[2])) cc_up_arg(b, k[2]);
    }
    T *kh = NULL, *kt = NULL, *dh = NULL, *dt = NULL;
    for (T *ck = k[3], *cd = k[4]; cc_uncons(ck, &kh, &kt) && cc_uncons(cd, &dh, &dt); ck = kt, cd = dt) {
        if (need_sep) cc_buf_puts(b, ", ");
        need_sep = true;
        cc_up_arg(b, kh);
        if (!cc_is_none(dh)) { cc_buf_putc(b, '='); cc_up(b, dh, 1); }
    }
    if (!cc_is_none(k[5])) {
        if (need_sep) cc_buf_puts(b, ", ");
        cc_buf_puts(b, "**");
        cc_up_arg(b, k[5]);
    }
}

static void cc_up_comps(CcBuf *b, T *gs) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = gs; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (!rc_bridge_is_expr(hd, &h, &ar, &k) || h != cs_py_comprehension || ar != 4u) continue;
        cc_buf_puts(b, cc_int_eq(k[3], 0) ? " for " : " async for ");
        cc_up(b, k[0], 0);
        cc_buf_puts(b, " in ");
        cc_up(b, k[1], 2);
        T *ih = NULL, *it = NULL;
        for (T *ci = k[2]; cc_uncons(ci, &ih, &it); ci = it) {
            cc_buf_puts(b, " if ");
            cc_up(b, ih, 2);
        }
    }
}

static void cc_up_ft_body(CcBuf *b, T *vs) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = vs; cc_uncons(cur, &hd, &tl); cur = tl) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_Constant && ar == 6u) {
            const char *s = ""; size_t n = 0; rc_bridge_str_of(k[0], &s, &n);
            for (size_t i = 0; i < n; i++) {
                if (s[i] == '{') cc_buf_puts(b, "{{");
                else if (s[i] == '}') cc_buf_puts(b, "}}");
                else cc_buf_putc(b, s[i]);
            }
        } else {
            cc_up(b, hd, 1);
        }
    }
}

static void cc_up_field(CcBuf *b, const char *text, size_t tlen, T *cv, T *fs) {
    cc_buf_puts(b, (tlen > 0u && text[0] == '{') ? "{ " : "{");
    cc_buf_put(b, text, tlen);
    if (cc_int_eq(cv, 97)) cc_buf_puts(b, "!a");
    else if (cc_int_eq(cv, 114)) cc_buf_puts(b, "!r");
    else if (cc_int_eq(cv, 115)) cc_buf_puts(b, "!s");
    SymbolId fh; uint32_t far; T *const *fk;
    if (rc_bridge_is_expr(fs, &fh, &far, &fk) && fh == cs_py_JoinedStr && far == 5u) {
        cc_buf_putc(b, ':');
        cc_up_ft_body(b, fk[0]);
    }
    cc_buf_putc(b, '}');
}

static void cc_up_const(CcBuf *b, T *v) {
    if (cc_is_head0(v, cs_py_True)) { cc_buf_puts(b, "True"); return; }
    if (cc_is_head0(v, cs_py_False)) { cc_buf_puts(b, "False"); return; }
    if (cc_is_none(v)) { cc_buf_puts(b, "None"); return; }
    SymbolId sym;
    if (rc_bridge_sym_of(v, &sym) && sym == cs_inf) { cc_buf_puts(b, "1e309"); return; }
    double fv;
    if (rc_atoms_float_of(v, &fv) && isinf(fv)) {
        cc_buf_puts(b, signbit(fv) ? "-1e309" : "1e309");
        return;
    }
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(v, &h, &ar, &k) && h == cs_py_Complex && ar == 2u) {
        if (rc_bridge_sym_of(k[1], &sym) && sym == cs_inf) { cc_buf_puts(b, "1e309j"); return; }
        double im = 0.0;
        if (rc_atoms_float_of(k[1], &im) && isinf(im)) {
            cc_buf_puts(b, signbit(im) ? "-1e309j" : "1e309j");
            return;
        }
        CcBuf ib = {0}; cc_append_float_repr(&ib, im);
        if (ib.len >= 2u && ib.data[ib.len - 2u] == '.' && ib.data[ib.len - 1u] == '0') ib.len -= 2u;
        cc_buf_put(b, ib.data ? ib.data : "0", ib.len);
        cc_buf_putc(b, 'j');
        free(ib.data);
        return;
    }
    cc_append_const_repr(b, v);
}

static void cc_up(CcBuf *b, T *e, int lv) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(e, &h, &ar, &k)) return;
    if (h == cs_py_BoolOp && ar == 6u) {
        bool is_and = cc_is_head0(k[0], cs_py_And);
        int pr = is_and ? 3 : 2;
        if (lv > pr) cc_buf_putc(b, '(');
        cc_up_sep(b, k[1], is_and ? " and " : " or ", pr + 1);
        if (lv > pr) cc_buf_putc(b, ')');
        return;
    }
    if (h == cs_py_BinOp && ar == 7u) {
        const char *os = ""; int pr = 10; bool ra = false;
        SymbolId oh; uint32_t oar; T *const *ok;
        if (rc_bridge_is_expr(k[1], &oh, &oar, &ok)) {
            if (oh == cs_py_Add) { os = " + "; pr = 10; }
            else if (oh == cs_py_Sub) { os = " - "; pr = 10; }
            else if (oh == cs_py_Mult) { os = " * "; pr = 11; }
            else if (oh == cs_py_MatMult) { os = " @ "; pr = 11; }
            else if (oh == cs_py_Div) { os = " / "; pr = 11; }
            else if (oh == cs_py_Mod) { os = " % "; pr = 11; }
            else if (oh == cs_py_FloorDiv) { os = " // "; pr = 11; }
            else if (oh == cs_py_LShift) { os = " << "; pr = 9; }
            else if (oh == cs_py_RShift) { os = " >> "; pr = 9; }
            else if (oh == cs_py_BitOr) { os = " | "; pr = 6; }
            else if (oh == cs_py_BitXor) { os = " ^ "; pr = 7; }
            else if (oh == cs_py_BitAnd) { os = " & "; pr = 8; }
            else if (oh == cs_py_Pow) { os = " ** "; pr = 13; ra = true; }
        }
        if (lv > pr) cc_buf_putc(b, '(');
        cc_up(b, k[0], ra ? pr + 1 : pr);
        cc_buf_puts(b, os);
        cc_up(b, k[2], ra ? pr : pr + 1);
        if (lv > pr) cc_buf_putc(b, ')');
        return;
    }
    if (h == cs_py_UnaryOp && ar == 6u) {
        const char *os = ""; int pr = 12;
        SymbolId oh; uint32_t oar; T *const *ok;
        if (rc_bridge_is_expr(k[0], &oh, &oar, &ok)) {
            if (oh == cs_py_Invert) { os = "~"; pr = 12; }
            else if (oh == cs_py_Not) { os = "not "; pr = 4; }
            else if (oh == cs_py_UAdd) { os = "+"; pr = 12; }
            else if (oh == cs_py_USub) { os = "-"; pr = 12; }
        }
        if (lv > pr) cc_buf_putc(b, '(');
        cc_buf_puts(b, os);
        cc_up(b, k[1], pr);
        if (lv > pr) cc_buf_putc(b, ')');
        return;
    }
    if (h == cs_py_Lambda && ar == 6u) {
        SymbolId ah; uint32_t aar; T *const *ak;
        bool has_pos = rc_bridge_is_expr(k[0], &ah, &aar, &ak) && ah == cs_py_arguments && aar == 7u &&
                       (!cc_is_head0(ak[0], cs_LNil) || !cc_is_head0(ak[1], cs_LNil));
        if (lv > 1) cc_buf_putc(b, '(');
        cc_buf_puts(b, has_pos ? "lambda " : "lambda");
        cc_up_args(b, k[0]);
        cc_buf_puts(b, ": ");
        cc_up(b, k[1], 1);
        if (lv > 1) cc_buf_putc(b, ')');
        return;
    }
    if (h == cs_py_IfExp && ar == 7u) {
        if (lv > 1) cc_buf_putc(b, '(');
        cc_up(b, k[1], 2); cc_buf_puts(b, " if "); cc_up(b, k[0], 2); cc_buf_puts(b, " else "); cc_up(b, k[2], 1);
        if (lv > 1) cc_buf_putc(b, ')');
        return;
    }
    if (h == cs_py_Dict && ar == 6u) {
        cc_buf_putc(b, '{');
        bool first = true;
        T *kh = NULL, *kt = NULL, *vh = NULL, *vt = NULL;
        for (T *ck = k[0], *cv = k[1]; cc_uncons(ck, &kh, &kt) && cc_uncons(cv, &vh, &vt); ck = kt, cv = vt, first = false) {
            if (!first) cc_buf_puts(b, ", ");
            if (cc_is_none(kh)) { cc_buf_puts(b, "**"); cc_up(b, vh, 6); }
            else { cc_up(b, kh, 1); cc_buf_puts(b, ": "); cc_up(b, vh, 1); }
        }
        cc_buf_putc(b, '}');
        return;
    }
    if (h == cs_py_Set && ar == 5u) {
        cc_buf_putc(b, '{'); cc_up_sep(b, k[0], ", ", 1); cc_buf_putc(b, '}'); return;
    }
    if (h == cs_py_List && ar == 6u) {
        cc_buf_putc(b, '['); cc_up_sep(b, k[0], ", ", 1); cc_buf_putc(b, ']'); return;
    }
    if (h == cs_py_Tuple && ar == 6u) {
        if (cc_is_head0(k[0], cs_LNil)) { cc_buf_puts(b, "()"); return; }
        T *hd = NULL, *tl = NULL;
        bool single = cc_uncons(k[0], &hd, &tl) && cc_is_head0(tl, cs_LNil);
        if (lv > 0) cc_buf_putc(b, '(');
        cc_up_sep(b, k[0], ", ", 1);
        if (single) cc_buf_putc(b, ',');
        if (lv > 0) cc_buf_putc(b, ')');
        return;
    }
    if (h == cs_py_GeneratorExp && ar == 6u) {
        cc_buf_putc(b, '('); cc_up(b, k[0], 1); cc_up_comps(b, k[1]); cc_buf_putc(b, ')'); return;
    }
    if (h == cs_py_ListComp && ar == 6u) {
        cc_buf_putc(b, '['); cc_up(b, k[0], 1); cc_up_comps(b, k[1]); cc_buf_putc(b, ']'); return;
    }
    if (h == cs_py_SetComp && ar == 6u) {
        cc_buf_putc(b, '{'); cc_up(b, k[0], 1); cc_up_comps(b, k[1]); cc_buf_putc(b, '}'); return;
    }
    if (h == cs_py_DictComp && ar == 7u) {
        cc_buf_putc(b, '{');
        if (cc_is_none(k[1])) { cc_buf_puts(b, "**"); cc_up(b, k[0], 1); }
        else { cc_up(b, k[0], 1); cc_buf_puts(b, ": "); cc_up(b, k[1], 1); }
        cc_up_comps(b, k[2]); cc_buf_putc(b, '}');
        return;
    }
    if (h == cs_py_Yield && ar == 5u) {
        if (cc_is_none(k[0])) cc_buf_puts(b, "(yield)");
        else { cc_buf_puts(b, "(yield "); cc_up(b, k[0], 1); cc_buf_putc(b, ')'); }
        return;
    }
    if (h == cs_py_YieldFrom && ar == 5u) {
        cc_buf_puts(b, "(yield from "); cc_up(b, k[0], 1); cc_buf_putc(b, ')'); return;
    }
    if (h == cs_py_Await && ar == 5u) {
        if (lv > 14) cc_buf_putc(b, '(');
        cc_buf_puts(b, "await "); cc_up(b, k[0], 15);
        if (lv > 14) cc_buf_putc(b, ')');
        return;
    }
    if (h == cs_py_Compare && ar == 7u) {
        if (lv > 5) cc_buf_putc(b, '(');
        cc_up(b, k[0], 6);
        T *oh = NULL, *ot = NULL, *ch = NULL, *ct = NULL;
        for (T *co = k[1], *cc = k[2]; cc_uncons(co, &oh, &ot) && cc_uncons(cc, &ch, &ct); co = ot, cc = ct) {
            SymbolId oph; uint32_t opar; T *const *opk;
            const char *s = "";
            if (rc_bridge_is_expr(oh, &oph, &opar, &opk)) {
                if (oph == cs_py_Eq) s = " == "; else if (oph == cs_py_NotEq) s = " != ";
                else if (oph == cs_py_Lt) s = " < "; else if (oph == cs_py_LtE) s = " <= ";
                else if (oph == cs_py_Gt) s = " > "; else if (oph == cs_py_GtE) s = " >= ";
                else if (oph == cs_py_Is) s = " is "; else if (oph == cs_py_IsNot) s = " is not ";
                else if (oph == cs_py_In) s = " in "; else if (oph == cs_py_NotIn) s = " not in ";
            }
            cc_buf_puts(b, s);
            cc_up(b, ch, 6);
        }
        if (lv > 5) cc_buf_putc(b, ')');
        return;
    }
    if (h == cs_py_Call && ar == 7u) {
        cc_up(b, k[0], 15);
        T *ah = NULL, *at = NULL;
        if (cc_is_head0(k[2], cs_LNil) && cc_uncons(k[1], &ah, &at) && cc_is_head0(at, cs_LNil)) {
            SymbolId gh; uint32_t gar; T *const *gk;
            if (rc_bridge_is_expr(ah, &gh, &gar, &gk) && gh == cs_py_GeneratorExp && gar == 6u) {
                cc_up(b, ah, 1);
                return;
            }
        }
        cc_buf_putc(b, '(');
        bool first = true;
        for (T *ca = k[1]; cc_uncons(ca, &ah, &at); ca = at, first = false) {
            if (!first) cc_buf_puts(b, ", ");
            cc_up(b, ah, 1);
        }
        for (T *ck = k[2]; cc_uncons(ck, &ah, &at); ck = at, first = false) {
            if (!first) cc_buf_puts(b, ", ");
            SymbolId kh; uint32_t kar; T *const *kk;
            if (rc_bridge_is_expr(ah, &kh, &kar, &kk) && kh == cs_py_keyword && kar == 6u) {
                if (cc_is_none(kk[0])) { cc_buf_puts(b, "**"); cc_up(b, kk[1], 1); }
                else {
                    const char *ks = ""; size_t kn = 0; rc_bridge_str_of(kk[0], &ks, &kn);
                    cc_buf_put(b, ks, kn); cc_buf_putc(b, '='); cc_up(b, kk[1], 1);
                }
            }
        }
        cc_buf_putc(b, ')');
        return;
    }
    if (h == cs_py_Constant && ar == 6u) {
        if (cc_is_head0(k[0], cs_py_Ellipsis)) { cc_buf_puts(b, "..."); return; }
        const char *ks = ""; size_t kn = 0;
        if (!cc_is_none(k[1]) && rc_bridge_str_of(k[1], &ks, &kn)) cc_buf_put(b, ks, kn);
        cc_up_const(b, k[0]);
        return;
    }
    if (h == cs_py_JoinedStr && ar == 5u) {
        CcBuf fb = {0}; cc_up_ft_body(&fb, k[0]);
        cc_buf_putc(b, 'f');
        cc_append_str_repr(b, fb.data ? fb.data : "", fb.len);
        free(fb.data);
        return;
    }
    if (h == cs_py_TemplateStr && ar == 5u) {
        CcBuf fb = {0}; cc_up_ft_body(&fb, k[0]);
        cc_buf_putc(b, 't');
        cc_append_str_repr(b, fb.data ? fb.data : "", fb.len);
        free(fb.data);
        return;
    }
    if (h == cs_py_FormattedValue && ar == 7u) {
        CcBuf tb = {0}; cc_up(&tb, k[0], 2);
        cc_up_field(b, tb.data ? tb.data : "", tb.len, k[1], k[2]);
        free(tb.data);
        return;
    }
    if (h == cs_py_Interpolation && ar == 8u) {
        const char *s = ""; size_t n = 0; rc_bridge_str_of(k[1], &s, &n);
        cc_up_field(b, s, n, k[2], k[3]);
        return;
    }
    if (h == cs_py_Attribute && ar == 7u) {
        cc_up(b, k[0], 15);
        SymbolId vh; uint32_t var; T *const *vk;
        bool is_int_const = rc_bridge_is_expr(k[0], &vh, &var, &vk) && vh == cs_py_Constant && var == 6u && cc_is_int(vk[0]);
        cc_buf_puts(b, is_int_const ? " ." : ".");
        const char *as = ""; size_t an = 0; rc_bridge_str_of(k[1], &as, &an);
        cc_buf_put(b, as, an);
        return;
    }
    if (h == cs_py_Subscript && ar == 7u) {
        cc_up(b, k[0], 15); cc_buf_putc(b, '['); cc_up(b, k[1], 0); cc_buf_putc(b, ']'); return;
    }
    if (h == cs_py_Starred && ar == 6u) {
        cc_buf_putc(b, '*'); cc_up(b, k[0], 6); return;
    }
    if (h == cs_py_Slice && ar == 7u) {
        if (!cc_is_none(k[0])) cc_up(b, k[0], 1);
        cc_buf_putc(b, ':');
        if (!cc_is_none(k[1])) cc_up(b, k[1], 1);
        if (!cc_is_none(k[2])) { cc_buf_putc(b, ':'); cc_up(b, k[2], 1); }
        return;
    }
    if (h == cs_py_Name && ar == 6u) {
        const char *s = ""; size_t n = 0; rc_bridge_str_of(k[0], &s, &n);
        cc_buf_put(b, s, n); return;
    }
    if (h == cs_py_NamedExpr && ar == 6u) {
        if (lv > 0) cc_buf_putc(b, '(');
        cc_up(b, k[0], 15); cc_buf_puts(b, " := "); cc_up(b, k[1], 15);
        if (lv > 0) cc_buf_putc(b, ')');
    }
}

static T *cc_ann_text(T *e) {
    CcBuf b = {0};
    cc_up(&b, e, 1);
    T *txt = rc_bridge_mk_str(b.data ? b.data : "", b.len);
    free(b.data);
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(e, &h, &ar, &k) || ar < 4u) return e;
    T *ck[6] = {txt, rc_bridge_mk_expr0(cs_py_None), k[ar - 4u], k[ar - 3u], k[ar - 2u], k[ar - 1u]};
    return rc_bridge_mk_expr_id(cs_py_Constant, 6u, ck);
}

static T *cc_fa_opt(T *e) { return cc_is_none(e) ? e : cc_ann_text(e); }

static T *cc_fa_arg(T *a) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(a, &h, &ar, &k) && h == cs_py_arg && ar == 7u) {
        T *nk[7]; memcpy(nk, k, sizeof nk);
        nk[1] = cc_fa_opt(k[1]);
        return rc_bridge_mk_expr_id(cs_py_arg, 7u, nk);
    }
    return a;
}

static T *cc_fa_args(T *as) {
    T *hd = NULL, *tl = NULL;
    if (!cc_uncons(as, &hd, &tl)) return as;
    return cc_lcons(cc_fa_arg(hd), cc_fa_args(tl));
}

static T *cc_fa_arguments(T *a) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(a, &h, &ar, &k) || h != cs_py_arguments || ar != 7u) return a;
    T *nk[7] = {cc_fa_args(k[0]), cc_fa_args(k[1]), cc_fa_arg(k[2]),
                cc_fa_args(k[3]), k[4], cc_fa_arg(k[5]), k[6]};
    return rc_bridge_mk_expr_id(cs_py_arguments, 7u, nk);
}

static T *cc_fa_stmts(T *ss, bool mark);

static T *cc_fa_handlers(T *hs, bool mark) {
    T *hd = NULL, *tl = NULL;
    if (!cc_uncons(hs, &hd, &tl)) return hs;
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_ExceptHandler && ar == 7u) {
        T *nk[7]; memcpy(nk, k, sizeof nk); nk[2] = cc_fa_stmts(k[2], mark);
        hd = rc_bridge_mk_expr_id(cs_py_ExceptHandler, 7u, nk);
    }
    return cc_lcons(hd, cc_fa_handlers(tl, mark));
}

static T *cc_fa_cases(T *cs, bool mark) {
    T *hd = NULL, *tl = NULL;
    if (!cc_uncons(cs, &hd, &tl)) return cs;
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_match_case && ar == 3u)
        hd = rc_bridge_mk_expr3(cs_py_match_case, k[0], k[1], cc_fa_stmts(k[2], mark));
    return cc_lcons(hd, cc_fa_cases(tl, mark));
}

static T *cc_fa_stmt(T *s, bool mark) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(s, &h, &ar, &k)) return s;
    if (h == cs_py_AnnAssign && ar == 8u) {
        T *nk[8]; memcpy(nk, k, sizeof nk);
        nk[1] = cc_ann_text(k[1]);
        if (mark) nk[3] = rc_bridge_mk_expr0(cc_int_eq(k[3], 0) ? cs_c_future_complex : cs_c_future);
        return rc_bridge_mk_expr_id(cs_py_AnnAssign, 8u, nk);
    }
    if ((h == cs_py_FunctionDef || h == cs_py_AsyncFunctionDef) && ar == 11u) {
        T *nk[11]; memcpy(nk, k, sizeof nk);
        nk[1] = cc_fa_arguments(k[1]); nk[2] = cc_fa_stmts(k[2], false); nk[4] = cc_fa_opt(k[4]);
        return rc_bridge_mk_expr_id(h, 11u, nk);
    }
    if (h == cs_py_ClassDef && ar == 10u) {
        T *nk[10]; memcpy(nk, k, sizeof nk); nk[3] = cc_fa_stmts(k[3], true);
        return rc_bridge_mk_expr_id(h, 10u, nk);
    }
    if ((h == cs_py_For || h == cs_py_AsyncFor) && ar == 9u) {
        T *nk[9]; memcpy(nk, k, sizeof nk);
        nk[2] = cc_fa_stmts(k[2], mark); nk[3] = cc_fa_stmts(k[3], mark);
        return rc_bridge_mk_expr_id(h, 9u, nk);
    }
    if ((h == cs_py_While || h == cs_py_If) && ar == 7u) {
        T *nk[7]; memcpy(nk, k, sizeof nk);
        nk[1] = cc_fa_stmts(k[1], mark); nk[2] = cc_fa_stmts(k[2], mark);
        return rc_bridge_mk_expr_id(h, 7u, nk);
    }
    if ((h == cs_py_With || h == cs_py_AsyncWith) && ar == 7u) {
        T *nk[7]; memcpy(nk, k, sizeof nk); nk[1] = cc_fa_stmts(k[1], mark);
        return rc_bridge_mk_expr_id(h, 7u, nk);
    }
    if (h == cs_py_Match && ar == 6u) {
        T *nk[6]; memcpy(nk, k, sizeof nk); nk[1] = cc_fa_cases(k[1], mark);
        return rc_bridge_mk_expr_id(h, 6u, nk);
    }
    if ((h == cs_py_Try || h == cs_py_TryStar) && ar == 8u) {
        T *nk[8]; memcpy(nk, k, sizeof nk);
        nk[0] = cc_fa_stmts(k[0], mark); nk[1] = cc_fa_handlers(k[1], mark);
        nk[2] = cc_fa_stmts(k[2], mark); nk[3] = cc_fa_stmts(k[3], mark);
        return rc_bridge_mk_expr_id(h, 8u, nk);
    }
    return s;
}

static T *cc_fa_stmts(T *ss, bool mark) {
    T *hd = NULL, *tl = NULL;
    if (!cc_uncons(ss, &hd, &tl)) return ss;
    return cc_lcons(cc_fa_stmt(hd, mark), cc_fa_stmts(tl, mark));
}

static bool cc_has_future_annotations(T *body) {
    T *cur = body;
    T *hd = NULL, *tl = NULL;
    if (cc_uncons(cur, &hd, &tl)) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_Expr && ar == 5u) {
            SymbolId ch; uint32_t car; T *const *ck;
            if (rc_bridge_is_expr(k[0], &ch, &car, &ck) && ch == cs_py_Constant && car == 6u && cc_is_str(ck[0]))
                cur = tl;
        }
    }
    while (cc_uncons(cur, &hd, &tl)) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_ImportFrom && ar == 8u &&
            cc_str_eq(k[0], "__future__") && cc_int_eq(k[2], 0) && cc_int_eq(k[3], 0)) {
            T *ah = NULL, *at = NULL;
            for (T *ac = k[1]; cc_uncons(ac, &ah, &at); ac = at) {
                SymbolId ah2; uint32_t aar; T *const *ak;
                if (rc_bridge_is_expr(ah, &ah2, &aar, &ak) && ah2 == cs_py_alias && aar == 6u &&
                    cc_str_eq(ak[0], "annotations"))
                    return true;
            }
            cur = tl;
        } else break;
    }
    return false;
}

static T *cc_future_module(T *m) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(m, &h, &ar, &k) && h == cs_py_Module && ar == 2u && cc_has_future_annotations(k[0]))
        return rc_bridge_mk_expr2(cs_py_Module, cc_fa_stmts(k[0], true), k[1]);
    return m;
}

/* 4. import-modes (PEP 810 lazy imports) */
static T *cc_im_stmts(T *ss, bool in_handler);

static T *cc_im_mark(T *lz, bool in_handler, bool star) {
    if (cc_int_eq(lz, 1)) return rc_bridge_mk_expr0(cs_c_imp_lazy);
    if (in_handler || star) return lz;
    return rc_bridge_mk_expr0(cs_c_imp_maybe);
}

static bool cc_is_star_import(T *as) {
    T *hd = NULL, *tl = NULL;
    if (cc_uncons(as, &hd, &tl)) {
        SymbolId h; uint32_t ar; T *const *k;
        if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_alias && ar == 6u && cc_str_eq(k[0], "*"))
            return true;
    }
    return false;
}

static T *cc_im_handlers(T *hs) {
    T *hd = NULL, *tl = NULL;
    if (!cc_uncons(hs, &hd, &tl)) return hs;
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_ExceptHandler && ar == 7u) {
        T *nk[7]; memcpy(nk, k, sizeof nk); nk[2] = cc_im_stmts(k[2], true);
        hd = rc_bridge_mk_expr_id(cs_py_ExceptHandler, 7u, nk);
    }
    return cc_lcons(hd, cc_im_handlers(tl));
}

static T *cc_im_cases(T *cs, bool in_handler) {
    T *hd = NULL, *tl = NULL;
    if (!cc_uncons(cs, &hd, &tl)) return cs;
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(hd, &h, &ar, &k) && h == cs_py_match_case && ar == 3u)
        hd = rc_bridge_mk_expr3(cs_py_match_case, k[0], k[1], cc_im_stmts(k[2], in_handler));
    return cc_lcons(hd, cc_im_cases(tl, in_handler));
}

static T *cc_im_stmt(T *s, bool in_handler) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(s, &h, &ar, &k)) return s;
    if (h == cs_py_Import && ar == 6u) {
        T *nk[6]; memcpy(nk, k, sizeof nk); nk[1] = cc_im_mark(k[1], in_handler, false);
        return rc_bridge_mk_expr_id(h, 6u, nk);
    }
    if (h == cs_py_ImportFrom && ar == 8u) {
        T *nk[8]; memcpy(nk, k, sizeof nk); nk[3] = cc_im_mark(k[3], in_handler, cc_is_star_import(k[1]));
        return rc_bridge_mk_expr_id(h, 8u, nk);
    }
    if ((h == cs_py_For || h == cs_py_AsyncFor) && ar == 9u) {
        T *nk[9]; memcpy(nk, k, sizeof nk);
        nk[2] = cc_im_stmts(k[2], in_handler); nk[3] = cc_im_stmts(k[3], in_handler);
        return rc_bridge_mk_expr_id(h, 9u, nk);
    }
    if ((h == cs_py_While || h == cs_py_If) && ar == 7u) {
        T *nk[7]; memcpy(nk, k, sizeof nk);
        nk[1] = cc_im_stmts(k[1], in_handler); nk[2] = cc_im_stmts(k[2], in_handler);
        return rc_bridge_mk_expr_id(h, 7u, nk);
    }
    if ((h == cs_py_With || h == cs_py_AsyncWith) && ar == 7u) {
        T *nk[7]; memcpy(nk, k, sizeof nk); nk[1] = cc_im_stmts(k[1], in_handler);
        return rc_bridge_mk_expr_id(h, 7u, nk);
    }
    if (h == cs_py_Match && ar == 6u) {
        T *nk[6]; memcpy(nk, k, sizeof nk); nk[1] = cc_im_cases(k[1], in_handler);
        return rc_bridge_mk_expr_id(h, 6u, nk);
    }
    if ((h == cs_py_Try || h == cs_py_TryStar) && ar == 8u) {
        bool else_in = cc_is_head0(k[3], cs_LNil) ? in_handler : true;
        T *nk[8]; memcpy(nk, k, sizeof nk);
        nk[0] = cc_im_stmts(k[0], true);
        nk[1] = cc_im_handlers(k[1]);
        nk[2] = cc_im_stmts(k[2], else_in);
        nk[3] = cc_im_stmts(k[3], in_handler);
        return rc_bridge_mk_expr_id(h, 8u, nk);
    }
    return s;
}

static T *cc_im_stmts(T *ss, bool in_handler) {
    T *hd = NULL, *tl = NULL;
    if (!cc_uncons(ss, &hd, &tl)) return ss;
    return cc_lcons(cc_im_stmt(hd, in_handler), cc_im_stmts(tl, in_handler));
}

static T *cc_import_modes(T *m) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(m, &h, &ar, &k) && h == cs_py_Module && ar == 2u)
        return rc_bridge_mk_expr2(cs_py_Module, cc_im_stmts(k[0], false), k[1]);
    return m;
}

/* 5. Post-Core scan: diagnostics, without-warnings, first-error, merge-const-sets, with-file */
typedef struct {
    CcVec warnings;
    T *first_err;
    bool has_warning;
    bool has_const_set;
} CcDiagScan;

static void cc_scan_core(T *t, CcDiagScan *d) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(t, &h, &ar, &k)) {
        if (h == cs_c_syntax_warning) {
            d->has_warning = true;
            if (!d->first_err) cc_vec_push(&d->warnings, t);
            return;
        }
        if (h == cs_c_syntax_error) {
            if (!d->first_err) d->first_err = t;
            return;
        }
        if (h == cs_c_const_set) d->has_const_set = true;
        for (uint32_t i = 0; i < ar; i++) cc_scan_core(k[i], d);
        return;
    }
    if (RC_IS_HEAP(t) && !(t->flags & RC_FLAG_BYTES) && t->tag == (uint16_t)rc_bridge_c_expression) {
        for (uint32_t i = 0; i < t->n; i++) cc_scan_core(t->k[i], d);
    }
}

static T *cc_without_warnings(T *t) {
    T *hd = NULL, *tl = NULL;
    if (cc_uncons(t, &hd, &tl)) {
        SymbolId hh; uint32_t har; T *const *hk;
        if (rc_bridge_is_expr(hd, &hh, &har, &hk) && hh == cs_c_syntax_warning && har == 5u)
            return cc_without_warnings(tl);
    }
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(t, &h, &ar, &k)) {
        if (ar == 0u) return t;
        T *stack_b[16];
        T **nk = ar <= 16u ? stack_b : (T **)malloc((size_t)ar * sizeof(T *));
        bool changed = false;
        for (uint32_t i = 0; i < ar; i++) {
            nk[i] = cc_without_warnings(k[i]);
            if (nk[i] != k[i]) changed = true;
        }
        T *res = changed ? rc_bridge_mk_expr_id(h, ar, nk) : t;
        if (nk != stack_b) free(nk);
        return res;
    }
    if (RC_IS_HEAP(t) && !(t->flags & RC_FLAG_BYTES) && t->tag == (uint16_t)rc_bridge_c_expression && t->n > 0u) {
        T *stack_b[16];
        T **nk = t->n <= 16u ? stack_b : (T **)malloc((size_t)t->n * sizeof(T *));
        bool changed = false;
        for (uint32_t i = 0; i < t->n; i++) {
            nk[i] = cc_without_warnings(t->k[i]);
            if (nk[i] != t->k[i]) changed = true;
        }
        T *res = changed ? rc_mkv(t->tag, t->n, nk) : t;
        if (nk != stack_b) free(nk);
        return res;
    }
    return t;
}

/* Constant-set cache merging (matches _PyCode_ConstantKey / merge-const-sets) */
static bool cc_exact_const_eq(const T *a, const T *b) {
    if (a == b) return true;
    double fa, fb;
    bool ia = rc_atoms_float_of(a, &fa), ib = rc_atoms_float_of(b, &fb);
    if (ia || ib) {
        if (!ia || !ib) return false;
        uint64_t ua, ub;
        memcpy(&ua, &fa, sizeof ua);
        memcpy(&ub, &fb, sizeof ub);
        return ua == ub; /* distinguishes -0.0 from 0.0 and matches NaN bit patterns like (repr) */
    }
    SymbolId ha, hb; uint32_t aa, ab; T *const *ka, *const *kb;
    if (rc_bridge_is_expr(a, &ha, &aa, &ka) && rc_bridge_is_expr(b, &hb, &ab, &kb)) {
        if (ha != hb || aa != ab) return false;
        for (uint32_t i = 0; i < aa; i++) if (!cc_exact_const_eq(ka[i], kb[i])) return false;
        return true;
    }
    return rc_atoms_equal(a, b);
}

typedef struct { CcVec keys; T *vs; bool rebuilt; } CcConstSetEntry;

static void cc_const_keys(T *vs, CcVec *keys_out) {
    CcVec seen = {0};
    T *hd = NULL, *tl = NULL;
    for (T *cur = vs; cc_uncons(cur, &hd, &tl); cur = tl) {
        T *sk = cc_const_key(hd);
        if (!sk) continue;
        if (!cc_vec_has(&seen, sk)) {
            cc_vec_push(&seen, sk);
            cc_vec_push(keys_out, hd);
        }
    }
    free(seen.items);
}

static bool cc_same_const_keys(const CcVec *a, const CcVec *b) {
    if (a->len != b->len) return false;
    for (size_t i = 0; i < a->len; i++) {
        bool found = false;
        for (size_t j = 0; j < b->len; j++) {
            if (cc_exact_const_eq(a->items[i], b->items[j])) { found = true; break; }
        }
        if (!found) return false;
    }
    return true;
}

static bool cc_set_rebuilds(T *vs) {
    T *hd = NULL, *tl = NULL;
    for (T *cur = vs; cc_uncons(cur, &hd, &tl); cur = tl) {
        const char *s; size_t n;
        if (rc_bridge_str_of(hd, &s, &n) && cc_is_interned(s, n)) return true;
    }
    return false;
}

static void cc_const_sets_of_unit(T *code, CcVec *out);

static void cc_cs_walk(T *t, CcVec *nested, CcVec *own) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(t, &h, &ar, &k)) {
        if (h == cs_c_const_set && ar == 1u) { cc_vec_push(own, k[0]); return; }
        if (h == cs_c_code && ar == 9u) { cc_const_sets_of_unit(t, nested); return; }
        for (uint32_t i = 0; i < ar; i++) cc_cs_walk(k[i], nested, own);
        return;
    }
    if (RC_IS_HEAP(t) && !(t->flags & RC_FLAG_BYTES) && t->tag == (uint16_t)rc_bridge_c_expression) {
        for (uint32_t i = 0; i < t->n; i++) cc_cs_walk(t->k[i], nested, own);
    }
}

static void cc_const_sets_of_unit(T *code, CcVec *out) {
    SymbolId h; uint32_t ar; T *const *k;
    if (!rc_bridge_is_expr(code, &h, &ar, &k)) return;
    CcVec nested = {0}, own = {0};
    for (uint32_t i = 0; i < ar; i++) cc_cs_walk(k[i], &nested, &own);
    for (size_t i = 0; i < nested.len; i++) cc_vec_push(out, nested.items[i]);
    for (size_t i = 0; i < own.len; i++) cc_vec_push(out, own.items[i]);
    free(nested.items); free(own.items);
}

static T *cc_canon_const_sets(T *t, CcConstSetEntry *tbl, size_t ntbl) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(t, &h, &ar, &k)) {
        if (h == cs_c_const_set && ar == 1u) {
            CcVec ks = {0};
            cc_const_keys(k[0], &ks);
            for (size_t i = 0; i < ntbl; i++) {
                if (cc_same_const_keys(&ks, &tbl[i].keys)) {
                    free(ks.items);
                    return rc_bridge_mk_expr1(tbl[i].rebuilt ? cs_c_const_set_rebuilt : cs_c_const_set, tbl[i].vs);
                }
            }
            free(ks.items);
            return t;
        }
        if (ar == 0u) return t;
        T *stack_b[16];
        T **nk = ar <= 16u ? stack_b : (T **)malloc((size_t)ar * sizeof(T *));
        bool changed = false;
        for (uint32_t i = 0; i < ar; i++) {
            nk[i] = cc_canon_const_sets(k[i], tbl, ntbl);
            if (nk[i] != k[i]) changed = true;
        }
        T *res = changed ? rc_bridge_mk_expr_id(h, ar, nk) : t;
        if (nk != stack_b) free(nk);
        return res;
    }
    if (RC_IS_HEAP(t) && !(t->flags & RC_FLAG_BYTES) && t->tag == (uint16_t)rc_bridge_c_expression && t->n > 0u) {
        T *stack_b[16];
        T **nk = t->n <= 16u ? stack_b : (T **)malloc((size_t)t->n * sizeof(T *));
        bool changed = false;
        for (uint32_t i = 0; i < t->n; i++) {
            nk[i] = cc_canon_const_sets(t->k[i], tbl, ntbl);
            if (nk[i] != t->k[i]) changed = true;
        }
        T *res = changed ? rc_mkv(t->tag, t->n, nk) : t;
        if (nk != stack_b) free(nk);
        return res;
    }
    return t;
}

static T *cc_merge_const_sets(T *code) {
    CcVec regs = {0};
    cc_const_sets_of_unit(code, &regs);
    if (regs.len == 0u) { free(regs.items); return code; }
    CcConstSetEntry *tbl = (CcConstSetEntry *)calloc(regs.len, sizeof(CcConstSetEntry));
    size_t ntbl = 0;
    bool any_merged = false, any_rebuilt = false;
    for (size_t i = 0; i < regs.len; i++) {
        CcVec ks = {0};
        cc_const_keys(regs.items[i], &ks);
        size_t hit = ntbl;
        for (size_t j = 0; j < ntbl; j++) {
            if (cc_same_const_keys(&ks, &tbl[j].keys)) { hit = j; break; }
        }
        if (hit == ntbl) {
            bool rb = cc_set_rebuilds(regs.items[i]);
            tbl[ntbl++] = (CcConstSetEntry){ks, regs.items[i], rb};
            if (rb) any_rebuilt = true;
        } else {
            free(ks.items);
            if (!rc_atoms_equal(tbl[hit].vs, regs.items[i])) any_merged = true;
        }
    }
    T *res = (any_merged || any_rebuilt) ? cc_canon_const_sets(code, tbl, ntbl) : code;
    for (size_t i = 0; i < ntbl; i++) free(tbl[i].keys.items);
    free(tbl);
    free(regs.items);
    return res;
}

static T *cc_with_file(T *t, T *file) {
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(t, &h, &ar, &k)) {
        if (h == cs_c_code && ar == 9u) {
            SymbolId lh; uint32_t lar; T *const *lk;
            T *src = k[8];
            if (rc_bridge_is_expr(k[8], &lh, &lar, &lk) && lh == cs_c_line && lar == 1u)
                src = rc_bridge_mk_expr2(cs_c_src, file, lk[0]);
            T *nk[9] = {k[0], k[1], k[2], k[3], k[4], k[5], k[6], cc_with_file(k[7], file), src};
            return rc_bridge_mk_expr_id(cs_c_code, 9u, nk);
        }
        if (ar == 0u) return t;
        T *stack_b[16];
        T **nk = ar <= 16u ? stack_b : (T **)malloc((size_t)ar * sizeof(T *));
        bool changed = false;
        for (uint32_t i = 0; i < ar; i++) {
            nk[i] = cc_with_file(k[i], file);
            if (nk[i] != k[i]) changed = true;
        }
        T *res = changed ? rc_bridge_mk_expr_id(h, ar, nk) : t;
        if (nk != stack_b) free(nk);
        return res;
    }
    if (RC_IS_HEAP(t) && !(t->flags & RC_FLAG_BYTES) && t->tag == (uint16_t)rc_bridge_c_expression && t->n > 0u) {
        T *stack_b[16];
        T **nk = t->n <= 16u ? stack_b : (T **)malloc((size_t)t->n * sizeof(T *));
        bool changed = false;
        for (uint32_t i = 0; i < t->n; i++) {
            nk[i] = cc_with_file(t->k[i], file);
            if (nk[i] != t->k[i]) changed = true;
        }
        T *res = changed ? rc_mkv(t->tag, t->n, nk) : t;
        if (nk != stack_b) free(nk);
        return res;
    }
    return t;
}

/* ── Public C entrypoints ───────────────────────────────────────────────── */

static void py_core_prepare(Arena *arena) {
    static RC_HEAP_LOCAL bool heap_ready = false;
    if (!heap_ready) { rc_runtime_init(0); heap_ready = true; }
    py_core_init();
    rc_runtime_reset();
    py_core_cur_arena = arena;
}

Atom *cetta_py_core_rewrite(Arena *arena, const Atom *input) {
    py_core_prepare(arena);
    if (py_core_entry_j < 0) return NULL;
    T *arg = rc_bridge_from_atom(input);
    T *args[1] = {arg};
    T *ans = rc_call(py_core_entry_j, args);
    py_core_cur_arena = NULL;
    if (!ans) return NULL;
    return rc_bridge_to_atom(arena, ans);
}

Atom *cetta_py_finally_warnings(Arena *arena, const Atom *ast) {
    py_core_prepare(arena);
    T *t = rc_bridge_from_atom(ast);
    CcVec acc = {0};
    SymbolId h; uint32_t ar; T *const *k;
    if (rc_bridge_is_expr(t, &h, &ar, &k) && h == cs_py_Module && ar == 2u)
        cc_fw_stmts(k[0], NULL, &acc);
    Atom *res;
    if (acc.len == 0u) {
        res = atom_expr(arena, NULL, 0u);
    } else {
        Atom **elems = (Atom **)arena_alloc(arena, acc.len * sizeof(Atom *));
        for (size_t i = 0; i < acc.len; i++) elems[i] = rc_bridge_to_atom(arena, acc.items[i]);
        res = atom_expr(arena, elems, (CettaExprIndex)acc.len);
    }
    free(acc.items);
    py_core_cur_arena = NULL;
    return res;
}

Atom *cetta_py_core_of(Arena *arena, const Atom *ast_atom, const Atom *table_atom,
                       const Atom *file_atom, Atom **extra_warnings_out) {
    if (extra_warnings_out) *extra_warnings_out = NULL;
    py_core_prepare(arena);
    if (py_core_entry_j < 0) { py_core_cur_arena = NULL; return NULL; }

    T *ast = rc_bridge_from_atom(ast_atom);
    T *table = rc_bridge_from_atom(table_atom);
    T *file = rc_bridge_from_atom(file_atom);

    /* 1. Intern module AST names before code objects are built */
    cc_intern_names_walk(ast);

    /* 2. Future annotations + lazy import modes */
    T *fm = cc_import_modes(cc_future_module(ast));

    /* 3. Run rulec-compiled Core.module: (CModule fm table) */
    T *input = rc_bridge_mk_expr2(cs_CModule, fm, table);
    T *args[1] = {input};
    T *code = rc_call(py_core_entry_j, args);
    if (!code) { py_core_cur_arena = NULL; return NULL; }

    /* 4. Single-pass scan for warnings, first error, and const-sets */
    CcDiagScan scan = {0};
    cc_scan_core(code, &scan);

    if (extra_warnings_out && scan.warnings.len > 0u) {
        Atom **we = (Atom **)arena_alloc(arena, scan.warnings.len * sizeof(Atom *));
        for (size_t i = 0; i < scan.warnings.len; i++)
            we[i] = rc_bridge_to_atom(arena, scan.warnings.items[i]);
        *extra_warnings_out = atom_expr(arena, we, (CettaExprIndex)scan.warnings.len);
    }
    free(scan.warnings.items);

    T *code1 = scan.has_warning ? cc_without_warnings(code) : code;

    if (scan.first_err) {
        SymbolId eh; uint32_t ear; T *const *ek;
        if (rc_bridge_is_expr(scan.first_err, &eh, &ear, &ek) && eh == cs_c_syntax_error && ear == 5u) {
            T *se = rc_bridge_mk_expr_id(cs_python_syntax_error, 5u, ek);
            T *err = rc_bridge_mk_expr2(cs_Error, rc_bridge_mk_expr0(cs_python_core), se);
            Atom *res = rc_bridge_to_atom(arena, err);
            py_core_cur_arena = NULL;
            return res;
        }
    }

    T *code2 = scan.has_const_set ? cc_merge_const_sets(code1) : code1;

    SymbolId ch; uint32_t car; T *const *ck;
    if (rc_bridge_is_expr(code2, &ch, &car, &ck) && ch == cs_c_code) {
        cc_intern_constants_walk(code2);
        code2 = cc_with_file(code2, file);
    }

    Atom *res = rc_bridge_to_atom(arena, code2);
    py_core_cur_arena = NULL;
    return res;
}
