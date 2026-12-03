; Python's core: the abstract syntax of the ast stage, with the symbol tables
; the scope program gives it, desugared by Core.module's compiled program
; (generated/core_program_v1.metta), whose host relations ask host_core.metta
; and the scope and ast stages' hosts, which that program links.  The core
; stage of langdef.metta: its value is the module's code object.
!(import! &self scope)
!(import! &self python_stages)
!(import! &self str)
!(import! &self fs)
!(import! &self system)
!(import! &self float)

!(bind! &py-compile-warnings (new-state ()))

(= (pyhost:core-value $v)
   (case $v (((py:True) True) ((py:False) False) (inf (float:div 1.0 0.0)) ($other $other))))

(= (python:append-flat $xs $ys)
   (if (== $xs ()) $ys
     (let ($h $t) (decons-atom $xs) (cons-atom $h (python:append-flat $t $ys)))))

; a compilation: its SyntaxWarnings are the AST preprocessor's, found before
; the symbol tables are built, then the code generator's (&py-compile-warnings)
(= (python:core-of-ast $ast $file)
   (let $fw (__cetta_lib_pystage_finally-warnings $ast)
     (let $u (change-state! &py-compile-warnings $fw)
       (case (__cetta_lib_pystage_scope-rewrite (quote (SScope $ast)))
         (((py-stage:ok (st:fail (st:err $why $line $col $eline $ecol)))
           (Error (python:scope) (python:syntax-error $why $line $col $eline $ecol)))
          ((py-stage:ok $table) (python:core-of $ast $table $file))
          ($other (Error (python:scope) "no symbol table")))))))

; the core stage of the program run: its compilation's warnings are shown as
; CPython shows them while it compiles (Python/_warnings.c with the default
; filters, which show every SyntaxWarning, and warnings._formatwarnmsg_impl):
; FILE:LINE: SyntaxWarning: MESSAGE, then the line's text stripped
(= (python:core-of-main $ast)
   (let $code (python:core-of-ast $ast (python:main-source))
     (let $ws (get-state &py-compile-warnings)
       (let $u (if (== $ws ()) () (python:show-warnings (python:main-source) $ws)) $code))))
; the main program's file as CPython names it (config_run_filename_abspath):
; a relative path joined to the working directory as written, unnormalized
(= (python:main-source)
   (let $ps (collapse (match &self (pipeline:current-source $p) $p))
     (if (== $ps ()) "" (python:absolute-path (car-atom $ps)))))
(= (python:absolute-path $p)
   (if (== $p "") $p
     (if (== (str:byte-slice $p 0 1) "/") $p (str:concat (str:concat (fs:canonical-path ".") "/") $p))))
(= (python:show-warnings $file $ws)
   (if (== $ws ()) ()
     (let (c:syntax-warning $m $l $c $el $ec) (car-atom $ws)
       (let $u (system:write stderr (python:warning-text $file $l "SyntaxWarning" $m))
         (python:show-warnings $file (cdr-atom $ws))))))
(= (python:warning-text $file $l $category $m)
   (let $head (str:concat (str:concat (str:concat $file ":") (str:concat (str:number->string $l) ": "))
                          (str:concat (str:concat $category ": ") (str:concat $m "\n")))
     (case (python:file-line $file $l)
       (((line $t) (str:concat $head (str:concat (str:concat "  " (str:trim-props 3848294891520 "both" $t)) "\n")))
        ($none $head)))))
; linecache.getline: line L of a file as text, (line TEXT), or (no-line)
(= (python:file-line $file $l)
   (if (fs:exists $file)
       (let $lines (str:split "\n" (fs:read-text $file))
         (if (if (>= $l 1) (<= $l (size-atom $lines)) false)
             (let $t (index-atom $lines (- $l 1))
               (if (if (== $l (size-atom $lines)) (== $t "") false) (no-line) (line $t)))
             (no-line)))
       (no-line)))

; a compilation's names are interned before its code objects are made, and
; its constants after; under from __future__ import annotations its annotations
; are compiled as their text; its code objects carry FILE (co_filename)
(= (python:core-of $ast $table $file)
   (case (__cetta_lib_pystage_core-of $ast $table $file)
     (((py-stage:core-result $res $cw)
       (let $u (if (== $cw ()) () (change-state! &py-compile-warnings (python:append-flat (get-state &py-compile-warnings) $cw)))
         $res))
      ($other (Error (python:core) "no core")))))
