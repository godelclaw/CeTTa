; A let may bind a count in place of its collection only when nothing but its
; body reads the binder.  A body that returns its binder makes the binder its
; call's result, read by the collapse or call that consumes it.  Adding an
; equation while the body runs moves the rest of the body to goals planned
; one at a time, where that reader is only a pending goal or the answer.
(= (source) base)
(= (wrap $x) (got $x))
(= (load-returning-binder)
   (progn
     (let $done (add-atom &self (= (unrelated) added)) ())
     (let $rcs (collapse (source)) ())
     $rcs))
(= (load-reading-binder)
   (progn
     (let $done (add-atom &self (= (unrelated) added)) ())
     (let $rcs (collapse (source)) (size-atom $rcs))
     $rcs))
!(collapse (load-returning-binder))
!(wrap (load-returning-binder))
!(collapse (load-reading-binder))
