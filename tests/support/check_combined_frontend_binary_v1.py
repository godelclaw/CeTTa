#!/usr/bin/env python3
"""Focused qualification for the combined single-executable CeTTa build:
- Compile-only native Python AST/Scope/Core frontend (no execution/lowering machine, no libpython)
- Relocated frontend execution with the four Python stage source files and stock lib/
- Generic strict base64 codec (reusing C crypto codec) and packed little-endian f32 conversion
- Backward-compatibility check for lib/crypto NIP-44 callers
"""

from __future__ import annotations

import argparse
import base64
import math
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path


def run_cmd(cmd: list[str], cwd: Path | None = None, timeout: int = 120) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        cmd,
        cwd=str(cwd) if cwd else None,
        text=True,
        capture_output=True,
        timeout=timeout,
    )


def check_elf_and_symbols(cetta: Path, expect_chroma: bool) -> dict:
    readelf = run_cmd(["readelf", "-d", str(cetta)])
    if readelf.returncode != 0:
        raise AssertionError(f"readelf -d failed: {readelf.stderr}")
    needed = []
    runpaths = []
    for line in readelf.stdout.splitlines():
        if "(NEEDED)" in line:
            start = line.find("[")
            end = line.find("]", start + 1)
            if start >= 0 and end > start:
                needed.append(line[start + 1 : end])
        elif "(RUNPATH)" in line or "(RPATH)" in line:
            start = line.find("[")
            end = line.find("]", start + 1)
            if start >= 0 and end > start:
                runpaths.extend(p for p in line[start + 1 : end].split(":") if p)

    for forbidden in ("libpython", "libstdc++"):
        hits = [lib for lib in needed if forbidden in lib]
        if hits:
            raise AssertionError(f"forbidden dynamic dependency {forbidden}: {hits}")

    has_chroma = any("libchroma_native_c_abi" in lib for lib in needed)
    if expect_chroma and not has_chroma:
        raise AssertionError(f"expected libchroma_native_c_abi in NEEDED, got: {needed}")
    if expect_chroma:
        if "$ORIGIN" not in runpaths or "$ORIGIN/lib" not in runpaths:
            raise AssertionError(f"expected relative $ORIGIN and $ORIGIN/lib in RUNPATH, got: {runpaths}")
        abs_paths = [p for p in runpaths if p.startswith("/")]
        if abs_paths:
            raise AssertionError(f"unexpected absolute RUNPATH entries in relocatable binary: {abs_paths}")

    nm = run_cmd(["nm", str(cetta)])
    if nm.returncode != 0:
        raise AssertionError(f"nm failed: {nm.stderr}")
    defined_syms: set[str] = set()
    for line in nm.stdout.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[1] in ("T", "t", "D", "d", "B", "b", "R", "r"):
            defined_syms.add(parts[2])

    required = [
        "cetta_py_ast_rewrite",
        "cetta_py_scope_rewrite",
        "cetta_py_core_rewrite",
        "cetta_py_finally_warnings",
        "cetta_py_core_of",
        "cetta_py_stages_module_call",
    ]
    missing = [sym for sym in required if sym not in defined_syms]
    if missing:
        raise AssertionError(f"missing compiled frontend symbols: {missing}")

    forbidden_exact = [
        "cetta_py_run_code",
        "cetta_py_pipeline_run",
        "cetta_py_lower_module",
    ]
    present_forbidden = [sym for sym in forbidden_exact if sym in defined_syms]
    present_prefixes = sorted(
        sym for sym in defined_syms if sym.startswith(("pymach_", "pylow_"))
    )
    if present_forbidden or present_prefixes:
        raise AssertionError(
            f"forbidden Python execution/lowering symbols linked: "
            f"exact={present_forbidden}, prefixes={present_prefixes[:10]}"
        )

    return {
        "needed": needed,
        "runpaths": runpaths,
        "has_chroma": has_chroma,
        "required_frontend_symbols_present": required,
        "forbidden_symbols_absent": True,
    }


SAMPLE_PY = """\
def scale(xs, factor=1.5):
    \"\"\"Scale positive entries.\"\"\"
    total = 0
    for x in xs:
        if x > 0:
            total += x * factor
    return total

class Box:
    def __init__(self, value):
        self.value = value
"""

BAD_PY = "def broken(:\n    pass\n"


def check_python_frontend(cetta: Path, repo_root: Path, compiler_script: Path | None) -> dict:
    with tempfile.TemporaryDirectory(prefix="cetta_py_frontend_") as td:
        work = Path(td)
        sample = work / "sample.py"
        sample.write_text(SAMPLE_PY, encoding="utf-8")
        bad = work / "bad.py"
        bad.write_text(BAD_PY, encoding="utf-8")

        stage_outputs: dict[str, str] = {}
        for stage, expected_prefix in (
            ("ast", "(py:Module "),
            ("scope", "(st:otable "),
            ("core", "(c:code "),
        ):
            res = run_cmd([str(cetta), "--lang", "python", "--stage", stage, str(sample)], cwd=repo_root)
            if res.returncode != 0:
                raise AssertionError(f"--lang python --stage {stage} failed rc={res.returncode}: {res.stderr}")
            out = res.stdout.strip()
            if not out.startswith(expected_prefix):
                raise AssertionError(f"unexpected {stage} output prefix: {out[:120]!r}")
            stage_outputs[stage] = out

        # Syntax error refusal
        bad_res = run_cmd([str(cetta), "--lang", "python", "--stage", "core", str(bad)], cwd=repo_root)
        if bad_res.returncode != 1 or not bad_res.stderr.strip():
            raise AssertionError(
                f"expected exit 1 + diagnostic on syntax error, got rc={bad_res.returncode}, stderr={bad_res.stderr!r}"
            )

        # Refusal of unstaged run and non-compilation stages
        expected_msg = "error: this build supplies Python source compilation stages only"
        for extra_args in (
            [],
            ["--stage", "run"],
            ["--stage", "image"],
            ["--stage", "lib-image"],
        ):
            ref = run_cmd([str(cetta), "--lang", "python", *extra_args, str(sample)], cwd=repo_root)
            if ref.returncode != 1 or expected_msg not in ref.stderr:
                raise AssertionError(
                    f"expected compile-only refusal for {extra_args}, got rc={ref.returncode}, stderr={ref.stderr!r}"
                )

        # Direct PeTTa refusal of __cetta_lib_pystage_image-rows
        img_probe = run_cmd(
            [
                str(cetta),
                "--lang",
                "petta",
                "--no-results",
                "-e",
                '!(import! &self python_stages) !(println! (__cetta_lib_pystage_image-rows "/nonexistent"))',
            ],
            cwd=repo_root,
        )
        if img_probe.returncode != 0 or "compilation stages only" not in img_probe.stdout:
            raise AssertionError(
                f"expected image-rows refusal, got rc={img_probe.returncode}, out={img_probe.stdout!r}, err={img_probe.stderr!r}"
            )

        # Relocated binary + relative libchroma_native_c_abi.so + stock lib/ + ONLY the 4 Python stage source files
        chroma_so = cetta.parent / "libchroma_native_c_abi.so"
        if not chroma_so.exists():
            chroma_so = cetta.parent / "lib" / "libchroma_native_c_abi.so"

        reloc = work / "relocated"
        reloc.mkdir()
        reloc_cetta = reloc / "cetta"
        shutil.copy2(cetta, reloc_cetta)
        shutil.copytree(repo_root / "lib", reloc / "lib")
        if chroma_so.exists():
            shutil.copy2(chroma_so, reloc / "libchroma_native_c_abi.so")
        reloc_py = reloc / "langdef" / "python"
        reloc_py.mkdir(parents=True)
        for fname in ("ast.metta", "scope.metta", "core.metta", "refusal.metta"):
            shutil.copy2(repo_root / "langdef" / "python" / fname, reloc_py / fname)

        # Verify relative Chroma resolution in both $ORIGIN and $ORIGIN/lib layouts
        reloc_chroma_origin_ok = False
        reloc_chroma_lib_ok = False
        if chroma_so.exists():
            ldd1 = run_cmd(["ldd", str(reloc_cetta)], cwd=work)
            if str(reloc / "libchroma_native_c_abi.so") not in ldd1.stdout:
                raise AssertionError(f"relocated $ORIGIN Chroma resolution failed:\n{ldd1.stdout}")
            cinfo1 = run_cmd(
                [str(reloc_cetta), "--lang", "petta", "--no-results", "-e", "!(import! &self chroma) !(println! (chroma:info))"],
                cwd=work,
            )
            if cinfo1.returncode != 0 or "(ChromaInfoV1 True " not in cinfo1.stdout:
                raise AssertionError(f"relocated $ORIGIN chroma:info failed: rc={cinfo1.returncode}, out={cinfo1.stdout!r}")
            reloc_chroma_origin_ok = True

            reloc2 = work / "relocated_lib"
            reloc2.mkdir()
            reloc2_cetta = reloc2 / "cetta"
            shutil.copy2(cetta, reloc2_cetta)
            shutil.copytree(repo_root / "lib", reloc2 / "lib")
            shutil.copy2(chroma_so, reloc2 / "lib" / "libchroma_native_c_abi.so")
            ldd2 = run_cmd(["ldd", str(reloc2_cetta)], cwd=work)
            if str(reloc2 / "lib" / "libchroma_native_c_abi.so") not in ldd2.stdout:
                raise AssertionError(f"relocated $ORIGIN/lib Chroma resolution failed:\n{ldd2.stdout}")
            cinfo2 = run_cmd(
                [str(reloc2_cetta), "--lang", "petta", "--no-results", "-e", "!(import! &self chroma) !(println! (chroma:info))"],
                cwd=work,
            )
            if cinfo2.returncode != 0 or "(ChromaInfoV1 True " not in cinfo2.stdout:
                raise AssertionError(f"relocated $ORIGIN/lib chroma:info failed: rc={cinfo2.returncode}, out={cinfo2.stdout!r}")
            reloc_chroma_lib_ok = True

        # Callback import scope parity check (strictly 4 stage source files, no langdef.metta required)
        cb_py = work / "entry.py"
        cb_py.write_text('def loadOmegaPlugin():\n    from sidecar import label\n    print(label("λ🙂"))\n', encoding="utf-8")
        cb_scope_res = run_cmd(
            [
                str(reloc_cetta),
                "--lang",
                "petta",
                "--no-results",
                "-e",
                f'!(import! &self "{reloc_py / "core.metta"}") !(println! (python:scope-of-ast (python:ast-of-file "{cb_py}")))',
            ],
            cwd=work,
        )
        expected_cb_scope = '(st:otable (st:module) "top" 0 (LCons (st:osym "loadOmegaPlugin" 4098) (LNil)) (LCons (st:otable (st:annotation) "__annotate__" 1 (LCons (st:osym ".format" 4116) (LNil)) (LNil)) (LCons (st:otable (st:function) "loadOmegaPlugin" 1 (LCons (st:osym "print" 12304) (LCons (st:osym "label" 4240) (LNil))) (LNil)) (LNil))))'
        if cb_scope_res.returncode != 0 or cb_scope_res.stdout.strip() != expected_cb_scope:
            raise AssertionError(
                f"callback-import scope table mismatch: rc={cb_scope_res.returncode}, got={cb_scope_res.stdout.strip()!r}"
            )

        # Relocated compiler worker with strictly ONLY the 4 Python stage files (ast/scope/core/refusal)
        compiler_script_checked = False
        if compiler_script is not None and compiler_script.exists():
            script_res = run_cmd(
                [
                    str(reloc_cetta),
                    "--lang",
                    "petta",
                    "--no-results",
                    str(compiler_script),
                    "parse-source",
                    str(reloc_py / "core.metta"),
                    str(cb_py),
                ],
                cwd=work,
            )
            if script_res.returncode != 0 or '(PythonFunctionScopeV1 "loadOmegaPlugin" 1 ("label") ())' not in script_res.stdout:
                raise AssertionError(
                    f"relocated compiler script parse-source failed rc={script_res.returncode}, "
                    f"out={script_res.stdout[:300]!r}, err={script_res.stderr[:200]!r}"
                )
            compiler_script_checked = True

        # Also check relocated --lang python --stage core & refusal once langdef.metta is present
        shutil.copy2(repo_root / "langdef" / "python" / "langdef.metta", reloc_py / "langdef.metta")
        reloc_core = run_cmd(
            [str(reloc_cetta), "--lang", "python", "--stage", "core", str(sample)],
            cwd=work,
        )
        if reloc_core.returncode != 0:
            raise AssertionError(
                f"relocated --lang python --stage core failed rc={reloc_core.returncode}: {reloc_core.stderr}"
            )
        if reloc_core.stdout.strip() != stage_outputs["core"]:
            raise AssertionError("relocated core output diverged from in-tree core output")

        reloc_ref = run_cmd([str(reloc_cetta), "--lang", "python", str(sample)], cwd=work)
        if reloc_ref.returncode != 1 or expected_msg not in reloc_ref.stderr:
            raise AssertionError(f"relocated refusal failed: rc={reloc_ref.returncode}, stderr={reloc_ref.stderr!r}")

        return {
            "stages_verified": ["ast", "scope", "core"],
            "syntax_error_refused": True,
            "non_compile_stages_refused": ["<none>", "run", "image", "lib-image", "image-rows"],
            "relocated_four_stage_files_verified": True,
            "relocated_chroma_origin_verified": reloc_chroma_origin_ok,
            "relocated_chroma_lib_subdir_verified": reloc_chroma_lib_ok,
            "callback_import_scope_verified": True,
            "compiler_script_parse_source_verified": compiler_script_checked,
        }


def check_base64_and_f32(cetta: Path, repo_root: Path) -> dict:
    # Build 1536-dim test vector matching OpenAI text-embedding-3-small shape
    dims = 1536
    vec_f32 = [
        struct.unpack("<f", struct.pack("<f", math.sin(i * 0.0173) * 0.75 + (i % 7 - 3) * 1e-4))[0]
        for i in range(dims)
    ]
    vec_raw = struct.pack(f"<{dims}f", *vec_f32)
    vec_b64 = base64.b64encode(vec_raw).decode("ascii")

    # Edge binary32 bit patterns: +0.0, -0.0, min subnormal, max subnormal, 1.0+1ulp, -pi, +inf, -inf, qnan
    edge_bits = [
        0x00000000,  # +0.0
        0x80000000,  # -0.0
        0x00000001,  # smallest positive subnormal (~1.401298e-45)
        0x007FFFFF,  # largest positive subnormal
        0x3F800001,  # 1.0 + 1 ULP
        0xC0490FDB,  # -pi rounded to f32
        0x7F800000,  # +inf
        0xFF800000,  # -inf
        0x7FC00000,  # canonical qNaN
    ]
    edge_raw = b"".join(struct.pack("<I", b) for b in edge_bits)
    edge_b64 = base64.b64encode(edge_raw).decode("ascii")
    edge_expected = [struct.unpack("<f", struct.pack("<I", b))[0] for b in edge_bits]

    # Arbitrary non-UTF8 raw bytes (for fileio write-file-b64)
    raw_bytes = bytes(range(256))
    raw_b64 = base64.b64encode(raw_bytes).decode("ascii")

    with tempfile.TemporaryDirectory(prefix="cetta_b64_f32_") as td:
        work = Path(td)
        out_bin = work / "written.bin"
        prog = work / "check_b64_f32.metta"

        # PeTTa check program covering strict base64, packed f32-le, fileio write-bytes, and crypto NIP-44
        prog.write_text(
            f"""\
!(import! &self binary)
!(import! &self tensor)
!(import! &self float)
!(import! &self fs)
!(import! &self crypto)

(= (ok $tag $cond)
   (if $cond (println! (OK $tag)) (println! (FAIL $tag))))

; 1. Strict base64 decode & encode valid cases (matching Python b64decode validate=True)
!(ok b64-empty (== (binary:base64-encode (binary:base64-decode "")) ""))
!(ok b64-abc (== (binary:from-utf8 (binary:base64-decode "QUJD")) "ABC"))
!(ok b64-ab (== (binary:from-utf8 (binary:base64-decode "QUI=")) "AB"))
!(ok b64-a (== (binary:from-utf8 (binary:base64-decode "QU==")) "A"))
!(ok b64-ab-lowbits (== (binary:from-utf8 (binary:base64-decode "QUJ=")) "AB"))
!(ok b64-a-lowbits (== (binary:from-utf8 (binary:base64-decode "QR==")) "A"))

; 2. Strict base64 refusals
!(ok b64-bad-len (== (binary:base64-decode "QUI") (Binary:Fault invalid-base64)))
!(ok b64-bad-pad3 (== (binary:base64-decode "Q===") (Binary:Fault invalid-base64)))
!(ok b64-bad-pad5 (== (binary:base64-decode "QUJD=") (Binary:Fault invalid-base64)))
!(ok b64-bad-space (== (binary:base64-decode "QUJ D") (Binary:Fault invalid-base64)))
!(ok b64-bad-nl (== (binary:base64-decode "QUJ\\n") (Binary:Fault invalid-base64)))
!(ok b64-bad-allpad (== (binary:base64-decode "====") (Binary:Fault invalid-base64)))
!(ok b64-bad-midpad1 (== (binary:base64-decode "QUJDRA==QUJD") (Binary:Fault invalid-base64)))
!(ok b64-bad-midpad2 (== (binary:base64-decode "QUI=QUJD") (Binary:Fault invalid-base64)))
!(ok b64-bad-afterpad (== (binary:base64-decode "QU=a") (Binary:Fault invalid-base64)))
!(ok b64-bad-punct (== (binary:base64-decode "this is !!! not base64") (Binary:Fault invalid-base64)))

; 3. Non-UTF8 256-byte roundtrip + raw file write/read via fs:open-write/fs:write-all (fileio write-file-b64 lane)
!(let $raw (binary:base64-decode "{raw_b64}")
   (let $_ (ok b64-256-rt (== (binary:base64-encode $raw) "{raw_b64}"))
   (let $rawstr (binary:from-raw-bytes $raw)
   (let $_ (ok b64-256-rawstr-rt (== (binary:base64-encode (binary:raw-bytes $rawstr)) "{raw_b64}"))
   (let $w (fs:open-write "{out_bin}" ("create" "truncate") 420)
   (let (fs:written $n) (fs:write-all $w $rawstr)
   (let $_ (fs:close $w)
   (let $_ (ok b64-256-written (== $n 256))
   (let $r (fs:open-read "{out_bin}" file)
   (let (fs:chunk $back $_) (fs:read-chunk $r 1024)
   (let $_ (fs:close $r)
     (ok b64-256-file (== (binary:base64-encode (binary:raw-bytes $back)) "{raw_b64}")))))))))))))

; 4. Packed little-endian f32 edge cases
!(let $empty-f32 (binary:from-f32-le (binary:base64-decode ""))
   (let $_ (ok f32-empty-shape (== (tensor:shape $empty-f32) (0)))
   (let $_ (ok f32-empty-dtype (== (tensor:dtype $empty-f32) f32))
   (let $_ (ok f32-empty-vals (== (binary:f32-le-values (binary:base64-decode "")) ()))
     (ok f32-empty-rt (== (binary:base64-encode (binary:to-f32-le $empty-f32)) ""))))))

(= (tval $t $i)
   (let (tensor:present $v) (tensor:at $t ($i)) $v))

!(let $edges (binary:from-f32-le (binary:base64-decode "{edge_b64}"))
   (let $_ (ok f32-edge-shape (== (tensor:shape $edges) (9)))
   (let $_ (ok f32-edge-dtype (== (tensor:dtype $edges) f32))
   (let $_ (ok f32-edge-rt (== (binary:base64-encode (binary:to-f32-le $edges)) "{edge_b64}"))
   (let $_ (ok f32-pos-zero (== (float:sign-bit (tval $edges 0)) false))
   (let $_ (ok f32-neg-zero (== (float:sign-bit (tval $edges 1)) true))
   (let $_ (ok f32-min-subnormal (== (tval $edges 2) {repr(edge_expected[2])}))
   (let $_ (ok f32-max-subnormal (== (tval $edges 3) {repr(edge_expected[3])}))
   (let $_ (ok f32-1ulp (== (tval $edges 4) {repr(edge_expected[4])}))
   (let $_ (ok f32-neg-pi (== (tval $edges 5) {repr(edge_expected[5])}))
   (let $_ (ok f32-pos-inf (if (== (float:is-inf (tval $edges 6)) true) (== (float:sign-bit (tval $edges 6)) false) false))
   (let $_ (ok f32-neg-inf (if (== (float:is-inf (tval $edges 7)) true) (== (float:sign-bit (tval $edges 7)) true) false))
     (ok f32-nan (== (float:is-nan (tval $edges 8)) true))))))))))))))

; 5. Packed f32 refusals (bad byte length, wrong dtype)
!(ok f32-bad-len1 (== (binary:from-f32-le (binary:base64-decode "QQ==")) (Binary:Fault invalid-length)))
!(ok f32-bad-len2 (== (binary:from-f32-le (binary:base64-decode "QUI=")) (Binary:Fault invalid-length)))
!(ok f32-bad-len3 (== (binary:from-f32-le (binary:base64-decode "QUJD")) (Binary:Fault invalid-length)))
!(ok f32-bad-len5 (== (binary:from-f32-le (binary:base64-decode "QUJDREU=")) (Binary:Fault invalid-length)))
!(ok f32-vals-bad-len (== (binary:f32-le-values (binary:base64-decode "QUI=")) (Binary:Fault invalid-length)))
!(let $edges (binary:from-f32-le (binary:base64-decode "{edge_b64}"))
   (let $_ (ok b64-enc-wrong-dtype (== (binary:base64-encode $edges) (Binary:Fault expected-byte-vector)))
   (let $_ (ok f32-from-wrong-dtype (== (binary:from-f32-le $edges) (Binary:Fault expected-byte-vector)))
   (let $_ (ok f32-vals-wrong-dtype (== (binary:f32-le-values $edges) (Binary:Fault expected-byte-vector)))
     (ok f32-to-wrong-dtype (== (binary:to-f32-le (binary:base64-decode "QUJD")) (Binary:Fault expected-f32-vector)))))))

; 6. 1536-dim OpenAI embedding decode + tensor & expression values + roundtrip + exact spot checks
!(let $raw (binary:base64-decode "{vec_b64}")
   (let $emb (binary:from-f32-le $raw)
   (let $vals (binary:f32-le-values $raw)
   (let $_ (ok emb-1536-shape (== (tensor:shape $emb) (1536)))
   (let $_ (ok emb-1536-dtype (== (tensor:dtype $emb) f32))
   (let $_ (ok emb-1536-vals-len (== (size-atom $vals) 1536))
   (let $_ (ok emb-1536-rt (== (binary:base64-encode (binary:to-f32-le $emb)) "{vec_b64}"))
   (let $_ (ok emb-1536-at0 (== (tval $emb 0) {repr(vec_f32[0])}))
   (let $_ (ok emb-1536-val0 (== (index-atom $vals 0) {repr(vec_f32[0])}))
   (let $_ (ok emb-1536-at777 (== (tval $emb 777) {repr(vec_f32[777])}))
   (let $_ (ok emb-1536-val777 (== (index-atom $vals 777) {repr(vec_f32[777])}))
   (let $_ (ok emb-1536-at1535 (== (tval $emb 1535) {repr(vec_f32[1535])}))
     (ok emb-1536-val1535 (== (index-atom $vals 1535) {repr(vec_f32[1535])}))))))))))))))

; 7. Existing C crypto codec caller check (NIP-44 encrypt/decrypt)
!(let $k "c41c775356fd92eadc63ff5a0dc1da211b268cbea22316767095b2871ea1412d"
   (let $n "0000000000000000000000000000000000000000000000000000000000000001"
   (let $enc (crypto:nip44-encrypt $k "hello-nip44" $n)
   (let $dec (crypto:nip44-decrypt $k $enc)
     (ok crypto-nip44-rt (== $dec "hello-nip44"))))))
""",
            encoding="utf-8",
        )

        # Verify in PeTTa
        petta_res = run_cmd([str(cetta), "--lang", "petta", "--no-results", str(prog)], cwd=repo_root)
        if petta_res.returncode != 0:
            raise AssertionError(f"PeTTa b64/f32 check failed rc={petta_res.returncode}:\n{petta_res.stdout}\n{petta_res.stderr}")
        lines = [ln.strip() for ln in petta_res.stdout.splitlines() if ln.strip()]
        fails = [ln for ln in lines if not ln.startswith("(OK ")]
        expected_tags = {
            "b64-empty", "b64-abc", "b64-ab", "b64-a", "b64-ab-lowbits", "b64-a-lowbits",
            "b64-bad-len", "b64-bad-pad3", "b64-bad-pad5", "b64-bad-space", "b64-bad-nl",
            "b64-bad-allpad", "b64-bad-midpad1", "b64-bad-midpad2", "b64-bad-afterpad", "b64-bad-punct",
            "b64-256-rt", "b64-256-rawstr-rt", "b64-256-written", "b64-256-file",
            "f32-empty-shape", "f32-empty-dtype", "f32-empty-vals", "f32-empty-rt",
            "f32-edge-shape", "f32-edge-dtype", "f32-edge-rt",
            "f32-pos-zero", "f32-neg-zero", "f32-min-subnormal", "f32-max-subnormal",
            "f32-1ulp", "f32-neg-pi", "f32-pos-inf", "f32-neg-inf", "f32-nan",
            "f32-bad-len1", "f32-bad-len2", "f32-bad-len3", "f32-bad-len5", "f32-vals-bad-len",
            "b64-enc-wrong-dtype", "f32-from-wrong-dtype", "f32-vals-wrong-dtype", "f32-to-wrong-dtype",
            "emb-1536-shape", "emb-1536-dtype", "emb-1536-vals-len", "emb-1536-rt",
            "emb-1536-at0", "emb-1536-val0", "emb-1536-at777", "emb-1536-val777",
            "emb-1536-at1535", "emb-1536-val1535", "crypto-nip44-rt",
        }
        got_tags = {ln[4:-1] for ln in lines if ln.startswith("(OK ") and ln.endswith(")")}
        missing_tags = sorted(expected_tags - got_tags)
        if fails or missing_tags:
            raise AssertionError(
                f"PeTTa b64/f32 assertions failed: fails={fails}, missing={missing_tags}, total_ok={len(got_tags)}"
            )

        if out_bin.read_bytes() != raw_bytes:
            raise AssertionError("binary:base64-decode -> fs:write-bytes byte mismatch")

        # Also check HE dialect for binary:base64-decode + binary:from-f32-le
        he_prog = work / "check_he.metta"
        he_prog.write_text(
            f"""\
!(import! &self binary)
!(import! &self tensor)
!(== (binary:from-utf8 (binary:base64-decode "QUJD")) "ABC")
!(== (binary:base64-decode "QUJ D") (Binary:Fault invalid-base64))
!(== (binary:base64-encode (binary:to-f32-le (binary:from-f32-le (binary:base64-decode "{edge_b64}")))) "{edge_b64}")
!(== (binary:from-f32-le (binary:base64-decode "QUI=")) (Binary:Fault invalid-length))
""",
            encoding="utf-8",
        )
        he_res = run_cmd([str(cetta), "--lang", "he", str(he_prog)], cwd=repo_root)
        if he_res.returncode != 0:
            raise AssertionError(f"HE b64/f32 check failed rc={he_res.returncode}: {he_res.stderr}")
        he_lines = [ln.strip() for ln in he_res.stdout.splitlines() if ln.strip()]
        if he_lines[-4:] != ["[True]", "[True]", "[True]", "[True]"]:
            raise AssertionError(f"HE b64/f32 unexpected output: {he_lines}")

        return {
            "petta_checks_passed": len(lines),
            "he_checks_passed": 4,
            "raw_256_file_roundtrip_verified": True,
            "embedding_1536_f32_bit_exact_roundtrip": True,
            "crypto_nip44_roundtrip_verified": True,
        }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--cetta", required=True, type=Path)
    parser.add_argument("--repo-root", type=Path, default=None)
    parser.add_argument("--compiler-script", type=Path, default=None)
    parser.add_argument("--expect-chroma", action="store_true")
    args = parser.parse_args()

    cetta = args.cetta.resolve()
    repo_root = (args.repo_root or cetta.parent).resolve()

    elf_info = check_elf_and_symbols(cetta, expect_chroma=args.expect_chroma)
    py_info = check_python_frontend(cetta, repo_root, args.compiler_script)
    b64_info = check_base64_and_f32(cetta, repo_root)

    print("PASS: combined compile-only Python frontend + strict base64/f32 + crypto compatibility")
    print(f"  ELF/symbols: {elf_info['needed']}")
    print(f"  Python frontend: {py_info}")
    print(f"  Base64/f32/crypto: {b64_info}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
