#define __AZ_SET_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2026
*/

#include <stdlib.h>

#include <az/base.h>
#include <az/extend.h>
#include <az/signature.h>
#include <az/types.h>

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

unsigned int
az_set_get_type (void)
{
	unsigned int t = AZ_TYPE_READ(set_type);
	if (t) return t;
	AZ_TYPES_LOCK();
	if (!set_type) {
		set_class = (AZSetClass *) az_register_interface_type (&set_type, (const unsigned char *) "AZSet", AZ_TYPE_COLLECTION,
			sizeof(AZSetClass), sizeof(AZSetImplementation), 0, AZ_FLAG_ABSTRACT,
			0, 0,
			(void (*) (AZClass *)) set_class_init, NULL, NULL, NULL);
	}
	t = set_type;
	AZ_TYPES_UNLOCK();
	return t;
}

static void
set_class_init (AZSetClass *klass)
{
	((AZClass *) klass)->generic_idx = (uint16_t) az_register_generics (&set_generics);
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
