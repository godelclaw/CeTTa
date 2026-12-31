; The step of a fold, of a map and of a filter runs for every element, with all
; that is written in it: a call inside data that the step builds has its
; answers there, and its effects.
(= (two $x) (superpose ($x 9)))
(= (odd 1) one)
(= (odd 2) (empty))
(= (odd 3) three)
(= (told $x) (let $seen (println! (element $x)) $x))

; Each answer of a step goes on by itself.
!(collapse (foldl-atom (1 2) c $all $x (two $x)))
!(collapse (foldl-atom (1 2) c $all $x (st (two $x))))
!(collapse (foldl-atom (1 2) c $all $x (st (two $x) $all)))
!(collapse (foldl-atom (1 2) c $all $x (st (deep (two $x)))))

; A step without an answer ends the fold, also one that the last step forgets.
!(collapse (foldl-atom (1 2 3) c $all $x (odd $x)))
!(collapse (foldl-atom (1 2 3) c $all $x (st (odd $x))))
!(collapse (foldl-atom (1 3) c $all $x (st (odd $x))))

; Every step is told, in order.
!(foldl-atom (1 2 3) c $all $x (st (told $x)))
!(foldl-atom (4 5 6) c $all $x (told $x))
!(foldl-atom (7 8) c $all $x (st (told $x) $all))
!(let $list (10 11) (foldl-atom $list c $all $x (st (told $x))))

; With weights: every step weighs, whether the list is written in the call or
; held by a variable, and wherever the weight is met.
(= (weighed a) a)
(=w (weighed b) b 4)
(= (written $x) (weight:where $x 4))
(= (through $x) (weighed $x))
(= (shown $answers)
   (map-atom $answers $answer (let (Weighted $value $weight $from) $answer (is $value $weight))))
!(shown (collapse (weight:read (algebra 0 1 + *) (foldl-atom (a b b) c $all $x (weighed $x)))))
!(shown (collapse (weight:read (algebra 0 1 + *)
   (let $list (a b b) (foldl-atom $list c $all $x (weighed $x))))))
!(shown (collapse (weight:read (algebra 0 1 + *)
   (let $list (a b b) (foldl-atom $list c $all $x (through $x))))))
!(shown (collapse (weight:read (algebra 0 1 + *)
   (let $list (a b b) (foldl-atom $list c $all $x (written $x))))))
!(shown (collapse (weight:read (algebra 0 1 + *)
   (let $list (a b b) (foldl-atom $list c $all $x (st (weighed $x) $all))))))
!(shown (collapse (weight:read (algebra 0 1 + *)
   (let $list (a b b) (foldl-atom $list c $all $x (st (weight:where $x 4)))))))
!(shown (collapse (weight:read (algebra 0 1 + *)
   (let $list (a b b) (map-atom $list $x (st (weighed $x)))))))
!(shown (collapse (weight:read (algebra 0 1 + *)
   (let $list (a b b) (filter-atom $list $x (weight:where True 4))))))

; Nobody reads the weights: the plain answers.
!(let $list (a b b) (foldl-atom $list c $all $x (st (weighed $x) $all)))
!(let $list (a b b) (map-atom $list $x (weight:where $x 4)))
