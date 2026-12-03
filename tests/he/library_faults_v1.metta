; A library fault keeps its error payload as data: in HE an Error argument
; of an undeclared constructor would replace the whole fault.
!(import! &self ../../lib/lib_bnf.metta)
!(collapse (bnf:text 42))
!(collapse (bnf:text "ok"))
