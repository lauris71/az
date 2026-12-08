#define __AZ_SET_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2026
*/

#include <stdlib.h>

#include <az/base.h>
#include <az/extend.h>
#include <az/field.h>
#include <az/instance.h>
#include <az/signature.h>
#include <az/types.h>
#include <az/value.h>

#include "set.h"

static unsigned int set_type = 0;
static AZSetClass *set_class;

static uint32_t set_get_signature (const AZImplementation *impl, const void *inst);
static void set_class_init (AZSetClass *klass);

/* set<T> extends collection<T>: the parent's params as indices into own params.
 * The instance-side signature is answered from the element-type virtual (the
 * set view of any implementation reports its parameterization). */
static const uint8_t set_parent_map[1] = { 0 };
static const AZClassGenerics set_generics = {
	.n_params = 1,
	.parent_map_len = 1,
	.parent_param_map = set_parent_map,
	.get_signature = set_get_signature,
};

enum {
	PROP_ADD,
	PROP_REMOVE,
	SET_NUM_PROPERTIES
};

unsigned int
az_set_get_type (void)
{
	unsigned int t = AZ_TYPE_READ(set_type);
	if (t) return t;
	AZ_TYPES_LOCK();
	if (!set_type) {
		set_class = (AZSetClass *) az_register_interface_type (&set_type, (const unsigned char *) "AZSet", AZ_TYPE_COLLECTION,
			sizeof(AZSetClass), sizeof(AZSetImplementation), 0, AZ_FLAG_ABSTRACT,
			0, SET_NUM_PROPERTIES,
			(void (*) (AZClass *)) set_class_init, NULL, NULL, NULL);
	}
	t = set_type;
	AZ_TYPES_UNLOCK();
	return t;
}

/* Methods of the set<T> capability: the receiver is the ordinary first
 * argument (the source syntax hides it) and the handlers dispatch through the
 * set frontends, so every set implementation inherits them. The receiver is
 * resolved to the AZSet view. */
static int
set_add_method (unsigned int n_args, AZStoreElement *args, AZValue *data,
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (n_args != 2 || !args[0].impl || !args[1].impl) return AZ_INVALID_VALUE;
	void *set_inst;
	const AZSetImplementation *set_impl = (const AZSetImplementation *) az_instance_get_interface (args[0].impl, args[0].block, AZ_TYPE_SET, &set_inst);
	if (!set_impl) return AZ_INVALID_TYPE;
	return az_set_add (set_impl, set_inst, args[1].impl, az_value_store_instance_at (args, 1, data));
}

static int
set_remove_method (unsigned int n_args, AZStoreElement *args, AZValue *data,
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (n_args != 2 || !args[0].impl || !args[1].impl) return AZ_INVALID_VALUE;
	void *set_inst;
	const AZSetImplementation *set_impl = (const AZSetImplementation *) az_instance_get_interface (args[0].impl, args[0].block, AZ_TYPE_SET, &set_inst);
	if (!set_impl) return AZ_INVALID_TYPE;
	return az_set_remove (set_impl, set_inst, args[1].impl, az_value_store_instance_at (args, 1, data));
}

static void
set_class_init (AZSetClass *klass)
{
	((AZClass *) klass)->generic_idx = (uint16_t) az_register_generics (&set_generics);
	/* Instance methods as function properties: 'this' is the ordinary first
	 * parameter of the slot signature (the source syntax hides it) */
	const AZFunctionSignature *add_sig = az_function_signature_new_with_this (0, AZ_CLASS_TYPE ((AZClass *) klass), AZ_TYPE_NONE, 1, (const unsigned int[]) { AZ_TYPE_VAR (0) });
	az_class_define_method ((AZClass *) klass, PROP_ADD, (const unsigned char *) "add", add_sig, set_add_method);
	const AZFunctionSignature *remove_sig = az_function_signature_new_with_this (0, AZ_CLASS_TYPE ((AZClass *) klass), AZ_TYPE_NONE, 1, (const unsigned int[]) { AZ_TYPE_VAR (0) });
	az_class_define_method ((AZClass *) klass, PROP_REMOVE, (const unsigned char *) "remove", remove_sig, set_remove_method);
}

/* The instantiation set<E> interned from the view's element type */
static uint32_t
set_get_signature (const AZImplementation *impl, const void *inst)
{
	const AZCollectionImplementation *coll_impl = (const AZCollectionImplementation *) impl;
	if (!inst || !coll_impl->get_element_type) return 0;
	unsigned int el_type = coll_impl->get_element_type (coll_impl, (AZCollection *) inst);
	if (!el_type) return 0;
	uint32_t params[1] = { el_type };
	return az_signature_get_type (AZ_TYPE_SET, 0, 1, params);
}
