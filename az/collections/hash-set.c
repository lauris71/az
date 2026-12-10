#define __AZ_HASH_SET_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016-2026
*/

#include <stdlib.h>
#include <stddef.h>
#include <string.h>

#include <arikkei/arikkei-iolib.h>
#include <az/base.h>
#include <az/boxed-value.h>
#include <az/extend.h>
#include <az/signature.h>
#include <az/value.h>
#include <az/packed-value.h>

#include "hash-set.h"

struct _AZHashSetEntry {
    uint32_t next;
	uint32_t hval;
	const AZImplementation *el_impl;
};

#define EMPTY 0
#define END 1

/* The API accepts boxed values and unboxes them transparently (boxed interfaces
 * are opaque block values and are left alone) */
static const void *
hset_unbox (const AZImplementation **impl, const void *inst)
{
	if (inst && (*impl == AZ_BOXED_VALUE_IMPL)) {
		const AZBoxedValue *boxed = (const AZBoxedValue *) inst;
		*impl = (const AZImplementation *) boxed->klass;
		return &boxed->val;
	}
	return inst;
}

static AZHashSetEntry *
entry_ptr(const AZHashSet *hset, AZHashSetEntry *entries, unsigned int pos)
{
	return (AZHashSetEntry *) ((char *) entries + pos * hset->entry_size);
}

static AZValue *
elem_val(const AZHashSet *hset, AZHashSetEntry *entry)
{
	return (AZValue *) ((char *) entry + hset->elem_offset);
}

static void *
elem_inst(const AZHashSet *hset, AZHashSetEntry *entry, const AZImplementation **el_impl)
{
	return az_value_get_inst(entry->el_impl, elem_val(hset, entry), el_impl);
}

static uint64_t
hset_hash(const AZHashSet *hset, const AZImplementation *impl, const void *inst) {
	if (hset->hash) return hset->hash(impl, inst, hset->seed);
	return az_instance_hash(impl, inst, hset->seed);
}

static uint64_t
elem_hash(const AZHashSet *hset, AZHashSetEntry *entry) {
	const AZImplementation *el_impl;
	void *el_inst = az_value_get_inst(entry->el_impl, elem_val(hset, entry), &el_impl);
	return hset_hash(hset, el_impl, el_inst);
}

static unsigned int
elem_is_equal(const AZHashSet *hset, AZHashSetEntry *entry, const AZImplementation *impl, const void *inst) {
	const AZImplementation *el_impl;
	void *el_inst = az_value_get_inst(entry->el_impl, elem_val(hset, entry), &el_impl);
	if (hset->equal) return hset->equal(impl, inst, el_impl, el_inst);
	return az_instance_is_identical(impl, inst, el_impl, el_inst);
}

static inline void
clear_entry(const AZHashSet *hset, AZHashSetEntry *entry)
{
    az_value_clear(entry->el_impl, elem_val(hset, entry));
}

static int
set_entry(const AZHashSet *hset, AZHashSetEntry *entry, uint32_t hval, uint32_t next, const AZImplementation *el_impl, void *el_inst)
{
	AZValue *dst = elem_val(hset, entry);
	/* Transparent with the slot bound: values that do not fit are boxed. The
	 * entry is only linked on success, so a failed set leaves it untouched */
	int result = az_value_set(el_impl, &entry->el_impl, dst, hset->elem_size, el_inst);
	if (result != AZ_OK) return result;
	entry->next = next;
	entry->hval = hval;
	return AZ_OK;
}

static void hset_class_init (AZHashSetClass *klass);
static void hset_instance_finalize (const AZHashSetClass *klass, AZHashSet *hset);

static unsigned int hset_get_element_type (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst);
static uint64_t hset_get_size(const AZCollectionImplementation *coll_impl, AZCollection *coll_inst);
static unsigned int hset_contains (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZImplementation *impl, const void *inst);
static const AZImplementation *hset_get_iter (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, AZValue *iter);
static const AZImplementation *hset_iter_next (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, AZValue *iter);
static const AZImplementation *hset_get_element (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZValue *iter, AZValue *val, unsigned int size);
static int hset_set_add (const AZSetImplementation *set_impl, AZSet *set_inst, const AZImplementation *el_impl, void *el_inst);
static int hset_set_remove (const AZSetImplementation *set_impl, AZSet *set_inst, const AZImplementation *el_impl, const void *el_inst);

static unsigned int hset_type = 0;
static AZHashSetClass *hset_class;

static uint32_t hset_get_signature (const AZImplementation *impl, const void *inst);

/* hash-set<E> implements set<E>: the interface's params as indices into own
 * params; the instance-side signature is answered from the runtime element
 * type (instances of one class carry different instantiations) */
static const uint8_t hset_iface_maps[1] = { 0 };
static const uint8_t hset_iface_map_off[1] = { 0 };
static const AZClassGenerics hset_generics = {
	.n_params = 1,
	.iface_maps = hset_iface_maps,
	.iface_map_off = hset_iface_map_off,
	.get_signature = hset_get_signature,
};

static int hash_set_init(AZHashSet *hset, AZHashSetHashFunc hash, AZHashSetEqualFunc equal, unsigned int el_type, unsigned int root_size, unsigned int allocated_size, uint64_t seed, unsigned int elem_size);

static AZHashSetEntry *
hset_allocate_entries(const AZHashSet *hset, unsigned int size, unsigned int root_size)
{
	AZHashSetEntry *entries = (AZHashSetEntry *) arikkei_aligned_alloc (16, size * hset->entry_size);
	if (!entries) return NULL;
    memset(entries, 0, size * hset->entry_size);
    for (unsigned int i = root_size; i < size - 1; i++) {
        *((unsigned int *) ((char *) entries + i * hset->entry_size)) = i + 1;
    }
    /* With size == root_size every slot is a bucket root - no free-list tail */
    if (size > root_size) {
        *((unsigned int *) ((char *) entries + (size - 1) * hset->entry_size)) = END;
    }
	return entries;
}

static int
hset_reallocate(AZHashSet *hset, unsigned int new_root_size)
{
	unsigned int new_size = 3 * new_root_size;
	AZHashSetEntry *new_entries =  hset_allocate_entries(hset, new_size, new_root_size);
	if (!new_entries) return AZ_OUT_OF_MEMORY;
	unsigned int new_free = new_root_size;
	for (unsigned int hval = 0; hval < hset->root_size; hval++) {
		AZHashSetEntry *root_entry = entry_ptr(hset, hset->entries, hval);
		if(root_entry->next == EMPTY) continue;
		unsigned int pos = hval;
		do {
			AZHashSetEntry *entry = entry_ptr(hset, hset->entries, pos);
			uint64_t new_hash = elem_hash(hset, entry);
			uint32_t new_root_idx = new_hash % new_root_size;
			AZHashSetEntry *new_root_entry = entry_ptr(hset, new_entries, new_root_idx);
			if (new_root_entry->next == EMPTY) {
				memcpy(new_root_entry, entry, hset->entry_size);
				new_root_entry->next = END;
			} else {
				unsigned int new_next = new_root_entry->next;
				new_root_entry->next = new_free;
				AZHashSetEntry *new_entry = entry_ptr(hset, new_entries, new_free);
				new_free = new_entry->next;
				memcpy(new_entry, entry, hset->entry_size);
				new_entry->next = new_next;
			}
			pos = entry->next;
		} while (pos != END);
	}
	arikkei_aligned_free (hset->entries);
	hset->root_size = new_root_size;
	hset->allocated_size = new_size;
	hset->free = new_free;
	hset->entries = new_entries;
	return AZ_OK;
}

unsigned int
az_hash_set_get_type (void)
{
	unsigned int t = AZ_TYPE_READ(hset_type);
	if (t) return t;
	AZ_TYPES_LOCK();
	if (!hset_type) {
		hset_class = (AZHashSetClass *) az_register_type (&hset_type, (const unsigned char *) "AZHashSet", AZ_TYPE_REFERENCE,
			sizeof(AZHashSetClass), sizeof(AZHashSet), AZ_FLAG_FINAL | AZ_FLAG_ZERO_MEMORY,
			1, 2,
			(void (*) (AZClass *)) hset_class_init,
            NULL,
            (void (*) (const AZImplementation *, void *)) hset_instance_finalize);
	}
	t = hset_type;
	AZ_TYPES_UNLOCK();
	return t;
}

/* The hidden-receiver constructor: the receiver typecode carries the element
 * type parameter. The same handler serves both arities - new() reserves
 * nothing beyond the minimum, new(expected) never reallocates for up to
 * expected items (worst case all in one bucket: one root slot + expected - 1
 * chain nodes, so the entry array is root_size + expected - 1). */
static int
hset_new_method (unsigned int n_args, AZStoreElement *args, AZValue *data,
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (n_args < 1 || n_args > 2 || !args[0].impl) return AZ_INVALID_VALUE;
	const AZSignature *q = az_signature_from_type (args[0].uint32_v);
	if (!q || q->n_params != 1) return AZ_INVALID_TYPE;
	unsigned int root_size = 3;
	unsigned int allocated_size = 3;
	if (n_args == 2) {
		int64_t expected = args[1].int64_v;
		if ((expected < 0) || ((uint64_t) expected > 0x7fffffff)) return AZ_INVALID_VALUE;
		root_size = (unsigned int) expected / 3;
		if (root_size < 3) root_size = 3;
		allocated_size = root_size + (unsigned int) ((expected > 0) ? expected - 1 : 0);
	}
	AZHashSet *hset = (AZHashSet *) az_instance_new (az_hash_set_get_type ());
	if (!hset) return AZ_OUT_OF_MEMORY;
	if (hash_set_init (hset, NULL, NULL, q->params[0], root_size, allocated_size, az_hash_set_get_seed (), 0) != AZ_OK) {
		az_hash_set_unref (hset);
		return AZ_OUT_OF_MEMORY;
	}
	*ret_impl = AZ_IMPL_FROM_TYPE (az_hash_set_get_type ());
	ret_val->reference = &hset->reference;
	return AZ_OK;
}

static void
hset_class_init (AZHashSetClass *klass)
{
	az_class_declare_interface((AZClass *) klass, 0, AZ_TYPE_SET, offsetof(AZHashSetClass,set_impl), 0);
	((AZClass *) klass)->generic_idx = (uint16_t) az_register_generics (&hset_generics);
	/* new() / new(expected) : (type[, expected]) -> hash-set<E> -
	 * hidden-receiver constructors sharing one handler (arity distinguishes).
	 * The own signature interns through the class under construction. */
	uint32_t ret_type = az_signature_get_type_self ((AZClass *) klass, 0, 1, (const uint32_t[]) { AZ_TYPE_VAR (0) });
	const AZFunctionSignature *new_sig = az_function_signature_new (0, ret_type, 1, (const unsigned int[]) { AZ_TYPE_UINT32 });
	az_class_define_specialized_method ((AZClass *) klass, 0, (const unsigned char *) "new", new_sig, hset_new_method);
	const AZFunctionSignature *new_expected_sig = az_function_signature_new (0, ret_type, 2, (const unsigned int[]) { AZ_TYPE_UINT32, AZ_TYPE_INT64 });
	az_class_define_specialized_method ((AZClass *) klass, 1, (const unsigned char *) "new", new_expected_sig, hset_new_method);
	klass->set_impl.collection_impl.get_element_type = hset_get_element_type;
	klass->set_impl.collection_impl.get_size = hset_get_size;
	klass->set_impl.collection_impl.contains = hset_contains;
	klass->set_impl.collection_impl.get_iterator = hset_get_iter;
	klass->set_impl.collection_impl.iterator_next = hset_iter_next;
	klass->set_impl.collection_impl.get_element = hset_get_element;
	klass->set_impl.add = hset_set_add;
	klass->set_impl.remove = hset_set_remove;
}

/* The instantiation hash-set<E> interned from the instance's runtime element
 * type; 0 before az_hash_set_new has set it */
static uint32_t
hset_get_signature (const AZImplementation *impl, const void *inst)
{
	const AZHashSet *hset = (const AZHashSet *) inst;
	if (!hset->elem_type) return 0;
	uint32_t params[1] = { hset->elem_type };
	return az_signature_get_type (az_hash_set_get_type (), 0, 1, params);
}

/* The set interface mutation verbs map onto the class insert/remove */
static int
hset_set_add (const AZSetImplementation *set_impl, AZSet *set_inst, const AZImplementation *el_impl, void *el_inst)
{
	return az_hash_set_insert ((AZHashSet *) set_inst, el_impl, el_inst);
}

static int
hset_set_remove (const AZSetImplementation *set_impl, AZSet *set_inst, const AZImplementation *el_impl, const void *el_inst)
{
	return az_hash_set_remove ((AZHashSet *) set_inst, el_impl, el_inst);
}

static void
hset_instance_finalize (const AZHashSetClass *klass, AZHashSet *hset)
{
	for (unsigned int i = 0; i < hset->root_size; i++) {
		AZHashSetEntry *root_entry = entry_ptr(hset, hset->entries, i);
		if (root_entry->next == EMPTY) continue;
		clear_entry(hset, root_entry);
		unsigned int pos = root_entry->next;
		while (pos != END) {
			AZHashSetEntry *entry = entry_ptr(hset, hset->entries, pos);
			clear_entry(hset, entry);
			pos = entry->next;
		}
	}
    arikkei_aligned_free(hset->entries);
}

static int
hash_set_init(AZHashSet *hset, AZHashSetHashFunc hash, AZHashSetEqualFunc equal, unsigned int el_type, unsigned int root_size, unsigned int allocated_size, uint64_t seed, unsigned int elem_size)
{
	arikkei_return_val_if_fail(hset != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail(el_type, AZ_INVALID_VALUE);
	arikkei_return_val_if_fail(root_size > 1, AZ_INVALID_VALUE);
	/* The custom init frontend (the generic init takes no arguments); the
	 * instance is discarded with the generic az_instance_finalize */
	az_instance_init_by_type(hset, az_hash_set_get_type());
	/* Element slot: sizes below 16 reserve a full 16-byte value, larger sizes
	 * are rounded up to a multiple of 16 */
	unsigned int elem_capacity = (elem_size < AZ_PACKED_VALUE_MAX_SIZE) ? AZ_PACKED_VALUE_MAX_SIZE : ((elem_size + 15) & ~(unsigned int) 15);
	arikkei_return_val_if_fail(elem_capacity <= 0xfff0, AZ_INVALID_VALUE);
	hset->hash = hash;
	hset->equal = equal;
	hset->elem_type = el_type;
	hset->seed = seed;
	hset->elem_offset = (uint16_t) sizeof(AZHashSetEntry);
	hset->elem_size = (uint16_t) elem_capacity;
	hset->entry_size = hset->elem_offset + elem_capacity;
	hset->root_size = root_size;
	hset->allocated_size = allocated_size;
	hset->free = (allocated_size > root_size) ? root_size : END;
	hset->entries = hset_allocate_entries(hset, hset->allocated_size, root_size);
	if (!hset->entries) {
		hset->root_size = 0;
		return AZ_OUT_OF_MEMORY;
	}
	return AZ_OK;
}

uint64_t
az_hash_set_get_seed (void)
{
	/* Placeholder until an az-wide random source feeds it */
	return 0;
}

AZHashSet *
az_hash_set_new (AZHashSetHashFunc hash, AZHashSetEqualFunc equal, unsigned int el_type, unsigned int root_size, uint64_t seed, unsigned int elem_size)
{
	AZHashSet *hset = (AZHashSet *) az_instance_new (az_hash_set_get_type ());
	if (!hset) return NULL;
	if (hash_set_init (hset, hash, equal, el_type, root_size, 3 * root_size, seed, elem_size) != AZ_OK) {
		az_hash_set_unref (hset);
		return NULL;
	}
	return hset;
}

void
az_hash_set_unref (AZHashSet *hset)
{
	az_reference_unref ((AZReferenceClass *) AZ_CLASS_FROM_TYPE (az_hash_set_get_type ()), (AZReference *) hset);
}

static unsigned int
hset_get_element_type (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst)
{
	AZHashSet *hset = (AZHashSet *) coll_inst;
	return hset->elem_type;
}

static uint64_t
hset_get_size(const AZCollectionImplementation *coll_impl, AZCollection *coll_inst)
{
	AZHashSet *hset = (AZHashSet *) coll_inst;
	return hset->size;
}

static unsigned int
hset_contains (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZImplementation *impl, const void *inst)
{
	AZHashSet *hset = (AZHashSet *) coll_inst;
	arikkei_return_val_if_fail(hset->root_size != 0, 0);
	return az_hash_set_contains(hset, impl, inst);
}

static const AZImplementation *
hset_get_iter (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, AZValue *iter)
{
	AZHashSet *hset = (AZHashSet *) coll_inst;
	arikkei_return_val_if_fail(hset->root_size != 0, NULL);
	for (unsigned int hval = 0; hval < hset->root_size; hval++) {
		AZHashSetEntry *root_entry = entry_ptr(hset, hset->entries, hval);
		if (root_entry->next != EMPTY) {
			iter->uint64_v = ((uint64_t) hval << 32) | hval;
			return &AZUint64Klass.impl;
		}
	}
	return NULL;
}

static const AZImplementation *
hset_iter_next (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, AZValue *iter)
{
	AZHashSet *hset = (AZHashSet *) coll_inst;
	arikkei_return_val_if_fail(hset->root_size != 0, NULL);
	uint32_t root_idx = (uint32_t) (iter->uint64_v >> 32);
	uint32_t pos = (uint32_t) iter->uint64_v;
	AZHashSetEntry *entry = entry_ptr(hset, hset->entries, pos);
	if (entry->next != END) {
		iter->uint64_v = ((uint64_t) root_idx << 32) | entry->next;
		return &AZUint64Klass.impl;
	}
	for (root_idx += 1; root_idx < hset->root_size; root_idx++) {
		AZHashSetEntry *root_entry = entry_ptr(hset, hset->entries, root_idx);
		if (root_entry->next != EMPTY) {
			iter->uint64_v = ((uint64_t) root_idx << 32) | root_idx;
			return &AZUint64Klass.impl;
		}
	}
	return NULL;
}

static const AZImplementation *
hset_get_element (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZValue *iter, AZValue *val, unsigned int size)
{
	AZHashSet *hset = (AZHashSet *) coll_inst;
	arikkei_return_val_if_fail(hset->root_size != 0, NULL);
	uint32_t pos = (uint32_t) iter->uint64_v;
	AZHashSetEntry *entry = entry_ptr(hset, hset->entries, pos);
	const AZImplementation *result;
	if (az_value_copy(entry->el_impl, &result, val, size, elem_val(hset, entry)) != AZ_OK) return NULL;
	return result;
}

int
az_hash_set_insert(AZHashSet *hset, const AZImplementation *impl, void *inst)
{
	arikkei_return_val_if_fail(hset->root_size != 0, AZ_INVALID_VALUE);
	inst = (void *) hset_unbox(&impl, inst);
	int fit = az_value_fits_type (impl, inst, hset->elem_type);
	if (fit != AZ_OK) return fit;
	uint64_t hash = hset_hash(hset, impl, inst);
	uint32_t root_idx = hash % hset->root_size;
	uint32_t hval = hash >> 32;
	AZHashSetEntry *root_entry = entry_ptr(hset, hset->entries, root_idx);
	if(root_entry->next == EMPTY) {
		int result = set_entry(hset, root_entry, hval, END, impl, inst);
		if (result != AZ_OK) return result;
		hset->size += 1;
		return AZ_OK;
	}
	if ((root_entry->hval == hval) && elem_is_equal(hset, root_entry, impl, inst)) {
		return AZ_OK;
	}
	unsigned int pos = root_entry->next;
	while (pos != END) {
		AZHashSetEntry *entry = entry_ptr(hset, hset->entries, pos);
		if ((entry->hval == hval) && elem_is_equal(hset, entry, impl, inst)) {
			return AZ_OK;
		}
		pos = entry->next;
	}
	if (hset->free != END) {
		pos = hset->free;
		AZHashSetEntry *entry = entry_ptr(hset, hset->entries, pos);
		hset->free = entry->next;
		int result = set_entry(hset, entry, hval, root_entry->next, impl, inst);
		if (result != AZ_OK) {
			/* Put the slot back onto the free list */
			entry->next = hset->free;
			hset->free = pos;
			return result;
		}
		root_entry->next = pos;
		hset->size += 1;
		return AZ_OK;
	}
	int result = hset_reallocate (hset, hset->root_size << 1);
	if (result != AZ_OK) return result;
	return az_hash_set_insert(hset, impl, inst);
}

int
az_hash_set_remove(AZHashSet *hset, const AZImplementation *impl, const void *inst)
{
	arikkei_return_val_if_fail(hset->root_size != 0, AZ_INVALID_VALUE);
	inst = hset_unbox(&impl, inst);
	int fit = az_value_fits_type (impl, inst, hset->elem_type);
	if (fit != AZ_OK) return fit;
	uint64_t hash = hset_hash(hset, impl, inst);
	uint32_t root_idx = hash % hset->root_size;
	uint32_t hval = hash >> 32;
	AZHashSetEntry *root_entry = entry_ptr(hset, hset->entries, root_idx);
	if(root_entry->next == EMPTY) return AZ_NOT_FOUND;
	if ((root_entry->hval == hval) && elem_is_equal(hset, root_entry, impl, inst)) {
		clear_entry(hset, root_entry);
		if (root_entry->next != END) {
			int pos = root_entry->next;
			AZHashSetEntry *entry = entry_ptr(hset, hset->entries, pos);
			memcpy(root_entry, entry, hset->entry_size);
			entry->next = hset->free;
			hset->free = pos;
		} else {
			root_entry->next = EMPTY;
		}
		hset->size -= 1;
		return AZ_OK;
	}
	AZHashSetEntry *prev_entry = root_entry;
	int pos = root_entry->next;
	while (pos != END) {
		AZHashSetEntry *entry = entry_ptr(hset, hset->entries, pos);
		if ((entry->hval == hval) && elem_is_equal(hset, entry, impl, inst)) {
			clear_entry(hset, entry);
			prev_entry->next = entry->next;
			entry->next = hset->free;
			hset->free = pos;
			hset->size -= 1;
			return AZ_OK;
		}
		prev_entry = entry;
		pos = entry->next;
	}
	return AZ_NOT_FOUND;
}

int
az_hash_set_clear(AZHashSet *hset)
{
	arikkei_return_val_if_fail(hset->root_size != 0, AZ_INVALID_VALUE);
	for (unsigned int hval = 0; hval < hset->root_size; hval++) {
		AZHashSetEntry *root_entry = entry_ptr(hset, hset->entries, hval);
		if (root_entry->next == EMPTY) continue;
		clear_entry(hset, root_entry);
		unsigned int pos = root_entry->next;
		root_entry->next = EMPTY;
		while (pos != END) {
			AZHashSetEntry *entry = entry_ptr(hset, hset->entries, pos);
			clear_entry(hset, entry);
			pos = entry->next;
		}
	}
	for (unsigned int pos = hset->root_size; pos < (hset->allocated_size - 1); pos++) {
		AZHashSetEntry *entry = entry_ptr(hset, hset->entries, pos);
		entry->next = pos + 1;
	}
	AZHashSetEntry *entry = entry_ptr(hset, hset->entries, hset->allocated_size - 1);
	entry->next = END;
	hset->free = hset->root_size;
	hset->size = 0;
	return AZ_OK;
}

unsigned int
az_hash_set_contains(AZHashSet *hset, const AZImplementation *impl, const void *inst)
{
	arikkei_return_val_if_fail(hset->root_size != 0, 0);
	inst = hset_unbox(&impl, inst);
	if (az_value_fits_type (impl, inst, hset->elem_type) != AZ_OK) return 0;
	uint64_t hash = hset_hash(hset, impl, inst);
	uint32_t root_idx = hash % hset->root_size;
	uint32_t hval = hash >> 32;
	AZHashSetEntry *entry = entry_ptr(hset, hset->entries, root_idx);
	if (entry->next == EMPTY) return 0;
	if ((entry->hval == hval) && elem_is_equal(hset, entry, impl, inst)) return 1;
	for (uint32_t pos = entry->next; pos != END; pos = entry->next) {
		entry = entry_ptr(hset, hset->entries, pos);
		if ((entry->hval == hval) && elem_is_equal(hset, entry, impl, inst)) return 1;
	}
	return 0;
}

int
az_hash_set_forall(AZHashSet *hset, int (* forall) (const AZImplementation *el_impl, const void *el_inst, void *data), void *data)
{
	arikkei_return_val_if_fail(hset->root_size != 0, AZ_INVALID_VALUE);
	for (unsigned int hval = 0; hval < hset->root_size; hval++) {
		AZHashSetEntry *root_entry = entry_ptr(hset, hset->entries, hval);
		if (root_entry->next == EMPTY) continue;
		const AZImplementation *el_impl;
		void *el_inst = elem_inst(hset, root_entry, &el_impl);
		int result = forall(el_impl, el_inst, data);
		if (result) return result;
		unsigned int pos = root_entry->next;
		while (pos != END) {
			AZHashSetEntry *entry = entry_ptr(hset, hset->entries, pos);
			const AZImplementation *el_impl;
			void *el_inst = elem_inst(hset, entry, &el_impl);
			result = forall(el_impl, el_inst, data);
			if (result) return result;
			pos = entry->next;
		}
	}
	return AZ_OK;
}

int
az_hash_set_remove_all(AZHashSet *hset, unsigned int (*remove) (const AZImplementation *el_impl, const void *el_inst, void *data), void *data)
{
	arikkei_return_val_if_fail(hset->root_size != 0, AZ_INVALID_VALUE);
	unsigned int n_removed = 0;
	for (unsigned int hval = 0; hval < hset->root_size; hval++) {
		AZHashSetEntry *root_entry = entry_ptr(hset, hset->entries, hval);
		if (root_entry->next == EMPTY) continue;
		unsigned int pos = root_entry->next;
		AZHashSetEntry *prev;
		const AZImplementation *el_impl;
		void *el_inst = elem_inst(hset, root_entry, &el_impl);
		if (remove(el_impl, el_inst, data)) {
			clear_entry(hset, root_entry);
			root_entry->next = EMPTY;
			hset->size -= 1;
			n_removed += 1;
			prev = NULL;
		} else {
			prev = root_entry;
		}
		while (pos != END) {
			AZHashSetEntry *entry = entry_ptr(hset, hset->entries, pos);
			unsigned int next = entry->next;
			const AZImplementation *el_impl;
			void *el_inst = elem_inst(hset, entry, &el_impl);
			if (remove(el_impl, el_inst, data)) {
				clear_entry(hset, entry);
				entry->next = hset->free;
				hset->free = pos;
				if (prev) prev->next = next;
				hset->size -= 1;
				n_removed += 1;
			} else {
				if (!prev) {
					memcpy(root_entry, entry, hset->entry_size);
					prev = root_entry;
					entry->next = hset->free;
					hset->free = pos;
				} else {
					prev = entry;
				}
			}
			pos = next;
		}
	}
	return n_removed;
}
