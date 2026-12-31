; Arithmetic with weighted answers.  An expression whose answers carry weights
; stands for their sum, and plain MeTTa already calculates with such sums:
;
;   (superpose (A B))                      A + B
;   (superpose (A (weight:where B -1)))    A - B
;   (weight:where A 3)                     3 times A
;   (let* (($x A) ($y B)) ($x $y))         A times B, answer by answer
;   (let ($x $y) A $x)                     A summed over $y
;   (match &links (link a $to $w) $to (where $w))
;                                          facts that hold their weights
;
; The operations here add equal answers up; which answers are equal is what
; unique-atom says.  ALGEBRA is (algebra ZERO ONE PLUS TIMES).  With
; (weights:rational) an answer counts all its ways, with (weights:best) the
; heaviest one, and with (weights:cheapest), where the weights along a way are
; costs that add up, the cheapest one.  More algebras are in
; (library native_weight_algebras).  Expressions are given as written.

!(import! &self (library list))
!(import! &self (library native_weight_algebras))

; Numbers from 0 on, where the heaviest way counts.
(= (weights:best) (algebra 0 1 weights:larger *))
(= (weights:larger $left $right) (if (< $left $right) $right $left))
; Costs, where the cheapest way counts.
(= (weights:cheapest) (algebra TropicalInfinity 0 weights:cheaper +))
(= (weights:cheaper $left $right)
   (if (== $left TropicalInfinity) $right (if (< $right $left) $right $left)))

; The answers of EXPRESSION with their weights, one (Weighted ANSWER WEIGHT
; (provenance FACTORS)) for each way to an answer.
(: weights:ways (-> %Undefined% Atom %Undefined%))
(= (weights:ways $algebra $expression)
   (collapse (weight:read $algebra (metta $expression %Undefined% (context-space)))))

; Each different answer once, with the sum of its weights, in the order in
; which the answers first came: ((Sum ANSWER WEIGHT) ...).
(: weights:sums (-> %Undefined% Atom %Undefined%))
(= (weights:sums $algebra $expression)
   (let $ways (weights:ways $algebra $expression)
     (weights-internal:add-up $algebra $ways)))

; Such sums as weighted answers again.
(= (weights:from $sums)
   (let (Sum $answer $weight) (superpose $sums)
     (weight:where $answer $weight)))

; The sum of all weights.
(: weights:total (-> %Undefined% Atom %Undefined%))
(= (weights:total $algebra $expression)
   (let $ways (weights:ways $algebra $expression)
     (weights-internal:add-all $algebra $ways)))

; The same sum as weighted answers, each of them once.  Merging early changes
; no sum that is taken later.
(: weights:merge (-> %Undefined% Atom %Undefined%))
(= (weights:merge $algebra $expression)
   (let $sums (weights:sums $algebra $expression)
     (weights:from $sums)))

; Where COUNT steps lead from the answers of EXPRESSION, each step being
; (STEP ANSWER).  Every answer takes the next step once, with the weight of
; all ways to it, so many ways cost no more than few.
(: weights:steps (-> %Undefined% Number Atom Atom %Undefined%))
(= (weights:steps $algebra $count $step $expression)
   (let $sums (weights:sums $algebra $expression)
     (weights-internal:go-on $algebra $count $step $sums)))
(= (weights-internal:go-on $algebra $count $step $sums)
   (if (< $count 1)
     (weights:from $sums)
     (let* (($next (weights:sums $algebra (let $answer (weights:from $sums) ($step $answer))))
            ($left (- $count 1)))
       (weights-internal:go-on $algebra $left $step $next))))

; For numbers: the weights divided by their total, the COUNT heaviest or
; lightest answers in the order in which they first came (of equal ones the
; earlier), and the mean of answers that are numbers themselves.
(: weights:shares (-> Atom %Undefined%))
(= (weights:shares $expression)
   (let* (($sums (weights:sums (weights:rational) $expression))
          ($total (weights-internal:add-all (weights:rational) $sums))
          ((Sum $answer $weight) (superpose $sums)))
     (weight:where $answer (/ $weight $total))))
(: weights:heaviest (-> Number Atom %Undefined%))
(= (weights:heaviest $count $expression)
   (let $sums (weights:sums (weights:rational) $expression)
     (weights-internal:ranked $count 1 $sums)))
(: weights:lightest (-> Number Atom %Undefined%))
(= (weights:lightest $count $expression)
   (let $sums (weights:sums (weights:rational) $expression)
     (weights-internal:ranked $count -1 $sums)))
(= (weights-internal:ranked $count $sign $sums)
   (let* (($keyed (collapse
                    (let* (((Sum $answer $weight) (superpose $sums)) ($key (* $sign $weight)))
                      ($key (Sum $answer $weight)))))
          ($first (list:retain-top-k-keyed $keyed $count))
          (($key (Sum $answer $weight)) (superpose $first)))
     (weight:where $answer $weight)))
(: weights:mean (-> Atom %Undefined%))
(= (weights:mean $expression)
   (let* (($sums (weights:sums (weights:rational) $expression))
          ($parts (collapse
                    (let* (((Sum $answer $weight) (superpose $sums)) ($part (* $answer $weight)))
                      (Sum $answer $part))))
          ($sum (weights-internal:add-all (weights:rational) $parts))
          ($total (weights-internal:add-all (weights:rational) $sums)))
     (/ $sum $total)))

; ENTRIES are (Sum ANSWER WEIGHT) or (Weighted ANSWER WEIGHT PROVENANCE).
; Their weights are the third part of each, their tag is the same for all.
(= (weights-internal:add-all (algebra $zero $one $plus $times) $entries)
   (if (== (size-atom $entries) 0) $zero
     (let ((List:Group $tag $weights)) (list:gather $entries 0 2)
       (foldl-atom $weights $zero $so-far $weight ($plus $so-far $weight)))))
(= (weights-internal:add-up (algebra $zero $one $plus $times) $entries)
   (let $answers (list:gather $entries 1 2)
     (collapse
       (let* (((List:Group $answer $weights) (superpose $answers))
              ($sum (foldl-atom $weights $zero $so-far $weight ($plus $so-far $weight))))
         (Sum $answer $sum)))))
