#ifndef CETTA_LIBRARY_GROUP_H
#define CETTA_LIBRARY_GROUP_H
#include "call_outcome.h"
#include "space.h"
bool cetta_group_sum_call(Arena *arena, Atom *head, Atom **args,
    uint32_t nargs, CettaCallOutcome *out);
bool cetta_key_factorize_call(Space *space, Arena *arena, Atom *head, Atom **args,
    uint32_t nargs, CettaCallOutcome *out);
/* (__cetta_lib_list_gather ENTRIES KEY VALUE): ((List:Group KEY (VALUE ...)) ...). */
bool cetta_list_gather_call(Arena *arena, Atom *head, Atom **args,
    uint32_t nargs, CettaCallOutcome *out);
#endif
