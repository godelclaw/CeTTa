; Weights that are met inside functions.  A reading gives each answer of the
; program with the product of the weights on its way, in whatever the functions
; do; the weights here are primes, so each product tells its way.
(= (shown (Weighted $value $weight $from)) (is $value $weight))
(= (whole (Weighted $value $weight (provenance $factors)))
   (== $weight (foldl-atom $factors 1 $product $factor
      (let (Factor $met $source $each) $factor (* $product $each)))))

(=w (twice $n) (* 2 $n) 3)
(= (fib $n) (if (< $n 2) $n (weight:where (+ (fib (- $n 1)) (fib (- $n 2))) 2)))
(=w (depth Nil) 0 5)
(=w (depth (Cons $head $rest)) (+ 1 (depth $rest)) 7)
(= (make $n) (if (== $n 0) Nil (let $rest (make (- $n 1)) (Cons $n $rest))))
(= (down $n) (if (== $n 0) (weight:where done 2) (down (- $n 1))))
!(shown (weight:read (algebra 0 1 + *) (twice 4)))
!(shown (weight:read (algebra 0 1 + *) (fib 10)))
!(whole (weight:read (algebra 0 1 + *) (fib 12)))
!(shown (weight:read (algebra 0 1 + *) (let $list (make 6) (depth $list))))
!(shown (weight:read (algebra 0 1 + *) (down 2000)))
!(shown (weight:read (algebra 0 1 + *) (fib (fib 5))))

; Weights written in a body: a number, one that is computed, one that weighs
; itself, one with two values, one with none, a word, and an error.
(= (computed $n) (weight:where (+ $n 1) (* $n 2)))
(= (weighed-weight $n) (weight:where (+ $n 1) (twice $n)))
(= (two-values $n) (weight:where (+ $n 1) (superpose (2 3))))
(= (no-value $n) (weight:where (+ $n 1) Empty))
(= (a-word $n) (weight:where (+ $n 1) heavy))
(= (an-error $n) (weight:where (+ $n 1) (/ $n 0)))
(= (nested $n) (weight:where (weight:where (twice $n) 5) 11))
(= (unused $n) (let $x (weight:where 1 17) $n))
!(shown (weight:read (algebra 0 1 + *) (computed 3)))
!(shown (weight:read (algebra 0 1 + *) (computed 0)))
!(shown (weight:read (algebra 0 1 + *) (weighed-weight 3)))
!(collapse (shown (weight:read (algebra 0 1 + *) (two-values 3))))
!(collapse (shown (weight:read (algebra 0 1 + *) (no-value 3))))
!(collapse (weight:read (algebra 0 1 + *) (an-error 3)))
!(shown (weight:read (algebra 0 1 + *) (nested 3)))
!(shown (weight:read (algebra 0 1 + *) (unused 3)))

; In conditions, keys and arms, and where nothing answers.
(= (kind $n) (case (weight:where (% $n 3) 2)
   ((0 (weight:where zero 3)) (1 one) ($other (weight:where (rest $other) (+ $other 5))))))
(= (absent $n) (case (weight:where Empty 2) ((0 zero) (Empty (weight:where none 3)))))
(= (part $n) (case (twice $n) ((2 two) (4 four))))
(= (after $n) (let $x (part $n) (weight:where (got $x) 13)))
(= (tested $n) (if (weight:where (> $n 2) 2) (twice $n) (weight:where no 19)))
!(shown (weight:read (algebra 0 1 + *) (kind (superpose (3 4 5)))))
!(shown (weight:read (algebra 0 1 + *) (absent 1)))
!(shown (weight:read (algebra 0 1 + *) (after 1)))
!(collapse (shown (weight:read (algebra 0 1 + *) (after 3))))
!(shown (weight:read (algebra 0 1 + *) (tested (superpose (1 3)))))

; Declared types.
(: typed (-> Number Number))
(= (typed $n) (if (== $n 0) 0 (weight:where (+ 1 (typed (- $n 1))) 2)))
(: same (-> $t $t))
(=w (same $x) $x 3)
!(shown (weight:read (algebra 0 1 + *) (typed 4)))
!(shown (weight:read (algebra 0 1 + *) (+ 1 (same (twice 2)))))

; Functions that take what is written: their body stands where the call was.
(: run (-> Atom %Undefined%))
(=w (run $code) $code 7)
(: written (-> Atom Atom))
(=w (written $code) $code 11)
(: listed (-> Expression Expression))
(=w (listed $code) $code 13)
(: priced (-> Atom %Undefined%))
(=w (priced $code) $code (+ 1 $code))
(: choose (-> %Undefined% Atom Atom %Undefined%))
(=w (choose $condition $then $else) (if $condition $then $else) 5)
(: with (-> Atom %Undefined% Atom %Undefined%))
(=w (with $name $value $body) (let $name $value $body) 5)
(: inside (-> Atom %Undefined%))
(= (inside $code) (weight:where $code 17))
(= (takes $x) (got $x))
(=w (takes-weighed $x) (got $x) 13)
(= (uses $n) (+ (run (+ $n 1)) (inside (* $n 2))))
(= (chooses $n) (choose (> $n 2) (twice $n) (run $n)))
(= (names $n) (with $x (twice $n) (+ $x 1)))
!(shown (weight:read (algebra 0 1 + *) (run (+ 1 2))))
!(shown (weight:read (algebra 0 1 + *) (let $syntax (written (+ 1 2)) (run $syntax))))
!(shown (weight:read (algebra 0 1 + *) (let $x (listed (+ 1 2)) $x)))
!(shown (weight:read (algebra 0 1 + *) (priced (twice 2))))
!(shown (weight:read (algebra 0 1 + *) (uses 3)))
!(shown (weight:read (algebra 0 1 + *) (chooses (superpose (1 3)))))
!(shown (weight:read (algebra 0 1 + *) (names 4)))
!(shown (weight:read (algebra 0 1 + *) (takes (written (twice 2)))))
!(shown (weight:read (algebra 0 1 + *) (takes-weighed (written (twice 2)))))

; The weight of a rule changes, and another rule comes, between two readings of
; one function.
(=w (step $n) (+ $n 1) 2)
(= (steps $n) (+ (step $n) 1))
!(shown (weight:read (algebra 0 1 + *) (steps 1)))
!(remove-atom &self (=w (step $n) (+ $n 1) 2))
!(add-atom &self (=w (step $n) (+ $n 1) 5))
!(shown (weight:read (algebra 0 1 + *) (steps 1)))
!(steps 1)
!(add-atom &self (=w (step $n) (+ $n 2) 7))
!(collapse (shown (weight:read (algebra 0 1 + *) (steps 1))))

; Other algebras: the sum of the weights, and a product that the program
; defines.
(= (joined $a $b) ($a $b))
!(shown (weight:read (algebra 0 0 min +) (typed 4)))
!(shown (weight:read (algebra 0 1 + joined) (depth (Cons a (Cons b Nil)))))

; The program as it is, where nobody reads.
!(fib 10)
!(uses 3)
!(collapse (two-values 3))
