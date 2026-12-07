#ifndef __AZ_ARRAY_LIST_H__
#define __AZ_ARRAY_LIST_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2025-2026
*/

#define AZ_TYPE_ARRAY_LIST az_array_list_get_type ()

typedef struct _AZArrayList AZArrayList;
typedef struct _AZArrayListClass AZArrayListClass;

#include <az/collections/list.h>
#include <az/reference.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief A resizable array of elements stored as [impl,value] entries.
 *
 * It is a final reference type: instances are created with az_array_list_new (refcount born at 1)
 * and released with az_array_list_unref. If the containers want to present the list interface
 * they have to forward it themselves.
 *
 * A fresh instance is created and configured in one call (az_array_list_new) with the
 * element type and element storage size. The array grows automatically
 * if full; growth reallocates the entry array.
 *
 * The list API copies elements. Stored values are autoboxed when they do not fit into the
 * element slot: element sizes below 16 reserve a full 16-byte value, larger sizes are rounded up
 * to a multiple of 16. Boxed values passed to the API are unboxed transparently before use
 * (boxed interfaces are opaque block values like any other). The passed instance is copied and
 * does not need to outlive the call.
 *
 * Entry layout: every entry is an { impl, value } pair - the implementation pointer at offset 0
 * and the value payload at entry_offset, with entry_size the entry stride. The layout is
 * computed by az_array_list_new (never caller-supplied):
 *   - entry_offset is 8 when every stored value needs at most 8-byte alignment, i.e. the
 *     element type is a block type (the value is the pointer) or a final value type whose class
 *     alignment is <= 8. A 16-byte payload then gives the compact 24-byte entry.
 *   - entry_offset is 16 otherwise (non-final value types, whose subtypes may require 16-byte
 *     alignment).
 * Both stay fixed for the lifetime of the list.
 *
 * Restrictions:
 * - Any mutation (append, insert, set_element, remove, clear - and growth, which reallocates the
 *   entry array) makes outstanding element pointers stale. Do not hold elem_impl/elem_inst or
 *   get_element results across mutations.
 *
 * The collection and list interfaces access elements.
 */
struct _AZArrayList {
    AZReference reference;

    unsigned int elem_type;
    /* Entry layout, set at init - see the layout notes above */
    unsigned int entry_size;
    uint16_t entry_offset;
    uint64_t size;

    /* These are internally managed */
    unsigned int allocated_size;
    void *entries;
};

struct _AZArrayListClass {
	/* The list interface is implemented, not subclassed */
	AZReferenceClass klass;
	AZListImplementation list_impl;
    unsigned int default_size;
};

extern AZArrayListClass *AZArrayListKlass;

unsigned int az_array_list_get_type (void);

/**
 * @brief Create and configure a new list instance
 *
 * @param el_type the element type (all its subtypes are accepted)
 * @param elem_size the element storage size (0 or < 16 reserves 16, larger rounded up to 16)
 * @return the new list (refcount 1), or NULL on invalid arguments or allocation failure
 */
AZArrayList *az_array_list_new(unsigned int el_type, unsigned int elem_size);

/**
 * @brief Reserve entry storage for at least size elements (growth only)
 *
 * @param alist the list
 * @param size the initial allocated size
 * @return AZ_OK or error code
 */
int az_array_list_reserve(AZArrayList *alist, unsigned int size);

/**
 * @brief Drop a reference (destroys the list when the last reference goes)
 */
void az_array_list_unref(AZArrayList *alist);

/**
 * @brief Number of elements
 */
static inline uint64_t
az_array_list_size (const AZArrayList *alist)
{
	return alist->size;
}

/**
 * @brief Implementation of the element at idx
 */
static inline const AZImplementation *
az_array_list_elem_impl (const AZArrayList *alist, unsigned int idx)
{
	return *(const AZImplementation *const *) ((const uint8_t *) alist->entries + (size_t) idx * alist->entry_size);
}

/**
 * @brief Raw stored instance of the element at idx
 *
 * az_value_get_inst unboxes if the slot stores a boxed AZValue.
 */
static inline const void *
az_array_list_elem_inst (const AZArrayList *alist, unsigned int idx)
{
	return (const uint8_t *) alist->entries + (size_t) idx * alist->entry_size + alist->entry_offset;
}

/**
 * @brief Copy the element at idx into val (az_value_copy semantics)
 *
 * @return the implementation actually copied into val, or NULL
 */
static inline const AZImplementation *
az_array_list_get_element (AZArrayList *alist, unsigned int idx, AZValue *val, unsigned int size)
{
	return az_list_get_element(&AZArrayListKlass->list_impl, alist, idx, val, size);
}

/**
 * @brief Remove all elements
 */
void az_array_list_clear(AZArrayList *alist);
/**
 * @brief Replace the element at idx with a copy of the given one
 *
 * @return AZ_OK, AZ_INVALID_TYPE if the element type does not match,
 *         AZ_INVALID_VALUE if the index is out of bounds, or an error code
 */
int az_array_list_set_element (AZArrayList *alist, unsigned int idx, const AZImplementation *impl, void *inst);
/**
 * @brief Append a copy of the element at the end
 *
 * @return AZ_OK, AZ_INVALID_TYPE if the element type does not match, or an
 *         error code
 */
int az_array_list_append(AZArrayList *alist, const AZImplementation *impl, void *inst);
/**
 * @brief Insert a copy of the element at idx, shifting the tail
 *
 * @return AZ_OK, AZ_INVALID_TYPE if the element type does not match,
 *         AZ_INVALID_VALUE if the index is out of bounds, or an error code
 */
int az_array_list_insert(AZArrayList *alist, unsigned int idx, const AZImplementation *impl, void *inst);
/**
 * @brief Remove the element at idx, shifting the tail
 *
 * @return AZ_OK, AZ_INVALID_VALUE if the index is out of bounds, or an error
 *         code
 */
int az_array_list_remove(AZArrayList *alist, unsigned int idx);

#ifdef __cplusplus
};
#endif

#endif
