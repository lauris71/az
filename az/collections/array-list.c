#define __AZ_ARRAY_LIST_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016
*/

#include <stdlib.h>
#include <string.h>

#include <arikkei/arikkei-utils.h>

#include <az/boxed-value.h>
#include <az/packed-value.h>
#include <az/private.h>
#include <az/extend.h>

#include "array-list.h"

static void array_list_class_init (AZArrayListClass *klass);
static void array_list_init (AZArrayListClass *klass, AZArrayList *alist);
static void array_list_finalize (AZArrayListClass *klass, AZArrayList *alist);

/* AZCollection implementation */
static unsigned int array_list_get_element_type (const AZCollectionImplementation *coll_impl, AZCollection *collection_inst);
static uint64_t array_list_get_size (const AZCollectionImplementation *coll_impl, AZCollection *collection_inst);
static unsigned int array_list_contains (const AZCollectionImplementation *collection_impl, AZCollection *collection_inst, const AZImplementation *impl, const void *inst);
/* AZList implementation */
static const AZImplementation *array_list_get_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, AZValue *val, unsigned int size);

AZArrayListClass *AZArrayListKlass = NULL;

unsigned int
az_array_list_get_type (void)
{
	static unsigned int type = 0;
	unsigned int t = AZ_TYPE_READ(type);
	if (t) return t;
	AZ_TYPES_LOCK();
	if (!type) {
		az_register_type (&type, (const unsigned char *) "AZArrayList", AZ_TYPE_BLOCK, sizeof (AZArrayListClass), sizeof (AZArrayList), 0,
			1, 0,
			(void (*) (AZClass *)) array_list_class_init,
			(void (*) (const AZImplementation *, void *)) array_list_init,
			(void (*) (const AZImplementation *, void *)) array_list_finalize);
		/* Registration nested inside another class construction is deferred - force it */
		AZArrayListKlass = (AZArrayListClass *) az_type_get_class (type);
	}
	t = type;
	AZ_TYPES_UNLOCK();
	return t;
}

static void
array_list_class_init (AZArrayListClass *klass)
{
	az_class_declare_interface((AZClass *) klass, 0, AZ_TYPE_LIST, ARIKKEI_OFFSET(AZArrayListClass, list_impl), 0);
	klass->list_impl.collection_impl.get_element_type = array_list_get_element_type;
	klass->list_impl.collection_impl.get_size = array_list_get_size;
	klass->list_impl.collection_impl.contains = array_list_contains;
	klass->list_impl.get_element = array_list_get_element;
	klass->default_size = 4;
}

static void
array_list_init (AZArrayListClass *klass, AZArrayList *alist)
{
	alist->element_type = AZ_TYPE_ANY;
	alist->size = 0;
	alist->val_size = 8;
	alist->data_size = 0;
	alist->data = NULL;
}

static void
array_list_finalize (AZArrayListClass *klass, AZArrayList *alist)
{
	for (unsigned int i = 0; i < alist->size; i++) {
		AZArrayListEntry *entry = az_array_list_get_entry(alist, i);
        az_value_clear (entry->impl, (AZValue *) entry->val);
	}
	if (alist->data) free (alist->data);
}

static unsigned int
array_list_get_element_type(const AZCollectionImplementation *coll_impl, AZCollection *collection_inst)
{
	AZArrayList *alist = (AZArrayList *) collection_inst;
	return alist->element_type;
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
		AZArrayListEntry *entry = az_array_list_get_entry(alist, i);
		if (az_value_is_identical_to_inst(entry->impl, (const AZValue *) entry->val, impl, inst)) return 1;
	}
	return 0;
}

static const AZImplementation *
array_list_get_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, AZValue *val, unsigned int size)
{
	AZArrayList *alist = (AZArrayList *) list_inst;
	AZArrayListEntry *entry = az_array_list_get_entry(alist, idx);
	if (entry->impl) {
		{
		const AZImplementation *result;
		if (az_value_copy (entry->impl, &result, val, size, (const AZValue *) entry->val) != AZ_OK) return NULL;
		return result;
	}
	}
	return entry->impl;
}

AZArrayList *
az_array_list_new(unsigned int el_type, unsigned int val_size)
{
	AZArrayList *alist = az_instance_new(AZ_TYPE_ARRAY_LIST);
	alist->element_type = el_type;
	/* Element slots are never smaller than AZValue (16 bytes) */
	if (val_size < AZ_VALUE_MAX_SIZE) val_size = AZ_VALUE_MAX_SIZE;
	alist->val_size = (val_size + 0x7) & 0xfffffff8;
	return alist;
}

void
az_array_list_clear(AZArrayList *alist)
{
	for (uint64_t i = 0; i < alist->size; i++) {
		AZArrayListEntry *entry = az_array_list_get_entry(alist, i);
        az_value_clear (entry->impl, (AZValue *) entry->val);
	}
	alist->size = 0;
}

int
az_array_list_set_element (AZArrayList *alist, unsigned int idx, const AZImplementation *impl, void *inst)
{
	arikkei_return_val_if_fail(!impl || az_type_is_a(AZ_IMPL_TYPE(impl), alist->element_type), AZ_INVALID_TYPE);
	arikkei_return_val_if_fail(idx < alist->size, AZ_INVALID_VALUE);
	AZArrayListEntry *entry = az_array_list_get_entry(alist, idx);
	az_value_clear(entry->impl, (AZValue *) entry->val);
	return az_value_set(impl, &entry->impl, (AZValue *) entry->val, alist->val_size, inst);
}

int
az_array_list_append(AZArrayList *alist, const AZImplementation *impl, void *inst)
{
	arikkei_return_val_if_fail(!impl || az_type_is_a(AZ_IMPL_TYPE(impl), alist->element_type), AZ_INVALID_TYPE);
	if (alist->size >= alist->data_size) {
		unsigned int new_size = (alist->data_size) ? alist->data_size << 1 : 8;
		AZArrayListEntry *ndata = (AZArrayListEntry *) realloc(alist->data, new_size * az_array_list_entry_size(alist));
		if (!ndata) return AZ_OUT_OF_MEMORY;
		alist->data = ndata;
		alist->data_size = new_size;
	}
	AZArrayListEntry *entry = az_array_list_get_entry(alist, alist->size);
	int result = az_value_set(impl, &entry->impl, (AZValue *) entry->val, alist->val_size, inst);
	if (result != AZ_OK) return result;
	alist->size += 1;
	return AZ_OK;
}

int
az_array_list_insert(AZArrayList *alist, unsigned int idx, const AZImplementation *impl, void *inst)
{
	arikkei_return_val_if_fail(!impl || az_type_is_a(AZ_IMPL_TYPE(impl), alist->element_type), AZ_INVALID_TYPE);
	arikkei_return_val_if_fail(idx <= alist->size, AZ_INVALID_VALUE);
	if (alist->size >= alist->data_size) {
		unsigned int new_size = (alist->data_size) ? alist->data_size << 1 : 8;
		AZArrayListEntry *ndata = (AZArrayListEntry *) realloc(alist->data, new_size * az_array_list_entry_size(alist));
		if (!ndata) return AZ_OUT_OF_MEMORY;
		alist->data = ndata;
		alist->data_size = new_size;
	}
	AZArrayListEntry *entry = az_array_list_get_entry(alist, idx);
	memmove((char *) entry + az_array_list_entry_size(alist), (char *) entry, (alist->size - idx) * az_array_list_entry_size(alist));
	int result = az_value_set(impl, &entry->impl, (AZValue *) entry->val, alist->val_size, inst);
	if (result != AZ_OK) return result;
	alist->size += 1;
	return AZ_OK;
}

int
az_array_list_remove(AZArrayList *alist, unsigned int idx)
{
	arikkei_return_val_if_fail(idx < alist->size, AZ_INVALID_VALUE);
	AZArrayListEntry *entry = az_array_list_get_entry(alist, idx);
	az_value_clear(entry->impl, (AZValue *) entry->val);
	memmove((char *) entry, (char *) entry + az_array_list_entry_size(alist), (alist->size - idx - 1) * az_array_list_entry_size(alist));
	alist->size -= 1;
	return AZ_OK;
}
