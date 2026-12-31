#!/usr/bin/env python3
"""Random programs with weighted rules, against the small evaluator below.

An expression answers in several ways, and each way meets some weights.  The
evaluator lists both; the engine must read the same answers with the same
factors, and its ordinary run must give the same answers."""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import random
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
NODES = 'abc'
READ = '(algebra 0 1 + *)'
MOST_WAYS = 120
# What a weight may be written as, and its values.
WEIGHTS = [('2', [2]), ('3', [3]), ('1', [1]), ('-1', [-1]), ('(+ 1 4)', [5]),
           ('(superpose (2 7))', [2, 7]), ('(empty)', [])]


class NoClaim(Exception):
    """Too many ways, or a question that the language answers in its own way."""


class Program:
    def __init__(self, rng, language):
        self.rng, self.language = rng, language
        self.names = 0
        self.several = False    # Did several rules answer a call since this was cleared?
        self.parallel = rng.random() < 0.5
        self.rules = {}      # NAME: [(PARAMETERS, BODY, WEIGHT or None, HOW)]
        self.spare = {}      # NAME: how many more rules it has, for names nobody asks about
        self.loops = {}      # NAME: (COUNT, NODE, LESS, NEXT, LAST, STEP, WEIGHT or None, HOW)
        self.typed = rng.random() < 0.4
        self.order = []
        for level in range(rng.randrange(2, 6)):
            if rng.random() < 0.25:
                self.add_loop(f'g{level}')
            else:
                self.add_function(f'f{level}')

    # Drawing
    def fresh(self):
        self.names += 1
        return f'$v{self.names}'

    def add_function(self, name):
        rng = self.rng
        arity = rng.choice([1, 1, 2])
        # An engine may have ways of its own for many rules, and for plain data.
        self.spare[name] = rng.choice([0, 0, 0, 6, 70])
        if rng.random() < 0.2:
            self.rules[name] = [([node] + [self.fresh() for _ in range(arity - 1)],
                                 ('node', rng.choice(NODES)), None, '=') for node in NODES]
            self.order.append((name, arity))
            return
        clauses = []
        covered = False
        for _ in range(rng.randrange(1, 4)):
            clauses.append(None if rng.random() < 0.5 else rng.choice(NODES))
            covered |= clauses[-1] is None
        if not covered:
            clauses += [node for node in NODES if node not in clauses]
        rules = []
        for first in clauses:
            parameters = [first or self.fresh()] + [self.fresh() for _ in range(arity - 1)]
            scope = [p for p in parameters if p.startswith('$')]
            body = self.grow(rng.randrange(0, 3), scope)
            rules.append((parameters, body, *self.rule_weight(scope)))
        self.rules[name] = rules
        self.order.append((name, arity))

    def add_loop(self, name):
        """A function that calls itself COUNT times, with what STEP makes of the node."""
        count, node, less, after = (self.fresh() for _ in range(4))
        last, step = (self.grow(self.rng.randrange(0, 2), [node]) for _ in range(2))
        self.loops[name] = (count, node, less, after, last, step, *self.rule_weight([node]))

    def rule_weight(self, scope):
        rng = self.rng
        if rng.random() < 0.45:
            return None, '='
        return self.weight(1, scope), rng.choice(['=w', '=w', 'where', 'admit'])

    def weight(self, depth, scope):
        """One of the written weights, or what `heavy` says of a node."""
        rng = self.rng
        # Prime takes no weight that a collection's steps make.
        depth = 0 if self.language == 'prime' else rng.randrange(depth)
        return ('heavy', self.grow(depth, scope)) if rng.random() < 0.4 else rng.choice(WEIGHTS)

    def grow(self, depth, scope):
        """An expression whose answers are nodes."""
        rng = self.rng
        if depth == 0:
            return ('var', rng.choice(scope)) if scope and rng.random() < 0.7 else ('node', rng.choice(NODES))
        kinds = (['let', 'if', 'case', 'match', 'size', 'again', 'join', 'map', 'fold', 'filter', 'empty'] +
                 ['let*', 'superpose', 'where'] * 3 + ['call'] * 5 * bool(self.order) +
                 ['loop'] * 2 * bool(self.loops))
        if self.language != 'prime':
            # Which branch of a hyperpose answers first is open.
            kinds += ['hyperpose' if self.parallel else 'once'] * 2
        kind = rng.choice(kinds)
        def sub(more=()):
            return self.grow(rng.randrange(depth), scope + list(more))
        if kind == 'call':
            name, arity = rng.choice(self.order)
            given = [sub() for _ in range(arity)]
            head = self.fresh() if rng.random() < 0.2 else name
            if self.language != 'prime':
                return ('call', name, given, head)
            # Prime runs an argument when a rule asks for it; this one is run first.
            names = [self.fresh() for _ in given]
            return ('let*', list(zip(names, given)), ('call', name, [('var', x) for x in names], head))
        if kind == 'loop':
            first = self.fresh()
            return ('let', first, sub(), ('loop', rng.choice(sorted(self.loops)), rng.randrange(4), first))
        if kind == 'let':
            name = self.fresh()
            return ('let', name, sub(), sub([name]))
        if kind == 'let*':
            bound, pairs = [], []
            for _ in range(rng.randrange(2, 4)):
                value, name = sub(bound), self.fresh()
                pairs.append((name, value))
                bound.append(name)
            return ('let*', pairs, sub(bound))
        if kind == 'if':
            return ('if', sub(), rng.choice(NODES), sub(), sub())
        if kind == 'case':
            name = self.fresh()
            return ('case', sub(), [(node, sub()) for node in rng.sample(NODES, rng.randrange(1, 3))],
                    (name, sub([name])))
        if kind in ('superpose', 'hyperpose'):
            return (kind, [sub() for _ in range(rng.randrange(1, 4))])
        if kind == 'where':
            return ('where', sub(), self.weight(depth, scope), rng.random() < 0.2)
        if kind == 'match':
            return ('match', rng.choice(NODES), self.fresh(), self.fresh())
        if kind == 'join':
            return ('join', rng.choice(NODES), self.fresh(), self.fresh(), self.fresh(), self.fresh())
        if kind == 'size':
            return ('size', self.fresh(), sub(), rng.randrange(4), sub(), sub())
        if kind == 'again':
            return ('again', self.fresh(), self.fresh(), self.fresh(), sub())
        if kind == 'once':
            return ('once', sub())
        if kind == 'map':
            name = self.fresh()
            return ('map', self.fresh(), self.fresh(), sub(), name, sub([name]))
        if kind == 'filter':
            name = self.fresh()
            return ('filter', self.fresh(), self.fresh(), sub(), name, sub([name]), rng.choice(NODES))
        if kind == 'fold':
            so_far, name = self.fresh(), self.fresh()
            return ('fold', self.fresh(), sub(), rng.choice(NODES), so_far, name, sub([so_far, name]))
        return ('empty',)

    # Writing
    def text(self, e):
        kind, t = e[0], self.text
        if kind in ('var', 'node'):
            return e[1]
        if kind == 'call':
            call = f'({e[3]} {" ".join(map(t, e[2]))})'
            return call if e[3] == e[1] else f'(let {e[3]} {e[1]} {call})'
        if kind == 'loop':
            return f'({e[1]} {e[2]} {e[3]})'
        if kind == 'let':
            return f'(let {e[1]} {t(e[2])} {t(e[3])})'
        if kind == 'let*':
            return f'(let* ({" ".join(f"({name} {t(value)})" for name, value in e[1])}) {t(e[2])})'
        if kind == 'if':
            return f'(if (== {t(e[1])} {e[2]}) {t(e[3])} {t(e[4])})'
        if kind == 'case':
            arms = ' '.join(f'({pattern} {t(body)})' for pattern, body in e[2] + [e[3]])
            return f'(case {t(e[1])} ({arms}))'
        if kind in ('superpose', 'hyperpose'):
            return f'({kind} ({" ".join(map(t, e[1]))}))'
        if kind == 'where':
            return f'(weight:where {t(e[1])} {self.weight_text(e[2])}{" (admit small)" if e[3] else ""})'
        if kind == 'match':
            return f'(match &self (edge {e[1]} {e[2]} {e[3]}) {e[2]} (where {e[3]}))'
        if kind == 'join':
            _, node, x, y, v, w = e
            return f'(match &self (, (edge {node} {x} {v}) (edge {x} {y} {w})) {y} (where (* {v} {w})))'
        if kind == 'size':
            return f'(let {e[1]} (collapse {t(e[2])}) (if (== (size-atom {e[1]}) {e[3]}) {t(e[4])} {t(e[5])}))'
        if kind == 'again':
            _, value, weight, factors, inner = e
            return f'(let (Weighted {value} {weight} {factors}) (weight:read {READ} {t(inner)}) (weight:where {value} {weight}))'
        if kind == 'once':
            return f'(once {t(e[1])})'
        if kind == 'map':
            _, given, mapped, inner, name, body = e
            return (f'(let {given} (collapse {t(inner)}) (let {mapped} (map-atom {given} {name} {t(body)}) '
                    f'(if (== {mapped} ()) a (car-atom {mapped}))))')
        if kind == 'filter':
            _, given, kept, inner, name, body, node = e
            return (f'(let {given} (collapse {t(inner)}) (let {kept} (filter-atom {given} {name} (== {t(body)} {node})) '
                    f'(if (== {kept} ()) a (car-atom {kept}))))')
        if kind == 'fold':
            _, given, inner, start, so_far, name, body = e
            return f'(let {given} (collapse {t(inner)}) (foldl-atom {given} {start} {so_far} {name} {t(body)}))'
        return '(empty)'

    def weight_text(self, weight):
        return f'(heavy {self.text(weight[1])})' if weight[0] == 'heavy' else weight[0]

    def rule_text(self, head, body, weight, how):
        return (f'(= {head} {body})' if weight is None else
                f'(= {head} {body} (where {self.weight_text(weight)}))' if how == 'where' else
                f'(=w {head} {body} {self.weight_text(weight)}{" (admit small)" if how == "admit" else ""})')

    def lines(self):
        out = ['(edge a b 2)', '(edge a c 3)', '(edge b c 5)', '(edge b a 1)', '(edge c c -2)',
               '(= (heavy $n) (if (== $n b) 4 1))', '(= (small $n) (< $n 4))']
        if self.typed:
            out += [f'(: {node} Node)' for node in NODES]
        for name, arity in self.order:
            if self.typed:
                out.append(f'(: {name} (-> {" ".join(["Node"] * arity)} Node))')
            for parameters, body, weight, how in self.rules[name]:
                out.append(self.rule_text(f'({name} {" ".join(parameters)})', self.text(body), weight, how))
            out += [f'(= ({name} s{i}{" $other" * (arity - 1)}) a)' for i in range(self.spare[name])]
        for name, (count, node, less, after, last, step, weight, how) in self.loops.items():
            if self.typed:
                out.append(f'(: {name} (-> Number Node Node))')
            out.append(self.rule_text(f'({name} {count} {node})', (
                f'(if (== {count} 0) {self.text(last)} (let* (({less} (- {count} 1)) ({after} {self.text(step)})) '
                f'({name} {less} {after})))'), weight, how))
        return out

    # Evaluating: the ways of an expression in order, each (ANSWER, FACTORS)
    def ways(self, e, scope):
        return list(self.each(e, scope))

    def each(self, e, scope):
        for count, way in enumerate(self.run(e, scope)):
            if count == MOST_WAYS:
                raise NoClaim
            yield way

    def then(self, ways, follow):
        """Every way of what FOLLOW makes of an answer, after the way to it."""
        for answer, factors in ways:
            for last, more in self.each(*follow(answer)):
                yield last, factors + more

    def weighed(self, body, weight, admit, scope):
        values = ([(4 if node == 'b' else 1, met) for node, met in self.each(weight[1], scope)]
                  if weight[0] == 'heavy' else [(value, ()) for value in weight[1]])
        for value, met in values:
            if not admit or value < 4:
                for answer, factors in self.each(body, scope):
                    yield answer, met + factors + (value,)

    def called(self, name, given):
        met = 0
        for parameters, body, weight, how in self.rules[name]:
            if all(p.startswith('$') or p == value for p, value in zip(parameters, given)):
                scope = dict(zip(parameters, given))
                met += 1
                self.several |= met > 1
                yield from (self.weighed(body, weight, how == 'admit', scope) if weight else
                            self.each(body, scope))

    def in_order(self, e, scope, what):
        """The ways of E, where WHAT of them makes a difference by its order."""
        before, self.several = self.several, False
        found = self.ways(e, scope)
        # HE may try the rules of a large function in another order, and Prime
        # collect answers in another one.
        if (self.language == 'prime' or self.language == 'he' and self.several) and len(set(map(what, found))) > 1:
            raise NoClaim
        self.several |= before
        return found

    def collected(self, e, scope):
        return [answer for answer, _ in self.in_order(e, scope, lambda way: way[0])]

    def needs_answers(self, steps):
        """Prime may say NoReturn of a collection's step that has no answer."""
        if self.language == 'prime' and not all(steps):
            raise NoClaim

    def arguments(self, expressions, scope):
        found = [([], ())]
        for expression in expressions:
            found = [(values + [value], factors + more) for values, factors in found
                     for value, more in self.each(expression, scope)]
            if len(found) > MOST_WAYS:
                raise NoClaim
        return found

    def run(self, e, scope):
        kind = e[0]
        each = lambda inner: self.each(inner, scope)
        if kind == 'node':
            yield e[1], ()
        elif kind == 'var':
            yield scope[e[1]], ()
        elif kind == 'call':
            for given, factors in self.arguments(e[2], scope):
                for answer, more in self.called(e[1], given):
                    yield answer, factors + more
        elif kind == 'loop':
            count, node, less, after, last, step, weight, how = self.loops[e[1]]
            body = ('let', after, step, ('loop', e[1], e[2] - 1, after)) if e[2] else last
            inner = {node: scope[e[3]]}
            yield from self.weighed(body, weight, how == 'admit', inner) if weight else self.each(body, inner)
        elif kind == 'let':
            yield from self.then(each(e[2]), lambda value: (e[3], {**scope, e[1]: value}))
        elif kind == 'let*':
            inner = e[2]
            for name, value in reversed(e[1]):
                inner = ('let', name, value, inner)
            yield from self.run(inner, scope)
        elif kind == 'if':
            yield from self.then(each(e[1]), lambda value: (e[3] if value == e[2] else e[4], scope))
        elif kind == 'case':
            found = self.ways(e[1], scope)
            if not found and self.language == 'he':
                raise NoClaim    # HE goes on with Empty.
            arms = dict(e[2])
            yield from self.then(found, lambda value: (arms[value], scope) if value in arms else
                                 (e[3][1], {**scope, e[3][0]: value}))
        elif kind in ('superpose', 'hyperpose'):
            for part in e[1]:
                yield from each(part)
        elif kind == 'where':
            yield from self.weighed(e[1], e[2], e[3], scope)
        elif kind == 'match':
            yield from ((y, (w,)) for x, y, w in EDGES if x == e[1])
        elif kind == 'join':
            yield from ((end, (v * w,)) for x, y, v in EDGES if x == e[1]
                        for z, end, w in EDGES if z == y)
        elif kind == 'size':
            yield from each(e[4] if len(self.ways(e[2], scope)) == e[3] else e[5])
        elif kind == 'again':
            yield from ((answer, (product_of(factors),)) for answer, factors in each(e[4]))
        elif kind == 'once':
            yield from self.in_order(e[1], scope, lambda way: way)[:1]
        elif kind == 'map':
            elements = [('let', e[4], ('node', answer), e[5]) for answer in self.collected(e[3], scope)]
            self.needs_answers(self.ways(element, scope) for element in elements)
            for answers, factors in self.arguments(elements, scope):
                yield (answers[0] if answers else 'a'), factors
        elif kind == 'filter':
            kept, met = [], ()
            for element in self.collected(e[3], scope):
                ways = self.ways(e[5], {**scope, e[4]: element})
                if len(ways) != 1:
                    raise NoClaim    # PeTTa asks only whether the test can hold,
                (answer, factors), = ways
                holds = answer == e[6]
                kept += [element] * holds
                met += factors if holds or self.language != 'petta' else ()    # and a no weighs nothing.
            yield (kept[0] if kept else 'a'), met
        elif kind == 'fold':
            found = [(e[3], ())]
            for element in self.collected(e[2], scope):
                steps = [list(self.then([way], lambda so_far: (e[6], {**scope, e[4]: so_far, e[5]: element})))
                         for way in found]
                self.needs_answers(steps)
                found = [way for step in steps for way in step]
                if len(found) > MOST_WAYS:
                    raise NoClaim
            yield from found


def product_of(factors):
    product = 1
    for factor in factors:
        product *= int(factor)
    return product


EDGES = [('a', 'b', 2), ('a', 'c', 3), ('b', 'c', 5), ('b', 'a', 1), ('c', 'c', -2)]


def read(source):
    stack = [[]]
    for token in source.replace('(', ' ( ').replace(')', ' ) ').split():
        if token == '(':
            stack.append([])
        elif token == ')':
            done = tuple(stack.pop())
            stack[-1].append(done)
        else:
            stack[-1].append(token)
    assert len(stack) == 1, source
    return stack[0]


def shown(ways):
    return Counter((answer, tuple(sorted(factors))) for answer, factors in ways)


def one_program(command, language, seed, queries):
    """What differs, as text, and how many runs Prime left unfinished."""
    rng = random.Random(seed)
    program = Program(rng, language)
    wanted = []
    while len(wanted) < queries:
        expression = program.grow(3, [])
        try:
            wanted.append((expression, program.ways(expression, {})))
        except NoClaim:
            pass
    lines = program.lines()
    for index, (expression, _) in enumerate(wanted):
        source = program.text(expression)
        lines += [f'!(let $answer (collapse (weight:read {READ} {source})) (answer {index} read $answer))',
                  f'!(let $answer (collapse {source}) (answer {index} plain $answer))']
    with tempfile.TemporaryDirectory(prefix='cetta-weighted-') as folder:
        path = Path(folder) / 'program.metta'
        path.write_text('\n'.join(lines) + '\n')
        run = subprocess.run(command + [str(path)], cwd=folder, capture_output=True, text=True,
                             stdin=subprocess.DEVNULL, timeout=120)
    got = {}
    for line in run.stdout.splitlines():
        line = line.strip()
        line = line[1:-1] if line.startswith('[') else line
        if line.startswith('(answer '):
            for _, index, kind, value in read(line.replace('), (answer', ') (answer')):
                got.setdefault((int(index), kind), []).append(value)
    problems = []
    missing = 2 * queries - len(got)
    # Prime says so when a search is beyond what it can hold.
    unfinished = missing if language == 'prime' and missing == run.stdout.count('(Incomplete ') else 0
    for index, (expression, ways) in enumerate(wanted):
        reading, plain = got.get((index, 'read')), got.get((index, 'plain'))
        if unfinished and not (reading and plain):
            continue
        try:
            (reading,), (plain,) = reading, plain
            factors = shown((answer, [int(f[3]) for f in provenance[1]]) for _, answer, _, provenance in reading)
            product = all(int(weight) == product_of(factor[3] for factor in provenance[1])
                          for _, _, weight, provenance in reading)
        except (TypeError, ValueError, IndexError):
            problems.append(f'{program.text(expression)}\n    answered {str(reading)[:300]} and {str(plain)[:200]}'
                            f' of {len(ways)} in\n' + '\n'.join(x[:300] for x in run.stdout.splitlines()
                                                                if 'Incomplete' in x or 'Error' in x)[:900])
            continue
        if factors != shown(ways) or not product:
            problems.append(f'{program.text(expression)}\n    read   {sorted(factors.items(), key=str)}'
                            f'\n    wanted {sorted(shown(ways).items(), key=str)}')
        if Counter(plain) != Counter(answer for answer, _ in ways):
            problems.append(f'{program.text(expression)}\n    ordinary run {sorted(plain, key=str)}'
                            f'\n    wanted       {sorted(answer for answer, _ in ways)}')
    if problems:
        return '\n'.join([f'{language}, seed {seed}, exit {run.returncode} {run.stderr[-300:]}'] +
                         program.lines() + problems[:2]), unfinished
    return '', unfinished


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cetta', type=Path, required=True)
    parser.add_argument('--languages', nargs='+', default=['petta', 'he', 'prime'])
    parser.add_argument('--programs', type=int, default=500)
    parser.add_argument('--queries', type=int, default=8)
    parser.add_argument('--seed', type=int, default=0)
    parser.add_argument('--workers', type=int, default=min(4, os.cpu_count() or 1))
    args = parser.parse_args()
    binary = str(args.cetta.resolve())
    # Prime is opt-in (ENABLE_LANG_PRIME=1): its lane runs in a binary built with it.
    prime = subprocess.run([binary, '--lang', 'prime', '-e', '!(+ 1 2)'], capture_output=True)
    languages = [language for language in args.languages
                 if language != 'prime' or b'Prime is not built into this binary' not in prime.stderr]
    checked = failed = unfinished = 0
    for language in languages:
        command = [binary, '--lang', language] + ([] if language == 'prime' else ['--profile', 'extended'])
        with ThreadPoolExecutor(args.workers) as pool:
            for problem, left in pool.map(lambda seed: one_program(command, language, seed, args.queries),
                                          range(args.seed, args.seed + args.programs)):
                checked += 1
                unfinished += left
                if problem:
                    failed += 1
                    if failed <= 3:
                        print(problem)
    print(f'WeightedPrograms {checked} {failed}' + f', {unfinished} runs unfinished' * bool(unfinished))
    # A few are expected; more would leave nothing tested.
    raise SystemExit(failed != 0 or unfinished > checked * args.queries // 10)


if __name__ == '__main__':
    main()
