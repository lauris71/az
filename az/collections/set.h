#ifndef __AZ_SET_H__
#define __AZ_SET_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2026
*/

#define AZ_TYPE_SET (az_set_get_type ())

typedef struct _AZSet AZSet;
typedef struct _AZSetImplementation AZSetImplementation;
typedef struct _AZSetClass AZSetClass;

#include <az/collections/collection.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
* An hybrid interface that allows unordered access by element
*
* Mutation verbs follow the slot handle: the element itself designiates the
* slot, so the store verb is add (insert-or-replace an equal element). A
* missing add/remove virtual answers AZ_NOT_IMPLEMENTED - the operation is not
* available on this implementation (read-only view).
*/

struct _AZSetImplementation {
	AZCollectionImplementation collection_impl;
	int (*add) (const AZSetImplementation *set_impl, AZSet *set_inst, const AZImplementation *el_impl, void *el_inst);
	int (*remove) (const AZSetImplementation *set_impl, AZSet *set_inst, const AZImplementation *el_impl, const void *el_inst);
};

struct _AZSetClass {
	AZCollectionClass collection_class;
};

unsigned int az_set_get_type (void);

/**
 * @brief Add an element (insert-or-replace an equal element)
 *
 * @return AZ_OK, or an error code (AZ_NOT_IMPLEMENTED when add is not provided)
 */
static inline int
az_set_add (const AZSetImplementation *set_impl, AZSet *set_inst, const AZImplementation *el_impl, void *el_inst)
{
	if (!set_impl->add) {
		return AZ_NOT_IMPLEMENTED;
	}
	return set_impl->add (set_impl, set_inst, el_impl, el_inst);
}

/**
 * @brief Remove the equal element
 *
 * @return AZ_OK, AZ_NOT_FOUND when no equal element exists, or an error code
 * (AZ_NOT_IMPLEMENTED when remove is not provided)
 */
static inline int
az_set_remove (const AZSetImplementation *set_impl, AZSet *set_inst, const AZImplementation *el_impl, const void *el_inst)
{
	if (!set_impl->remove) {
		return AZ_NOT_IMPLEMENTED;
	}
	return set_impl->remove (set_impl, set_inst, el_impl, el_inst);
}

#ifdef __cplusplus
};
#endif

#endif
