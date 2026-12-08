#define __AZ_COLLECTION_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016-2021
*/

#include <stdlib.h>

#include <az/boxed-interface.h>
#include <az/private.h>
#include <az/extend.h>
#include <az/context.h>
#include <az/signature.h>

#include "collection.h"

/* AZInterface implementation */
static void collection_class_init (AZCollectionClass* klass);
static const AZImplementation *collection_get_property (const AZImplementation *impl, void *inst, unsigned int idx, AZValue *prop_val, unsigned int val_size);

enum {
	FUNC_CONTAINS,
	FUNC_GET_ITERATOR,
	PROP_SIZE,
	COLL_NUM_PROPERTIES
};

static unsigned int collection_type = 0;
static AZCollectionClass *collection_class;

static uint32_t collection_get_signature (const AZImplementation *impl, const void *inst);

/* collection<T>: the generic head; T is the guaranteed element type. The
 * instance-side signature is answered from the interface's own element-type
 * virtual, so every collection view reports its parameterization. */
static const AZClassGenerics collection_generics = {
	.n_params = 1,
	.get_signature = collection_get_signature,
};

unsigned int
az_collection_get_type (void)
{
	unsigned int t = AZ_TYPE_READ(collection_type);
	if (t) return t;
	AZ_TYPES_LOCK();
	if (!collection_type) {
		collection_class = (AZCollectionClass *) az_register_interface_type (&collection_type, (const unsigned char *) "AZCollection", AZ_TYPE_INTERFACE,
			sizeof(AZCollectionClass), sizeof(AZCollectionImplementation), 0, AZ_FLAG_ABSTRACT,
			0, COLL_NUM_PROPERTIES,
			(void (*) (AZClass *)) collection_class_init,
			NULL,
			NULL, NULL);
	}
	t = collection_type;
	AZ_TYPES_UNLOCK();
	return t;
}

static int
collection_call_contains (unsigned int n_args, AZStoreElement *elems, AZValue *vals, const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	/* Total at runtime: the call boundary is typed by the specialized
	 * signature, and a wrong-typed element answers false */
	void *coll_inst;
	const AZCollectionImplementation *coll_impl = (const AZCollectionImplementation *) az_instance_get_interface (elems[0].impl, az_value_store_instance_at (elems, 0, vals), AZ_TYPE_COLLECTION, &coll_inst);
	if (!coll_impl) return AZ_INVALID_TYPE;
	unsigned int contains = az_collection_contains (coll_impl, (AZCollection *) coll_inst, elems[1].impl, az_value_store_instance_at(elems, 1, vals));
	*ret_impl = AZ_IMPL_FROM_TYPE(AZ_TYPE_BOOLEAN);
	ret_val->boolean_v = contains;
	return AZ_OK;
}

static int
collection_call_get_iterator (unsigned int n_args, AZStoreElement *elems, AZValue *vals, const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	const AZImplementation *impl = elems[0].impl;
	void *inst = az_value_store_instance_at(elems, 0, vals);
	if (impl == &AZBoxedInterfaceKlass.klass.impl) {
		AZBoxedInterface *boxed = (AZBoxedInterface *) inst;
		impl = boxed->impl;
		inst = boxed->inst;
	}
	*ret_impl = az_collection_get_iterator((AZCollectionImplementation *) impl, (AZCollection *) inst, ret_val);
	return 1;
}

static void
collection_class_init (AZCollectionClass *klass)
{
	((AZClass *) klass)->generic_idx = (uint16_t) az_register_generics (&collection_generics);
		/* contains : (this, T) -> bool - specialized to the element type, so the
	 * call boundary is strict (a non-T argument does not match) */
	az_class_define_method_va ((AZClass *) klass, FUNC_CONTAINS, (const uint8_t *) "contains", collection_call_contains, AZ_TYPE_BOOLEAN, 1, AZ_TYPE_VAR (0));
	az_class_define_method_va ((AZClass *) klass, FUNC_GET_ITERATOR, (const uint8_t *) "getIterator", collection_call_get_iterator, AZ_TYPE_ANY, 0);
	az_class_define_property ((AZClass *) klass, PROP_SIZE, (const uint8_t *) "size", AZ_TYPE_UINT64, 0, AZ_FIELD_INSTANCE, AZ_FIELD_READ_METHOD, 0, 0, NULL, NULL);
	klass->iface_class.klass.get_property = collection_get_property;
}

static const AZImplementation *
collection_get_property (const AZImplementation *impl, void *inst, unsigned int idx, AZValue *prop_val, unsigned int val_size)
{
	if (idx == PROP_SIZE) {
		prop_val->uint64_v = az_collection_get_size ((const AZCollectionImplementation *) impl, inst);
		return AZ_IMPL_FROM_TYPE(AZ_TYPE_UINT64);
	}
	return NULL;
}

/* The instantiation collection<E> interned from the view's element type */
static uint32_t
collection_get_signature (const AZImplementation *impl, const void *inst)
{
	const AZCollectionImplementation *coll_impl = (const AZCollectionImplementation *) impl;
	if (!inst || !coll_impl->get_element_type) return 0;
	unsigned int el_type = coll_impl->get_element_type (coll_impl, (AZCollection *) inst);
	if (!el_type) return 0;
	uint32_t params[1] = { el_type };
	return az_signature_get_type (AZ_TYPE_COLLECTION, 0, 1, params);
}
