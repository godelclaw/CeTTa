#!/usr/bin/env python3
"""A take in PeTTa finds the atom that has been there longest, in a space of any size.

A space files its atoms by their parts, and from many facts on it keeps those of a head in
a relation.  Neither keeps the order in which they came, so a take has to ask for it.
These programs are made at random from a seed.  They put atoms into a space one by one, by
the hundred and in transactions, take them one at a time, in pairs or all by one transform,
and remove others.  A plain list beside each program says what it prints.

Equal atoms are one thing that is there several times.  A take finds the copy that has been
there longest.  A transform with two takes goes through the pairs that are there when it
begins, in the order in which match has them.  An atom keeps its place in this order as
long as an equal one is in the space, also one that a firing has added.

The same program runs without relations, with relations from the first fact on
(CETTA_SPACE_DENSE=eager), where a transaction soon goes on with a copy of the space
(CETTA_LAYER_DETOURS), and on several threads.  Those with thousands of atoms run as a space
keeps them by itself.
"""
import argparse
import collections
import os
import random
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

NAMES = ("ann", "bob", "cyd")
# A variable inside an atom of the space.
OPEN = "_"
# The atoms by kind: A stands for a name and M for a number, both come again and again, N
# for the atom's own number.
KINDS = {
    "edge": ("edge", "A", "N"),
    "pair": ("pair", "M", "N"),
    "turned": ("riap", "N", "M"),
    "three": ("msg", "A", "M", "N"),
    "letter": ("mail", ("to", "A"), ("letter", "N")),
    "card": ("mail", ("to", "A"), ("card", "N")),
    "job": ("job", "N", ("do", "A")),
    "stop": ("stop", "N"),
    "text": ("say", "N", '"text"'),
    "open": ("msg", OPEN, "M", "N"),
}
CODE = {"A": "$a", "M": "$m", "N": "$i", OPEN: "$free"}
EAGER = {"CETTA_SPACE_DENSE": "eager"}
SETTINGS = (({"CETTA_SPACE_DENSE": "off"}, 1), (EAGER, 1), (EAGER, 4),
            ({**EAGER, "CETTA_LAYER_DETOURS": "2"}, 1))
AS_IT_IS = (({}, 1), ({}, 4))
# A transform with two takes goes through all pairs.
MOST_PAIRS = 1000000


def made(kind, n):
    """The atom number N of a kind, as the function fill-KIND makes it."""
    values = {"A": NAMES[(n * 7 + n * n % 5) % 3], "M": (n * 5 + n * n % 3) % 4, "N": n}

    def walk(part):
        if isinstance(part, tuple):
            return (part[0],) + tuple(walk(one) for one in part[1:])
        return values.get(part, part)
    return walk(KINDS[kind])


def fill_code(kind):
    def walk(part):
        if isinstance(part, tuple):
            return "(%s)" % " ".join([part[0]] + [walk(one) for one in part[1:]])
        return CODE.get(part, part)
    return ("(= (fill-%s $i $to)\n   (if (> $i $to) done\n"
            "     (let* (($u (%% (* $i $i) 5)) ($v (%% (* $i $i) 3))\n"
            "            ($w (%% (+ (* $i 7) $u) 3)) ($a (name-of $w)) ($m (%% (+ (* $i 5) $v) 4))\n"
            "            ($z (add-atom &s %s)) ($next (+ $i 1)))\n"
            "       (fill-%s $next $to))))" % (kind, walk(KINDS[kind]), kind))


def is_open(atom):
    return atom == OPEN or (isinstance(atom, tuple) and any(map(is_open, atom)))


def is_variable(part):
    return isinstance(part, str) and part.startswith("$")


def written(atom):
    if isinstance(atom, tuple):
        return "(%s)" % " ".join(map(written, atom))
    written.count += atom == OPEN
    return "$o%d" % written.count if atom == OPEN else str(atom)


written.count = 0


def variables_as_one(line):
    out, i = [], 0
    while i < len(line):
        out.append(line[i])
        i += 1
        while out[-1] == "$" and i < len(line) and line[i] not in " ()":
            i += 1
    return "".join(out)


def meets(pattern, atom, bound):
    """Whether PATTERN matches ATOM under BOUND, which gets the values."""
    if is_variable(pattern):
        return bound.setdefault(pattern, atom) == atom
    if atom == OPEN:
        return True
    if isinstance(pattern, tuple):
        return isinstance(atom, tuple) and len(atom) == len(pattern) and all(
            meets(part, one, bound) for part, one in zip(pattern, atom))
    return pattern == atom


def variables_of(patterns):
    seen = {}

    def walk(part):
        if is_variable(part):
            seen.setdefault(part)
        elif isinstance(part, tuple):
            for one in part:
                walk(one)
    walk(tuple(patterns))
    return list(seen)


class Arrivals:
    """The atoms of a space in the order in which they came."""

    def __init__(self):
        self.rows, self.copies, self.next = {}, collections.defaultdict(collections.deque), 0

    def add(self, atom):
        self.rows[self.next] = atom
        self.copies[atom].append(self.next)
        self.next += 1

    def take(self, atom):
        """The copy of ATOM that has been there longest goes."""
        del self.rows[self.copies[atom].popleft()]

    def remove(self, atom):
        """All that ATOM matches go: its copies, and atoms with a variable in its place."""
        for number in [number for number, one in self.rows.items() if meets(atom, one, {})]:
            self.copies[self.rows.pop(number)].remove(number)

    def listed(self):
        return list(self.rows.values())


class Program:
    def __init__(self, seed, fill, steps):
        self.random = random.Random(seed)
        self.fill, self.space, self.number = fill, Arrivals(), 1
        self.kinds = self.random.sample(sorted(KINDS), self.random.randint(1, 4))
        self.lines = ["!(import! &self waiting)", "!(bind! &s (new-space))"]
        self.lines += ["(= (name-of %d) %s)" % pair for pair in enumerate(NAMES)]
        self.lines += [fill_code(kind) for kind in self.kinds]
        self.questions, self.expected = [], []
        acts = {self.add_many: 3, self.add_one: 3, self.add_again: 3, self.remove: 2,
                self.define: 2, self.count: 2, self.take_one: 9, self.take_some: 3,
                self.take_two: 3, self.every: 2, self.every_pair: 3, self.renew: 2,
                self.every_by_name: 2,
                self.batch: 2, self.work: 3}
        for act in self.random.choices(list(acts), list(acts.values()), k=steps):
            act()
        self.take_some()
        for _ in range(3):
            self.ask_take("$any")

    def text(self):
        return "\n".join(self.lines + self.questions) + "\n"

    def ask(self, question, expected):
        self.questions.append("!" + question)
        self.expected.append(expected)

    def done(self, code):
        self.ask("(println! (done (let $u %s yes)))" % code, "(done yes)")

    # What the programs are made of.

    def fresh(self):
        self.number += 1
        if self.random.random() < 0.1:
            return self.random.choice([("stop",), "bare", ("edge", "ann", ("deep", self.number)),
                                       ("mail", "ann", self.number)])
        return made(self.random.choice(self.kinds), self.number - 1)

    def present(self):
        """An atom of the space without a variable, or none."""
        rows = self.space.listed()
        atom = self.random.choice(rows) if rows else OPEN
        return None if is_open(atom) else atom

    def filled(self, most):
        kind, n = self.random.choice(self.kinds), self.random.randint(1, most)
        code = "(fill-%s %d %d)" % (kind, self.number, self.number + n - 1)
        for i in range(self.number, self.number + n):
            self.space.add(made(kind, i))
        self.number += n
        return code

    def pattern(self, suffix="", share=False):
        """A pattern that some atom of the space meets, or one of its kinds: some of its
        parts are variables.  With SHARE it may have the variable $p1 of another one."""
        choose = self.random
        if choose.random() < 0.1:
            return choose.choice(["$any" + suffix, ("$h" + suffix, "$x" + suffix),
                                  ("$h" + suffix, "$x" + suffix, "$y" + suffix),
                                  ("mail", "$x" + suffix, "$y" + suffix)])
        atom = self.present() if choose.random() < 0.7 else None
        atom = atom or made(choose.choice(self.kinds), choose.randint(1, self.number))
        names, often = iter(range(1, 9)), choose.random()

        def variable():
            n = next(names)
            return "$p1" if share and n == 1 else "$p%d%s" % (n, suffix)

        def walk(part):
            if isinstance(part, tuple):
                return variable() if choose.random() < 0.25 else inside(part)
            keep = 0.07 if isinstance(part, int) and part > 3 else often
            return part if part != OPEN and choose.random() < keep else variable()

        def inside(part):
            return (part[0],) + tuple(walk(one) for one in part[1:])
        return inside(atom) if isinstance(atom, tuple) else atom

    # Atoms come and go.

    def add_many(self):
        self.done(self.filled(self.fill))

    def add_one(self, atom=None):
        atom = atom or self.fresh()
        self.space.add(atom)
        self.done("(add-atom &s %s)" % written(atom))

    def add_again(self):
        self.add_one(self.present())

    def remove(self):
        atom = self.present()
        if atom:
            self.space.remove(atom)
            self.done("(remove-atom &s %s)" % written(atom))

    def define(self):
        """Functions and types lie among the atoms: such a space is copied by a transaction
        that would else be laid over it."""
        self.number += 1
        self.add_one(self.random.choice([("=", ("fn", self.number), "ann"),
                                         (":", "fn%d" % self.number, "Number")]))

    def count(self):
        pattern = self.pattern()
        n = sum(meets(pattern, atom, {}) for atom in self.space.listed())
        self.ask("(let $all (collapse (match &s %s 1)) (println! (count (size-atom $all))))"
                 % written(pattern), "(count %d)" % n)

    def batch(self):
        """One transaction adds atoms of several kinds and takes some out again."""
        code = []
        for _ in range(self.random.randint(2, 7)):
            what, atom = self.random.random(), self.present()
            if what < 0.35:
                code.append(self.filled(max(2, self.fill // 2)))
            elif what < 0.85 or not atom:
                atom = atom if atom and self.random.random() < 0.3 else self.fresh()
                self.space.add(atom)
                code.append("(add-atom &s %s)" % written(atom))
            else:
                self.space.remove(atom)
                code.append("(remove-atom &s %s)" % written(atom))
        self.done("(transaction (let* (%s) yes))" % " ".join(
            "($u%d %s)" % one for one in enumerate(code)))

    # Transforms.

    def firings(self, patterns, once=False, makes=None):
        """What a transform that takes PATTERNS answers, and adds MAKES at each firing.  None
        where the list cannot say it, as a variable of an atom may get a value."""
        shown, rows, got = variables_of(patterns), self.space.listed(), []
        there = collections.Counter(rows)
        fitting = []
        for pattern in patterns:
            values = [(atom, {}) for atom in rows]
            fitting.append([one for one in values if meets(pattern, *one)])
        if len(patterns) == 1:
            answers = (((atom,), bound) for atom, bound in fitting[0])
        else:
            both = [name for name in variables_of(patterns[:1]) if name in variables_of(patterns[1:])]
            if (any(is_open(atom) for one in fitting for atom, _ in one) or
                    not both and len(fitting[0]) * len(fitting[1]) > 100000):
                return None
            second = collections.defaultdict(list)
            for atom, bound in fitting[1]:
                second[tuple(bound[name] for name in both)].append((atom, bound))
            answers = (((atom, other), {**bound, **more}) for atom, bound in fitting[0]
                       for other, more in second[tuple(bound[name] for name in both)])
        for atoms, bound in answers:
            if any(min(there[atom], len(self.space.copies[atom])) < atoms.count(atom)
                   for atom in atoms):
                continue
            for atom in atoms:
                self.space.take(atom)
            if makes:
                self.space.add(makes)
            got.append(variables_as_one("(got%s)" % "".join(
                " " + written(bound[name]) for name in shown)))
            if once:
                break
        return "(%s)" % " ".join(got)

    def transform(self, patterns, makes=None):
        takes = ["(take %s)" % written(pattern) for pattern in patterns]
        answer = " ".join(["(got"] + variables_of(patterns)) + ")"
        if makes:
            answer = "(let $made (add-atom &s %s) %s)" % (written(makes), answer)
        return "(transform &s %s %s)" % (
            takes[0] if len(takes) == 1 else "(, %s)" % " ".join(takes), answer)

    def ask_transform(self, patterns, around, once, makes=None):
        got = self.firings(patterns, once, makes)
        if got is not None:
            self.ask("(let $g (collapse %s) (println! $g))" %
                     (around % self.transform(patterns, makes)), got)

    def ask_take(self, pattern):
        self.ask_transform([pattern], "(once %s)", True)

    def take_one(self):
        self.ask_transform([self.pattern()], self.random.choice(["(once %s)", "(transaction %s)"]),
                           True)

    def take_some(self):
        pattern = self.pattern()
        for _ in range(self.random.randint(2, 6)):
            self.ask_take(pattern)

    def two(self):
        return [self.pattern(), self.pattern("b", self.random.random() < 0.7)]

    def makes(self, patterns):
        """What a firing adds: nothing, one more copy of an atom that the last pattern
        meets, or an atom that is new or fits nothing."""
        what = self.random.random()
        if what < 0.3:
            return None
        if what < 0.7:
            fitting = [atom for atom in self.space.listed()
                       if meets(patterns[-1], atom, {}) and not is_open(atom)]
            return self.random.choice(fitting) if fitting else None
        kind = self.random.choice([kind for kind in KINDS if kind != "open"])
        return self.random.choice([("made", "it"), made(kind, self.number)])

    def every(self):
        patterns = [self.pattern()]
        self.ask_transform(patterns, "%s", False, self.makes(patterns))

    def every_pair(self):
        patterns = self.two()
        self.ask_transform(patterns, "%s", False, self.makes(patterns))

    def every_by_name(self):
        """Each atom of one kind goes with one of another kind that has the same name, as a
        job with a worker, and the firings add copies of some that wait."""
        kinds = [kind for kind in self.kinds if kind in ("edge", "three", "letter", "card", "job")]
        if kinds:
            def whole(kind, suffix):
                names = {"A": "$who", "M": "$m" + suffix, "N": "$n" + suffix}

                def walk(part):
                    return tuple(map(walk, part)) if isinstance(part, tuple) else names.get(part, part)
                return walk(KINDS[kind])
            patterns = [whole(self.random.choice(kinds), suffix) for suffix in ("", "b")]
            first, second = map(self.by_name, patterns)
            if sum(count * second[who] for who, count in first.items()) <= MOST_PAIRS:
                self.ask_transform(patterns, "%s", False, self.makes(patterns))

    def by_name(self, pattern):
        """How many atoms match PATTERN with each name."""
        names = collections.Counter()
        for atom in self.space.listed():
            found = {}
            if meets(pattern, atom, found):
                names[found.get("$who")] += 1
        return names

    def take_two(self):
        patterns = self.two()
        self.ask_transform(patterns, "(once %s)", True, self.makes(patterns))

    def renew(self):
        """The oldest goes and comes again: then it is the youngest."""
        pattern = self.pattern()
        for atom in self.space.listed():
            if meets(pattern, atom, {}):
                if is_open(atom):
                    return
                self.space.take(atom)
                self.space.add(atom)
                break
        take = written(pattern)
        self.ask("(let $g (collapse (once (transform &s (take %s) %s &s))) "
                 "(println! (renewed yes)))" % (take, take), "(renewed yes)")

    def work(self):
        """One transaction removes, takes and adds."""
        lets, names, wanted = [], [], []
        for i in range(self.random.randint(2, 6)):
            what, atom = self.random.random(), self.present()
            if what < 0.25 and atom:
                self.space.remove(atom)
                lets.append("($u%d (remove-atom &s %s))" % (i, written(atom)))
            elif what < 0.45:
                atom = atom if atom and self.random.random() < 0.5 else self.fresh()
                self.space.add(atom)
                lets.append("($u%d (add-atom &s %s))" % (i, written(atom)))
            else:
                patterns = [self.pattern("n%d" % i)]
                lets.append("($g%d (collapse (once %s)))" % (i, self.transform(patterns)))
                names.append(" $g%d" % i)
                wanted.append(" " + self.firings(patterns, once=True))
        self.ask("(println! (transaction (let* (%s) (work%s))))" % (" ".join(lets), "".join(names)),
                 "(work%s)" % "".join(wanted))


def differs(engine, path, program, switches, threads):
    """What the engine prints otherwise than the list says, or None."""
    env = {name: value for name, value in os.environ.items() if name != "CETTA_SPACE_DENSE"}
    env.update(switches)
    try:
        run = subprocess.run([engine, "--lang", "petta", "--profile", "extended", "--num-threads",
                              str(threads), "--no-results", path], capture_output=True, text=True,
                             env=env, stdin=subprocess.DEVNULL, timeout=120)
    except subprocess.TimeoutExpired:
        return "no answer within two minutes"
    lines = [variables_as_one(line) for line in run.stdout.splitlines()]
    if lines == program.expected and run.returncode == 0:
        return None
    at = next((i for i, pair in enumerate(zip(lines, program.expected)) if pair[0] != pair[1]),
              min(len(lines), len(program.expected)))
    if at >= len(program.expected):
        return "exit %d, %s" % (run.returncode, run.stderr[-300:])
    return "%s\n  wanted %s\n  got    %s" % (
        program.questions[at], program.expected[at][:600],
        lines[at][:600] if at < len(lines) else "nothing: exit %d, %s" % (run.returncode,
                                                                          run.stderr[-300:]))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("binary")
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--programs", type=int, default=60)
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--keep", help="a folder that keeps the programs")
    options = parser.parse_args()
    engine = os.path.abspath(options.binary)
    jobs = []
    for seed in range(options.seed, options.seed + options.programs):
        fill, steps, settings = ((3000, 24, AS_IT_IS) if seed % 6 == 0 else
                                 (150, 30, SETTINGS) if seed % 2 else (14, 45, SETTINGS))
        program = Program(seed, fill, steps)
        jobs += [(seed, program) + setting for setting in settings]
    with tempfile.TemporaryDirectory() as directory:
        folder = options.keep or directory
        os.makedirs(folder, exist_ok=True)

        def check(job):
            seed, program, switches, threads = job
            path = os.path.join(folder, "order-%d.metta" % seed)
            found = differs(engine, path, program, switches, threads)
            return found and "FAIL: program %d on %d thread(s) %s: %s" % (
                seed, threads, switches or "", found)
        for seed, program, _, _ in jobs:
            with open(os.path.join(folder, "order-%d.metta" % seed), "w") as out:
                out.write(program.text())
        with ThreadPoolExecutor(options.jobs) as pool:
            failures = [found for found in pool.map(check, jobs) if found]
    if failures:
        print("\n".join(failures[:6]))
        print("%d of %d runs take another atom than the one that has been there longest"
              % (len(failures), len(jobs)))
        return 1
    print("PASS: a take finds the atom that has been there longest, in %d runs of %d programs"
          % (len(jobs), options.programs))
    return 0


if __name__ == "__main__":
    sys.exit(main())
