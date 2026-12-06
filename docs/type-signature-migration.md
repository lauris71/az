# Migration plan: hybrid type/signature system

Status: Phases 0-2 implemented (2026-11-27 ... 2026-12-04) - the hybrid
type/signature system is operational; the lattice, mapped interface routing,
assignability unification and signature rendering are in. §9 lists the
current state and the next steps (Phase 3 onward). §3-§8 are the design
reference for what is implemented.

## 1. Goal

Let a 32-bit typecode denote either a plain type (as today) or a *signature* —
a parameterization of a head type by a list of component types:

```
list<String,int32>   =>   typecode [ IS_SIGNATURE | index ]  ->  signature node
```

Signature typecodes must flow through every place plain typecodes flow today
(function argument lists, field/property types, signature components, packed
value tags) without changing those structures, and nesting must be unbounded
(`myfunction(list<list<int32>>)`).

Non-goals for this migration:

- Changing the runtime value representation. Runtime values keep
  `impl = head class/implementation` with parameters reified per-instance
  (as `elem_impl` etc. today). Signature typecodes are *declared* types.
- Changing the native marshalling path (`az_function_call_native`,
  `AZFunctionSignature32`), which only needs the flat top-level projection.

## 2. Starting point (superseded)

Historical: the pre-migration landscape (flat `AZFunctionSignature` with a
separate dict, collections reifying parameters in implementations or in
`array-object`'s static class variable, `static-array-of`/`reference-of`
materialized classes with open-coded subtype arrays, data store migration in
progress) motivated the plan below. All of it is migrated; the typecode and
class flag reality lives in `az/az.h` and `az/class.h`.

## 3. Signature node format

Flat, interned, permanent, indexed in a global array:

```
struct AZSignature {
    uint32_t sig_type;       /* self typecode (IS_SIGNATURE | head flags | index);
                                alias nodes: the materialized class's plain typecode */
    uint32_t head_type;      /* plain typecode, e.g. AZ_TYPE_LIST */
    uint8_t  n_params;
    uint8_t  _reserved;
    uint16_t sig_flags;      /* VARARG, PURE, ... */
    uint32_t params[];       /* typecodes; may themselves be IS_SIGNATURE */
};
```

- **`sig_type` lives in the node, not the dict value** (mirrors
  `AZImplementation.type`). Memory: the interning dict entry stores key and
  value as one shared pointer (`key_offset == val_offset`), 16 bytes/entry
  (8 `next` + 8 ptr); making the value a distinct uint32 would round
  `entry_size = align16(...)` from 16 to 32 bytes — +16/signature vs +4/node
  for the u32 field. API: node → typecode is an O(1) field read (the reverse
  direction is the signature array's job); `intern()` returns `sig->sig_type`.
- **`sig_type` is not part of node identity.** Stack templates have
  `sig_type = 0`, interned nodes have it assigned; `sig_hash` hashes from
  `head_type` on (skipping the field) and `sig_equal` compares field-wise.
  The stack-built `AZFunctionSignature32` in the native path leaves it
  unused.
- **Alias nodes (materialization hook)**: when the hook maps (head, params)
  to an existing class, still mint a dedup node, but with `sig_type` = the
  materialized class's *plain* typecode and **without** a signature-array
  slot. `AZ_TYPE_IS_SIGNATURE` is then false for aliases, so they flow
  through plain-type paths — correct, since a materialized class is a plain
  class.
- **Trees via indices**: components are typecodes, so a nested generic is just
  another interned node referenced by its typecode. Hash-consing is bottom-up
  (children interned first), so node hashing is `head + child pointers` — O(1).
- **Functions**: head = `AZ_TYPE_FUNCTION`, `params[0]` = return type,
  `params[1..]` = arguments. Variance is fixed by position for this head
  (return covariant, arguments contravariant - the Function class's
  assignability virtual, not yet wired; function signatures are invariant
  today). Resolved: `AZFunctionSignature` is an alias of `AZSignature` - one
  node format and one interning entry (`az_signature_get_type`); the
  function constructors are thin frontends over it, and the stack-built
  `AZFunctionSignature32` template remains the marshalling projection.
- **Varargs** (implemented model): the varargs tail type is the last declared
  argument (`params[n_params - 1]`; `AZ_SIGNATURE_N_FIXED_ARGS` excludes it),
  the VA_ARGS flag joins the interning key. The actual count is a runtime
  argument of `invoke`/`convert_args_in_place`/`invoke_packed`; tail args may
  individually be subtypes of the tail type (impls travel with values).
- **`n_params` is uint8_t (255)**: no realistic signature exceeds it (JVM and
  CPython cap at 255; current constructors already hard-fail above 64). The
  vararg *tail* is unbounded (runtime count).
- **Flags must join the interning key**: pure and impure variants of the same
  types are different signatures. Flag subtyping: a pure function satisfies a
  context expecting an impure one, not vice versa.

## 4. Typecode integration

- **`AZ_FLAG_SIGNATURE = 0x80000000`** (the MSB) and it is **part of the type
  index**: `AZ_TYPE_MASK = 0x80ffffff` (`AZ_TYPE_INDEX`), while direct class
  table access narrows to the slot bits (`AZ_TYPE_SLOT` = `0x00ffffff`).
  `AZ_TYPE_FLAGS` keeps the full flag byte (`0xff000000`), so it and
  `AZ_TYPE_INDEX` overlap on bit 31 by design.
  Decided 2026-11-27 over the earlier top-down scheme.
- **Signature indices are allocated bottom-up like class indices**, but the
  flag bit places them at `>= 2^31`, so the regions cannot collide — no
  top-down allocation needed. Benefits (same as top-down, by value range):
  - index-comparison macros (`AZ_TYPE_IS_BOXED`, `AZ_TYPE_IS_ARITHMETIC`,
    all `AZ_TYPE_IDX_*` equality/range tests) can never false-positive on a
    signature typecode, since builtin class indices are small;
  - a bare index and a full typecode round-trip for signatures
    (`0x80000000|n` is both), keeping the "works from type index as well as
    with type" accessor requirement;
  - a stray class-table read on a signature typecode goes far out of bounds
    (loud), and `az_type_is_valid` branches per region (signatures:
    slot < `n_signatures`; slot 0 is a legal signature index, unlike classes).
- **Copy the head's instance-nature flags** (BLOCK/REFERENCE/FINAL/CONSTRUCT/…)
  into the signature typecode at intern time. Then every flag-based dispatch
  (`AZ_TYPE_IS_BLOCK`, value-copy paths, the `AZ_TYPE_HAS_CONSTRUCT` gates in
  `instance.h`) keeps working unchanged — layout answers are per-head.
  Constraint: head must be registered before interning (natural order).
- **Accessors**:
  - `AZ_TYPE_IS_SIGNATURE(t)` (macro);
  - `az_signature_from_type(t)` → node (reverse map: pointer array of the
    permanent pool nodes; the array must store pointers, not struct copies —
    a flat copy truncates the flexible `params[]`);
  - `az_type_get_head_class(t)` → class of head, accepts plain and signature
    typecodes — for *layout* questions only.
  - **`AZ_CLASS_FROM_TYPE` is signature-aware**: it delegates to
    `az_type_get_head_class` (decided 2026-11-27; the narrowed-contract
    variant is dropped). Layout/dispatch callers get the right answer with
    no changes; typing callers must branch on `AZ_TYPE_IS_SIGNATURE` before
    any class lookup regardless — structural recursion, not safety. The
    plain-only invariant is asserted at the registration boundary instead
    (`az_type_reserve`).
- **Interning API**: `az_signature_get_type(head_type, flags, n_params,
  params) -> uint32_t typecode` (bottom-up interning, index assignment,
  MT-publish like `az_types`: release-store grown array, acquire-load readers,
  append-only indices), with `az_signature_get_type_va(head_type, flags,
  n_params, ...)` as the varargs twin (identical up to the parameter list; a
  function head's return type is `params[0]`, no separate return argument).
- **Materialization hook** (decides the static-array-of duplication):
  generic heads may provide `materialize(head, n_params, params) -> typecode
  or 0`. Interning consults it first; if it yields an existing class (as
  `az_static_array_of_get_type` / `az_reference_of_get_type` would), the node
  becomes an alias node (§3): `sig_type` = that class's plain typecode, no
  signature-array slot. One identity per (head, params); new generics never
  materialize unless layout/behavior genuinely differs per instantiation.

## 5. The audit: `AZ_CLASS_FROM_TYPE` / `AZ_TYPE_INDEX` semantics

Library totals: **~50 `AZ_CLASS_FROM_TYPE` uses, ~20 `AZ_TYPE_INDEX` uses**
(excluding tests). Every use falls into exactly one of five categories:

| Category | Meaning w.r.t. signatures | Action |
|---|---|---|
| **A. Layout/dispatch** — instance size, alignment, value copy, init/finalize | Head class has the answer (per-head flags copied into typecode) | Route through macros / `az_type_get_head_class`; flag tests already safe |
| **B. Typing** — `az_type_is_a`, `implements`, conversions, `is_assignable_to`, property checks | Must be signature-aware (structural recursion) | Extend the typing engine (§6) |
| **C. Identity** — `AZ_TYPE_IS_BOXED`, `AZ_TYPE_IS_ARITHMETIC`, `AZ_TYPE_IDX_*` comparisons | Must *not* match signatures | Safe by construction (flag-in-index ranges) |
| **D. Naming/to_string** — `signature.c`, `class.c` dumps | Must recurse into components | Recursive printer (`list<int32>`) |
| **E. Registration/materialization** — `private.c`, `reference-of.c`, `static-array-of.c` | Plain typecodes only | Assert; untouched |

Per-file classification (library, current counts):

- `types.h` (6 CFT): macro layer itself — the assert lives here; `AZ_TYPE_IS_ABSTRACT` is category B.
- `class.c` (13): A (post_init layout, value-class checks), B (iface typing), D (name building).
- `function.c` (10): D (signature to_string), B (is_assignable_to, convert_args), A/E (invoke marshalling — stays plain).
- `instance.c` (7): A (init/finalize iface class lookup), B (`get_function_by_key`, property checks at :468).
- `reference-of.c` (7), `static-array-of.c` (1): E — materialization; later wired into the hook.
- `types.c` (3): B — `az_type_is_a` parent walk: must branch *before* any class lookup.
- `signature.c` (2): D.
- `private.c`, `interface.c`, `base.c`, `primitives.c`, `field.c`, `value.c`, `instance.h`, `private.h`, `config.h` (1–2 each): A/E.
- `AZ_TYPE_INDEX` uses are almost all C (safe) or E (subtype-array indexing in the two materializing generics — must learn to skip signature typecodes when a signature typecode can reach them; with the hook they get plain typecodes back).

**Audit rule**: after Phase 1, any *new* `AZ_CLASS_FROM_TYPE` call on a
possibly-signature typecode is answered with the head class (layout answer);
typing code must branch on `AZ_TYPE_IS_SIGNATURE` before class lookup, and
the registration entry points assert plain typecodes.

## 6. Typing semantics

`az_type_is_a(a, b)` — four cases:

| a \ b | plain b | signature b |
|---|---|---|
| **plain a** | as today | false, except (i) a is the materialization of b — the hook returns identical typecodes — or (ii) a has an implicit-signature companion whose typed chain reaches b ("Implicit signatures" below) |
| **signature a** | `is_a(head_a, b)` — **raw-type rule**, keeps every existing unparameterized declaration accepting parameterized values | `is_a(head_a, head_b)` **and** per-component check under head_b's declared variance |

- **Variance is declaration-site**, a property of the generic class
  definition, not of each signature node. Default: invariant. For the
  function head: position 0 (return) covariant, positions 1..n contravariant.
  Placement: **not** a class-hierarchy change (Struct and Block both derive
  directly from Any; a common generic superclass would swallow everything
  except primitives — pointless). Instead, either a side table indexed by a
  `generic_idx` on `AZClass` (0 = not generic; mirrors the existing
  `allocator_idx`/`delegate_idx` pattern), or — see below — nothing at all,
  with variance expressed by *which stock assignability implementation* the
  class uses.
- **`az_type_is_assignable_to` is a class virtual, dispatched on the
  target's class** (the target defines what it accepts — Java's
  `Class.isAssignableFrom` precedent). Flag-gated with a structural default
  worker, consistent with the instance work-flag pattern:
  `AZ_CLASS_HAS_ASSIGNABLE` clear → default worker (nominal is_a + variance
  walk); set → the class's own rule. Discipline: dispatch once per (from,
  to) pair at the public entry; workers recurse into components *through the
  public entry* so nested classes with custom rules are consulted at every
  level. Consequences:
  - Function flag subtyping (pure ⇒ impure context OK, converse not) and
    argument contravariance become the Function class's virtual
    implementation, not special cases in a global checker.
  - Most generic classes need **no variance metadata**: default worker =
    invariant, one shared covariant implementation for read-only views.
    Variance becomes *which stock implementation a class uses*.
  - Vararg: strict initially (flags must match); the arity-flexible
    generalization `(int32, T...) → R` assignable to `(int32, T, T) → R`
    is the Function virtual's later extension.
- **Wrapper types never inherit content ancestry** (decided 2026-11-27).
  `ReferenceOf<int32>` is a real reference type (refcount, identity, a
  shareable value wrapper) — sharing is not subtyping. It is `is_a
  ReferenceOf`, never `is_a int32`: the argument path is is_a → autoconvert
  → marshal, so content-ancestry would pass references where values are
  expected and force transparent deref into every value-taking entry
  (native marshalling included) — Java autoboxing. Boxed values avoid this
  only because they are not types at all (Law A/D: transparency confined to
  the value layer) and Law C keeps them off <= 16B content; ReferenceOf
  wraps small values too. The lattice keeps three distinct relations:
  nominal `is_a` (declared, closed), the conversion lattice (deref is a
  projection — AZ_CONVERT_EXPLICIT/CONDITIONAL, written at the call site),
  and storage shims (boxes). Consequence: **`parent_type` is never a
  delegate slot** — the class delegate (`get_interface`, `lookup_property`,
  `lookup_function`, `foreach_*`) forwards instance reflection only and
  never feeds the type lattice, which is the boundary the ReferenceOf
  delegate already respects.
- **Constraint types fall out as pseudo-heads** (future expansion, enabled
  by the virtual): `implements<List>` ("any object implementing List"),
  `super<Derived>` ("any supertype of Derived"), `extends<Node>`,
  `union<A,B>`, `nullable<T>` — each node's virtual is a one-line nominal
  query (`az_type_implements`, `az_type_is_a`). Guardrails: *declared
  positions only* (constraint types have no instances/layout/materialization;
  keep them out of the nominal `is_a` walk and `AZ_CLASS_FROM_TYPE` paths);
  *decidability preserved* (no F-bounded recursion à la Java's
  `T extends Comparable<T>` — every pseudo-head check reduces to one flat
  nominal query).
- **Conversions** (`az_type_get_conversion_to`/`convert.c`): signature
  typecodes participate by identity/subsumption only — the conversion table
  stays plain-only. No implicit conversions into/out of parameterizations
  (feature, not limitation).
- **Declared-vs-runtime boundary check**: assigning a runtime value to a
  signature-typed slot compares the *declared* component against the value's
  *runtime-reified* component (the instance's stored `elem_impl` etc.,
  surfaced via existing virtuals like `get_element_type`), variance-aware.
  This is the only place the two type universes meet; keep it in
  `az_type_is_assignable_to` + one instance-param query (§7).

### Implicit signatures and the cheap `is_a` walk (decided 2026-12-03)

Composite instantiations (`ReferenceOf<T>`, `ArrayOf<T>`) are plain nominal
types with an *implicit signature* per instantiation (their `ref<T>` /
`arrayof<T>` view, interned at class construction). The walk must find it
without class queries — the walk is table-driven by design (`parent_type` /
`head_type` FAM entries, mapped parents pre-resolved at interning), and a
class load would tax every primitive-to-primitive walk.

- **The typed walk is needed iff the target is a signature.** Walk selection:

  | a \ b | plain b | signature b |
  |---|---|---|
  | plain a, no companion | raw chain of a | false (or a == b via materialization) |
  | plain a, companion c | raw chain of a | typed walk from c |
  | signature a | raw chain of `head_a` — no typed walk | typed walk from a (+ per-component variance, above) |

  Plain targets are fully covered by raw chains: the interning invariant
  `head(mapped_parent(t)) == raw_parent(head(t))` makes the mapped chain's
  heads trace the head's raw chain, so parametric edges add no reachability
  toward plain targets. Dispatch is on the **target's** `AZ_FLAG_SIGNATURE`
  bit — one bit of a typecode already in hand:

  ```c
  if (a == b) return 1;                 /* interned equality */
  if (AZ_TYPE_IS_SIGNATURE (b))         /* typed walk; start = companion(a) if plain-with-sig */
  else                                  /* raw chain from head_a / a; companion not read */
  ```

  Plain-to-plain `is_a` is bit-identical to today's walk.

- **Nominal-to-nominal covariance is false.** `ReferenceOf<Dog>` is_a
  `ReferenceOf<Animal>` does not hold: nominal instantiations are never
  implicit subtypes of each other (specialization is alias or *declared*
  nominal subclass — the unsound middle is forbidden), and their layouts
  differ (`instance_size` per instantiation). Parametric relations live only
  at the signature level (`ref<dog> : ref<animal>`) and only through a
  declared `parent_param_map`; a family may declare none — the implicit
  signature then serves overload keys and signature-slot assignability
  only. (This supersedes any "covariance gap" reading of
  `az_type_is_a_reference_of`: that relation is the signature-level one.)
  *ReferenceOf declares no mapped parents (2026-12-04): `ref<dog>` is
  neither is_a nor assignable to `ref<animal>` — the parameter is invariant
  everywhere. What the wrapper DOES provide is interface provision: the
  `AZClassGenerics::iface_from_params` mask propagates the marked
  parameter's interface views (`ReferenceOf<HashMap<string,int32>>`
  provides `map<string,int32>` and, through the map lattice,
  `collection<int32>`), mirroring the instance-side delegation. Provision
  is not covariance — the parameter itself never propagates (a
  `ReferenceOf<Dog>` is not a Dog; the argument path stays is_a →
  autoconvert). If covariant assignment is ever wanted, the sanctioned
  knob is the declaration-site `AZClass::assignable` stock worker — the
  soundness argument (the referent is embedded and fixed) permits it — but
  the standing decision is invariant.*

- **Companion storage: the `AZTypeTableEntry.head_type` overload.** For
  plain entries `head_type` is written 0 at registration
  (`private.c`) and only read by `az_type_get_head_type` behind
  `AZ_TYPE_IS_SIGNATURE` guards — dead for plain types. Overload it: a plain
  entry's `head_type` is the interned implicit signature ("companion"), 0 =
  none. Signal and link in one free field, co-located with `parent_type` in
  the same entry read; no typecode flag, no class query. (A typecode flag
  `AZ_FLAG_HAS_SIGNATURE` was considered and dropped — the flag would not
  provide the link anyway, and the companion field is free.) Node kind
  mid-walk comes from `AZ_FLAG_SIGNATURE` carried by each `parent_type`
  value, so the two `head_type` meanings (sig → plain head; plain → sig
  companion) never mix. The companion's head is the plain type itself (the
  two entries point at each other), so `raw_chain(head(companion))` is
  `raw_chain(a)`; the walk must stay phase-structured — the companion is
  taken once, as the first step, and head edges cross only sig→plain inside
  the typed phase. *Implemented 2026-12-04 for ReferenceOf: composite
  companions are family signatures (`ReferenceOf<T>` — the head is the
  family, the parameterized form the notation asks for), i.e. the
  contingency's relaxed invariant branch ("the mapped chain tails into
  head's raw chain"); the setter (`az_type_set_companion`) runs at class
  construction, before the class publication orders the write to lock-free
  readers.* One companion per plain type (one slot); further
  signature views are declared aliases. `az_type_get_head_type` keeps its
  "head of a signature" meaning; the walk reads the raw field with kind
  dispatch. Distinct from the class-level `AZ_FLAG_HAS_SIGNATURE` (§7),
  which gates the instance-side signature virtual and is never consulted by
  `is_a`.

- **Contingency.** The plain-target rule holds as long as the head-lowering
  invariant holds at interning (asserted in `signature.c`). A T-up family
  (parameter moves up, head stays — `ReferenceOf`) violates it: if `ref<dog>`
  ever declares a mapped parent `ref<animal>`, either the invariant relaxes
  to "the mapped chain tails into the head's raw chain" (the plain branch
  then needs a companion-presence check or a per-family exception), or the
  family declares no mapped parents (above). Orthogonal to the fast path;
  decide per family.

## 7. Instance side: what can have a signature?

Requirement: *queriable like `az_function_get_signature` is today, but
generally.*

Option analysis:

- **Interfaces only** — add signature virtuals to the parameterized
  interfaces (Function already has one; Collection/List/Map get one).
  Cheap, but a standalone `list<int32>` value can't answer its signature
  except through an interface lens — and property/argument checking needs
  exactly the standalone answer. Rejected as the *only* mechanism (fine as
  an additional view).
- **All instances via AZClass** — no common non-primitive subclass exists,
  so support would have to live in `AZClass`/`AZImplementation` root.
  A per-instance or per-implementation field for everyone is the wrong cost
  model: the vast majority of classes are unparameterized.

**Recommended: one class virtual, class-specific provenance.**

The query must work from the bare `impl + inst` pair (that is all `invoke`
sees). The mechanism is a class-level virtual in the cold area of `AZClass`,
gated by `AZ_FLAG_HAS_SIGNATURE`:

```c
uint32_t (*signature) (const AZImplementation *impl, const void *inst);
```

The mechanism is uniform; the *provenance* of the answer is class-specific —
three provenance classes, both non-trivial ones already present in the
codebase:

- **Class-tied (materialized generics: `static-array-of`, `reference-of`).**
  The parameterization lives in the class; the class *is* the signature.
  Justified exactly where the parameter changes layout/behavior (element
  storage size, contained-type construction); anywhere the parameter is only
  a tag, materialization is waste (one implementation per variant, no
  behavioral gain). The virtual can answer with the class's own *plain*
  typecode — which is why the virtual returns a typecode, not a node.
  Composite re-evaluation (2026-12-03): the composites are **kept** as
  nominal per-instantiation classes with an implicit signature each
  ("Implicit signatures", §6), not collapsed into one generic class with
  instance-carried signature typecodes: `AZArrayOf` must stay a (ptr, size)
  pair fitting the 16-byte `AZValue`, so the parameter cannot live in the
  instance, and per-instantiation layouts (`ReferenceOf` `instance_size` =
  pad + contained size) need per-instantiation `AZClass` entries regardless —
  only the typecode interning could merge later (fold the composite interning
  table into the signature interner; cosmetic). Each instantiation mints its
  implicit signature at class construction (class side: the `generic_idx`
  side table; walk side: the `head_type` companion), and the class-tied
  virtual answers the companion typecode, falling back to the class's plain
  typecode when none is interned. Specialized behavior stays on the uniform
  routes only: overloads keyed on the parameter substitution (the `dict<T>`
  precedent) or a declared nominal subclass — per-instantiation virtual
  overrides are not a composite feature, signatures stay behavior-free.
- **Instance-tied (`FunctionValue` today; all collections after the §8
  cleanup).** One implementation serves all variants; the parameter lives in
  the instance. The signature typecode is interned **once at parameter-set
  time** and stored in the instance; the virtual returns the stored
  typecode — O(1), no dict lookup, no per-variant implementations.
  (This also fixes the `array-object` static-class-variable bug as a side
  effect of moving `elem_impl` into the instance.)
  *Implemented 2026-12-04 for the basic collections, two notes:* the
  `get_signature` hooks intern at query time from the instance's runtime
  element/key/value types (the intern-once optimization is a follow-up), and
  the class-tied lookup is **view-relative** - embedded interface
  implementations are initialized against the interface class
  (`az_class_declare_interface`), so `AZ_CLASS_FROM_IMPL` of a view answers
  the interface class and every implementation view reports its own
  parameterization: the class answers `hash-map<K,V>`, the map view
  `map<K,V>`, the keyset view `set<K>`. Interface-class hooks read their own
  virtuals (`get_element_type`/`get_key_type`); concrete-class hooks read
  the instance's type fields.
- **Unparameterized (default).** `HAS_SIGNATURE` clear, no virtual; generic
  code falls back to the trivial signature of the instance's own typecode
  (`impl->type`; for objects, the instance's class pointer).

Invoke-time verification:

```
declared = sig->params[i]                        (typecode, maybe IS_SIGNATURE)
actual   = HAS_SIGNATURE(class) ? class->signature(impl, inst)
                                : trivial_typecode_of(impl, inst)
check    = az_type_is_assignable_to(actual, declared)   /* fast path: equal typecodes */
```

The existing per-implementation `signature` virtual on
`AZFunctionImplementation` (function.h:67) becomes a *view* of this same
mechanism (the interface lens forwards to the underlying class's virtual) —
one mechanism, not two.

Cost: zero for unparameterized classes; no new common base class needed.

This preserves the core split: **signature typecodes are declared types;
instances reify parameters and *satisfy* declared signatures.** The query
direction (instance → signature) is available where it means something.

## 8. Collections cleanup (Phase 3; needed anyway)

1. *Done (2026-12-03)*: `elem_impl`/`key_impl`/`val_impl` live in entries
   (per-instance), not in implementations - the `hash-map`/`hash-set`/
   `array-list` remodel; `array-object`'s static class variable is gone.
2. Finish the datastore/value-store backend migration (`AZValueArray` done;
   apply to the rest) so element storage is uniform.
3. Give each collection class a `signature` virtual (§7); the type-level
   variance half is done (the `az_type_is_assignable_to` stock workers).
4. Rewire `static-array-of` / `reference-of` materialization through the
   interning hook (§4) instead of open-coded subtype arrays.

## 9. Current state and next steps

**Done (Phases 0-2; 2026-11-27 ... 2026-12-04).** The hybrid type/signature
system is operational end to end:

- **Phase 0** - interned permanent signatures (pool allocation, hash-consing
  dict), flag discipline through the macro layer, `AZ_TYPE_HAS_CONSTRUCT` /
  `AZ_CLASS_HAS_CONSTRUCT` gates.
- **Phase 1** - signature typecodes in the type layer: `AZ_FLAG_SIGNATURE =
  0x80000000` flag-in-index (`AZ_TYPE_MASK`, `AZ_TYPE_SLOT`), signature-aware
  `AZ_CLASS_FROM_TYPE` (answers the head class), `az_type_get_head_class`,
  `az_signature_from_type`, per-region `az_type_is_valid`, registration
  asserting plain typecodes. One interning entry
  `az_signature_get_type(head_type, flags, n_params, params)` (varargs twin
  `az_signature_get_type_va`) with the
  fixed-arity check (the function head is the variable-arity unchecked path);
  `az_function_signature_new*` are thin frontends. Stats counters
  `az_type_get_count` / `az_signature_get_count` (entries used per table).
- **Phase 2** - the lattice (CRUCIAL; `map<string,int32>` **is**
  `collection<int32>`): `AZClassGenerics` side table (`generic_idx`),
  `parent_param_map` resolved at interning (`head(mapped_parent) ==
  raw_parent` asserted), both tables carrying `{ptr, parent_type, head_type}`
  behind lock-free snapshots, the two-phase `is_a` walk (`tests/lattice.c`),
  mapped interface routing through `iface_maps`/`iface_map_off`
  (`tests/generics.c`), the `is_assignable_to` unification (target-class
  dispatch via `AZClass::assignable` + stock variance workers), and the
  recursive `az_signature_to_string`.

**Next (in order):**

1. **Phase 3 - boundary soundness + collections.** The collection generics
   are wired (2026-12-04): the interface heads declare their parameterization
   (`collection<T>`, `set<T>`/`list<T> extends collection<T>`,
   `map<K,V> extends collection<V>`), the concrete classes route through
   `iface_maps` (`hash-set<E> implements set<E>` etc.), and instances answer
   view-relative signatures (`hash-map<string,int32>` at the class,
   `map<string,int32>` at the map view - `tests/generics.c::test_collections`).
   ReferenceOf is generics-aware (2026-12-04): `ReferenceOf<T>` interns as a
   family signature, the materialized classes carry it as their companion,
   and the `iface_from_params` mask propagates the contained type's interface
   views (`ReferenceOf<HashMap<string,int32>>` provides `map<string,int32>` -
   `tests/generics.c::test_referenceof`); the parameter stays invariant
   (§6 verdict).
   Still open: runtime conformance (function argument conversion and writable
   property stores route through `az_type_is_assignable_to`), the §8
   remainder (items 2-4).
   *Soundness gate: until property substitution (Phase 4) lands, generic
   classes must not declare writable parameterized properties, or must
   runtime-check stores - the loose-typed write is the one hole.*
   *Exit: a function declared `f(list<int32>)` rejects a runtime `list<float>`
   value and accepts `list<int32>`.*
2. **Phase 4 - parameterized properties/functions.** Settled design
   (2026-12-06), in implementation order:
   1. **VAR pseudo-typecodes.** Reserve sig slots 0-7 and pre-intern
      `VAR(0..7)` at sig-table init (head_type = `AZ_TYPE_NONE`,
      params = `[i]`, sig_flags = `AZ_SIGNATURE_FLAG_VAR`);
      `AZ_TYPE_VAR(i) = AZ_FLAG_SIGNATURE | i` are then compile-time
      literals. Fast test `sig && slot < 8`; slow path reads the node and
      discriminates on the flag (`head_type == AZ_TYPE_NONE` is the coarse
      "not a class signature" test only - future pseudo-signatures may
      share it). Future constrained vars: `head = NONE`, flag VAR,
      `params = [i, constraint]`, regular slot. Special-case head `NONE`
      in `signature_new_from_template` (skip arity) and
      `signature_parent_type` (return 0). VARs are legal only inside
      field-declared types; instantiation strips them, walks never see
      them. Note: a flags-only typecode test is unsafe (flag-less class
      sigs look identical). `AZ_SIGNATURE_FLAG_GENERIC` (= 8) marks
      templates (a node is or contains a VAR): derived at interning and
      recomputed canonically, so callers cannot forge it;
      `az_type_is_generic` is the leak-detection predicate and
      `az_instance_get_signature` rejects hook results that are templates.
   2. **AZField unification.** Merge `AZField::signature` into
      `AZField::type` - function fields declare an interned
      function-signature typecode; `AZ_FIELD_IS_FUNCTION` becomes a
      head/flag test. Setup APIs (`az_field_setup_function*`,
      `az_class_define_property_function_*`, `define_method*`) collapse to
      one type parameter. Registration validates `VAR|i` against
      `AZClassGenerics::n_params`. `AZ_FIELD_FLAG_GENERIC` (derived at
      setup from the declared type/signature) marks fields needing
      specialization - the fetch dispatch and the registration validation
      hook. Matching a declared signature at define/set time uses its head
      (the function interface for function fields); the precise signature
      is the set-path assignability check. `az_value_convert` accepts
      function values for function-signature targets by
      `az_function_signature_is_assignable_to` (the value keeps its own
      implementation); azo's SET_PROPERTY throws `INVALID_VALUE` when
      conversion fails (the fall-through left the stack unbalanced).
   3. **Instantiation.** `az_signature_instantiate (declared, n_params,
      params)` - substitute `VAR|i` through the node tree, re-intern via
      `az_signature_get_type`; no-VAR fast path returns `declared`.
   4. **Lookup/fetch.** Receiver gains the query typecode
      (`az_lookup_property(type, impl, inst, ...)`; `type = 0` derives
      from the instance's generics hook). Lookup walks the mapped-parent
      chain (the `is_a` walk) and reports `def_type` = the defining class
      as parameterized by the query (a `collection` property of
      `HashMap<string,int32>` returns `collection<int32>`); the fetch
      specializes `field->type` against `def_type`'s params.
      `def_class` params become typecodes (lock-free `az_type_get_class`);
      foreach callbacks follow.
   5. **AZSpecializedMethod.** Bound function value `{field (or
      def_type+id), query type}` - fits `AZValue` for the static form,
      never boxed. Signature virtual answers the interned specialized
      signature; invoke prepends the query typecode as the hidden first
      argument (the `with_this` convention with a `type` pseudo-arg).
      Member-binding form ({impl, inst, field}, hidden `this`) later -
      Law B refs, Law C boxing.
   *Exit: `map<string,int32>`'s `get`/`add` carry specialized signatures;
   writable parameterized properties become declarable soundly (the store
   check runs against the instantiated type).*
3. **Phase 5 - optional.** Read-only interfaces with covariance
   (`list<subObj>` -> `const list<Obj>`); constraint pseudo-heads (§6).
4. **Smaller follow-ups (not phase-gating):**
   - Implicit-signature companions for composite types (§6 "Implicit
     signatures", §7): landed for ReferenceOf (family-signature companion,
     `AZTypeTableEntry.head_type` overload); `ArrayOf` remains. The class-tied
     `get_signature` answers the companion.
   - Function-head variance and pure/impure flag subtyping as the Function
     class's assignability virtual (§3) - function signatures are invariant
     today.
   - The `AZ_CLASS_FROM_TYPE` typing-call audit (§5) stays a review
     checklist.

Each phase is independently shippable; stopping after any phase leaves a
consistent system. Phase 2 was the one that could not be skipped: before it
signature typecodes were inert data; the rest is precision and ergonomics.

## 10. Risks and open questions

- **Silent `AZ_CLASS_FROM_TYPE` misuse** — largely retired (2026-11-27): the
  accessor answers with the head class, which is the layout-correct answer
  for every non-typing caller. Remaining hazard: a *typing* call site that
  forgets to branch on `AZ_TYPE_IS_SIGNATURE` walks the head hierarchy and
  gets a silently wrong lattice answer. Mitigation: the audit table (§5) as
  review checklist; typing code branches before any class lookup.
- **Serialization**: not a new problem class. Lazily assigned typecodes
  (`reference-of` subtype arrays, dynamically registered classes) are
  already process-local indices, so Aosora/Escher serialization already
  needs a stable encoding for them (by name or structure). Signature
  typecodes join the same solution: structural encoding (head + components)
  on write, re-interning on read. Plain stable typecodes are unaffected.
- **Boundary-check insertion points**: property setters, function argument
  conversion (`convert_args_in_place`/`invoke_packed`), field stores — must
  all route through `az_type_is_assignable_to`; audit in Phase 3.
- **Growth under code generation**: interning dedups, so growth is bounded
  by distinct shapes, not compilations; `az_type_get_count` /
  `az_signature_get_count` watch it (REPL/JIT loops are the only realistic
  growth source).
- **Flag budget**: IS_SIGNATURE consumes 0x80000000 (and doubles as the
  index-region bit); 0x40000000 stays spare. If more are ever needed:
  nature-bit compaction (BLOCK/INTERFACE/REFERENCE/OBJECT → 3-bit field,
  frees 0x08000000-0x10000000 range) or index-space reclaim (24→22 bits).
  Not needed now.
- **Open decisions**: whether `AZ_TYPE_NONE`/`AZ_TYPE_ANY` are legal
  signature components (leaning: ANY yes, NONE only as function return).
  Settled meanwhile: one node format (`AZFunctionSignature` is an alias of
  `AZSignature`, one interning entry); variance expressed by which stock
  assignability worker the class uses, no metadata table.
