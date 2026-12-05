#ifndef __AZ_REFERENCE_OF_H__
#define __AZ_REFERENCE_OF_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2017
*/

typedef struct _AZReferenceOf AZReferenceOf;
typedef struct _AZReferenceOfClass AZReferenceOfClass;

#define AZ_TYPE_ABSTRACT_REFERENCE_OF az_abstract_reference_of_get_type ()
#define AZ_TYPE_REFERENCE_OF(t) az_reference_of_get_type (t)

#include <arikkei/arikkei-utils.h>

#include <az/reference.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Composite type that embeds a value instance in a reference
 *
 * Value types only: the contained instance lives inside the reference
 * instance (no separate allocation) and is initialized with the generic
 * instance init. Blocks are not wrapped - a block needs an initialization
 * path with arbitrary arguments, which the composite cannot offer; plain
 * reference constructors are the answer for those.
 *
 * Alignment - max (reference alignment, contained instance alignment)
 * Properly aligns the instance inside the reference instance
 */

struct _AZReferenceOf {
	AZReference reference;
};

struct _AZReferenceOfClass {
	AZReferenceClass reference_klass;
	unsigned int instance_type;
};

unsigned int az_abstract_reference_of_get_type (void);
unsigned int az_reference_of_get_type (unsigned int instance_type);

AZReferenceOf *az_reference_of_new (unsigned int inst_type);
/**
 * @brief Create a reference with the value copied bitwise into it
 *
 * Value types only (the value is the instance). Contained references are not
 * held - the copy is bitwise.
 */
AZReferenceOf *az_reference_of_new_value (unsigned int inst_type, const AZValue *value);

ARIKKEI_INLINE unsigned int
az_type_is_a_reference_of (unsigned int type, unsigned int referenced_type)
{
	AZClass *klass = az_type_get_class (type);
	return AZ_TYPE_IS_REFERENCE(type) &&
		az_type_is_a (type, AZ_TYPE_ABSTRACT_REFERENCE_OF) &&
		az_type_is_a (((AZReferenceOfClass *) klass)->instance_type, referenced_type);
}

ARIKKEI_INLINE void *
az_reference_of_get_instance (AZReferenceOfClass *ref_klass, AZReferenceOf *ref)
{
	AZClass *inst_class = az_type_get_class (ref_klass->instance_type);
	unsigned int pos = ((unsigned int) sizeof (AZReferenceOf) + inst_class->alignment) & ~inst_class->alignment;
	return (void *) ((char *) (ref) + pos);
}

#ifdef __cplusplus
};
#endif

#endif
