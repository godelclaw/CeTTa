#!/usr/bin/env python3
"""Arithmetic with weighted answers (lib/weights.metta) against sums worked out here.

An expression is drawn at random as a list of ways, (ANSWER, WEIGHT) in order,
together with its MeTTa text.  What the library answers in PeTTa, HE and Prime
is compared with sums over those ways."""
import argparse
from pathlib import Path
import random
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
NODES = 'abcdef'
INFINITY = 'TropicalInfinity'
ALGEBRAS = {
    'rational': (0, 1, lambda x, y: x + y, lambda x, y: x * y),
    'best': (0, 1, max, lambda x, y: x * y),
    'cheapest': (INFINITY, 0, lambda x, y: y if x == INFINITY else min(x, y),
                 lambda x, y: x + y),
}


def text(value):
    return '(' + ' '.join(map(text, value)) + ')' if isinstance(value, tuple) else str(value)


def read(source):
    """The expressions of SOURCE as nested tuples, numbers as numbers."""
    stack = [[]]
    for token in source.replace('(', ' ( ').replace(')', ' ) ').split():
        if token == '(':
            stack.append([])
        elif token == ')':
            done = tuple(stack.pop())
            stack[-1].append(done)
        else:
            try:
                stack[-1].append(int(token))
            except ValueError:
                try:
                    stack[-1].append(float(token))
                except ValueError:
                    stack[-1].append(token)
    assert len(stack) == 1, source
    return stack[0]


class Draw:
    """Random expressions over the rules of one graph, in one algebra."""

    def __init__(self, rng, name, language):
        self.rng, self.name, self.language = rng, name, language
        self.zero, self.one, self.plus, self.times = ALGEBRAS[name]
        self.edges = [(rng.choice(NODES), rng.choice(NODES), self.weight()) for _ in range(9)]
        # A node without a rule of its own would stay as a call in HE and Prime.
        self.edges += [(node, node, self.weight()) for node in NODES]

    def weight(self):
        return self.rng.choice([1, 2, 3, 5, 0.5, 0.25] + ([-1, -2] if self.name == 'rational' else [0]))

    def program(self):
        rules = [f'(=w (link {x}) {y} {w})' for x, y, w in self.edges]
        return rules + [f'(edge {x} {y} {w})' for x, y, w in self.edges]

    def link(self, ways):
        return [(y, self.times(v, w)) for node, v in ways for x, y, w in self.edges if x == node]

    def sums(self, ways):
        out = {}
        for answer, weight in ways:
            out[answer] = self.plus(out.get(answer, self.zero), weight)
        return out

    def expression(self, depth):
        """(TEXT, WAYS); the ways of a merged expression are its sums."""
        algebra = f'(weights:{self.name})'
        kind = self.rng.choice(['link', 'facts', 'node'] if depth == 0 else
                               ['plus', 'scale', 'then', 'both', 'merge', 'steps', 'link'])
        node = self.rng.choice(NODES)
        if kind == 'node':
            return node, [(node, self.one)]
        if kind == 'link':
            return f'(link {node})', self.link([(node, self.one)])
        x = f'$x{depth}{self.rng.randrange(10**6)}'
        if kind == 'facts':
            return (f'(match &self (edge {node} {x} {x}w) {x} (where {x}w))',
                    [(y, self.times(self.one, w)) for x, y, w in self.edges if x == node])
        a, ways = self.expression(depth - 1)
        if kind == 'scale':
            weight = self.weight()
            return f'(weight:where {a} {weight})', [(y, self.times(weight, w)) for y, w in ways]
        if kind == 'then':
            return f'(let {x} {a} (link {x}))', self.link(ways)
        if kind == 'merge':
            return f'(weights:merge {algebra} {a})', list(self.sums(ways).items())
        if kind == 'steps':
            count = self.rng.randrange(4)
            for _ in range(count):
                ways = self.link(self.sums(ways).items())
            return f'(weights:steps {algebra} {count} link {a})', list(self.sums(ways).items())
        b, others = self.expression(depth - 1)
        if kind == 'plus':
            return f'(superpose ({a} {b}))', ways + others
        # A times B, summed over the answers of one of them.
        y, kept = x + 'y', self.rng.choice([0, 1])
        return (f'(let ({x} {y}) (let* (({x}a {a}) ({y}a {b})) ({x}a {y}a)) {[x, y][kept]})',
                [((p, q)[kept], self.times(v, w)) for p, v in ways for q, w in others])


def close(left, right):
    if isinstance(left, (int, float)) and isinstance(right, (int, float)):
        return abs(left - right) <= 1e-9 * max(1, abs(left), abs(right))
    return left == right


def same(got, wanted):
    return set(got) == set(wanted) and all(close(got[key], wanted[key]) for key in wanted)


class Engine:
    def __init__(self, binary, language):
        self.language = language
        self.command = [str(binary), '--lang', language] + ([] if language == 'prime' else ['--profile', 'extended'])

    def answers(self, program, queries, limit=120):
        """{NAME: VALUE} for the queries (NAME, EXPRESSION), each answering once."""
        with tempfile.TemporaryDirectory(prefix='cetta-weights-') as folder:
            path = Path(folder) / 'program.metta'
            path.write_text('\n'.join(
                ['!(import! &self (library weights))'] + program +
                [f'!(let $answer {expression} (answer {name} $answer))' for name, expression in queries]) + '\n')
            run = subprocess.run(self.command + [str(path)], cwd=ROOT, capture_output=True, text=True,
                                 stdin=subprocess.DEVNULL, timeout=limit)
        assert run.returncode == 0, (self.language, run.stdout[-2000:], run.stderr[-2000:])
        out = {}
        for line in run.stdout.splitlines():
            line = line.strip()
            if line.startswith('['):
                line = line[1:-1]
            if line.startswith('(answer '):
                (_, name, value), = read(line)
                assert name not in out, (self.language, 'answered twice', line)
                out[name] = value
        missing = [query for query in queries if query[0] not in out]
        assert not missing, (self.language, missing, run.stdout[-2000:])
        return out


def table(sums, tag='Sum'):
    """((Sum ANSWER WEIGHT) ...) as a dictionary that keeps the order."""
    out = {}
    for name, answer, weight in sums:
        assert name == tag and answer not in out, sums
        out[answer] = weight
    return out


def random_sums(engine, rng, rounds):
    checked = 0
    for name in ALGEBRAS:
        draw = Draw(rng, name, engine.language)
        algebra = f'(weights:{name})'
        queries, wanted = [], {}
        for index in range(rounds):
            source, ways = draw.expression(3)
            while len(ways) > 400:
                source, ways = draw.expression(3)
            wanted[index] = source, ways
            queries += [(f'sums{index}', f'(weights:sums {algebra} {source})'),
                        (f'total{index}', f'(weights:total {algebra} {source})'),
                        (f'ways{index}', f'(weights:ways {algebra} {source})'),
                        (f'order{index}', f'(let $all (collapse {source}) (unique-atom $all))')]
            if name == 'rational':
                queries += [
                    (f'heaviest{index}', f'(weights:sums {algebra} (weights:heaviest 2 {source}))'),
                    (f'lightest{index}', f'(weights:sums {algebra} (weights:lightest 3 {source}))')]
        got = engine.answers(draw.program(), queries)
        for index, (source, ways) in wanted.items():
            where = engine.language, name, source
            total = draw.zero
            for _, weight in ways:
                total = draw.plus(total, weight)
            sums = table(got[f'sums{index}'])
            assert same(sums, draw.sums(ways)), (where, sums, draw.sums(ways))
            assert close(got[f'total{index}'], total), (where, got[f'total{index}'], total)
            listed = [(answer, weight) for _, answer, weight, _ in got[f'ways{index}']]
            assert (len(listed) == len(ways) and
                    all(close(w, v) and x == y for (x, w), (y, v) in
                        zip(sorted(listed, key=str), sorted(ways, key=str)))) or \
                   same(draw.sums(listed), draw.sums(ways)) and len(listed) == len(ways), (where, listed, ways)
            # The answers of the sums are those of the ordinary run, each once.
            assert set(got[f'order{index}']) == set(sums), (where, got[f'order{index}'], sums)
            checked += 4
            if name == 'rational':
                for kind, count, sign in (('heaviest', 2, -1), ('lightest', 3, 1)):
                    best = dict(sorted(sums.items(), key=lambda item: sign * item[1])[:count])
                    best = [item for item in sums.items() if item[0] in best]
                    ranked = list(table(got[f'{kind}{index}']).items())
                    assert ranked == best, (where, kind, ranked, best)
                    checked += 1
    return checked


def written_cases(engine):
    program = ['(=w (link a) b 2)', '(=w (link a) c 3)', '(=w (link b) d 5)', '(=w (link c) d 7)',
               '(=w (link c) e 1)', '(=w (rung (at $n)) (at (+ $n 1)) 1)', '(=w (rung (at $n)) (at (+ $n 1)) 1)',
               '(=w (coin) heads True)', '(=w (coin) heads False)', '(=w (coin) tails False)',
               '(=w (pair p) q (Vector (1 2)))', '(=w (pair p) q (Vector (3 4)))', '(=w (pair q) r (Vector (10 1)))',
               '(=w (turn p) q (Complex 0 1))', '(=w (turn q) r (Complex 0 1))',
               '(=w (open) (k $x $x) 2)', '(=w (open) (k $y $y) 3)', '(= (which) link)',
               '(= (two $x) (let $y (link $x) (link $y)))']
    rational = '(weights:rational)'
    cases = [
        ('empty', f'(weights:sums {rational} (empty))', ()),
        ('nothing', f'(weights:total {rational} (empty))', 0),
        ('nowhere', '(weights:total (weights:cheapest) (empty))', INFINITY),
        ('constant', f'(weights:sums {rational} 7)', (('Sum', 7, 1),)),
        ('two', f'(weights:sums {rational} (two a))', (('Sum', 'd', 31), ('Sum', 'e', 3))),
        ('best', '(weights:sums (weights:best) (two a))', (('Sum', 'd', 21), ('Sum', 'e', 3))),
        ('minus', f'(weights:sums {rational} (superpose ((link a) (weight:where (link a) -1))))',
         (('Sum', 'b', 0), ('Sum', 'c', 0))),
        ('shares', f'(weights:sums {rational} (weights:shares (superpose ((link a) (weight:where b 3)))))',
         (('Sum', 'b', 0.625), ('Sum', 'c', 0.375))),
        ('mean', '(weights:mean (superpose ((weight:where 10 1) (weight:where 20 3))))', 17.5),
        # As many ways as 2^100, and as many steps as 100.
        ('rungs', f'(weights:sums {rational} (weights:steps {rational} 100 rung (at 0)))',
         (('Sum', ('at', 100), 2 ** 100),)),
        ('named', f'(let $f (which) (weights:sums {rational} (weights:steps {rational} 1 $f a)))',
         (('Sum', 'b', 2), ('Sum', 'c', 3))),
        ('held', f'(let $e {rational} (weights:sums $e (link a)))', (('Sum', 'b', 2), ('Sum', 'c', 3))),
        ('none', f'(weights:sums {rational} (weights:heaviest 0 (link a)))', ()),
        ('vector', '(weights:sums (weights:vector 2) (weights:steps (weights:vector 2) 2 pair p))',
         (('Sum', 'r', ('Vector', (40, 6))),)),
        ('complex', '(weights:sums (weights:complex) (weights:steps (weights:complex) 2 turn p))',
         (('Sum', 'r', ('Complex', -1, 0)),)),
        ('list', f'(weights:sums {rational} (collapse (link a)))', (('Sum', ('b', 'c'), 1),)),
    ]
    got = engine.answers(program, [(name, expression) for name, expression, _ in cases])
    for name, expression, wanted in cases:
        assert got[name] == wanted, (engine.language, expression, got[name], wanted)
    truth = ('answer', 'truth')
    coins = engine.answers(program, [('coins', '(weights:sums (weights:boolean) (coin))'),
                                     ('open', f'(weights:sums {rational} (open))')])
    assert [str(weight).lower() for _, _, weight in coins['coins']] == ['true', 'false'], coins
    # Answers that differ in their variables' names are one where unique-atom says so.
    weights = [weight for _, _, weight in coins['open']]
    assert weights == ([2, 3] if engine.language == 'petta' else [5]), coins
    # Merging early changes no sum that is taken later, and stands for the answers.
    kept = engine.answers(program, [
        ('late', f'(let $sums (weights:sums {rational} (two a)) (weights:sums {rational} (weights:from $sums)))'),
        ('early', f'(weights:sums {rational} (let $x (weights:merge {rational} (superpose ((link a) (link a)))) (link $x)))')])
    assert kept == {'late': (('Sum', 'd', 31), ('Sum', 'e', 3)), 'early': (('Sum', 'd', 62), ('Sum', 'e', 6))}, kept
    return len(cases) + 4


def large_sums(engine):
    """Many ways to many answers: work that grows with their square would run into the limit."""
    size, nodes = (400, 150) if engine.language == 'prime' else (4000, 1500)
    rational = '(weights:rational)'
    program = [f'(edge x{index % nodes} {index % 7 + 1})' for index in range(size)] + ['(=w (stay $x) $x 2)']
    wanted = {}
    for index in range(size):
        wanted[f'x{index % nodes}'] = wanted.get(f'x{index % nodes}', 0) + index % 7 + 1
    ways = '(match &self (edge $to $w) $to (where $w))'
    got = engine.answers(program, [
        ('sums', f'(weights:sums {rational} {ways})'),
        ('total', f'(weights:total {rational} {ways})'),
        ('steps', f'(weights:sums {rational} (weights:steps {rational} 1 stay {ways}))'),
        ('heaviest', f'(weights:sums {rational} (weights:heaviest 3 {ways}))')] )
    assert table(got['sums']) == wanted and got['total'] == sum(wanted.values())
    assert table(got['steps']) == {answer: 2 * weight for answer, weight in wanted.items()}
    assert len(got['heaviest']) == 3 and sorted((w for _, _, w in got['heaviest']), reverse=True) == \
        sorted(wanted.values(), reverse=True)[:3]
    return 4


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cetta', type=Path, required=True)
    parser.add_argument('--languages', nargs='+', default=['petta', 'he', 'prime'])
    parser.add_argument('--rounds', type=int, default=12)
    args = parser.parse_args()
    binary = args.cetta.resolve()
    # Prime is opt-in (ENABLE_LANG_PRIME=1): its lane runs in a binary built with it.
    prime = subprocess.run([str(binary), '--lang', 'prime', '-e', '!(+ 1 2)'], capture_output=True)
    built = b'Prime is not built into this binary' not in prime.stderr
    checks = 0
    for language in args.languages:
        if language == 'prime' and not built:
            continue
        engine = Engine(binary, language)
        checks += written_cases(engine)
        checks += random_sums(engine, random.Random(20261231), args.rounds)
        checks += large_sums(engine)
    print(f'Weights {checks} 0')


if __name__ == '__main__':
    main()
