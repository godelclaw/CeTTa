/* py_core_instance.c - Python's Core.module compiled to C via rulec
 * (runtime/generated/python/core_v1.generated.c), hosted in an isolated rulec
 * instance (tools/rulec/instance_names.sh) with native C host capabilities. */
#include "runtime/generated/python/core_v1_names.h"
#define RC_THREAD_HEAP
#include "native/rule_runtime/rc_rt.c"
#include "native/rule_components/rc_atoms.c"
#include "runtime/generated/python/core_v1.generated.c"
#include "native/rule_components/rc_cetta_bridge.h"
#include "native/python/py_core_host.c"
