#define __AZ_VALUE_ARRAY_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016
*/

#include <stdlib.h>
#include <string.h>

#include <arikkei/arikkei-utils.h>
#include <arikkei/arikkei-iolib.h>

#include <az/boxed-value.h>
#include <az/private.h>
#include <az/extend.h>
#include <az/signature.h>

#include "value-array.h"

static void value_array_class_init (AZValueArrayClass *klass);
static void value_array_init (AZValueArrayClass *klass, AZValueArray *varray);
static void value_array_finalize (AZValueArrayClass *klass, AZValueArray *varray);
static unsigned int value_array_ensure_room16 (AZValueArray *varray, unsigned int idx, unsigned int req16);

static int64_t varray_to_string (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen);
/* AZCollection implementation */
static unsigned int value_array_get_element_type (const AZCollectionImplementation *collection_impl, AZCollection *collection_inst);
static uint64_t value_array_get_size (const AZCollectionImplementation *collection_impl, AZCollection *collection_inst);
static unsigned int value_array_contains (const AZCollectionImplementation *collection_impl, AZCollection *collection_inst, const AZImplementation *impl, const void *inst);
/* AZList implementation */
static const AZImplementation *value_array_get_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, AZValue *val, unsigned int size);
static int value_array_set_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, const AZImplementation *impl, void *inst);

static uint32_t varray_get_signature (const AZImplementation *impl, const void *inst);

/* value-array<E> implements list<E>: the interface's params as indices into
 * own params; the instance-side signature is answered from the runtime element
 * type (instances of one class carry different instantiations) */
static const uint8_t varray_iface_maps[1] = { 0 };
static const uint8_t varray_iface_map_off[1] = { 0 };
static const AZClassGenerics varray_generics = {
	.n_params = 1,
	.iface_maps = varray_iface_maps,
	.iface_map_off = varray_iface_map_off,
	.get_signature = varray_get_signature,
};

unsigned int
az_value_array_get_type (void)
{
	static unsigned int type = 0;
	unsigned int t = AZ_TYPE_READ(type);
	if (t) return t;
	AZ_TYPES_LOCK();
	if (!type) {
		az_register_type (&type, (const uint8_t *) "AZValueArray", AZ_TYPE_REFERENCE, sizeof (AZValueArrayClass), sizeof (AZValueArray), AZ_FLAG_FINAL,
			1, 0,
			(void (*) (AZClass *)) value_array_class_init,
			(void (*) (const AZImplementation *, void *)) value_array_init,
			(void (*) (const AZImplementation *, void *)) value_array_finalize);
	}
	t = type;
	AZ_TYPES_UNLOCK();
	return t;
}

AZValueArray *
az_value_array_new(unsigned int el_type, unsigned int length)
{
	AZValueArray *varray = (AZValueArray *) az_instance_new (AZ_TYPE_VALUE_ARRAY);
	varray->el_type = el_type;
	az_value_array_set_length (varray, length);
	return varray;
}

static void
value_array_class_init (AZValueArrayClass *klass)
{
	klass->default_size = 4;
	az_class_declare_interface ((AZClass*) klass, 0, AZ_TYPE_LIST, ARIKKEI_OFFSET(AZValueArrayClass, list_impl), 0);
	((AZClass *) klass)->generic_idx = (uint16_t) az_register_generics (&varray_generics);
	klass->reference_klass.klass.to_string = varray_to_string;
	klass->list_impl.collection_impl.get_element_type = value_array_get_element_type;
	klass->list_impl.collection_impl.get_size = value_array_get_size;
	klass->list_impl.collection_impl.contains = value_array_contains;
	klass->list_impl.get_element = value_array_get_element;
	klass->list_impl.set_element = value_array_set_element;
}

/* The instantiation value-array<E> interned from the instance's runtime
 * element type */
static uint32_t
varray_get_signature (const AZImplementation *impl, const void *inst)
{
	const AZValueArray *varray = (const AZValueArray *) inst;
	if (!varray->el_type) return 0;
	uint32_t params[1] = { varray->el_type };
	return az_signature_get_type (az_value_array_get_type (), 0, 1, params);
}

static void
value_array_init (AZValueArrayClass *klass, AZValueArray *varray)
{
	varray->el_type = AZ_TYPE_ANY;
	varray->allocated_size = klass->default_size;
	varray->data_size = 0;
	varray->size = 0;
	varray->values = (AZStoreElement *) malloc(varray->allocated_size * sizeof(AZStoreElement));
	varray->data = NULL;
}

static unsigned int
value_array_element_size8 (AZValueArray *varray, unsigned int idx)
{
	if (AZ_IMPL_VALUE_SIZE(varray->values[idx].impl) <= 8) return 0;
	return (AZ_IMPL_VALUE_SIZE(varray->values[idx].impl) + 7) >> 3;
}

static AZValue *
value_array_element_value (AZValueArray *varray, unsigned int idx)
{
	return az_value_store_value_at(varray->values, idx, varray->data);
}

static void
value_array_finalize (AZValueArrayClass *klass, AZValueArray *varray)
{
	for (unsigned int i = 0; i < varray->size; i++) {
		az_value_store_clear_at(varray->values, i);
	}
	free(varray->values);
	if (varray->data) arikkei_aligned_free(varray->data);
}

static int64_t
varray_to_string (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen)
{
	AZValueArray *varray = (AZValueArray *) inst;
	unsigned int pos = 0;
	/* Nothing is written when destination is NULL */
	if (!d) dlen = 0;
	if (d && (pos < dlen)) d[pos] = '[';
	pos++;
	for (unsigned int i = 0; i < varray->size; i++) {
		if (i) {
			if (d && (pos < dlen)) d[pos] = ',';
			pos++;
		}
		void *el_inst;
		const AZImplementation *el_impl = az_value_store_instance_at_autobox(varray->values, i, varray->data, &el_inst);
		pos += az_instance_to_string (el_impl, el_inst, (d) ? d + pos : NULL, (dlen > pos) ? dlen - pos : 0);
	}
	if (d && (pos < dlen)) d[pos] = ']';
	pos++;
	if (d && (pos < dlen)) d[pos] = 0;
	return pos;
}

static unsigned int
value_array_get_element_type (const AZCollectionImplementation *collection_impl, AZCollection *collection_inst)
{
	AZValueArray *varray = (AZValueArray *) collection_inst;
	return varray->el_type;
}

static uint64_t
value_array_get_size (const AZCollectionImplementation *collection_impl, AZCollection *collection_inst)
{
	AZValueArray *varray = (AZValueArray *) collection_inst;
	return varray->size;
}

static unsigned int
value_array_contains (const AZCollectionImplementation *collection_impl, AZCollection *collection_inst, const AZImplementation *impl, const void *inst)
{
	AZValueArray *varray = (AZValueArray *) collection_inst;
	for (unsigned int i = 0; i < varray->size; i++) {
		if (varray->values[i].impl != impl) continue;
		if (!impl) return 1;
		if (!AZ_IMPL_VALUE_SIZE(varray->values[i].impl)) return 1;
		const AZValue *val = az_value_store_value_at(varray->values, i, varray->data);
		if (AZ_IMPL_IS_BLOCK(impl)) {
			if (inst == val->block) return 1;
		} else {
			if (!memcmp (val, inst, AZ_IMPL_VALUE_SIZE(varray->values[i].impl))) return 1;
		}
	}
	return 0;
}

static const AZImplementation *
value_array_get_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, AZValue *val, unsigned int size)
{
	AZValueArray *varray = (AZValueArray *) list_inst;
	if (varray->values[idx].impl) {
		{
		const AZImplementation *result;
		if (az_value_copy (varray->values[idx].impl, &result, val, size, az_value_store_value_at(varray->values, idx, varray->data)) != AZ_OK) return NULL;
		return result;
	}
	}
	return varray->values[idx].impl;
}

static int
value_array_set_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, const AZImplementation *impl, void *inst)
{
	AZValueArray *varray = (AZValueArray *) list_inst;
	az_value_array_set_element(varray, idx, impl, inst);
	return 0;
}

int
az_value_array_set_length (AZValueArray* varray, unsigned int length)
{
	unsigned int i;
	if (length < varray->size) {
		/* Elements are removed from the back; their data-pool slots were at the
		 * pool's tail (the pool is packed in element order), so the remaining
		 * elements stay compact - no compaction needed */
		for (i = length; i < varray->size; i++) {
			az_value_store_clear_at(varray->values, i);
		}
		varray->size = length;
	} else if (length > varray->size) {
		if (length > varray->allocated_size) {
			AZStoreElement *newvalues = (AZStoreElement *) realloc (varray->values, length * sizeof(AZStoreElement));
			if (!newvalues) return AZ_OUT_OF_MEMORY;
			varray->values = newvalues;
			varray->allocated_size = length;
		}
		for (i = varray->size; i < length; i++) {
			varray->values[i].impl = NULL;
		}
		varray->size = length;
	}
	return AZ_OK;
}

const AZImplementation *
az_value_array_get_element(AZValueArray *varray, unsigned int idx, AZValue *val, unsigned int size)
{
	if (varray->values[idx].impl) {
		{
		const AZImplementation *result;
		if (az_value_copy (varray->values[idx].impl, &result, val, size, az_value_store_value_at(varray->values, idx, varray->data)) != AZ_OK) return NULL;
		return result;
	};
	}
	return varray->values[idx].impl;
}

/*
 * Rebuilds the data pool, packed in element order, reserving req16 slots for
 * element idx at its (packed) position. The content of all other big elements
 * is moved to their new positions. Returns the position of the reserved room.
 */
static unsigned int
value_array_ensure_room16 (AZValueArray* varray, unsigned int idx, unsigned int req16)
{
	unsigned int total16 = req16;
	unsigned int i;
	for (i = 0; i < varray->size; i++) {
		if (i == idx) continue;
		if (varray->values[i].impl) {
			unsigned int size8 = value_array_element_size8 (varray, i);
			if (size8) total16 += (size8 + 1) / 2;
		}
	}
	if (!total16) {
		if (varray->data) arikkei_aligned_free(varray->data);
		varray->data = NULL;
		varray->data_size = 0;
		return 0;
	}
	AZValue *newdata = (AZValue *) arikkei_aligned_alloc(16, total16 * sizeof (AZValue));
	unsigned int pos = 0;
	unsigned int result = 0;
	for (i = 0; i < varray->size; i++) {
		if (i == idx) {
			result = pos;
			pos += req16;
			continue;
		}
		if (varray->values[i].impl) {
			unsigned int size8 = value_array_element_size8 (varray, i);
			if (size8) {
				unsigned int size16 = (size8 + 1) / 2;
				memcpy (newdata + pos, varray->data + varray->values[i].val_idx, size16 * sizeof (AZValue));
				varray->values[i].val_idx = pos;
				pos += size16;
			}
		}
	}
	if (varray->data) arikkei_aligned_free (varray->data);
	varray->data = newdata;
	varray->data_size = total16;
	return result;
}

int
az_value_array_set_element(AZValueArray *varray, unsigned int idx, const AZImplementation *impl, void *inst)
{
	if (idx >= varray->size) return AZ_INVALID_VALUE;
	int fit = az_value_fits_type (impl, inst, varray->el_type);
	if (fit != AZ_OK) return fit;
	unsigned int old_big = 0;
	if (varray->values[idx].impl) {
		old_big = az_value_store_clear_at(varray->values, idx);
	}
	varray->values[idx].impl = impl;
	unsigned int new_big = az_value_store_block_size(impl);
	if (old_big || new_big) {
		/* Rebuild the pool with the new requirement (reclaims the old slots if any) */
		varray->values[idx].val_idx = value_array_ensure_room16 (varray, idx, new_big);
	}
	if (impl) {
		if (!new_big) {
			az_value_set_raw(impl, (AZValue *) varray->values[idx].val, inst);
		} else {
			az_value_set_raw(impl, varray->data + varray->values[idx].val_idx, inst);
		}
	}
	return AZ_OK;
}

int
az_value_array_set_element_from_val (AZValueArray* varray, unsigned int idx, const AZImplementation* impl, const AZValue* val)
{
	const AZImplementation *content_impl;
	void *inst = az_value_get_inst(impl, val, &content_impl);
	return az_value_array_set_element(varray, idx, content_impl, inst);
}

int
az_value_array_transfer_element (AZValueArray* varray, unsigned int idx, const AZImplementation* impl, const AZValue* val)
{
	if (idx >= varray->size) return AZ_INVALID_VALUE;
	if (impl == AZ_IMPL_FROM_TYPE(AZ_TYPE_BOXED_VALUE)) {
		AZBoxedValue *boxed = (AZBoxedValue *) val->reference;
		val = &boxed->val;
		impl = &boxed->klass->impl;
	}
	const AZImplementation *check_impl;
	void *check_inst = az_value_get_inst (impl, val, &check_impl);
	int fit = az_value_fits_type (check_impl, check_inst, varray->el_type);
	if (fit != AZ_OK) return fit;
	unsigned int old_big = 0;
	if (varray->values[idx].impl) {
		old_big = az_value_store_clear_at(varray->values, idx);
	}
	varray->values[idx].impl = impl;
	unsigned int new_big = az_value_store_block_size(impl);
	if (old_big || new_big) {
		varray->values[idx].val_idx = value_array_ensure_room16 (varray, idx, new_big);
	}
	if (impl) {
		if (!new_big) {
			az_value_transfer_raw(impl, (AZValue *) varray->values[idx].val, val);
		} else {
			az_value_transfer_raw(impl, varray->data + varray->values[idx].val_idx, val);
		}
	}
	return AZ_OK;
}




