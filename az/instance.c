#define __AZ_INSTANCE_C__

/*
 * A run-time type library
 *
 * Copyright (C) 2016-2025 Lauris Kaplinski <lauris@kaplinski.com>
 * 
 * Licensed under GNU General Public License version 3 or any later version.
 */

 #include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <az/base.h>
#include <az/properties.h>
#include <az/boxed-interface.h>
#include <az/boxed-value.h>
#include <az/extend.h>
#include <az/field.h>
#include <az/function.h>
#include <az/function-value.h>
#include <az/specialized-method.h>
#include <az/hash.h>
#include <az/instance.h>
#include <az/object.h>
#include <az/private.h>
#include <az/primitives.h>
#include <az/reference.h>
#include <az/string.h>
#include <az/types.h>

 /*
 * class - the current class
 * impl - the actual implementation (same as the original class for non-interface types)
 *
 * 1. Initializes parent type
 * 2. Initializes all local interfaces
 * 3. instance_init
 */

void
az_instance_init_recursive (const AZClass *klass, const AZImplementation *impl, void *inst, unsigned int zeroed)
{
	uint32_t flags = klass->impl.flags;
	/* A default value replaces the initialization of this class and its whole ancestry */
	if (flags & AZ_FLAG_HAS_DEFAULT) {
		memcpy (inst, klass->default_value, klass->instance_size);
		return;
	}
	/* Recurse into the parent only if the parent chain has work (supersedes the fundamental-type check) */
	if (flags & AZ_FLAG_PARENT_CONSTRUCT) {
		az_instance_init_recursive (klass->parent, impl, inst, zeroed);
	}
	/* Interfaces */
	if (flags & AZ_FLAG_HAS_IFACE_CONSTRUCT) {
		const AZIFEntry *ifentry = az_class_iface_self(klass, 0);
		for (uint16_t i = 0; i < klass->n_ifaces_self; i++) {
			/* Rejected declarations (type == 0) and construct-free interfaces are skipped;
			 * the typecode CONSTRUCT bit is set for interfaces with init/finalize/zero-memory
			 * (az_type_reserve), so no class lookup is needed for the common case */
			if (AZ_TYPE_HAS_CONSTRUCT(ifentry->type)) {
				AZClass *sub_class = AZ_CLASS_FROM_TYPE(ifentry->type);
				AZImplementation *sub_impl = (AZImplementation *) ((char *) impl + ifentry->impl_offset);
				void *sub_inst = (void *) ((char *) inst + ifentry->inst_offset);
				if (!zeroed && (sub_class->impl.flags & AZ_FLAG_ZERO_MEMORY)) memset (sub_inst, 0, sub_class->instance_size);
				az_instance_init_recursive (sub_class, sub_impl, sub_inst, zeroed || (sub_class->impl.flags & AZ_FLAG_ZERO_MEMORY));
			}
			ifentry += 1;
		}
	}
	/* Instance itself */
	if (flags & AZ_FLAG_HAS_INSTANCE_INIT) klass->instance_init (impl, inst);
}

/*
 * class - the current class
 * impl - the actual implementation (same as the original class for non-interface types)
 *
 * 1. instance_finalize
 * 2. Finalizes all local interfaces
 * 3. Finalizes parent type
 */

void
az_instance_finalize_recursive (const AZClass *klass, const AZImplementation *impl, void *inst)
{
	uint32_t flags = klass->impl.flags;
	/* A default value also replaces finalization: nothing in the subtree owns resources */
	if (flags & AZ_FLAG_HAS_DEFAULT) return;
	if (flags & AZ_FLAG_HAS_INSTANCE_FINALIZE) klass->instance_finalize (impl, inst);
	if (flags & AZ_FLAG_HAS_IFACE_CONSTRUCT) {
		const AZIFEntry *ifentry = az_class_iface_self(klass, 0);
		for (uint16_t i = 0; i < klass->n_ifaces_self; i++) {
			if (AZ_TYPE_HAS_CONSTRUCT(ifentry->type)) {
				AZClass *sub_class = AZ_CLASS_FROM_TYPE(ifentry->type);
				AZImplementation *sub_impl = (AZImplementation *) ((char *) impl + ifentry->impl_offset);
				void *sub_inst = (void *) ((char *) inst + ifentry->inst_offset);
				az_instance_finalize_recursive (sub_class, sub_impl, sub_inst);
			}
			ifentry += 1;
		}
	}
	if (flags & AZ_FLAG_PARENT_FINALIZE) {
		az_instance_finalize_recursive (klass->parent, impl, inst);
	}
}

void
az_instance_init (const AZImplementation *impl, void *inst)
{
	arikkei_return_if_fail(impl != NULL);
	arikkei_return_if_fail(inst != NULL);
    AZClass *klass = AZ_CLASS_FROM_IMPL(impl);
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_if_fail (!AZ_CLASS_IS_ABSTRACT(klass));
#endif
	uint32_t flags = klass->impl.flags;
	if (flags & AZ_FLAG_ZERO_MEMORY) memset (inst, 0, klass->instance_size);
	/* References are counted from one; this is inlined here so reference base
	 * classes do not need constructors (the flag test reads an already-hot word) */
	if (AZ_CLASS_IS_REFERENCE(klass)) ((AZReference *) inst)->refcount = 1;
	if (flags & AZ_INIT_WORK_MASK) az_instance_init_recursive (klass, impl, inst, flags & AZ_FLAG_ZERO_MEMORY);
}

void
az_instance_finalize (const AZImplementation *impl, void *inst)
{
	arikkei_return_if_fail (impl != NULL);
	arikkei_return_if_fail (inst != NULL);
    AZClass *klass = AZ_CLASS_FROM_IMPL(impl);
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_if_fail (!AZ_CLASS_IS_ABSTRACT(klass));
#endif
	if (klass->impl.flags & AZ_FINALIZE_WORK_MASK) az_instance_finalize_recursive (klass, impl, inst);
}

void *
az_instance_new (unsigned int type)
{
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_val_if_fail(az_type_is_valid(type), NULL);
	arikkei_return_val_if_fail(!AZ_TYPE_IS_INTERFACE(type), NULL);
#endif
	AZClass *klass = AZ_CLASS_FROM_TYPE(type);
	arikkei_return_val_if_fail (!(klass->impl.flags & AZ_FLAG_ABSTRACT), NULL);
	arikkei_return_val_if_fail (!(klass->impl.flags & AZ_FLAG_VARIABLE_SIZE), NULL);
	arikkei_return_val_if_fail (klass->instance_size > 0, NULL);
	/* Variable-size classes need az_instance_new_sized */
	arikkei_return_val_if_fail (!(klass->impl.flags & AZ_FLAG_VARIABLE_SIZE), NULL);
	void *inst;
	const AZInstanceAllocator *allocator = (klass->allocator_idx) ? az_allocators[klass->allocator_idx] : NULL;
	if (allocator && allocator->allocate) {
		inst = allocator->allocate (klass, klass->instance_size);
	} else {
		inst = malloc(klass->instance_size);
	}
	az_instance_init (&klass->impl, inst);
	return inst;
}

void *
az_instance_new_sized (unsigned int type, unsigned int size)
{
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_val_if_fail(az_type_is_valid(type), NULL);
	arikkei_return_val_if_fail(!AZ_TYPE_IS_INTERFACE(type), NULL);
#endif
	AZClass *klass = AZ_CLASS_FROM_TYPE(type);
	arikkei_return_val_if_fail (!(klass->impl.flags & AZ_FLAG_ABSTRACT), NULL);
	arikkei_return_val_if_fail (klass->impl.flags & AZ_FLAG_VARIABLE_SIZE, NULL);
	arikkei_return_val_if_fail (size >= klass->instance_size, NULL);
	void *inst;
	const AZInstanceAllocator *allocator = (klass->allocator_idx) ? az_allocators[klass->allocator_idx] : NULL;
	if (allocator && allocator->allocate) {
		inst = allocator->allocate (klass, size);
	} else {
		inst = malloc (size);
	}
	if (!inst) return NULL;
	/* We have to initialize the full size, not just the class size */
	uint32_t flags = klass->impl.flags;
	if (flags & AZ_FLAG_ZERO_MEMORY) memset (inst, 0, size);
	az_instance_init (&klass->impl, inst);
	return inst;
}

void *
az_instance_new_array (unsigned int type, unsigned int n_elements)
{
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_val_if_fail(az_type_is_valid(type), NULL);
	arikkei_return_val_if_fail(!AZ_TYPE_IS_INTERFACE(type), NULL);
#endif
	AZClass *klass = az_type_get_class (type);
	arikkei_return_val_if_fail (!(klass->impl.flags & AZ_FLAG_ABSTRACT), NULL);
	arikkei_return_val_if_fail (klass->instance_size > 0, NULL);
	/* Arrays of variable-size instances cannot be indexed */
	arikkei_return_val_if_fail (!(klass->impl.flags & AZ_FLAG_VARIABLE_SIZE), NULL);
	void *elements;
	const AZInstanceAllocator *allocator = (klass->allocator_idx) ? az_allocators[klass->allocator_idx] : NULL;
	if (allocator && allocator->allocate_array) {
		elements = allocator->allocate_array (klass, n_elements);
	} else {
		elements = malloc(n_elements * AZ_CLASS_ELEMENT_SIZE(klass));
	}
	for (unsigned int i = 0; i < n_elements; i++) {
		az_instance_init (&klass->impl, (char *) elements + i * AZ_CLASS_ELEMENT_SIZE(klass));
	}
	return elements;
}

void
az_instance_delete (unsigned int type, void *instance)
{
	arikkei_return_if_fail(instance != NULL);
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_if_fail(az_type_is_valid(type));
	arikkei_return_if_fail(!AZ_TYPE_IS_INTERFACE(type));
#endif
	AZClass *klass = az_type_get_class (type);
	az_instance_finalize (&klass->impl, instance);
	az_instance_free_with_class (klass, instance);
}

void
az_instance_free_with_class (AZClass *klass, void *instance)
{
	arikkei_return_if_fail(klass != NULL);
	arikkei_return_if_fail(instance != NULL);
	const AZInstanceAllocator *allocator = (klass->allocator_idx) ? az_allocators[klass->allocator_idx] : NULL;
	if (allocator && allocator->free) {
		allocator->free (klass, instance);
	} else {
		free (instance);
	}
}

void
az_instance_free (unsigned int type, void *instance)
{
	arikkei_return_if_fail(instance != NULL);
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_if_fail(az_type_is_valid(type));
	arikkei_return_if_fail(!AZ_TYPE_IS_INTERFACE(type));
#endif
	az_instance_free_with_class (az_type_get_class (type), instance);
}

void
az_instance_delete_array (unsigned int type, void *elements, unsigned int nelements)
{
	arikkei_return_if_fail(elements != NULL);
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_if_fail(az_type_is_valid(type));
	arikkei_return_if_fail(!AZ_TYPE_IS_INTERFACE(type));
#endif
	AZClass *klass = az_type_get_class (type);
	arikkei_return_if_fail (!(klass->impl.flags & AZ_FLAG_VARIABLE_SIZE));
	for (unsigned int i = 0; i < nelements; i++) {
		void *instance = (char *) elements + i * AZ_CLASS_ELEMENT_SIZE(klass);
		az_instance_finalize (&klass->impl, instance);
	}
	const AZInstanceAllocator *allocator = (klass->allocator_idx) ? az_allocators[klass->allocator_idx] : NULL;
	if (allocator && allocator->free_array) {
		allocator->free_array (klass, elements, nelements);
	} else {
		free (elements);
	}
}

unsigned int
az_instance_is_a(const AZImplementation *impl, const void *inst, unsigned int type)
{
	/* Untyped null has no type */
	if (!impl) return 0;
	/* Boxed values are not part of the contract - the caller unboxes first
	 * (R2, docs/boxed-api-rules.md). Boxed interfaces are forwarded to the
	 * presented view (the box is the only lifecycle-safe handle). */
	if ((impl == &AZBoxedInterfaceKlass.klass.impl) && inst) {
		const AZBoxedInterface *boxed = (const AZBoxedInterface *) inst;
		impl = boxed->impl;
		inst = boxed->inst;
	}
	/* Typed nulls answer for the type itself (a null box does not dig) */
	if (az_type_is_a (AZ_IMPL_TYPE (impl), type)) return 1;
	/* A signature target may also be matched by the instance's inherent
	 * signature - the instantiation naming of the same instance. This is
	 * additional to the nominal check, never a replacement: for function
	 * values the inherent signature is call provenance, not the nominal type.
	 * For plain targets this adds nothing (a signature head is its nominal
	 * type). */
	if (AZ_TYPE_IS_SIGNATURE (type) && inst) {
		unsigned int sig = az_instance_get_signature (impl, inst);
		if (sig && az_type_is_a (sig, type)) return 1;
	}
	return 0;
}

unsigned int
az_instance_implements(const AZImplementation *impl, const void *inst, unsigned int type)
{
	/* Untyped null has no type */
	if (!impl) return 0;
	/* Same box rule as az_instance_is_a (R2) */
	if ((impl == &AZBoxedInterfaceKlass.klass.impl) && inst) {
		const AZBoxedInterface *boxed = (const AZBoxedInterface *) inst;
		impl = boxed->impl;
		inst = boxed->inst;
	}
	/* Typed nulls answer for the type itself (a null box does not dig) */
	if (az_type_implements (AZ_IMPL_TYPE (impl), type)) return 1;
	/* Same inherent-signature rule as az_instance_is_a */
	if (AZ_TYPE_IS_SIGNATURE (type) && inst) {
		unsigned int sig = az_instance_get_signature (impl, inst);
		if (sig && az_type_implements (sig, type)) return 1;
	}
	return 0;
}

unsigned int
az_instance_is_identical (const AZImplementation *lhs_impl, const void *lhs, const AZImplementation *rhs_impl, const void *rhs)
{
	/* Nulls: (NULL, *) is the untyped null (the instance is not checked),
	 * (impl, NULL) is a typed null. Untyped nulls are identical to each other
	 * and to nothing else; typed nulls are identical iff the implementations
	 * match. A typed null of boxed interface type presents no view - it is
	 * only identical to another one. */
	if (!lhs_impl && !rhs_impl) return 1;
	if (!lhs_impl || !rhs_impl) return 0;
	/* Dig into boxed interfaces: a box presents (view impl, container) */
	const AZBoxedInterface *l_box = (lhs_impl == (const AZImplementation *) &AZBoxedInterfaceKlass) ? (const AZBoxedInterface *) lhs : NULL;
	const AZBoxedInterface *r_box = (rhs_impl == (const AZImplementation *) &AZBoxedInterfaceKlass) ? (const AZBoxedInterface *) rhs : NULL;
	const AZImplementation *l_view = l_box ? l_box->impl : lhs_impl;
	const AZImplementation *r_view = r_box ? r_box->impl : rhs_impl;
	const void *l_inst = l_box ? l_box->inst : lhs;
	const void *r_inst = r_box ? r_box->inst : rhs;
	/* The presented views have to match */
	if (l_view != r_view) return 0;
	/* Typed nulls: identical iff both are null */
	if (!l_inst || !r_inst) return l_inst == r_inst;
	/* Boxed value containers: the container content is the identity (the same
	 * iface impl and value impl plus equal data); empty containers have no
	 * content and collapse to the implementations. A naked presentation is a
	 * different identity class and is never identical to a box (the documented
	 * deviation from boxing transparency) */
	const AZImplementation *cont_impl = l_box ? l_box->val_impl : (r_box ? r_box->val_impl : NULL);
	if (cont_impl && AZ_TYPE_IS_VALUE(AZ_IMPL_TYPE(cont_impl))) {
		if (!l_box || !r_box) return 0;
		if (l_box->val_impl != r_box->val_impl) return 0;
		AZClass *klass = AZ_CLASS_FROM_IMPL(cont_impl);
		if (!klass->instance_size) return 1;
		return !memcmp (&l_box->val, &r_box->val, klass->instance_size);
	}
	/* Value views: values are their data */
	if (l_view && AZ_TYPE_IS_VALUE(AZ_IMPL_TYPE(l_view))) {
		AZClass *klass = AZ_CLASS_FROM_IMPL(l_view);
		if (klass->instance_size) return !memcmp (l_inst, r_inst, klass->instance_size);
		return 1;
	}
	/* Interface and reference views (and empty value containers): identity is
	 * the presented pointer - interfaces are identical only inside the same
	 * container (the naked iface is just the iface part of the same box) */
	return l_inst == r_inst;
}

uint64_t
az_instance_hash (const AZImplementation *impl, const void *inst, uint64_t seed)
{
	/* All nulls - untyped (NULL, *) and typed (impl, NULL) - hash as one
	 * class: az_instance_is_equal treats them all as equal */
	if (!impl || !inst) return az_hash_u64 (0, seed);
	/* Primitives hash by value (5 == 5.0 == 5+0i); the result is also a valid
	 * identity hash - identical primitives are value-equal (or both NaN, which
	 * fold together), non-identical ones may collide */
	if (AZ_TYPE_IS_PRIMITIVE (AZ_IMPL_TYPE (impl))) return az_primitive_hash (impl, inst, seed);
	/* A class ::hash overrides the default identity/content hash */
	AZClass *klass = AZ_CLASS_FROM_IMPL (impl);
	if (klass->hash) return klass->hash (impl, inst, seed);
	/* Identity default, exactly parallel to az_instance_is_identical */
	/* Dig into boxed interfaces: a box presents (view impl, container) */
	const AZBoxedInterface *box = (impl == (const AZImplementation *) &AZBoxedInterfaceKlass) ? (const AZBoxedInterface *) inst : NULL;
	const AZImplementation *view = box ? box->impl : impl;
	const void *vinst = box ? box->inst : inst;
	/* A box with no presented instance is a typed null */
	if (!vinst) return az_hash_u64 (0, seed);
	uint64_t h = az_hash_u64 ((uintptr_t) view, seed);
	/* Boxed value container: the container content is the identity (the same
	 * iface impl and value impl plus equal data); empty containers have no
	 * content and collapse to the implementations */
	if (box && box->val_impl && AZ_TYPE_IS_VALUE(AZ_IMPL_TYPE(box->val_impl))) {
		AZClass *vklass = AZ_CLASS_FROM_IMPL(box->val_impl);
		h = az_hash_u64 ((uintptr_t) box->val_impl, h);
		if (!vklass->instance_size) return h;
		return az_hash_bytes (&box->val, vklass->instance_size, h);
	}
	/* Value views: values are their data */
	if (view && AZ_TYPE_IS_VALUE(AZ_IMPL_TYPE(view))) {
		AZClass *vklass = AZ_CLASS_FROM_IMPL(view);
		if (!vklass->instance_size) return h;
		return az_hash_bytes (vinst, vklass->instance_size, h);
	}
	/* Interface and reference views: identity is the presented pointer */
	return az_hash_u64 ((uintptr_t) vinst, h);
}

unsigned int
az_instance_is_equal (const AZImplementation *lhs_impl, const void *lhs, const AZImplementation *rhs_impl, const void *rhs, unsigned int flags)
{
	/* All nulls are equal (untyped and typed); a null equals no real value */
	if (!lhs_impl || !lhs) return (!rhs_impl || !rhs);
	if (!rhs_impl || !rhs) return 0;
	/* Primitives compare by value across types (5 == 5.0 == 5+0i) */
	if (AZ_TYPE_IS_PRIMITIVE (AZ_IMPL_TYPE (lhs_impl)) && AZ_TYPE_IS_PRIMITIVE (AZ_IMPL_TYPE (rhs_impl))) {
		return az_primitive_is_equal (AZ_IMPL_TYPE (lhs_impl), lhs, AZ_IMPL_TYPE (rhs_impl), rhs, flags);
	}
	/* Mixed primitive/non-primitive pairs and non-primitive pairs: the
	 * non-primitive side leads - primitives have no class rule of their own,
	 * so a BigInt-like class is consulted regardless of operand order (a class
	 * that establishes equality with primitives must also hash like the
	 * equivalent primitive) */
	const AZImplementation *lead_impl = AZ_TYPE_IS_PRIMITIVE (AZ_IMPL_TYPE (lhs_impl)) ? rhs_impl : lhs_impl;
	const void *lead_inst = AZ_TYPE_IS_PRIMITIVE (AZ_IMPL_TYPE (lhs_impl)) ? rhs : lhs;
	const AZImplementation *other_impl = (lead_impl == lhs_impl) ? rhs_impl : lhs_impl;
	const void *other_inst = (lead_impl == lhs_impl) ? rhs : lhs;
	AZClass *klass = AZ_CLASS_FROM_IMPL (lead_impl);
	if (klass->equals) return klass->equals (lead_impl, lead_inst, other_impl, other_inst, flags);
	/* Identity fallback: the same rules as az_instance_is_identical, so boxed
	 * and naked views are never equal (value containers have no unary naked
	 * identity), reference views compare the presented pointer and value views
	 * their data */
	return az_instance_is_identical (lhs_impl, lhs, rhs_impl, rhs);
}

int
az_instance_compare (const AZImplementation *lhs_impl, const void *lhs, const AZImplementation *rhs_impl, const void *rhs)
{
	/* Nulls are not orderable */
	if (!lhs_impl || !lhs || !rhs_impl || !rhs) return AZ_NON_COMPARABLE;
	/* Only the real-valued arithmetic types (int8 through double) are
	 * orderable - boolean, pointer and complex are excluded, matching the
	 * az_primitive_compare contract */
	unsigned int ltype = AZ_IMPL_TYPE (lhs_impl);
	unsigned int rtype = AZ_IMPL_TYPE (rhs_impl);
	if ((AZ_TYPE_INDEX (ltype) < AZ_TYPE_IDX_INT8) || (AZ_TYPE_INDEX (ltype) > AZ_TYPE_IDX_DOUBLE)) return AZ_NON_COMPARABLE;
	if ((AZ_TYPE_INDEX (rtype) < AZ_TYPE_IDX_INT8) || (AZ_TYPE_INDEX (rtype) > AZ_TYPE_IDX_DOUBLE)) return AZ_NON_COMPARABLE;
	return az_primitive_compare (ltype, lhs, rtype, rhs);
}

int64_t
az_instance_serialize (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen)
{
	arikkei_return_val_if_fail (impl != NULL, 0);
	arikkei_return_val_if_fail (inst != NULL, 0);
	AZClass *klass = AZ_CLASS_FROM_IMPL(impl);
	return (klass->serialize) ? klass->serialize (impl, inst, d, dlen) : 0;
}

int64_t
az_instance_to_string (const AZImplementation* impl, void *inst, uint8_t *d, uint64_t dlen)
{
	if (!impl || !inst) {
		return az_null_to_string(impl, inst, d, dlen);
	}
	AZClass* klass = AZ_CLASS_FROM_IMPL(impl);
	return klass->to_string (impl, inst, d, dlen);
}

uint8_t *
az_instance_to_string_new (const AZImplementation *impl, void *inst)
{
	uint8_t buf[256];
	unsigned int len = az_instance_to_string (impl, inst, buf, sizeof (buf));
	uint8_t *str = (uint8_t *) malloc (len + 1);
	if (len < sizeof (buf)) {
		/* The representation fitted the local buffer and is terminated */
		memcpy (str, buf, len + 1);
	} else {
		az_instance_to_string (impl, inst, str, len + 1);
	}
	return str;
}

/* Resolve the interface view along the type's parameterized chain: the type
 * itself, then its mapped interface views (self entries with iface_maps
 * applied), then the mapped parent. Mirrors the lookup walk so lookup and
 * interface resolution always agree about locations and parameterizations. */
static const AZImplementation *
instance_get_interface_recursive (unsigned int type, const AZImplementation *impl, void *inst, unsigned int if_type, void **if_inst)
{
	if (az_type_is_a (type, if_type)) {
		if (if_inst) *if_inst = inst;
		return impl;
	}
	const AZClass *klass = az_type_get_head_class (type);
	if (!klass) return NULL;
	for (uint16_t i = 0; i < klass->n_ifaces_self; i++) {
		const AZIFEntry *ifentry = az_class_iface_self (klass, i);
		/* Skip entries whose declaration was rejected during construction */
		if (!ifentry->type) continue;
		unsigned int view_type = az_type_get_iface_entry_type (type, i);
		if (view_type && az_type_is_a (view_type, if_type)) {
			AZImplementation *sub_impl = (AZImplementation *) ((char *) impl + ifentry->impl_offset);
			if (if_inst) *if_inst = (inst) ? (char *) inst + ifentry->inst_offset : NULL;
			return sub_impl;
		}
	}
	unsigned int parent_type = az_type_get_parent_type (type);
	if (parent_type) return instance_get_interface_recursive (parent_type, impl, inst, if_type, if_inst);
	return NULL;
}

const AZImplementation *
az_instance_get_interface (const AZImplementation *impl, void *inst, unsigned int if_type, void **if_inst)
{
	arikkei_return_val_if_fail (impl != NULL, NULL);
		AZClass *klass = AZ_CLASS_FROM_IMPL(impl);
	/* Delegating classes (boxed values/interfaces, references) answer for their content first */
	if (klass->delegate_idx) {
		const AZClassDelegate *delegate = az_delegates[klass->delegate_idx];
		if (delegate->get_interface) {
			const AZImplementation *result = delegate->get_interface (klass, impl, inst, if_type, if_inst);
			if (result) return result;
		}
	}
	/* Plain matching first: the class shape answers every unparameterized
	 * request without consulting instance virtuals (the function family's
	 * signature hook resolves through this function) */
	const AZImplementation *result = instance_get_interface_recursive (AZ_IMPL_TYPE (impl), impl, inst, if_type, if_inst);
	if (result) return result;
	/* Parameterized views: the instance as parameterized */
	unsigned int type = (inst) ? az_instance_get_signature (impl, inst) : 0;
	if (!type || (type == AZ_IMPL_TYPE (impl))) return NULL;
	result = instance_get_interface_recursive (type, impl, inst, if_type, if_inst);
	if (!result && if_inst) *if_inst = NULL;
	return result;
}

const AZImplementation *
az_value_get_interface (const AZImplementation *impl, const AZValue *val, unsigned int if_type, void **if_inst)
{
	const AZImplementation *content_impl;
	void *content_inst = az_value_get_inst (impl, val, &content_impl);
	return az_instance_get_interface (content_impl, content_inst, if_type, if_inst);
}

const AZImplementation *
az_value_get_interface_autobox (const AZImplementation *impl, const AZValue *val, unsigned int if_type, AZValue *dst)
{
	const AZImplementation *content_impl;
	void *content_inst = az_value_get_inst (impl, val, &content_impl);
	return az_instance_get_interface_autobox (content_impl, content_inst, if_type, dst);
}

int
az_get_property_by_key (unsigned int type, const AZImplementation *impl, void *inst, const uint8_t *key, const AZImplementation **dst_impl, AZValue *dst_val, unsigned int dst_size)
{
	arikkei_return_val_if_fail (impl != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (key != NULL, AZ_NULL_VALUE);
	AZString *str = az_string_new(key);
	AZPropertyDef def;
	int idx = az_lookup_property (type, impl, inst, str, &def);
	az_string_unref(str);
	if (idx < 0) return idx;
	return az_get_property_by_id (type, &def, idx, dst_impl, dst_val, dst_size);
}

int
az_get_function_by_key (unsigned int type, const AZImplementation *impl, void *inst, const uint8_t *key, unsigned int sig_type, const AZImplementation **dst_impl, AZValue *dst_val, unsigned int dst_size)
{
	arikkei_return_val_if_fail (impl != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (key != NULL, AZ_NULL_VALUE);
	AZString *str = az_string_new(key);
	AZPropertyDef def;
	int idx = az_lookup_function (type, impl, inst, str, sig_type, &def);
	az_string_unref(str);
	if (idx < 0) return idx;
	/* The property fetch presents function values as callables (hidden-receiver
	 * slots as bound adapters, generic templates with specialized signatures).
	 * The hidden receiver is the query typecode. */
	unsigned int query = type;
	if (!query && impl) {
		query = az_instance_get_signature (impl, inst);
		if (!query) query = AZ_IMPL_TYPE (impl);
	}
	return az_get_property_by_id (query, &def, idx, dst_impl, dst_val, dst_size);
}

int
az_set_property_by_key (unsigned int type, const AZImplementation *impl, void *inst, const uint8_t *key, const AZImplementation *prop_impl, void *prop_inst)
{
	arikkei_return_val_if_fail (impl != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail (key != NULL, AZ_NULL_VALUE);
	AZString *str = az_string_new(key);
	AZPropertyDef def;
	int idx = az_lookup_property (type, impl, inst, str, &def);
	az_string_unref(str);
	if (idx < 0) return idx;
	return az_set_property_by_id (&def, idx, prop_impl, prop_inst);
}

/*
 * Read the containing integer of a masked (bit-field) property.
 * The containing type (and thus the width read at the field offset) is determined
 * by field->value_type_idx, the value is shifted right, then masked to mask_width bits.
 */
static uint64_t
az_field_masked_read (const AZField *prop, const AZValue *src)
{
	uint64_t v;
	switch (prop->value_type_idx) {
		case AZ_TYPE_IDX_UINT8:
			v = src->uint8_v;
			break;
		case AZ_TYPE_IDX_UINT16:
			v = src->uint16_v;
			break;
		case AZ_TYPE_IDX_UINT64:
			v = src->uint64_v;
			break;
		default:
			/* Legacy masked fields (value_type unset) are stored in uint32 */
			v = src->uint32_v;
			break;
	}
	if (prop->mask_width >= 64) return v >> prop->shift;
	return (v >> prop->shift) & ((1ULL << prop->mask_width) - 1);
}

/*
 * Write a masked (bit-field) property into its containing integer.
 * Only the bits covered by the mask are modified, the value is masked to
 * mask_width bits and shifted left; the result is merged into the containing
 * value whose width is determined by field->value_type_idx.
 */
static void
az_field_masked_write (const AZField *prop, AZValue *dst, uint64_t v)
{
	uint64_t mask = (prop->mask_width >= 64) ? ~0ULL : ((1ULL << prop->mask_width) - 1);
	uint64_t cmask = mask << prop->shift;
	uint64_t shifted = (v & mask) << prop->shift;
	switch (prop->value_type_idx) {
		case AZ_TYPE_IDX_UINT8:
			dst->uint8_v = (uint8_t) ((dst->uint8_v & ~(uint8_t) cmask) | shifted);
			break;
		case AZ_TYPE_IDX_UINT16:
			dst->uint16_v = (uint16_t) ((dst->uint16_v & ~(uint16_t) cmask) | shifted);
			break;
		case AZ_TYPE_IDX_UINT64:
			dst->uint64_v = (dst->uint64_v & ~cmask) | shifted;
			break;
		default:
			/* Legacy masked fields (value_type unset) are stored in uint32 */
			dst->uint32_v = (uint32_t) ((dst->uint32_v & ~(uint32_t) cmask) | shifted);
			break;
	}
}

int
az_set_property_by_id (const AZPropertyDef *def, unsigned int id, const AZImplementation *prop_impl, void *prop_inst)
{
	arikkei_return_val_if_fail(def != NULL && def->def_type != 0, AZ_NULL_VALUE);
	const AZClass *def_klass = az_type_get_head_class (def->def_type);
	arikkei_return_val_if_fail(def_klass != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail(def->sub_impl != NULL, AZ_NULL_VALUE);
	const AZImplementation *impl = def->sub_impl;
	void *inst = def->sub_inst;
	/* The class is derived from the implementation; only a real interface implementation
	 * provides implementation storage (see the header documentation) */
	AZClass *klass = AZ_CLASS_FROM_IMPL (impl);
	const AZImplementation *impl_anchor = AZ_IMPL_IS_CLASS (impl) ? NULL : impl;
	const AZField *prop = &def_klass->props_self[id];
	arikkei_return_val_if_fail(!AZ_FIELD_IS_FINAL(prop), AZ_VALUE_IS_FINAL);
	arikkei_return_val_if_fail(AZ_FIELD_WRITE(prop) != AZ_FIELD_WRITE_NONE, AZ_VALUE_NOT_WRITABLE);
	/* The declared type specialized against the query - the store check
	 * runs against the instantiated type */
	unsigned int spec_type = az_type_specialize (prop->type, def->def_type);

	if (AZ_TYPE_IS_INTERFACE(spec_type)) {
		/* A function declaration is matched at its head (the function
		 * interface) here; the declared signature is the assignability
		 * check below */
		unsigned int chk_type = AZ_FIELD_IS_FUNCTION (prop) ? az_type_get_head_type (spec_type) : spec_type;
		arikkei_return_val_if_fail (!prop_impl || az_instance_implements(prop_impl, prop_inst, chk_type), AZ_INVALID_VALUE);
		if (AZ_FIELD_IS_FUNCTION(prop) && prop_impl) {
			AZFunctionInstance *func_inst;
			const AZFunctionImplementation *func_impl = (const AZFunctionImplementation *) az_instance_get_interface (prop_impl, prop_inst, AZ_TYPE_FUNCTION, (void **) &func_inst);
			const AZFunctionSignature *sig = az_function_get_signature (func_impl, func_inst);
			if (!sig) {
				sig = az_function_get_signature (func_impl, func_inst);
			}
			const AZFunctionSignature *prop_sig = az_signature_from_type (spec_type);
			if (prop_sig && !az_function_signature_is_assignable_to (sig, prop_sig, 1)) {
				fprintf (stderr, "Incompatible signatures:\n");
				uint8_t *str = az_instance_to_string_new(AZ_IMPL_FROM_TYPE(AZ_TYPE_FUNCTION_SIGNATURE), (void *) prop_sig);
				fprintf(stderr, "Property: %s\n", str);
				free (str);
				str = az_instance_to_string_new(AZ_IMPL_FROM_TYPE(AZ_TYPE_FUNCTION_SIGNATURE), (void *) sig);
				fprintf(stderr, "Instance: %s\n", str);
				free (str);
			}
			arikkei_return_val_if_fail (!prop_sig || az_function_signature_is_assignable_to (sig, prop_sig, 1), AZ_INVALID_VALUE);
		}
	} else {
		arikkei_return_val_if_fail (!prop_impl || az_instance_is_a(prop_impl, prop_inst, spec_type), AZ_INVALID_VALUE);
	}

	if (AZ_FIELD_WRITE(prop) == AZ_FIELD_WRITE_VALUE) {
		AZValue *val;
		if (AZ_FIELD_SPEC(prop) == AZ_FIELD_INSTANCE) {
			val = (AZValue *) ((char *) inst + prop->offset);
		} else if (AZ_FIELD_SPEC(prop) == AZ_FIELD_IMPLEMENTATION) {
			arikkei_return_val_if_fail(impl_anchor != NULL, AZ_NULL_VALUE);
			val = (AZValue *) ((char *) impl_anchor + prop->offset);
		} else {
			val = (AZValue *) ((char *) klass + prop->offset);
		}
		if (prop->mask_width) {
			if (prop->type == AZ_TYPE_BOOLEAN) {
				uint64_t v = (prop_inst && ((AZValue *) prop_inst)->boolean_v) ? 1 : 0;
				az_field_masked_write (prop, val, v ^ prop->bits);
			} else if (AZ_TYPE_IS_UNSIGNED(prop->type)) {
				uint64_t v = 0;
				if (prop_inst) {
					switch (prop->type) {
						case AZ_TYPE_UINT8:
							v = ((AZValue *) prop_inst)->uint8_v;
							break;
						case AZ_TYPE_UINT16:
							v = ((AZValue *) prop_inst)->uint16_v;
							break;
						case AZ_TYPE_UINT32:
							v = ((AZValue *) prop_inst)->uint32_v;
							break;
						default:
							v = ((AZValue *) prop_inst)->uint64_v;
							break;
					}
				}
				az_field_masked_write (prop, val, v);
			} else {
				return AZ_INTERNAL_INCONSISTENCY;
			}
		} else {
			az_value_set_raw (prop_impl, val, prop_inst);
		}
	} else if (AZ_FIELD_WRITE(prop) == AZ_FIELD_WRITE_PACKED) {
		AZPackedValue *val;
		if (AZ_FIELD_SPEC(prop) == AZ_FIELD_INSTANCE) {
			val = (AZPackedValue *) ((char *) inst + prop->offset);
		} else if (AZ_FIELD_SPEC(prop) == AZ_FIELD_IMPLEMENTATION) {
			arikkei_return_val_if_fail(impl_anchor != NULL, AZ_NULL_VALUE);
			val = (AZPackedValue *) ((char *) impl_anchor + prop->offset);
		} else {
			val = (AZPackedValue *) ((char *) klass + prop->offset);
		}
		return az_packed_value_set (val, prop_impl, prop_inst);
	} else if (AZ_FIELD_WRITE(prop) == AZ_FIELD_WRITE_METHOD) {
		return def_klass->set_property (impl, inst, id, prop_impl, prop_inst);
	}
	return AZ_OK;
}

int
az_get_property_by_id (unsigned int query_type, const AZPropertyDef *def, unsigned int id, const AZImplementation **prop_impl, AZValue *prop_val, unsigned int val_size)
{
	arikkei_return_val_if_fail(def != NULL && def->def_type != 0, AZ_NULL_VALUE);
	const AZClass *def_klass = az_type_get_head_class (def->def_type);
	arikkei_return_val_if_fail(def_klass != NULL, AZ_NULL_VALUE);
	arikkei_return_val_if_fail(def->sub_impl != NULL, AZ_NULL_VALUE);
	const AZImplementation *impl = def->sub_impl;
	void *inst = def->sub_inst;
	/* The class is derived from the implementation; only a real interface implementation
	 * provides implementation storage (see the header documentation) */
	AZClass *klass = AZ_CLASS_FROM_IMPL (impl);
	const AZImplementation *impl_anchor = AZ_IMPL_IS_CLASS (impl) ? NULL : impl;
	arikkei_return_val_if_fail(prop_impl != NULL, AZ_NULL_DESTINATION);
	arikkei_return_val_if_fail(prop_val != NULL, AZ_NULL_DESTINATION);
	arikkei_return_val_if_fail(id < def_klass->n_props_self, AZ_NO_SUCH_PROPERTY);
	const AZField *prop = &def_klass->props_self[id];
	arikkei_return_val_if_fail(AZ_FIELD_READ(prop) != AZ_FIELD_READ_NONE, AZ_VALUE_NOT_READABLE);

	switch(AZ_FIELD_READ(prop)) {
		case AZ_FIELD_READ_VALUE: {
			/* Bare value inside instance/implementation/class */
			AZValue *src;
			if (AZ_FIELD_SPEC(prop) == AZ_FIELD_INSTANCE) {
				arikkei_return_val_if_fail(inst != NULL, AZ_NULL_VALUE);
				src = (AZValue *) ((char *) inst + prop->offset);
			} else if (AZ_FIELD_SPEC(prop) == AZ_FIELD_IMPLEMENTATION) {
				arikkei_return_val_if_fail(impl_anchor != NULL, AZ_NULL_VALUE);
				src = (AZValue *) ((char *) impl_anchor + prop->offset);
			} else {
				src = (AZValue *) ((char *) klass + prop->offset);
			}
			if (prop->mask_width) {
				if (prop->type == AZ_TYPE_BOOLEAN) {
					uint64_t v = az_field_masked_read (prop, src) ^ prop->bits;
					*prop_impl = &AZBooleanKlass.impl;
					prop_val->boolean_v = (v != 0);
					return AZ_OK;
				} else if (AZ_TYPE_IS_UNSIGNED(prop->type)) {
					uint64_t v = az_field_masked_read (prop, src);
					AZClass *prop_class = AZ_CLASS_FROM_TYPE(prop->type);
					*prop_impl = &prop_class->impl;
					switch (prop->type) {
						case AZ_TYPE_UINT8:
							prop_val->uint8_v = (uint8_t) v;
							break;
						case AZ_TYPE_UINT16:
							prop_val->uint16_v = (uint16_t) v;
							break;
						case AZ_TYPE_UINT32:
							prop_val->uint32_v = (uint32_t) v;
							break;
						case AZ_TYPE_UINT64:
							prop_val->uint64_v = v;
							break;
						default:
							return AZ_INTERNAL_INCONSISTENCY;
					}
					return AZ_OK;
				} else {
					return AZ_INTERNAL_INCONSISTENCY;
				}
			}
			if (AZ_TYPE_IS_OBJECT(prop->type)) {
				az_value_set_object (prop_impl, prop_val, (AZObject *) src->reference);
			} else {
				AZClass *prop_class = AZ_CLASS_FROM_TYPE(prop->type);
				arikkei_return_val_if_fail (AZ_CLASS_IS_FINAL(prop_class), AZ_INTERNAL_INCONSISTENCY);
				az_value_copy (&prop_class->impl, prop_impl, prop_val, val_size, src);
			}
			return AZ_OK;
		}
		case AZ_FIELD_READ_INSTANCE: {
			/* Embedded instance inside instance/implementation/class */
			AZValue *src;
			if (AZ_FIELD_SPEC(prop) == AZ_FIELD_INSTANCE) {
				arikkei_return_val_if_fail(inst != NULL, AZ_NULL_VALUE);
				src = (AZValue *) ((char *) inst + prop->offset);
			} else if (AZ_FIELD_SPEC(prop) == AZ_FIELD_IMPLEMENTATION) {
				arikkei_return_val_if_fail(impl_anchor != NULL, AZ_NULL_VALUE);
				src = (AZValue *) ((char *) impl_anchor + prop->offset);
			} else {
				src = (AZValue *) ((char *) klass + prop->offset);
			}
			AZClass *prop_class = AZ_CLASS_FROM_TYPE(prop->type);
			arikkei_return_val_if_fail (AZ_CLASS_IS_FINAL(prop_class), AZ_INTERNAL_INCONSISTENCY);
			az_value_set (&prop_class->impl, prop_impl, prop_val, val_size, src);
			return AZ_OK;
		}
		case AZ_FIELD_READ_PACKED: {
			/* Packed value inside instance */
			AZPackedValue *src;
			if (AZ_FIELD_SPEC(prop) == AZ_FIELD_INSTANCE) {
				arikkei_return_val_if_fail(inst != NULL, AZ_NULL_VALUE);
				src = (AZPackedValue *) ((char *) inst + prop->offset);
			} else if (AZ_FIELD_SPEC(prop) == AZ_FIELD_IMPLEMENTATION) {
				arikkei_return_val_if_fail(impl_anchor != NULL, AZ_NULL_VALUE);
				src = (AZPackedValue *) ((char *) impl_anchor + prop->offset);
			} else {
				src = (AZPackedValue *) ((char *) klass + prop->offset);
			}
			az_value_copy (src->impl, prop_impl, prop_val, val_size, &src->v);
			return AZ_OK;
		}
		case AZ_FIELD_READ_STORED_STATIC: {
			/* Packed value inside field definition */
			if (!prop->value.impl) {
				*prop_impl = NULL;
				return AZ_OK;
			}
			if (AZ_FIELD_IS_FUNCTION (prop) && AZ_FIELD_IS_HIDDEN_RECEIVER (prop)) {
				/* Bind the receiver into the slot (AZSpecializedMethod): the
				 * value presents the call shape and prepends the receiver at
				 * invoke. The hidden receiver is the query typecode (the
				 * defining type parameterizes the presented signature). */
				if (val_size < sizeof (AZSpecializedMethod)) return AZ_INSUFFICIENT_SPACE;
				az_specialized_method_setup ((AZSpecializedMethod *) prop_val, prop, def->def_type, query_type ? query_type : def->def_type);
				*prop_impl = AZ_IMPL_FROM_TYPE (az_specialized_method_get_type ());
				return AZ_OK;
			}
			az_value_copy (prop->value.impl, prop_impl, prop_val, val_size, &prop->value.v);
			/* A method slot declared as a generic template presents its
			 * signature specialized against the fetch query (the stored
			 * value keeps the template; all function-family values carry
			 * the signature as their first member) */
			if (AZ_FIELD_IS_FUNCTION (prop) && az_type_is_generic (prop->type)) {
				unsigned int spec_type = az_type_specialize (prop->type, def->def_type);
				((AZFunctionValue *) prop_val)->signature = az_signature_from_type (spec_type);
			}
			return AZ_OK;
		}
		case AZ_FIELD_READ_METHOD:
			*prop_impl = def_klass->get_property (impl, inst, id, prop_val, val_size);
			return (*prop_impl) ? AZ_OK : AZ_INTERNAL_INCONSISTENCY;
		default:
			/* Not readable, should be handled before */
			break;
	}
	return AZ_INTERNAL_INCONSISTENCY;
}

uint32_t
az_instance_get_signature (const AZImplementation *impl, const void *inst)
{
	if (!impl || !inst) return 0;
	/* Same box rule as az_instance_is_a (R2) */
	if ((impl == &AZBoxedInterfaceKlass.klass.impl) && inst) {
		const AZBoxedInterface *boxed = (const AZBoxedInterface *) inst;
		impl = boxed->impl;
		inst = boxed->inst;
	}
	const AZClass *klass = AZ_CLASS_FROM_IMPL (impl);
	const AZClassGenerics *generics = az_class_generics (klass);
	if (generics && generics->get_signature) {
		uint32_t sig = generics->get_signature (impl, inst);
		/* Hooks answer instantiated signatures only - a template here is a leak */
		arikkei_return_val_if_fail (!az_type_is_generic (sig), 0);
		return sig;
	}
	return 0;
}
