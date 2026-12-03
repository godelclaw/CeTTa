#ifndef CETTA_PY_COMPILED_STAGES_H
#define CETTA_PY_COMPILED_STAGES_H

#include "src/atom.h"
#include "src/call_outcome.h"

struct CettaLibraryContext;
struct Space;

/* Compiled rulec GSLT stage entrypoints for langdef/python/.
 * Each stage runs its rulec-compiled C module in its own isolated instance
 * (tools/rulec/instance_names.sh), bridged through rc_cetta_bridge.h.
 * Returns the rewritten Atom in `arena`, or NULL if the stage has no answer. */
Atom *cetta_py_ast_rewrite(Arena *arena, const Atom *input);
Atom *cetta_py_scope_rewrite(Arena *arena, const Atom *input);
Atom *cetta_py_core_rewrite(Arena *arena, const Atom *input);

/* Core stage pre/post passes running in C directly over the rulec heap:
 * - cetta_py_finally_warnings: PEP 765 finally-exit SyntaxWarnings (flat list).
 * - cetta_py_core_of: runs intern-names, future-annotations, import-modes,
 *   rulec Core.module, core-warnings, without-warnings, first-error,
 *   merge-const-sets, intern-constants, and with-file in a single C pass.
 *   Sets *extra_warnings_out to the flat list of codegen warnings (or NULL). */
Atom *cetta_py_finally_warnings(Arena *arena, const Atom *ast);
Atom *cetta_py_core_of(Arena *arena, const Atom *ast, const Atom *table,
                       const Atom *file_atom, Atom **extra_warnings_out);

#ifndef CETTA_PYTHON_V1_FRONTEND_ONLY
/* Compiled Lower.module Core-IR -> ISO C11 lowering output. */
typedef struct {
    char *c_source;
    size_t c_len;
    Atom **consts;
    size_t consts_len;
    Atom **spans;
    size_t spans_len;
    bool ok;
} PyLoweredModule;

bool cetta_py_lower_module(Atom *core_code, PyLoweredModule *out);

/* Compiled Machine.module + native MachineHost execution and full in-process
 * --lang python pipeline (ast / scope / core / run). */
int cetta_py_run_code(Arena *arena, const Atom *core_code,
                      const char *source_path, const char *langdef_dir);
int cetta_py_pipeline_run(const char *manifest_path, const char *source_path,
                          const char *stage);
#endif /* CETTA_PYTHON_V1_FRONTEND_ONLY */

/* CeTTa native module dispatch for lib/python_stages.metta (__cetta_lib_pystage_*). */
bool cetta_py_stages_module_call(struct CettaLibraryContext *ctx,
                                 struct Space *space,
                                 Arena *arena,
                                 Atom *head,
                                 Atom **args,
                                 uint32_t nargs,
                                 CettaCallOutcome *out);

#endif /* CETTA_PY_COMPILED_STAGES_H */
