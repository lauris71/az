#ifndef __AZ_VALUE_H__
#define __AZ_VALUE_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016
*/

#include <stdint.h>
#include <string.h>

#include <arikkei/arikkei-utils.h>

#include <az/class.h>
#include <az/convert.h>
#include <az/complex.h>
#include <az/interface.h>
#include <az/instance.h>
#include <az/reference.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AZ_VALUE_MAX_SIZE 16

/**
 * @brief A convenience union of most common values
 * 
 * Allows an easy access to the most common value and block types in values. The maximum size of an
 * value is 16 bytes - thus complex doubles and 4-component float vectors fit into it.
 *
 * There are two special cases:
 * AZBoxedValue - if the value does not fit into allocated size, it can be boxed - i.e. wrapped into allocated reference
 * AZBoxedInterface - holds the containing value together with interface imolementation and instance
 * So interface values can be either
 * - Naked interfaces (impl is the actual implementation, inst is the instance)
 * - Boxed interfaces - the containing instance, impl and instance pointers are saved into allocated reference
 * The rule is - whenever the holder cannot guarantee interface lifecycle, it has to wrap it into AZBoxedInterface.
 * Naked interfaces are safe for:
 * - function arguments (caller guarantees lifecycle - but the function should not store the interface)
 * - temporary values in local calculations
 * - handles to static interfaces
 */
struct _AZValue {
	union {
		uint32_t boolean_v;
		int8_t int8_v;
		uint8_t uint8_v;
		int16_t int16_v;
		uint16_t uint16_v;
		int32_t int32_v;
		uint32_t uint32_v;
		int64_t int64_v;
		uint64_t uint64_v;
		float float_v;
		double double_v;
		AZComplexFloat cfloat_v;
		AZComplexDouble cdouble_v;
		void *pointer_v;
		void *block;
		AZReference *reference;
		AZString *string;
		AZObject *object;
		uint8_t data[16];
	};
};

/**
 * @brief A convenience union for value sizes up to 64 bytes
 * 
 * An wrapper around _AZValue that can store larger values - up to 64 bytes, thus
 * 4x4 float matrixes fit into it.
 */
struct _AZValue64 {
	AZValue value;
	uint8_t data[48];
};

/**
 * @brief set value to untyped null
 *
 * The untyped null value has zero content and is paired with a NULL implementation
 * (AZ_TYPE_NONE).
 *
 * @param dst the destination value
 */
static inline void
az_value_set_null (AZValue *dst)
{
	dst->block = NULL;
}

/**
 * @brief Initialize a value location, boxing if needed
 *
 * For value types it calls the constructor, for block types sets pointer to null.
 * NULL implementation initializes to untyped null.
 * A value type that does not fit into the destination slot is initialized inside
 * a new boxed value.
 *
 * @param impl the type implementation (NULL for untyped null)
 * @param dst_impl result: the implementation actually stored in dst (@c impl if the value fits, @c AZ_BOXED_VALUE_IMPL if boxed, NULL for untyped null)
 * @param dst the destination value (uninitialized)
 * @param dst_size the size of the destination slot (larger values are boxed)
 * @return AZ_OK, or AZ_OUT_OF_MEMORY if boxing allocation fails
 */
int az_value_init (const AZImplementation *impl, const AZImplementation **dst_impl, AZValue *dst, unsigned int dst_size);

/**
 * @brief Initialize a value location of given type, boxing if needed
 *
 * @param type the type of the value (0 for untyped null)
 * @param dst_impl result: the implementation actually stored in dst (see az_value_init)
 * @param dst the destination value (uninitialized)
 * @param dst_size the size of the destination slot (larger values are boxed)
 * @return AZ_OK, or AZ_OUT_OF_MEMORY if boxing allocation fails
 */
static inline int
az_value_init_by_type (unsigned int type, const AZImplementation **dst_impl, AZValue *dst, unsigned int dst_size)
{
	return az_value_init (type ? AZ_IMPL_FROM_TYPE(type) : NULL, dst_impl, dst, dst_size);
}

/**
 * @brief Initialize a value location (representation-exact, no boxing)
 *
 * For value types it calls the constructor, for block types sets pointer to null.
 * NULL implementation initializes to untyped null.
 * The caller has to know that the content fits the destination.
 *
 * @param impl the type implementation (NULL for untyped null)
 * @param val the destination value (uninitialized)
 */
static inline void
az_value_init_raw (const AZImplementation *impl, AZValue *val)
{
	if (!impl) {
		az_value_set_null (val);
	} else if (AZ_IMPL_IS_VALUE(impl)) {
		az_instance_init_by_type(val, AZ_IMPL_TYPE(impl));
	} else if (AZ_IMPL_IS_BLOCK(impl)) {
		val->block = NULL;
	}
}

/**
 * @brief clear an value location
 *
 * Remove reference hold by the value for reference types. After the operation the val is in uninitialized state.
 *
 * Note: for value types this is a no-op - no destructor is ever run on a value
 * stored in an AZValue. Hence value classes must be trivially copiable and must
 * not rely on instance_finalize (see "Value type (struct) requirements" in
 * class.h).
 *
 * @param impl the value implementation
 * @param val the value to be cleared
 */
static inline void
az_value_clear (const AZImplementation *impl, AZValue *val)
{
	if (impl && (AZ_TYPE_IS_REFERENCE(impl->type))) {
		if (val->reference) az_reference_unref ((AZReferenceClass *) impl, val->reference);
	}
}

/**
 * @brief transfer a value to a new location
 * 
 * Move data from initialized src to uninitialized dst. After the operation src will be uninitialized.
 * If src implementation is NULL dst is set to untyped null.
 * 
 * @param impl the src implementation
 * @param dst the destination (uninitialized)
 * @param src the source value
 */
static inline void
az_value_transfer_raw (const AZImplementation *impl, AZValue *dst, const AZValue *src)
{
	if (dst == src) return;   /* Self-transfer is a no-op */
	if (impl) {
		if (az_class_value_size(AZ_CLASS_FROM_IMPL(impl))) {
			memcpy (dst, src, az_class_value_size(AZ_CLASS_FROM_IMPL(impl)));
		}
	} else {
		/* Untyped null */
		az_value_set_null (dst);
	}
}

/**
 * @brief Transfer a value to a new location, boxing/unboxing if needed
 *
 * If the src value does not fit into the destination slot, it is transferred
 * into a new boxed value. If the src is an AZBoxedValue whose content fits,
 * the content is unboxed to dst. After the transfer src is in uninitialized state.
 *
 * @param impl the src implementation (NULL for untyped null)
 * @param dst_impl result: the implementation actually stored in dst (see az_value_set)
 * @param dst the destination (uninitialized)
 * @param dst_size the size of the destination slot (larger values are boxed)
 * @param src the source value (consumed)
 * @return AZ_OK, or AZ_OUT_OF_MEMORY if boxing allocation fails
 */
int az_value_transfer (const AZImplementation *impl, const AZImplementation **dst_impl, AZValue *dst, unsigned int dst_size, AZValue *src);

/**
 * @brief copy a value to a new location
 *
 * Copy data from initialized src to uninitialized dst. After the operation src will reamin intact.
 * If src implementation is NULL dst is set to untyped null.
 *
 * Note: value types are copied with plain memcpy - no constructor or copy
 * fixup is run, so value classes must be trivially copiable (no owned
 * references, no internal pointers - see "Value type (struct) requirements"
 * in class.h).
 *
 * @param impl the src implementation
 * @param dst the destination (uninitialized)
 * @param src the source value
 */
static inline void
az_value_copy_raw (const AZImplementation *impl, AZValue *dst, const AZValue *src)
{
	/* Self-copy is a caller error: after copy the caller is free to clear src, which
	 * would lose the only reference. We cannot do anything else, so warn and no-op */
	arikkei_return_if_fail (dst != src);
	if (impl) {
		if (az_class_value_size(AZ_CLASS_FROM_IMPL(impl))) {
			memcpy (dst, src, az_class_value_size(AZ_CLASS_FROM_IMPL(impl)));
		}
		if (AZ_IMPL_IS_REFERENCE(impl)) {
			if (src->reference) az_reference_ref (src->reference);
		}
	} else {
		/* Untyped null */
		az_value_set_null (dst);
	}
}

/**
 * @brief Copy a value to a new location, boxing/unboxing if needed
 *
 * Copy data from initialized src to uninitialized dst. After the operation src
 * remains intact. If the src value does not fit into the destination slot, a
 * copy is created inside a new boxed value. If the src is an AZBoxedValue whose
 * content fits, the content is unboxed to dst.
 *
 * @param impl the src implementation (NULL for untyped null)
 * @param dst_impl result: the implementation actually stored in dst (see az_value_set)
 * @param dst the destination (uninitialized)
 * @param dst_size the size of the destination slot (larger values are boxed)
 * @param src the source value (remains intact)
 * @return AZ_OK, or AZ_OUT_OF_MEMORY if boxing allocation fails
 */
int az_value_copy (const AZImplementation *impl, const AZImplementation **dst_impl, AZValue *dst, unsigned int dst_size, const AZValue *src);

/**
 * @brief Set a value from an instance, boxing if needed
 *
 * The instance is the only source a value can be set from (values use
 * az_value_copy/az_value_transfer). If the value does not fit into the
 * destination slot, it is set inside a new boxed value. References are held.
 *
 * @param impl the type implementation (NULL for untyped null)
 * @param dst_impl result: the implementation actually stored in dst (@c impl if the value fits, @c AZ_BOXED_VALUE_IMPL if boxed, NULL for untyped null)
 * @param dst the destination value (uninitialized)
 * @param dst_size the size of the destination slot (larger values are boxed)
 * @param inst the source instance
 * @return AZ_OK, or AZ_OUT_OF_MEMORY if boxing allocation fails
 */
int az_value_set (const AZImplementation *impl, const AZImplementation **dst_impl, AZValue *dst, unsigned int dst_size, void *inst);

/**
 * @brief Set a value of given type from an instance, boxing if needed
 *
 * @param type the type of the instance (0 for untyped null)
 * @param dst_impl result: the implementation actually stored in dst (see az_value_set)
 * @param dst the destination value (uninitialized)
 * @param dst_size the size of the destination slot (larger values are boxed)
 * @param inst the source instance
 * @return AZ_OK, or AZ_OUT_OF_MEMORY if boxing allocation fails
 */
static inline int
az_value_set_by_type (unsigned int type, const AZImplementation **dst_impl, AZValue *dst, unsigned int dst_size, void *inst)
{
	return az_value_set (type ? AZ_IMPL_FROM_TYPE(type) : NULL, dst_impl, dst, dst_size, inst);
}

/**
 * @brief Check that a value fits a slot type (the null admission rule)
 *
 * Untyped null (impl == NULL) is a value only in ANY-typed slots. A typed
 * null (impl != NULL, inst == NULL) is a value only for block types (a null
 * reference). Everything else must fit the slot type. The identity and hash
 * rules mirror this taxonomy (az_instance_is_identical / az_instance_hash).
 *
 * @param impl the value implementation (NULL = untyped null)
 * @param inst the instance (NULL = typed null when impl is given)
 * @param type the slot type
 * @return AZ_OK, AZ_NULL_VALUE (a null not allowed in this slot) or
 * AZ_INVALID_TYPE (the type does not fit the slot)
 */
static inline int
az_value_fits_type (const AZImplementation *impl, const void *inst, unsigned int type)
{
	if (!impl) {
		return (type == AZ_TYPE_ANY) ? AZ_OK : AZ_NULL_VALUE;
	}
	unsigned int vtype = AZ_IMPL_TYPE (impl);
	/* The fit may be established by the instance's inherent signature (the
	 * instantiation naming of a parameterized instance) */
	if (!az_instance_is_a (impl, inst, type)) {
		/* Implements only applies to interface slot types; a primitive slot
		 * accepts only its own (or a supertype) representation */
		if (!AZ_TYPE_IS_INTERFACE (type) || !az_instance_implements (impl, inst, type)) return AZ_INVALID_TYPE;
	}
	if (!inst && !AZ_TYPE_IS_BLOCK (vtype)) return AZ_NULL_VALUE;
	return AZ_OK;
}

/**
 * @brief Set a value from an instance (representation-exact, no boxing)
 *
 * References are held. The caller has to know that the content fits the
 * destination.
 *
 * @param impl the type implementation (NULL for untyped null)
 * @param dst the destination (uninitialized)
 * @param inst the source instance
 */
void az_value_set_raw (const AZImplementation *impl, AZValue *dst, void *inst);

/**
 * @brief Get the instance of a value (representation-exact, no unboxing)
 *
 * For a boxed value the box itself is returned.
 *
 * @param impl the type implementation
 * @param val the source value
 * @return pointer to the instance
 */
static inline void *
az_value_get_inst_raw (const AZImplementation *impl, const AZValue *val)
{
	if (impl && (AZ_IMPL_IS_BLOCK(impl))) {
		return val->block;
	} else {
		return (void *) val;
	}
}

/**
 * @brief Get the instance handle of a value (handle formation)
 *
 * Unboxes boxed values (the content is an ordinary value instance); a boxed
 * interface stays boxed - the box is the only lifecycle-safe handle and the
 * result is typically retained. The naked interface view is produced only in
 * controlled cases (az_boxed_interface_unbox).
 *
 * @param impl the type implementation (NULL for untyped null)
 * @param val the source value
 * @param dst_impl result: the implementation of the returned instance
 * @return pointer to the instance
 */
void *az_value_get_inst (const AZImplementation *impl, const AZValue *val, const AZImplementation **dst_impl);

/**
 * @brief creates a value from serialized data
 * 
 * @param impl the type implementation
 * @param val pointer to uninitialized target value
 * @param s source buffer
 * @param slen  source buffer length
 * @return the number of bytes consumed (0 on error)
 */
int64_t az_value_deserialize (const AZImplementation *impl, AZValue *val, const uint8_t *s, uint64_t slen);

/**
 * @brief Test two values for identity
 *
 * Unboxes boxed values and forwards to az_instance_is_identical. The
 * implementations have to match - different implementations are never
 * identical. See az_instance_is_identical for the identity definition.
 *
 * @param lhs_impl the left value implementation
 * @param lhs the left value
 * @param rhs_impl the right value implementation
 * @param rhs the right value
 * @return 1 if identical, 0 if not
 */
unsigned int az_value_is_identical (const AZImplementation *lhs_impl, const AZValue *lhs, const AZImplementation *rhs_impl, const AZValue *rhs);
/**
 * @brief Test a value and an instance for identity
 *
 * Unboxes boxed values and forwards to az_instance_is_identical; the right
 * side may be a boxed handle.
 *
 * @param lhs_impl the left value implementation
 * @param lhs the left value
 * @param rhs_impl the right instance implementation
 * @param rhs the right instance
 * @return 1 if identical, 0 if not
 */
unsigned int az_value_is_identical_to_inst (const AZImplementation *lhs_impl, const AZValue *lhs, const AZImplementation *rhs_impl, const void *rhs);

/* Transfer reference instance to destination */
/**
 * @brief transfer reference instance to destination
 * 
 * Does not increase reference count.
 * 
 * @param dst_val destination value
 * @param inst reference instance
 */
static inline void
az_value_transfer_reference (AZValue *dst_val, AZReference *inst)
{
	dst_val->reference = inst;
}

/* Copy reference instance to destination */
/**
 * @brief copy reference instance to destination
 * 
 * Increases reference count.
 * 
 * @param dst_val destination value
 * @param inst reference instance
 */
static inline void
az_value_set_reference (AZValue *dst_val, AZReference *inst)
{
	dst_val->reference = inst;
	if (inst) az_reference_ref (inst);
}

/**
 * @brief creates and initializes an array of values
 * 
 * Allocates an array of values according to class alignment and element size.
 * Initializes the values according to @c az_value_init_raw rules.
 * The array has to be freed with arikkei_aligned_free or @c az_value_delete_array.
 *
 * @param impl the type implementation
 * @param length the number of elements
 * @return pointer to the array
 */
void *az_value_new_array(const AZImplementation *impl, unsigned int length);

/**
 * @brief deletes an array of values
 * 
 * Clears the values according to @c az_value_clear rules.
 * Frees the array with arikkei_aligned_free.
 */
void az_value_delete_array(const AZImplementation *impl, void *data, unsigned int length);

/**
 * @brief Convert a value to another type, boxing/unboxing if needed
 *
 * Boxed values are treated transparently (unboxed at input). Boxed interfaces keep
 * the presented view. Nothing is converted to AZ_TYPE_BOXED_VALUE (a boxed value is
 * a storage detail created when the content does not fit into dst, never a target).
 *
 * @param dst_impl the destination implementation (out)
 * @param dst_val the destination value (uninitialized)
 * @param dst_size the size of the destination value storage
 * @param src_impl the source implementation (NULL for untyped null)
 * @param src_val the source value
 * @param to_type the target type
 * @param conversion_type the maximum allowed conversion category
 * @return the conversion result (AZ_CONVERSION_EXACT/ROUNDED/CLAMPED/FAILED)
 */
AZConversionResult az_value_convert (const AZImplementation **dst_impl, AZValue *dst_val, unsigned int dst_size, const AZImplementation *src_impl, const AZValue *src_val, unsigned int to_type, AZConversionType conversion_type);

/**
 * @brief Convert a value in place (dst == src), boxing/unboxing if needed
 *
 * Like az_value_convert, but the value is converted in place. The result obeys
 * the size argument (structs <= size are in plain form, bigger ones are boxed).
 */
AZConversionResult az_value_convert_in_place (const AZImplementation **impl, AZValue *val, unsigned int size, unsigned int to_type, AZConversionType conversion_type);

/**
 * @brief Get the string representation of a value
 *
 * Sees through boxed values/interfaces to their content (Law A).
 *
 * @param impl the type implementation (NULL renders as the null string)
 * @param val the value
 * @param d the destination buffer
 * @param dlen the size of the destination buffer
 * @return the length of the full string
 */
int64_t az_value_to_string (const AZImplementation *impl, const AZValue *val, uint8_t *d, uint64_t dlen);
/**
 * @brief Get the string representation of a value as a new allocation
 *
 * @param impl the type implementation
 * @param val the value
 * @return a newly allocated string (to be freed with free)
 */
uint8_t *az_value_to_string_new (const AZImplementation *impl, const AZValue *val);

/**
 * @brief Invoke function interface stored in value
 * 
 * It resolves interface first, then invokes the function.
 * 
 * @param impl The value implementation
 * @param val The value
 * @param sig The function signature
 * @param ctx The execution context
 * @param ret_impl Pointer to the return implementation (NULL to ignore return)
 * @param ret_val Pointer to the return value buffer (NULL to ignore return)
 * @param ret_size The size of the return value buffer (larger results are boxed)
 * @param ... 
 * @return unsigned int 
 */
int az_value_invoke_by_signature_va (const AZImplementation *impl, const AZValue *val, const AZFunctionSignature *sig, AZContext *ctx, const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, ...);

/**
 * @brief Get the first interface of given type from value (naked)
 *
 * Value-level frontend to az_instance_get_interface. Boxed values/interfaces are
 * seen through to their content.
 *
 * @param impl The value implementation
 * @param val The value
 * @param if_type The interface type
 * @param if_inst The output value for interface instance
 * @return The implementation of an interface
 */
const AZImplementation *az_value_get_interface(const AZImplementation *impl, const AZValue *val, unsigned int if_type, void **if_inst);
/**
 * @brief Get the first interface of given type from value as a boxed interface handle value, if boxing is possible
 *
 * Value-level frontend to az_instance_get_interface_autobox. Boxed values/interfaces
 * are seen through to their content.
 *
 * @param impl The value implementation
 * @param val The value
 * @param if_type The interface type
 * @param dst The destination value for the interface handle (has to be cleared by the caller)
 * @return The implementation stored in dst (AZ_BOXED_INTERFACE_IMPL if boxed), or NULL if there is no such interface
 */
const AZImplementation *az_value_get_interface_autobox(const AZImplementation *impl, const AZValue *val, unsigned int if_type, AZValue *dst);


#ifdef __cplusplus
};
#endif


#endif
