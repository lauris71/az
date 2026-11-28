#define __AZ_ARRAY_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016-2025
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <az/base.h>
#include <az/boxed-value.h>
#include <az/collections/array.h>

#include <az/extend.h>

static unsigned int array_type = 0;
static AZArrayClass *array_class;

static void array_class_init (AZArrayClass *klass);
static void array_implementation_init (AZArrayImplementation *impl);
static int64_t array_serialize (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen);
static int64_t array_to_string (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen);

static unsigned int array_get_element_type (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst);
static uint64_t array_get_size (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst);
static unsigned int array_contains (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZImplementation *impl, const void *inst);
static const AZImplementation *array_get_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, AZValue *val, unsigned int size);

unsigned int
az_array_get_type (void)
{
	unsigned int t = AZ_TYPE_READ(array_type);
	if (t) return t;
	AZ_TYPES_LOCK();
	if (!array_type) {
		array_class = (AZArrayClass *) az_register_interface_type (&array_type, (const uint8_t *) "AZArray", AZ_TYPE_LIST,
			sizeof(AZArrayClass), sizeof(AZArrayImplementation), sizeof(AZArray), AZ_FLAG_ZERO_MEMORY,
			0, 0,
			(void (*) (AZClass *)) array_class_init,
			(void (*) (AZImplementation *)) array_implementation_init,
			NULL, NULL);
	}
	t = array_type;
	AZ_TYPES_UNLOCK();
	return t;
}

static void
array_class_init (AZArrayClass *klass)
{
	((AZClass *) klass)->serialize = array_serialize;
	((AZClass *) klass)->to_string = array_to_string;
}

static void
array_implementation_init (AZArrayImplementation *impl)
{
	impl->list_impl.collection_impl.get_element_type = array_get_element_type;
	impl->list_impl.collection_impl.get_size = array_get_size;
	impl->list_impl.collection_impl.contains = array_contains;
	impl->list_impl.get_element = array_get_element;
	impl->elem_impl = NULL;
}

static int64_t
array_serialize (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen)
{
	AZArrayImplementation *array_impl = (AZArrayImplementation *) impl;
	AZArray *array = (AZArray *) inst;
	unsigned int len = az_instance_serialize(&AZUint64Klass.impl, &array->size, d, dlen);
	for (uint64_t i = 0; i < array->size; i++) {
		len += az_instance_serialize(array_impl->elem_impl, az_array_value_at(array_impl, array, i), d + len, (len <= dlen) ? dlen - len : 0);
	}
	return len;
}

static int64_t
array_to_string (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen)
{
	AZArrayImplementation *array_impl = (AZArrayImplementation *) impl;
	AZArray *array = (AZArray *) inst;
	unsigned int pos = 0;
	arikkei_return_val_if_fail (!array->size || (array_impl->elem_impl != NULL), 0);
	/* Nothing is written when destination is NULL */
	if (!d) dlen = 0;
	if (d && (pos < dlen)) d[pos] = '[';
	pos++;
	for (uint64_t i = 0; i < array->size; i++) {
		if (i) {
			if (d && (pos < dlen)) d[pos] = ',';
			pos++;
		}
		const AZImplementation *content_impl;
		void *content_inst = az_value_get_inst (array_impl->elem_impl, az_array_value_at (array_impl, array, i), &content_impl);
		pos += az_instance_to_string (content_impl, content_inst, (d) ? d + pos : NULL, (dlen > pos) ? dlen - pos : 0);
	}
	if (d && (pos < dlen)) d[pos] = ']';
	pos++;
	if (d && (pos < dlen)) d[pos] = 0;
	return pos;
}

static unsigned int
array_get_element_type (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst)
{
	AZArrayImplementation *array_impl = (AZArrayImplementation *) coll_impl;
	return AZ_IMPL_TYPE(array_impl->elem_impl);
}

static uint64_t
array_get_size (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst)
{
	AZArray *array = (AZArray *) coll_inst;
	return array->size;
}

static unsigned int
array_contains (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZImplementation *impl, const void *inst)
{
	AZArrayImplementation *array_impl = (AZArrayImplementation *) coll_impl;
	AZArray *array = (AZArray *) coll_inst;
	for (uint64_t i = 0; i < array->size; i++) {
		const AZValue *val = az_array_value_at(array_impl, array, i);
		if (az_value_is_identical_to_inst(array_impl->elem_impl, val, impl, inst)) return 1;
	}
	return 0;
}

static const AZImplementation *
array_get_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, AZValue *val, unsigned int size)
{
	AZArrayImplementation *array_impl = (AZArrayImplementation *) list_impl;
	AZArray *array = (AZArray *) list_inst;
	{
		const AZImplementation *result;
		if (az_value_copy (array_impl->elem_impl, &result, val, size, az_array_value_at(array_impl, array, idx)) != AZ_OK) return NULL;
		return result;
	};
}

int64_t
az_array_deserialize (const AZArrayImplementation *array_impl, AZArray *array, const uint8_t *s, uint64_t slen)
{
	int64_t len = az_value_deserialize(&AZUint64Klass.impl, (AZValue *) &array->size, s, slen);
	if (len < 0) return len;
	array->values = az_value_new_array(array_impl->elem_impl, array->size);
	for (uint64_t i = 0; i < array->size; i++) {
		int64_t n = az_value_deserialize(array_impl->elem_impl, az_array_value_at(array_impl, array, i), s + len, (len <= (int64_t) slen) ? slen - len : 0);
		if (n < 0) return n;
		len += n;
	}
	return len;
}
