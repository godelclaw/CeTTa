; Run from the repository root with ./cetta --profile extended --lang petta examples/tcalc_weights.metta
; A weight rides beside a term. One walk with weighted steps in three spellings:
; - a language that knows nothing of weights, and a layer that names the steps that have one (examples/Weights.module),
; - the language in which every rule carries the weight itself,
; - rules of MeTTa, where the weight stands behind the rule.
; Every end of the walk is an end with weights, on as many ways, and the three agree on what each way weighs.
!(import! &self "../lib/tcalc_gslt_transform.metta")
!(import! &self (library lang))
!(import! &self (library weights))

(= (w:module) "examples/Weights.module")
(= (w:program $theory) (let (Compiled $rewrites $contexts $text) (gslt:compile-transform (w:module) $theory LNil) $text))
(= (w:render $language LNil) ())
(= (w:render $language (LCons $end $rest))
   (let* (($text (lang:repr $language $end)) ($more (w:render $language $rest)))
     (cons-atom $text $more)))
(= (w:run $language $sort $program $text)
   (let* (($start (lang:parse $language $text))
          ($found (gslt:focus-ends $program $sort $start "budget=100000"))
          ($ends (case $found (((complete $xs) (w:render $language $xs)) ($other $other)))))
     (println! ($text $ends))))

!(lang:use walk "examples/Weights.module" "Walk")
!(lang:use layered "examples/Weights.module" "LayeredWalk")
!(lang:use weighted "examples/Weights.module" "WeightedWalk")
!(let $program (w:program "Walk") (w:run walk "Place" $program "link mass"))
!(let $program (w:program "LayeredWalk") (w:run layered "Answer" $program "link mass weighs one"))
!(let $program (w:program "WeightedWalk") (w:run weighted "Answer" $program "link mass weighs one"))

(=w (w:mass) a 0.5)
(=w (w:mass) b 0.5)
(=w (w:link a) c 0.25)
(=w (w:link a) d 0.75)
(= (w:link b) c)
!(let $ends (collapse (w:link (w:mass))) (println! ("without weights" $ends)))
!(let* (($ways (weights:ways (weights:rational) (w:link (w:mass))))
        ($told (collapse (let (Weighted $end $weight $factors) (superpose $ways) ($end weighs $weight)))))
   (println! ("every way" $told)))
!(let $sums (weights:sums (weights:rational) (w:link (w:mass))) (println! ("ways to one end added up" $sums)))
