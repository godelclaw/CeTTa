; A weight that nobody reads: (weight:where BODY WEIGHT) gives the answers of
; BODY, once for each answer of WEIGHT, as a let does that never uses its
; variable.  Each line has the plain program and the weighted one; where they
; differ both are shown.
(= (alike $answers $answers) same)

(= (one) 1)
(= (two) 2)
(= (two) 3)
(= (none) (empty))
(= (bad) (Error here bad))
(= (told $x) (let $seen (println! (seen $x)) $x))

; In the body of a function, however often it calls itself, and typed.
(= (fib $n) (if (< $n 2) $n (+ (fib (- $n 1)) (fib (- $n 2)))))
(= (written $n) (if (< $n 2) (weight:where $n 2)
   (weight:where (+ (written (- $n 1)) (written (- $n 2))) 1/3)))
(: computed (-> Number Number))
(= (computed $n) (if (< $n 2) (weight:where $n (+ $n 1))
   (weight:where (+ (computed (- $n 1)) (computed (- $n 2))) (* 2 (one)))))
!(alike (fib 15) (written 15))
!(alike (fib 15) (computed 15))

; Every value of the weight, none, an error, and an effect before the body's.
!(alike (collapse (let $dropped (two) (one))) (collapse (weight:where (one) (two))))
!(alike (collapse (let $dropped (none) (one))) (collapse (weight:where (one) (none))))
!(alike (collapse (let $dropped (bad) (one))) (collapse (weight:where (one) (bad))))
!(weight:where (told body) (told weight))
!(alike (collapse (two)) (collapse (weight:where (weight:where (two) (one)) 5)))

; A body written for the minimal instructions, and one that gives up its call.
(= (stepped $x) (function (chain (eval (one)) $y (return ($x $y)))))
(= (stepped-weighted $x) (weight:where (function (chain (eval (one)) $y (return ($x $y)))) 2))
!(alike (stepped a) (stepped-weighted a))
(= (refuses $x) (weight:where NotReducible 2))
!(collapse (refuses a))

; In the step of a map, of a fold and of a filter.
!(let $list (1 2 3) (alike (map-atom $list $x (st (+ $x 1)))
                           (map-atom $list $x (st (weight:where (+ $x 1) (one))))))
!(let $list (1 2 3) (alike (foldl-atom $list 0 $all $x (+ $all $x))
                           (foldl-atom $list 0 $all $x (weight:where (+ $all $x) 2))))
!(let $list (1 2 3) (alike (filter-atom $list $x (> $x 1))
                           (filter-atom $list $x (weight:where (> $x 1) (one)))))

; An operation refuses what a weight stands at, as it is written.
(= (unequal $n) (== True (weight:where $n 2)))
(= (unadded) (+ 1 (weight:where "a" (one))))
!(collapse (unequal 1))
!(collapse (unadded))

; A rule holds a value whose parts are the same many times over; another call
; with a weight reads the rules.
(= (diamond $n) (if (== $n 0) leaf (let $d (diamond (- $n 1)) (d $d $d))))
(: size-of (-> Atom Number))
(= (size-of $x) (function (chain (eval (size-atom $x)) $n (return $n))))
!(let $d (diamond 50) (add-atom &self (= (kept) $d)))
!(let $d (kept) (weight:where (size-of $d) 2))
!(let $d (diamond 50) (let $part (weight:where $d (one)) (add-atom &self (= (kept-too) (weight:where $part 2)))))
!(let $d (kept-too) (size-atom $d))
