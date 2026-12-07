#define __AZ_ARRAY_LIST_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016-2026
*/

#include <stdlib.h>
#include <string.h>

#include <arikkei/arikkei-utils.h>

#include <az/boxed-value.h>
#include <az/packed-value.h>
#include <az/private.h>
#include <az/extend.h>
#include <az/signature.h>

#include "array-list.h"

static void array_list_class_init (AZArrayListClass *klass);
static void array_list_finalize (AZArrayListClass *klass, AZArrayList *alist);

/* AZCollection implementation */
static unsigned int array_list_get_element_type (const AZCollectionImplementation *coll_impl, AZCollection *collection_inst);
static uint64_t array_list_get_size (const AZCollectionImplementation *coll_impl, AZCollection *collection_inst);
static unsigned int array_list_contains (const AZCollectionImplementation *collection_impl, AZCollection *collection_inst, const AZImplementation *impl, const void *inst);
/* AZList implementation */
static const AZImplementation *array_list_get_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, AZValue *val, unsigned int size);
static int array_list_set_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, const AZImplementation *impl, void *inst);
static int array_list_insert_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, const AZImplementation *impl, void *inst);
static int array_list_remove_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx);

AZArrayListClass *AZArrayListKlass = NULL;

static uint32_t array_list_get_signature (const AZImplementation *impl, const void *inst);

/* array-list<E> implements list<E>: the interface's params as indices into own
 * params; the instance-side signature is answered from the runtime element
 * type (instances of one class carry different instantiations) */
static const uint8_t alist_iface_maps[1] = { 0 };
static const uint8_t alist_iface_map_off[1] = { 0 };
static const AZClassGenerics alist_generics = {
	.n_params = 1,
	.iface_maps = alist_iface_maps,
	.iface_map_off = alist_iface_map_off,
	.get_signature = array_list_get_signature,
};

unsigned int
az_array_list_get_type (void)
{
	static unsigned int type = 0;
	unsigned int t = AZ_TYPE_READ(type);
	if (t) return t;
	AZ_TYPES_LOCK();
	if (!type) {
		az_register_type (&type, (const unsigned char *) "AZArrayList", AZ_TYPE_REFERENCE, sizeof (AZArrayListClass), sizeof (AZArrayList), AZ_FLAG_FINAL | AZ_FLAG_ZERO_MEMORY,
			1, 6,
			(void (*) (AZClass *)) array_list_class_init,
			NULL,
			(void (*) (const AZImplementation *, void *)) array_list_finalize);
		/* Registration nested inside another class construction is deferred - force it */
		AZArrayListKlass = (AZArrayListClass *) az_type_get_class (type);
	}
	t = type;
	AZ_TYPES_UNLOCK();
	return t;
}

static uint8_t *
entry_ptr (const AZArrayList *alist, unsigned int idx)
{
	return (uint8_t *) alist->entries + (size_t) idx * alist->entry_size;
}

static const AZImplementation **
entry_impl_ptr (const AZArrayList *alist, uint8_t *entry)
{
	return (const AZImplementation **) (void *) entry;
}

static AZValue *
entry_val (const AZArrayList *alist, uint8_t *entry)
{
	return (AZValue *) (entry + alist->entry_offset);
}

static unsigned int
entry_val_size (const AZArrayList *alist)
{
	return alist->entry_size - alist->entry_offset;
}

/* Unbox boxed values transparently (boxed interfaces stay opaque block values) */
static const void *
alist_unbox (const AZImplementation **impl, const void *inst)
{
	if (inst && (*impl == AZ_BOXED_VALUE_IMPL)) {
		const AZBoxedValue *boxed = (const AZBoxedValue *) inst;
		*impl = (const AZImplementation *) boxed->klass;
		return &boxed->val;
	}
	return inst;
}

static void
clear_entry (AZArrayList *alist, uint8_t *entry)
{
	az_value_clear (*entry_impl_ptr (alist, entry), entry_val (alist, entry));
}

/* Write into an unused or moved-from slot (no clear - the slot is stale bytes
 * after memmove and uninitialized garbage after growth) */
static int
set_entry (AZArrayList *alist, unsigned int idx, const AZImplementation *el_impl, void *el_inst)
{
	uint8_t *entry = entry_ptr (alist, idx);
	return az_value_set (el_impl, entry_impl_ptr (alist, entry), entry_val (alist, entry), entry_val_size (alist), el_inst);
}

/* Replace a live element (clears the old value first) */
static int
replace_entry (AZArrayList *alist, unsigned int idx, const AZImplementation *el_impl, void *el_inst)
{
	uint8_t *entry = entry_ptr (alist, idx);
	az_value_clear (*entry_impl_ptr (alist, entry), entry_val (alist, entry));
	return set_entry (alist, idx, el_impl, el_inst);
}

static int
grow_entries (AZArrayList *alist)
{
	unsigned int new_allocated = alist->allocated_size ? alist->allocated_size << 1 : AZArrayListKlass->default_size;
	void *nentries = realloc (alist->entries, (size_t) new_allocated * alist->entry_size);
	if (!nentries) return AZ_OUT_OF_MEMORY;
	alist->entries = nentries;
	alist->allocated_size = new_allocated;
	return AZ_OK;
}

int
az_array_list_reserve(AZArrayList *alist, unsigned int size)
{
	arikkei_return_val_if_fail(alist != NULL, AZ_NULL_VALUE);
	if (size <= alist->allocated_size) return AZ_OK;
	void *nentries = realloc (alist->entries, (size_t) size * alist->entry_size);
	arikkei_return_val_if_fail(nentries != NULL, AZ_OUT_OF_MEMORY);
	alist->entries = nentries;
	alist->allocated_size = size;
	return AZ_OK;
}

/* The hidden-receiver constructor: the receiver typecode carries the
 * element type parameter. The same handler serves both arities -
 * new() reserves nothing, new(initial_size) is the initial allocated size. */
static int
array_list_new_method (unsigned int n_args, AZStoreElement *args, AZValue *data,
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (n_args < 1 || n_args > 2 || !args[0].impl) return AZ_INVALID_VALUE;
	const AZSignature *q = az_signature_from_type (args[0].uint32_v);
	if (!q || !q->n_params) return AZ_INVALID_TYPE;
	AZArrayList *alist = az_array_list_new (q->params[0], 0);
	if (!alist) return AZ_OUT_OF_MEMORY;
	if (n_args == 2) {
		int64_t initial_size = args[1].int64_v;
		if ((initial_size < 0) || ((uint64_t) initial_size > 0x7fffffff)) {
			az_array_list_unref (alist);
			return AZ_INVALID_VALUE;
		}
		if (az_array_list_reserve (alist, (unsigned int) initial_size) != AZ_OK) {
			az_array_list_unref (alist);
			return AZ_OUT_OF_MEMORY;
		}
	}
	*ret_impl = AZ_IMPL_FROM_TYPE (az_array_list_get_type ());
	ret_val->reference = &alist->reference;
	return AZ_OK;
}

/* The instance methods: 'this' is the ordinary first argument (the source
 * syntax hides it) */
static int
array_list_insert_method (unsigned int n_args, AZStoreElement *args, AZValue *data,
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (n_args != 3 || !args[0].impl || !args[2].impl) return AZ_INVALID_VALUE;
	AZArrayList *alist = (AZArrayList *) args[0].block;
	int64_t pos = args[1].int64_v;
	if (pos < 0) return AZ_INVALID_VALUE;
	if ((uint64_t) pos > alist->size) return AZ_OUT_OF_BOUNDS;
	return az_array_list_insert (alist, (unsigned int) pos, args[2].impl, az_value_store_instance_at (args, 2, data));
}

static int
array_list_set_method (unsigned int n_args, AZStoreElement *args, AZValue *data,
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (n_args != 3 || !args[0].impl || !args[2].impl) return AZ_INVALID_VALUE;
	AZArrayList *alist = (AZArrayList *) args[0].block;
	int64_t pos = args[1].int64_v;
	if (pos < 0) return AZ_INVALID_VALUE;
	if ((uint64_t) pos >= alist->size) return AZ_OUT_OF_BOUNDS;
	return az_array_list_set_element (alist, (unsigned int) pos, args[2].impl, az_value_store_instance_at (args, 2, data));
}

static int
array_list_get_method (unsigned int n_args, AZStoreElement *args, AZValue *data,
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (n_args != 2 || !args[0].impl) return AZ_INVALID_VALUE;
	AZArrayList *alist = (AZArrayList *) args[0].block;
	int64_t pos = args[1].int64_v;
	if (pos < 0) return AZ_INVALID_VALUE;
	if ((uint64_t) pos >= alist->size) return AZ_OUT_OF_BOUNDS;
	AZValue val;
	const AZImplementation *impl = az_list_get_element (&AZArrayListKlass->list_impl, alist, (unsigned int) pos, &val, sizeof (val));
	if (!impl) return AZ_NOT_FOUND;
	return az_value_set (impl, ret_impl, ret_val, ret_size, &val);
}

static int
array_list_remove_method (unsigned int n_args, AZStoreElement *args, AZValue *data,
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (n_args != 2 || !args[0].impl) return AZ_INVALID_VALUE;
	AZArrayList *alist = (AZArrayList *) args[0].block;
	int64_t pos = args[1].int64_v;
	if (pos < 0) return AZ_INVALID_VALUE;
	if ((uint64_t) pos >= alist->size) return AZ_OUT_OF_BOUNDS;
	return az_array_list_remove (alist, (unsigned int) pos);
}

static void
array_list_class_init (AZArrayListClass *klass)
{
	az_class_declare_interface((AZClass *) klass, 0, AZ_TYPE_LIST, ARIKKEI_OFFSET(AZArrayListClass, list_impl), 0);
	((AZClass *) klass)->generic_idx = (uint16_t) az_register_generics (&alist_generics);
	/* new() / new(initial_size) : (type[, initial_size]) -> array-list<E> -
	 * hidden-receiver constructors sharing one handler (arity distinguishes).
	 * The own signature interns through the class under construction. */
	uint32_t ret_type = az_signature_get_type_self ((AZClass *) klass, 0, 1, (const uint32_t[]) { AZ_TYPE_VAR (0) });
	const AZFunctionSignature *new_sig = az_function_signature_new (0, ret_type, 1, (const unsigned int[]) { AZ_TYPE_UINT32 });
	az_class_define_specialized_method ((AZClass *) klass, 0, (const unsigned char *) "new", new_sig, array_list_new_method);
	const AZFunctionSignature *new_size_sig = az_function_signature_new (0, ret_type, 2, (const unsigned int[]) { AZ_TYPE_UINT32, AZ_TYPE_INT64 });
	az_class_define_specialized_method ((AZClass *) klass, 1, (const unsigned char *) "new", new_size_sig, array_list_new_method);
	/* Instance methods: 'this' is the ordinary first parameter (the source
	 * syntax hides it) */
	const AZFunctionSignature *insert_sig = az_function_signature_new_with_this (0, AZ_CLASS_TYPE ((AZClass *) klass), AZ_TYPE_NONE, 2, (const unsigned int[]) { AZ_TYPE_INT64, AZ_TYPE_VAR (0) });
	az_class_define_method ((AZClass *) klass, 2, (const unsigned char *) "insert", insert_sig, array_list_insert_method);
	const AZFunctionSignature *set_sig = az_function_signature_new_with_this (0, AZ_CLASS_TYPE ((AZClass *) klass), AZ_TYPE_NONE, 2, (const unsigned int[]) { AZ_TYPE_INT64, AZ_TYPE_VAR (0) });
	az_class_define_method ((AZClass *) klass, 3, (const unsigned char *) "set", set_sig, array_list_set_method);
	const AZFunctionSignature *get_sig = az_function_signature_new_with_this (0, AZ_CLASS_TYPE ((AZClass *) klass), AZ_TYPE_VAR (0), 1, (const unsigned int[]) { AZ_TYPE_INT64 });
	az_class_define_method ((AZClass *) klass, 4, (const unsigned char *) "get", get_sig, array_list_get_method);
	const AZFunctionSignature *remove_sig = az_function_signature_new_with_this (0, AZ_CLASS_TYPE ((AZClass *) klass), AZ_TYPE_NONE, 1, (const unsigned int[]) { AZ_TYPE_INT64 });
	az_class_define_method ((AZClass *) klass, 5, (const unsigned char *) "remove", remove_sig, array_list_remove_method);
	klass->list_impl.collection_impl.get_element_type = array_list_get_element_type;
	klass->list_impl.collection_impl.get_size = array_list_get_size;
	klass->list_impl.collection_impl.contains = array_list_contains;
	klass->list_impl.get_element = array_list_get_element;
	klass->list_impl.set_element = array_list_set_element;
	klass->list_impl.insert_element = array_list_insert_element;
	klass->list_impl.remove_element = array_list_remove_element;
	klass->default_size = 8;
}

/* The instantiation array-list<E> interned from the instance's runtime element
 * type; 0 before az_array_list_new has set it */
static uint32_t
array_list_get_signature (const AZImplementation *impl, const void *inst)
{
	const AZArrayList *alist = (const AZArrayList *) inst;
	if (!alist->elem_type) return 0;
	uint32_t params[1] = { alist->elem_type };
	return az_signature_get_type (az_array_list_get_type (), 0, 1, params);
}

static void
array_list_finalize (AZArrayListClass *klass, AZArrayList *alist)
{
	for (unsigned int i = 0; i < alist->size; i++) {
		clear_entry (alist, entry_ptr (alist, i));
	}
	free (alist->entries);
}

static int
array_list_init(AZArrayList *alist, unsigned int el_type, unsigned int elem_size)
{
	arikkei_return_val_if_fail(alist != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail(el_type, AZ_INVALID_VALUE);
	/* The custom init frontend (the generic init takes no arguments); the
	 * instance is discarded with the generic az_instance_finalize */
	az_instance_init_by_type(alist, az_array_list_get_type());
	/* Entry layout is computed here, never caller-supplied. The payload sits
	 * at entry_offset and is 8-aligned in the compact 24-byte entry iff every
	 * stored value needs at most 8-byte alignment. */
	const AZClass *el_class = AZ_CLASS_FROM_TYPE(el_type);
	unsigned int align_mask;
	if (AZ_CLASS_IS_BLOCK(el_class)) {
		/* The stored value is the block pointer */
		align_mask = sizeof (void *) - 1;
	} else if (el_class->impl.flags & AZ_FLAG_FINAL) {
		align_mask = el_class->alignment;
	} else {
		/* Non-final value types: subtypes may require up to 16-byte alignment */
		align_mask = 15;
	}
	unsigned int align = align_mask + 1;
	if (align < 8) align = 8;
	/* Element slot: sizes below 16 reserve a full 16-byte value, larger sizes
	 * are rounded up to a multiple of 16 */
	unsigned int elem_capacity = (elem_size < AZ_PACKED_VALUE_MAX_SIZE) ? AZ_PACKED_VALUE_MAX_SIZE : ((elem_size + 15) & ~(unsigned int) 15);
	if (elem_capacity & (align - 1)) elem_capacity = (elem_capacity + align - 1) & ~(align - 1);
	arikkei_return_val_if_fail(elem_capacity <= 0xfff0, AZ_INVALID_VALUE);
	alist->elem_type = el_type;
	alist->entry_offset = (uint16_t) align;
	alist->entry_size = align + elem_capacity;
	return AZ_OK;
}

AZArrayList *
az_array_list_new (unsigned int el_type, unsigned int elem_size)
{
	AZArrayList *alist = (AZArrayList *) az_instance_new (az_array_list_get_type ());
	if (!alist) return NULL;
	if (array_list_init (alist, el_type, elem_size) != AZ_OK) {
		az_array_list_unref (alist);
		return NULL;
	}
	return alist;
}

void
az_array_list_unref (AZArrayList *alist)
{
	az_reference_unref ((AZReferenceClass *) AZ_CLASS_FROM_TYPE (az_array_list_get_type ()), (AZReference *) alist);
}

static unsigned int
array_list_get_element_type(const AZCollectionImplementation *coll_impl, AZCollection *collection_inst)
{
	AZArrayList *alist = (AZArrayList *) collection_inst;
	return alist->elem_type;
}

static uint64_t
array_list_get_size (const AZCollectionImplementation *coll_impl, AZCollection *collection_inst)
{
	AZArrayList *alist = (AZArrayList *) collection_inst;
	return alist->size;
}

static unsigned int
array_list_contains (const AZCollectionImplementation *coll_impl, AZCollection *collection_inst, const AZImplementation *impl, const void *inst)
{
	AZArrayList *alist = (AZArrayList *) collection_inst;
	for (uint64_t i = 0; i < alist->size; i++) {
		uint8_t *entry = entry_ptr (alist, (unsigned int) i);
		if (az_value_is_identical_to_inst (*entry_impl_ptr (alist, entry), entry_val (alist, entry), impl, inst)) return 1;
	}
	return 0;
}

static const AZImplementation *
array_list_get_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, AZValue *val, unsigned int size)
{
	AZArrayList *alist = (AZArrayList *) list_inst;
	uint8_t *entry = entry_ptr (alist, idx);
	const AZImplementation *el_impl = *entry_impl_ptr (alist, entry);
	if (!el_impl) return NULL;
	const AZImplementation *result;
	if (az_value_copy (el_impl, &result, val, size, entry_val (alist, entry)) != AZ_OK) return NULL;
	return result;
}

static int
array_list_set_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, const AZImplementation *impl, void *inst)
{
	return az_array_list_set_element ((AZArrayList *) list_inst, idx, impl, inst);
}

static int
array_list_insert_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, const AZImplementation *impl, void *inst)
{
	return az_array_list_insert ((AZArrayList *) list_inst, idx, impl, inst);
}

static int
array_list_remove_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx)
{
	return az_array_list_remove ((AZArrayList *) list_inst, idx);
}

void
az_array_list_clear(AZArrayList *alist)
{
	for (unsigned int i = 0; i < alist->size; i++) {
		clear_entry (alist, entry_ptr (alist, i));
	}
	alist->size = 0;
}

int
az_array_list_set_element (AZArrayList *alist, unsigned int idx, const AZImplementation *impl, void *inst)
{
	const AZImplementation *el_impl = impl;
	void *el_inst = (void *) alist_unbox (&el_impl, inst);
	int fit = az_value_fits_type (el_impl, el_inst, alist->elem_type);
	if (fit != AZ_OK) return fit;
	arikkei_return_val_if_fail(idx < alist->size, AZ_INVALID_VALUE);
	return replace_entry (alist, idx, el_impl, el_inst);
}

int
az_array_list_append(AZArrayList *alist, const AZImplementation *impl, void *inst)
{
	const AZImplementation *el_impl = impl;
	void *el_inst = (void *) alist_unbox (&el_impl, inst);
	int fit = az_value_fits_type (el_impl, el_inst, alist->elem_type);
	if (fit != AZ_OK) return fit;
	if (alist->size >= alist->allocated_size) {
		int result = grow_entries (alist);
		if (result != AZ_OK) return result;
	}
	int result = set_entry (alist, (unsigned int) alist->size, el_impl, el_inst);
	if (result != AZ_OK) return result;
	alist->size += 1;
	return AZ_OK;
}

int
az_array_list_insert(AZArrayList *alist, unsigned int idx, const AZImplementation *impl, void *inst)
{
	const AZImplementation *el_impl = impl;
	void *el_inst = (void *) alist_unbox (&el_impl, inst);
	int fit = az_value_fits_type (el_impl, el_inst, alist->elem_type);
	if (fit != AZ_OK) return fit;
	arikkei_return_val_if_fail(idx <= alist->size, AZ_INVALID_VALUE);
	if (alist->size >= alist->allocated_size) {
		int result = grow_entries (alist);
		if (result != AZ_OK) return result;
	}
	memmove (entry_ptr (alist, idx + 1), entry_ptr (alist, idx), (size_t) (alist->size - idx) * alist->entry_size);
	/* The slot at idx is moved-from stale bytes now */
	*entry_impl_ptr (alist, entry_ptr (alist, idx)) = NULL;
	int result = set_entry (alist, idx, el_impl, el_inst);
	if (result != AZ_OK) return result;
	alist->size += 1;
	return AZ_OK;
}

int
az_array_list_remove(AZArrayList *alist, unsigned int idx)
{
	arikkei_return_val_if_fail(idx < alist->size, AZ_INVALID_VALUE);
	clear_entry (alist, entry_ptr (alist, idx));
	memmove (entry_ptr (alist, idx), entry_ptr (alist, idx + 1), (size_t) (alist->size - idx - 1) * alist->entry_size);
	alist->size -= 1;
	/* The vacated tail slot is stale bytes now */
	*entry_impl_ptr (alist, entry_ptr (alist, (unsigned int) alist->size)) = NULL;
	return AZ_OK;
}
