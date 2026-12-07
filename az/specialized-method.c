#define __AZ_SPECIALIZED_METHOD_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2026
*/

#include <string.h>

#include <az/specialized-method.h>
#include <az/extend.h>
#include <az/private.h>
#include <az/signature.h>

static const AZFunctionSignature *
specialized_method_signature (const AZFunctionImplementation *impl, void *inst)
{
	AZSpecializedMethod *spec = (AZSpecializedMethod *) inst;
	/* The declared (receiver-first) signature specialized against the
	 * defining type, presented as the call shape */
	unsigned int sig_type = az_signature_elide_receiver (az_type_specialize (spec->field->type, spec->def_type));
	return az_signature_from_type (sig_type);
}

static int
specialized_method_invoke (const AZFunctionImplementation *impl, void *inst, unsigned int n_args, AZStoreElement args[], AZValue data[],
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	AZSpecializedMethod *spec = (AZSpecializedMethod *) inst;
	const AZImplementation *target_impl = spec->field->value.impl;
	if (!target_impl) return AZ_NULL_VALUE;
	void *target_inst = az_value_get_inst_raw (target_impl, &spec->field->value.v);
	AZFunctionInstance *fn_inst;
	const AZFunctionImplementation *fn_impl = (const AZFunctionImplementation *) az_instance_get_interface (target_impl, target_inst, AZ_TYPE_FUNCTION, (void **) &fn_inst);
	if (!fn_impl) return AZ_NULL_VALUE;
	/* Prepend the receiver typecode as the hidden first argument - a local
	 * copy of the elements; the data buffer needs no shuffling (val_idx is
	 * an absolute index into it) */
	AZStoreElement largs[n_args + 1];
	largs[0].impl = AZ_IMPL_FROM_TYPE (AZ_TYPE_UINT32);
	largs[0].uint32_v = spec->type;
	memcpy (&largs[1], args, n_args * sizeof (AZStoreElement));
	return az_function_invoke (fn_impl, fn_inst, n_args + 1, largs, data, ret_impl, ret_val, ret_size, ctx);
}

static void
specialized_method_class_init (AZSpecializedMethodClass *klass)
{
	klass->klass.generic_idx = (uint16_t) az_function_generics_idx ();
	az_class_declare_interface (&klass->klass, 0, AZ_TYPE_FUNCTION, offsetof (AZSpecializedMethodClass, function_impl), 0);
	klass->function_impl.signature = specialized_method_signature;
	klass->function_impl.invoke = specialized_method_invoke;
}

static unsigned int specialized_method_type = 0;

unsigned int
az_specialized_method_get_type (void)
{
	unsigned int t = AZ_TYPE_READ (specialized_method_type);
	if (t) return t;
	AZ_TYPES_LOCK ();
	if (!specialized_method_type) {
		az_register_type (&specialized_method_type, (const unsigned char *) "AZSpecializedMethod", AZ_TYPE_STRUCT,
			sizeof (AZSpecializedMethodClass), sizeof (AZSpecializedMethod), AZ_FLAG_FINAL,
			1, 0,
			(void (*) (AZClass *)) specialized_method_class_init,
			NULL, NULL);
	}
	t = specialized_method_type;
	AZ_TYPES_UNLOCK ();
	return t;
}

void
az_specialized_method_setup (AZSpecializedMethod *spec, const AZField *field, unsigned int def_type, unsigned int type)
{
	spec->field = field;
	spec->def_type = def_type;
	spec->type = type;
}
