#define __AZ_LIST_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016
*/

#include <stdlib.h>

#include <az/interface.h>
#include <az/base.h>
#include <az/extend.h>
#include <az/signature.h>

#include "list.h"

/* AZInterface implementation */
static void list_class_init (AZListClass *klass);
static void list_implementation_init (AZListImplementation *impl);
/* AZCollection implementation */
static const AZImplementation *list_get_iterator (const AZCollectionImplementation *collection_impl, AZCollection *collection_inst, AZValue *iter);
static const AZImplementation *list_iterator_next (const AZCollectionImplementation *collection_impl, AZCollection *collection_inst, AZValue *iter);
static const AZImplementation *list_get_element (const AZCollectionImplementation *collection_impl, AZCollection *collection_inst, const AZValue *iter, AZValue *val, unsigned int size);
/* AZInstance implementation */
static const AZImplementation *list_get_property (const AZImplementation *impl, void *inst, unsigned int idx, AZValue *prop_val, unsigned int val_size);

static unsigned int list_type = 0;
static AZListClass *list_class;

static uint32_t list_get_signature (const AZImplementation *impl, const void *inst);

/* list<T> extends collection<T>: the parent's params as indices into own
 * params. The instance-side signature is answered from the element-type
 * virtual (the list view of any implementation reports its parameterization). */
static const uint8_t list_parent_map[1] = { 0 };
static const AZClassGenerics list_generics = {
	.n_params = 1,
	.parent_map_len = 1,
	.parent_param_map = list_parent_map,
	.get_signature = list_get_signature,
};

enum {
	PROP_LENGTH,
	LIST_NUM_PROPERTIES
};

unsigned int
az_list_get_type (void)
{
	unsigned int t = AZ_TYPE_READ(list_type);
	if (t) return t;
	AZ_TYPES_LOCK();
	if (!list_type) {
		list_class = (AZListClass *) az_register_interface_type (&list_type, (const unsigned char *) "AZList", AZ_TYPE_COLLECTION,
			sizeof(AZListClass), sizeof(AZListImplementation), 0, AZ_FLAG_ABSTRACT,
			0, LIST_NUM_PROPERTIES,
			(void (*) (AZClass *)) list_class_init,
			(void (*) (AZImplementation *)) list_implementation_init,
			NULL, NULL);
	}
	t = list_type;
	AZ_TYPES_UNLOCK();
	return t;
}

static void
list_class_init (AZListClass *klass)
{
	((AZClass *) klass)->generic_idx = (uint16_t) az_register_generics (&list_generics);
	az_class_define_property ((AZClass*) klass, PROP_LENGTH, (const unsigned char *) "length", AZ_TYPE_UINT32, 0, AZ_FIELD_INSTANCE, AZ_FIELD_READ_METHOD, 0, 0, NULL, NULL);
	klass->collection_class.iface_class.klass.get_property = list_get_property;
}

static void
list_implementation_init (AZListImplementation *impl)
{
	AZCollectionImplementation *collection = (AZCollectionImplementation *) impl;
	collection->get_iterator = list_get_iterator;
	collection->iterator_next = list_iterator_next;
	collection->get_element = list_get_element;
}

/* The instantiation list<E> interned from the view's element type */
static uint32_t
list_get_signature (const AZImplementation *impl, const void *inst)
{
	const AZCollectionImplementation *coll_impl = (const AZCollectionImplementation *) impl;
	if (!inst || !coll_impl->get_element_type) return 0;
	unsigned int el_type = coll_impl->get_element_type (coll_impl, (AZCollection *) inst);
	if (!el_type) return 0;
	uint32_t params[1] = { el_type };
	return az_signature_get_type (AZ_TYPE_LIST, 0, 1, params);
}

static const AZImplementation *
list_get_property (const AZImplementation *impl, void *inst, unsigned int idx, AZValue *prop_val, unsigned int val_size)
{
	prop_val->uint32_v = az_collection_get_size ((AZCollectionImplementation *) impl, inst);
	return (AZImplementation*) az_type_get_class (AZ_TYPE_UINT32);
}

static const AZImplementation *
list_get_iterator (const AZCollectionImplementation *collection_impl, AZCollection *collection_inst, AZValue *iter)
{
	if (!az_collection_get_size(collection_impl, collection_inst)) return NULL;
	iter->uint32_v = 0;
	return &AZUint32Klass.impl;
}

static const AZImplementation *
list_iterator_next (const AZCollectionImplementation *collection_impl, AZCollection *collection_inst, AZValue *iter)
{
	iter->uint32_v += 1;
	return (iter->uint32_v < az_collection_get_size (collection_impl, collection_inst)) ? NULL : &AZUint32Klass.impl;
}

static const AZImplementation *
list_get_element (const AZCollectionImplementation *collection_impl, AZCollection *collection_inst, const AZValue *iter, AZValue *val, unsigned int size)
{
	return az_list_get_element ((AZListImplementation *) collection_impl, collection_inst, iter->uint32_v, val,  size);
}
