#ifndef __AZ_HASH_SET_H__
#define __AZ_HASH_SET_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016-2026
*/

#define AZ_TYPE_HASH_SET (az_hash_set_get_type ())

typedef struct _AZHashSet AZHashSet;
typedef struct _AZHashSetClass AZHashSetClass;
typedef struct _AZHashSetEntry AZHashSetEntry;
typedef uint64_t (*AZHashSetHashFunc) (const AZImplementation *el_impl, const void *el_inst, uint64_t seed);
typedef unsigned int (*AZHashSetEqualFunc) (const AZImplementation *lhs_impl, const void *lhs_inst, const AZImplementation *rhs_impl, const void *rhs_inst);

#include <az/collections/set.h>
#include <az/reference.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief A set implementation based on a hash table.
 *
 * It is a final reference type: instances are created with az_hash_set_new (refcount born at 1)
 * and released with az_hash_set_unref. If the containers want to present the set interface they
 * have to forward it themselves.
 *
 * A fresh instance is created and configured in one call (az_hash_set_new) with the element
 * type, element storage size, root size, seed and optional hash/equal overrides (NULL selects
 * the defaults az_instance_hash/az_instance_is_identical). It allocates 3 * root size element
 * slots initially, reallocating
 * automatically if full. The reallocation is slow - involving re-hashing and shuffling all
 * elements - thus if the approximate element count is known the root size should be set
 * accordingly.
 *
 * The set API copies elements. Stored values are autoboxed when they do not fit into the element
 * slot: element sizes below 16 reserve a full 16-byte value, larger sizes are rounded up to a
 * multiple of 16. Boxed values passed to the API are unboxed transparently before use (boxed
 * interfaces are opaque block values like any other). The passed instance is copied and does not
 * need to outlive the call.
 *
 * Restrictions:
 * - Any mutation (insert, remove, remove_all, clear - and growth, which reallocates and shuffles
 *   the table) makes outstanding iterators stale. Do not mutate while iterating. The forall and
 *   remove_all callbacks must not mutate the set.
 * - The hash/equal functions must stay deterministic for the lifetime of the set (equal elements
 *   must hash equal) and must not be changed after the first insert.
 *
 * The collection interface accesses elements.
 * The iterator is 64-bit unsigned integer with the following layout:
 *   - 63-32: current root index
 *   - 31-0: current entry index
 *
 */
struct _AZHashSet {
    AZReference reference;

    unsigned int elem_type;
    unsigned int root_size;
    unsigned int entry_size;
    uint16_t elem_offset;
    uint16_t elem_size;
    uint64_t seed;
    AZHashSetHashFunc hash;
    AZHashSetEqualFunc equal;
    uint64_t size;

    /* These are internally managed */
    unsigned int free;
    unsigned int allocated_size;
    AZHashSetEntry *entries;
};

struct _AZHashSetClass {
	/* The set interface is implemented, not subclassed */
	AZReferenceClass klass;
    AZSetImplementation set_impl;
};

unsigned int az_hash_set_get_type (void);

/**
 * @brief Create and configure a new set instance
 *
 * @param hash element hash function, or NULL for az_instance_hash
 * @param equal element equality function, or NULL for az_instance_is_identical
 * @param el_type the element type (all its subtypes are accepted)
 * @param root_size the initial bucket count (> 1)
 * @param seed the hash seed
 * @param elem_size the element storage size (0 or < 16 reserves 16, larger rounded up to 16)
 * @return the new set (refcount 1), or NULL on invalid arguments or allocation failure
 */
AZHashSet *az_hash_set_new(AZHashSetHashFunc hash, AZHashSetEqualFunc equal, unsigned int el_type, unsigned int root_size, uint64_t seed, unsigned int elem_size);

/**
 * @brief The default hash seed for constructed instances
 *
 * Placeholder - an az-wide random source will feed this later.
 */
uint64_t az_hash_set_get_seed (void);

/**
 * @brief Drop a reference (destroys the set when the last reference goes)
 */
void az_hash_set_unref(AZHashSet *hset);

/**
 * @brief Insert a copy of the element (no-op if an equal element is present)
 *
 * @return AZ_OK, AZ_INVALID_TYPE if the element type does not match, or an
 *         error code
 */
int az_hash_set_insert(AZHashSet *hset, const AZImplementation *impl, void *inst);
/**
 * @brief Remove the element equal to the given one
 *
 * @return AZ_OK if removed, AZ_NOT_FOUND if not present, AZ_INVALID_TYPE if
 *         the element type does not match, or an error code
 */
int az_hash_set_remove(AZHashSet *hset, const AZImplementation *impl, const void *inst);
/**
 * @brief Remove all elements
 *
 * @return AZ_OK or an error code
 */
int az_hash_set_clear(AZHashSet *hset);
/**
 * @brief Check whether an equal element is present
 *
 * @return 1 if present, 0 if not (or the set is not initialized)
 */
unsigned int az_hash_set_contains(AZHashSet *hset, const AZImplementation *impl, const void *inst);
/**
 * Iterate over all elements. The callback returns AZ_OK to continue, a positive
 * value to stop early (AZ_ITERATION_STOP) or a negative error code; the
 * iteration echoes the value (AZ_OK if everything was iterated).
 */
int az_hash_set_forall (AZHashSet *hset, int (* forall) (const AZImplementation *el_impl, const void *el_inst, void *data), void *data);
/**
 * Remove all elements for which the predicate returns nonzero.
 *
 * @return the number of removed elements (>= 0), or a negative error code
 */
int az_hash_set_remove_all (AZHashSet *hset, unsigned int (*remove) (const AZImplementation *el_impl, const void *el_inst, void *data), void *data);

#ifdef __cplusplus
};
#endif

#endif
