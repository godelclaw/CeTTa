; A cut commits the equation that runs it, also after the program has changed
; under that equation: what stands compiled goes on, and what a new equation
; answers for is asked again.
(= (greeting) hello)
(= (forget $k) (if (== $k 3) (remove-atom &self (= (greeting) hello)) kept))
(= (rounds $k $seen) (if (> $k 6) $seen (progn (forget $k) (cut) (rounds (+ 1 $k) (cons-atom $k $seen)))))
(= (rounds $k $seen) other)
!(collapse (rounds 1 ()))

; The alternatives before the cut go, and the equations after its own.
(= (commit $k) (progn (add-atom &self (= (made $k) yes)) (cut) (taken $k)))
(= (commit $k) (left $k))
!(collapse (commit 1))
!(collapse (made 1))
(= (choose $k) (let $p (superpose (1 2)) (progn (add-atom &self (= (made $k $p) yes)) (cut) $p)))
(= (choose $k) other)
!(collapse (choose 1))
!(collapse (made 1 2))

; A cut in a branch, in an arm, in a let's value, in an argument, in data.
(= (in-branch $k) (progn (add-atom &self (= (made branch) $k)) (if (== $k 1) (progn (cut) one) more)))
(= (in-branch $k) later)
!(collapse (in-branch 1))
!(collapse (in-branch 2))
(= (in-arm $k) (progn (add-atom &self (= (made arm) $k)) (case $k ((1 (let $t (cut) one)) ($_ more)))))
(= (in-arm $k) later)
!(collapse (in-arm 1))
!(collapse (in-arm 2))
(= (in-value $k) (let $p (superpose (1 2)) (let $t (progn (add-atom &self (= (made value) $p)) (cut)) ($t $p))))
!(collapse (in-value 1))
(= (same $x) $x)
(= (in-argument $k) (progn (add-atom &self (= (made argument) $k)) (same (cut))))
(= (in-argument $k) later)
!(collapse (in-argument 1))
(= (in-data $k) (progn (add-atom &self (= (made data) $k)) (kept (cut) $k)))
(= (in-data $k) later)
!(collapse (in-data 1))

; What has become a function since is one, beside a cut too.
(= (becomes $k) (progn (add-atom &self (= (wrap $x) (wrapped $x))) (progn (cut) (wrap $k))))
(= (becomes $k) later)
!(collapse (becomes 1))
(= (becomes-in-arm $k) (progn (add-atom &self (= (box $x) (boxed $x))) (case (box $k) (((box $y) (progn (cut) (arm $y))) ($other (progn (cut) (other $other)))))))
(= (becomes-in-arm $k) later)
!(collapse (becomes-in-arm 1))

; A caller that changes the program between two answers finds the rest as it was.
(= (each) (let $p (superpose (1 2 3)) (if (== $p 2) (progn (cut) last) $p)))
(= (each) later)
!(collapse (let $p (each) (progn (add-atom &self (= (made each) $p)) $p)))
