#!/usr/bin/env python3
"""A weight that nobody reads costs its program little, and one that is read
costs little more than it takes to write it down.

Each program has one place in the body of its function that may bear a
weight.  It runs as it is, with a number as the weight, and with a weight that
is computed: the answers are the same, and the work is at most doubled.  Then
its weights are read, hundreds or thousands of them: each may cost as much as
some two dozen ordinary calls, or half again as much as the step it stands in
where that step is itself more work.  The work is counted in user-space
instructions, whatever the machine's load.

Usage: check_weights_cost.py CETTA
"""
import re
import sys

from instruction_count import instructions, startup

UNREAD = 2.0     # times the plain program's work
READ = 12_000    # instructions for each weight that is met, or
STEP = 1.5       # times the plain program's work for each of them

RANGE = "(= (range $n) (if (== $n 0) () (cons-atom $n (range (- $n 1)))))\n"
# The program with its weighted place in [[ ]], its question, the answer, and
# how many weights the question meets.
PROGRAMS = {
    "two calls": ("(= (fib $n) (if (< $n 2) $n [[(+ (fib (- $n 1)) (fib (- $n 2)))]]))",
                  "(fib 17)", "1597", 2583),
    "a loop": ("(= (count $n $sum) (if (== $n 0) $sum [[(count (- $n 1) (+ $sum $n))]]))",
               "(count 2000 0)", "2001000", 2000),
    "several clauses": ("(= (depth Nil) 0)\n(= (depth (Cons $h $t)) [[(+ 1 (depth $t))]])\n"
                        "(= (make $n) (if (== $n 0) Nil (let $rest (make (- $n 1)) (Cons $n $rest))))",
                        "(let $list (make 1000) (depth $list))", "1000", 1000),
    "a declared type": ("(: down (-> Number Number))\n"
                        "(= (down $n) (if (== $n 0) 0 [[(+ 1 (down (- $n 1)))]]))",
                        "(down 1500)", "1500", 1500),
    "a case": ("(= (kind $n) [[(case (% $n 3) ((0 zero) (1 one) ($other two)))]])\n"
               "(= (go $n $kind) (if (== $n 0) $kind (let $next (kind $n) (go (- $n 1) $next))))",
               "(go 1500 none)", "one", 1500),
    "a list taken apart": ("(= (sum $list) (if (== $list ()) 0\n"
                           "   (let* (($first (car-atom $list)) ($rest (cdr-atom $list))) [[(+ $first (sum $rest))]])))\n"
                           + RANGE, "(let $list (range 300) (sum $list))", "45150", 300),
    "a fact looked up": ("".join(f"(edge {n} {n + 1})\n" for n in range(400)) +
                         "(= (walk $from $n) (if (== $n 0) $from (match &self (edge $from $to) [[(walk $to (- $n 1))]])))",
                         "(walk 0 400)", "400", 400),
    "a state": ("!(bind! &s (new-state 0))\n"
                "(= (tick $n) (if (== $n 0) (get-state &s)\n"
                "   (let $done (change-state! &s [[(+ 1 (get-state &s))]]) (tick (- $n 1)))))",
                "(tick 500)", "500", 500),
}
# How each prints an answer, and what it says to a name that is given.
LANGUAGES = {"petta": ("{}", "true"), "he": ("[{}]", "[()]")}


def with_weight(code, weight):
    """CODE with WEIGHT at its place, or without one."""
    return re.sub(r"\[\[(.*?)\]\](?!\])", rf"(weight:where \1 {weight})" if weight else r"\1", code, flags=re.S)


def main():
    cetta = sys.argv[1]
    failed = False

    def report(good, text):
        nonlocal failed
        failed = failed or not good
        print(f"{'PASS' if good else 'FAIL'}: {text}", flush=True)

    for language, (printed, named) in LANGUAGES.items():
        options = ("--lang", language, "--profile", "extended")
        start = startup(cetta, options)
        for name, (code, question, answer, weights) in PROGRAMS.items():
            def work(weight, question=question):
                return instructions(cetta, f"{with_weight(code, weight)}\n!{question}\n",
                                    [named] * code.count("!(bind!") + [printed.format(answer)],
                                    options) - start
            plain = work(None)
            for kind, weight in (("a number", "2"), ("a computed weight", "(+ 1 1)")):
                unread = work(weight)
                report(unread <= UNREAD * plain,
                       f"{language}: {name}: {plain / 1e6:.2f}M instructions, with {kind} that nobody reads "
                       f"{unread / 1e6:.2f}M (at most {UNREAD:.0f} times)")
                each = (work(weight, "(let (Weighted $value $weight $from) "
                                     f"(weight:read (algebra 0 1 + *) {question}) $value)") - plain) / weights
                most = max(READ, STEP * plain / weights)
                report(each <= most, f"{language}: {name}: {kind} that is read costs {each:.0f} instructions "
                                     f"(at most {most:.0f})")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
