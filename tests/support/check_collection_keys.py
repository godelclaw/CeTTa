#!/usr/bin/env python3
"""Stable key encoding and gathering by key, against the authored route and an
independent oracle."""
import argparse
import json
import os
from pathlib import Path
import random
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def text(value):
    if isinstance(value, (list, tuple)):
        return '(' + ' '.join(map(text, value)) + ')'
    return json.dumps(value)


def encode(values):
    keys, codes, firsts, positions = [], [], [], {}
    for index, key in enumerate(values):
        if key not in positions:
            positions[key] = len(keys)
            keys.append(key)
            firsts.append(index)
        codes.append(positions[key])
    return f'(List:Factorization {text(keys)} {text(codes)} {text(firsts)})'


def groups(entries, key, value):
    gathered = {}
    for entry in entries:
        gathered.setdefault(entry[key], []).append(entry[value])
    return '(' + ' '.join(f'(List:Group {text(k)} {text(v)})'
                          for k, v in gathered.items()) + ')'


def gather_calls(rng):
    """Every key once, in the order of its first entry, with the values of its
    entries in theirs.  Which keys are one is what unique-atom says."""
    tables = [[], [('b', 1), ('a', 2), ('b', 3)],
              [(0, 'x'), (4294967296, 'y'), (0, 'z'), (-1, 'x')]]
    tables += [[(f'key-{rng.randrange(size // 3 + 1)}', rng.randrange(100))
                for _ in range(size)] for size in (7, 64, 512)]
    calls = [f'!(== (list:gather {text(table)} 0 1) {groups(table, 0, 1)})'
             for table in tables]
    table = tables[3]
    calls += [
        f'!(== (list:gather {text(table)} 1 0) {groups(table, 1, 0)})',
        '!(== (list:gather ((W (K 1) 2) (W (K 2) 3) (W (K 1) 4)) 1 2) '
        '((List:Group (K 1) (2 4)) (List:Group (K 2) (3))))',
        '!(let* (($groups (list:gather ((1 a) (1.0 b)) 0 1)) ($keys (unique-atom (1 1.0)))) '
        '(== (size-atom $groups) (size-atom $keys)))',
        '!(let* (($groups (list:gather (((p $x) a) ((p $y) b)) 0 1)) ($keys (unique-atom ((p $x) (p $y))))) '
        '(== (size-atom $groups) (size-atom $keys)))',
        '!(let $x (superpose (1)) (== (list:gather (((p $x $z) a) ((p $x $z) b) ((p $z 2) c)) 0 1) '
        '((List:Group (p 1 $z) (a b)) (List:Group (p $z 2) (c)))))',
        '!(== (list:group-sums-number (((p $x) 3) (b 2) ((p $x) 4))) (((p $x) 7) (b 2)))',
        '!(== (list:gather (((f a) (f b))) 0 1) ((List:Group (f a) ((f b)))))',
    ]
    for wrong in ('((a 1) b) 0 1', '((a 1) (b)) 0 1', '((a 1)) 0 2', '((a 1)) -1 0', 'a 0 1'):
        calls.append(f'!(case (__cetta_lib_list_gather {wrong}) '
                     '(((Error $call $reason) (== $reason "expected a list of expressions, '
                     'and the places of their keys and values")) ($other $other)))')
    return calls


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cetta', required=True, type=Path)
    args = parser.parse_args()
    binary = str(args.cetta.resolve())
    rng = random.Random(230918)
    datasets = [[], ['b', 'a', 'b', 'c', 'a'], [0, 4294967296, 0, -1, 4294967296],
                ['Empty', 'true', 'a', 'e']]
    datasets += [[f'key-{rng.randrange(31)}' for _ in range(size)] for size in (7, 64, 512)]
    # HE's reader has no escape for the character 0.
    escaped = ['Empty', 'true', 'a\x00b', 'a\x00b', 'a', 'é', 'e']
    calls = []
    for values in [escaped] + datasets:
        calls.append(f'!(== (list:factorize {text(values)}) {encode(values)})')
        calls.append(f'!(== (list:factorize {text(values)}) (list:factorize-reference {text(values)}))')
    calls += [
        '!(== (list:factorize (list:from ("b" "a" "b"))) '
        '(List:Factorization ("b" "a") (0 1 0) (0 1)))',
        '!(== (list:factorize ((K 1) (K 2) (K 1))) '
        '(List:Factorization ((K 1) (K 2)) (0 1 0) (0 1)))',
        '!(== (__cetta_lib_list_factorize (1 1.0)) List:FactorizeFallback)',
        '!(== (__cetta_lib_list_factorize ((K 1) (K 1.0))) List:FactorizeFallback)',
        '!(== (list:factorize (1 1.0 2 1)) (if (== 1 1.0) '
        '(List:Factorization (1 2) (0 0 1 0) (0 2)) (List:Factorization (1 1.0 2) (0 1 2 0) (0 1 2))))',
        '!(== (list:factorize (0.0 -0.0 2.0)) (list:factorize-reference (0.0 -0.0 2.0)))',
        '!(== (__cetta_lib_list_factorize (a $open)) List:FactorizeFallback)',
    ]
    calls += gather_calls(rng)
    # Prime is opt-in (ENABLE_LANG_PRIME=1): its check runs in a binary built
    # with it.
    prime = subprocess.run([binary, '--lang', 'prime', '-e', '!(+ 1 2)'], capture_output=True)
    languages = [('petta', '(library list)', 'true'), ('he', 'list', '[True]')]
    if b'Prime is not built into this binary' not in prime.stderr:
        languages.append(('prime', 'list', '[True]'))
    probe = '!(__cetta_lib_list_factorize ("b" "a" "b"))\n'
    checks = 0
    for language, library, truth in languages:
        if language == 'he':
            calls = calls[2:]
        source = f'!(import! &self {library})\n' + probe + '\n'.join(calls)
        for reference in ('0', '1'):
            run = subprocess.run([binary, '--lang', language, '-e', source],
                cwd=ROOT, text=True, capture_output=True, timeout=120,
                env=dict(os.environ, CETTA_KEY_ENCODING_REFERENCE=reference))
            lines = run.stdout.splitlines()
            # Prime's == has rules of its own, so its encoding is the authored one.
            expected = (encode(['b', 'a', 'b']) if reference == '0' and language != 'prime'
                        else 'List:FactorizeFallback')
            if language != 'petta':
                expected = f'[{expected}]'
            wrong = [call for call, line in zip(calls, lines[-len(calls):]) if line != truth]
            assert run.returncode == 0 and lines[-len(calls) - 1:] == [expected] + [truth] * len(calls), (
                language, reference, wrong, lines[:3], run.stderr)
            checks += len(calls) + 1
    print(f'CollectionKeys {checks} 0')


if __name__ == '__main__':
    main()
