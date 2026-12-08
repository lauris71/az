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
#include <az/field.h>
#include <az/instance.h>
#include <az/signature.h>
#include <az/value.h>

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
	PROP_INSERT,
	PROP_SET,
	PROP_GET,
	PROP_REMOVE,
	LIST_NUM_PROPERTIES
};

/* Methods of the list<E> capability: the receiver is the ordinary first
 * argument (the source syntax hides it) and the handlers dispatch through the
 * list frontends, so every list implementation inherits them. The receiver is
 * resolved to the AZList view; index bounds are enforced here (the virtuals
 * take them as preconditions). */
static int
list_insert_method (unsigned int n_args, AZStoreElement *args, AZValue *data,
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (n_args != 3 || !args[0].impl || !args[2].impl) return AZ_INVALID_VALUE;
	void *list_inst;
	const AZListImplementation *list_impl = (const AZListImplementation *) az_instance_get_interface (args[0].impl, args[0].block, AZ_TYPE_LIST, &list_inst);
	if (!list_impl) return AZ_INVALID_TYPE;
	int64_t pos = args[1].int64_v;
	if (pos < 0) return AZ_INVALID_VALUE;
	if ((uint64_t) pos > az_collection_get_size ((const AZCollectionImplementation *) list_impl, list_inst)) return AZ_OUT_OF_BOUNDS;
	return az_list_insert_element (list_impl, list_inst, (unsigned int) pos, args[2].impl, az_value_store_instance_at (args, 2, data));
}

static int
list_set_method (unsigned int n_args, AZStoreElement *args, AZValue *data,
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (n_args != 3 || !args[0].impl || !args[2].impl) return AZ_INVALID_VALUE;
	void *list_inst;
	const AZListImplementation *list_impl = (const AZListImplementation *) az_instance_get_interface (args[0].impl, args[0].block, AZ_TYPE_LIST, &list_inst);
	if (!list_impl) return AZ_INVALID_TYPE;
	int64_t pos = args[1].int64_v;
	if (pos < 0) return AZ_INVALID_VALUE;
	if ((uint64_t) pos >= az_collection_get_size ((const AZCollectionImplementation *) list_impl, list_inst)) return AZ_OUT_OF_BOUNDS;
	return az_list_set_element (list_impl, list_inst, (unsigned int) pos, args[2].impl, az_value_store_instance_at (args, 2, data));
}

static int
list_get_method (unsigned int n_args, AZStoreElement *args, AZValue *data,
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (n_args != 2 || !args[0].impl) return AZ_INVALID_VALUE;
	void *list_inst;
	const AZListImplementation *list_impl = (const AZListImplementation *) az_instance_get_interface (args[0].impl, args[0].block, AZ_TYPE_LIST, &list_inst);
	if (!list_impl) return AZ_INVALID_TYPE;
	int64_t pos = args[1].int64_v;
	if (pos < 0) return AZ_INVALID_VALUE;
	if ((uint64_t) pos >= az_collection_get_size ((const AZCollectionImplementation *) list_impl, list_inst)) return AZ_OUT_OF_BOUNDS;
	AZValue val;
	const AZImplementation *el_impl = az_list_get_element (list_impl, list_inst, (unsigned int) pos, &val, sizeof (val));
	if (!el_impl) return AZ_NULL_VALUE;
	return az_value_set (el_impl, ret_impl, ret_val, ret_size, &val);
}

static int
list_remove_method (unsigned int n_args, AZStoreElement *args, AZValue *data,
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (n_args != 2 || !args[0].impl) return AZ_INVALID_VALUE;
	void *list_inst;
	const AZListImplementation *list_impl = (const AZListImplementation *) az_instance_get_interface (args[0].impl, args[0].block, AZ_TYPE_LIST, &list_inst);
	if (!list_impl) return AZ_INVALID_TYPE;
	int64_t pos = args[1].int64_v;
	if (pos < 0) return AZ_INVALID_VALUE;
	if ((uint64_t) pos >= az_collection_get_size ((const AZCollectionImplementation *) list_impl, list_inst)) return AZ_OUT_OF_BOUNDS;
	return az_list_remove_element (list_impl, list_inst, (unsigned int) pos);
}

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
	/* Instance methods as function properties: 'this' is the ordinary first
	 * parameter of the slot signature (the source syntax hides it) */
	const AZFunctionSignature *insert_sig = az_function_signature_new_with_this (0, AZ_CLASS_TYPE ((AZClass *) klass), AZ_TYPE_NONE, 2, (const unsigned int[]) { AZ_TYPE_INT64, AZ_TYPE_VAR (0) });
	az_class_define_method ((AZClass *) klass, PROP_INSERT, (const unsigned char *) "insert", insert_sig, list_insert_method);
	const AZFunctionSignature *set_sig = az_function_signature_new_with_this (0, AZ_CLASS_TYPE ((AZClass *) klass), AZ_TYPE_NONE, 2, (const unsigned int[]) { AZ_TYPE_INT64, AZ_TYPE_VAR (0) });
	az_class_define_method ((AZClass *) klass, PROP_SET, (const unsigned char *) "set", set_sig, list_set_method);
	const AZFunctionSignature *get_sig = az_function_signature_new_with_this (0, AZ_CLASS_TYPE ((AZClass *) klass), AZ_TYPE_VAR (0), 1, (const unsigned int[]) { AZ_TYPE_INT64 });
	az_class_define_method ((AZClass *) klass, PROP_GET, (const unsigned char *) "get", get_sig, list_get_method);
	const AZFunctionSignature *remove_sig = az_function_signature_new_with_this (0, AZ_CLASS_TYPE ((AZClass *) klass), AZ_TYPE_NONE, 1, (const unsigned int[]) { AZ_TYPE_INT64 });
	az_class_define_method ((AZClass *) klass, PROP_REMOVE, (const unsigned char *) "remove", remove_sig, list_remove_method);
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
