; Weights that are met inside functions.  A reading gives each answer of the
; program with the product of the weights on its way, in whatever the functions
; do; the weights here are primes, so each product tells its way.
!(import! &self (library str))
(= (shown $answers)
   (map-atom $answers $answer (let (Weighted $value $weight $from) $answer (is $value $weight))))
(= (times-all ()) 1)
(= (times-all (cons (Factor $met $source $weight) $rest)) (* $weight (times-all $rest)))
(= (named (Factor $met $source $weight)) $met)
; The factors of an answer: they multiply to its weight, and each was met once.
(= (whole (Weighted $value $weight (provenance $factors)))
   (and (== $weight (times-all $factors))
        (== (length $factors) (length (unique-atom (map-atom $factors $factor (named $factor)))))))
(= (all-whole $answers) (foldl-atom $answers True $so-far $answer (and $so-far (whole $answer))))

(=w (link a) b 2)
(=w (link a) c 3)
(=w (link b) d 5)
(=w (link c) d 7)
(=w (link d) e 11)
(= (reach $x) (link $x))
(= (reach $x) (reach (link $x)))
(=w (one $n) (* $n 10) 13)
(= (none) (empty))

; Many ways, and long ones.
!(shown (collapse (weight:read (algebra 0 1 + *) (reach a))))
!(all-whole (collapse (weight:read (algebra 0 1 + *) (reach a))))
(= (rounds $n $kept) (if (== $n 0) $kept (let $y (link a) (rounds (- $n 1) ($y $kept)))))
!(shown (collapse (weight:read (algebra 0 1 + *) (rounds 3 end))))
(= (last-of $n) (if (== $n 0) end (let $y (link d) (last-of (- $n 1)))))
!(shown (collapse (weight:read (algebra 0 1 + *) (last-of 30))))
!(all-whole (collapse (weight:read (algebra 0 1 + *) (last-of 300))))
!(let (Weighted $value $weight $from) (weight:read (algebra 0 1 + *) (last-of 5000)) $value)

; What a function does with its answers.
(= (first-link $x) (once (link $x)))
(= (first-of-all $x) (let $y (link $x) (let $done (cut) $y)))
(= (first-of-all $x) never)
(= (by-cases $x) (case (link $x) ((b (one 1)) ($other (link $other)))))
(= (without $x) (case (none) ((Empty (one 2)) ($other (link a)))))
(= (tested $x) (if (== (link $x) b) (one 1) (one 2)))
(= (in-turn $x) (superpose ((link $x) (one 1) plain)))
(= (counted $x) (length (collapse (link $x))))
(= (paired $x) (let* (($a (link $x)) ($b (link $a)) ($c (one 3))) ($a $b $c)))
(= (tuple $x) ((link $x) (one 1) (link $x)))
!(shown (collapse (weight:read (algebra 0 1 + *) (first-link a))))
!(shown (collapse (weight:read (algebra 0 1 + *) (first-of-all a))))
!(shown (collapse (weight:read (algebra 0 1 + *) (by-cases a))))
!(shown (collapse (weight:read (algebra 0 1 + *) (without a))))
!(shown (collapse (weight:read (algebra 0 1 + *) (tested a))))
!(shown (collapse (weight:read (algebra 0 1 + *) (in-turn a))))
!(shown (collapse (weight:read (algebra 0 1 + *) (counted a))))
!(shown (collapse (weight:read (algebra 0 1 + *) (paired a))))
!(shown (collapse (weight:read (algebra 0 1 + *) (tuple a))))

; Weights written in a body: a number, one that is computed, one with several
; values, one with none, and one that weighs itself.
(= (written $x) (weight:where (link $x) 17))
(= (computed $n) (weight:where (one $n) (+ $n 1)))
(= (several $x) (weight:where $x (superpose (2 3 5))))
(= (weightless $x) (weight:where $x (none)))
(= (weighed-weight $x) (weight:where $x (one 1)))
(= (branches $n) (if (< $n 2) (weight:where small 19) (weight:where large (* $n 23))))
!(shown (collapse (weight:read (algebra 0 1 + *) (written a))))
!(shown (collapse (weight:read (algebra 0 1 + *) (computed 4))))
!(shown (collapse (weight:read (algebra 0 1 + *) (several x))))
!(shown (collapse (weight:read (algebra 0 1 + *) (weightless x))))
!(shown (collapse (weight:read (algebra 0 1 + *) (weighed-weight x))))
!(shown (collapse (weight:read (algebra 0 1 + *) (branches (superpose (1 2))))))

; Operations of the libraries, text and errors between the weights: what was
; met before one, in it and after it all counts.
(= (run $x) (eval $x))
(= (between $x) (let $a (link $x) (let $place (str:find "abcd" "d") (let $b (one $place) ($a $b)))))
(= (in-text $x) (let $a (run (link $x)) (let $b (run (link $a)) (let $c (one 1) ($a $b $c)))))
(= (first-in-text $x) (once (let $a (run (link $x)) (let $b (run (link $a)) ($a $b)))))
(= (divided $x $by) (let $y (link $x) (if (== $y b) (/ 1 $by) $y)))
(= (caught $x $by) (let $result (catch (divided $x $by)) (let $more (one 1) (got $result $more))))
(= (kind (got $result $more)) (if (is-expr $result) (error $more) ($result $more)))
!(shown (collapse (weight:read (algebra 0 1 + *) (between a))))
!(shown (collapse (weight:read (algebra 0 1 + *) (in-text a))))
!(shown (collapse (weight:read (algebra 0 1 + *) (first-in-text a))))
!(shown (collapse (weight:read (algebra 0 1 + *) (kind (caught a 1)))))
!(shown (collapse (weight:read (algebra 0 1 + *) (kind (caught a 0)))))

; A reading inside another keeps what it met to itself.
(= (read-as (Weighted $value $weight $from)) ($value $weight))
(= (inner $x) (let $y (link $x) (let $read (read-as (weight:read (algebra 0 1 + *) (link $y))) (let $z (one 1) ($y $read $z)))))
!(shown (collapse (weight:read (algebra 0 1 + *) (inner a))))
!(all-whole (collapse (weight:read (algebra 0 1 + *) (inner a))))

; Rules that are added while the function runs, and one that is taken away.
(= (grown $x) (let $before (one 1) (let $added (add-atom &self (=w (link $x) new 29)) (link $x))))
(= (shrunk $x) (let $before (link $x) (let $gone (remove-atom &self (=w (link $x) new 29)) (kept $before (collapse (link $x))))))
!(shown (collapse (weight:read (algebra 0 1 + *) (grown z))))
!(shown (collapse (weight:read (algebra 0 1 + *) (shrunk z))))

; Declared types, patterns that the call fills, and a value that weighs in a
; place of its own.
(: added-up (-> Number Number Number))
(=w (added-up $x $y) (+ $x $y) 31)
(: as-written (-> Atom Atom))
(=w (as-written $x) (code $x) 37)
(=w (opened $x $y) (pair $x $y) 41)
!(shown (collapse (weight:read (algebra 0 1 + *) (added-up (one 1) (added-up 1 2)))))
!(shown (collapse (weight:read (algebra 0 1 + *) (as-written (link a)))))
!(shown (collapse (weight:read (algebra 0 1 + *) (let (pair $a $b) (opened 1 $z) (let $z (link d) ($a $b))))))
!(shown (collapse (weight:read (algebra 0 1 + *) (let $start (superpose (a b c)) (let e (reach $start) $start)))))

; Values that hold a part in many places, twice at every step: as an answer, in
; an operation of the library, and in a goal that somebody else answers.
(=w (doubled $n $part) (if (== $n 0) $part (doubled (- $n 1) (cons $part (cons $part ())))) 2)
(=w (woven $n $last $before) (if (== $n 0) $last (woven (- $n 1) (p $last $before) $last)) 2)
(= (measured $value) (size-atom $value))
!(let (Weighted $value $weight $from) (weight:read (algebra 0 1 + *) (doubled 40 a)) (is (length $value) $weight))
!(shown (collapse (weight:read (algebra 0 1 + *) (let $cloth (woven 60 a b) (size-atom (get-type $cloth))))))
!(shown (collapse (weight:read (algebra 0 1 + *) (let $cloth (woven 60 a b) (let $same (run (quote $cloth)) (measured $same))))))

; The program as it is, where nobody reads.
!(collapse (reach a))
!(collapse (paired a))
!(collapse (several x))
