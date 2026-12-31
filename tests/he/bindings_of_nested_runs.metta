; What a nested run binds is told to whoever reads it, and to nobody else.
; A list that a query holds is then not copied for every answer, and what an
; answer says stays the same.
(edge a 1)
(edge b 2)
(edge c 2)
(= (one-of a) one)
(= (one-of b) two)
(= (paired $x) (let $s (one-of $x) (pair $s $x)))
(: at (-> Atom %Undefined%))
(= (at $code) (metta $code %Undefined% &self))
(= (chained $x)
   (function (chain (metta (one-of $x) %Undefined% &self) $r (return (got $r $x)))))
(= (stepped $x) (function (chain (eval (one-of $x)) $r (return (got $r $x)))))

; A variable that the code and its caller share.
!(let $r (metta (let $s 5 $s) %Undefined% &self) (($r) (= $s $s)))
!(let $r (metta (match &self (edge $x $y) $y) %Undefined% &self) ($r $x))
!(let* (($a (metta (match &self (edge $x $y) $y) %Undefined% &self)) ($b $x)) ($a $b))
!((metta (match &self (edge $x $y) $y) %Undefined% &self) $x)
!(pair (metta (one-of $x) %Undefined% &self) $x)
!(chain (metta (match &self (edge $x $y) $y) %Undefined% &self) $r ($r $x))
!(let $r (chained $q) ($r $q))
!(collapse (let $r (chained $q) ($r $q)))
!(let $r (stepped $q) ($r $q))
!(collapse (metta (pair (one-of $x) $x) %Undefined% &self))
!(let $r (paired $x) ($r $x))
!(let $r (at (one-of $x)) ($r $x))
!(let ($a $b) (metta (pair (one-of $x) $x) %Undefined% &self) ($a $b $x))
!(let $r (metta (one-of $x) %Undefined% &self)
   (let $t (metta (match &self (edge $x $y) $y) %Undefined% &self) ($r $t $x)))
!(case (metta (one-of $x) %Undefined% &self) ((one ($x first)) ($o ($x other $o))))
!(if (== one (metta (one-of $x) %Undefined% &self)) ($x yes) ($x no))
!(let $r (once (metta (one-of $x) %Undefined% &self)) ($r $x))
!(let $r (evalc (one-of $x) &self) ($r $x))

; A list held beside the answers.
!(let* (($list (collapse (match &self (edge $x $y) ($x $y)))) (($x $z) (superpose $list)))
   ($x $z $list))
!(let $list (collapse (match &self (edge $x $y) ($x $y)))
   (let $k (one-of $x) ($list $k $x)))
!(metta (let $list (collapse (match &self (edge $x $y) ($x $y))) (superpose $list))
   %Undefined% &self)

; What changes while the code runs.
!(let $s (new-state 1)
   (let $r (metta (change-state! $s 2) %Undefined% &self) (get-state $s)))

; A context captured in another space is one of that space.
(= (who) outside)
(= (made) (let $s (new-space) (let $added (add-atom $s (= (who) inside)) $s)))
!(let $s (made) (let $c (metta capture %Undefined% $s) ($c (who))))
!(let $s (made) (let $c (once (metta capture %Undefined% $s)) ($c (who))))
!(let $s (made) (let $c (metta (metta capture %Undefined% $s) %Undefined% &self) ($c (who))))
!(let $s (made)
   (chain (metta capture %Undefined% $s) $c (metta ($c (who)) %Undefined% &self)))
