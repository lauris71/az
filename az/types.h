#ifndef __AZ_TYPES_H__
#define __AZ_TYPES_H__

/*
 * A run-time type library
 *
 * Copyright (C) 2016-2025 Lauris Kaplinski <lauris@kaplinski.com>
 * 
 * Licensed under GNU General Public License version 3 or any later version.
 */

#include <stdint.h>
#include <stdlib.h>
#include <stdatomic.h>

#include <arikkei/arikkei-utils.h>

#include <az/az.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @defgroup types AZ types
 *  The basic type access
 * 
 * An AZ type is a 32-bit unsigned integer, composed of two parts:
 * - 25-bit type index (bit 31 + bits 23-0), used to access type info array
 *   The index includes the signature flag (AZ_FLAG_SIGNATURE): plain class
 *   indexes are below 2^24, signature indexes are above 2^31, so the two
 *   regions never collide and index/typecode round-trip for signatures too.
 *   Only direct table accessors narrow to the slot bits (AZ_TYPE_SLOT).
 * - 8-bit flag byte (bits 31-24), used to store type flags
 *   The signature flag is both a flag and part of the index (see above), so
 *   AZ_TYPE_INDEX and AZ_TYPE_FLAGS overlap on bit 31 by design
 * 
 * Types are used throughout the api as a more compact type identifier than class pointer.
 * 
 * Semantically types are synonymous to a class, NOT an implementation - the interfaces have to
 * be accessed through an Implementation/Instance pointer pair because typecode only gives access
 * to the class of the interface, not to it's actual implementation.
 */

 /**
  * @brief The mask of index bits of a typecode
  * 
  */
#define AZ_TYPE_MASK 0x80ffffff
/**
 * @brief The mask of class table slot bits of a typecode
 *
 * Use only when indexing the class/type table (or another slot-indexed array)
 * directly. The semantic index (AZ_TYPE_INDEX) includes the signature flag.
 */
#define AZ_TYPE_SLOT_MASK 0x00ffffff
/**
 * @brief Get a type index from a typecode
 *
 * Includes the signature flag, so signature indexes are >= 2^31.
 */
#define AZ_TYPE_INDEX(t) ((t) & AZ_TYPE_MASK)
/**
 * @brief Get the class table slot of a typecode (low 24 bits only)
 */
#define AZ_TYPE_SLOT(t) ((t) & AZ_TYPE_SLOT_MASK)
/**
 * @brief Get a type flags from a typecode
 *
 * The full flag byte (bits 31-24), including the signature flag.
 */
#define AZ_TYPE_FLAGS(t) ((t) & 0xff000000)

/*
 * Basic type queries
 *
 * The library internals require that AZ_CLASS_FROM_TYPE works from a bare type index as well as
 * with a full typecode, so there is no flag validity checking in accessors.
 *
 * AZ_CLASS_FROM_TYPE is signature-aware: a signature typecode resolves to the class of its head
 * (the layout answer - signature typecodes carry the head's instance-nature flags, and runtime
 * values keep the head implementation). Typing queries (is_a, is_assignable_to) must branch on
 * AZ_TYPE_IS_SIGNATURE before any class lookup - they need structural recursion, not the head
 * class. Registration paths require plain typecodes and assert that themselves.
 */

/**
 * @brief Get the head class of a type
 *
 * Accepts plain typecodes, signature typecodes and bare type indexes. For a signature the
 * answer is the class of the signature head (layout/nature questions only).
 */
AZClass *az_type_get_head_class (unsigned int type);
/**
 * @brief Get the signature node of a signature typecode
 *
 * @return the interned signature node, or NULL for plain typecodes and invalid indexes
 */
const AZSignature *az_signature_from_type (unsigned int type);

/* VAR pseudo-typecodes (docs/type-signature-migration.md, Phase 4.1).
 * Signature slots 0..AZ_VAR_COUNT-1 are reserved for the plain type
 * variables, so AZ_TYPE_VAR(i) are compile-time literals; use
 * az_signature_get_var for indices beyond the reserved range. */
#define AZ_VAR_COUNT 8
/* Variable reference typecode literal - valid for idx < AZ_VAR_COUNT */
#define AZ_TYPE_VAR(idx) (AZ_FLAG_SIGNATURE | (idx))
/* Variable index of a reserved-range VAR typecode */
#define AZ_TYPE_VAR_INDEX(type) (AZ_TYPE_SLOT (type))
/**
 * @brief Check whether a typecode is a type variable reference
 *
 * Fast path for the reserved range, node flag test otherwise (the flag,
 * not head_type == AZ_TYPE_NONE, discriminates variables from future
 * pseudo-signatures).
 */
unsigned int az_type_is_var (unsigned int type);
/**
 * @brief Check whether a typecode is a template (incomplete type)
 *
 * True for variable references and signatures containing them. Such a
 * typecode must be specialized before use as a value, instance or property
 * type.
 */
unsigned int az_type_is_generic (unsigned int type);
/**
 * @brief Get the parameterized view type of a self interface entry
 *
 * The interface entry of a query type's head class, parameterized through
 * the class's interface maps (AZClassGenerics::iface_maps). Unmapped and
 * unparameterized entries answer their plain type.
 *
 * @param type the query typecode (plain or signature)
 * @param iface_idx the index of the self interface entry
 * @return the (possibly parameterized) interface view typecode, or 0
 */
unsigned int az_type_get_iface_entry_type (unsigned int type, unsigned int iface_idx);

/**
 * @brief Get the implicit signature (companion) of a plain typecode
 *
 * Composite instantiations mint one implicit signature per instantiation at
 * class construction (e.g. ReferenceOf<T> per contained type); the companion
 * is the type's signature-level view (is_a/implements/assignable consult it
 * for signature targets, and az_instance_get_signature answers it). The walk
 * stays table-driven: the companion lives in the type table entry.
 *
 * @return the companion's signature typecode, or 0 (none, a signature
 * typecode, or an invalid index)
 */
unsigned int az_type_get_companion (unsigned int type);

/*
 * The type table: one entry per registered typecode slot.
 *
 * The klass word is a state carrier (NULL -> tagged construction descriptor ->
 * published class); parent_type/head_type are write-before-publish and immutable.
 * The table is one allocation (header + inline slots), so one acquired pointer is
 * a complete consistent snapshot. In the dynamically grown configurations the
 * table is never realloc'd in place: growth installs a new table and abandons the
 * old one, so lock-free readers always hold a consistent (if possibly stale)
 * snapshot. A stale negative (NULL / descriptor) falls to the locked slow path
 * (az_type_get_class), which re-reads the authoritative table.
 */
/*
 * Type table layout - exposed only for the inline accessors
 * (az_class_from_type fast path, especially in AZ_GLOBALS_SINGLE_THREAD
 * builds); direct use is a library internal.
 */
typedef struct _AZTypeTableEntry AZTypeTableEntry;
typedef struct _AZTypeTable AZTypeTable;

struct _AZTypeTableEntry {
	/* NULL -> tagged (LSB set) AZTypeDescriptor -> published AZClass */
	_Atomic(uintptr_t) klass;
	/* Canonical typecode of the parent (0 = no parent) */
	uint32_t parent_type;
	/* Signature entries: erasure head. Class entries: the interned implicit
	 * signature (companion), 0 = none - set at class construction, before the
	 * klass publication orders it to lock-free readers */
	uint32_t head_type;
};

struct _AZTypeTable {
	uint32_t n_allocated;
	uint32_t _reserved;
	AZTypeTableEntry slots[];
};

extern _Atomic(AZTypeTable *) az_type_table;

/*
 * The signature table: one entry per interned signature typecode slot.
 *
 * The same single-allocation snapshot scheme as the type table. The sig word is
 * written once - interned nodes are pool-allocated and permanent, built fully
 * before the release publication - so reads never see an in-construction state;
 * parent_type/head_type are write-before-publish and immutable.
 */
typedef struct _AZSigTableEntry AZSigTableEntry;
typedef struct _AZSigTable AZSigTable;

struct _AZSigTableEntry {
	/* NULL -> interned AZSignature (permanent) */
	_Atomic(AZSignature *) sig;
	/* Canonical typecode of the parameterized parent (0 = no parent) */
	uint32_t parent_type;
	/* The plain typecode of the signature head (erasure) */
	uint32_t head_type;
};

struct _AZSigTable {
	uint32_t n_allocated;
	uint32_t _reserved;
	AZSigTableEntry slots[];
};

extern _Atomic(AZSigTable *) az_sig_table;

/**
 * @brief Get the parent typecode of a type (0 = no parent)
 *
 * The chain-walk primitive: plain typecodes answer with the class table entry,
 * signature typecodes with the signature table entry (the parameterized parent,
 * computed at interning). Chain steps are canonical typecodes and compare with ==.
 */
uint32_t az_type_get_parent_type (unsigned int type);
/**
 * @brief Get the head typecode of a type
 *
 * A plain typecode is its own head; a signature typecode answers with the plain
 * typecode of its head (the entry's head_type, written at interning). This is
 * the phase-2 jump of the is_a closure walk (types.c).
 */
uint32_t az_type_get_head_type (unsigned int type);

/* Slow path: locked lookup, constructs the class on demand */
AZClass *az_type_get_class (unsigned int type);

/**
 * @brief Number of entries used in the type table (stats counter)
 *
 * Together with az_signature_get_count this watches interning growth (bounded
 * by distinct shapes; a REPL/JIT loop is the only realistic growth source).
 */
unsigned int az_type_get_count (void);

/*
 * Lock-free fast path
 *
 * A slot holds either a class pointer or a tagged (LSB set) construction
 * descriptor for a type whose class is reserved but not yet constructed.
 * Class pointers are published with release semantics only after full
 * construction (az_class_publish), so an acquire load yielding an untagged
 * pointer is guaranteed to see the complete class. Anything else falls back
 * to the locked slow path, which constructs the class on demand.
 */
static inline AZClass *
az_class_from_type (unsigned int type)
{
	if (type & AZ_FLAG_SIGNATURE) return az_type_get_head_class (type);
	AZTypeTable *tbl = atomic_load_explicit (&az_type_table, memory_order_acquire);
	unsigned int idx = AZ_TYPE_SLOT(type);
	if (idx < tbl->n_allocated) {
		uintptr_t p = atomic_load_explicit (&tbl->slots[idx].klass, memory_order_acquire);
		if (p && !(p & 1)) return (AZClass *) p;
	}
	return az_type_get_class (type);
}
#define AZ_CLASS_FROM_TYPE(t) az_class_from_type(t)
#define AZ_IMPL_FROM_TYPE(t) ((AZImplementation *) az_class_from_type(t))

#if defined(AZ_GLOBALS_STATIC)
	extern _Atomic unsigned int az_num_types;
#elif defined(AZ_GLOBALS_SINGLE_THREAD)
	extern unsigned int az_num_types;
#endif

#define AZ_TYPE_FROM_INDEX(i) (AZ_IMPL_FROM_TYPE(i)->type)

/* Flag-based type checks: equivalent to az_type_is_a (t, AZ_TYPE_...) against the flag-defining */
/* root type (flags are inherited by subtypes), but resolved directly from the typecode */
#define AZ_TYPE_IS_SIGNATURE(t) (AZ_TYPE_FLAGS(t) & AZ_FLAG_SIGNATURE)
#define AZ_TYPE_IS_BLOCK(t) (AZ_TYPE_FLAGS(t) & AZ_FLAG_BLOCK)
#define AZ_TYPE_IS_VALUE(t) !(AZ_TYPE_FLAGS(t) & AZ_FLAG_BLOCK)
#define AZ_TYPE_IS_INTERFACE(t) (AZ_TYPE_FLAGS(t) & AZ_FLAG_INTERFACE)
#define AZ_TYPE_IS_REFERENCE(t) (AZ_TYPE_FLAGS(t) & AZ_FLAG_REFERENCE)
/* Both boxed types are final, so the typecode index identifies them exactly */
#define AZ_TYPE_IS_BOXED(t) ((AZ_TYPE_INDEX(t) == AZ_TYPE_IDX_BOXED_VALUE) || (AZ_TYPE_INDEX(t) == AZ_TYPE_IDX_BOXED_INTERFACE))
#define AZ_TYPE_IS_OBJECT(t) (AZ_TYPE_FLAGS(t) & AZ_FLAG_OBJECT)
#define AZ_TYPE_IS_FINAL(t) (AZ_TYPE_FLAGS(t) & AZ_FLAG_FINAL)
/* The coarse construction gate: inherited by subtypes and set at registration for any class-level */
/* construction work; az_instance_init_by_type/az_instance_finalize_by_type are no-ops without it */
#define AZ_TYPE_HAS_CONSTRUCT(t) (AZ_TYPE_FLAGS(t) & AZ_FLAG_CONSTRUCT)
#define AZ_TYPE_IS_ABSTRACT(t) (AZ_CLASS_FLAGS(AZ_CLASS_FROM_TYPE(t)) & AZ_FLAG_ABSTRACT)

#if defined(AZ_GLOBALS_SINGLE_THREAD)
	#define AZ_TYPES_LOCK()
	#define AZ_TYPES_UNLOCK()
	#define AZ_TYPE_READ(t) (t)
#elif defined(AZ_GLOBALS_STATIC) || defined(AZ_GLOBALS_MULTI_THREAD)
	/**
	 * @brief Lock the type system mutex
	 *
	 * The mutex is recursive, so it can be taken recursively from class/implementation
	 * constructors and nested get_type() calls.
	 *
	 * Registration (az_register_type/az_register_composite_type) holds the lock through
	 * the entire reserve -> construct -> publish sequence. The typecode is reserved
	 * first and stored to the caller's variable (with release semantics) before any
	 * construction, so class constructors may reference not-yet-constructed types by
	 * typecode (e.g. methods of A and B taking arguments of each other's type).
	 *
	 * Top-level registrations construct the class eagerly; registrations nested inside
	 * another class construction only reserve the typecode and defer construction to
	 * the first class access (az_type_get_class). The slot holds a tagged construction
	 * descriptor until the class is published with release semantics: an untagged slot
	 * pointer always denotes a fully constructed class.
	 *
	 * Lazy type registration (get_type methods) uses double-checked locking: a fast-path
	 * acquire-read of the static type variable, followed by the locked check-and-register
	 * sequence:
	 *
	 * unsigned int t = AZ_TYPE_READ(type);
	 * if (t) return t;
	 * AZ_TYPES_LOCK();
	 * if (!type) {
	 *     az_register_type (&type, ...);
	 * }
	 * t = type;
	 * AZ_TYPES_UNLOCK();
	 * return t;
	 *
	 * Class reads are lock-free on the fast path in all configurations: the acquire
	 * load in the AZ_CLASS_FROM_TYPE/az_class_from_type fast path synchronizes with
	 * the release store at publish and orders the write-before-publish chain fields
	 * (parent_type/head_type). The locked az_type_get_class is the authoritative
	 * slow path - it forces lazy construction and re-reads under the current table
	 * snapshot, so a stale fast-path negative only costs a lock round-trip. The
	 * signature table follows the same snapshot discipline (see signature.c).
	 *
	 * For types with dynamically-grown subtype arrays (e.g. az_reference_of_get_type),
	 * the fast-path is not safe because the array itself may be reallocated; these must
	 * use the always-lock pattern (AZ_TYPES_LOCK before any read).
	 */
	void az_types_lock();
	void az_types_unlock();
	#define AZ_TYPES_LOCK() az_types_lock()
	#define AZ_TYPES_UNLOCK() az_types_unlock()
	#define AZ_TYPE_READ(t) atomic_load_explicit((_Atomic unsigned int *)&(t), memory_order_acquire)
#endif

#define az_type_get_impl(t) ((AZImplementation *) az_type_get_class(t))

/** @ingroup types
 * @brief Get parent primitive type
 * 
 * @param type the query type
 * @return the parent primitive (AZ_TYPE_BOOLEAN - AZ_TYPE_BLOCK) or AZ_TYPE_NONE for invalid type 
 */
unsigned int az_type_get_parent_primitive (unsigned int type);

/** @ingroup types
 * @brief Checks whether the given type is a subtype of another
 * 
 * @param type the type that is checked
 * @param to_type the type tested against
 * @return 1 if type is a subtype of to_type, 0 if not or if either type is invalid
 */
unsigned int az_type_is_a (unsigned int type, unsigned int to_type);

/** @ingroup types
 * @brief Checks whether the given type implements an interface type
 * 
 * @param type the type that is checked
 * @param to_type the interface type tested against
 * @return 1 if type implements to_type, 0 if not or if either type is invalid
 */
unsigned int az_type_implements (unsigned int type, unsigned int to_type);
/** @ingroup types
 * @brief Checks whether a value of certain type can be assigned to a variable of given type
 *
 * True if:
 * - type is to_type
 * - type implements to_type
 * - type is NONE and to_type is ANY or BLOCK
 * - for signature types: the head lattice plus the per-component check under
 *   the target head's declared variance
 *
 * Dispatched once per (from, to) pair on the target's class (the target
 * defines what it accepts): AZ_CLASS_HAS_ASSIGNABLE set runs AZClass::assignable
 * (a custom rule or one of the stock variance workers below), clear runs the
 * structural default (az_assignable_invariant).
 *
 * @param type the type that is checked
 * @param to_type the type of variable to be tested against
 * @return 1 if type can be assigned, 0 if not or if either type is invalid
 */
unsigned int az_type_is_assignable_to (unsigned int type, unsigned int to_type);

/**
 * @brief Stock assignability worker: invariant parameters (the structural default)
 *
 * Signature components must match exactly (or be mutually assignable, so
 * nested custom rules are consulted). Selectable as a class rule like the
 * other stocks; az_type_is_assignable_to falls back to it when the target
 * class has no rule of its own.
 */
unsigned int az_assignable_invariant (const AZClass *klass, unsigned int from, unsigned int to);
/**
 * @brief Stock assignability worker: covariant parameters (read-only views)
 */
unsigned int az_assignable_covariant (const AZClass *klass, unsigned int from, unsigned int to);
/**
 * @brief Stock assignability worker: contravariant parameters (write-only views)
 */
unsigned int az_assignable_contravariant (const AZClass *klass, unsigned int from, unsigned int to);

#ifdef __cplusplus
};
#endif

#endif
