#define __AZ_ACTIVE_OBJECT_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016
*/

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include <arikkei/arikkei-utils.h>

#include <az/boxed-value.h>
#include <az/packed-value.h>
#include <az/string.h>
#include <az/extend.h>
#include <az/context.h>

#include <az/classes/active-object.h>

static void az_active_object_class_init (AZActiveObjectClass *klass);

/* AZObject implementation */
static void az_active_object_shutdown (AZObject *object);
/* Attribute array */
static unsigned int aobj_aa_contains (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZImplementation *impl, const void *inst);
static const AZImplementation *aobj_aa_get_element (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZValue *iter, AZValue *val, unsigned int size);

static const AZImplementation *aobj_aa_get_key (const AZMapImplementation *map_impl, AZMap *map_inst, const AZValue *iter, AZValue *val, unsigned int size);
static unsigned int aobj_aa_contains_key (const AZMapImplementation *map_impl, AZMap *map_inst, const AZImplementation *key_impl, const void *key_inst);

static const AZImplementation *aobj_aa_map_lookup (const AZMapImplementation *map_impl, void *map_inst, const AZImplementation *key_impl, void *key_inst, AZValue *val, unsigned int size);

static uint64_t aobj_attrd_get_size(const AZCollectionImplementation *coll_impl, AZCollection *coll_inst);
const AZImplementation *aobj_attrd_lookup (const AZAttribDictImplementation *aa_impl, AZAttribDict *aa_inst, const AZString *key, AZValue *val, int size, unsigned int *flags);

int aobj_attrd_set (const AZAttribDictImplementation *aa_impl, AZAttribDict *aa_inst, AZString *key, const AZImplementation *impl, void *inst, unsigned int flags);

/* Properties */

enum {
	FUNC_SETATTRIBUTE,
	FUNC_GETATTRIBUTE,
	AOBJ_NUM_PROPERTIES
};

unsigned int
az_active_object_get_type (void)
{
	static unsigned int type = 0;
	unsigned int t = AZ_TYPE_READ(type);
	if (t) return t;
	AZ_TYPES_LOCK();
	if (!type) {
		az_register_type (&type, (const unsigned char *) "AZActiveObject", AZ_TYPE_OBJECT, sizeof (AZActiveObjectClass), sizeof (AZActiveObject), AZ_FLAG_ABSTRACT,
			1, AOBJ_NUM_PROPERTIES,
			(void (*) (AZClass *)) az_active_object_class_init, NULL, NULL);
	}
	t = type;
	AZ_TYPES_UNLOCK();
	return t;
}

static int
active_object_call_setAttribute (unsigned int n_args, AZStoreElement *elems, AZValue *vals, const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	AZActiveObject *aobj = (AZActiveObject *) elems[0].block;
	arikkei_return_val_if_fail(aobj != NULL, AZ_NULL_VALUE);
	AZString *key = (AZString *) elems[1].block;
	arikkei_return_val_if_fail(key != NULL, AZ_NULL_VALUE);
	az_active_object_set_attribute (aobj, key, elems[2].impl, az_value_store_value_at(elems, 2, vals));
	return AZ_OK;
}

static int
active_object_call_getAttribute (unsigned int n_args, AZStoreElement *elems, AZValue *vals, const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	AZActiveObject *aobj = (AZActiveObject *) elems[0].block;
	arikkei_return_val_if_fail(aobj != NULL, AZ_NULL_VALUE);
	AZString *key = (AZString *) elems[1].block;
	arikkei_return_val_if_fail(key != NULL, AZ_NULL_VALUE);
	AZValue64 val64;
	const AZImplementation *impl = az_active_object_get_attribute (aobj, key, &val64.value, sizeof (val64));
	if (!impl) {
		return AZ_EXCEPTION_INVALID_VALUE;
	}
	az_value_transfer (impl, ret_impl, ret_val, ret_size, &val64.value);
	return AZ_OK;
}

static void
az_active_object_class_init (AZActiveObjectClass *klass)
{
	az_class_declare_interface ((AZClass *) klass, 0, AZ_TYPE_ATTRIBUTE_DICT, ARIKKEI_OFFSET(AZActiveObjectClass,aa_impl), 0);
	az_class_define_method_va ((AZClass *) klass, FUNC_SETATTRIBUTE, (const unsigned char *) "setAttribute", active_object_call_setAttribute, AZ_TYPE_NONE, 2, AZ_TYPE_STRING, AZ_TYPE_ANY);
	az_class_define_method_va ((AZClass *) klass, FUNC_GETATTRIBUTE, (const unsigned char *) "getAttribute", active_object_call_getAttribute, AZ_TYPE_ANY, 1, AZ_TYPE_STRING);
	/* AZObject implementation */
	((AZObjectClass *) klass)->shutdown = az_active_object_shutdown;
	/* Attribute array */
	klass->aa_impl.map_impl.collection_impl.contains = aobj_aa_contains;
	klass->aa_impl.map_impl.collection_impl.get_element = aobj_aa_get_element;
	klass->aa_impl.map_impl.get_key = aobj_aa_get_key;
	klass->aa_impl.map_impl.contains_key = aobj_aa_contains_key;
	klass->aa_impl.lookup = aobj_attrd_lookup;
	klass->aa_impl.map_impl.collection_impl.get_size = aobj_attrd_get_size;
	klass->aa_impl.set = aobj_attrd_set;
}

static void
az_active_object_shutdown (AZObject *object)
{
	AZActiveObject *aobj = (AZActiveObject *) object;
	if (aobj->callbacks) {
		unsigned int i;
		for (i = 0; i < aobj->callbacks->length; i++) {
			AZObjectListener *listener;
			listener = aobj->callbacks->listeners + i;
			if (listener->vector->dispose) listener->vector->dispose (aobj, listener->data);
		}
		free (aobj->callbacks);
		aobj->callbacks = NULL;
	}
	if (aobj->attributes) {
		for (unsigned int i = 0; i < aobj->attributes->_length; i++) {
			az_string_unref (aobj->attributes->attribs[i].key);
			az_packed_value_clear (&aobj->attributes->attribs[i].value);
		}
		free (aobj->attributes);
		aobj->attributes = NULL;
	}
}

static uint64_t
aobj_attrd_get_size (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst)
{
	AZActiveObject *aobj = (AZActiveObject *) coll_inst;
	if (!aobj->attributes) return 0;
	return aobj->attributes->_length;
}

static AZObjectAttribute *
az_active_object_get_attribute_slot (AZActiveObject *aobj, AZString *key, unsigned int create)
{
	if (aobj->attributes) {
		for (unsigned int i = 0; i < aobj->attributes->_length; i++) {
			if (aobj->attributes->attribs[i].key == key) {
				return &aobj->attributes->attribs[i];
			}
		}
	}
	if (!create) return NULL;
	if (!aobj->attributes) {
		aobj->attributes = (AZObjectAttributeArray *) calloc (1, sizeof (AZObjectAttributeArray) + 3 * sizeof (AZObjectAttribute));
		aobj->attributes->size = 4;
	} else if (aobj->attributes->_length >= aobj->attributes->size) {
		aobj->attributes->size <<= 1;
		aobj->attributes = (AZObjectAttributeArray *) realloc (aobj->attributes, sizeof (AZObjectAttributeArray) + (aobj->attributes->size - 1) * sizeof (AZObjectAttribute));
		memset (&aobj->attributes->attribs[aobj->attributes->_length], 0, (aobj->attributes->size - aobj->attributes->_length) * sizeof (AZObjectAttribute));
	}
	az_string_ref (key);
	aobj->attributes->attribs[aobj->attributes->_length].key = key;
	return &aobj->attributes->attribs[aobj->attributes->_length++];
}

const AZImplementation *
az_active_object_get_attribute (AZActiveObject *aobj, AZString *key, AZValue *val, unsigned int val_size)
{
	arikkei_return_val_if_fail (AZ_IS_ACTIVE_OBJECT (aobj), NULL);
	arikkei_return_val_if_fail (key != NULL, NULL);
	arikkei_return_val_if_fail (val != NULL, NULL);
	AZActiveObjectClass *klass = (AZActiveObjectClass *) aobj->object.klass;
	unsigned int flags;
	return az_attrib_dict_lookup (&klass->aa_impl, (AZAttribDict *) aobj, key, val, val_size, &flags);
}

int
az_active_object_set_attribute (AZActiveObject *aobj, AZString *key, const AZImplementation *impl, const AZValue *val)
{
	AZActiveObjectClass *klass = (AZActiveObjectClass *) aobj->object.klass;
	const AZImplementation *content_impl = impl;
	void *content_inst = (impl) ? az_value_get_inst(impl, val, &content_impl) : NULL;
	return az_attrib_dict_set (&klass->aa_impl, (AZAttribDict *) aobj, key, content_impl, content_inst, 0);
}

int
az_active_object_clear_attribute (AZActiveObject *aobj, AZString *key)
{
	unsigned int i;
	arikkei_return_val_if_fail (AZ_IS_ACTIVE_OBJECT (aobj), AZ_NULL_VALUE);
	arikkei_return_val_if_fail (key != NULL, AZ_NULL_VALUE);
	if (!aobj->attributes) return AZ_NOT_FOUND;
	for (i = 0; i < aobj->attributes->_length; i++) {
		if (aobj->attributes->attribs[i].key == key) {
			az_string_unref (aobj->attributes->attribs[i].key);
			az_packed_value_clear (&aobj->attributes->attribs[i].value);
			if ((i + 1) < aobj->attributes->_length) {
				memcpy (&aobj->attributes->attribs[i], &aobj->attributes->attribs[i + 1], (aobj->attributes->_length - (i + 1)) * sizeof (AZObjectAttribute));
			}
			aobj->attributes->_length -= 1;
			if (!aobj->attributes->_length) {
				free (aobj->attributes);
				aobj->attributes = NULL;
			}
			return AZ_OK;
		}
	}
	return AZ_NOT_FOUND;
}

void
az_active_object_add_listener (AZActiveObject *aobj, const AZObjectEventVector *vector, unsigned int size, void *data)
{
	AZObjectListener *listener;

	if (!aobj->callbacks) {
		aobj->callbacks = (AZObjectCallbackBlock *) malloc (sizeof (AZObjectCallbackBlock));
		aobj->callbacks->size = 1;
		aobj->callbacks->length = 0;
	}
	if (aobj->callbacks->length >= aobj->callbacks->size) {
		int newsize;
		newsize = aobj->callbacks->size << 1;
		aobj->callbacks = (AZObjectCallbackBlock *) realloc (aobj->callbacks, sizeof (AZObjectCallbackBlock) + (newsize - 1) * sizeof (AZObjectListener));
		aobj->callbacks->size = newsize;
	}
	listener = aobj->callbacks->listeners + aobj->callbacks->length;
	listener->vector = vector;
	listener->size = size;
	listener->data = data;
	aobj->callbacks->length += 1;
}

void
az_active_object_remove_listener_by_data (AZActiveObject *aobj, void *data)
{
	if (aobj->callbacks) {
		unsigned int i;
		for (i = 0; i < aobj->callbacks->length; i++) {
			AZObjectListener *listener;
			listener = aobj->callbacks->listeners + i;
			if (listener->data == data) {
				aobj->callbacks->length -= 1;
				if (aobj->callbacks->length < 1) {
					free (aobj->callbacks);
					aobj->callbacks = NULL;
				} else if (aobj->callbacks->length != i) {
					*listener = aobj->callbacks->listeners[aobj->callbacks->length];
				}
				return;
			}
		}
	}
}

int
az_active_object_set_attribute_i32 (AZActiveObject *aobj, const unsigned char *key, int value)
{
	AZString *str = az_string_new (key);
	int result = az_active_object_set_attribute (aobj, str, az_type_get_impl(AZ_TYPE_INT32), (const AZValue *) &value);
	az_string_unref (str);
	return result;
}

int
az_active_object_set_attribute_object (AZActiveObject *aobj, const unsigned char *key, AZObject *value)
{
	AZString *str = az_string_new (key);
	int result = az_active_object_set_attribute (aobj, str, (const AZImplementation *) value->klass, (const AZValue *) &value);
	az_string_unref (str);
	return result;
}

static unsigned int
aobj_aa_contains (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZImplementation *impl, const void *inst)
{
	unsigned int i;
	AZActiveObject *aobj = (AZActiveObject *) coll_inst;
	if (!aobj->attributes) return 0;
	for (i = 0; i < aobj->attributes->_length; i++) {
		if (az_value_is_identical_to_inst (aobj->attributes->attribs[i].value.impl, &aobj->attributes->attribs[i].value.v, impl, inst)) return 1;
	}
	return 0;
}

static const AZImplementation *
aobj_aa_get_key (const AZMapImplementation *map_impl, AZMap *map_inst, const AZValue *iter, AZValue *val, unsigned int size)
{
	AZActiveObject *aobj = (AZActiveObject *) map_inst;
	uint32_t idx = iter->uint32_v;
	if (!aobj->attributes || (aobj->attributes->_length <= idx)) return NULL;
	{
		const AZImplementation *result;
		if (az_value_copy (aobj->attributes->attribs[idx].value.impl, &result, val, size, &aobj->attributes->attribs[idx].value.v) != AZ_OK) return NULL;
		return result;
	}
}

static unsigned int
aobj_aa_contains_key (const AZMapImplementation *map_impl, AZMap *map_inst, const AZImplementation *key_impl, const void *key_inst)
{
	unsigned int i;
	if (AZ_IMPL_TYPE(key_impl) != AZ_TYPE_STRING) return 0;
	AZActiveObject *aobj = (AZActiveObject *) map_inst;
	if (!aobj->attributes) return 0;
	for (i = 0; i < aobj->attributes->_length; i++) {
		if (aobj->attributes->attribs[i].key == (AZString *) key_inst) return 1;
	}
	return 0;
}

static const AZImplementation *
aobj_aa_get_element (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZValue *iter, AZValue *val, unsigned int size)
{
	AZActiveObject *aobj = (AZActiveObject *) coll_inst;
	uint32_t idx = iter->uint32_v;
	if (!aobj->attributes || (aobj->attributes->_length <= idx)) return NULL;
	{
		const AZImplementation *result;
		if (az_value_copy (aobj->attributes->attribs[idx].value.impl, &result, val, size, &aobj->attributes->attribs[idx].value.v) != AZ_OK) return NULL;
		return result;
	}
}

static const AZImplementation *
aobj_aa_map_lookup (const AZMapImplementation *map_impl, void *map_inst, const AZImplementation *key_impl, void *key_inst, AZValue *val, unsigned int size)
{
	unsigned int i;
	if (AZ_IMPL_TYPE(key_impl) != AZ_TYPE_STRING) return NULL;
	AZActiveObject *aobj = (AZActiveObject *) map_inst;
	if (!aobj->attributes) return 0;
	for (i = 0; i < aobj->attributes->_length; i++) {
		if (aobj->attributes->attribs[i].key == (AZString *) key_inst) {
			{
		const AZImplementation *result;
		if (az_value_copy (aobj->attributes->attribs[i].value.impl, &result, val, size, &aobj->attributes->attribs[i].value.v) != AZ_OK) return NULL;
		return result;
	}
		}
	}
	return NULL;
}

const AZImplementation *
aobj_attrd_lookup (const AZAttribDictImplementation *aa_impl, AZAttribDict *aa_inst, const AZString *key, AZValue *val, int size, unsigned int *flags)
{
	unsigned int i;
	AZActiveObject *aobj = (AZActiveObject *) aa_inst;
	*flags = 0;
	if (!aobj->attributes) return NULL;
	for (i = 0; i < aobj->attributes->_length; i++) {
		if (aobj->attributes->attribs[i].key == key) {
			{
		const AZImplementation *result;
		if (az_value_copy (aobj->attributes->attribs[i].value.impl, &result, val, size, &aobj->attributes->attribs[i].value.v) != AZ_OK) return NULL;
		return result;
	}
		}
	}
	return NULL;
}

int
aobj_attrd_set (const AZAttribDictImplementation *aa_impl, AZAttribDict *aa_inst, AZString *key, const AZImplementation *impl, void *inst, unsigned int flags)
{
	AZObjectAttribute *attr;
	AZActiveObject *aobj = (AZActiveObject *) aa_inst;
	if (!impl) {
		return az_active_object_clear_attribute (aobj, key);
	}
	attr = az_active_object_get_attribute_slot (aobj, key, 1);
	return az_packed_value_set_autobox (&attr->value, impl, inst);
}
