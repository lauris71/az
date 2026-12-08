#ifndef __HASH_MAP_H__
#define __HASH_MAP_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016-2026
*/

#define AZ_TYPE_HASH_MAP (az_hash_map_get_type ())

typedef struct _AZHashMap AZHashMap;
typedef struct _AZHashMapClass AZHashMapClass;
typedef struct _AZHashMapEntry AZHashMapEntry;
typedef uint64_t (*AZHashMapHashFunc) (const AZImplementation *key_impl, const void *key_inst, uint64_t seed);
typedef unsigned int (*AZHashMapEqualFunc) (const AZImplementation *lhs_impl, const void *lhs_inst, const AZImplementation *rhs_impl, const void *rhs_inst);

#include <az/collections/map.h>
#include <az/reference.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief A map implementation based on a hash table.
 *
 * It is a final reference type: instances are created with az_hash_map_new (refcount born at 1)
 * and released with az_hash_map_unref. If the containers want to present the map interface they
 * have to forward it themselves.
 *
 * A fresh instance is created and configured in one call (az_hash_map_new) with the key and
 * value types, key and value storage sizes, root size, seed and optional hash/equal overrides
 * (NULL selects the defaults az_instance_hash/az_instance_is_identical). It allocates 3 * root
 * size entry slots initially,
 * reallocating automatically if full. The reallocation is slow - involving re-hashing and
 * shuffling all entries - thus if the approximate entry count is known the root size should be
 * set accordingly.
 *
 * The map API copies keys and values. Stored content is autoboxed when it does not fit into the
 * key/value slots: sizes below 16 reserve a full 16-byte value, larger sizes are rounded up to a
 * multiple of 16. Boxed values passed to the API are unboxed transparently before use (boxed
 * interfaces are opaque block values like any other). The passed instances are copied and do not
 * need to outlive the call. All methods reject instances outside the declared key/value types.
 *
 * Restrictions:
 * - Any mutation (insert, remove, remove_all, clear - and growth, which reallocates and shuffles
 *   the table) makes outstanding iterators stale. Do not mutate while iterating. The forall and
 *   remove_all callbacks must not mutate the map.
 * - The hash/equal functions must stay deterministic for the lifetime of the map (equal keys
 *   must hash equal) and must not be changed after the first insert.
 *
 * The collection interface accesses values.
 * The iterator is 64-bit unsigned integer with the following layout:
 *   - 63-32: current root index
 *   - 31-0: current entry index
 *
 */
struct _AZHashMap {
    AZReference reference;

    uint64_t size;

    unsigned int key_type;
    unsigned int val_type;
    unsigned int root_size;
    unsigned int entry_size;
	uint16_t key_offset;
	uint16_t key_size;
	uint16_t val_offset;
	uint16_t val_size;
    uint64_t seed;
    AZHashMapHashFunc hash;
    AZHashMapEqualFunc equal;

    unsigned int allocated_size;
    unsigned int free;
    AZHashMapEntry *entries;
};

struct _AZHashMapClass {
	AZReferenceClass klass;
    AZMapImplementation map_impl;
};

unsigned int az_hash_map_get_type (void);

/**
 * @brief Create and configure a new map instance
 *
 * @param hash key hash function, or NULL for az_instance_hash
 * @param equal key equality function, or NULL for az_instance_is_identical
 * @param key_type the key type (all its subtypes are accepted)
 * @param val_type the value type (all its subtypes are accepted)
 * @param root_size the initial bucket count (> 1)
 * @param seed the hash seed
 * @param key_size the key storage size (0 or < 16 reserves 16, larger rounded up to 16)
 * @param val_size the value storage size (0 or < 16 reserves 16, larger rounded up to 16)
 * @return the new map (refcount 1), or NULL on invalid arguments or allocation failure
 */
AZHashMap *az_hash_map_new(AZHashMapHashFunc hash, AZHashMapEqualFunc equal, unsigned int key_type, unsigned int val_type, unsigned int root_size, uint64_t seed, unsigned int key_size, unsigned int val_size);

/**
 * @brief The default hash seed for constructed instances
 *
 * Placeholder - an az-wide random source will feed this later.
 */
uint64_t az_hash_map_get_seed (void);

/**
 * @brief Drop a reference (destroys the map when the last reference goes)
 */
void az_hash_map_unref(AZHashMap *hmap);

/**
 * @brief Insert or replace the value for the given key
 *
 * Copies both key and value (autoboxing content that does not fit into the
 * key/value slots). Boxed values passed to the API are unboxed transparently.
 *
 * @return AZ_OK, AZ_INVALID_TYPE if the key or value type does not match, or
 *         an error code (on failure the old content of a replaced entry is
 *         released and the entry removed)
 */
int az_hash_map_insert(AZHashMap *hmap, const AZImplementation *key_impl, void *key, const AZImplementation *val_impl, void *val);
/**
 * @brief Remove the entry with the given key
 *
 * @return AZ_OK if removed, AZ_NOT_FOUND if not present, AZ_INVALID_TYPE if
 *         the key type does not match, or an error code
 */
int az_hash_map_remove(AZHashMap *hmap, const AZImplementation *key_impl, const void *key);
/**
 * @brief Remove all entries
 *
 * @return AZ_OK or an error code
 */
int az_hash_map_clear(AZHashMap *hmap);
/**
 * @brief Check whether an entry with the given key exists
 *
 * @return 1 if present, 0 if not (or the key type does not match)
 */
unsigned int az_hash_map_contains(AZHashMap *hmap, const AZImplementation *key_impl, const void *key);
/**
 * @brief Check whether an entry with the given value exists
 *
 * @return 1 if present, 0 if not (or the value type does not match)
 */
unsigned int az_hash_map_contains_val(AZHashMap *hmap, const AZImplementation *val_impl, const void *val);
/**
 * @brief Look up the value for the given key
 *
 * The returned instance is unboxed (transparently); it is owned by the map and
 * valid until the entry is removed or the map mutated.
 *
 * @return the value instance, or NULL if not present (or the key type does not match)
 */
const void *az_hash_map_lookup(AZHashMap *hmap, const AZImplementation *key_impl, const void *key);
/**
 * Iterate over all entries. The callback returns AZ_OK to continue, a positive
 * value to stop early (AZ_ITERATION_STOP) or a negative error code; the
 * iteration echoes the value (AZ_OK if everything was iterated).
 */
int az_hash_map_forall (AZHashMap *hmap, int (* forall) (const AZImplementation *key_impl, const void *key_inst, const AZImplementation *val_impl, const void *val_inst, void *data), void *data);
/**
 * Remove all entries for which the predicate returns nonzero.
 *
 * @return the number of removed entries (>= 0), or a negative error code
 */
int az_hash_map_remove_all (AZHashMap *hmap, unsigned int (*remove) (const AZImplementation *key_impl, const void *key_inst, const AZImplementation *val_impl, const void *val_inst, void *data), void *data);

#ifdef __cplusplus
};
#endif

#endif
