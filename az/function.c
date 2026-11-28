#define __AZ_FUNCTION_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016-2019
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include <arikkei/arikkei-strlib.h>
#include <arikkei/arikkei-iolib.h>

#include <az/base.h>
#include <az/context.h>
#include <az/extend.h>
#include <az/convert.h>
#include <az/instance.h>
#include <az/boxed-interface.h>
#include <az/object.h>
#include <az/packed-value.h>
#include <az/private.h>

#include <az/function.h>

AZ_CLASS_ALIGN AZInterfaceClass AZFunctionKlass = {
	.klass = {
		.impl = { .flags = AZ_FLAG_BLOCK | AZ_FLAG_ABSTRACT | AZ_FLAG_INTERFACE | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_FUNCTION },
		.parent = &AZInterfaceKlass.klass,
		.name = (const uint8_t *) "function",
		.alignment = 3,
		.class_size = sizeof(AZInterfaceKlass),
		.instance_size = 0,
		.to_string = az_any_to_string
	},
	.implementation_size = sizeof(AZFunctionImplementation),
	.implementation_init = NULL
};

static uint32_t
function_generics_get_signature (const AZImplementation *impl, const void *inst)
{
	/* The query may arrive with the class implementation or the function
	 * interface implementation - resolve the interface either way. Function
	 * signatures are per-instance, so there is no answer without one. */
	if (!inst) return 0;
	void *f_inst;
	const AZFunctionImplementation *fimpl =
		(const AZFunctionImplementation *) az_instance_get_interface (impl, (void *) inst, AZ_TYPE_FUNCTION, &f_inst);
	if (!fimpl) return 0;
	const AZFunctionSignature *sig = az_function_get_signature (fimpl, f_inst);
	return sig ? sig->sig_type : 0;
}

static const AZClassGenerics az_function_generics = {
	.n_params = 0,
	.get_signature = function_generics_get_signature,
};

unsigned int
az_function_generics_idx (void)
{
	static unsigned int idx = 0;
	if (!idx) idx = az_register_generics (&az_function_generics);
	return idx;
}

void
az_init_function_class (void)
{
	AZFunctionKlass.klass.generic_idx = (uint16_t) az_function_generics_idx ();
	az_class_new_with_value(&AZFunctionKlass.klass);
}

const AZFunctionSignature *
az_function_get_signature (const AZFunctionImplementation *impl, void *inst)
{
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_val_if_fail (impl != NULL, NULL);
	arikkei_return_val_if_fail (impl->signature != NULL, NULL);
#endif
	return impl->signature (impl, inst);
}

unsigned int
az_function_signature_is_assignable_to (const AZFunctionSignature *sig, const AZFunctionSignature *other, unsigned int test_ret_val)
{
	unsigned int sig_fixed = AZ_SIGNATURE_N_FIXED_ARGS(sig);
	unsigned int other_fixed = AZ_SIGNATURE_N_FIXED_ARGS(other);
	/* The implementation has to be at least as pure as the slot requires */
	if (AZ_SIGNATURE_IS_PURE(other) && !AZ_SIGNATURE_IS_PURE(sig)) return 0;
	/* A fixed implementation cannot serve the variable argument counts of a varargs slot */
	if (AZ_SIGNATURE_IS_VA_ARGS(other) && !AZ_SIGNATURE_IS_VA_ARGS(sig)) return 0;
	/* The slot may pass fewer arguments than the implementation always needs */
	if (sig_fixed > other_fixed) return 0;
	/* A fixed implementation can only serve calls with exactly its argument count */
	if (!AZ_SIGNATURE_IS_VA_ARGS(sig) && (sig_fixed != other_fixed)) return 0;
	if (test_ret_val) {
		if (AZ_SIGNATURE_RET_TYPE(sig)) {
			/* Signature with return value is assignable to void or superclass slot */
			if (AZ_SIGNATURE_RET_TYPE(other) && !az_type_is_a (AZ_SIGNATURE_RET_TYPE(sig), AZ_SIGNATURE_RET_TYPE(other))) return 0;
		} else {
			/* Void signature can only be assigned to void slot */
			if (AZ_SIGNATURE_RET_TYPE(other)) return 0;
		}
	}
	/* Fixed prefix arguments are contravariant */
	for (unsigned int i = 0; i < sig_fixed; i++) {
		if (!az_type_is_a(AZ_SIGNATURE_ARG_TYPE(other, i), AZ_SIGNATURE_ARG_TYPE(sig, i))) return 0;
	}
	if (AZ_SIGNATURE_IS_VA_ARGS(sig)) {
		unsigned int tail = AZ_SIGNATURE_VA_ARG_TYPE(sig);
		/* Extra fixed arguments of the slot are absorbed by the varargs tail */
		for (unsigned int i = sig_fixed; i < other_fixed; i++) {
			if (!az_type_is_a(AZ_SIGNATURE_ARG_TYPE(other, i), tail)) return 0;
		}
		/* Varargs tail arguments of the slot are absorbed by the varargs tail */
		if (AZ_SIGNATURE_IS_VA_ARGS(other) && !az_type_is_a(AZ_SIGNATURE_VA_ARG_TYPE(other), tail)) return 0;
	}
	return 1;
}

unsigned int
az_function_signature_is_callable_as(const AZFunctionSignature *sig, unsigned int ret_type, unsigned int n_args, const unsigned int arg_types[])
{
	unsigned int sig_fixed = AZ_SIGNATURE_N_FIXED_ARGS(sig);
	if (AZ_SIGNATURE_IS_VA_ARGS(sig)) {
		/* The varargs tail accepts 0 or more arguments */
		if (n_args < sig_fixed) return AZ_CANNOT_CONVERT;
	} else {
		if (n_args != sig_fixed) return AZ_CANNOT_CONVERT;
	}
	unsigned int max_conversion = AZ_CONVERT_SAME;
	if (ret_type) {
		if (!AZ_SIGNATURE_RET_TYPE(sig)) return AZ_CANNOT_CONVERT;
		unsigned int conversion = az_type_get_conversion_to(AZ_SIGNATURE_RET_TYPE(sig), ret_type);
		if (conversion == AZ_CANNOT_CONVERT) return AZ_CANNOT_CONVERT;
		if (conversion > max_conversion) max_conversion = conversion;
	}
	for (unsigned int i = 0; i < n_args; i++) {
		/* All varargs tail arguments have the tail type */
		unsigned int arg_type = (i < sig_fixed) ? AZ_SIGNATURE_ARG_TYPE(sig, i) : AZ_SIGNATURE_VA_ARG_TYPE(sig);
		unsigned int conversion = az_type_get_conversion_to(arg_types[i], arg_type);
		if (conversion == AZ_CANNOT_CONVERT) return AZ_CANNOT_CONVERT;
		if (conversion > max_conversion) max_conversion = conversion;
	}
	return max_conversion;
}

int
az_function_invoke (const AZFunctionImplementation *impl, void *inst, unsigned int n_args,
	AZStoreElement args[], AZValue data[],
	const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	if (impl->invoke) {
		return impl->invoke(impl, inst, n_args, args, data, ret_impl, ret_val, ret_size, ctx);
	}
	return AZ_INVALID_VALUE;
}

#if defined(__x86_64__) || defined(_M_X64)
#define ARCH_X86_64
#elif defined(__aarch64__) || defined(_M_ARM64)
#define ARCH_ARM_64
#endif

static unsigned int
function_build_arguments(const AZFunctionSignature *sig, va_list ap, AZStoreElement elems[], AZValue *vals, unsigned int val_size)
{
	unsigned int val_idx = 0;
	for (unsigned int i = 0; i < sig->n_params - 1; i++) {
		unsigned int arg_type = AZ_SIGNATURE_ARG_TYPE(sig, i);
		AZClass *klass = AZ_CLASS_FROM_TYPE(arg_type);
		if (AZ_TYPE_IS_OBJECT(arg_type)) {
			/* Objects - [pointer] */
			AZObject *obj = (AZObject *) va_arg(ap, AZObject *);
			elems[i].impl = (obj) ? (AZImplementation *) obj->klass : &klass->impl;
			elems[i].object = obj;
		} else if (AZ_TYPE_IS_FINAL(arg_type)) {
			/* Final type, no implementation */
			elems[i].impl = &klass->impl;
			if (AZ_TYPE_IS_PRIMITIVE(arg_type)) {
				/* Primitive types - [value] */
				switch(arg_type) {
					case AZ_TYPE_BOOLEAN:
						elems[i].uint32_v = va_arg(ap, uint32_t);
						break;
					case AZ_TYPE_INT8:
					case AZ_TYPE_UINT8:
						elems[i].int8_v = va_arg(ap, int32_t);
						break;
					case AZ_TYPE_INT16:
					case AZ_TYPE_UINT16:
						elems[i].int16_v = va_arg(ap, int32_t);
						break;
					case AZ_TYPE_INT32:
					case AZ_TYPE_UINT32:
						elems[i].int32_v = va_arg(ap, int32_t);
						break;
					case AZ_TYPE_INT64:
					case AZ_TYPE_UINT64:
						elems[i].int64_v = va_arg(ap, int64_t);
						break;
					case AZ_TYPE_FLOAT:
						elems[i].float_v = va_arg(ap, double);
						break;
					case AZ_TYPE_DOUBLE:
						elems[i].double_v = va_arg(ap, double);
						break;
					case AZ_TYPE_COMPLEX_FLOAT:
						elems[i].cfloat_v = va_arg(ap, AZComplexFloat);
						break;
					case AZ_TYPE_COMPLEX_DOUBLE:
						elems[i].val_idx = val_idx;
						if (val_idx < val_size) vals[val_idx].cdouble_v = va_arg(ap, AZComplexDouble);
						val_idx += 1;
						break;
					case AZ_TYPE_POINTER:
						elems[i].pointer_v = (void *) va_arg(ap, void *);
						break;
				}
			} else {
				/* Final types - [pointer] */
				void *arg_val = (void *) va_arg(ap, void *);
				if (AZ_TYPE_IS_BLOCK(arg_type)) {
					elems[i].block = arg_val;
				} else {
					AZClass *arg_class = AZ_CLASS_FROM_IMPL(elems[i].impl);
					unsigned int block_size = az_value_store_block_size(elems[i].impl);
					if (!block_size) {
						memcpy(&elems[i].val, arg_val, arg_class->instance_size);
					} else {
						elems[i].val_idx = val_idx;
						if ((val_idx + block_size) <= val_size) memcpy(vals + val_idx, arg_val, arg_class->instance_size);
						val_idx += block_size;
					}
				}
			}
		} else {
			/* Non-final types - [impl, value|pointer] */
			elems[i].impl = (const AZImplementation *) va_arg(ap, AZImplementation *);
			void *arg_val = (void *) va_arg(ap, void *);
			if (AZ_TYPE_IS_BLOCK(arg_type)) {
				elems[i].block = arg_val;
			} else {
				AZClass *arg_class = AZ_CLASS_FROM_IMPL(elems[i].impl);
				unsigned int block_size = az_value_store_block_size(elems[i].impl);
				if (!block_size) {
					memcpy(&elems[i].val, arg_val, arg_class->instance_size);
				} else {
					elems[i].val_idx = val_idx;
					if ((val_idx + block_size) <= val_size) memcpy(vals + val_idx, arg_val, arg_class->instance_size);
					val_idx += block_size;
				}
			}
		}
	}
	return val_idx;
}

int
az_function_invoke_by_signature_va (const AZFunctionImplementation *f_impl, void *f_inst, const AZFunctionSignature *sig, AZContext *ctx, const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, ...)
{
	arikkei_return_val_if_fail (f_impl != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (sig->n_params < 32, AZ_INVALID_VALUE);

	AZStoreElement elems[32];
	AZValue vals[64];

	va_list ap;
	va_start(ap, ret_size);
	unsigned int n_vals = function_build_arguments (sig, ap, elems, vals, 64);
	va_end(ap);
	if (n_vals <= 64) {
		return az_function_invoke(f_impl, f_inst, AZ_SIGNATURE_N_ARGS(sig), elems, vals, ret_impl, ret_val, ret_size, ctx);
	}
	/* The values did not fit into the stack buffer - rebuild into a heap one */
	AZValue *vptr = (AZValue *) arikkei_aligned_alloc(16, n_vals * sizeof(AZValue));
	if (!vptr) return AZ_OUT_OF_MEMORY;
	va_start(ap, ret_size);
	function_build_arguments (sig, ap, elems, vptr, n_vals);
	va_end(ap);
	int result = az_function_invoke(f_impl, f_inst, AZ_SIGNATURE_N_ARGS(sig), elems, vptr, ret_impl, ret_val, ret_size, ctx);
	arikkei_aligned_free(vptr);
	return result;
}

int
az_value_invoke_by_signature_va(const AZImplementation *impl, const AZValue *val, const AZFunctionSignature *sig, AZContext *ctx, const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, ...)
{
	arikkei_return_val_if_fail (impl != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (sig->n_params < 32, AZ_INVALID_VALUE);
	AZFunctionInstance *f_inst;
	const AZImplementation *content_impl;
	void *content_inst = az_value_get_inst(impl, val, &content_impl);
	AZFunctionImplementation *f_impl = (AZFunctionImplementation *) az_instance_get_interface (content_impl, content_inst, AZ_TYPE_FUNCTION, (void **) &f_inst);
	arikkei_return_val_if_fail (f_impl != NULL, AZ_INVALID_TYPE);

	AZStoreElement elems[32];
	AZValue vals[64];

	va_list ap;
	va_start(ap, ret_size);
	unsigned int n_vals = function_build_arguments (sig, ap, elems, vals, 64);
	va_end(ap);
	if (n_vals <= 64) {
		return az_function_invoke(f_impl, f_inst, AZ_SIGNATURE_N_ARGS(sig), elems, vals, ret_impl, ret_val, ret_size, ctx);
	}
	/* The values did not fit into the stack buffer - rebuild into a heap one */
	AZValue *vptr = (AZValue *) arikkei_aligned_alloc(16, n_vals * sizeof(AZValue));
	if (!vptr) return AZ_OUT_OF_MEMORY;
	va_start(ap, ret_size);
	function_build_arguments (sig, ap, elems, vptr, n_vals);
	va_end(ap);
	int result = az_function_invoke(f_impl, f_inst, AZ_SIGNATURE_N_ARGS(sig), elems, vptr, ret_impl, ret_val, ret_size, ctx);
	arikkei_aligned_free(vptr);
	return result;
}

#if defined(ARCH_ARM_64) && defined(__GNUC__)

/*
 * ARM64 (AAPCS64) native call
 *
 * The C code marshals the arguments into an AZNativeCallFrame (8 general purpose
 * registers, 8 FP/SIMD registers and the stack overflow area) and the assembly
 * trampoline loads the registers, copies the stack area and performs the call.
 * After the call the trampoline stores x0, d0 and d1 into the result buffer - this
 * covers all return types of the native calling rules (integers, pointers, floats,
 * doubles and 2-element homogeneous FP aggregates).
 */

#include <stddef.h>

#define AZ_NATIVE_CALL_MAX_STACK 1024

typedef struct {
	uint64_t gprs[8];
	uint64_t fprs[8];
	uint64_t stack[AZ_NATIVE_CALL_MAX_STACK / 8];
} AZNativeCallFrame;

typedef struct {
	uint64_t gpr;
	uint64_t fprs[2];
} AZNativeCallResult;

/* The trampoline expects the stack area at offset 128 (8 gprs + 8 fprs) */
_Static_assert (offsetof (AZNativeCallFrame, stack) == 128, "AZNativeCallFrame stack offset has to be 128");

extern void az_native_call_frame_arm64 (void (*func) (void), const AZNativeCallFrame *frame, uint64_t stack_bytes, AZNativeCallResult *result);

#if defined(__APPLE__)
#define AZ_NATIVE_CALL_FRAME_SYMBOL "_az_native_call_frame_arm64"
#else
#define AZ_NATIVE_CALL_FRAME_SYMBOL "az_native_call_frame_arm64"
#endif

__asm__(
	".text\n"
	".p2align 4\n"
	".globl " AZ_NATIVE_CALL_FRAME_SYMBOL "\n"
	AZ_NATIVE_CALL_FRAME_SYMBOL ":\n"
	/* x0 = function, x1 = frame, x2 = stack_bytes, x3 = result */
	"stp	x29, x30, [sp, #-32]!\n"
	"mov	x29, sp\n"
	"str	x19, [sp, #16]\n"
	"mov	x9, x0\n"		/* function */
	"mov	x10, x1\n"		/* frame */
	"mov	x19, x3\n"		/* result (callee-saved) */
	/* Allocate stack space for stack arguments (16-byte aligned) */
	"add	x12, x2, #15\n"
	"and	x12, x12, #-16\n"
	"sub	sp, sp, x12\n"
	/* Copy stack arguments */
	"cbz	x2, 2f\n"
	"add	x13, x10, #128\n"
	"mov	x14, sp\n"
	"1:\n"
	"ldr	x15, [x13], #8\n"
	"str	x15, [x14], #8\n"
	"sub	x2, x2, #8\n"
	"cbnz	x2, 1b\n"
	"2:\n"
	/* Load floating point argument registers */
	"ldp	d0, d1, [x10, #64]\n"
	"ldp	d2, d3, [x10, #80]\n"
	"ldp	d4, d5, [x10, #96]\n"
	"ldp	d6, d7, [x10, #112]\n"
	/* Load general purpose argument registers */
	"ldp	x0, x1, [x10, #0]\n"
	"ldp	x2, x3, [x10, #16]\n"
	"ldp	x4, x5, [x10, #32]\n"
	"ldp	x6, x7, [x10, #48]\n"
	/* Call the native function */
	"blr	x9\n"
	/* Store the result registers */
	"str	x0, [x19, #0]\n"
	"stp	d0, d1, [x19, #8]\n"
	/* Tear down the frame */
	"ldr	x19, [x29, #16]\n"
	"mov	sp, x29\n"
	"ldp	x29, x30, [sp], #32\n"
	"ret\n"
);

static unsigned int
native_frame_push_gpr (AZNativeCallFrame *frame, unsigned int *n_gpr, unsigned int *stack_bytes, uint64_t val)
{
	if (*n_gpr < 8) {
		frame->gprs[(*n_gpr)++] = val;
	} else {
		if (*stack_bytes + 8 > AZ_NATIVE_CALL_MAX_STACK) return 0;
		frame->stack[*stack_bytes / 8] = val;
		*stack_bytes += 8;
	}
	return 1;
}

static unsigned int
native_frame_push_fpr32 (AZNativeCallFrame *frame, unsigned int *n_fpr, unsigned int *stack_bytes, float val)
{
	if (*n_fpr < 8) {
		uint32_t u;
		memcpy (&u, &val, 4);
		frame->fprs[(*n_fpr)++] = u;
	} else {
		if (*stack_bytes + 8 > AZ_NATIVE_CALL_MAX_STACK) return 0;
		memcpy ((uint8_t *) frame->stack + *stack_bytes, &val, 4);
		*stack_bytes += 8;
	}
	return 1;
}

static unsigned int
native_frame_push_fpr64 (AZNativeCallFrame *frame, unsigned int *n_fpr, unsigned int *stack_bytes, double val)
{
	if (*n_fpr < 8) {
		memcpy (&frame->fprs[(*n_fpr)++], &val, 8);
	} else {
		if (*stack_bytes + 8 > AZ_NATIVE_CALL_MAX_STACK) return 0;
		memcpy ((uint8_t *) frame->stack + *stack_bytes, &val, 8);
		*stack_bytes += 8;
	}
	return 1;
}

static unsigned int
native_frame_push_stack (AZNativeCallFrame *frame, unsigned int *stack_bytes, const void *data, unsigned int size)
{
	unsigned int n = (size + 7) & ~7u;
	if (*stack_bytes + n > AZ_NATIVE_CALL_MAX_STACK) return 0;
	memcpy ((uint8_t *) frame->stack + *stack_bytes, data, size);
	*stack_bytes += n;
	return 1;
}

int
az_function_invoke_native(void (*func) (void), const AZFunctionSignature *sig, unsigned int n_args, AZStoreElement args[], AZValue data[], const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	AZNativeCallFrame frame;
	AZNativeCallResult result;
	AZValue64 tmp_ret;
	unsigned int n_gpr = 0, n_fpr = 0, stack_bytes = 0;
	unsigned int i, rtype;
	AZClass *rklass;

	arikkei_return_val_if_fail (func != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (sig != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (sig->n_params < 64, AZ_EXCEPTION_OUT_OF_BOUNDS);
	/* fixme: Remove this if varargs will be implemented */
	arikkei_return_val_if_fail (n_args == sig->n_params - 1, AZ_EXCEPTION_SIGNATURE_MISMATCH);

	/* Hidden return storage argument */
	unsigned int ret_type = AZ_SIGNATURE_RET_TYPE(sig);
	if (ret_type && !AZ_TYPE_IS_OBJECT (ret_type) && !AZ_TYPE_IS_PRIMITIVE (ret_type)) {
		if (!AZ_TYPE_IS_FINAL (ret_type) || !AZ_TYPE_IS_BLOCK (ret_type)) {
			/* Final values and all non-final types: the first argument is a pointer to the return storage */
			void *storage = (void *) &tmp_ret;
			if (!AZ_TYPE_IS_BLOCK (ret_type)) {
				arikkei_return_val_if_fail (AZ_CLASS_FROM_TYPE (ret_type)->instance_size <= AZ_FUNCTION_MAX_RETURN_VALUE_SIZE, AZ_EXCEPTION_OUT_OF_BOUNDS);
			}
			if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uintptr_t) storage)) return AZ_INTERNAL_INCONSISTENCY;
		}
	}

	/* Arguments */
	for (i = 0; i < sig->n_params - 1; i++) {
		unsigned int type = AZ_SIGNATURE_ARG_TYPE(sig, i);
		AZClass *klass = AZ_CLASS_FROM_TYPE (type);
		const AZImplementation *impl = args[i].impl;
		const AZValue *val = az_value_store_value_at(args, i, data);
		if (AZ_TYPE_IS_OBJECT (type)) {
			/* Objects - [pointer] */
			if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uintptr_t) val->block)) return AZ_INTERNAL_INCONSISTENCY;
		} else if (AZ_TYPE_IS_PRIMITIVE (type)) {
			/* Primitive types - [value] */
			switch (type) {
			case AZ_TYPE_BOOLEAN:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, val->boolean_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_INT8:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uint32_t) (int32_t) val->int8_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_UINT8:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, val->uint8_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_INT16:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uint32_t) (int32_t) val->int16_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_UINT16:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, val->uint16_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_INT32:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uint32_t) val->int32_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_UINT32:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, val->uint32_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_INT64:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) val->int64_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_UINT64:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, val->uint64_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_FLOAT:
				if (!native_frame_push_fpr32 (&frame, &n_fpr, &stack_bytes, val->float_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_DOUBLE:
				if (!native_frame_push_fpr64 (&frame, &n_fpr, &stack_bytes, val->double_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_COMPLEX_FLOAT:
				/* HFA of 2 floats - either both members in registers or everything on the stack */
				if (n_fpr + 2 <= 8) {
					if (!native_frame_push_fpr32 (&frame, &n_fpr, &stack_bytes, val->cfloat_v.c[0])) return AZ_INTERNAL_INCONSISTENCY;
					if (!native_frame_push_fpr32 (&frame, &n_fpr, &stack_bytes, val->cfloat_v.c[1])) return AZ_INTERNAL_INCONSISTENCY;
				} else {
					if (!native_frame_push_stack (&frame, &stack_bytes, &val->cfloat_v, 8)) return AZ_INTERNAL_INCONSISTENCY;
				}
				break;
			case AZ_TYPE_COMPLEX_DOUBLE:
				/* HFA of 2 doubles - either both members in registers or everything on the stack */
				if (n_fpr + 2 <= 8) {
					if (!native_frame_push_fpr64 (&frame, &n_fpr, &stack_bytes, val->cdouble_v.c[0])) return AZ_INTERNAL_INCONSISTENCY;
					if (!native_frame_push_fpr64 (&frame, &n_fpr, &stack_bytes, val->cdouble_v.c[1])) return AZ_INTERNAL_INCONSISTENCY;
				} else {
					if (!native_frame_push_stack (&frame, &stack_bytes, &val->cdouble_v, 16)) return AZ_INTERNAL_INCONSISTENCY;
				}
				break;
			case AZ_TYPE_POINTER:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uintptr_t) val->pointer_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			}
		} else if (AZ_TYPE_IS_FINAL (type)) {
			/* Final types - [pointer] */
			uint64_t p = (AZ_TYPE_IS_BLOCK (type)) ? (uint64_t) (uintptr_t) val->block : (uint64_t) (uintptr_t) val;
			if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, p)) return AZ_INTERNAL_INCONSISTENCY;
		} else {
			/* Non-final types - [impl, pointer] */
			/* fixme: null -> typed null - this should be handled by the caller */
			if (!impl) impl = &klass->impl;
			const AZImplementation *arg_impl;
			void *arg_inst = az_value_get_inst (impl, val, &arg_impl);
			if (AZ_IMPL_TYPE(arg_impl) == AZ_TYPE_BOXED_INTERFACE) {
				/* Native functions take naked interface views (controlled unbox) */
				az_boxed_interface_unbox (&arg_impl, &arg_inst);
			}
			if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uintptr_t) arg_impl)) return AZ_INTERNAL_INCONSISTENCY;
			if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uintptr_t) arg_inst)) return AZ_INTERNAL_INCONSISTENCY;
		}
	}

	az_native_call_frame_arm64 (func, &frame, stack_bytes, &result);

	if (!ret_type) {
		if (ret_impl) *ret_impl = NULL;
		return AZ_OK;
	}
	rtype = ret_type;
	rklass = AZ_CLASS_FROM_TYPE (rtype);
	const AZImplementation *res_impl;
	if (AZ_TYPE_IS_OBJECT (rtype)) {
		/* Objects - returned by pointer */
		AZObject *obj = (AZObject *) (uintptr_t) result.gpr;
		tmp_ret.value.block = obj;
		res_impl = (obj) ? (const AZImplementation *) obj->klass : &rklass->impl;
	} else if (AZ_TYPE_IS_PRIMITIVE (rtype)) {
		/* Primitives - returned by value */
		res_impl = &rklass->impl;
		switch (rtype) {
		case AZ_TYPE_BOOLEAN:
			tmp_ret.value.boolean_v = (uint32_t) result.gpr;
			break;
		case AZ_TYPE_INT8:
			tmp_ret.value.int8_v = (int8_t) result.gpr;
			break;
		case AZ_TYPE_UINT8:
			tmp_ret.value.uint8_v = (uint8_t) result.gpr;
			break;
		case AZ_TYPE_INT16:
			tmp_ret.value.int16_v = (int16_t) result.gpr;
			break;
		case AZ_TYPE_UINT16:
			tmp_ret.value.uint16_v = (uint16_t) result.gpr;
			break;
		case AZ_TYPE_INT32:
			tmp_ret.value.int32_v = (int32_t) result.gpr;
			break;
		case AZ_TYPE_UINT32:
			tmp_ret.value.uint32_v = (uint32_t) result.gpr;
			break;
		case AZ_TYPE_INT64:
			tmp_ret.value.int64_v = (int64_t) result.gpr;
			break;
		case AZ_TYPE_UINT64:
			tmp_ret.value.uint64_v = result.gpr;
			break;
		case AZ_TYPE_FLOAT: {
			uint32_t u = (uint32_t) result.fprs[0];
			memcpy (&tmp_ret.value.float_v, &u, 4);
			break;
		}
		case AZ_TYPE_DOUBLE:
			memcpy (&tmp_ret.value.double_v, &result.fprs[0], 8);
			break;
		case AZ_TYPE_COMPLEX_FLOAT: {
			uint32_t r = (uint32_t) result.fprs[0];
			uint32_t j = (uint32_t) result.fprs[1];
			memcpy (&tmp_ret.value.cfloat_v.c[0], &r, 4);
			memcpy (&tmp_ret.value.cfloat_v.c[1], &j, 4);
			break;
		}
		case AZ_TYPE_COMPLEX_DOUBLE:
			memcpy (&tmp_ret.value.cdouble_v.c[0], &result.fprs[0], 8);
			memcpy (&tmp_ret.value.cdouble_v.c[1], &result.fprs[1], 8);
			break;
		case AZ_TYPE_POINTER:
			tmp_ret.value.pointer_v = (void *) (uintptr_t) result.gpr;
			break;
		}
	} else if (AZ_TYPE_IS_FINAL (rtype)) {
		/* Final blocks - returned by pointer, final values were written to the hidden storage */
		res_impl = &rklass->impl;
		if (AZ_TYPE_IS_BLOCK (rtype)) tmp_ret.value.block = (void *) (uintptr_t) result.gpr;
	} else {
		/* Non-final types - implementation returned, value was written to the hidden storage */
		res_impl = (const AZImplementation *) (uintptr_t) result.gpr;
	}
	if (ret_val) {
		/* Transfer to the caller buffer, boxing if the value does not fit */
		const AZImplementation *ignored_impl;
		az_value_transfer (res_impl, ret_impl ? ret_impl : &ignored_impl, ret_val, ret_size, &tmp_ret.value);
	} else if (ret_impl) {
		*ret_impl = res_impl;
	}
	return AZ_OK;
}

#elif defined(ARCH_X86_64) && defined(__GNUC__) && !defined(_WIN32) && !defined(__CYGWIN__)

/*
 * x86-64 System V (AMD64) native call
 *
 * The C code marshals the arguments into an AZNativeCallFrame (6 general purpose
 * registers, 8 SSE registers and the stack overflow area) and the assembly
 * trampoline loads the registers, copies the stack area and performs the call.
 * Two-float aggregates (complex float) occupy a single SSE register, two-double
 * aggregates (complex double) two consecutive SSE registers - if the remaining
 * registers are not sufficient everything goes to the stack. After the call the
 * trampoline stores rax, xmm0 and xmm1 into the result buffer - this covers all
 * return types of the native calling rules (integers, pointers, floats, doubles
 * and 2-element homogeneous FP aggregates). The number of SSE argument registers
 * used is passed in al to accommodate variadic native functions.
 */

#include <stddef.h>

#define AZ_NATIVE_CALL_MAX_STACK 1024

typedef struct {
	uint64_t gprs[6];
	uint64_t fprs[8];
	uint64_t n_fpr;
	uint64_t stack[AZ_NATIVE_CALL_MAX_STACK / 8];
} AZNativeCallFrame;

typedef struct {
	uint64_t gpr;
	uint64_t fprs[2];
} AZNativeCallResult;

/* The trampoline expects the stack area at offset 120 (6 gprs + 8 fprs + n_fpr) */
_Static_assert (offsetof (AZNativeCallFrame, stack) == 120, "AZNativeCallFrame stack offset has to be 120");

extern void az_native_call_frame_sysv64 (void (*func) (void), const AZNativeCallFrame *frame, uint64_t stack_bytes, AZNativeCallResult *result);

#if defined(__APPLE__)
#define AZ_NATIVE_CALL_FRAME_SYMBOL "_az_native_call_frame_sysv64"
#else
#define AZ_NATIVE_CALL_FRAME_SYMBOL "az_native_call_frame_sysv64"
#endif

__asm__(
	".text\n"
	".p2align 4\n"
	".globl " AZ_NATIVE_CALL_FRAME_SYMBOL "\n"
	AZ_NATIVE_CALL_FRAME_SYMBOL ":\n"
	/* rdi = function, rsi = frame, rdx = stack_bytes, rcx = result */
	"pushq	%rbp\n"
	"movq	%rsp, %rbp\n"
	"pushq	%rbx\n"
	"subq	$8, %rsp\n"	/* 16-byte alignment */
	"movq	%rdi, %r10\n"	/* function */
	"movq	%rsi, %r11\n"	/* frame */
	"movq	%rcx, %rbx\n"	/* result (callee-saved) */
	/* Allocate the stack argument area (16-byte aligned) */
	"leaq	15(%rdx), %rax\n"
	"andq	$-16, %rax\n"
	"subq	%rax, %rsp\n"
	/* Copy stack arguments */
	"testq	%rdx, %rdx\n"
	"jz	2f\n"
	"leaq	120(%r11), %rcx\n"
	"movq	%rsp, %rsi\n"
	"1:\n"
	"movq	(%rcx), %rax\n"
	"movq	%rax, (%rsi)\n"
	"addq	$8, %rcx\n"
	"addq	$8, %rsi\n"
	"subq	$8, %rdx\n"
	"jnz	1b\n"
	"2:\n"
	/* Load floating point argument registers */
	"movq	48(%r11), %xmm0\n"
	"movq	56(%r11), %xmm1\n"
	"movq	64(%r11), %xmm2\n"
	"movq	72(%r11), %xmm3\n"
	"movq	80(%r11), %xmm4\n"
	"movq	88(%r11), %xmm5\n"
	"movq	96(%r11), %xmm6\n"
	"movq	104(%r11), %xmm7\n"
	/* Load general purpose argument registers */
	"movq	0(%r11), %rdi\n"
	"movq	8(%r11), %rsi\n"
	"movq	16(%r11), %rdx\n"
	"movq	24(%r11), %rcx\n"
	"movq	32(%r11), %r8\n"
	"movq	40(%r11), %r9\n"
	/* al = the number of SSE registers used */
	"movq	112(%r11), %rax\n"
	/* Call the native function */
	"call	*%r10\n"
	/* Store the result registers */
	"movq	%rax, 0(%rbx)\n"
	"movq	%xmm0, 8(%rbx)\n"
	"movq	%xmm1, 16(%rbx)\n"
	/* Tear down the frame */
	"leaq	-8(%rbp), %rsp\n"
	"popq	%rbx\n"
	"popq	%rbp\n"
	"ret\n"
);

static unsigned int
native_frame_push_gpr (AZNativeCallFrame *frame, unsigned int *n_gpr, unsigned int *stack_bytes, uint64_t val)
{
	if (*n_gpr < 6) {
		frame->gprs[(*n_gpr)++] = val;
	} else {
		if (*stack_bytes + 8 > AZ_NATIVE_CALL_MAX_STACK) return 0;
		frame->stack[*stack_bytes / 8] = val;
		*stack_bytes += 8;
	}
	return 1;
}

static unsigned int
native_frame_push_fpr32 (AZNativeCallFrame *frame, unsigned int *n_fpr, unsigned int *stack_bytes, float val)
{
	if (*n_fpr < 8) {
		uint32_t u;
		memcpy (&u, &val, 4);
		frame->fprs[(*n_fpr)++] = u;
	} else {
		if (*stack_bytes + 8 > AZ_NATIVE_CALL_MAX_STACK) return 0;
		memcpy ((uint8_t *) frame->stack + *stack_bytes, &val, 4);
		*stack_bytes += 8;
	}
	return 1;
}

static unsigned int
native_frame_push_fpr64 (AZNativeCallFrame *frame, unsigned int *n_fpr, unsigned int *stack_bytes, double val)
{
	if (*n_fpr < 8) {
		memcpy (&frame->fprs[(*n_fpr)++], &val, 8);
	} else {
		if (*stack_bytes + 8 > AZ_NATIVE_CALL_MAX_STACK) return 0;
		memcpy ((uint8_t *) frame->stack + *stack_bytes, &val, 8);
		*stack_bytes += 8;
	}
	return 1;
}

static unsigned int
native_frame_push_stack (AZNativeCallFrame *frame, unsigned int *stack_bytes, const void *data, unsigned int size)
{
	unsigned int n = (size + 7) & ~7u;
	if (*stack_bytes + n > AZ_NATIVE_CALL_MAX_STACK) return 0;
	memcpy ((uint8_t *) frame->stack + *stack_bytes, data, size);
	*stack_bytes += n;
	return 1;
}

int
az_function_invoke_native(void (*func) (void), const AZFunctionSignature *sig, unsigned int n_args, AZStoreElement args[], AZValue data[], const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	AZNativeCallFrame frame;
	AZNativeCallResult result;
	AZValue64 tmp_ret;
	unsigned int n_gpr = 0, n_fpr = 0, stack_bytes = 0;
	unsigned int i, rtype;
	AZClass *rklass;

	arikkei_return_val_if_fail (func != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (sig != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (sig->n_params < 64, AZ_EXCEPTION_OUT_OF_BOUNDS);
	/* fixme: Remove this if varargs will be implemented */
	arikkei_return_val_if_fail (n_args == sig->n_params - 1, AZ_EXCEPTION_SIGNATURE_MISMATCH);

	/* Hidden return storage argument */
	unsigned int ret_type = AZ_SIGNATURE_RET_TYPE(sig);
	if (ret_type && !AZ_TYPE_IS_OBJECT (ret_type) && !AZ_TYPE_IS_PRIMITIVE (ret_type)) {
		if (!AZ_TYPE_IS_FINAL (ret_type) || !AZ_TYPE_IS_BLOCK (ret_type)) {
			/* Final values and all non-final types: the first argument is a pointer to the return storage */
			void *storage = (void *) &tmp_ret;
			if (!AZ_TYPE_IS_BLOCK (ret_type)) {
				arikkei_return_val_if_fail (AZ_CLASS_FROM_TYPE (ret_type)->instance_size <= AZ_FUNCTION_MAX_RETURN_VALUE_SIZE, AZ_EXCEPTION_OUT_OF_BOUNDS);
			}
			if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uintptr_t) storage)) return AZ_INTERNAL_INCONSISTENCY;
		}
	}

	/* Arguments */
	for (i = 0; i < sig->n_params - 1; i++) {
		unsigned int type = AZ_SIGNATURE_ARG_TYPE(sig, i);
		AZClass *klass = AZ_CLASS_FROM_TYPE (type);
		const AZImplementation *impl = args[i].impl;
		const AZValue *val = az_value_store_value_at(args, i, data);
		if (AZ_TYPE_IS_OBJECT (type)) {
			/* Objects - [pointer] */
			if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uintptr_t) val->block)) return AZ_INTERNAL_INCONSISTENCY;
		} else if (AZ_TYPE_IS_PRIMITIVE (type)) {
			/* Primitive types - [value] */
			switch (type) {
			case AZ_TYPE_BOOLEAN:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, val->boolean_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_INT8:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uint32_t) (int32_t) val->int8_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_UINT8:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, val->uint8_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_INT16:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uint32_t) (int32_t) val->int16_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_UINT16:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, val->uint16_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_INT32:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uint32_t) val->int32_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_UINT32:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, val->uint32_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_INT64:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) val->int64_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_UINT64:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) val->uint64_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_FLOAT:
				if (!native_frame_push_fpr32 (&frame, &n_fpr, &stack_bytes, val->float_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_DOUBLE:
				if (!native_frame_push_fpr64 (&frame, &n_fpr, &stack_bytes, val->double_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_COMPLEX_FLOAT:
				/* Two-float aggregate - both members in a single SSE register or on the stack */
				if (n_fpr < 8) {
					memcpy (&frame.fprs[n_fpr++], &val->cfloat_v, 8);
				} else {
					if (!native_frame_push_stack (&frame, &stack_bytes, &val->cfloat_v, 8)) return AZ_INTERNAL_INCONSISTENCY;
				}
				break;
			case AZ_TYPE_COMPLEX_DOUBLE:
				/* Two-double aggregate - members in two consecutive SSE registers or everything on the stack */
				if (n_fpr + 2 <= 8) {
					if (!native_frame_push_fpr64 (&frame, &n_fpr, &stack_bytes, val->cdouble_v.c[0])) return AZ_INTERNAL_INCONSISTENCY;
					if (!native_frame_push_fpr64 (&frame, &n_fpr, &stack_bytes, val->cdouble_v.c[1])) return AZ_INTERNAL_INCONSISTENCY;
				} else {
					if (!native_frame_push_stack (&frame, &stack_bytes, &val->cdouble_v, 16)) return AZ_INTERNAL_INCONSISTENCY;
				}
				break;
			case AZ_TYPE_POINTER:
				if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uintptr_t) val->pointer_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			}
		} else if (AZ_TYPE_IS_FINAL (type)) {
			/* Final types - [pointer] */
			uint64_t p = (AZ_TYPE_IS_BLOCK (type)) ? (uint64_t) (uintptr_t) val->block : (uint64_t) (uintptr_t) val;
			if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, p)) return AZ_INTERNAL_INCONSISTENCY;
		} else {
			/* Non-final types - [impl, pointer] */
			/* fixme: null -> typed null - this should be handled by the caller */
			if (!impl) impl = &klass->impl;
			const AZImplementation *arg_impl;
			void *arg_inst = az_value_get_inst (impl, val, &arg_impl);
			if (AZ_IMPL_TYPE(arg_impl) == AZ_TYPE_BOXED_INTERFACE) {
				/* Native functions take naked interface views (controlled unbox) */
				az_boxed_interface_unbox (&arg_impl, &arg_inst);
			}
			if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uintptr_t) arg_impl)) return AZ_INTERNAL_INCONSISTENCY;
			if (!native_frame_push_gpr (&frame, &n_gpr, &stack_bytes, (uint64_t) (uintptr_t) arg_inst)) return AZ_INTERNAL_INCONSISTENCY;
		}
	}

	frame.n_fpr = n_fpr;
	az_native_call_frame_sysv64 (func, &frame, stack_bytes, &result);

	if (!ret_type) {
		if (ret_impl) *ret_impl = NULL;
		return AZ_OK;
	}
	rtype = ret_type;
	rklass = AZ_CLASS_FROM_TYPE (rtype);
	const AZImplementation *res_impl;
	if (AZ_TYPE_IS_OBJECT (rtype)) {
		/* Objects - returned by pointer */
		AZObject *obj = (AZObject *) (uintptr_t) result.gpr;
		tmp_ret.value.block = obj;
		res_impl = (obj) ? (const AZImplementation *) obj->klass : &rklass->impl;
	} else if (AZ_TYPE_IS_PRIMITIVE (rtype)) {
		/* Primitives - returned by value */
		res_impl = &rklass->impl;
		switch (rtype) {
		case AZ_TYPE_BOOLEAN:
			tmp_ret.value.boolean_v = (uint32_t) result.gpr;
			break;
		case AZ_TYPE_INT8:
			tmp_ret.value.int8_v = (int8_t) result.gpr;
			break;
		case AZ_TYPE_UINT8:
			tmp_ret.value.uint8_v = (uint8_t) result.gpr;
			break;
		case AZ_TYPE_INT16:
			tmp_ret.value.int16_v = (int16_t) result.gpr;
			break;
		case AZ_TYPE_UINT16:
			tmp_ret.value.uint16_v = (uint16_t) result.gpr;
			break;
		case AZ_TYPE_INT32:
			tmp_ret.value.int32_v = (int32_t) result.gpr;
			break;
		case AZ_TYPE_UINT32:
			tmp_ret.value.uint32_v = (uint32_t) result.gpr;
			break;
		case AZ_TYPE_INT64:
			tmp_ret.value.int64_v = (int64_t) result.gpr;
			break;
		case AZ_TYPE_UINT64:
			tmp_ret.value.uint64_v = result.gpr;
			break;
		case AZ_TYPE_FLOAT: {
			uint32_t u = (uint32_t) result.fprs[0];
			memcpy (&tmp_ret.value.float_v, &u, 4);
			break;
		}
		case AZ_TYPE_DOUBLE:
			memcpy (&tmp_ret.value.double_v, &result.fprs[0], 8);
			break;
		case AZ_TYPE_COMPLEX_FLOAT: {
			/* Two-float aggregate - returned in a single SSE register (r in the low dword, i in the high) */
			uint32_t r = (uint32_t) result.fprs[0];
			uint32_t j = (uint32_t) (result.fprs[0] >> 32);
			memcpy (&tmp_ret.value.cfloat_v.c[0], &r, 4);
			memcpy (&tmp_ret.value.cfloat_v.c[1], &j, 4);
			break;
		}
		case AZ_TYPE_COMPLEX_DOUBLE:
			memcpy (&tmp_ret.value.cdouble_v.c[0], &result.fprs[0], 8);
			memcpy (&tmp_ret.value.cdouble_v.c[1], &result.fprs[1], 8);
			break;
		case AZ_TYPE_POINTER:
			tmp_ret.value.pointer_v = (void *) (uintptr_t) result.gpr;
			break;
		}
	} else if (AZ_TYPE_IS_FINAL (rtype)) {
		/* Final blocks - returned by pointer, final values were written to the hidden storage */
		res_impl = &rklass->impl;
		if (AZ_TYPE_IS_BLOCK (rtype)) tmp_ret.value.block = (void *) (uintptr_t) result.gpr;
	} else {
		/* Non-final types - implementation returned, value was written to the hidden storage */
		res_impl = (const AZImplementation *) (uintptr_t) result.gpr;
	}
	if (ret_val) {
		/* Transfer to the caller buffer, boxing if the value does not fit */
		const AZImplementation *ignored_impl;
		az_value_transfer (res_impl, ret_impl ? ret_impl : &ignored_impl, ret_val, ret_size, &tmp_ret.value);
	} else if (ret_impl) {
		*ret_impl = res_impl;
	}
	return AZ_OK;
}

#elif defined(AZ_NATIVE_CALL_WIN64)

/*
 * Windows x64 (Microsoft x64 calling convention) native call
 *
 * The C code marshals the arguments into an AZNativeCallFrame (4 general purpose
 * registers, 4 FP registers and the stack overflow area) and the MASM trampoline
 * loads the registers, copies the stack area and performs the call. Integer and
 * floating point arguments share the same four argument slots - the register used
 * (rcx/rdx/r8/r9 or xmm0-xmm3) depends on the position and type of the argument.
 * Aggregates of 1, 2, 4 or 8 bytes (complex float) are passed and returned by value
 * as if they were integers, larger aggregates (complex double) are passed by pointer
 * and returned through a hidden storage pointer (the first argument). After the call
 * the trampoline stores rax and xmm0 into the result buffer - this covers all return
 * types of the native calling rules (integers, pointers, floats, doubles and 8-byte
 * aggregates).
 */

#include <stddef.h>

#define AZ_NATIVE_CALL_MAX_STACK 1024

typedef struct {
	uint64_t gprs[4];
	uint64_t fprs[4];
	uint64_t stack[AZ_NATIVE_CALL_MAX_STACK / 8];
} AZNativeCallFrame;

typedef struct {
	uint64_t gpr;
	uint64_t fpr;
} AZNativeCallResult;

/* The trampoline expects the stack area at offset 64 (4 gprs + 4 fprs) */
_Static_assert (offsetof (AZNativeCallFrame, stack) == 64, "AZNativeCallFrame stack offset has to be 64");

extern void az_native_call_frame_win64 (void (*func) (void), const AZNativeCallFrame *frame, uint64_t stack_bytes, AZNativeCallResult *result);

static unsigned int
native_frame_push_gpr (AZNativeCallFrame *frame, unsigned int *n_slots, unsigned int *stack_bytes, uint64_t val)
{
	if (*n_slots < 4) {
		frame->gprs[(*n_slots)++] = val;
	} else {
		if (*stack_bytes + 8 > AZ_NATIVE_CALL_MAX_STACK) return 0;
		frame->stack[*stack_bytes / 8] = val;
		*stack_bytes += 8;
	}
	return 1;
}

static unsigned int
native_frame_push_fpr32 (AZNativeCallFrame *frame, unsigned int *n_slots, unsigned int *stack_bytes, float val)
{
	if (*n_slots < 4) {
		uint32_t u;
		memcpy (&u, &val, 4);
		frame->fprs[(*n_slots)++] = u;
	} else {
		if (*stack_bytes + 8 > AZ_NATIVE_CALL_MAX_STACK) return 0;
		memset ((uint8_t *) frame->stack + *stack_bytes, 0, 8);
		memcpy ((uint8_t *) frame->stack + *stack_bytes, &val, 4);
		*stack_bytes += 8;
	}
	return 1;
}

static unsigned int
native_frame_push_fpr64 (AZNativeCallFrame *frame, unsigned int *n_slots, unsigned int *stack_bytes, double val)
{
	if (*n_slots < 4) {
		memcpy (&frame->fprs[(*n_slots)++], &val, 8);
	} else {
		if (*stack_bytes + 8 > AZ_NATIVE_CALL_MAX_STACK) return 0;
		memcpy ((uint8_t *) frame->stack + *stack_bytes, &val, 8);
		*stack_bytes += 8;
	}
	return 1;
}

int
az_function_invoke_native(void (*func) (void), const AZFunctionSignature *sig, unsigned int n_args, AZStoreElement args[], AZValue data[], const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	AZNativeCallFrame frame;
	AZNativeCallResult result;
	AZValue64 tmp_ret;
	unsigned int n_slots = 0, stack_bytes = 0;
	unsigned int i, rtype;
	AZClass *rklass;

	arikkei_return_val_if_fail (func != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (sig != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (sig->n_params < 64, AZ_EXCEPTION_OUT_OF_BOUNDS);
	/* fixme: Remove this if varargs will be implemented */
	arikkei_return_val_if_fail (n_args == sig->n_params - 1, AZ_EXCEPTION_SIGNATURE_MISMATCH);

	/* Hidden return storage argument */
	unsigned int ret_type = AZ_SIGNATURE_RET_TYPE(sig);
	if (ret_type) {
		if (ret_type == AZ_TYPE_COMPLEX_DOUBLE) {
			/* 16-byte aggregate - returned through a hidden storage pointer by the ABI */
			if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, (uint64_t) (uintptr_t) &tmp_ret)) return AZ_INTERNAL_INCONSISTENCY;
		} else if (!AZ_TYPE_IS_OBJECT (ret_type) && !AZ_TYPE_IS_PRIMITIVE (ret_type)) {
			if (!AZ_TYPE_IS_FINAL (ret_type) || !AZ_TYPE_IS_BLOCK (ret_type)) {
				/* Final values and all non-final types: the first argument is a pointer to the return storage */
				void *storage = (void *) &tmp_ret;
				if (!AZ_TYPE_IS_BLOCK (ret_type)) {
					arikkei_return_val_if_fail (AZ_CLASS_FROM_TYPE (ret_type)->instance_size <= AZ_FUNCTION_MAX_RETURN_VALUE_SIZE, AZ_EXCEPTION_OUT_OF_BOUNDS);
				}
				if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, (uint64_t) (uintptr_t) storage)) return AZ_INTERNAL_INCONSISTENCY;
			}
		}
	}

	/* Arguments */
	for (i = 0; i < sig->n_params - 1; i++) {
		unsigned int type = AZ_SIGNATURE_ARG_TYPE(sig, i);
		AZClass *klass = AZ_CLASS_FROM_TYPE (type);
		const AZImplementation *impl = args[i].impl;
		const AZValue *val = az_value_store_value_at(args, i, data);
		if (AZ_TYPE_IS_OBJECT (type)) {
			/* Objects - [pointer] */
			if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, (uint64_t) (uintptr_t) val->block)) return AZ_INTERNAL_INCONSISTENCY;
		} else if (AZ_TYPE_IS_PRIMITIVE (type)) {
			/* Primitive types - [value] */
			switch (type) {
			case AZ_TYPE_BOOLEAN:
				if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, val->boolean_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_INT8:
				if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, (uint64_t) (uint32_t) (int32_t) val->int8_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_UINT8:
				if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, val->uint8_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_INT16:
				if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, (uint64_t) (uint32_t) (int32_t) val->int16_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_UINT16:
				if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, val->uint16_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_INT32:
				if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, (uint64_t) (uint32_t) val->int32_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_UINT32:
				if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, val->uint32_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_INT64:
				if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, (uint64_t) val->int64_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_UINT64:
				if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, val->uint64_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_FLOAT:
				if (!native_frame_push_fpr32 (&frame, &n_slots, &stack_bytes, val->float_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_DOUBLE:
				if (!native_frame_push_fpr64 (&frame, &n_slots, &stack_bytes, val->double_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_COMPLEX_FLOAT: {
				/* 8-byte aggregate - passed by value as if it was an integer */
				uint64_t u;
				memcpy (&u, &val->cfloat_v, 8);
				if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, u)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			}
			case AZ_TYPE_COMPLEX_DOUBLE:
				/* 16-byte aggregate - passed by pointer */
				if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, (uint64_t) (uintptr_t) &val->cdouble_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			case AZ_TYPE_POINTER:
				if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, (uint64_t) (uintptr_t) val->pointer_v)) return AZ_INTERNAL_INCONSISTENCY;
				break;
			}
		} else if (AZ_TYPE_IS_FINAL (type)) {
			/* Final types - [pointer] */
			uint64_t p = (AZ_TYPE_IS_BLOCK (type)) ? (uint64_t) (uintptr_t) val->block : (uint64_t) (uintptr_t) val;
			if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, p)) return AZ_INTERNAL_INCONSISTENCY;
		} else {
			/* Non-final types - [impl, pointer] */
			/* fixme: null -> typed null - this should be handled by the caller */
			if (!impl) impl = &klass->impl;
			const AZImplementation *arg_impl;
			void *arg_inst = az_value_get_inst (impl, val, &arg_impl);
			if (AZ_IMPL_TYPE(arg_impl) == AZ_TYPE_BOXED_INTERFACE) {
				/* Native functions take naked interface views (controlled unbox) */
				az_boxed_interface_unbox (&arg_impl, &arg_inst);
			}
			if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, (uint64_t) (uintptr_t) arg_impl)) return AZ_INTERNAL_INCONSISTENCY;
			if (!native_frame_push_gpr (&frame, &n_slots, &stack_bytes, (uint64_t) (uintptr_t) arg_inst)) return AZ_INTERNAL_INCONSISTENCY;
		}
	}

	az_native_call_frame_win64 (func, &frame, stack_bytes, &result);

	if (!ret_type) {
		if (ret_impl) *ret_impl = NULL;
		return AZ_OK;
	}
	rtype = ret_type;
	rklass = AZ_CLASS_FROM_TYPE (rtype);
	const AZImplementation *res_impl;
	if (AZ_TYPE_IS_OBJECT (rtype)) {
		/* Objects - returned by pointer */
		AZObject *obj = (AZObject *) (uintptr_t) result.gpr;
		tmp_ret.value.block = obj;
		res_impl = (obj) ? (const AZImplementation *) obj->klass : &rklass->impl;
	} else if (AZ_TYPE_IS_PRIMITIVE (rtype)) {
		/* Primitives - returned by value */
		res_impl = &rklass->impl;
		switch (rtype) {
		case AZ_TYPE_BOOLEAN:
			tmp_ret.value.boolean_v = (uint32_t) result.gpr;
			break;
		case AZ_TYPE_INT8:
			tmp_ret.value.int8_v = (int8_t) result.gpr;
			break;
		case AZ_TYPE_UINT8:
			tmp_ret.value.uint8_v = (uint8_t) result.gpr;
			break;
		case AZ_TYPE_INT16:
			tmp_ret.value.int16_v = (int16_t) result.gpr;
			break;
		case AZ_TYPE_UINT16:
			tmp_ret.value.uint16_v = (uint16_t) result.gpr;
			break;
		case AZ_TYPE_INT32:
			tmp_ret.value.int32_v = (int32_t) result.gpr;
			break;
		case AZ_TYPE_UINT32:
			tmp_ret.value.uint32_v = (uint32_t) result.gpr;
			break;
		case AZ_TYPE_INT64:
			tmp_ret.value.int64_v = (int64_t) result.gpr;
			break;
		case AZ_TYPE_UINT64:
			tmp_ret.value.uint64_v = result.gpr;
			break;
		case AZ_TYPE_FLOAT: {
			uint32_t u = (uint32_t) result.fpr;
			memcpy (&tmp_ret.value.float_v, &u, 4);
			break;
		}
		case AZ_TYPE_DOUBLE:
			memcpy (&tmp_ret.value.double_v, &result.fpr, 8);
			break;
		case AZ_TYPE_COMPLEX_FLOAT: {
			/* 8-byte aggregate - returned in rax (r in the low dword, i in the high) */
			uint32_t r = (uint32_t) result.gpr;
			uint32_t j = (uint32_t) (result.gpr >> 32);
			memcpy (&tmp_ret.value.cfloat_v.c[0], &r, 4);
			memcpy (&tmp_ret.value.cfloat_v.c[1], &j, 4);
			break;
		}
		case AZ_TYPE_COMPLEX_DOUBLE:
			/* 16-byte aggregate - written to the hidden storage */
			break;
		case AZ_TYPE_POINTER:
			tmp_ret.value.pointer_v = (void *) (uintptr_t) result.gpr;
			break;
		}
	} else if (AZ_TYPE_IS_FINAL (rtype)) {
		/* Final blocks - returned by pointer, final values were written to the hidden storage */
		res_impl = &rklass->impl;
		if (AZ_TYPE_IS_BLOCK (rtype)) tmp_ret.value.block = (void *) (uintptr_t) result.gpr;
	} else {
		/* Non-final types - implementation returned, value was written to the hidden storage */
		res_impl = (const AZImplementation *) (uintptr_t) result.gpr;
	}
	if (ret_val) {
		/* Transfer to the caller buffer, boxing if the value does not fit */
		const AZImplementation *ignored_impl;
		az_value_transfer (res_impl, ret_impl ? ret_impl : &ignored_impl, ret_val, ret_size, &tmp_ret.value);
	} else if (ret_impl) {
		*ret_impl = res_impl;
	}
	return AZ_OK;
}

#else

int
az_function_invoke_native(void (*func) (void), const AZFunctionSignature *sig, unsigned int n_args, AZStoreElement args[], AZValue data[], const AZImplementation **ret_impl, AZValue *ret_val, unsigned int ret_size, AZContext *ctx)
{
	fprintf (stderr, "az_function_invoke_native is not implemented for this architecture\n");
	return AZ_NOT_IMPLEMENTED;
}

#endif
