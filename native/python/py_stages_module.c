/* py_stages_module.c - CeTTa native module bridging lib/python_stages.metta
 * (__cetta_lib_pystage_*) to the rulec-compiled Ast, Scope, and Core stages. */
#include "native/python/py_compiled_stages.h"
#ifndef CETTA_PYTHON_V1_FRONTEND_ONLY
#include "native/mutstore/mutstore.h"
#endif

#include "src/space.h"

#include <stdlib.h>
#include <string.h>

static Atom *py_stages_error(Arena *a, Atom *head, const char *msg) {
    return atom_error(a, head, atom_string(a, msg));
}

static Atom *py_stages_ok(Arena *a, Atom *val) {
    return atom_expr2(a, atom_symbol(a, "py-stage:ok"), val);
}

static Atom *py_stages_none(Arena *a) {
    Atom *e = atom_symbol(a, "py-stage:none");
    return atom_expr(a, &e, 1u);
}

bool cetta_py_stages_module_call(struct CettaLibraryContext *ctx,
                                 struct Space *space,
                                 Arena *arena,
                                 Atom *head,
                                 Atom **args,
                                 uint32_t nargs,
                                 CettaCallOutcome *out) {
    (void)ctx;
    (void)space;
    if (!head || head->kind != ATOM_SYMBOL) return false;
    const char *name = atom_name_cstr(head);
    static const char prefix[] = "__cetta_lib_pystage_";
    if (strncmp(name, prefix, sizeof(prefix) - 1u) != 0) return false;
    const char *op = name + sizeof(prefix) - 1u;

    if (strcmp(op, "ast-rewrite") == 0) {
        if (nargs != 1u) {
            *out = cetta_call_completed_value(py_stages_error(arena, head, "ast-rewrite expects 1 argument"));
            return true;
        }
        Atom *res = cetta_py_ast_rewrite(arena, args[0]);
        *out = cetta_call_completed_value(res ? py_stages_ok(arena, res) : py_stages_none(arena));
        return true;
    }
    if (strcmp(op, "scope-rewrite") == 0) {
        if (nargs != 1u) {
            *out = cetta_call_completed_value(py_stages_error(arena, head, "scope-rewrite expects 1 argument"));
            return true;
        }
        Atom *res = cetta_py_scope_rewrite(arena, args[0]);
        *out = cetta_call_completed_value(res ? py_stages_ok(arena, res) : py_stages_none(arena));
        return true;
    }
    if (strcmp(op, "core-rewrite") == 0) {
        if (nargs != 1u) {
            *out = cetta_call_completed_value(py_stages_error(arena, head, "core-rewrite expects 1 argument"));
            return true;
        }
        Atom *res = cetta_py_core_rewrite(arena, args[0]);
        *out = cetta_call_completed_value(res ? py_stages_ok(arena, res) : py_stages_none(arena));
        return true;
    }
    if (strcmp(op, "finally-warnings") == 0) {
        if (nargs != 1u) {
            *out = cetta_call_completed_value(py_stages_error(arena, head, "finally-warnings expects 1 argument"));
            return true;
        }
        Atom *ws = cetta_py_finally_warnings(arena, args[0]);
        *out = cetta_call_completed_value(ws ? ws : atom_expr(arena, NULL, 0u));
        return true;
    }
    if (strcmp(op, "core-of") == 0) {
        if (nargs != 3u) {
            *out = cetta_call_completed_value(py_stages_error(arena, head, "core-of expects ast, table, file"));
            return true;
        }
        Atom *extra_ws = NULL;
        Atom *res = cetta_py_core_of(arena, args[0], args[1], args[2], &extra_ws);
        if (!res) {
            *out = cetta_call_completed_value(py_stages_none(arena));
            return true;
        }
        Atom *ws_atom = extra_ws ? extra_ws : atom_expr(arena, NULL, 0u);
        *out = cetta_call_completed_value(atom_expr3(arena, atom_symbol(arena, "py-stage:core-result"), res, ws_atom));
        return true;
    }
    if (strcmp(op, "image-rows") == 0) {
#ifdef CETTA_PYTHON_V1_FRONTEND_ONLY
        *out = cetta_call_completed_value(
            py_stages_error(arena, head, "this build supplies Python source compilation stages only"));
        return true;
#else
        /* A heap snapshot (an image the image and lib-image stages write)
         * as rows (mutstore_rows): the lanes share one image format, and a
         * lane that keeps its heap in spaces builds it from them. */
        if (nargs != 1u || args[0]->kind != ATOM_GROUNDED ||
            args[0]->ground.gkind != GV_STRING) {
            *out = cetta_call_completed_value(py_stages_error(arena, head, "image-rows expects a path"));
            return true;
        }
        char err[256] = {0};
        size_t len = args[0]->ground.slen;
        char *path = malloc(len + 1u);
        if (path) {
            memcpy(path, args[0]->ground.sval, len);
            path[len] = '\0';
        }
        CettaMutStore *st = path ? mutstore_load_file(path, err, sizeof err) : NULL;
        free(path);
        Atom *rows = st ? mutstore_rows(arena, st) : NULL;
        mutstore_free(st);
        *out = cetta_call_completed_value(
            rows ? rows : py_stages_error(arena, head, err[0] ? err : "out of memory reading the image"));
        return true;
#endif
    }
    return false;
}
