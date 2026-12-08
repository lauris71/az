#ifndef __AZ_GENERICS_H__
#define __AZ_GENERICS_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2026
*/

/*
 * Class generics - needed only when implementing generic types
 *
 * Generic manipulation data lives in a side table: AZClass::generic_idx indexes
 * the az_generics table (0 = no generic manipulation). Registered during class
 * construction (az_register_generics) and immutable afterwards, like delegates
 * and allocators.
 */

#include <stddef.h>
#include <stdint.h>

#include <az/az.h>
#include <az/class.h>

#ifdef __cplusplus
extern "C" {
#endif

/* AZClassGenerics::iface_map_off sentinel: the entry is unparameterized */
#define AZ_IFACE_MAP_NONE 0xff

struct _AZClassGenerics {
	/* Generic parameter count (0 = not parameterizable; the entry may still answer instance signatures) */
	uint8_t n_params;
	/* Length of parent_param_map = the parent's param count (0 = plain parent) */
	uint8_t parent_map_len;
	/* Parent parameterization: the parent's params as indices into own params
	 * ([1] for map<K,V> -> collection<V>) */
	const uint8_t *parent_param_map;
	/*
	 * Interface entry parameterizations: the declared interface's params as
	 * indices into own params (the parent_param_map convention), one map per
	 * self interface entry. iface_map_off[i] is the offset of entry i's map
	 * into the iface_maps blob, or AZ_IFACE_MAP_NONE for an unparameterized
	 * entry; the map length is the declared interface head's n_params.
	 */
	const uint8_t *iface_maps;
	const uint8_t *iface_map_off;
	/*
	 * Interface views propagated from parameters (bitmask of own param
	 * indices, at most 8): each marked parameter's interface views are also
	 * views of this family (delegating wrappers - ReferenceOf<Dog> provides
	 * exactly the interfaces Dog provides). The parameter itself never
	 * propagates: a ReferenceOf<Dog> is not a Dog.
	 */
	uint8_t iface_from_params;
	/* Instance-side signature query (class-specific provenance); 0 = none */
	uint32_t (*get_signature) (const AZImplementation *impl, const void *inst);
	/* Escape hatch for computed parameterized parents (NULL = declarative maps) */
	unsigned int (*get_parent_sig) (const AZClass *klass, const uint32_t *params, unsigned int n_params);
	/* Materialization hook: an existing plain typecode, or 0 */
	unsigned int (*materialize) (const AZClass *klass, unsigned int n_params, const uint32_t *params);
};

/*
 * Class generics side table
 *
 * Slot 0 is reserved (no generics).
 */
#define AZ_MAX_CLASS_GENERICS 65536
extern const AZClassGenerics *az_generics[AZ_MAX_CLASS_GENERICS];
/**
 * @brief Register class generics
 *
 * @param generics the generics (has to stay valid for the program lifetime)
 * @return the generics index for AZClass::generic_idx (>= 1; slot 0 is reserved)
 */
unsigned int az_register_generics (const AZClassGenerics *generics);
/**
 * @brief Get the generic manipulation data of a class
 *
 * @return the generics, or NULL when the class has none
 */
static inline const AZClassGenerics *
az_class_generics (const AZClass *klass)
{
	return klass->generic_idx ? az_generics[klass->generic_idx] : NULL;
}

#ifdef __cplusplus
};
#endif

#endif
