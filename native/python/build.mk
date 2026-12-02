# Compile-only Python 3.15 GSLT frontend stages (Ast.module, Scope.module,
# Core.module) generated via CeTTa's generic rulec C target and validated by
# rulec_validate.  Each stage compiles into an isolated rulec instance
# (tools/rulec/instance_names.sh) linked into CeTTa as the native module
# "python_stages" (lib/python_stages.metta).  No Python execution machine or
# Core-to-C lowering target is compiled or linked here.

PYTHON_GEN_C_DIR = runtime/generated/python
PYTHON_AST_NATIVE_C = $(PYTHON_GEN_C_DIR)/ast_v1.generated.c
PYTHON_AST_NATIVE_NAMES = $(PYTHON_GEN_C_DIR)/ast_v1_names.h
PYTHON_SCOPE_NATIVE_C = $(PYTHON_GEN_C_DIR)/scope_v1.generated.c
PYTHON_SCOPE_NATIVE_NAMES = $(PYTHON_GEN_C_DIR)/scope_v1_names.h
PYTHON_CORE_NATIVE_C = $(PYTHON_GEN_C_DIR)/core_v1.generated.c
PYTHON_CORE_NATIVE_NAMES = $(PYTHON_GEN_C_DIR)/core_v1_names.h
PYTHON_INTERNED_STRINGS_INC = $(PYTHON_GEN_C_DIR)/interned_strings_v1.inc

PYTHON_STAGE_COMMON_DEPS = native/python/py_compiled_stages.h \
	native/rule_runtime/rc_rt.c native/rule_runtime/rc_rt.h \
	native/rule_components/rc_atoms.c native/rule_components/rc_atoms.h \
	native/rule_components/rc_cetta_bridge.h

PYTHON_STAGES_SRC = native/python/py_ast_instance.c \
	native/python/py_scope_instance.c \
	native/python/py_core_instance.c \
	native/python/py_stages_module.c
SRC += $(PYTHON_STAGES_SRC)

.PRECIOUS: $(PYTHON_AST_NATIVE_C) $(PYTHON_AST_NATIVE_NAMES) \
	$(PYTHON_SCOPE_NATIVE_C) $(PYTHON_SCOPE_NATIVE_NAMES) \
	$(PYTHON_CORE_NATIVE_C) $(PYTHON_CORE_NATIVE_NAMES) \
	$(PYTHON_INTERNED_STRINGS_INC)

$(PYTHON_INTERNED_STRINGS_INC): langdef/python/interned_strings.metta native/python/build.mk
	@mkdir -p $(dir $@)
	@python3 -c 'import sys; pfx = "(py:interned "; vals = sorted({ln[len(pfx):-1] for ln in open(sys.argv[1]).read().splitlines() if ln.startswith(pfx) and ln.endswith(")")}); open(sys.argv[2], "w").write("static const char *const py_base_interned[] = {\n" + "".join("    " + v + ",\n" for v in vals) + "};\n")' $< $@.new
	@mv $@.new $@

$(PYTHON_AST_NATIVE_C): langdef/python/generated/ast_rules_v1.metta \
		langdef/python/AstHost.metta lib/host_terms.metta \
		$(LANGDEF_COMPILER_V1_BIN) $(RULEC_VALIDATE_BIN) native/python/build.mk
	@mkdir -p $(dir $@)
	@set -eu; \
	work=$$(mktemp -d "$(dir $@).ast.XXXXXX"); \
	trap 'rm -rf -- "$$work"' EXIT; \
	out="$$work/$(notdir $@)"; \
	$(LANGDEF_COMPILER_V1_BIN) petta-direct --target rulec \
		--source langdef/python/generated/ast_rules_v1.metta \
		--source langdef/python/AstHost.metta \
		--source lib/host_terms.metta \
		--closed-entry-mode python-ast:rewrite:10 --out "$$out" >/dev/null; \
	$(RULEC_VALIDATE_BIN) "$$out.wire" "$$out.dag" "$$out" >/dev/null; \
	for f in wire dag census bindings; do mv -- "$$out.$$f" "$@.$$f"; done; \
	mv -- "$$out" "$@"

$(PYTHON_AST_NATIVE_NAMES): native/python/py_ast_instance.c native/python/py_ast_host.c \
		$(PYTHON_AST_NATIVE_C) $(PYTHON_STAGE_COMMON_DEPS) $(BUILD_CONFIG_HEADER) tools/rulec/instance_names.sh native/python/build.mk
	@mkdir -p $(dir $@)
	@set -eu; \
	work=$$(mktemp -d "$(dir $@).astn.XXXXXX"); \
	trap 'rm -rf -- "$$work"' EXIT; \
	mkdir -p "$$work/$(dir $@)"; \
	cp "$(PYTHON_AST_NATIVE_C)" "$$work/$(PYTHON_AST_NATIVE_C)"; \
	sh tools/rulec/instance_names.sh native/python/py_ast_instance.c "$$work/$@" pyast_ "cetta_py_ast_rewrite" \
		-O0 -std=c11 -D_GNU_SOURCE -pthread -DCETTA_PYTHON_V1_FRONTEND_ONLY -DCETTA_MANAGED_SYMBOLS=$(ENABLE_MANAGED_SYMBOLS) -include $(BUILD_CONFIG_HEADER) $(GMP_CFLAGS) -I"$$work" -I. -Isrc >/dev/null; \
	mv -- "$$work/$@" "$@"

$(PYTHON_SCOPE_NATIVE_C): langdef/python/generated/scope_rules_v1.metta \
		langdef/python/ScopeHost.metta langdef/python/AstHost.metta \
		$(LANGDEF_COMPILER_V1_BIN) $(RULEC_VALIDATE_BIN) native/python/build.mk
	@mkdir -p $(dir $@)
	@set -eu; \
	work=$$(mktemp -d "$(dir $@).scope.XXXXXX"); \
	trap 'rm -rf -- "$$work"' EXIT; \
	out="$$work/$(notdir $@)"; \
	$(LANGDEF_COMPILER_V1_BIN) petta-direct --target rulec \
		--source langdef/python/generated/scope_rules_v1.metta \
		--source langdef/python/ScopeHost.metta \
		--source langdef/python/AstHost.metta \
		--closed-entry-mode python-scope:rewrite:10 --out "$$out" >/dev/null; \
	$(RULEC_VALIDATE_BIN) "$$out.wire" "$$out.dag" "$$out" >/dev/null; \
	for f in wire dag census bindings; do mv -- "$$out.$$f" "$@.$$f"; done; \
	mv -- "$$out" "$@"

$(PYTHON_SCOPE_NATIVE_NAMES): native/python/py_scope_instance.c native/python/py_scope_host.c \
		$(PYTHON_SCOPE_NATIVE_C) $(PYTHON_STAGE_COMMON_DEPS) $(BUILD_CONFIG_HEADER) tools/rulec/instance_names.sh native/python/build.mk
	@mkdir -p $(dir $@)
	@set -eu; \
	work=$$(mktemp -d "$(dir $@).scopen.XXXXXX"); \
	trap 'rm -rf -- "$$work"' EXIT; \
	mkdir -p "$$work/$(dir $@)"; \
	cp "$(PYTHON_SCOPE_NATIVE_C)" "$$work/$(PYTHON_SCOPE_NATIVE_C)"; \
	sh tools/rulec/instance_names.sh native/python/py_scope_instance.c "$$work/$@" pyscope_ "cetta_py_scope_rewrite" \
		-O0 -std=c11 -D_GNU_SOURCE -pthread -DCETTA_PYTHON_V1_FRONTEND_ONLY -DCETTA_MANAGED_SYMBOLS=$(ENABLE_MANAGED_SYMBOLS) -include $(BUILD_CONFIG_HEADER) $(GMP_CFLAGS) -I"$$work" -I. -Isrc >/dev/null; \
	mv -- "$$work/$@" "$@"

$(PYTHON_CORE_NATIVE_C): langdef/python/generated/core_rules_v1.metta \
		langdef/python/CoreHost.metta langdef/python/ScopeHost.metta langdef/python/AstHost.metta \
		$(LANGDEF_COMPILER_V1_BIN) $(RULEC_VALIDATE_BIN) native/python/build.mk
	@mkdir -p $(dir $@)
	@set -eu; \
	work=$$(mktemp -d "$(dir $@).core.XXXXXX"); \
	trap 'rm -rf -- "$$work"' EXIT; \
	out="$$work/$(notdir $@)"; \
	$(LANGDEF_COMPILER_V1_BIN) petta-direct --target rulec \
		--source langdef/python/generated/core_rules_v1.metta \
		--source langdef/python/CoreHost.metta \
		--source langdef/python/ScopeHost.metta \
		--source langdef/python/AstHost.metta \
		--closed-entry-mode python-core:rewrite:10 --out "$$out" >/dev/null; \
	$(RULEC_VALIDATE_BIN) "$$out.wire" "$$out.dag" "$$out" >/dev/null; \
	for f in wire dag census bindings; do mv -- "$$out.$$f" "$@.$$f"; done; \
	mv -- "$$out" "$@"

$(PYTHON_CORE_NATIVE_NAMES): native/python/py_core_instance.c native/python/py_core_host.c \
		$(PYTHON_CORE_NATIVE_C) $(PYTHON_INTERNED_STRINGS_INC) $(PYTHON_STAGE_COMMON_DEPS) \
		$(BUILD_CONFIG_HEADER) tools/rulec/instance_names.sh native/python/build.mk
	@mkdir -p $(dir $@)
	@set -eu; \
	work=$$(mktemp -d "$(dir $@).coren.XXXXXX"); \
	trap 'rm -rf -- "$$work"' EXIT; \
	mkdir -p "$$work/$(dir $@)"; \
	cp "$(PYTHON_CORE_NATIVE_C)" "$$work/$(PYTHON_CORE_NATIVE_C)"; \
	cp "$(PYTHON_INTERNED_STRINGS_INC)" "$$work/$(PYTHON_INTERNED_STRINGS_INC)"; \
	sh tools/rulec/instance_names.sh native/python/py_core_instance.c "$$work/$@" pycore_ \
		"cetta_py_core_rewrite cetta_py_finally_warnings cetta_py_core_of" \
		-O0 -std=c11 -D_GNU_SOURCE -pthread -DCETTA_PYTHON_V1_FRONTEND_ONLY -DCETTA_MANAGED_SYMBOLS=$(ENABLE_MANAGED_SYMBOLS) -include $(BUILD_CONFIG_HEADER) $(GMP_CFLAGS) -I"$$work" -I. -Isrc >/dev/null; \
	mv -- "$$work/$@" "$@"

$(foreach variant,o stage0.o runtime-stats.o,native/python/py_ast_instance.$(BUILD_OBJ_TAG).$(variant)): \
		$(PYTHON_AST_NATIVE_C) $(PYTHON_AST_NATIVE_NAMES) native/python/py_ast_host.c $(PYTHON_STAGE_COMMON_DEPS)
$(foreach variant,o stage0.o runtime-stats.o,native/python/py_scope_instance.$(BUILD_OBJ_TAG).$(variant)): \
		$(PYTHON_SCOPE_NATIVE_C) $(PYTHON_SCOPE_NATIVE_NAMES) native/python/py_scope_host.c $(PYTHON_STAGE_COMMON_DEPS)
$(foreach variant,o stage0.o runtime-stats.o,native/python/py_core_instance.$(BUILD_OBJ_TAG).$(variant)): \
		$(PYTHON_CORE_NATIVE_C) $(PYTHON_CORE_NATIVE_NAMES) $(PYTHON_INTERNED_STRINGS_INC) native/python/py_core_host.c $(PYTHON_STAGE_COMMON_DEPS)
