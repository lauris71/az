#define __AZ_MAP_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016
*/

#include <stdlib.h>

#include <az/field.h>
#include <az/interface.h>
#include <az/extend.h>
#include <az/packed-value.h>
#include <az/signature.h>

#include "map.h"

static void map_implementation_init(AZMapImplementation *impl);

static unsigned int keyset_get_element_type (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst);
static uint64_t keyset_get_size (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst);
static unsigned int keyset_contains (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZImplementation *val_impl, const void *val_inst);
static const AZImplementation *keyset_get_iterator (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, AZValue *iter);
static const AZImplementation *keyset_iterator_next (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, AZValue *iter);
static const AZImplementation *keyset_get_element (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZValue *iter, AZValue *val, unsigned int size);

static unsigned int map_type = 0;
static AZMapClass *map_class;

static void map_class_init(AZMapClass *klass);
static uint32_t map_get_signature (const AZImplementation *impl, const void *inst);

/* map<K,V> extends collection<V>: the parent's params as indices into own
 * params (the element type of a map is its values). The instance-side
 * signature is answered from the key- and element-type virtuals (the map view
 * of any implementation reports its parameterization). */
static const uint8_t map_parent_map[1] = { 1 };
static const AZClassGenerics map_generics = {
	.n_params = 2,
	.parent_map_len = 1,
	.parent_param_map = map_parent_map,
	.get_signature = map_get_signature,
};

unsigned int
az_map_get_type (void)
{
	unsigned int t = AZ_TYPE_READ(map_type);
	if (t) return t;
	AZ_TYPES_LOCK();
	if (!map_type) {
		map_class = (AZMapClass *) az_register_interface_type (&map_type, (const unsigned char *) "AZMap", AZ_TYPE_COLLECTION,
			sizeof(AZMapClass), sizeof(AZMapImplementation), 0, AZ_FLAG_ABSTRACT | AZ_FLAG_ZERO_MEMORY,
			0, 0,
			(void (*) (AZClass *)) map_class_init,
			(void (*) (AZImplementation *)) map_implementation_init,
			NULL, NULL);
	}
	t = map_type;
	AZ_TYPES_UNLOCK();
	return t;
}

static void
map_class_init(AZMapClass *klass)
{
	((AZClass *) klass)->generic_idx = (uint16_t) az_register_generics (&map_generics);
}

/* The instantiation map<K,V> interned from the view's key and value types */
static uint32_t
map_get_signature (const AZImplementation *impl, const void *inst)
{
	const AZMapImplementation *map_impl = (const AZMapImplementation *) impl;
	if (!inst || !map_impl->get_key_type || !map_impl->collection_impl.get_element_type) return 0;
	unsigned int key_type = map_impl->get_key_type (map_impl, (AZMap *) inst);
	unsigned int val_type = map_impl->collection_impl.get_element_type (&map_impl->collection_impl, (AZCollection *) inst);
	if (!key_type || !val_type) return 0;
	uint32_t params[2] = { key_type, val_type };
	return az_signature_get_type (AZ_TYPE_MAP, 0, 2, params);
}

static void
map_implementation_init(AZMapImplementation *impl)
{
	az_implementation_init_by_type((AZImplementation *) &impl->keyset_impl, AZ_TYPE_SET);
	impl->keyset_impl.collection_impl.get_element_type = keyset_get_element_type;
	impl->keyset_impl.collection_impl.get_size = keyset_get_size;
	impl->keyset_impl.collection_impl.contains = keyset_contains;
	impl->keyset_impl.collection_impl.get_iterator = keyset_get_iterator;
	impl->keyset_impl.collection_impl.iterator_next = keyset_iterator_next;
	impl->keyset_impl.collection_impl.get_element = keyset_get_element;
}

static unsigned int
keyset_get_element_type (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst)
{
	AZMapImplementation *map_impl = (AZMapImplementation *) ARIKKEI_BASE_ADDRESS(AZMapImplementation,keyset_impl,coll_impl);
	return map_impl->get_key_type(map_impl, (AZMap *) coll_inst);
}

static uint64_t
keyset_get_size (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst)
{
	AZMapImplementation *map_impl = (AZMapImplementation *) ARIKKEI_BASE_ADDRESS(AZMapImplementation,keyset_impl,coll_impl);
	return map_impl->collection_impl.get_size(&map_impl->collection_impl, coll_inst);
}

static unsigned int
keyset_contains (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZImplementation *val_impl, const void *val_inst)
{
	AZMapImplementation *map_impl = (AZMapImplementation *) ARIKKEI_BASE_ADDRESS(AZMapImplementation,keyset_impl,coll_impl);
	return map_impl->contains_key(map_impl, (AZMap *) coll_inst, val_impl, val_inst);
}

static const AZImplementation *
keyset_get_iterator (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, AZValue *iter)
{
	AZMapImplementation *map_impl = (AZMapImplementation *) ARIKKEI_BASE_ADDRESS(AZMapImplementation,keyset_impl,coll_impl);
	return map_impl->collection_impl.get_iterator(&map_impl->collection_impl, coll_inst, iter);
}

static const AZImplementation *
keyset_iterator_next (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, AZValue *iter)
{
	AZMapImplementation *map_impl = (AZMapImplementation *) ARIKKEI_BASE_ADDRESS(AZMapImplementation,keyset_impl,coll_impl);
	return map_impl->collection_impl.iterator_next(&map_impl->collection_impl, coll_inst, iter);
}

static const AZImplementation *
keyset_get_element (const AZCollectionImplementation *coll_impl, AZCollection *coll_inst, const AZValue *iter, AZValue *val, unsigned int size)
{
	AZMapImplementation *map_impl = (AZMapImplementation *) ARIKKEI_BASE_ADDRESS(AZMapImplementation,keyset_impl,coll_impl);
	return map_impl->get_key(map_impl, (AZMap *) coll_inst, iter, val, size);
}
