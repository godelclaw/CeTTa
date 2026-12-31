import Mettapedia.GSLT.LanguageDef.ModuleSource.Commands
import Mettapedia.GSLT.LanguageDef.ModuleSource.AlgebraInterpretation
import Mettapedia.Algebra.Collections.Free
import Mathlib.Data.Finsupp.SMul

/-!
# The collection theories of `Theories.module`

Tuples are a fixed-arity constructor; lists are the inductive presentation by
`LNil` and `LCons`, with no equations. Sequences, bags and sets are the
monoid presentation and its two extensions: `Bags` adds commutativity to
`Sequences`, and `Sets` adds idempotence to `Bags`. Each extension is the
theory morphism that forgets order, then multiplicity.

The equations read from the module hold in Lean's free structures: lists
under append, bags under sum, sets under union. Each extension is strict:
lists do not satisfy the bag equations, and bags do not satisfy the set
equations.

`Weights` is a semiring; the order of a product counts, as it does for
matrices. `Ways` joins it to `Bags` and lets a weight scale a collection:
the bags of weighted elements satisfy it, where every way to an element
stands by itself. `Sums` adds that equal elements add up: the finitely
supported weight functions `X →₀ K` satisfy it. This extension is strict
too: two ways of weight one are not one way of weight two.
-/

open Mettapedia.GSLT.LanguageDef.ModuleSource.Commands
set_option maxRecDepth 4096
set_option maxHeartbeats 800000
#module_file "Theories.module"

namespace CeTTaCollectionTheories

open Mettapedia.OSLF.MeTTaIL.Syntax
open Mettapedia.GSLT.LanguageDef.ModuleSource
open AlgebraInterpretation

def theoryValue (path : List String) (args : List Expr) : Value :=
  ((applyTheory CollectionTheories.library CollectionTheories.module path args).toOption.map
    Prod.snd).getD { entries := [] }

def tuples : Value := theoryValue ["Tuples"] []
def lists : Value := theoryValue ["Lists"] []
def sequences : Value := theoryValue ["Sequences"] []
def bags : Value := theoryValue ["Bags"] [.apply ["Sequences"] []]
def sets : Value := theoryValue ["Sets"] [.apply ["Bags"] [.apply ["Sequences"] []]]

def v (label : String) : Pattern := .fvar label
def op (first second : Pattern) : Pattern := .apply "Append" [first, second]
def empty : Pattern := .apply "Empty" []

def monoidLaws : List (Pattern × Pattern) :=
  [(op (op (v "x") (v "y")) (v "z"), op (v "x") (op (v "y") (v "z"))),
   (op empty (v "x"), v "x"),
   (op (v "x") empty, v "x")]

def commutativity : Pattern × Pattern := (op (v "x") (v "y"), op (v "y") (v "x"))
def idempotence : Pattern × Pattern := (op (v "x") (v "x"), v "x")

def rows (value : Value) : List (List Premise × Pattern × Pattern) :=
  (flattenRaw "" value).equations.map fun row => (row.premises, row.left, row.right)

theorem tuples_terms : (flattenRaw "" tuples).terms.map (·.label) = ["MkPair"] ∧
    (flattenRaw "" tuples).equations = [] := by decide

theorem lists_terms : (flattenRaw "" lists).terms.map (·.label) = ["LNil", "LCons"] ∧
    (flattenRaw "" lists).equations = [] := by decide

theorem sequences_rows : rows sequences = monoidLaws.map fun law => ([], law.1, law.2) := by decide

theorem bags_rows :
    rows bags = (monoidLaws ++ [commutativity]).map fun law => ([], law.1, law.2) := by decide

theorem sets_rows :
    rows sets = (monoidLaws ++ [commutativity, idempotence]).map fun law => ([], law.1, law.2) := by
  decide

/-- Every equation row of a value, with its premises and sides. -/
theorem row_of_entry {value : Value} {item : Item} (member : item ∈ value.entries) {row : Equation}
    (body : item.body = Decl.equation row) : (row.premises, row.left, row.right) ∈ rows value := by
  apply List.mem_map_of_mem
  exact List.mem_filterMap.mpr ⟨item, member, by simp [body]⟩

/-- An equation row of the flattened value comes from an entry. -/
theorem entry_of_row {value : Value} {row : Equation} (member : row ∈ (flattenRaw "" value).equations) :
    ∃ item ∈ value.entries, item.body = Decl.equation row := by
  obtain ⟨item, inside, chosen⟩ := List.mem_filterMap.mp member
  refine ⟨item, inside, ?_⟩
  revert chosen
  cases item.body <;> simp

def listOps : String → List (List ℕ) → List ℕ
  | "Append", [first, second] => first ++ second
  | _, _ => []

def bagOps : String → List (Multiset ℕ) → Multiset ℕ
  | "Append", [first, second] => first + second
  | _, _ => 0

def setOps : String → List (Finset ℕ) → Finset ℕ
  | "Append", [first, second] => first ∪ second
  | _, _ => ∅

/-- Lists under append satisfy the sequence equations. -/
theorem lists_model : SourceEquationsHold listOps sequences := by
  intro item member row body _
  have pair := row_of_entry member body
  rw [sequences_rows] at pair
  simp only [monoidLaws, List.map_cons, List.map_nil, List.mem_cons, List.not_mem_nil, or_false,
    Prod.mk.injEq] at pair
  rcases pair with ⟨-, left, right⟩ | ⟨-, left, right⟩ | ⟨-, left, right⟩ <;>
    rw [left, right] <;> simp [EquationHolds, read?, listOps, op, empty, v]

/-- Bags under sum satisfy the bag equations. -/
theorem bags_model : SourceEquationsHold bagOps bags := by
  intro item member row body _
  have pair := row_of_entry member body
  rw [bags_rows] at pair
  simp only [monoidLaws, commutativity, List.cons_append, List.nil_append, List.map_cons,
    List.map_nil, List.mem_cons, List.not_mem_nil, or_false, Prod.mk.injEq] at pair
  rcases pair with ⟨-, left, right⟩ | ⟨-, left, right⟩ | ⟨-, left, right⟩ | ⟨-, left, right⟩ <;>
    rw [left, right] <;> simp [EquationHolds, read?, bagOps, op, empty, v]
  all_goals (intro assignment; ac_rfl)

/-- Sets under union satisfy the set equations. -/
theorem sets_model : SourceEquationsHold setOps sets := by
  intro item member row body _
  have pair := row_of_entry member body
  rw [sets_rows] at pair
  simp only [monoidLaws, commutativity, idempotence, List.cons_append, List.nil_append,
    List.map_cons, List.map_nil, List.mem_cons, List.not_mem_nil, or_false, Prod.mk.injEq] at pair
  rcases pair with ⟨-, left, right⟩ | ⟨-, left, right⟩ | ⟨-, left, right⟩ | ⟨-, left, right⟩ |
      ⟨-, left, right⟩ <;>
    rw [left, right] <;> simp [EquationHolds, read?, setOps, op, empty, v]
  intro assignment
  ac_rfl

/-- The equation of a value with the given sides holds in a model. -/
theorem holds_of_row {A : Type} {operations : String → List A → A} {value : Value}
    (holds : SourceEquationsHold operations value) {left right : Pattern}
    (member : ([], left, right) ∈ rows value) : EquationHolds operations left right := by
  obtain ⟨row, inside, same⟩ := List.mem_map.mp member
  simp only [Prod.mk.injEq] at same
  obtain ⟨premises, rfl, rfl⟩ := same
  obtain ⟨item, entry, body⟩ := entry_of_row inside
  exact holds item entry row body premises

/-- `x` is `[1]`, every other variable `[2]`. -/
def apart (label : String) : List ℕ := if label = "x" then [1] else [2]

/-- **Lists do not satisfy the bag equations**: append does not commute. -/
theorem lists_not_bags : ¬ SourceEquationsHold listOps bags := by
  intro holds
  have comm := holds_of_row holds (left := commutativity.1) (right := commutativity.2)
    (by rw [bags_rows]; simp [monoidLaws, commutativity])
  have := comm.equal apart
  simp [read?, listOps, op, v, commutativity, apart] at this

/-- **Bags do not satisfy the set equations**: a sum is not idempotent. -/
theorem bags_not_sets : ¬ SourceEquationsHold bagOps sets := by
  intro holds
  have idem := holds_of_row holds (left := idempotence.1) (right := idempotence.2)
    (by rw [sets_rows]; simp [monoidLaws, commutativity, idempotence])
  have := idem.equal fun _ => {1}
  simp only [read?, op, v, idempotence, List.mapM_cons, List.mapM_nil] at this
  exact absurd this (by decide)

/-! ## Weighted collections -/

def weights : Value := theoryValue ["Weights"] []
def bagsOf : Expr := .apply ["Bags"] [.apply ["Sequences"] []]
def ways : Value := theoryValue ["Ways"] [bagsOf, .apply ["Weights"] []]
def sums : Value := theoryValue ["Sums"] [.apply ["Ways"] [bagsOf, .apply ["Weights"] []]]

def zero : Pattern := .apply "Zero" []
def one : Pattern := .apply "One" []
def plus (first second : Pattern) : Pattern := .apply "Plus" [first, second]
def times (first second : Pattern) : Pattern := .apply "Times" [first, second]
def scale (weight collection : Pattern) : Pattern := .apply "Scale" [weight, collection]

def semiringLaws : List (Pattern × Pattern) :=
  [(plus (plus (v "u") (v "v")) (v "w"), plus (v "u") (plus (v "v") (v "w"))),
   (plus (v "v") (v "w"), plus (v "w") (v "v")),
   (plus zero (v "w"), v "w"),
   (times (times (v "u") (v "v")) (v "w"), times (v "u") (times (v "v") (v "w"))),
   (times one (v "w"), v "w"),
   (times (v "w") one, v "w"),
   (times zero (v "w"), zero),
   (times (v "w") zero, zero),
   (times (v "u") (plus (v "v") (v "w")), plus (times (v "u") (v "v")) (times (v "u") (v "w"))),
   (times (plus (v "u") (v "v")) (v "w"), plus (times (v "u") (v "w")) (times (v "v") (v "w")))]

def scalingLaws : List (Pattern × Pattern) :=
  [(scale one (v "x"), v "x"),
   (scale (v "v") (scale (v "w") (v "x")), scale (times (v "v") (v "w")) (v "x")),
   (scale (v "w") (op (v "x") (v "y")), op (scale (v "w") (v "x")) (scale (v "w") (v "y"))),
   (scale (v "w") empty, empty)]

/-- Equal elements add up, and what weighs nothing is not there. -/
def addingUp : Pattern × Pattern :=
  (op (scale (v "v") (v "x")) (scale (v "w") (v "x")), scale (plus (v "v") (v "w")) (v "x"))
def nothing : Pattern × Pattern := (scale zero (v "x"), empty)

theorem ways_rows : rows ways =
    (monoidLaws ++ [commutativity] ++ semiringLaws ++ scalingLaws).map
      fun law => ([], law.1, law.2) := by decide

theorem sums_rows : rows sums =
    (monoidLaws ++ [commutativity] ++ semiringLaws ++ scalingLaws ++ [addingUp, nothing]).map
      fun law => ([], law.1, law.2) := by decide

/-- A weight or a collection. -/
inductive Sorted (K M : Type) where
  | weight (weight : K)
  | collection (collection : M)

/-- In the module `u`, `v` and `w` stand for weights, `x`, `y` and `z` for collections. -/
def assign {K M : Type} (weights : String → K) (collections : String → M) (label : String) :
    Sorted K M :=
  if label = "u" ∨ label = "v" ∨ label = "w" then .weight (weights label)
  else .collection (collections label)

section Models

variable {X K : Type} [Semiring K]

/-- Bags of weighted elements: a weight scales every way by itself. -/
def waysOps : String → List (Sorted K (Multiset (X × K))) → Sorted K (Multiset (X × K))
  | "Empty", [] => .collection 0
  | "Append", [.collection x, .collection y] => .collection (x + y)
  | "One", [] => .weight 1
  | "Plus", [.weight v, .weight w] => .weight (v + w)
  | "Times", [.weight v, .weight w] => .weight (v * w)
  | "Scale", [.weight w, .collection x] => .collection (x.map fun way => (way.1, w * way.2))
  | _, _ => .weight 0

/-- Weight functions: a sum at every element. -/
noncomputable def sumsOps : String → List (Sorted K (X →₀ K)) → Sorted K (X →₀ K)
  | "Empty", [] => .collection 0
  | "Append", [.collection x, .collection y] => .collection (x + y)
  | "One", [] => .weight 1
  | "Plus", [.weight v, .weight w] => .weight (v + w)
  | "Times", [.weight v, .weight w] => .weight (v * w)
  | "Scale", [.weight w, .collection x] => .collection (w • x)
  | _, _ => .weight 0

/-- Both sides of a law read the same for weights and collections of the right sorts. -/
def HoldsSorted {M : Type} (operations : String → List (Sorted K M) → Sorted K M)
    (law : Pattern × Pattern) : Prop :=
  ∀ (weights : String → K) (collections : String → M),
    read? operations (assign weights collections) law.1 =
      read? operations (assign weights collections) law.2

/-- Bags of weighted elements satisfy every law of `Ways`. -/
theorem ways_model : ∀ law ∈ monoidLaws ++ [commutativity] ++ semiringLaws ++ scalingLaws,
    HoldsSorted (waysOps (X := X) (K := K)) law := by
  intro law member weights collections
  simp only [monoidLaws, commutativity, semiringLaws, scalingLaws, List.cons_append,
    List.nil_append, List.mem_cons, List.not_mem_nil, or_false] at member
  rcases member with rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl |
    rfl | rfl | rfl | rfl | rfl | rfl <;>
    simp [read?, waysOps, assign, op, empty, v, zero, one, plus, times, scale, add_assoc,
      mul_assoc, mul_add, add_mul, Multiset.map_map]
  · exact add_comm _ _
  · exact add_comm _ _

/-- Weight functions satisfy every law of `Sums`. -/
theorem sums_model :
    ∀ law ∈ monoidLaws ++ [commutativity] ++ semiringLaws ++ scalingLaws ++ [addingUp, nothing],
      HoldsSorted (sumsOps (X := X) (K := K)) law := by
  intro law member weights collections
  simp only [monoidLaws, commutativity, semiringLaws, scalingLaws, addingUp, nothing,
    List.cons_append, List.nil_append, List.mem_cons, List.not_mem_nil, or_false] at member
  rcases member with rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl |
    rfl | rfl | rfl | rfl | rfl | rfl | rfl | rfl <;>
    simp [read?, sumsOps, assign, op, empty, v, zero, one, plus, times, scale, add_assoc,
      mul_assoc, mul_add, add_mul, add_smul, mul_smul]
  · exact add_comm _ _
  · exact add_comm _ _

end Models

/-- **Ways do not add up**: two ways of weight one are not one way of weight two. -/
theorem ways_not_sums : ¬ HoldsSorted (waysOps (X := Unit) (K := ℕ)) addingUp := by
  intro holds
  have := holds (fun _ => 1) fun _ => {((), 1)}
  simp [read?, waysOps, assign, addingUp, op, scale, plus, v] at this
  exact absurd (congrArg Multiset.card this) (by simp)

#print axioms ways_rows
#print axioms sums_rows
#print axioms ways_model
#print axioms sums_model
#print axioms ways_not_sums
#print axioms sequences_rows
#print axioms bags_rows
#print axioms sets_rows
#print axioms lists_model
#print axioms bags_model
#print axioms sets_model
#print axioms lists_not_bags
#print axioms bags_not_sets

end CeTTaCollectionTheories
