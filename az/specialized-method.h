#ifndef __AZ_SPECIALIZED_METHOD_H__
#define __AZ_SPECIALIZED_METHOD_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2026
*/

#include <stdint.h>

#include <az/function.h>
#include <az/field.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup specialized-method Specialized (bound) method values
 *
 * The adapter returned by function fetches for hidden-receiver slots
 * (AZ_FIELD_FLAG_HIDDEN_RECEIVER). It binds the receiver - the query
 * typecode - into the slot's target function: the presented signature is the
 * call shape (the receiver parameter elided) and invoke prepends the receiver
 * as the target's first argument. The value is 16 bytes: it is stored in an
 * AZValue directly, never boxed, never freed (the field is statically
 * allocated and immutable).
 */

typedef struct _AZSpecializedMethod AZSpecializedMethod;
typedef struct _AZSpecializedMethodClass AZSpecializedMethodClass;

struct _AZSpecializedMethod {
	/* The target slot (statically allocated, permanent) */
	const AZField *field;
	/* The defining type as parameterized by the query (substitution source) */
	uint32_t def_type;
	/* The hidden receiver: the query typecode */
	uint32_t type;
};

struct _AZSpecializedMethodClass {
	AZClass klass;
	AZFunctionImplementation function_impl;
};

/**
 * @brief Get the type of specialized method values
 */
unsigned int az_specialized_method_get_type (void);

/**
 * @brief Set up a specialized method value
 */
void az_specialized_method_setup (AZSpecializedMethod *spec, const AZField *field, unsigned int def_type, unsigned int type);

#ifdef __cplusplus
};
#endif

#endif
