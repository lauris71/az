#define __AZ_HASH_MAP_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016
*/

#include <stdlib.h>
#include <string.h>
#include <stddef.h>

#include <az/base.h>
#include <az/boxed-value.h>
#include <az/extend.h>
#include <az/signature.h>
#include <az/value.h>
#include <az/packed-value.h>

#include "hash-map.h"

#ifdef _WIN32
#define aligned_alloc(a,s) _aligned_malloc(s,a)
#define aligned_free(p) _aligned_free(p)
#else
#define aligned_free(p) free(p)
#endif

struct _AZHashMapEntry {
    uint32_t next;
	uint32_t hval;
	const AZImplementation *key_impl;
	const AZImplementation *val_impl;
};

#define EMPTY 0
#define END 1

static AZHashMapEntry *
entry_ptr(const AZHashMap *hmap, AZHashMapEntry *entries, unsigned int pos)
{
	return (AZHashMapEntry *) ((char *) entries + pos * hmap->entry_size);
}

static AZValue *
key_val(const AZHashMap *hmap, AZHashMapEntry *entry)
{
	return (AZValue *) ((char *) entry + hmap->key_offset);
}

/* The API accepts boxed values and unboxes them transparently (boxed interfaces
 * are opaque block values and are left alone) */
static const void *
hmap_unbox (const AZImplementation **impl, const void *inst)
{
	if (inst && (*impl == AZ_BOXED_VALUE_IMPL)) {
		const AZBoxedValue *boxed = (const AZBoxedValue *) inst;
		*impl = (const AZImplementation *) boxed->klass;
		return &boxed->val;
	}
	return inst;
}

static void *
key_inst(const AZHashMap *hmap, AZHashMapEntry *entry, const AZImplementation **el_impl)
{
	return az_value_get_inst(entry->key_impl, key_val(hmap, entry), el_impl);
}

static AZValue *
value_val(const AZHashMap *hmap, AZHashMapEntry *entry)
{
	return (AZValue *) ((char *) entry + hmap->val_offset);
}

static void *
value_inst(const AZHashMap *hmap, AZHashMapEntry *entry, const AZImplementation **el_impl)
{
	return az_value_get_inst(entry->val_impl, value_val(hmap, entry), el_impl);
}

static uint64_t
hmap_hash(const AZHashMap *hmap, const AZImplementation *impl, const void *inst) {
	if (hmap->hash) return hmap->hash(impl, inst, hmap->seed);
	return az_instance_hash(impl, inst, hmap->seed);
}

static uint64_t
elem_hash(const AZHashMap *hmap, AZHashMapEntry *entry) {
	const AZImplementation *el_impl;
	void *el_inst = key_inst(hmap, entry, &el_impl);
	return hmap_hash(hmap, el_impl, el_inst);
}

static unsigned int
elem_is_equal(const AZHashMap *hmap, AZHashMapEntry *entry, const AZImplementation *impl, const void *inst) {
	const AZImplementation *el_impl;
	void *el_inst = key_inst(hmap, entry, &el_impl);
	if (hmap->equal) return hmap->equal(impl, inst, el_impl, el_inst);
	return az_instance_is_identical(impl, inst, el_impl, el_inst);
}

static AZHashMapEntry *
lookup_entry(const AZHashMap *hmap, const AZImplementation *key_impl, const void *key)
{
	uint64_t hash = hmap_hash(hmap, key_impl, key);
	unsigned int root_idx = hash % hmap->root_size;
	uint32_t hval = hash >> 32;
	AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, root_idx);
	if (entry->next == EMPTY) return NULL;
	if ((entry->hval == hval) && elem_is_equal(hmap, entry, key_impl, key)) return entry;
	for (unsigned int pos = entry->next; pos != END; pos = entry->next) {
		entry = entry_ptr(hmap, hmap->entries, pos);
		if ((entry->hval == hval) && elem_is_equal(hmap, entry, key_impl, key)) return entry;
	}
	return NULL;
}

static inline void
clear_entry(const AZHashMap *hmap, AZHashMapEntry *entry)
{
    az_value_clear(entry->key_impl, key_val(hmap, entry));
    az_value_clear(entry->val_impl, value_val(hmap, entry));
}

static int
set_entry(const AZHashMap *hmap, AZHashMapEntry *entry, uint32_t hval, unsigned int next, const AZImplementation *key_impl, void *key, const AZImplementation *val_impl, void *val, unsigned int replace)
{
	int result;
	if (!replace) {
		/* Fresh entry: transparent storage with the slot bound - content that
		 * does not fit is boxed. The entry is only linked on success. The
		 * discriminator is the replace flag, never the key instance (an
		 * untyped-null key is a value) */
		result = az_value_set(key_impl, &entry->key_impl, key_val(hmap, entry), hmap->key_size, key);
		if (result != AZ_OK) return result;
		result = az_value_set(val_impl, &entry->val_impl, value_val(hmap, entry), hmap->val_size, val);
		if (result != AZ_OK) {
			az_value_clear(entry->key_impl, key_val(hmap, entry));
			entry->key_impl = NULL;
			return result;
		}
		entry->next = next;
		entry->hval = hval;
		return AZ_OK;
	}
	/* Replace: the key (and its implementation) are kept. Clear the old value
	 * first (the slot is reused); on failure the entry is left value-empty
	 * (val_impl NULL) and the caller drops it */
	AZValue *dst_val = value_val(hmap, entry);
	az_value_clear(entry->val_impl, dst_val);
	entry->val_impl = NULL;
	result = az_value_set(val_impl, &entry->val_impl, dst_val, hmap->val_size, val);
	if (result != AZ_OK) return result;
	entry->hval = hval;
	return AZ_OK;
}

static AZHashMapEntry *allocate_entries(const AZHashMap *hmap, unsigned int size, unsigned int root_size);
static int hash_map_init(AZHashMap *hmap, AZHashMapHashFunc hash, AZHashMapEqualFunc equal, unsigned int key_type, unsigned int val_type, unsigned int root_size, unsigned int allocated_size, uint64_t seed, unsigned int key_size, unsigned int val_size);
static int reallocate (AZHashMap *hmap, unsigned int new_root_size);

static void hmap_class_init (AZHashMapClass *klass);
static void hmap_instance_init (const AZHashMapClass *klass, AZHashMap *hmap);
static void hmap_instance_finalize (const AZHashMapClass *klass, AZHashMap *hmap);

static unsigned int hmap_get_element_type (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst);
static uint64_t hmap_get_size(const AZCollectionImplementation *coll_impl, AZCollection *coll_inst);
static unsigned int hmap_contains (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZImplementation *impl, const void *inst);
static const AZImplementation *hmap_get_iter (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, AZValue *iter);
static const AZImplementation *hmap_iter_next (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, AZValue *iter);
static const AZImplementation *hmap_get_element (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZValue *iter, AZValue *val, unsigned int size);
static unsigned int hmap_get_key_type (const AZMapImplementation *map_impl, AZMap *map_inst);
static const AZImplementation *hmap_get_key (const AZMapImplementation *map_impl, AZMap *map_inst, const AZValue *iter, AZValue *val, unsigned int size);
static unsigned int hmap_contains_key (const AZMapImplementation *map_impl, AZMap *map_inst, const AZImplementation *key_impl, const void *key_inst);
static const AZImplementation *hmap_map_lookup (const AZMapImplementation *map_impl, AZMap *map_inst, const AZImplementation *key_impl, void *key_inst, AZValue *val, unsigned int size);
static int hmap_map_set (const AZMapImplementation *map_impl, AZMap *map_inst, const AZImplementation *key_impl, void *key_inst, const AZImplementation *val_impl, void *val_inst);
static int hmap_map_remove (const AZMapImplementation *map_impl, AZMap *map_inst, const AZImplementation *key_impl, const void *key_inst);

static unsigned int hmap_type = 0;
static AZHashMapClass *hmap_class;

static uint32_t hmap_get_signature (const AZImplementation *impl, const void *inst);

/* hash-map<K,V> implements map<K,V>: the interface's params as indices into
 * own params; the instance-side signature is answered from the runtime key and
 * value types (instances of one class carry different instantiations) */
static const uint8_t hmap_iface_maps[2] = { 0, 1 };
static const uint8_t hmap_iface_map_off[1] = { 0 };
static const AZClassGenerics hmap_generics = {
	.n_params = 2,
	.iface_maps = hmap_iface_maps,
	.iface_map_off = hmap_iface_map_off,
	.get_signature = hmap_get_signature,
};

unsigned int
az_hash_map_get_type (void)
{
	unsigned int t = AZ_TYPE_READ(hmap_type);
	if (t) return t;
	AZ_TYPES_LOCK();
	if (!hmap_type) {
		hmap_class = (AZHashMapClass *) az_register_type (&hmap_type, (const unsigned char *) "AZHashMap", AZ_TYPE_REFERENCE,
			sizeof (AZHashMapClass), sizeof(AZHashMap), AZ_FLAG_FINAL | AZ_FLAG_ZERO_MEMORY,
			1, 2,
			(void (*) (AZClass *)) hmap_class_init,
            (void (*) (const AZImplementation *, void *)) hmap_instance_init,
            (void (*) (const AZImplementation *, void *)) hmap_instance_finalize);
	}
	t = hmap_type;
	AZ_TYPES_UNLOCK();
	return t;
}

/* The hidden-receiver constructor: the receiver typecode carries the key and
 * value type parameters. The same handler serves both arities - new() reserves
 * nothing beyond the minimum, new(expected) never reallocates for up to
 * expected items (worst case all in one bucket: one root slot + expected - 1
 * chain nodes, so the entry array is root_size + expected - 1). */
static int
hmap_new_method (unsigned int n_args, AZStoreElement *args, AZValue *data,
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (n_args < 1 || n_args > 2 || !args[0].impl) return AZ_INVALID_VALUE;
	const AZSignature *q = az_signature_from_type (args[0].uint32_v);
	if (!q || q->n_params != 2) return AZ_INVALID_TYPE;
	unsigned int root_size = 3;
	unsigned int allocated_size = 3;
	if (n_args == 2) {
		int64_t expected = args[1].int64_v;
		if ((expected < 0) || ((uint64_t) expected > 0x7fffffff)) return AZ_INVALID_VALUE;
		root_size = (unsigned int) expected / 3;
		if (root_size < 3) root_size = 3;
		allocated_size = root_size + (unsigned int) ((expected > 0) ? expected - 1 : 0);
	}
	AZHashMap *hmap = (AZHashMap *) az_instance_new (az_hash_map_get_type ());
	if (!hmap) return AZ_OUT_OF_MEMORY;
	if (hash_map_init (hmap, NULL, NULL, q->params[0], q->params[1], root_size, allocated_size, az_hash_map_get_seed (), 0, 0) != AZ_OK) {
		az_hash_map_unref (hmap);
		return AZ_OUT_OF_MEMORY;
	}
	*ret_impl = AZ_IMPL_FROM_TYPE (az_hash_map_get_type ());
	ret_val->reference = &hmap->reference;
	return AZ_OK;
}

static void
hmap_class_init (AZHashMapClass *klass)
{
	az_class_declare_interface((AZClass *) klass, 0, AZ_TYPE_MAP, offsetof(AZHashMapClass,map_impl), 0);
	((AZClass *) klass)->generic_idx = (uint16_t) az_register_generics (&hmap_generics);
	/* new() / new(expected) : (type[, expected]) -> hash-map<K,V> -
	 * hidden-receiver constructors sharing one handler (arity distinguishes).
	 * The own signature interns through the class under construction. */
	uint32_t ret_type = az_signature_get_type_self ((AZClass *) klass, 0, 2, (const uint32_t[]) { AZ_TYPE_VAR (0), AZ_TYPE_VAR (1) });
	const AZFunctionSignature *new_sig = az_function_signature_new (0, ret_type, 1, (const unsigned int[]) { AZ_TYPE_UINT32 });
	az_class_define_specialized_method ((AZClass *) klass, 0, (const unsigned char *) "new", new_sig, hmap_new_method);
	const AZFunctionSignature *new_expected_sig = az_function_signature_new (0, ret_type, 2, (const unsigned int[]) { AZ_TYPE_UINT32, AZ_TYPE_INT64 });
	az_class_define_specialized_method ((AZClass *) klass, 1, (const unsigned char *) "new", new_expected_sig, hmap_new_method);
	klass->map_impl.collection_impl.get_element_type = hmap_get_element_type;
	klass->map_impl.collection_impl.get_size = hmap_get_size;
	klass->map_impl.collection_impl.contains = hmap_contains;
	klass->map_impl.collection_impl.get_iterator = hmap_get_iter;
	klass->map_impl.collection_impl.iterator_next = hmap_iter_next;
	klass->map_impl.collection_impl.get_element = hmap_get_element;
	klass->map_impl.get_key_type = hmap_get_key_type;
	klass->map_impl.get_key = hmap_get_key;
	klass->map_impl.contains_key = hmap_contains_key;
	klass->map_impl.lookup = hmap_map_lookup;
	klass->map_impl.set = hmap_map_set;
	klass->map_impl.remove = hmap_map_remove;
}

/* The instantiation hash-map<K,V> interned from the instance's runtime key and
 * value types; 0 before az_hash_map_init has set them */
static uint32_t
hmap_get_signature (const AZImplementation *impl, const void *inst)
{
	const AZHashMap *hmap = (const AZHashMap *) inst;
	if (!hmap->key_type || !hmap->val_type) return 0;
	uint32_t params[2] = { hmap->key_type, hmap->val_type };
	return az_signature_get_type (az_hash_map_get_type (), 0, 2, params);
}

static void
hmap_instance_init (const AZHashMapClass *klass, AZHashMap *hmap)
{
}

static void
hmap_instance_finalize (const AZHashMapClass *klass, AZHashMap *hmap)
{
	for (unsigned int i = 0; i < hmap->root_size; i++) {
		AZHashMapEntry *root_entry = entry_ptr(hmap, hmap->entries, i);
		if (root_entry->next == EMPTY) continue;
		clear_entry(hmap, root_entry);
		unsigned int pos = root_entry->next;
		while (pos != END) {
			AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, pos);
			clear_entry(hmap, entry);
			pos = entry->next;
		}
	}
    aligned_free(hmap->entries);
}

static int
hash_map_init(AZHashMap *hmap, AZHashMapHashFunc hash, AZHashMapEqualFunc equal, unsigned int key_type, unsigned int val_type, unsigned int root_size, unsigned int allocated_size, uint64_t seed, unsigned int key_size, unsigned int val_size)
{
	arikkei_return_val_if_fail(hmap != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail(key_type && val_type, AZ_INVALID_VALUE);
	arikkei_return_val_if_fail(root_size > 1, AZ_INVALID_VALUE);
	/* The custom init frontend (the generic az_instance_init takes no arguments); the instance is
	 * discarded with the generic az_instance_finalize */
	az_instance_init_by_type(hmap, az_hash_map_get_type());
	/* Key/value slots: sizes below 16 reserve a full 16-byte value, larger
	 * sizes are rounded up to a multiple of 16 */
	unsigned int key_cap = (key_size < AZ_PACKED_VALUE_MAX_SIZE) ? AZ_PACKED_VALUE_MAX_SIZE : ((key_size + 15) & ~(unsigned int) 15);
	unsigned int val_cap = (val_size < AZ_PACKED_VALUE_MAX_SIZE) ? AZ_PACKED_VALUE_MAX_SIZE : ((val_size + 15) & ~(unsigned int) 15);
	arikkei_return_val_if_fail((key_cap <= 0xfff0) && (val_cap <= 0xfff0), AZ_INVALID_VALUE);
	unsigned int key_offset = (unsigned int) sizeof(AZHashMapEntry);
	unsigned int val_offset = (key_offset + key_cap + 15) & ~(unsigned int) 15;
	/* The entry size has to stay a multiple of 16 (the entries are 16-aligned) */
	unsigned int entry_size = (val_offset + val_cap + 15) & ~(unsigned int) 15;
	hmap->hash = hash;
	hmap->equal = equal;
	hmap->key_type = key_type;
	hmap->val_type = val_type;
	hmap->seed = seed;
	hmap->key_offset = (uint16_t) key_offset;
	hmap->key_size = (uint16_t) key_cap;
	hmap->val_offset = (uint16_t) val_offset;
	hmap->val_size = (uint16_t) val_cap;
	hmap->entry_size = entry_size;
	hmap->root_size = root_size;
	hmap->allocated_size = allocated_size;
	hmap->free = (allocated_size > root_size) ? root_size : END;
	hmap->entries = allocate_entries(hmap, hmap->allocated_size, root_size);
	if (!hmap->entries) {
		hmap->root_size = 0;
		return AZ_OUT_OF_MEMORY;
	}
	return AZ_OK;
}

uint64_t
az_hash_map_get_seed (void)
{
	/* Placeholder until an az-wide random source feeds it */
	return 0;
}

AZHashMap *
az_hash_map_new (AZHashMapHashFunc hash, AZHashMapEqualFunc equal, unsigned int key_type, unsigned int val_type, unsigned int root_size, uint64_t seed, unsigned int key_size, unsigned int val_size)
{
	AZHashMap *hmap = (AZHashMap *) az_instance_new (az_hash_map_get_type ());
	if (!hmap) return NULL;
	if (hash_map_init (hmap, hash, equal, key_type, val_type, root_size, 3 * root_size, seed, key_size, val_size) != AZ_OK) {
		az_hash_map_unref (hmap);
		return NULL;
	}
	return hmap;
}

void
az_hash_map_unref (AZHashMap *hmap)
{
	az_reference_unref ((AZReferenceClass *) AZ_CLASS_FROM_TYPE (az_hash_map_get_type ()), (AZReference *) hmap);
}

static unsigned int
hmap_get_element_type (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst)
{
	AZHashMap *hmap = (AZHashMap *) coll_inst;
	return hmap->val_type;
}

static uint64_t
hmap_get_size (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst)
{
	AZHashMap *hmap = (AZHashMap *) coll_inst;
	return hmap->size;
}

static unsigned int
hmap_contains (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZImplementation *impl, const void *inst)
{
	AZHashMap *hmap = (AZHashMap *) coll_inst;
	return az_hash_map_contains_val(hmap, impl, inst);
}

static const AZImplementation *
hmap_get_iter (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, AZValue *iter)
{
	AZHashMap *hmap = (AZHashMap *) coll_inst;
	for (unsigned int root_idx = 0; root_idx < hmap->root_size; root_idx++) {
		AZHashMapEntry *root_entry = entry_ptr(hmap, hmap->entries, root_idx);
		if (root_entry->next != EMPTY) {
			iter->uint64_v = ((uint64_t) root_idx << 32) | root_idx;
			return &AZUint64Klass.impl;
		}
	}
	return NULL;
}

static const AZImplementation *
hmap_iter_next (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, AZValue *iter)
{
	AZHashMap *hmap = (AZHashMap *) coll_inst;
	uint32_t root_idx = (uint32_t) (iter->uint64_v >> 32);
	uint32_t pos = (uint32_t) iter->uint64_v;
	AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, pos);
	if (entry->next != END) {
		iter->uint64_v = ((uint64_t) root_idx << 32) | entry->next;
		return &AZUint64Klass.impl;
	}
	for (root_idx += 1; root_idx < hmap->root_size; root_idx++) {
		AZHashMapEntry *root_entry = entry_ptr(hmap, hmap->entries, root_idx);
		if (root_entry->next != EMPTY) {
			iter->uint64_v = ((uint64_t) root_idx << 32) | root_idx;
			return &AZUint64Klass.impl;
		}
	}
	return NULL;
}

static const AZImplementation *
hmap_get_element (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZValue *iter, AZValue *val, unsigned int size)
{
	AZHashMap *hmap = (AZHashMap *) coll_inst;
	uint32_t pos = (uint32_t) iter->uint64_v;
	AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, pos);
	{
		const AZImplementation *result;
		if (az_value_copy (entry->val_impl, &result, val, size, value_val(hmap, entry)) != AZ_OK) return NULL;
		return result;
	}
}

static unsigned int
hmap_get_key_type (const AZMapImplementation *map_impl, AZMap *map_inst)
{
	AZHashMap *hmap = (AZHashMap *) map_inst;
	return hmap->key_type;
}

static const AZImplementation *
hmap_get_key (const AZMapImplementation *map_impl, AZMap *map_inst, const AZValue *iter, AZValue *val, unsigned int size)
{
	AZHashMap *hmap = (AZHashMap *) map_inst;
	uint32_t pos = (uint32_t) iter->uint64_v;
	AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, pos);
	{
		const AZImplementation *result;
		if (az_value_copy (entry->key_impl, &result, val, size, key_val(hmap, entry)) != AZ_OK) return NULL;
		return result;
	};
}

static unsigned int
hmap_contains_key (const AZMapImplementation *map_impl, AZMap *map_inst, const AZImplementation *key_impl, const void *key_inst)
{
	AZHashMap *hmap = (AZHashMap *) map_inst;
	return az_hash_map_contains(hmap, key_impl, key_inst);
}

static const AZImplementation *
hmap_map_lookup (const AZMapImplementation *map_impl, AZMap *map_inst, const AZImplementation *key_impl, void *key_inst, AZValue *val, unsigned int size)
{
	AZHashMap *hmap = (AZHashMap *) map_inst;
	AZHashMapEntry *entry = lookup_entry(hmap, key_impl, key_inst);
	if (!entry) return NULL;
	const AZImplementation *el_impl;
	void *el_inst = value_inst(hmap, entry, &el_impl);
	const AZImplementation *val_impl;
	if (az_value_set(el_impl, &val_impl, val, size, el_inst) != AZ_OK) return NULL;
	return val_impl;
}

/* The map interface mutation verbs map onto the class insert/remove */
static int
hmap_map_set (const AZMapImplementation *map_impl, AZMap *map_inst, const AZImplementation *key_impl, void *key_inst, const AZImplementation *val_impl, void *val_inst)
{
	return az_hash_map_insert ((AZHashMap *) map_inst, key_impl, key_inst, val_impl, val_inst);
}

static int
hmap_map_remove (const AZMapImplementation *map_impl, AZMap *map_inst, const AZImplementation *key_impl, const void *key_inst)
{
	return az_hash_map_remove ((AZHashMap *) map_inst, key_impl, key_inst);
}

int
az_hash_map_insert(AZHashMap *hmap, const AZImplementation *key_impl, void *key, const AZImplementation *val_impl, void *val)
{
	arikkei_return_val_if_fail(hmap->root_size != 0, AZ_INVALID_VALUE);
	key = (void *) hmap_unbox(&key_impl, key);
	val = (void *) hmap_unbox(&val_impl, val);
	int fit = az_value_fits_type (key_impl, key, hmap->key_type);
	if (fit != AZ_OK) return fit;
	fit = az_value_fits_type (val_impl, val, hmap->val_type);
	if (fit != AZ_OK) return fit;
	uint64_t hash = hmap_hash(hmap, key_impl, key);
	unsigned int root_idx = hash % hmap->root_size;
	uint32_t hval = hash >> 32;
	AZHashMapEntry *root_entry = entry_ptr(hmap, hmap->entries, root_idx);
	if(root_entry->next == EMPTY) {
		int result = set_entry(hmap, root_entry, hval, END, key_impl, key, val_impl, val, 0);
		if (result != AZ_OK) return result;
		hmap->size += 1;
		return AZ_OK;
	}
	if ((root_entry->hval == hval) && elem_is_equal(hmap, root_entry, key_impl, key)) {
		int result = set_entry(hmap, root_entry, hval, root_entry->next, NULL, NULL, val_impl, val, 1);
		if (result != AZ_OK) {
			/* The old content is released - drop the entry */
			az_hash_map_remove(hmap, key_impl, key);
			return result;
		}
		return AZ_OK;
	}
	unsigned int pos = root_entry->next;
	while (pos != END) {
		AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, pos);
		if ((entry->hval == hval) && elem_is_equal(hmap, entry, key_impl, key)) {
			int result = set_entry(hmap, entry, hval, entry->next, NULL, NULL, val_impl, val, 1);
			if (result != AZ_OK) {
				az_hash_map_remove(hmap, key_impl, key);
				return result;
			}
			return AZ_OK;
		}
		pos = entry->next;
	}
	if (hmap->free != END) {
		pos = hmap->free;
		AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, pos);
		hmap->free = entry->next;
		int result = set_entry(hmap, entry, hval, root_entry->next, key_impl, key, val_impl, val, 0);
		if (result != AZ_OK) {
			/* Put the slot back onto the free list */
			entry->next = hmap->free;
			hmap->free = pos;
			return result;
		}
		root_entry->next = pos;
		hmap->size += 1;
		return AZ_OK;
	}
	int result = reallocate (hmap, hmap->root_size << 1);
	if (result != AZ_OK) return result;
	return az_hash_map_insert(hmap, key_impl, key, val_impl, val);
}

int
az_hash_map_remove(AZHashMap *hmap, const AZImplementation *key_impl, const void *key)
{
	arikkei_return_val_if_fail(hmap->root_size != 0, AZ_INVALID_VALUE);
	key = hmap_unbox(&key_impl, key);
	int fit = az_value_fits_type (key_impl, key, hmap->key_type);
	if (fit != AZ_OK) return fit;
	uint64_t hash = hmap_hash(hmap, key_impl, key);
	unsigned int root_idx = hash % hmap->root_size;
	uint32_t hval = hash >> 32;
	AZHashMapEntry *root_entry = entry_ptr(hmap, hmap->entries, root_idx);
	if(root_entry->next == EMPTY) return AZ_NOT_FOUND;
	if ((root_entry->hval == hval) && elem_is_equal(hmap, root_entry, key_impl, key)) {
		clear_entry(hmap, root_entry);
		if (root_entry->next != END) {
			int pos = root_entry->next;
			AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, pos);
			memcpy(root_entry, entry, hmap->entry_size);
			entry->next = hmap->free;
			hmap->free = pos;
		} else {
			root_entry->next = EMPTY;
		}
		hmap->size -= 1;
		return AZ_OK;
	}
	AZHashMapEntry *prev_entry = root_entry;
	int pos = root_entry->next;
	while (pos != END) {
		AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, pos);
		if ((entry->hval == hval) && elem_is_equal(hmap, entry, key_impl, key)) {
			clear_entry(hmap, entry);
			prev_entry->next = entry->next;
			entry->next = hmap->free;
			hmap->free = pos;
			hmap->size -= 1;
			return AZ_OK;
		}
		prev_entry = entry;
		pos = entry->next;
	}
	return AZ_NOT_FOUND;
}

int
az_hash_map_clear(AZHashMap *hmap)
{
	arikkei_return_val_if_fail(hmap->root_size != 0, AZ_INVALID_VALUE);
	for (unsigned int root_idx = 0; root_idx < hmap->root_size; root_idx++) {
		AZHashMapEntry *root_entry = entry_ptr(hmap, hmap->entries, root_idx);
		if (root_entry->next == EMPTY) continue;
		clear_entry(hmap, root_entry);
		unsigned int pos = root_entry->next;
		root_entry->next = EMPTY;
		while (pos != END) {
			AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, pos);
			clear_entry(hmap, entry);
			pos = entry->next;
		}
	}
	for (unsigned int pos = hmap->root_size; pos < (hmap->allocated_size - 1); pos++) {
		AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, pos);
		entry->next = pos + 1;
	}
	AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, hmap->allocated_size - 1);
	entry->next = END;
	hmap->free = hmap->root_size;
	hmap->size = 0;
	return AZ_OK;
}

unsigned int
az_hash_map_contains(AZHashMap *hmap, const AZImplementation *key_impl, const void *key)
{
	arikkei_return_val_if_fail(hmap->root_size != 0, 0);
	key = hmap_unbox(&key_impl, key);
	if (az_value_fits_type (key_impl, key, hmap->key_type) != AZ_OK) return 0;
	return lookup_entry(hmap, key_impl, key) != NULL;
}

unsigned int
az_hash_map_contains_val(AZHashMap *hmap, const AZImplementation *val_impl, const void *val_inst)
{
	arikkei_return_val_if_fail(hmap->root_size != 0, 0);
	val_inst = hmap_unbox(&val_impl, val_inst);
	if (az_value_fits_type (val_impl, val_inst, hmap->val_type) != AZ_OK) return 0;
	for (unsigned int root_idx = 0; root_idx < hmap->root_size; root_idx++) {
		AZHashMapEntry *root_entry = entry_ptr(hmap, hmap->entries, root_idx);
		if (root_entry->next == EMPTY) continue;
		if (az_value_is_identical_to_inst(root_entry->val_impl, value_val(hmap, root_entry), val_impl, val_inst)) return 1;
		unsigned int pos = root_entry->next;
		while (pos != END) {
			AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, pos);
			if (az_value_is_identical_to_inst(entry->val_impl, value_val(hmap, entry), val_impl, val_inst)) return 1;
			pos = entry->next;
		}
	}
	return 0;
}

const void *
az_hash_map_lookup(AZHashMap *hmap, const AZImplementation *key_impl, const void *key)
{
	arikkei_return_val_if_fail(hmap->root_size != 0, NULL);
	key = hmap_unbox(&key_impl, key);
	if (az_value_fits_type (key_impl, key, hmap->key_type) != AZ_OK) return NULL;
	AZHashMapEntry *entry = lookup_entry(hmap, key_impl, key);
	if (!entry) return NULL;
	const AZImplementation *val_impl;
	return value_inst(hmap, entry, &val_impl);
}

int
az_hash_map_forall (AZHashMap *hmap, int (* forall) (const AZImplementation *key_impl, const void *key_inst, const AZImplementation *val_impl, const void *val_inst, void *data), void *data)
{
	arikkei_return_val_if_fail(hmap->root_size != 0, AZ_INVALID_VALUE);
	for (unsigned int root_idx = 0; root_idx < hmap->root_size; root_idx++) {
		AZHashMapEntry *root_entry = entry_ptr(hmap, hmap->entries, root_idx);
		if (root_entry->next == EMPTY) continue;
		const AZImplementation *key_el_impl, *val_el_impl;
		void *key_el_inst = key_inst(hmap, root_entry, &key_el_impl);
		void *val_el_inst = value_inst(hmap, root_entry, &val_el_impl);
		int result = forall(key_el_impl, key_el_inst, val_el_impl, val_el_inst, data);
		if (result) return result;
		unsigned int pos = root_entry->next;
		while (pos != END) {
			AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, pos);
			key_el_inst = key_inst(hmap, entry, &key_el_impl);
			val_el_inst = value_inst(hmap, entry, &val_el_impl);
			result = forall(key_el_impl, key_el_inst, val_el_impl, val_el_inst, data);
			if (result) return result;
			pos = entry->next;
		}
	}
	return AZ_OK;
}

int
az_hash_map_remove_all (AZHashMap *hmap, unsigned int (*remove) (const AZImplementation *key_impl, const void *key_inst, const AZImplementation *val_impl, const void *val_inst, void *data), void *data)
{
	arikkei_return_val_if_fail(hmap->root_size != 0, AZ_INVALID_VALUE);
	unsigned int n_removed = 0;
	for (unsigned int root_idx = 0; root_idx < hmap->root_size; root_idx++) {
		AZHashMapEntry *root_entry = entry_ptr(hmap, hmap->entries, root_idx);
		if (root_entry->next == EMPTY) continue;
		unsigned int pos = root_entry->next;
		AZHashMapEntry *prev;
		const AZImplementation *key_el_impl, *val_el_impl;
		void *key_el_inst = key_inst(hmap, root_entry, &key_el_impl);
		void *val_el_inst = value_inst(hmap, root_entry, &val_el_impl);
		if (remove(key_el_impl, key_el_inst, val_el_impl, val_el_inst, data)) {
			clear_entry(hmap, root_entry);
			root_entry->next = EMPTY;
			hmap->size -= 1;
			n_removed += 1;
			prev = NULL;
		} else {
			prev = root_entry;
		}
		while (pos != END) {
			AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, pos);
			unsigned int next = entry->next;
			const AZImplementation *key_el_impl, *val_el_impl;
			void *key_el_inst = key_inst(hmap, entry, &key_el_impl);
			void *val_el_inst = value_inst(hmap, entry, &val_el_impl);
			if (remove(key_el_impl, key_el_inst, val_el_impl, val_el_inst, data)) {
				clear_entry(hmap, entry);
				entry->next = hmap->free;
				hmap->free = pos;
				if (prev) prev->next = next;
				hmap->size -= 1;
				n_removed += 1;
			} else {
				if (!prev) {
					memcpy(root_entry, entry, hmap->entry_size);
					prev = root_entry;
					entry->next = hmap->free;
					hmap->free = pos;
				} else {
					prev = entry;
				}
			}
			pos = next;
		}
	}
	return n_removed;
}

static AZHashMapEntry *
allocate_entries(const AZHashMap *hmap, unsigned int size, unsigned int root_size)
{
	AZHashMapEntry *entries = aligned_alloc (16, size * hmap->entry_size);
	if (!entries) return NULL;
    memset(entries, 0, size * hmap->entry_size);
    for (unsigned int i = root_size; i < size - 1; i++) {
        *((unsigned int *) ((char *) entries + i * hmap->entry_size)) = i + 1;
    }
    /* With size == root_size every slot is a bucket root - no free-list tail */
    if (size > root_size) {
        *((unsigned int *) ((char *) entries + (size - 1) * hmap->entry_size)) = END;
    }
	return entries;
}

static int
reallocate (AZHashMap *hmap, unsigned int new_root_size)
{
	unsigned int new_size = 3 * new_root_size;
	AZHashMapEntry *new_entries =  allocate_entries(hmap, new_size, new_root_size);
	if (!new_entries) return AZ_OUT_OF_MEMORY;
	unsigned int new_free = new_root_size;
	for (unsigned int root_idx = 0; root_idx < hmap->root_size; root_idx++) {
		AZHashMapEntry *root_entry = entry_ptr(hmap, hmap->entries, root_idx);
		if(root_entry->next == EMPTY) continue;
		unsigned int pos = root_idx;
		do {
			AZHashMapEntry *entry = entry_ptr(hmap, hmap->entries, pos);
			unsigned int new_root_idx = elem_hash(hmap, entry) % new_root_size;
			AZHashMapEntry *new_root_entry = entry_ptr(hmap, new_entries, new_root_idx);
			if (new_root_entry->next == EMPTY) {
				memcpy(new_root_entry, entry, hmap->entry_size);
				new_root_entry->next = END;
			} else {
				unsigned int new_next = new_root_entry->next;
				new_root_entry->next = new_free;
				AZHashMapEntry *new_entry = entry_ptr(hmap, new_entries, new_free);
				new_free = new_entry->next;
				memcpy(new_entry, entry, hmap->entry_size);
				new_entry->next = new_next;
			}
			pos = entry->next;
		} while (pos != END);
	}
	aligned_free (hmap->entries);
	hmap->root_size = new_root_size;
	hmap->allocated_size = new_size;
	hmap->free = new_free;
	hmap->entries = new_entries;
	return AZ_OK;
}
