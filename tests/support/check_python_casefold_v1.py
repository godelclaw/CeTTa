#!/usr/bin/env python3
"""str:python-casefold against CPython 3.12's str.casefold, run with Python 3.12.

- Every code point U+0000..U+10FFFF (lone surrogates included) in one text,
  read raw from a file and written back raw, compared byte for byte.
- Explicit prompt vectors (ß, ſlack, ﬁle, ΣΑΣ vs lower, İstanbul, OpenAI,
  ǅ, Kelvin sign U+212A + elvin), 3-codepoint expansions (ﬃ, ΐ, ẗ), and
  generated multi-codepoint texts across petta, he, and prime.
- Malformed UTF-8 bytes refused with StrMalformedUtf8V1 and non-text refused.
"""
import argparse
from pathlib import Path
import random
import subprocess
import sys
import tempfile
import unicodedata

VERSION = "15.0.0"
IMPORTS = {
    "petta": "!(import! &self (library str))\n!(import! &self (library fs))\n",
    "he": "!(import! &self str)\n!(import! &self fs)\n",
    "prime": "!(import! &self str)\n!(import! &self fs)\n",
}
EXPLICIT_VECTORS = [
    ("ß", "ss"),
    ("ſlack", "slack"),
    ("ﬁle", "file"),
    ("ΣΑΣ", "σασ"),
    ("İstanbul", "i\u0307stanbul"),
    ("OpenAI", "openai"),
    ("ǅ", "ǆ"),
    ("\u212aelvin", "kelvin"),
    ("ﬃ", "ffi"),
    ("ΐ", "ι\u0308\u0301"),
    ("ẗ", "t\u0308"),
    ("ẞ", "ss"),
    ("ςΣσ", "σσσ"),
    ("", ""),
    ("ascii-123_XYZ!", "ascii-123_xyz!"),
    ("\ud800ß\udfff", "\ud800ss\udfff"),
]
POOL = [
    0x00DF, 0x017F, 0xFB01, 0xFB02, 0xFB03, 0xFB04, 0x03A3, 0x03C2, 0x03C3,
    0x0130, 0x0049, 0x01C5, 0x212A, 0x1E9E, 0x0390, 0x03B0, 0x1E97, 0x1F88,
    0x1FA8, 0x00B5, 0x0345, 0x0307, 0x0041, 0x0061, 0x0020, 0x0027, 0x0031,
    0x10400, 0xD800, 0xDC00, 0xDFFF, 0xE0001,
]


def quoted(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def encoded(text):
    return text.encode("utf-8", "surrogatepass")


def casefold_file(binary, dialect, source, target, op="str:python-casefold"):
    program = Path(target).with_suffix(".metta")
    program.write_text(
        IMPORTS[dialect]
        + (
            "(= (folded $text) (let $owner (fs:open-write %s (\"create\" \"truncate\") 384)"
            " (let $written (fs:write-all $owner (%s $text)) (let $closed (fs:close $owner) $written))))\n"
            "!(println! (RESULT (case (fs:read-text-result %s 0 \"raw\")"
            " (((ok $text) (folded $text)) ((\"ok\" $text) (folded $text)) ($other (read-failed $other))))))\n"
            % (quoted(str(target)), op, quoted(str(source)))
        ),
        encoding="utf-8",
    )
    result = subprocess.run(
        [str(binary), "--lang", dialect, "--quiet", str(program)],
        capture_output=True,
        encoding="utf-8",
        errors="replace",
        timeout=600,
    )
    if result.returncode or "(RESULT (fs:written" not in result.stdout:
        raise SystemExit("%s: %s %s" % (dialect, result.stdout[-1500:], result.stderr[-1500:]))
    return Path(target).read_bytes()


def first_difference(got, want):
    got_text = got.decode("utf-8", "surrogatepass")
    want_text = want.decode("utf-8", "surrogatepass")
    for index, (a, b) in enumerate(zip(got_text, want_text)):
        if a != b:
            return "at code point %d: got U+%04X, want U+%04X" % (index, ord(a), ord(b))
    return "lengths %d and %d" % (len(got_text), len(want_text))


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("binary", type=Path)
    parser.add_argument(
        "--expect-fail",
        action="store_true",
        help="exit 0 only when the suite catches a mutant binary",
    )
    arguments = parser.parse_args()
    if unicodedata.unidata_version != VERSION:
        if arguments.expect_fail:
            raise SystemExit(
                "python-casefold-mutant: requires Python 3.12 (Unicode %s); got %s"
                % (VERSION, unicodedata.unidata_version)
            )
        print(
            "python-casefold: SKIP, the oracle must be a Python 3.12 (Unicode %s); this one has Unicode %s"
            % (VERSION, unicodedata.unidata_version)
        )
        return 0

    binary = arguments.binary.resolve()
    failures, checks = [], 0
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)

        # 1. Every Unicode code point U+0000..U+10FFFF (including lone surrogates).
        every = "".join(chr(code) for code in range(0x110000))
        (work / "every.txt").write_bytes(encoded(every))
        got = casefold_file(binary, "petta", work / "every.txt", work / "every-casefold.txt")
        want = encoded(every.casefold())
        checks += 1
        if got != want:
            failures.append("every code point: " + first_difference(got, want))

        # 2. Explicit vectors (verified against both hardcoded expectations and CPython 3.12).
        for idx, (src_text, expected_text) in enumerate(EXPLICIT_VECTORS):
            assert src_text.casefold() == expected_text, (src_text, expected_text, src_text.casefold())
            in_path = work / f"vec-{idx}.txt"
            out_path = work / f"vec-{idx}-out.txt"
            in_path.write_bytes(encoded(src_text))
            got_bytes = casefold_file(binary, "petta", in_path, out_path)
            got_text = got_bytes.decode("utf-8", "surrogatepass")
            checks += 1
            if got_text != expected_text:
                failures.append(f"vector {src_text!r}: got {got_text!r}, want {expected_text!r}")

        # 3. Contrast ΣΑΣ between str:python-casefold ("σασ") and str:python-lower ("σας").
        sigma_in = work / "sigma-contrast.txt"
        sigma_in.write_bytes(encoded("ΣΑΣ"))
        got_lower = casefold_file(
            binary, "petta", sigma_in, work / "sigma-lower.txt", op="str:python-lower"
        ).decode("utf-8", "surrogatepass")
        got_fold = casefold_file(
            binary, "petta", sigma_in, work / "sigma-fold.txt", op="str:python-casefold"
        ).decode("utf-8", "surrogatepass")
        checks += 1
        if got_lower != "σας" or got_fold != "σασ":
            failures.append(f"sigma-contrast: lower={got_lower!r} casefold={got_fold!r}")

        # 4. Random multi-codepoint strings across petta, he, and prime.
        generator = random.Random(20261203)
        texts = [
            "".join(chr(generator.choice(POOL)) for _ in range(generator.randrange(1, 13)))
            for _ in range(20000)
        ]
        texts += [src for src, _ in EXPLICIT_VECTORS if src]
        texts += ["".join(chr(generator.choice(POOL)) for _ in range(4000)) for _ in range(20)]
        for dialect in ("petta", "he", "prime"):
            texts_here = texts if dialect == "petta" else (texts[:2000] + texts[20000:])
            in_path = work / f"batch-{dialect}.txt"
            in_path.write_bytes(encoded("\n".join(texts_here)))
            got_lines = (
                casefold_file(binary, dialect, in_path, work / f"batch-{dialect}-out.txt")
                .decode("utf-8", "surrogatepass")
                .split("\n")
            )
            for text, folded in zip(texts_here, got_lines):
                checks += 1
                if folded != text.casefold():
                    failures.append(f"{dialect} {text!r}: got {folded!r}, want {text.casefold()!r}")
            if len(got_lines) != len(texts_here):
                failures.append(f"{dialect}: {len(got_lines)} results for {len(texts_here)} texts")

        # 5. Malformed UTF-8 refusal and non-text argument refusal.
        program = work / "malformed.metta"
        program.write_text(
            IMPORTS["petta"]
            + '!(println! (MALFORMED (str:python-casefold (str:byte-slice "é" 0 1))))\n'
            + '!(println! (NONTEXT (str:python-casefold 42)))\n',
            encoding="utf-8",
        )
        result = subprocess.run(
            [str(binary), "--lang", "petta", "--quiet", str(program)],
            capture_output=True,
            encoding="utf-8",
            errors="replace",
            timeout=60,
        )
        checks += 2
        if "(StrMalformedUtf8V1 0)" not in result.stdout:
            failures.append("malformed bytes: " + result.stdout[-300:])
        if "expected text argument" not in result.stdout:
            failures.append("non-text arg: " + result.stdout[-300:])

    if arguments.expect_fail:
        if not failures:
            print("python-casefold-mutant: FAIL, suite passed (%d checks) on mutant binary" % checks)
            return 1
        print("python-casefold-mutant: KILLED (%d/%d checks caught mutant)" % (len(failures), checks))
        return 0

    for failure in failures[:20]:
        print("FAIL " + failure)
    print("python-casefold: %d checks, %d failures" % (checks, len(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
