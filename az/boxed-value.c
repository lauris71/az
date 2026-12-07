#define __AZ_BOXED_VALUE_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2025
*/

#define noDEBUG_BOXED_VALUE

#include <arikkei/arikkei-strlib.h>

#include <az/boxed-value.h>
#include <az/properties.h>
#include <az/extend.h>
#include <az/private.h>

static int64_t
serialize_boxed_value (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen) {
	AZBoxedValue *boxed = (AZBoxedValue *) inst;
	return az_instance_serialize(&boxed->klass->impl, &boxed->val, d, dlen);
}

static int64_t
boxed_value_to_string (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen)
{
	AZBoxedValue *boxed = (AZBoxedValue *) inst;
	return az_instance_to_string(&boxed->klass->impl, &boxed->val, d, dlen);
}

#ifdef DEBUG_BOXED_VALUE
static void
boxed_value_init (AZBoxedValueClass *klass, AZBoxedValue *boxed)
{
	fprintf (stderr, "boxed value init\n");
}

static void
boxed_value_finalize (AZBoxedValueClass *klass, AZBoxedValue *boxed)
{
	fprintf (stderr, "boxed value finalize\n");
}
#endif

AZ_CLASS_ALIGN AZBoxedValueClass AZBoxedValueKlass = {
	.klass = {
		.impl = { .flags = AZ_FLAG_BLOCK | AZ_FLAG_FINAL | AZ_FLAG_CONSTRUCT | AZ_FLAG_REFERENCE | AZ_FLAG_BOXED | AZ_FLAG_VARIABLE_SIZE | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_BOXED_VALUE },
		.parent = &AZReferenceKlass.klass,
		.name = (const uint8_t *) "boxed value",
		.alignment = 7,
		.class_size = sizeof(AZBoxedValueClass),
		/* The minimum size; content bigger than 16 bytes uses an allocation tail */
		.instance_size = sizeof(AZBoxedValue),
		/* instance_init, instance_finalize */
#ifdef DEBUG_BOXED_VALUE
		.instance_init = (void (*) (const AZImplementation *, void *)) boxed_value_init,
		.instance_finalize = (void (*) (const AZImplementation *, void *)) boxed_value_finalize,
#endif
		.serialize = serialize_boxed_value,
		.to_string = boxed_value_to_string
	},
	.drop = NULL,
	.dispose = NULL
};

/* The box answers interface and property queries on behalf of the boxed content */
static const AZImplementation *
boxed_value_delegate_get_interface (const AZClass *klass, const AZImplementation *impl, void *inst, unsigned int if_type, void **if_inst)
{
	/* Type-level queries (inst == NULL) cannot see through the box: the content is per-instance */
	if (!inst) return NULL;
	AZBoxedValue *boxed = (AZBoxedValue *) inst;
	return az_instance_get_interface (&boxed->klass->impl, &boxed->val, if_type, if_inst);
}

static int
boxed_value_delegate_lookup_property (unsigned int type, const AZImplementation *impl, void *inst, const AZString *key, unsigned int *def_type, const AZImplementation **sub_impl, void **sub_inst)
{
	if (!inst) return AZ_NULL_VALUE;
	AZBoxedValue *boxed = (AZBoxedValue *) inst;
	return az_lookup_property (0, &boxed->klass->impl, &boxed->val, key, def_type, sub_impl, sub_inst);
}

static int
boxed_value_delegate_lookup_function (unsigned int type, const AZImplementation *impl, void *inst, const AZString *key, unsigned int sig_type, unsigned int *def_type, const AZImplementation **sub_impl, void **sub_inst)
{
	if (!inst) return AZ_NULL_VALUE;
	AZBoxedValue *boxed = (AZBoxedValue *) inst;
	return az_lookup_function (0, &boxed->klass->impl, &boxed->val, key, sig_type, def_type, sub_impl, sub_inst);
}

static int
boxed_value_delegate_foreach_property (unsigned int type, const AZImplementation *impl, void *inst, AZPropertyForeachFunc cb, void *data)
{
	if (!inst) return AZ_OK;
	AZBoxedValue *boxed = (AZBoxedValue *) inst;
	return az_foreach_property (0, &boxed->klass->impl, &boxed->val, cb, data);
}

static int
boxed_value_delegate_foreach_interface (unsigned int type, const AZImplementation *impl, void *inst, AZInterfaceForeachFunc cb, void *data)
{
	if (!inst) return AZ_OK;
	AZBoxedValue *boxed = (AZBoxedValue *) inst;
	return az_foreach_interface (0, &boxed->klass->impl, &boxed->val, cb, data);
}

static const AZClassDelegate az_boxed_value_delegate = {
	boxed_value_delegate_get_interface,
	boxed_value_delegate_lookup_property,
	boxed_value_delegate_lookup_function,
	boxed_value_delegate_foreach_property,
	boxed_value_delegate_foreach_interface
};

void
az_init_boxed_value_class (void)
{
	AZBoxedValueKlass.klass.delegate_idx = az_register_delegate (&az_boxed_value_delegate);
	az_class_new_with_value(&AZBoxedValueKlass.klass);
}

AZBoxedValue *
az_boxed_value_new(const AZClass *klass)
{
	arikkei_return_val_if_fail (klass != NULL, NULL);
	arikkei_return_val_if_fail (AZ_CLASS_IS_VALUE(klass), NULL);
	/* Boxed values only hold big values (fundamental types are never boxed) */
	arikkei_return_val_if_fail (klass->instance_size > AZ_VALUE_MAX_SIZE, NULL);
	unsigned int ext_size = (klass->instance_size > 16) ? klass->instance_size - 16 : 0;
	AZBoxedValue *boxed = (AZBoxedValue *) az_instance_new_sized (AZ_TYPE_BOXED_VALUE, sizeof (AZBoxedValue) + ext_size);
	if (!boxed) return NULL;
	boxed->klass = klass;
	az_instance_init(&klass->impl, &boxed->val);
	return boxed;
}

AZBoxedValue *
az_boxed_value_new_from_inst (const AZClass *klass, void *inst)
{
	arikkei_return_val_if_fail (klass != NULL, NULL);
	arikkei_return_val_if_fail (AZ_CLASS_IS_VALUE(klass), NULL);
	/* Boxed values only hold big values (fundamental types are never boxed) */
	arikkei_return_val_if_fail (klass->instance_size > AZ_VALUE_MAX_SIZE, NULL);
	unsigned int ext_size = (klass->instance_size > 16) ? klass->instance_size - 16 : 0;
	AZBoxedValue *boxed = (AZBoxedValue *) az_instance_new_sized (AZ_TYPE_BOXED_VALUE, sizeof (AZBoxedValue) + ext_size);
	if (!boxed) return NULL;
	boxed->klass = klass;
	az_value_set_raw (&klass->impl, &boxed->val, inst);
	return boxed;
}

AZBoxedValue *
az_boxed_value_new_from_val (const AZClass *klass, const AZValue *val)
{
	arikkei_return_val_if_fail (klass != NULL, NULL);
	arikkei_return_val_if_fail (AZ_CLASS_IS_VALUE(klass), NULL);
	/* Boxed values only hold big values (fundamental types are never boxed) */
	arikkei_return_val_if_fail (klass->instance_size > AZ_VALUE_MAX_SIZE, NULL);
	unsigned int ext_size = (klass->instance_size > 16) ? klass->instance_size - 16 : 0;
	AZBoxedValue *boxed = (AZBoxedValue *) az_instance_new_sized (AZ_TYPE_BOXED_VALUE, sizeof (AZBoxedValue) + ext_size);
	if (!boxed) return NULL;
	boxed->klass = klass;
	az_value_copy_raw (&klass->impl, &boxed->val, val);
	return boxed;
}

int
az_value_init (const AZImplementation *impl, const AZImplementation **dst_impl, AZValue *dst, unsigned int dst_size)
{
	arikkei_return_val_if_fail (dst_impl != NULL, AZ_NULL_DESTINATION);
	arikkei_return_val_if_fail (dst != NULL, AZ_NULL_DESTINATION);
	if (impl) {
		AZClass *klass = AZ_CLASS_FROM_IMPL(impl);
		if (AZ_CLASS_IS_VALUE(klass)) {
			if (klass->instance_size > dst_size) {
				/* Value type that does not fit into dst, box (default-initialized content) */
				AZBoxedValue *boxed = az_boxed_value_new (klass);
				if (!boxed) return AZ_OUT_OF_MEMORY;
				dst->block = boxed;
				*dst_impl = AZ_BOXED_VALUE_IMPL;
			} else {
				az_instance_init(impl, dst);
				*dst_impl = impl;
			}
		} else {
			/* Block/reference types initialize to a null pointer */
			dst->block = NULL;
			*dst_impl = impl;
		}
	} else {
		/* Untyped null */
		az_value_set_null (dst);
		*dst_impl = NULL;
	}
	return AZ_OK;
}

int
az_value_transfer (const AZImplementation *impl, const AZImplementation **dst_impl, AZValue *dst, unsigned int dst_size, AZValue *src)
{
	arikkei_return_val_if_fail (dst_impl != NULL, AZ_NULL_DESTINATION);
	arikkei_return_val_if_fail (dst != NULL, AZ_NULL_DESTINATION);
	if (dst == src) {
		/* In-place size normalization: the result obeys the size argument
		 * (all structs <= size are in plain form, bigger ones are boxed) */
		if (impl) {
			AZClass *klass = AZ_CLASS_FROM_IMPL(impl);
			if (AZ_CLASS_IS_VALUE(klass) && (klass->instance_size > dst_size)) {
				/* Big value does not fit - box it in place */
				AZBoxedValue *boxed = az_boxed_value_new_from_val (klass, src);
				if (!boxed) return AZ_OUT_OF_MEMORY;
				dst->block = boxed;
				impl = AZ_BOXED_VALUE_IMPL;
			} else if ((klass == (AZClass *) &AZBoxedValueKlass) && (((AZBoxedValue *) src->block)->klass->instance_size <= dst_size)) {
				/* Boxed content that fits - unbox to plain form in place */
				AZBoxedValue *boxed = (AZBoxedValue *) src->block;
				impl = &boxed->klass->impl;
				az_value_copy_raw (impl, dst, &boxed->val);
				az_boxed_value_unref (boxed);
			}
		}
		/* Self-transfer is otherwise a no-op */
		*dst_impl = impl;
		return AZ_OK;
	}
	if (impl) {
		AZClass *klass = AZ_CLASS_FROM_IMPL(impl);
		if (AZ_CLASS_IS_VALUE(klass) && (klass->instance_size > dst_size)) {
			/* Value type that does not fit into dst, box */
			AZBoxedValue *boxed = az_boxed_value_new_from_val(klass, src);
			if (!boxed) return AZ_OUT_OF_MEMORY;
			dst->block = boxed;
			/* Clear the source value with its own implementation */
			az_value_clear(&klass->impl, src);
			impl = AZ_BOXED_VALUE_IMPL;
		} else if ((klass == (AZClass *) &AZBoxedValueKlass) && (((AZBoxedValue *) src->block)->klass->instance_size <= dst_size)) {
			/* Boxed value that fits into dst, unbox */
			AZBoxedValue *boxed = (AZBoxedValue *) src->block;
			impl = &boxed->klass->impl;
			az_value_copy_raw(impl, dst, &boxed->val);
			/* Release the box (the content was moved out) */
			az_boxed_value_unref (boxed);
		} else {
			az_value_transfer_raw(impl, dst, src);
		}
	} else {
		/* Untyped null */
		az_value_set_null (dst);
	}
	*dst_impl = impl;
	return AZ_OK;
}

int
az_value_copy (const AZImplementation *impl, const AZImplementation **dst_impl, AZValue *dst, unsigned int dst_size, const AZValue *src)
{
	arikkei_return_val_if_fail (dst_impl != NULL, AZ_NULL_DESTINATION);
	arikkei_return_val_if_fail (dst != NULL, AZ_NULL_DESTINATION);
	/* Self-copy is a caller error (a copy must leave src intact) - warn and no-op */
	arikkei_return_val_if_fail (dst != src, AZ_INVALID_VALUE);
	if (impl) {
		AZClass *klass = AZ_CLASS_FROM_IMPL(impl);
		if (AZ_CLASS_IS_VALUE(klass) && (klass->instance_size > dst_size)) {
			/* Value type that does not fit into dst, box */
			AZBoxedValue *boxed = az_boxed_value_new_from_val(klass, src);
			if (!boxed) return AZ_OUT_OF_MEMORY;
			dst->block = boxed;
			impl = AZ_BOXED_VALUE_IMPL;
		} else if ((klass == (AZClass *) &AZBoxedValueKlass) && (((AZBoxedValue *) src->block)->klass->instance_size <= dst_size)) {
			/* Boxed value that fits into dst, unbox */
			AZBoxedValue *boxed = (AZBoxedValue *) src->block;
			impl = &boxed->klass->impl;
			az_value_copy_raw(impl, dst, &boxed->val);
		} else {
			az_value_copy_raw(impl, dst, src);
		}
	} else {
		/* Untyped null */
		az_value_set_null (dst);
	}
	*dst_impl = impl;
	return AZ_OK;
}

int
az_value_set (const AZImplementation *impl, const AZImplementation **dst_impl, AZValue *dst, unsigned int dst_size, void *inst)
{
	arikkei_return_val_if_fail (dst_impl != NULL, AZ_NULL_DESTINATION);
	arikkei_return_val_if_fail (dst != NULL, AZ_NULL_DESTINATION);
	if (impl) {
		AZClass *klass = AZ_CLASS_FROM_IMPL(impl);
		if (AZ_CLASS_IS_VALUE(klass) && (klass->instance_size > dst_size)) {
			/* Value type that does not fit into dst, box */
			AZBoxedValue *boxed = az_boxed_value_new_from_inst(klass, inst);
			if (!boxed) return AZ_OUT_OF_MEMORY;
			dst->block = boxed;
			*dst_impl = AZ_BOXED_VALUE_IMPL;
		} else {
			az_value_set_raw(impl, dst, inst);
			*dst_impl = impl;
		}
	} else {
		/* Untyped null */
		az_value_set_null (dst);
		*dst_impl = NULL;
	}
	return AZ_OK;
}

void *
az_value_get_inst (const AZImplementation *impl, const AZValue *val, const AZImplementation **dst_impl)
{
	arikkei_return_val_if_fail (dst_impl != NULL, NULL);
	if (impl == (AZImplementation *) &AZBoxedValueKlass) {
		/* Boxed value - the content is the instance */
		AZBoxedValue *boxed = (AZBoxedValue *) val->block;
		*dst_impl = &boxed->klass->impl;
		return &boxed->val;
	} else if (impl && (AZ_IMPL_IS_BLOCK(impl))) {
		/* Blocks, including boxed interfaces - the box is the handle */
		*dst_impl = impl;
		return val->block;
	} else {
		*dst_impl = impl;
		return (void *) val;
	}
}

unsigned int
az_value_is_identical (const AZImplementation *lhs_impl, const AZValue *lhs, const AZImplementation *rhs_impl, const AZValue *rhs)
{
	/* Unbox boxed values (the content is the instance) and forward */
	if (lhs_impl == (const AZImplementation *) &AZBoxedValueKlass) {
		AZBoxedValue *boxed = (AZBoxedValue *) lhs->block;
		lhs_impl = &boxed->klass->impl;
		lhs = &boxed->val;
	}
	if (rhs_impl == (const AZImplementation *) &AZBoxedValueKlass) {
		AZBoxedValue *boxed = (AZBoxedValue *) rhs->block;
		rhs_impl = &boxed->klass->impl;
		rhs = &boxed->val;
	}
	const void *l_inst = (!lhs_impl || AZ_IMPL_IS_BLOCK(lhs_impl)) ? (const void *) lhs->block : (const void *) lhs;
	const void *r_inst = (!rhs_impl || AZ_IMPL_IS_BLOCK(rhs_impl)) ? (const void *) rhs->block : (const void *) rhs;
	return az_instance_is_identical (lhs_impl, l_inst, rhs_impl, r_inst);
}

unsigned int
az_value_is_identical_to_inst (const AZImplementation *lhs_impl, const AZValue *lhs, const AZImplementation *rhs_impl, const void *rhs)
{
	/* Unbox boxed values (the content is the instance) and forward */
	if (lhs_impl == (const AZImplementation *) &AZBoxedValueKlass) {
		AZBoxedValue *boxed = (AZBoxedValue *) lhs->block;
		lhs_impl = &boxed->klass->impl;
		lhs = &boxed->val;
	}
	if (rhs_impl == (const AZImplementation *) &AZBoxedValueKlass) {
		AZBoxedValue *boxed = (AZBoxedValue *) rhs;
		rhs_impl = &boxed->klass->impl;
		rhs = &boxed->val;
	}
	const void *l_inst = (!lhs_impl || AZ_IMPL_IS_BLOCK(lhs_impl)) ? (const void *) lhs->block : (const void *) lhs;
	return az_instance_is_identical (lhs_impl, l_inst, rhs_impl, rhs);
}
