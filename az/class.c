#define __AZ_CLASS_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016
*/

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#if defined(_WIN32)
#include <malloc.h>
#endif

#include <arikkei/arikkei-strlib.h>

#include <az/base.h>
#include <az/properties.h>
#include <az/class.h>
#include <az/extend.h>
#include <az/function-native.h>
#include <az/function-value.h>
#include <az/packed-value.h>
#include <az/private.h>
#include <az/string.h>

static unsigned char zero_val[16] = { 0 };

AZClass *
az_class_new (const unsigned char *name, unsigned int parent_type, unsigned int class_size, unsigned int instance_size, unsigned int flags,
	void (*instance_init) (const AZImplementation *, void *),
	void (*instance_finalize) (const AZImplementation *, void *))
{
#ifdef AZ_SAFETY_CHECKS
	ENSURE_INITIALIZED();
#endif
	arikkei_return_val_if_fail (!AZ_TYPE_IS_FINAL(parent_type), 0);

	/* Classes are cache-line aligned and padded so they never share line tails */
	unsigned int alloc_size = (class_size + AZ_CLASS_ALIGNMENT - 1) & ~(unsigned int) (AZ_CLASS_ALIGNMENT - 1);
#if defined(_WIN32)
	AZClass *klass = (AZClass *) _aligned_malloc (alloc_size, AZ_CLASS_ALIGNMENT);
#else
	AZClass *klass = (AZClass *) aligned_alloc (AZ_CLASS_ALIGNMENT, alloc_size);
#endif
	arikkei_return_val_if_fail (klass != NULL, NULL);
	memset (klass, 0, alloc_size);
	if (parent_type) {
		/* The parent class is constructed on demand */
		AZClass *parent_class = az_type_get_class (parent_type);
		arikkei_return_val_if_fail (parent_class != NULL, NULL);
#ifdef AZ_SAFETY_CHECKS
		arikkei_return_val_if_fail (class_size >= parent_class->class_size, NULL);
		arikkei_return_val_if_fail (instance_size >= parent_class->instance_size, NULL);
#endif
		memcpy (klass, parent_class, parent_class->class_size);
		/* Overwrite values from supertype */
		/* ABSTRACT and HAS_DEFAULT are never propagated; the work flags and the
		 * post-init marker are recomputed in az_class_post_init */
		klass->impl.flags &= ~(AZ_FLAG_ABSTRACT | AZ_FLAG_HAS_DEFAULT | AZ_COMPUTED_FLAG_MASK | AZ_FLAG_POST_INITED | AZ_FLAG_VARIABLE_SIZE);
		klass->impl.type = 0;
		klass->parent = parent_class;
		klass->n_ifaces_self = 0;
		klass->n_props_self = 0;
		klass->props_self = NULL;
		/* Generic manipulation is never inherited: a subclass of a generic class
		 * must register its own AZClassGenerics (the parent's param maps are wrong
		 * for it); delegation/allocators are inherited on purpose */
		klass->generic_idx = 0;
	}
	klass->impl.flags |= flags;
	klass->name = name;
	klass->class_size = class_size;
	klass->instance_size = instance_size;
	klass->instance_init = instance_init;
	klass->instance_finalize = instance_finalize;

	/* The typecode is assigned and the class published by the caller (az_type_construct) */
	return klass;
}

void
az_class_new_with_value (AZClass *klass)
{
	/* Have to allocate properties because we cannot do that in static initializer */
	klass->props_self = (AZField *) calloc (klass->n_props_self, sizeof (AZField));
	/* Fundamental classes are statically initialized; publish immediately */
	/* (az_init runs before any concurrent access) */
	az_class_publish (klass);
	/* The post_init has to be called explicitly for static classes as soon as dependencies are built */
}

void
az_class_declare_interface (AZClass *klass, unsigned int idx, unsigned int type, unsigned int impl_offset, unsigned int inst_offset)
{
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_if_fail (klass != NULL);
	arikkei_return_if_fail (idx < klass->n_ifaces_self);
	arikkei_return_if_fail (AZ_TYPE_IS_INTERFACE(type));
	arikkei_return_if_fail (impl_offset <= UINT16_MAX);
	arikkei_return_if_fail (inst_offset <= UINT16_MAX);
#endif
	/*
	 * The interface class is needed to initialize the embedded implementation and to
	 * resolve the interface chain in az_class_post_init; az_type_get_class constructs
	 * it on demand. NULL means a genuine extends/implements cycle (the interface is
	 * already being constructed), which is rejected with a clear warning.
	 */
	AZClass *iface_class = az_type_get_class (type);
	if (!iface_class) {
		fprintf (stderr, "az_class_declare_interface: %s cannot declare interface type %u:"
			" circular interface implementation\n",
			(const char *) klass->name, type);
		return;
	}
#ifdef AZ_SAFETY_CHECKS
	/*
	 * Value type instances are memcpy'd and cleared without destruction, so a value
	 * class may only implement interfaces whose instance state is destructor-free
	 * (see "Value type (struct) requirements" in class.h)
	 */
	if (AZ_CLASS_IS_VALUE(klass)) {
		if (iface_class->instance_finalize) {
			fprintf (stderr, "az_class_declare_interface: value class %s implements interface %s"
				" which has a finalizer; value instances are memcpy'd and never destructed\n",
				(const char *) klass->name, (const char *) iface_class->name);
		}
		for (unsigned int i = 0; i < iface_class->n_ifaces_all; i++) {
			const AZIFEntry *sub_entry = az_class_iface_all (iface_class, i);
			if (!sub_entry->type) continue;
			AZClass *sub_class = AZ_CLASS_FROM_TYPE (sub_entry->type);
			if (sub_class->instance_finalize) {
				fprintf (stderr, "az_class_declare_interface: value class %s implements interface %s"
					" whose super-interface %s has a finalizer; value instances are memcpy'd and never destructed\n",
					(const char *) klass->name, (const char *) iface_class->name, (const char *) sub_class->name);
			}
		}
	}
#endif
	AZIFEntry *ifentry = (klass->n_ifaces_self <= 2) ? &klass->ifaces[idx] : &klass->ifaces_all[idx];
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_if_fail (!ifentry->type);
#endif
	*ifentry = (AZIFEntry) {type, impl_offset, inst_offset};
	/* if class is interface, sub-implementations are defined in it's standalone implementations instead */
	if (!AZ_CLASS_IS_INTERFACE(klass)) {
		/* Init implementation */
		az_implementation_init_by_type ((AZImplementation *) ((char *) klass + ifentry->impl_offset), ifentry->type);
	}
}

#define noVERBOSE

void
az_class_post_init (AZClass *klass)
{
	unsigned int i;
	/* Static classes are post-initialized at publish; heap classes after class_init */
	if (klass->impl.flags & AZ_FLAG_POST_INITED) return;
	/*
	 * Until this point the self interface declarations live in the inline array
	 * (n_ifaces_self <= 2) or in a temporary heap array pointed to by ifaces_all
	 * (n_ifaces_self > 2). The full list cannot be built earlier because its
	 * size is only known once the transitive closures are counted below.
	 */
	AZIFEntry *self = (klass->n_ifaces_self <= 2) ? klass->ifaces : klass->ifaces_all;
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_if_fail (!(klass->alignment & (klass->alignment + 1)));
	/*
	 * Value type instances are memcpy'd and cleared without destruction, so a
	 * value class must not rely on a finalizer (see "Value type (struct)
	 * requirements" in class.h)
	 */
	if (!(AZ_CLASS_IS_BLOCK(klass) || AZ_CLASS_IS_ABSTRACT(klass)) && klass->instance_finalize) {
		fprintf (stderr, "az_class_post_init: value class %s has a finalizer;"
			" value instances are memcpy'd and never destructed\n", (const char *) klass->name);
	}
	for (i = 0; i < klass->n_ifaces_self; i++) {
		if (!self[i].type) {
			fprintf (stderr, "az_class_post_init: Klass %s interface %u is not defined\n", klass->name, i);
		}
	}
	for (i = 0; i < klass->n_props_self; i++) {
		if (!klass->props_self[i].key) {
			fprintf (stderr, "az_class_post_init: Klass %s property %u is not defined\n", klass->name, i);
		}
	}
#endif
	if (klass->n_ifaces_self) {
		/*
		 * Count all interfaces (n_ifaces_all has the parent value initially).
		 * Rejected declarations (type == 0) keep their slot in the list but do
		 * not contribute a transitive closure.
		 */
		for (i = 0; i < klass->n_ifaces_self; i++) {
			klass->n_ifaces_all += 1;
			if (self[i].type) {
				AZClass *iface_class = AZ_CLASS_FROM_TYPE(self[i].type);
				klass->n_ifaces_all += iface_class->n_ifaces_all;
			}
		}
		AZIFEntry *ifaces;
		if (klass->n_ifaces_all <= 2) {
			/* The full list fits inline; self is inline too (n_ifaces_all >= n_ifaces_self) */
			ifaces = klass->ifaces;
		} else if ((klass->n_ifaces_self > 2) && (klass->n_ifaces_all == klass->n_ifaces_self)) {
			/* No transitives and no inherited interfaces: the temporary array is the full list */
			ifaces = self;
		} else {
#ifdef VERBOSE
			static unsigned int n_allocations = 0, allocated = 0;
			n_allocations += 1;
			allocated += klass->n_ifaces_all;
			fprintf(stderr, "az_class_post_init(): Allocated all %u (%u %u)\n", klass->n_ifaces_all, n_allocations, allocated);
#endif
			ifaces = (AZIFEntry *) malloc(klass->n_ifaces_all * sizeof(AZIFEntry));
			/*
			 * A class may implement the same interface multiple times: directly and
			 * transitively through other interfaces. Direct (self) declarations come
			 * first so they win the az_instance_get_interface lookup.
			 */
			memcpy (ifaces, self, klass->n_ifaces_self * sizeof (AZIFEntry));
		}
		unsigned int idx = klass->n_ifaces_self;
		/* Transitive closures: the offsets have to be composed with the self entry's */
		for (i = 0; i < klass->n_ifaces_self; i++) {
			/* Rejected declarations have no closure */
			if (!ifaces[i].type) continue;
			AZClass *iface_class = AZ_CLASS_FROM_TYPE(ifaces[i].type);
			for (unsigned int j = 0; j < iface_class->n_ifaces_all; j++) {
				const AZIFEntry *sub_entry = az_class_iface_all(iface_class, j);
				ifaces[idx].type = sub_entry->type;
				ifaces[idx].impl_offset = ifaces[i].impl_offset + sub_entry->impl_offset;
				ifaces[idx].inst_offset = ifaces[i].inst_offset + sub_entry->inst_offset;
				idx += 1;
			}
		}
		/* Parent offsets are class-absolute (the parent is embedded at offset 0) */
		if (klass->parent) {
			memcpy (&ifaces[idx], az_class_iface_all(klass->parent, 0), klass->parent->n_ifaces_all * sizeof (AZIFEntry));
		}
		if (ifaces != self) {
			/* Release the temporary declaration array */
			if (klass->n_ifaces_self > 2) free (self);
			if (ifaces != klass->ifaces) klass->ifaces_all = ifaces;
		}
	}
	/*
	 * Compute the construction work flags (single-word tests on the hot paths).
	 * Everything below is derived from the just-built interface list, the class
	 * virtuals set by class_init and the (already post-initialized) parent class.
	 */
	if (klass->impl.flags & AZ_FLAG_HAS_DEFAULT) {
#ifdef AZ_SAFETY_CHECKS
		/* A default value is only valid for concrete value types with fixed storage */
		arikkei_return_if_fail (AZ_CLASS_IS_BLOCK(klass) || AZ_CLASS_IS_ABSTRACT(klass));
		arikkei_return_if_fail (klass->instance_size > 0);
		arikkei_return_if_fail (klass->default_value != NULL);
#endif
	} else if (klass->instance_init) {
		/* The union holds default_value instead when AZ_FLAG_HAS_DEFAULT is set */
		klass->impl.flags |= AZ_FLAG_HAS_INSTANCE_INIT;
	}
	if (klass->instance_finalize) klass->impl.flags |= AZ_FLAG_HAS_INSTANCE_FINALIZE;
	if (klass->assignable) klass->impl.flags |= AZ_FLAG_ASSIGNABLE;
	for (i = 0; i < klass->n_ifaces_self; i++) {
		const AZIFEntry *ifentry = az_class_iface_self (klass, i);
		/* az_type_reserve sets CONSTRUCT for interfaces needing (de)construction */
		if (!ifentry->type || !AZ_TYPE_HAS_CONSTRUCT(ifentry->type)) continue;
		AZClass *iface_class = AZ_CLASS_FROM_TYPE (ifentry->type);
		/*
		 * An interface whose only construction work is zeroing its region does not
		 * need the interface walk: promote the zeroing to the whole instance
		 * (if any sub-component needs zeroed memory, the instance is zeroed).
		 * Interface classes are fully constructed at this point, so their work
		 * flags are final (and the promotion cascades through interface inheritance).
		 */
		if (!(iface_class->impl.flags & (AZ_INIT_WORK_MASK | AZ_FINALIZE_WORK_MASK))) {
			if (iface_class->impl.flags & AZ_FLAG_ZERO_MEMORY) klass->impl.flags |= AZ_FLAG_ZERO_MEMORY;
			continue;
		}
		klass->impl.flags |= AZ_FLAG_HAS_IFACE_CONSTRUCT;
	}
	if (klass->parent) {
		uint32_t pflags = klass->parent->impl.flags;
		if (pflags & AZ_INIT_WORK_MASK) klass->impl.flags |= AZ_FLAG_PARENT_CONSTRUCT;
		/* A default value replaces the whole parent subtree, so nothing below it needs finalization */
		if (!(pflags & AZ_FLAG_HAS_DEFAULT) && (pflags & AZ_FINALIZE_WORK_MASK)) klass->impl.flags |= AZ_FLAG_PARENT_FINALIZE;
	}
	klass->impl.flags |= AZ_FLAG_POST_INITED;
#ifdef VERBOSE
	if (klass->n_ifaces_all) {
		fprintf (stderr, "Class %s\n", klass->name);
		fprintf (stderr, "  Self %u\n", klass->n_ifaces_self);
		for (uint16_t i = 0; i < klass->n_ifaces_self; i++) {
			const AZIFEntry *ifentry = az_class_iface_self(klass, i);
			fprintf (stderr, "    %d: type %d\n", i, ifentry->type);
		}
		fprintf (stderr, "  All %u\n", klass->n_ifaces_all);
		for (uint16_t i = 0; i < klass->n_ifaces_all; i++) {
			const AZIFEntry *ifentry = az_class_iface_all(klass, i);
			fprintf (stderr, "    %d: type %d\n", i, ifentry->type);
		}
	}
#endif
}

/* Every VAR|i in a declared type must index the declaring class's own
 * parameters (Phase 4.2: variables are legal only in declarations of
 * generic classes) */
static unsigned int
declaration_vars_fit (unsigned int type, unsigned int n_params)
{
	if (!(type & AZ_FLAG_SIGNATURE)) return 1;
	const AZSignature *sig = az_signature_from_type (type);
	if (!sig) return 1;
	if (AZ_SIGNATURE_IS_VAR (sig)) return (sig->params[0] < n_params);
	for (unsigned int i = 0; i < sig->n_params; i++) {
		if (!declaration_vars_fit (sig->params[i], n_params)) return 0;
	}
	return 1;
}

AZField *az_class_define_property_value (AZClass *klass, unsigned int idx, const uint8_t *key, unsigned int type,
	unsigned int is_final, unsigned int spec, unsigned int write, unsigned int offset)
{
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_val_if_fail (klass != NULL, NULL);
	arikkei_return_val_if_fail (idx < klass->n_props_self, NULL);
	arikkei_return_val_if_fail (key != NULL, NULL);
	arikkei_return_val_if_fail (type != AZ_TYPE_NONE, NULL);
	arikkei_return_val_if_fail (!((write != AZ_FIELD_WRITE_NONE) && is_final), NULL);
#endif
	if (az_type_is_generic (type)) {
		const AZClassGenerics *generics = az_class_generics (klass);
		arikkei_return_val_if_fail (generics != NULL, NULL);
		arikkei_return_val_if_fail (declaration_vars_fit (type, generics->n_params), NULL);
	}
	az_field_setup_value (&klass->props_self[idx], key, type, is_final, spec, AZ_FIELD_READ_VALUE, write, offset);
	return &klass->props_self[idx];
}

void az_class_define_property_packed (AZClass *klass, unsigned int idx, const uint8_t *key, unsigned int type,
	unsigned int is_final, unsigned int spec, unsigned int write, unsigned int offset)
{
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_if_fail (klass != NULL);
	arikkei_return_if_fail (idx < klass->n_props_self);
	arikkei_return_if_fail (key != NULL);
	arikkei_return_if_fail (type != AZ_TYPE_NONE);
	arikkei_return_if_fail (!((write != AZ_FIELD_WRITE_NONE) && is_final));
#endif
	if (az_type_is_generic (type)) {
		const AZClassGenerics *generics = az_class_generics (klass);
		arikkei_return_if_fail (generics != NULL);
		arikkei_return_if_fail (declaration_vars_fit (type, generics->n_params));
	}
	az_field_setup_value (klass->props_self + idx, key, type, is_final, spec, AZ_FIELD_READ_PACKED, write, offset);
}

void az_class_define_property (AZClass *klass, unsigned int idx, const unsigned char *key, unsigned int type,
	unsigned int is_final, unsigned int spec, unsigned int read, unsigned int write, unsigned int offset,
	const AZImplementation *impl, void *inst)
{
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_if_fail (klass != NULL);
	arikkei_return_if_fail (idx < klass->n_props_self);
	arikkei_return_if_fail (key != NULL);
	arikkei_return_if_fail (type != AZ_TYPE_NONE);
	arikkei_return_if_fail (!((write != AZ_FIELD_WRITE_NONE) && is_final));
	/* A declared signature is matched at its head (e.g. the function
	 * interface for function fields); the precise signature is the
	 * set-path assignability check */
	arikkei_return_if_fail (!impl || (az_type_is_assignable_to(AZ_IMPL_TYPE(impl), AZ_TYPE_IS_SIGNATURE (type) ? az_type_get_head_type (type) : type)));
#endif
	if (az_type_is_generic (type)) {
		const AZClassGenerics *generics = az_class_generics (klass);
		arikkei_return_if_fail (generics != NULL);
		arikkei_return_if_fail (declaration_vars_fit (type, generics->n_params));
	}
	if ((read == AZ_FIELD_READ_VALUE) || (read == AZ_FIELD_READ_INSTANCE) || (read == AZ_FIELD_READ_PACKED)) {
		az_field_setup_value (klass->props_self + idx, key, type, is_final, spec, read, write, offset);
	} else if (read == AZ_FIELD_READ_METHOD) {
		az_field_setup_method (klass->props_self + idx, key, type, is_final, spec, read, write);
	} else {
		az_field_setup_stored (klass->props_self + idx, key, type, is_final, spec, read, write, impl, inst);
	}
}

void
az_class_define_method (AZClass *klass, unsigned int idx, const unsigned char *key, const AZFunctionSignature *sig,
	int (*invoke) (unsigned int, AZStoreElement *, AZValue *, const AZImplementation **, AZValue *, unsigned int, AZContext *))
{
	AZFunctionValue fval;
	az_function_value_setup (&fval, sig, invoke);
	az_class_define_property (klass, idx, key, sig->sig_type, 1, AZ_FIELD_CLASS, AZ_FIELD_READ_STORED_STATIC, AZ_FIELD_WRITE_NONE, 0,
		(AZImplementation *) az_type_get_class(AZ_TYPE_FUNCTION_VALUE), &fval);
}

void
az_class_define_specialized_method (AZClass *klass, unsigned int idx, const unsigned char *key,
	const AZFunctionSignature *sig,
	int (*invoke) (unsigned int, AZStoreElement *, AZValue *, const AZImplementation **, AZValue *, unsigned int, AZContext *))
{
	az_class_define_method (klass, idx, key, sig, invoke);
	/* The declared signature's parameter 0 is the hidden receiver */
	klass->props_self[idx].flags |= AZ_FIELD_FLAG_HIDDEN_RECEIVER;
}

void az_class_define_method_native (AZClass *klass, unsigned int idx, const unsigned char *key,
	unsigned int ret_type, unsigned int n_args, const unsigned int arg_types[],
	void (*invoke_vals) (void))
{
	AZFunctionNative fval;
	const AZFunctionSignature *sig = az_function_signature_new_with_this(0, AZ_CLASS_TYPE(klass), ret_type, n_args, arg_types);
	az_function_native_setup (&fval, sig, invoke_vals);
	az_class_define_property (klass, idx, key, sig->sig_type, 1, AZ_FIELD_CLASS, AZ_FIELD_READ_STORED_STATIC, AZ_FIELD_WRITE_NONE, 0,
		(AZImplementation *) az_type_get_class(AZ_TYPE_FUNCTION_NATIVE), &fval);
}

void az_class_define_method_va (AZClass *klass, unsigned int idx, const unsigned char* key,
	int (*invoke) (unsigned int, AZStoreElement *, AZValue *, const AZImplementation **, AZValue *, unsigned int, AZContext *), unsigned int ret_type, unsigned int n_args, ...)
{
	va_list ap;
	unsigned int arg_types[64], i;
	arikkei_return_if_fail(n_args < 64);
	va_start(ap, n_args);
	for (i = 0; i < n_args; i++) {
		arg_types[i] = va_arg(ap, unsigned int);
	}
	va_end(ap);
	const AZFunctionSignature *sig = az_function_signature_new_with_this(0, AZ_CLASS_TYPE(klass), ret_type, n_args, arg_types);
	az_class_define_method(klass, idx, key, sig, invoke);
}

void az_class_define_method_native_va (AZClass *klass, unsigned int idx, const unsigned char *key,
	void (*invoke) (void),
	unsigned int ret_type, unsigned int n_args, ...)
{
	va_list ap;
	unsigned int arg_types[64], i;
	arikkei_return_if_fail (n_args < 64);

	va_start (ap, n_args);
	for (i = 0; i < n_args; i++) {
		arg_types[i] = va_arg (ap, unsigned int);
	}
	va_end (ap);
	az_class_define_method_native(klass, idx, key, ret_type, n_args, arg_types, invoke);
}

void az_class_define_static_method_native(AZClass *klass, unsigned int idx, const unsigned char *key,
	unsigned int ret_type, unsigned int n_args, const unsigned int arg_types[],
	void (*invoke_vals) (void))
{
	AZFunctionNative fval;
	const AZFunctionSignature *sig = az_function_signature_new(0, ret_type, n_args, arg_types);
	az_function_native_setup (&fval, sig, invoke_vals);
	az_class_define_property (klass, idx, key, sig->sig_type, 1, AZ_FIELD_CLASS, AZ_FIELD_READ_STORED_STATIC, AZ_FIELD_WRITE_NONE, 0,
		(AZImplementation *) az_type_get_class(AZ_TYPE_FUNCTION_NATIVE), &fval);
}

void
az_class_define_static_method_va (AZClass *klass, unsigned int idx, const unsigned char *key,
	int (*invoke) (unsigned int, AZStoreElement *, AZValue *, const AZImplementation **, AZValue *, unsigned int, AZContext *),
	unsigned int ret_type, unsigned int n_args, ...)
{
	va_list ap;
	unsigned int arg_types[64], i;
	arikkei_return_if_fail (n_args < 64);

	va_start (ap, n_args);
	for (i = 0; i < n_args; i++) {
		arg_types[i] = va_arg (ap, unsigned int);
	}
	va_end (ap);
	const AZFunctionSignature *sig = az_function_signature_new(0, ret_type, n_args, arg_types);
	az_class_define_method (klass, idx, key, sig, invoke);
}

void az_class_define_static_method_native_va (AZClass *klass, unsigned int idx, const unsigned char *key,
	void (*invoke_vals) (void),
	unsigned int ret_type, unsigned int n_args, ...)
{
	va_list ap;
	unsigned int arg_types[64], i;
	arikkei_return_if_fail (n_args < 64);

	va_start (ap, n_args);
	for (i = 0; i < n_args; i++) {
		arg_types[i] = va_arg (ap, unsigned int);
	}
	va_end (ap);
	az_class_define_static_method_native(klass, idx, key, ret_type, n_args, arg_types, invoke_vals);
}

/* The query type of a receiver: the given type, else the instance's inherent
 * signature (the instantiation naming), else the implementation type */
static unsigned int
query_type_of (unsigned int type, const AZImplementation *impl, void *inst)
{
	if (type) return type;
	if (!impl) return 0;
	unsigned int sig = az_instance_get_signature (impl, inst);
	return sig ? sig : AZ_IMPL_TYPE (impl);
}

/* The default (non-delegating) recursive worker: never consults delegate_idx,
 * so recursion into interfaces and parents does not re-enter delegation.
 * The walk is the raw class chain and def_type is a plain class typecode. */
static int
az_lookup_property_default (unsigned int type, const AZImplementation *impl, void *inst, const AZString *key, unsigned int *def_type, const AZImplementation **sub_impl, void **sub_inst)
{
	const AZClass *klass = az_type_get_head_class (type);
	if (!klass) return AZ_NO_SUCH_PROPERTY;
	for (uint16_t i = 0; i < klass->n_props_self; i++) {
		if (az_string_equals(key, klass->props_self[i].key)) {
			/* The defining class as parameterized by the query */
			*def_type = type;
			if (sub_impl) *sub_impl = impl;
			if (sub_inst) *sub_inst = inst;
			return i;
		}
	}
	/* Superclass: the mapped parent of the query (the raw parent for plain types) */
	/* NB! Superclass properties come before interface ones, otherwise 'class' and 'type' pick up the first superclass */
	unsigned int parent_type = az_type_get_parent_type (type);
	if (parent_type) {
		int result = az_lookup_property_default (parent_type, impl, inst, key, def_type, sub_impl, sub_inst);
		if (result >= 0) return result;
	}
	/* interfaces: the parameterized views of the query */
	for (uint16_t i = 0; i < (int) klass->n_ifaces_self; i++) {
		const AZIFEntry *ifentry = az_class_iface_self(klass, i);
		/* Skip entries whose declaration was rejected during construction */
		if (!ifentry->type) continue;
		unsigned int if_type = az_type_get_iface_entry_type (type, i);
		if (!if_type) continue;
		AZImplementation *if_impl = (impl) ? (AZImplementation *) ((char *) impl + ifentry->impl_offset) : NULL;
		void *if_inst = (inst) ? (void *) ((char *) inst + ifentry->inst_offset) : NULL;
		/* Check properties of this interface */
		int result = az_lookup_property_default (if_type, if_impl, if_inst, key, def_type, sub_impl, sub_inst);
		if (result >= 0) return result;
	}
	return AZ_NO_SUCH_PROPERTY;
}

int
az_lookup_property (unsigned int type, const AZImplementation *impl, void *inst, const AZString *key, unsigned int *def_type, const AZImplementation **sub_impl, void **sub_inst)
{
	arikkei_return_val_if_fail (impl != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (key != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (def_type != NULL, AZ_NULL_VALUE);
	type = query_type_of (type, impl, inst);
	arikkei_return_val_if_fail (type != 0, AZ_NULL_VALUE);
	const AZClass *klass = AZ_CLASS_FROM_IMPL (impl);
	/* Delegating classes answer for their content first, own members are the fallback */
	if (klass->delegate_idx) {
		const AZClassDelegate *delegate = az_delegates[klass->delegate_idx];
		if (delegate->lookup_property) {
			int result = delegate->lookup_property (type, impl, inst, key, def_type, sub_impl, sub_inst);
			if (result >= 0) return result;
		}
	}
	return az_lookup_property_default (type, impl, inst, key, def_type, sub_impl, sub_inst);
}

#define noVERBOSE

static int
az_lookup_function_default (unsigned int type, const AZImplementation *impl, void *inst, const AZString *key, const AZFunctionSignature *sig, unsigned int *def_type, const AZImplementation **sub_impl, void **sub_inst)
{
	int result;
	const AZClass *klass = az_type_get_head_class (type);
	if (!klass) return AZ_NO_SUCH_PROPERTY;
#ifdef VERBOSE
	fprintf(stderr, "Lookup function in %s: %s (", (const char *) klass->name, (const char *) key->str);
	for (unsigned int i = 0; i < sig->n_args; i++) {
		AZClass *arg_class = AZ_CLASS_FROM_TYPE(AZ_SIGNATURE_ARG_TYPE(sig, i));
		fprintf(stderr, "%s ", (arg_class) ? (const char *) arg_class->name : "NULL");
	}
	AZClass *ret_class = (sig->ret_type) ? AZ_CLASS_FROM_TYPE(sig->ret_type) : NULL;
	fprintf(stderr, ") -> %s\n", ret_class ? (const char *) ret_class->name : "NULL");
#endif
	for (uint16_t i = 0; i < klass->n_props_self; i++) {
		if (az_string_equals(key, klass->props_self[i].key) && AZ_FIELD_IS_FUNCTION(&klass->props_self[i])) {
			/* The declared signature specialized against the query */
			unsigned int spec_type = az_type_specialize (klass->props_self[i].type, type);
			/* Hidden-receiver slots match at their call shape (the receiver
			 * parameter elided) */
			if (AZ_FIELD_IS_HIDDEN_RECEIVER (&klass->props_self[i])) spec_type = az_signature_elide_receiver (spec_type);
			const AZFunctionSignature *prop_sig = az_signature_from_type (spec_type);
#ifdef VERBOSE
			fprintf(stderr, "    (");
			for (unsigned int j = 0; j < prop_sig->n_args; j++) {
				AZClass *arg_class = AZ_CLASS_FROM_TYPE(AZ_SIGNATURE_ARG_TYPE(prop_sig, j));
				fprintf(stderr, "%s ", arg_class ? (const char *) arg_class->name : "NULL");
			}
			ret_class = (prop_sig->ret_type) ? AZ_CLASS_FROM_TYPE(prop_sig->ret_type) : NULL;
			fprintf(stderr, ") -> %s", ret_class ? (const char *) ret_class->name : "NULL");
#endif
			if (prop_sig) {

				unsigned int conversion = az_function_signature_is_callable_as(prop_sig, AZ_SIGNATURE_RET_TYPE(sig), AZ_SIGNATURE_N_ARGS(sig), AZ_SIGNATURE_ARG_TYPES(sig));
				if (conversion > AZ_CONVERT_CONDITIONAL) {
#ifdef VERBOSE
					fprintf(stderr, " -\n");
#endif
					continue;
				}
			}
#ifdef VERBOSE
			fprintf(stderr, " OK\n");
#endif
			*def_type = type;
			if (sub_impl) *sub_impl = impl;
			if (sub_inst) *sub_inst = inst;
			return i;
		}
	}
#ifdef VERBOSE
	fprintf (stderr, "    (not found)\n");
#endif
	/* Superclass: the mapped parent of the query */
	unsigned int parent_type = az_type_get_parent_type (type);
	if (parent_type) {
		result = az_lookup_function_default (parent_type, impl, inst, key, sig, def_type, sub_impl, sub_inst);
		if (result >= 0) return result;
	}
	/* interfaces: the parameterized views of the query */
	for (uint16_t i = 0; i < klass->n_ifaces_self; i++) {
		const AZIFEntry *ifentry = az_class_iface_self(klass, i);
		/* Skip entries whose declaration was rejected during construction */
		if (!ifentry->type) continue;
		unsigned int if_type = az_type_get_iface_entry_type (type, i);
		if (!if_type) continue;
		AZImplementation *if_impl = (impl) ? (AZImplementation *) ((char *) impl + ifentry->impl_offset) : NULL;
		void *if_inst = (inst) ? (void *) ((char *) inst + ifentry->inst_offset) : NULL;
		/* Check properties of this interface */
		result = az_lookup_function_default (if_type, if_impl, if_inst, key, sig, def_type, sub_impl, sub_inst);
		if (result >= 0) return result;
	}
	return AZ_NO_SUCH_PROPERTY;
}

int
az_lookup_function (unsigned int type, const AZImplementation *impl, void *inst, const AZString *key, unsigned int sig_type, unsigned int *def_type, const AZImplementation **sub_impl, void **sub_inst)
{
	arikkei_return_val_if_fail (impl != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (key != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (def_type != NULL, AZ_NULL_VALUE);
	const AZFunctionSignature *sig = az_signature_from_type (sig_type);
	arikkei_return_val_if_fail (sig != NULL, AZ_NULL_VALUE);
	type = query_type_of (type, impl, inst);
	arikkei_return_val_if_fail (type != 0, AZ_NULL_VALUE);
	const AZClass *klass = AZ_CLASS_FROM_IMPL (impl);
	/* Delegating classes answer for their content first, own members are the fallback */
	if (klass->delegate_idx) {
		const AZClassDelegate *delegate = az_delegates[klass->delegate_idx];
		if (delegate->lookup_function) {
			int result = delegate->lookup_function (type, impl, inst, key, sig_type, def_type, sub_impl, sub_inst);
			if (result >= 0) return result;
		}
	}
	return az_lookup_function_default (type, impl, inst, key, sig, def_type, sub_impl, sub_inst);
}

/* Instance/type enumeration
 *
 * The default workers mirror az_lookup_property/function traversal
 * (self, then interfaces with their sub-views, then parent), so enumeration
 * and lookup always agree about locations. They never consult delegate_idx.
 */

static int
az_foreach_property_default (unsigned int type, const AZImplementation *impl, void *inst, AZPropertyForeachFunc cb, void *data)
{
	const AZClass *klass = az_type_get_head_class (type);
	if (!klass) return AZ_OK;
	for (unsigned int i = 0; i < klass->n_props_self; i++) {
		int result = cb (type, i, impl, inst, data);
		if (result) return result;
	}
	unsigned int parent_type = az_type_get_parent_type (type);
	if (parent_type) {
		int result = az_foreach_property_default (parent_type, impl, inst, cb, data);
		if (result) return result;
	}
	const AZIFEntry *ifentry = az_class_iface_self (klass, 0);
	for (uint16_t i = 0; i < klass->n_ifaces_self; i++) {
		if (ifentry->type) {
			unsigned int if_type = az_type_get_iface_entry_type (type, i);
			const AZImplementation *sub_impl = (impl) ? (const AZImplementation *) ((const char *) impl + ifentry->impl_offset) : NULL;
			void *sub_inst = (inst) ? (void *) ((char *) inst + ifentry->inst_offset) : NULL;
			int result = az_foreach_property_default (if_type, sub_impl, sub_inst, cb, data);
			if (result) return result;
		}
		ifentry += 1;
	}
	return AZ_OK;
}

/* The sub-interface tree under a direct interface: declared sub-interfaces
 * (offsets compose) and the super-interface chain (same view, offset 0) */
static int
az_foreach_iface_tree (unsigned int type, const AZImplementation *impl, void *inst, unsigned int level, AZInterfaceForeachFunc cb, void *data)
{
	const AZClass *if_class = az_type_get_head_class (type);
	if (!if_class) return AZ_OK;
	const AZIFEntry *ifentry = az_class_iface_self (if_class, 0);
	for (uint16_t i = 0; i < if_class->n_ifaces_self; i++) {
		if (ifentry->type) {
			unsigned int sub_type = az_type_get_iface_entry_type (type, i);
			const AZImplementation *sub_impl = (impl) ? (const AZImplementation *) ((const char *) impl + ifentry->impl_offset) : NULL;
			void *sub_inst = (inst) ? (void *) ((char *) inst + ifentry->inst_offset) : NULL;
			int result = cb (sub_impl, sub_inst, sub_type, level, data);
			if (result) return result;
			result = az_foreach_iface_tree (sub_type, sub_impl, sub_inst, level + 1, cb, data);
			if (result) return result;
		}
		ifentry += 1;
	}
	/* Super-interfaces are at offset 0 within the interface implementation/instance */
	unsigned int super_type = az_type_get_parent_type (type);
	AZClass *super = super_type ? az_type_get_head_class (super_type) : NULL;
	if (super && AZ_CLASS_IS_INTERFACE(super) && (super->impl.type != AZ_TYPE_INTERFACE)) {
		int result = cb (impl, inst, super_type, level, data);
		if (result) return result;
		result = az_foreach_iface_tree (super_type, impl, inst, level + 1, cb, data);
		if (result) return result;
	}
	return AZ_OK;
}

static int
az_foreach_interface_default (unsigned int type, const AZImplementation *impl, void *inst, AZInterfaceForeachFunc cb, void *data)
{
	const AZClass *klass = az_type_get_head_class (type);
	if (!klass) return AZ_OK;
	const AZIFEntry *ifentry = az_class_iface_self (klass, 0);
	for (uint16_t i = 0; i < klass->n_ifaces_self; i++) {
		if (ifentry->type) {
			unsigned int if_type = az_type_get_iface_entry_type (type, i);
			const AZImplementation *sub_impl = (impl) ? (const AZImplementation *) ((const char *) impl + ifentry->impl_offset) : NULL;
			void *sub_inst = (inst) ? (void *) ((char *) inst + ifentry->inst_offset) : NULL;
			int result = cb (sub_impl, sub_inst, if_type, 0, data);
			if (result) return result;
			result = az_foreach_iface_tree (if_type, sub_impl, sub_inst, 1, cb, data);
		if (result) return result;
		}
		ifentry += 1;
	}
	/* Parent class interfaces are direct interfaces of the instance (level 0) */
	unsigned int parent_type = az_type_get_parent_type (type);
	if (parent_type) {
		int result = az_foreach_interface_default (parent_type, impl, inst, cb, data);
		if (result) return result;
	}
	return AZ_OK;
}

int
az_foreach_property (unsigned int type, const AZImplementation *impl, void *inst, AZPropertyForeachFunc cb, void *data)
{
	arikkei_return_val_if_fail (impl != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (cb != NULL, AZ_NULL_VALUE);
	type = query_type_of (type, impl, inst);
	arikkei_return_val_if_fail (type != 0, AZ_NULL_VALUE);
	AZClass *klass = AZ_CLASS_FROM_IMPL (impl);
	/* A delegate, if present, performs the full enumeration */
	if (klass->delegate_idx) {
		const AZClassDelegate *delegate = az_delegates[klass->delegate_idx];
		if (delegate->foreach_property) return delegate->foreach_property (type, impl, inst, cb, data);
	}
	return az_foreach_property_default (type, impl, inst, cb, data);
}

int
az_foreach_interface (unsigned int type, const AZImplementation *impl, void *inst, AZInterfaceForeachFunc cb, void *data)
{
	arikkei_return_val_if_fail (impl != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (cb != NULL, AZ_NULL_VALUE);
	type = query_type_of (type, impl, inst);
	arikkei_return_val_if_fail (type != 0, AZ_NULL_VALUE);
	AZClass *klass = AZ_CLASS_FROM_IMPL (impl);
	if (klass->delegate_idx) {
		const AZClassDelegate *delegate = az_delegates[klass->delegate_idx];
		if (delegate->foreach_interface) return delegate->foreach_interface (type, impl, inst, cb, data);
	}
	return az_foreach_interface_default (type, impl, inst, cb, data);
}

