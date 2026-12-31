; A weight that nobody reads: (weight:where BODY WEIGHT) gives the answers of
; BODY, once for each answer of WEIGHT, whose value is dropped.  Each line has
; the plain program and the weighted one; where they differ both are shown.
(= (alike $answers $answers) same)

(= (one) 1)
(= (two) 2)
(= (two) 3)
(= (none) (empty))
(= (bad) (Error here bad))
(= (told $x) (progn (println! (seen $x)) $x))
(= (likes ann) tea)
(= (likes bob) tea)

; In the body of a function, however often it calls itself.
(= (fib $n) (if (< $n 2) $n (+ (fib (- $n 1)) (fib (- $n 2)))))
(= (written $n) (if (< $n 2) (weight:where $n 2)
   (weight:where (+ (written (- $n 1)) (written (- $n 2))) 1/3)))
(= (computed $n) (if (< $n 2) (weight:where $n (+ $n 1))
   (weight:where (+ (computed (- $n 1)) (computed (- $n 2))) (* 2 (one)))))
!(alike (fib 17) (written 17))
!(alike (fib 17) (computed 17))

; Every value of the weight, none, an error, and an effect before the body's.
!(alike (collapse (let $dropped (two) (one))) (collapse (weight:where (one) (two))))
!(alike (collapse (let $dropped (none) (one))) (collapse (weight:where (one) (none))))
!(alike (one) (weight:where (one) (bad)))
!(weight:where (told body) (told weight))
!(alike (collapse (two)) (collapse (weight:where (weight:where (two) (one)) 5)))

; In what a fold goes through.
!(alike (foldall + (two) 0) (foldall + (weight:where (two) 2) 0))
!(alike (foldall + (let $dropped (two) (two)) 0) (foldall + (weight:where (two) (two)) 0))
!(alike (foldall + (none) 0) (foldall + (weight:where (two) (none)) 0))
!(alike (foldall + (superpose (1 2)) 0) (foldall + (weight:where (superpose (1 2)) (one)) 0))
!(alike (foldall cons (match &self (= (likes $who) tea) $who) ())
        (foldall cons (weight:where (match &self (= (likes $who) tea) $who) 1/2) ()))
!(alike (foldall + (let $x (two) (* $x 10)) 0)
        (foldall + (weight:where (let $x (two) (* $x 10)) (one)) 0))
!(alike (foldall + (two) 0)
        (foldall + (weight:where (weight:where (two) (one)) 3) 0))
!(alike (collapse (foldall + (+ (two) (one)) 0))
        (collapse (foldall + (weight:where (+ (two) (one)) 2) 0)))
!(alike (forall (two) (|-> ($x) (> $x 1))) (forall (weight:where (two) 2) (|-> ($x) (> $x 1))))

; What a body shows is met before the body runs, so these end.
(= (count-up $n) (let $rest (count-up (+ $n 1)) (Pair 3 $rest)))
(= (count-weighted $n) (let $rest (count-weighted (weight:where (+ $n 1) 2)) (Pair 3 $rest)))
(= (count-computed $n) (let $rest (count-computed (weight:where (+ $n 1) (one))) (Pair 3 $rest)))
!(alike (collapse (let (Pair 5 $x) (count-up 0) $x))
        (collapse (let (Pair 5 $x) (count-weighted 0) $x)))
!(alike (collapse (let (Pair 5 $x) (count-up 0) $x))
        (collapse (let (Pair 5 $x) (count-computed 0) $x)))
