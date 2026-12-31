#!/usr/bin/env python3
"""A program pays for its weighted rules where it calls them, not elsewhere.

Each program runs beside two weighted rules that nothing in it calls, and
beside the same two rules without their weights.  Its answers are the same,
and so is its work: counted in user-space instructions, whatever the
machine's load, it may grow by at most 5 %.  A program's work is what it
costs more than its neighbours cost alone.

The programs call functions, look facts up, add and remove facts between
calls, have many answers, take a list apart and call one name of many.

Usage: check_weighted_rules_elsewhere.py CETTA
"""
import sys

from instruction_count import instructions

ALLOWED = 0.05
ORDINARY = "(= (other-a $x) one)\n(= (other-b $x) two)\n"
WEIGHTED = "(=w (other-a $x) one 2)\n(= (other-b $x) two (where 3))\n"

CALLS = """
(= (fib $n) (if (< $n 2) $n (+ (fib (- $n 1)) (fib (- $n 2)))))
!(fib 18)
""", "2584"
LOOKUPS = "".join(f"(edge {i} {(i * 7 + 1) % 200})\n" for i in range(200)) + """
(= (next $n) (match &self (edge $n $m) $m))
(= (walk $n $steps) (if (== $steps 0) $n (walk (next $n) (- $steps 1))))
!(walk 0 200)
""", "0"
CHANGES = """
(= (value $n) (* $n 2))
(= (step $n)
   (let* (($added (add-atom &self (seen $n))) ($value (value $n)) ($removed (remove-atom &self (seen $n))))
     $value))
(= (go $n $sum) (if (== $n 0) $sum (let $value (step $n) (go (- $n 1) (+ $sum $value)))))
!(go 200 0)
""", "40200"
ANSWERS = """
(= (bit) 0)
(= (bit) 1)
(= (bits $n) (if (== $n 0) () (let* (($b (bit)) ($rest (bits (- $n 1)))) (cons-atom $b $rest))))
!(let $all (collapse (bits 6)) (size-atom $all))
""", "64"
LIST = """
(= (add-up $items $sum)
   (if (== $items ()) $sum
       (let* (($first (car-atom $items)) ($rest (cdr-atom $items)) ($more (+ $sum $first)))
         (add-up $rest $more))))
!(add-up (%s) 0)
""" % " ".join(str(i % 7) for i in range(100)), str(sum(i % 7 for i in range(100)))
NAMES = "".join(f"(= (plus-{i} $x) (+ $x {i}))\n" for i in range(200)) + """
(= (go $n $sum) (if (== $n 0) $sum (go (- $n 1) (+ $sum (plus-17 (plus-199 $n))))))
!(go 100 0)
""", "26650"

PROGRAMS = {"calls": CALLS, "lookups": LOOKUPS, "facts that come and go": CHANGES,
            "many answers": ANSWERS, "a list": LIST, "one name of many": NAMES}
# HE prints the list of a question's results.
LANES = ((("--lang", "petta", "--profile", "extended"), "{}"),
         (("--lang", "he", "--profile", "extended"), "[{}]"))


def main():
    cetta = sys.argv[1]
    failed = False
    for lane, printed in LANES:
        alone = [instructions(cetta, rules, [], options=lane) for rules in (ORDINARY, WEIGHTED)]
        for name, (text, answer) in PROGRAMS.items():
            plain, beside = (
                instructions(cetta, rules + text, [printed.format(answer)], options=lane) - start
                for rules, start in zip((ORDINARY, WEIGHTED), alone))
            change = beside / plain - 1
            verdict = "PASS" if change <= ALLOWED else "FAIL"
            failed = failed or verdict == "FAIL"
            print(f"{verdict}: {lane[1]}: {name}: {plain / 1e6:.1f}M instructions, beside weighted rules "
                  f"{beside / 1e6:.1f}M ({change:+.1%}, at most {ALLOWED:+.0%})", flush=True)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
