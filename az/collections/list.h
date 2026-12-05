#ifndef __AZ_LIST_H__
#define __AZ_LIST_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016
*/

#define AZ_TYPE_LIST (az_list_get_type ())

typedef struct _AZList AZList;
typedef struct _AZListImplementation AZListImplementation;
typedef struct _AZListClass AZListClass;

#include <az/collections/collection.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
* An hybrid interface that allows sequential access by index
* The iterator of a list is always unsigned integer
*/

struct _AZListImplementation {
	AZCollectionImplementation collection_impl;
	const AZImplementation *(*get_element) (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, AZValue *val, unsigned int size);
	/* Replace in place: no growth or shrink */
	int (*set_element) (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, const AZImplementation *impl, void *inst);
	/* Insert at an index (later elements shift up); idx <= size, and
	 * insert_element(size, el) is append */
	int (*insert_element) (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, const AZImplementation *impl, void *inst);
	int (*remove_element) (const AZListImplementation *list_impl, void *list_inst, unsigned int idx);
};

struct _AZListClass {
	AZCollectionClass collection_class;
};

unsigned int az_list_get_type (void);

static inline const AZImplementation *
az_list_get_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, AZValue *val, unsigned int size)
{
	return list_impl->get_element (list_impl, list_inst, idx, val, size);
}

/**
 * @brief Replace the element at an index (no growth or shrink)
 *
 * @return AZ_OK, or an error code (AZ_NOT_IMPLEMENTED when set_element is not
 * provided)
 */
static inline int
az_list_set_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, const AZImplementation *impl, void *inst)
{
	if (!list_impl->set_element) {
		return AZ_NOT_IMPLEMENTED;
	}
	return list_impl->set_element (list_impl, list_inst, idx, impl, inst);
}

/**
 * @brief Insert an element at an index (later elements shift up)
 *
 * idx must be <= the size; inserting at size is append.
 *
 * @return AZ_OK, or an error code (AZ_NOT_IMPLEMENTED when insert_element is
 * not provided)
 */
static inline int
az_list_insert_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx, const AZImplementation *impl, void *inst)
{
	if (!list_impl->insert_element) {
		return AZ_NOT_IMPLEMENTED;
	}
	return list_impl->insert_element (list_impl, list_inst, idx, impl, inst);
}

/**
 * @brief Remove the element at an index (later elements shift down)
 *
 * @return AZ_OK, or an error code (AZ_NOT_IMPLEMENTED when remove_element is
 * not provided)
 */
static inline int
az_list_remove_element (const AZListImplementation *list_impl, void *list_inst, unsigned int idx)
{
	if (!list_impl->remove_element) {
		return AZ_NOT_IMPLEMENTED;
	}
	return list_impl->remove_element (list_impl, list_inst, idx);
}

#ifdef __cplusplus
};
#endif

#endif

