#define __AZ_PRIMITIVES_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016
*/

#include <assert.h>
#include <float.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <arikkei/arikkei-strlib.h>
#include <arikkei/arikkei-utils.h>

#include <az/base.h>
#include <az/private.h>
#include <az/serialization.h>
#include <az/value.h>
#include <az/extend.h>
#include <az/hash.h>
#include <az/collections/array-list.h>

#include <az/primitives.h>

/* 0 None */

/* 1 Any */

int64_t
az_any_to_string (const AZImplementation* impl, void *inst, uint8_t *d, uint64_t d_len)
{
	/* Nothing is written when destination is NULL */
	if (!d) d_len = 0;
	if (AZ_IMPL_TYPE(impl) == AZ_TYPE_ANY) {
		/* Pure Any */
		int64_t pos = arikkei_strncpy (d, d_len, (const uint8_t *) "Any");
		if (d && (pos < d_len)) d[pos] = 0;
		return pos;
	} else {
		/* Subclass that does not implement to_string */
		char c[32];
		int64_t pos;
		AZClass* klass = AZ_CLASS_FROM_IMPL(impl);
		pos = arikkei_strncpy (d, d_len, (const uint8_t *) "Instance of ");
		pos += arikkei_strncpy (d + pos, (d_len > pos) ? d_len - pos : 0, klass->name);
		pos += arikkei_strncpy (d + pos, (d_len > pos) ? d_len - pos : 0, (const uint8_t *) " (");
		snprintf (c, 32, "%p", inst);
		pos += arikkei_strncpy (d + pos, (d_len > pos) ? d_len - pos : 0, (const uint8_t *) c);
		pos += arikkei_strncpy (d + pos, (d_len > pos) ? d_len - pos : 0, (const uint8_t *) ")");
		return pos;
	}
}

int64_t
az_null_to_string (const AZImplementation* impl, void *inst, uint8_t *d, uint64_t d_len)
{
	/* Nothing is written when destination is NULL */
	if (!d) d_len = 0;
	if (!impl) {
		if (inst) {
			return arikkei_strncpy (d, d_len, (const uint8_t *) "invalid instance");
		}
		return arikkei_strncpy (d, d_len, (const uint8_t *) "null");
	}
	unsigned int pos;
	AZClass* klass = AZ_CLASS_FROM_IMPL(impl);
	pos = arikkei_strncpy (d, d_len, (const uint8_t *) "null ");
	pos += arikkei_strncpy (d + pos, (d_len > pos) ? d_len - pos : 0, klass->name);
	return pos;
}

/* 2 Boolean */

static int64_t
serialize_boolean (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen)
{
	uint8_t v = (*((unsigned int *) inst) != 0);
	return az_serialize_int(d, dlen, &v, 1);
}

static int64_t
deserialize_boolean (const AZImplementation *impl, AZValue *value, const uint8_t *s, uint64_t slen)
{
	if (!slen) return AZ_INSUFFICIENT_SPACE;
    value->uint32_v = *s;
	return 1;
}

static int64_t
boolean_to_string (const AZImplementation* impl, void *instance, uint8_t *d, uint64_t dlen)
{
	const uint8_t *s = (*((unsigned int *) instance)) ? (const uint8_t *) "true" : (const uint8_t *) "false";
	unsigned int slen = arikkei_memcpy_str (d, dlen, s);
	if (d && (slen < dlen)) d[slen] = 0;
	return slen;
}

/* 3 Int8 */

static int64_t
serialize_int (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen)
{
	AZClass *klass = AZ_CLASS_FROM_IMPL(impl);
	return az_serialize_int(d, dlen, inst, klass->instance_size);
}

static int64_t
deserialize_int (const AZImplementation *impl, AZValue *value, const uint8_t *s, uint64_t slen)
{
	AZClass *klass = AZ_CLASS_FROM_IMPL(impl);
	return az_deserialize_int(value, klass->instance_size, s, slen);
}

static unsigned int
copy_int_to_buffer (uint8_t *d, unsigned int dlen, unsigned long long value, unsigned int sign)
{
	uint8_t c[32];
	unsigned int clen = 0, len = 0;
	c[clen++] = '0' + value % 10;
	value /= 10;
	while (value) {
		c[clen++] = '0' + value % 10;
		value /= 10;
	}
	if (sign) {
		if (d && (len < dlen)) d[len] = '-';
		len++;
	}
	{
		unsigned int i;
		for (i = 0; i < clen; i++) {
			if (d && (len < dlen)) d[len] = c[clen - 1 - i];
			len++;
		}
	}
	if (d && (len < dlen)) d[len] = 0;
	return clen + sign;
}

static int64_t
int_to_string_any (const AZImplementation* impl, void *instance, uint8_t *d, uint64_t dlen)
{
	AZClass* klass = AZ_CLASS_FROM_IMPL(impl);
	unsigned int size = klass->instance_size;
	unsigned int is_signed = ((impl->type & 1) != 0);
	unsigned long long value = 0;
	unsigned int sign = 0;
	if (size == 1) {
		value = *((uint8_t *) instance);
	} else if (size == 2) {
		value = *((unsigned short *) instance);
	}
	memcpy (&value, instance, size);
	if (is_signed) {
		if (value & (1ULL << ((8 * size) - 1))) {
			sign = 1;
			/* Avoid the UB 64-bit shift for 8-byte values */
			value = (size < 8) ? ((1ULL << (8 * size)) - value) : (0 - value);
		}
	}
	return copy_int_to_buffer(d, dlen, value, sign);
}

/* 4 Uint8 */

/* 5 Int16 */

/* 6 Uint16 */

/* 7 Int32 */

/* 8 Uint32 */

/* 9 Int64 */

/* 10 Uint64 */

/* 11 Float */

static int64_t
float_to_string (const AZImplementation* impl, void *instance, uint8_t *d, uint64_t dlen)
{
	uint8_t c[32];
	unsigned int clen = arikkei_dtoa_exp(c, 32, *((float *) instance), 5, -5, 5);
	if (d) {
		memcpy (d, c, (clen <= dlen) ? clen : dlen);
		if (clen < dlen) d[clen] = 0;
	}
	return clen;
}

/* 12 Double */

static int64_t
double_to_string (const AZImplementation* impl, void *instance, uint8_t *d, uint64_t dlen)
{
	uint8_t c[32];
	unsigned int clen = arikkei_dtoa_exp(c, 32, *((double *) instance), 8, -5, 5);
	if (d) {
		memcpy (d, c, (clen <= dlen) ? clen : dlen);
		if (clen < dlen) d[clen] = 0;
	}
	return clen;
}

/* 13 Complex float */

static int64_t
complex_float_to_string (const AZImplementation* impl, void *inst, uint8_t *buf, uint64_t len)
{
	float *v = (float *) inst;
	uint8_t c[64];
	unsigned int clen = arikkei_dtoa_exp (c, 32, v[0], 5, -5, 5);
	if (v[1] >= 0) c[clen++] = '+';
	clen += arikkei_dtoa_exp (&c[clen], 32, v[1], 5, -5, 5);
	c[clen++] = 'i';
	if (buf) {
		memcpy (buf, c, (clen <= len) ? clen : len);
		if (clen < len) buf[clen] = 0;
	}
	return clen;
}

static int64_t
serialize_complex_float (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen)
{
	if (d && (dlen >= 8)) {
		az_serialize_int (d, dlen, inst, 4);
		az_serialize_int (d + 4, dlen - 4, (float *) inst + 1, 4);
	}
	return 8;
}

static int64_t
deserialize_complex_float (const AZImplementation *impl, AZValue *value, const uint8_t *s, uint64_t slen)
{
	if (slen < 8) return AZ_INSUFFICIENT_SPACE;
	az_deserialize_int (&value->cfloat_v.r, 4, s, slen);
	az_deserialize_int (&value->cfloat_v.i, 4, s + 4, slen - 4);
	return 8;
}

/* 14 Complex double */

static int64_t
complex_double_to_string (const AZImplementation* impl, void *inst, uint8_t *buf, uint64_t len)
{
	AZComplexDouble *v = (AZComplexDouble *) inst;
	uint8_t c[64];
	unsigned int clen = arikkei_dtoa_exp (c, 32, v->r, 8, -5, 5);
	if (v->i >= 0) c[clen++] = '+';
	clen += arikkei_dtoa_exp (&c[clen], 32, v->i, 8, -5, 5);
	c[clen++] = 'i';
	if (buf) {
		memcpy (buf, c, (clen <= len) ? clen : len);
		if (clen < len) buf[clen] = 0;
	}
	return clen;
}

static int64_t
serialize_complex_double (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen)
{
	if (d && (dlen >= 16)) {
		az_serialize_int (d, dlen, inst, 8);
		az_serialize_int (d + 8, dlen - 8, (double *) inst + 1, 8);
	}
	return 16;
}

static int64_t
deserialize_complex_double (const AZImplementation *impl, AZValue *value, const uint8_t *s, uint64_t slen)
{
	if (slen < 16) return AZ_INSUFFICIENT_SPACE;
	az_deserialize_int (&value->cdouble_v.r, 8, s, slen);
	az_deserialize_int (&value->cdouble_v.i, 8, s + 8, slen - 8);
	return 16;
}

/* 15 Pointer */

static int64_t
pointer_to_string (const AZImplementation* impl, void *instance, uint8_t *buf, uint64_t len)
{
	const char *t;
	char b[32];
	if (instance) {
		static const char *c = "0123456789abcdef";
		unsigned long long v = (unsigned long long) instance;
		unsigned int l = 2 * sizeof (void *);
		unsigned int i;
		for (i = 0; i < l; i++) {
			b[l - 1 - i] = c[v & 0xf];
			v = v >> 4;
		}
		b[i] = 0;
		t = b;
	} else {
		t = "null";
	}
	{
		unsigned int slen = arikkei_memcpy_str (buf, len, (const uint8_t *) t);
		if (buf && (slen < len)) buf[slen] = 0;
		return slen;
	}
}

enum {
	ANY_PROP_TYPE,
	ANY_PROP_CLASS,
	ANY_PROP_INTERFACES,
	ANY_PROP_ARITHMETIC,
	ANY_PROP_INTEGRAL,
	ANY_PROP_SIGNED,
	ANY_NUM_PROPS
};

static const AZImplementation *
any_get_property (const AZImplementation *impl, void *inst, unsigned int idx, AZValue *prop_val, unsigned int val_size)
{
	AZClass *klass = AZ_CLASS_FROM_IMPL(impl);
	AZArrayList *ifaces;
	switch (idx) {
		case ANY_PROP_TYPE:
			prop_val->uint32_v = AZ_IMPL_TYPE(impl);
			return &AZUint32Klass.impl;
		case ANY_PROP_CLASS:
			prop_val->block = AZ_CLASS_FROM_IMPL(impl);
			return &AZClassKlass.impl;
		case ANY_PROP_INTERFACES:
			/* Broken implementation commented out */
			/*
			ifaces = az_array_list_new (AZ_TYPE_ANY, 8);
			for (unsigned int i = 0; i < klass->n_ifaces_self; i++) {
				AZValue iface_val;
				const AZImplementation *iface_impl = az_instance_get_interface_autobox(impl, inst, az_class_iface_self(klass, i)->type, &iface_val);
				az_array_list_add_ (ifaces, iface_impl, iface_inst);
				az_value_clear(iface_impl, iface_inst);
			}
			*/
			return NULL;
		default:
			return NULL;
	}
}

static uint8_t zero_val[16] = { 0 };

AZ_CLASS_ALIGN AZClass AZAnyKlass = {
	.impl = { .flags = AZ_FLAG_ABSTRACT | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_ANY },
	.parent = NULL,
	.name = (const uint8_t *) "any",
	.alignment = 0,
	.class_size = sizeof(AZClass),
	.instance_size = 0,
	.n_props_self = ANY_NUM_PROPS,
	.to_string = az_any_to_string,
	.get_property = any_get_property
};

//unsigned int AnyType[] = { AZ_TYPE_ANY };

AZ_CLASS_ALIGN AZClass AZBooleanKlass = {
	.impl = { .flags = AZ_FLAG_FINAL | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_BOOLEAN },
	.parent = &AZAnyKlass,
	.name = (const uint8_t *) "boolean",
	.alignment = 3,
	.class_size = sizeof(AZClass),
	.instance_size = 4,
	.serialize = serialize_boolean,
	.deserialize = deserialize_boolean,
	.to_string = boolean_to_string
};

AZ_CLASS_ALIGN AZClass AZInt8Klass = {
	.impl = { .flags = AZ_FLAG_FINAL | AZ_FLAG_ARITHMETIC | AZ_FLAG_INTEGRAL | AZ_FLAG_SIGNED | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_INT8 },
	.parent = &AZAnyKlass,
	.name = (const uint8_t *) "int8",
	.alignment = 0,
	.class_size = sizeof(AZClass),
	.instance_size = 1,
	.serialize = serialize_int,
	.deserialize = deserialize_int,
	.to_string = int_to_string_any
};

AZ_CLASS_ALIGN AZClass AZUint8Klass = {
	.impl = { .flags = AZ_FLAG_FINAL | AZ_FLAG_ARITHMETIC | AZ_FLAG_INTEGRAL | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_UINT8 },
	.parent = &AZAnyKlass,
	.name = (const uint8_t *) "uint8",
	.alignment = 0,
	.class_size = sizeof(AZClass),
	.instance_size = 1,
	.serialize = serialize_int,
	.deserialize = deserialize_int,
	.to_string = int_to_string_any
};

AZ_CLASS_ALIGN AZClass AZInt16Klass = {
	.impl = { .flags = AZ_FLAG_FINAL | AZ_FLAG_ARITHMETIC | AZ_FLAG_INTEGRAL | AZ_FLAG_SIGNED | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_INT16 },
	.parent = &AZAnyKlass,
	.name = (const uint8_t *) "int16",
	.alignment = 1,
	.class_size = sizeof(AZClass),
	.instance_size = 2,
	.serialize = serialize_int,
	.deserialize = deserialize_int,
	.to_string = int_to_string_any
};

AZ_CLASS_ALIGN AZClass AZUint16Klass = {
	.impl = { .flags = AZ_FLAG_FINAL | AZ_FLAG_ARITHMETIC | AZ_FLAG_INTEGRAL | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_UINT16 },
	.parent = &AZAnyKlass,
	.name = (const uint8_t *) "uint16",
	.alignment = 1,
	.class_size = sizeof(AZClass),
	.instance_size = 2,
	.serialize = serialize_int,
	.deserialize = deserialize_int,
	.to_string = int_to_string_any
};

AZ_CLASS_ALIGN AZClass AZInt32Klass = {
	.impl = { .flags = AZ_FLAG_FINAL | AZ_FLAG_ARITHMETIC | AZ_FLAG_INTEGRAL | AZ_FLAG_SIGNED | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_INT32 },
	.parent = &AZAnyKlass,
	.name = (const uint8_t *) "int32",
	.alignment = 3,
	.class_size = sizeof(AZClass),
	.instance_size = 4,
	.serialize = serialize_int,
	.deserialize = deserialize_int,
	.to_string = int_to_string_any
};

AZ_CLASS_ALIGN AZClass AZUint32Klass = {
	.impl = { .flags = AZ_FLAG_FINAL | AZ_FLAG_ARITHMETIC | AZ_FLAG_INTEGRAL | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_UINT32 },
	.parent = &AZAnyKlass,
	.name = (const uint8_t *) "uint32",
	.alignment = 3,
	.class_size = sizeof(AZClass),
	.instance_size = 4,
	.serialize = serialize_int,
	.deserialize = deserialize_int,
	.to_string = int_to_string_any
};

AZ_CLASS_ALIGN AZClass AZInt64Klass = {
	.impl = { .flags = AZ_FLAG_FINAL | AZ_FLAG_ARITHMETIC | AZ_FLAG_INTEGRAL | AZ_FLAG_SIGNED | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_INT64 },
	.parent = &AZAnyKlass,
	.name = (const uint8_t *) "int64",
	.alignment = 7,
	.class_size = sizeof(AZClass),
	.instance_size = 8,
	.serialize = serialize_int,
	.deserialize = deserialize_int,
	.to_string = int_to_string_any
};

AZ_CLASS_ALIGN AZClass AZUint64Klass = {
	.impl = { .flags = AZ_FLAG_FINAL | AZ_FLAG_ARITHMETIC | AZ_FLAG_INTEGRAL | AZ_FLAG_IMPL_IS_CLASS, AZ_TYPE_UINT64 },
	.parent = &AZAnyKlass,
	.name = (const uint8_t *) "uint64",
	.alignment = 7,
	.class_size = sizeof(AZClass),
	.instance_size = 8,
	.serialize = serialize_int,
	.deserialize = deserialize_int,
	.to_string = int_to_string_any
};

AZ_CLASS_ALIGN AZClass AZFloatKlass = {
	.impl = { .flags = AZ_FLAG_FINAL | AZ_FLAG_ARITHMETIC | AZ_FLAG_SIGNED | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_FLOAT },
	.parent = &AZAnyKlass,
	.name = (const uint8_t *) "float",
	.alignment = 3,
	.class_size = sizeof(AZClass),
	.instance_size = 4,
	.serialize = serialize_int,
	.deserialize = deserialize_int,
	.to_string = float_to_string
};

AZ_CLASS_ALIGN AZClass AZDoubleKlass = {
	.impl = { .flags = AZ_FLAG_FINAL | AZ_FLAG_ARITHMETIC | AZ_FLAG_SIGNED | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_DOUBLE },
	.parent = &AZAnyKlass,
	.name = (const uint8_t *) "double",
	.alignment = 7,
	.class_size = sizeof(AZClass),
	.instance_size = 8,
	.serialize = serialize_int,
	.deserialize = deserialize_int,
	.to_string = double_to_string
};

AZ_CLASS_ALIGN AZClass AZComplexFloatKlass = {
	.impl = { .flags = AZ_FLAG_FINAL | AZ_FLAG_ARITHMETIC | AZ_FLAG_SIGNED | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_COMPLEX_FLOAT },
	.parent = &AZAnyKlass,
	.name = (const uint8_t *) "complex float",
	.alignment = 7,
	.class_size = sizeof(AZClass),
	.instance_size = 8,
	.serialize = serialize_complex_float,
	.deserialize = deserialize_complex_float,
	.to_string = complex_float_to_string
};

AZ_CLASS_ALIGN AZClass AZComplexDoubleKlass = {
	.impl = { .flags = AZ_FLAG_FINAL | AZ_FLAG_ARITHMETIC | AZ_FLAG_SIGNED | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_COMPLEX_DOUBLE },
	.parent = &AZAnyKlass,
	.name = (const uint8_t *) "complex double",
	.alignment = 7,
	.class_size = sizeof(AZClass),
	.instance_size = 16,
	.serialize = serialize_complex_double,
	.deserialize = deserialize_complex_double,
	.to_string = complex_double_to_string
};

AZ_CLASS_ALIGN AZClass AZPointerKlass = {
	.impl = { .flags = AZ_FLAG_FINAL | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_POINTER },
	.parent = &AZAnyKlass,
	.name = (const uint8_t *) "pointer",
	.alignment = 7,
	.class_size = sizeof(AZClass),
	.instance_size = 8,
	.serialize = serialize_int,
	.deserialize = deserialize_int,
	.to_string = pointer_to_string
};

static AZClass *primitive_classes[] = {
	&AZBooleanKlass,
	&AZInt8Klass,
	&AZUint8Klass,
	&AZInt16Klass,
	&AZUint16Klass,
	&AZInt32Klass,
	&AZUint32Klass,
	&AZInt64Klass,
	&AZUint64Klass,
	&AZFloatKlass,
	&AZDoubleKlass,
	&AZComplexFloatKlass,
	&AZComplexDoubleKlass,
	&AZPointerKlass
};

#define AZ_NUM_PRIMITIVE_CLASSES (sizeof(primitive_classes) / sizeof(primitive_classes[0]))

void
az_init_primitive_classes (void)
{
	unsigned int i;
	az_class_new_with_value(&AZAnyKlass);
	for (unsigned int i = 0; i < AZ_NUM_PRIMITIVE_CLASSES; i++) {
		az_class_new_with_value(primitive_classes[i]);
	}
}

void
az_construct_primitive_classes (void)
{
    /* Properties are set in post-init because property types have to be initialized first */
	AZClass *any_class = AZ_CLASS_FROM_TYPE(AZ_TYPE_ANY);
	az_class_define_property (any_class, ANY_PROP_TYPE, (const uint8_t *) "type", AZ_TYPE_UINT32, 1, AZ_FIELD_IMPLEMENTATION, AZ_FIELD_READ_METHOD, AZ_FIELD_WRITE_NONE, 0, NULL, NULL);
	az_class_define_property (any_class, ANY_PROP_CLASS, (const uint8_t *) "class", AZ_TYPE_CLASS, 1, AZ_FIELD_IMPLEMENTATION, AZ_FIELD_READ_METHOD, AZ_FIELD_WRITE_NONE, 0, NULL, NULL);
	az_class_define_property (any_class, ANY_PROP_INTERFACES, (const uint8_t *) "interfaces", AZ_TYPE_LIST, 1, AZ_FIELD_INSTANCE, AZ_FIELD_READ_METHOD, 0, 0, NULL, NULL);
	az_class_define_property_value(any_class, ANY_PROP_ARITHMETIC, (const uint8_t *) "isArithmetic", AZ_TYPE_BOOLEAN, 1, AZ_FIELD_CLASS, AZ_FIELD_WRITE_NONE, ARIKKEI_OFFSET(AZClass, impl.flags));
	any_class->props_self[ANY_PROP_ARITHMETIC].value_type_idx = AZ_TYPE_IDX_UINT32;
	any_class->props_self[ANY_PROP_ARITHMETIC].shift = 8;
	any_class->props_self[ANY_PROP_ARITHMETIC].mask_width = 1;
	az_class_define_property_value(any_class, ANY_PROP_INTEGRAL, (const uint8_t *) "isIntegral", AZ_TYPE_BOOLEAN, 1, AZ_FIELD_CLASS, AZ_FIELD_WRITE_NONE, ARIKKEI_OFFSET(AZClass, impl.flags));
	any_class->props_self[ANY_PROP_INTEGRAL].value_type_idx = AZ_TYPE_IDX_UINT32;
	any_class->props_self[ANY_PROP_INTEGRAL].shift = 9;
	any_class->props_self[ANY_PROP_INTEGRAL].mask_width = 1;
	az_class_define_property_value(any_class, ANY_PROP_SIGNED, (const uint8_t *) "isSigned", AZ_TYPE_BOOLEAN, 1, AZ_FIELD_CLASS, AZ_FIELD_WRITE_NONE, ARIKKEI_OFFSET(AZClass, impl.flags));
	any_class->props_self[ANY_PROP_SIGNED].value_type_idx = AZ_TYPE_IDX_UINT32;
	any_class->props_self[ANY_PROP_SIGNED].shift = 10;
	any_class->props_self[ANY_PROP_SIGNED].mask_width = 1;
}

/*
 * Value equality
 *
 * Boolean is equal to a boolean only and pointer to a pointer only; arithmetic
 * types are compared by actual value across types (5 == 5.0 == 5+0i), with
 * IEEE semantics for floating point (NaN equals nothing, +0 == -0). The
 * AZ_PRIM_EQ_NAN_EQUAL flag replaces the IEEE NaN rule by one equality class
 * for all NaN values (the map-key mode).
 */

typedef struct {
	unsigned int integral;
	unsigned int is_signed;
	int64_t sval;
	uint64_t uval;
	double re, im;
} PrimValue;

static void
primitive_get_value (unsigned int type, const void *inst, PrimValue *v)
{
	v->integral = 0;
	v->is_signed = 0;
	v->sval = 0;
	v->uval = 0;
	v->re = 0;
	v->im = 0;
	switch (AZ_TYPE_INDEX (type)) {
		case AZ_TYPE_IDX_INT8:
			v->integral = 1; v->is_signed = 1; v->sval = *((const int8_t *) inst);
			break;
		case AZ_TYPE_IDX_UINT8:
			v->integral = 1; v->uval = *((const uint8_t *) inst);
			break;
		case AZ_TYPE_IDX_INT16:
			v->integral = 1; v->is_signed = 1; v->sval = *((const int16_t *) inst);
			break;
		case AZ_TYPE_IDX_UINT16:
			v->integral = 1; v->uval = *((const uint16_t *) inst);
			break;
		case AZ_TYPE_IDX_INT32:
			v->integral = 1; v->is_signed = 1; v->sval = *((const int32_t *) inst);
			break;
		case AZ_TYPE_IDX_UINT32:
			v->integral = 1; v->uval = *((const uint32_t *) inst);
			break;
		case AZ_TYPE_IDX_INT64:
			v->integral = 1; v->is_signed = 1; v->sval = *((const int64_t *) inst);
			break;
		case AZ_TYPE_IDX_UINT64:
			v->integral = 1; v->uval = *((const uint64_t *) inst);
			break;
		case AZ_TYPE_IDX_FLOAT:
			v->re = *((const float *) inst);
			break;
		case AZ_TYPE_IDX_DOUBLE:
			v->re = *((const double *) inst);
			break;
		case AZ_TYPE_IDX_COMPLEX_FLOAT: {
			const float *c = (const float *) inst;
			v->re = c[0];
			v->im = c[1];
			break;
		}
		case AZ_TYPE_IDX_COMPLEX_DOUBLE: {
			const double *c = (const double *) inst;
			v->re = c[0];
			v->im = c[1];
			break;
		}
		default:
			break;
	}
}

/* Exact integer-vs-real comparison: the real has to be integral and in range */
static unsigned int
primitive_int_equals_real (const PrimValue *iv, double d)
{
	if (iv->is_signed) {
		if (!(d >= -9223372036854775808.0 && d < 9223372036854775808.0)) return 0;
		if (d != (double) (int64_t) d) return 0;
		return (int64_t) d == iv->sval;
	}
	if (!(d >= 0.0 && d < 18446744073709551616.0)) return 0;
	if (d != (double) (uint64_t) d) return 0;
	return (uint64_t) d == iv->uval;
}

/* Component comparison: IEEE (NaN equals nothing) or NaN-collapsing */
static unsigned int
primitive_float_equals (double a, double b, unsigned int nan_equal)
{
	if (a == b) return 1;
	if (nan_equal && isnan (a) && isnan (b)) return 1;
	return 0;
}

static unsigned int
primitive_value_equals (const PrimValue *lhs, const PrimValue *rhs, unsigned int nan_equal)
{
	/* Imaginary parts (0 for real values) have to match */
	if (!primitive_float_equals (lhs->im, rhs->im, nan_equal)) return 0;
	if (lhs->integral && rhs->integral) {
		if (lhs->is_signed == rhs->is_signed) {
			return lhs->is_signed ? (lhs->sval == rhs->sval) : (lhs->uval == rhs->uval);
		}
		/* A negative signed value equals no unsigned value */
		const PrimValue *s = lhs->is_signed ? lhs : rhs;
		const PrimValue *u = lhs->is_signed ? rhs : lhs;
		if (s->sval < 0) return 0;
		return (uint64_t) s->sval == u->uval;
	}
	if (lhs->integral) return primitive_int_equals_real (lhs, rhs->re);
	if (rhs->integral) return primitive_int_equals_real (rhs, lhs->re);
	return primitive_float_equals (lhs->re, rhs->re, nan_equal);
}

unsigned int
az_primitive_is_equal (unsigned int lhs_type, const void *lhs_inst, unsigned int rhs_type, const void *rhs_inst, unsigned int eq_flags)
{
	assert (AZ_TYPE_IS_PRIMITIVE (lhs_type) && AZ_TYPE_IS_PRIMITIVE (rhs_type));
	/* Boolean is equal to a boolean only - all nonzero values are true */
	if ((lhs_type == AZ_TYPE_BOOLEAN) || (rhs_type == AZ_TYPE_BOOLEAN)) {
		if (lhs_type != rhs_type) return 0;
		return (*((const uint32_t *) lhs_inst) == 0) == (*((const uint32_t *) rhs_inst) == 0);
	}
	/* Pointer is equal to a pointer only - by address */
	if ((lhs_type == AZ_TYPE_POINTER) || (rhs_type == AZ_TYPE_POINTER)) {
		if (lhs_type != rhs_type) return 0;
		return *((const void *const *) lhs_inst) == *((const void *const *) rhs_inst);
	}
	/* Arithmetic types are compared by actual value (5 == 5.0 == 5+0i) */
	PrimValue lhs, rhs;
	primitive_get_value (lhs_type, lhs_inst, &lhs);
	primitive_get_value (rhs_type, rhs_inst, &rhs);
	return primitive_value_equals (&lhs, &rhs, eq_flags & AZ_PRIM_EQ_NAN_EQUAL);
}

/*
 * Value hashing
 *
 * The hash is a function of the equality class, so values that compare equal
 * (per az_primitive_is_equal) always hash equal:
 * - boolean hashes by truth value, pointer by the stored address
 * - arithmetic values hash by their canonical value across types: integral
 *   values hash as integers (fits-int64/uint64), everything else by its
 *   normalized double bits - +0/-0 collapse, all NaN values fold to one
 *   constant, which is valid under both equality modes (non-equal values may
 *   collide); complex hashes the (re, im) canonical pair, so 5+0i hashes
 *   like 5 and 5.0
 */

/* The one canonical hash for every NaN value (any payload, any sign) */
#define AZ_PRIM_NAN_HASH 0x7ff8000000000000ull

/* Canonical 64-bit form of a real value: integral values hash as integers, */
/* fractional/out-of-range values by normalized bits (-0.0 folds to +0.0) */
static uint64_t
primitive_real_hash (double d)
{
	if (isnan (d)) return AZ_PRIM_NAN_HASH;
	if (d == 0.0) return 0;
	if (d >= -9223372036854775808.0 && d < 9223372036854775808.0) {
		if (d == (double) (int64_t) d) return (uint64_t) (int64_t) d;
	}
	if (d >= 0.0 && d < 18446744073709551616.0) {
		if (d == (double) (uint64_t) d) return (uint64_t) d;
	}
	uint64_t bits;
	memcpy (&bits, &d, 8);
	return bits;
}

uint64_t
az_primitive_hash (const AZImplementation *impl, const void *inst, uint64_t seed)
{
	unsigned int type = AZ_IMPL_TYPE (impl);
	assert (AZ_TYPE_IS_PRIMITIVE (type));
	/* Boolean hashes by truth value - 1 and 2 are both true */
	if (type == AZ_TYPE_BOOLEAN) {
		return az_hash_u64 ((*((const uint32_t *) inst) == 0) ? 0 : 1, seed);
	}
	/* Pointer hashes by the stored address */
	if (type == AZ_TYPE_POINTER) {
		return az_hash_u64 ((uint64_t) (uintptr_t) *((void *const *) inst), seed);
	}
	PrimValue v;
	primitive_get_value (type, inst, &v);
	if (v.integral) {
		return az_hash_u64 (v.is_signed ? (uint64_t) v.sval : v.uval, seed);
	}
	if (v.im == 0.0) return az_hash_u64 (primitive_real_hash (v.re), seed);
	return az_hash_mix (az_hash_u64 (primitive_real_hash (v.re), seed), primitive_real_hash (v.im));
}

/*
 * Value comparison
 *
 * Only the real-valued arithmetic types (int8 through double) are comparable.
 * Values are compared by actual value across types with exact
 * integer-to-floating comparison, IEEE semantics (+0 == -0) and NaN reported
 * as AZ_NON_COMPARABLE.
 */

static int
primitive_int_compare_real (const PrimValue *iv, double d)
{
	if (isnan (d)) return AZ_NON_COMPARABLE;
	if (iv->is_signed) {
		if (d >= 9223372036854775808.0) return AZ_PRIM_LESS_THAN;
		if (d < -9223372036854775808.0) return AZ_PRIM_GREATER_THAN;
		if (d == (double) (int64_t) d) {
			int64_t dv = (int64_t) d;
			return (iv->sval < dv) ? AZ_PRIM_LESS_THAN : (iv->sval > dv) ? AZ_PRIM_GREATER_THAN : AZ_PRIM_EQUAL;
		}
		/* Fractional d: the integer is below d iff it is <= floor (d) */
		int64_t fl = (int64_t) floor (d);
		return (iv->sval <= fl) ? AZ_PRIM_LESS_THAN : AZ_PRIM_GREATER_THAN;
	}
	if (d < 0.0) return AZ_PRIM_GREATER_THAN;
	if (d >= 18446744073709551616.0) return AZ_PRIM_LESS_THAN;
	if (d == (double) (uint64_t) d) {
		uint64_t dv = (uint64_t) d;
		return (iv->uval < dv) ? AZ_PRIM_LESS_THAN : (iv->uval > dv) ? AZ_PRIM_GREATER_THAN : AZ_PRIM_EQUAL;
	}
	uint64_t fl = (uint64_t) floor (d);
	return (iv->uval <= fl) ? AZ_PRIM_LESS_THAN : AZ_PRIM_GREATER_THAN;
}

static int
primitive_value_compare (const PrimValue *lhs, const PrimValue *rhs)
{
	if (lhs->integral && rhs->integral) {
		if (lhs->is_signed == rhs->is_signed) {
			if (lhs->is_signed) {
				return (lhs->sval < rhs->sval) ? AZ_PRIM_LESS_THAN : (lhs->sval > rhs->sval) ? AZ_PRIM_GREATER_THAN : AZ_PRIM_EQUAL;
			}
			return (lhs->uval < rhs->uval) ? AZ_PRIM_LESS_THAN : (lhs->uval > rhs->uval) ? AZ_PRIM_GREATER_THAN : AZ_PRIM_EQUAL;
		}
		/* A negative signed value sorts below any unsigned value */
		const PrimValue *s = lhs->is_signed ? lhs : rhs;
		const PrimValue *u = lhs->is_signed ? rhs : lhs;
		if (s->sval < 0) return (lhs == s) ? AZ_PRIM_LESS_THAN : AZ_PRIM_GREATER_THAN;
		/* Both non-negative: compare the numeric values in the operand order */
		uint64_t lv = lhs->is_signed ? (uint64_t) lhs->sval : lhs->uval;
		uint64_t rv = rhs->is_signed ? (uint64_t) rhs->sval : rhs->uval;
		return (lv < rv) ? AZ_PRIM_LESS_THAN : (lv > rv) ? AZ_PRIM_GREATER_THAN : AZ_PRIM_EQUAL;
	}
	if (lhs->integral) return primitive_int_compare_real (lhs, rhs->re);
	if (rhs->integral) {
		int ord = primitive_int_compare_real (rhs, lhs->re);
		if (ord < 0) return ord;
		return 2 - ord;
	}
	/* Both real (float/double only) */
	if (isnan (lhs->re) || isnan (rhs->re)) return AZ_NON_COMPARABLE;
	if (lhs->re < rhs->re) return AZ_PRIM_LESS_THAN;
	if (lhs->re > rhs->re) return AZ_PRIM_GREATER_THAN;
	return AZ_PRIM_EQUAL;
}

int
az_primitive_compare (unsigned int lhs_type, const void *lhs_inst, unsigned int rhs_type, const void *rhs_inst)
{
	assert ((AZ_TYPE_INDEX (lhs_type) >= AZ_TYPE_IDX_INT8) && (AZ_TYPE_INDEX (lhs_type) <= AZ_TYPE_IDX_DOUBLE));
	assert ((AZ_TYPE_INDEX (rhs_type) >= AZ_TYPE_IDX_INT8) && (AZ_TYPE_INDEX (rhs_type) <= AZ_TYPE_IDX_DOUBLE));
	PrimValue lhs, rhs;
	primitive_get_value (lhs_type, lhs_inst, &lhs);
	primitive_get_value (rhs_type, rhs_inst, &rhs);
	return primitive_value_compare (&lhs, &rhs);
}

#define A AZ_CONVERT_AUTO
#define C AZ_CONVERT_CONDITIONAL
#define E AZ_CONVERT_EXPLICIT
#define N AZ_CANNOT_CONVERT

const uint8_t az_primitive_conversion_table[] = {
	/* From none */
	N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N,
	/* From any */
	N, A, N, N, N, N, N, N, N, N, N, N, N, N, N, N,
	/* From boolean */
	N, A, A, N, N, N, N, N, N, N, N, N, N, N, N, N,
	/* From int8 */
	N, A, N, A, C, A, C, A, C, A, C, A, A, A, A, N,
	/* From uint8 */
	N, A, N, C, A, A, A, A, A, A, A, A, A, A, A, N,
	/* From int16 */
	N, A, N, C, C, A, C, A, C, A, C, A, A, A, A, N,
	/* From uint16 */
	N, A, N, C, C, C, A, A, A, A, A, A, A, A, A, N,
	/* From int32 */
	N, A, N, C, C, C, C, A, C, A, C, C, A, C, A, N,
	/* From uint32 */
	N, A, N, C, C, C, C, C, A, A, A, C, A, C, A, N,
	/* From int64 */
	N, A, N, C, C, C, C, C, C, A, C, C, C, C, C, N,
	/* From uint64 */
	N, A, N, C, C, C, C, C, C, C, A, C, C, C, C, E,
	/* From float */
	N, A, N, C, C, C, C, C, C, C, C, A, A, A, A, N,
	/* From double */
	N, A, N, C, C, C, C, C, C, C, C, C, A, C, A, N,
	/* From complex float */
	N, A, N, C, C, C, C, C, C, C, C, C, C, A, A, N,
	/* From complex double */
	N, A, N, C, C, C, C, C, C, C, C, C, C, C, A, N,
	/* From pointer */
	N, A, N, N, N, N, N, N, N, N, E, N, N, N, N, A
};

