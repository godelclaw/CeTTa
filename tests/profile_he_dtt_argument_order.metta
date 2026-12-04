; Whether a call is well typed does not depend on where each argument stands:
; (F $b) is met once the later argument has bound $b.
(: Nat Type)
(: Tag (-> Bool Type))
(: zero Nat)
(: tagT (Tag True))
(= (F $x) (if (== $x True) Nat Bool))
(: f-first (-> (F $b) (Tag $b) Symbol))
(: f-last (-> (Tag $b) (F $b) Symbol))
(= (f-first $v $t) first)
(= (f-last $t $v) last)
!(collapse (get-type (f-first zero tagT)))
!(collapse (get-type (f-last tagT zero)))
!(collapse (get-type (f-first False tagT)))
!(f-first zero tagT)
!(f-last tagT zero)
; A typing that a parameter rejects only while it is open still counts once
; a later argument binds it, also when another typing fits at once.
(: R (-> Bool Type))
(= (Fo True) Nat)
(= (Fo False) Nat)
(: value (Fo True))
(: value Nat)
(: tag (Tag True))
(: tag (Tag False))
(: o-first (-> (Fo $b) (Tag $b) (R $b)))
(: o-last (-> (Tag $b) (Fo $b) (R $b)))
!(get-type (o-first value tag))
!(get-type (o-last tag value))
; Each argument binds what the other waits for: the first binds $a and
; leaves (Fo $b) pending, the second binds $b and leaves (Fo $a); both are
; decided at the end, in either order.
(: R2 (-> Bool Bool Type))
(: Pair (-> Type Type Type))
(: left (Pair (Tag True) Nat))
(: right (Pair (Tag False) Nat))
(: both (-> (Pair (Tag $a) (Fo $b)) (Pair (Tag $b) (Fo $a)) (R2 $a $b)))
(: both-swapped (-> (Pair (Tag $b) (Fo $a)) (Pair (Tag $a) (Fo $b)) (R2 $a $b)))
!(get-type (both left right))
!(get-type (both-swapped right left))
; A computed type can have one value at several indices: (Fo True) and
; (Fo False) are both Nat, so the argument of type (Fo True) does not choose
; $b, and the tag does.
(: fixed (Fo True))
(: tagF (Tag False))
!(get-type (o-first fixed tagF))
!(get-type (o-last tagF fixed))
; Without a tag, each argument's own index is a way to type the call.
(: fixedF (Fo False))
(: same (-> (Fo $b) (Fo $b) (R $b)))
!(get-type (same fixed fixedF))
!(get-type (same fixedF fixed))
; A part of a type can reduce before an equation matches the type.
(= (Fn 2 True) Nat)
(: n-first (-> (Fn (+ 1 1) $b) (Tag $b) Symbol))
(: n-last (-> (Tag $b) (Fn (+ 1 1) $b) Symbol))
(: nat Nat)
!(get-type (n-first nat tagT))
!(get-type (n-last tagT nat))
; The parts of one argument's type constrain each other the same way.
(: Dep (-> Type Bool Type))
(: Ped (-> Bool Type Type))
(: dep (Dep (Fo True) False))
(: ped (Ped False (Fo True)))
(: d-first (-> (Dep (Fo $b) $b) (R $b)))
(: d-last (-> (Ped $b (Fo $b)) (R $b)))
!(get-type (d-first dep))
!(get-type (d-last ped))
