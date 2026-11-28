#ifndef __AZ_PACKED_VALUE_H__
#define __AZ_PACKED_VALUE_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016-2019
*/

typedef struct _AZPackedValue AZPackedValue;
typedef struct _AZPackedValue64 AZPackedValue64;

#include <stdio.h>

#include <az/types.h>
#include <az/convert.h>
#include <az/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AZ_PACKED_VALUE_MAX_SIZE 16

/**
 * @brief A convenience structure that holds both an _AZImplementation and the value
 * 
 * As a plain _AZValue it can hold values of up to 16 bytes size.
 */
struct _AZPackedValue {
	const AZImplementation *impl;
	uint64_t filler;
	AZValue v;
} ARIKKEI_ALIGN_16;

#define AZ_PACKED_VALUE_TYPE(v) AZ_IMPL_TYPE((v)->impl)

/**
 * @brief An extension of _AZPackedValue for value size up to 64 bytes
 * 
 */
struct _AZPackedValue64 {
	union {
		struct {
			const AZImplementation* impl;
			uint64_t filler;
			AZValue64 v;
		};
		struct {
			AZPackedValue packed_val;
			uint8_t data[48];
		};
	};
} ARIKKEI_ALIGN_16;

static inline void
az_packed_value_init(AZPackedValue *dst, const AZImplementation *impl)
{
	dst->impl = impl;
	az_value_init_raw(impl, &dst->v);
}

static inline int
az_packed_value_init_autobox(AZPackedValue *dst, const AZImplementation *impl)
{
	return az_value_init(impl, &dst->impl, &dst->v, AZ_PACKED_VALUE_MAX_SIZE);
}

static inline void
az_packed_value_clear (AZPackedValue *val)
{
	if (val->impl && AZ_IMPL_IS_REFERENCE(val->impl) && val->v.reference) {
		az_reference_unref ((AZReferenceClass *) val->impl, val->v.reference);
	}
	val->impl = NULL;
}

void az_packed_value_set(AZPackedValue *dst, const AZImplementation *impl, void *inst);

static inline void
az_packed_value_set_from_val(AZPackedValue *dst, const AZImplementation *impl, const AZValue *val)
{
	az_packed_value_set(dst, impl, az_value_get_inst_raw(impl, val));
}

static inline void az_packed_value_set_from_type(AZPackedValue *dst, unsigned int type, void *inst)
{
	az_packed_value_set(dst, AZ_IMPL_FROM_TYPE(type), inst);
}

int az_packed_value_set_autobox(AZPackedValue *dst, const AZImplementation *impl, void *inst);

static inline void
az_packed_value_set_from_val_autobox(AZPackedValue *dst, const AZImplementation *impl, const AZValue *val)
{
	az_packed_value_set_autobox(dst, impl, az_value_get_inst_raw(impl, val));
}

static inline void az_packed_value_set_from_type_autobox(AZPackedValue *dst, unsigned int type, void *inst)
{
	az_packed_value_set_autobox(dst, AZ_IMPL_FROM_TYPE(type), inst);
}

/**
 * @brief Set a packed value to a copy of the source, releasing the old content
 *
 * @param dst the destination value (previously initialized)
 * @param src_impl the source implementation (NULL for untyped null)
 * @param src the source value
 */
static inline void
az_packed_value_copy (AZPackedValue *dst, const AZImplementation *src_impl, const AZValue *src)
{
	if (src == &dst->v) return;
	if (src_impl && AZ_IMPL_IS_REFERENCE(src_impl) && src->reference) {
		az_reference_ref (src->reference);
	}
	if (dst->impl && AZ_IMPL_IS_REFERENCE(dst->impl) && dst->v.reference) {
		az_reference_unref ((AZReferenceClass *) dst->impl, dst->v.reference);
	}
	dst->impl = src_impl;
	dst->v = *src;
}

/**
 * @brief Move the content of a packed value, releasing the old content of dst
 *
 * The source is passed as a packed value because it is invalidated
 * (a move has to clear the source container).
 */
static inline void
az_packed_value_transfer(AZPackedValue *dst, AZPackedValue *src)
{
	if (dst == src) return;
	if (dst->impl && AZ_IMPL_IS_REFERENCE(dst->impl) && dst->v.reference) {
		az_reference_unref ((AZReferenceClass *) dst->impl, dst->v.reference);
	}
	*dst = *src;
	src->impl = NULL;
}

ARIKKEI_INLINE void
az_packed_value_set_boolean (AZPackedValue *val, unsigned int boolean_v)
{
	if (val->impl && AZ_IMPL_IS_REFERENCE(val->impl) && val->v.reference) az_reference_unref ((AZReferenceClass *) val->impl, val->v.reference);
	val->impl = (AZImplementation *) az_type_get_class(AZ_TYPE_BOOLEAN);
	val->v.boolean_v = boolean_v;
}

ARIKKEI_INLINE void
az_packed_value_set_int (AZPackedValue *value, unsigned int type, int val)
{
	if (value->impl && AZ_IMPL_IS_REFERENCE(value->impl) && value->v.reference) az_reference_unref ((AZReferenceClass *) value->impl, value->v.reference);
	value->impl = (AZImplementation *) az_type_get_class(type);
	value->v.int32_v = val;
}

ARIKKEI_INLINE void
az_packed_value_set_unsigned_int (AZPackedValue *value, unsigned int type, unsigned int val)
{
	if (value->impl && AZ_IMPL_IS_REFERENCE(value->impl) && value->v.reference) az_reference_unref ((AZReferenceClass *) value->impl, value->v.reference);
	value->impl = (AZImplementation *) az_type_get_class(type);
	value->v.uint32_v = val;
}

ARIKKEI_INLINE void
az_packed_value_set_i64 (AZPackedValue *value, int64_t val)
{
	if (value->impl && AZ_IMPL_IS_REFERENCE(value->impl) && value->v.reference) az_reference_unref ((AZReferenceClass *) value->impl, value->v.reference);
	value->impl = (AZImplementation *) az_type_get_class(AZ_TYPE_INT64);
	value->v.int64_v = val;
}

ARIKKEI_INLINE void
az_packed_value_set_u64 (AZPackedValue *value, uint64_t val)
{
	if (value->impl && AZ_IMPL_IS_REFERENCE(value->impl) && value->v.reference) az_reference_unref ((AZReferenceClass *) value->impl, value->v.reference);
	value->impl = (AZImplementation *) az_type_get_class(AZ_TYPE_UINT64);
	value->v.uint64_v = (uint64_t) val;
}

ARIKKEI_INLINE void
az_packed_value_set_float (AZPackedValue *value, float val)
{
	if (value->impl && AZ_IMPL_IS_REFERENCE(value->impl) && value->v.reference) az_reference_unref ((AZReferenceClass *) value->impl, value->v.reference);
	value->impl = (AZImplementation *) az_type_get_class(AZ_TYPE_FLOAT);
	value->v.float_v = val;
}

ARIKKEI_INLINE void
az_packed_value_set_double (AZPackedValue *value, double val)
{
	if (value->impl && AZ_IMPL_IS_REFERENCE(value->impl) && value->v.reference) az_reference_unref ((AZReferenceClass *) value->impl, value->v.reference);
	value->impl = (AZImplementation *) az_type_get_class(AZ_TYPE_DOUBLE);
	value->v.double_v = val;
}

ARIKKEI_INLINE void
az_packed_value_set_pointer (AZPackedValue *value, const void *val)
{
	if (value->impl && AZ_IMPL_IS_REFERENCE(value->impl) && value->v.reference) az_reference_unref ((AZReferenceClass *) value->impl, value->v.reference);
	value->impl = (AZImplementation *) az_type_get_class(AZ_TYPE_POINTER);
	value->v.pointer_v = (void *) val;
}

ARIKKEI_INLINE void
az_packed_value_set_implementation (AZPackedValue *value, AZImplementation *val)
{
	if (value->impl && AZ_IMPL_IS_REFERENCE(value->impl) && value->v.reference) az_reference_unref ((AZReferenceClass *) value->impl, value->v.reference);
	value->impl = (AZImplementation *) az_type_get_class(AZ_TYPE_IMPLEMENTATION);
	value->v.block = val;
}

ARIKKEI_INLINE void
az_packed_value_set_class (AZPackedValue *value, AZClass *val)
{
	if (value->impl && AZ_IMPL_IS_REFERENCE(value->impl) && value->v.reference) az_reference_unref ((AZReferenceClass *) value->impl, value->v.reference);
	value->impl = (AZImplementation *) az_type_get_class(AZ_TYPE_CLASS);
	value->v.block = val;
}

void az_packed_value_set_reference (AZPackedValue *value, unsigned int type, AZReference *ref);
#define az_packed_value_set_string(v, s) az_packed_value_set_reference (v, AZ_TYPE_STRING, (AZReference *) (s))

ARIKKEI_INLINE void
az_packed_value_transfer_reference (AZPackedValue *value, unsigned int type, AZReference *ref)
{
	if (value->impl && AZ_IMPL_IS_REFERENCE(value->impl) && value->v.reference) az_reference_unref ((AZReferenceClass *) value->impl, value->v.reference);
	value->impl = (AZImplementation *) az_type_get_class(type);
	value->v.reference = ref;
}

ARIKKEI_INLINE void
az_packed_value_transfer_string (AZPackedValue *value, AZString *str)
{
	if (value->impl && AZ_IMPL_IS_REFERENCE(value->impl) && value->v.reference) az_reference_unref ((AZReferenceClass *) value->impl, value->v.reference);
	value->impl = (AZImplementation *) az_type_get_class(AZ_TYPE_STRING);
	value->v.string = str;
}


/**
 * @brief Convert a packed value to the given type
 *
 * Frontend to az_value_convert. The old content of @c dst is released
 * and @c dst is left untouched if the conversion fails. In-place conversion
 * (@c dst == @c from) consumes the old content.
 *
 * @param dst the destination value (previously initialized)
 * @param from_impl the source implementation (NULL for untyped null)
 * @param from_val the source value
 * @param to_type the target type
 * @param conversion_type the maximum allowed conversion category
 * @return the conversion result (AZ_CONVERSION_EXACT/ROUNDED/CLAMPED/FAILED)
 */
AZConversionResult az_packed_value_convert (AZPackedValue *dst, const AZImplementation *from_impl, const AZValue *from_val, unsigned int to_type, AZConversionType conversion_type);

static inline void
az_packed_value_set_from_type_value (AZPackedValue *dst, unsigned int type, const AZValue *val)
{
	az_packed_value_set_from_val(dst, AZ_IMPL_FROM_TYPE(type), val);
}

#define az_packed_value_set_from_impl_value az_packed_value_set_from_val
#define az_packed_value_set_from_impl_instance az_packed_value_set



#ifdef __cplusplus
};
#endif


#endif
