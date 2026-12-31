#!/usr/bin/env python3
"""An answer costs nothing for what its query has bound, however long.

Queries in PeTTa and HE that hold a list of N entries while they give N
answers, each at a size and at four times that size: in an ordinary run and in
a reading of weights, where the query makes the list or a function gives it,
where two matches share their variables, where each answer asks the list for
its length, in code that `metta` runs, and in the functions of the weights
library over one another's answers.  All cost in proportion to N.  An answer
that copies, compares or walks the list again would cost sixteen times as much.

Work is counted in user-space instructions, start-up taken off, so one run of
each decides, whatever the machine's load.

usage: check_held_lists_growth.py CETTA"""
import sys

from instruction_count import instructions, startup

DEFINITIONS = """!(import! &self (library weights))
(= (pairs) (collapse (match &self (edge $to $weight) (Pair $to $weight))))
(= (same $x) $x)
(=w (twice $x) $x 2)
"""
LIST = "(collapse (match &self (edge $to $weight) (Pair $to $weight)))"
EDGES = "(match &self (edge $to $weight) $to)"
OTHERS = "(match &self (edge $from $length) $from)"
WEIGHED = "(match &self (edge $to $weight) $to (where $weight))"
HELD = [
    ("held by a let", f"(let $list {LIST} (superpose $list))"),
    ("held beside other answers", f"(let* (($list {LIST}) ($x (same {OTHERS}))) $x)"),
    ("given by a function", f"(let* (($list (pairs)) ($x {OTHERS})) $x)"),
    ("with shared variables", f"(let* (($list (pairs)) ($x {EDGES})) $x)"),
    ("asked for every answer", f"(let* (($list (pairs)) ($x (twice {OTHERS})))"
     " (if (== (size-atom $list) 0) none $x))"),
]
READ = "(weight:read (algebra 0 1 + *) %s)"
RATIONAL = "(weights:rational)"
LIBRARY = [
    ("sums", f"(let $sums (weights:sums {RATIONAL} {WEIGHED}) (superpose $sums))"),
    ("sums of merged answers", f"(let $sums (weights:sums {RATIONAL}"
     f" (weights:merge {RATIONAL} {WEIGHED})) (superpose $sums))"),
    ("steps", f"(weights:steps {RATIONAL} 2 twice {WEIGHED})"),
    ("heaviest of merged answers",
     f"(weights:heaviest {{n}} (weights:merge {RATIONAL} {WEIGHED}))"),
    ("sums beside sums", f"(let* (($list (weights:sums {RATIONAL} {WEIGHED}))"
     f" ($sums (weights:sums {RATIONAL} {WEIGHED})) ($sum (superpose $sums))) $sum)"),
]
SMALL = 250
STEP = 4
LIMIT = 7.0  # in proportion is about 4, in proportion to the square 16


def queries(language):
    for name, query in HELD:
        yield name, query
        yield name + ", read", READ % query
    if language == "he":
        name, query = HELD[0]
        run = f"(metta {query} %Undefined% &self)"
        yield name + " that metta runs", run
        yield name + " that metta runs, read", READ % run
    for name, query in LIBRARY:
        yield name, query


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: check_held_lists_growth.py CETTA")
    cetta = sys.argv[1]
    for language in ("petta", "he"):
        options = ("--lang", language, "--profile", "extended")
        imported, shown = ("true", "%d") if language == "petta" else ("[()]", "[%d]")
        base = startup(cetta, options)
        for name, query in queries(language):
            counts = []
            for n in (SMALL, STEP * SMALL):
                facts = "".join(f"(edge n{i} {i % 7 + 1})\n" for i in range(n))
                asked = f"!(let $all (collapse {query.replace('{n}', str(n))}) (size-atom $all))\n"
                counts.append(instructions(cetta, DEFINITIONS + facts + asked,
                                           [imported, shown % n], options) - base)
            ratio = counts[1] / max(counts[0], 1)
            detail = "%s, %s: %.1fM instructions at %d, %.1fM at %d (%.1fx)" % (
                language, name, counts[0] / 1e6, SMALL, counts[1] / 1e6, STEP * SMALL, ratio)
            if ratio > LIMIT:
                sys.exit("FAIL: more than in proportion: " + detail)
            print("PASS: " + detail)


if __name__ == "__main__":
    main()
