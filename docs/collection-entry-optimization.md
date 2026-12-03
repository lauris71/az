# Compact hash collection entry layout

Status: proposal, deferred (2026-12-03). Applies to `AZHashSet`/`AZHashMap`
(`az/collections/hash-set.*`, `az/collections/hash-map.*`).

## Motivation

The current entries carry a full per-entry implementation pointer set plus
AZValue-shaped (16-byte minimum) slots:

- hash-set: `{ next, hval, el_impl }` + slot >= 16 = **32 bytes minimum**
- hash-map: `{ next, hval, key_impl, val_impl }` + two slots >= 16 = **56 bytes minimum**

For the common payloads (int32 keys, pointers, small final structs) the storage
is 4-8x the data. Target: 16 bytes per set element, 24 bytes per map entry.

## Tier 1 - impl-derived compact entries (exact, no semantic cost)

If the element type is **final** and its value size (`AZ_CLASS_VALUE_SIZE`) is
**<= 8**, the per-entry impl is redundant (final => one impl per type) and the
payload can overlay the impl field at **offset 8**:

    entry: { next (4), hval (4), payload (8) } = 16 bytes

- Eligible: all block types (value = the 8-byte pointer), all primitives except
  complex double, final structs <= 8 bytes. The <= 8 condition is on the *value*
  size, not `instance_size`; 8-byte payloads at offset 8 of a 16-aligned
  allocation are 8-aligned, so alignment is implied.
- Semantics are **exact**, including typed nulls: a final type has a single
  impl, so all typed nulls belong to one identity class and store as a zero
  payload - identical to each other and to nothing else, matching
  `az_instance_is_identical`. (Value-typed typed nulls are already unstorable:
  the set copies `instance_size` bytes from the instance.)
- Reads/writes go through the derived impl
  (`AZ_IMPL_FROM_TYPE(elem_type)`); `az_value_get_inst_raw` and
  `az_value_set_raw` behave identically on the 8-byte slot. No autoboxing is
  possible in this mode (the type guarantees the fit). Hash/equal/forall
  callbacks receive exactly the same `(impl, inst)` values as today, so the
  default `az_instance_hash`/`az_instance_is_identical` pair and any custom
  functions stay consistent without special-casing.

Implementation notes:

- The mode is per-set (final => homogeneous), derived at `az_hash_set_init`
  from the class. In this mode the passed element size is fixed at 8; the
  "min 16" slot normalization has to admit 8.
- The layout is already parameterized (`elem_offset` becomes 8); the payload
  overlays the `el_impl` field. Only the impl accessor, `set_entry` and
  `clear_entry` grow a mode branch.
- Compute the layout in `init` only (never caller-supplied offsets - the
  header-overlap bug in hash-map's migration) and `_Static_assert` the overlay
  so future entry-struct edits cannot silently reintroduce overlap.

Fallback middle tier if derivation proves fiddly: keep the impl and size the
slot to `align8(value_size)` - 24-byte entries, no derivation logic.

## Tier 2 - object sets (impl from the instance)

Objects (`AZ_TYPE_OBJECT` subtypes) are the non-final case where the impl is
still recoverable - from `obj->klass`. Same 16-byte entry, impl derived per
entry. The catch is typed nulls: `(A_klass, NULL)` and `(B_klass, NULL)`
collapse to the same stored form while identity says they are not identical.

Resolution: **reject typed nulls on insert in this mode** (`inst != NULL`).
The contract then stays exact - nothing ambiguous is ever stored, and
`contains(x, NULL)` answering 0 / `remove(x, NULL)` answering `AZ_NOT_FOUND`
are *correct* (a typed null is identical only to another typed null, and none
are stored). The loss narrows from "typed-null semantics" to "typed nulls are
not storable in compact object sets"; sets that need storable typed nulls keep
the fat layout (policy knob at init if ever needed).

Plain references (`AZString`, `AZBoxedValue`, ...) carry no class pointer -
they stay Tier 1 (final => impl from type).

## Fast equality (independent refinement, pairs naturally)

For final types with <= 8-byte values and **no `equal` override**:

- zero-fill the whole 8-byte payload at store time (copy `instance_size` bytes
  into a zeroed slot), so the padding bytes are canonical;
- compare entries as a single `uint64_t` load-and-compare, skipping the
  `az_instance_is_identical` dispatch (class resolution, size query, memcmp /
  null rules).

Exactness: word equality of zero-padded payloads is equivalent to identity for
these types - values are bitwise over `instance_size` (canonical padding makes
word equality imply and be implied by data equality), blocks are pointers, and
the zero word is the typed null of the type, which no non-null pointer equals
(value-typed typed nulls remain unstorable as today). Hashing is unchanged and
already consistent (both insert and rehash hash `instance_size` data bytes;
padding is excluded by construction). A custom `equal` disables the fast path
by definition; a custom `hash` does not.

This is the common win for int-keyed sets: ~2 instructions per compared entry
instead of the full identity dispatch.

## Map extension

The same trick applies per slot - key and value compact independently (the
mode is a pair of flags resolved at `az_hash_map_init`). Fully compact map
entry: `{ next, hval, key (8), val (8) }` = 24 bytes vs 56 today. The cost is
branching in the shared helpers (`key_inst`/`value_inst`/`set_entry`/
`clear_entry`); land the set first and let the map inherit the proven
accessors.

## Sequencing

1. Tier 1 for hash-set (impl-derived entries).
2. Fast equality (zero-padded payload, `uint64_t` compare).
3. Tier 2 for hash-set (object sets, typed nulls rejected on insert).
4. Per-slot compaction for hash-map.

Note: `AZArrayList` already parameterizes its entry layout (`entry_offset` /
`entry_size`, computed at init from the element class alignment - 24-byte
entries when 8-byte alignment suffices), so the compact forms above have the
list-side plumbing precedent.
