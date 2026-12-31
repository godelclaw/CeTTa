; An answer has the weights that were met on its own way, and each of them once
; for every time it was met: not those of another branch, and none is missing.
(= (heavy $x) (if (== $x b) 4 3))
(= (plain b) b)
(= (plain c) c (where (heavy c)))
(=w (seven b) b 7)
(= (seven c) c (where (heavy c)))
(= (twice a) one)
(=w (twice b) two 2)
(= (either) (superpose (x y)))
(= (shown $answers)
   (map-atom $answers $answer (let (Weighted $value $weight $from) $answer (is $value $weight))))
(= (read-as (Weighted $value $weight $from)) $weight)

; The first answer, where another branch meets a weight after it.
!(shown (collapse (weight:read (algebra 0 1 + *) (once (plain (superpose (b c)))))))
!(shown (collapse (weight:read (algebra 0 1 + *) (once (seven (superpose (b c)))))))
!(shown (collapse (weight:read (algebra 0 1 + *) (once (let $f plain ($f (superpose (b b c))))))))
!(shown (collapse (weight:read (algebra 0 1 + *) (once (superpose ((plain b) (plain c)))))))
!(shown (collapse (weight:read (algebra 0 1 + *) (plain (superpose (b c))))))

; A binding with several answers, and after it something that weighs the same
; for each of them.
!(shown (collapse (weight:read (algebra 0 1 + *)
   (let* (($x (either)) ($y (seven b))) ($x $y)))))
!(shown (collapse (weight:read (algebra 0 1 + *)
   (let* (($x (either)) ($y (weight:where z 5))) ($x $y)))))
!(shown (collapse (weight:read (algebra 0 1 + *)
   (let* (($x (weight:where (either) 3)) ($y (seven b)) ($z (weight:where z 5))) ($x $y $z)))))

; The same call twice, around one with several answers.
!(shown (collapse (weight:read (algebra 0 1 + *)
   (let* (($x (seven b)) ($y (either)) ($z (seven b))) ($x $y $z)))))

; A weight with several values is met with each of them.
!(shown (collapse (weight:read (algebra 0 1 + *) (weight:where a (superpose (2 3))))))
!(shown (collapse (weight:read (algebra 0 1 + *)
   (pair (weight:where a (superpose (2 3))) (weight:where b (superpose (5 7)))))))

; Whether a branch is taken weighs, and the arms do.
!(shown (collapse (weight:read (algebra 0 1 + *)
   (case (twice (superpose (a b))) ((one (weight:where first 3)) ($other (seen $other)))))))
!(shown (collapse (weight:read (algebra 0 1 + *)
   (if (== (seven b) b) (weight:where yes 2) (weight:where no 3)))))

; A collection is one answer without a weight; its elements bring theirs back
; by hand.  What is read inside is read there.
!(shown (collapse (weight:read (algebra 0 1 + *) (let $all (collapse (twice (superpose (a b)))) $all))))
!(shown (collapse (weight:read (algebra 0 1 + *)
   (let $weight (read-as (weight:read (algebra 0 1 + *) (seven b))) (weight:where done $weight)))))
!(shown (collapse (weight:read (algebra 0 1 + *)
   (let $all (collapse (weight:read (algebra 0 1 + *) (twice (superpose (a b)))))
      (weight:where (shown $all) 5)))))

; Text that runs only now.
!(shown (collapse (weight:read (algebra 0 1 + *) (let $code (quote (seven b)) (let (quote $run) $code (eval $run))))))
