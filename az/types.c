#define __AZ_TYPES_C__

/*
 * A run-time type library
 *
 * Copyright (C) 2016-2025 Lauris Kaplinski <lauris@kaplinski.com>
 * 
 * Licensed under GNU General Public License version 3 or any later version.
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include <arikkei/arikkei-utils.h>

#include <az/base.h>
#include <az/class.h>
#include <az/extend.h>
#include <az/interface.h>
#include <az/primitives.h>
#include <az/private.h>
#include <az/signature.h>
#include <az/boxed-interface.h>
#include <az/packed-value.h>
#include <az/field.h>

#include <az/types.h>

unsigned int
az_type_get_parent_primitive (unsigned int type)
{
	AZClass *klass;
#ifdef AZ_SAFETY_CHECKS
	ENSURE_INITIALIZED();
	arikkei_return_val_if_fail (az_type_is_valid(type), 0);
#endif
	if (AZ_TYPE_INDEX(type) < AZ_NUM_FUNDAMENTAL_TYPES) return type;
	klass = AZ_CLASS_FROM_TYPE(type)->parent;
	while (AZ_TYPE_INDEX(AZ_CLASS_TYPE(klass)) >= AZ_NUM_FUNDAMENTAL_TYPES) {
		klass = klass->parent;
	}
	return AZ_CLASS_TYPE(klass);
}

uint32_t
az_type_get_parent_type (unsigned int type)
{
	unsigned int idx = AZ_TYPE_SLOT(type);
	if (AZ_TYPE_IS_SIGNATURE(type)) {
		AZSigTable *tbl = atomic_load_explicit (&az_sig_table, memory_order_acquire);
		if (idx >= tbl->n_allocated) return 0;
		AZSigTableEntry *e = &tbl->slots[idx];
		if (!atomic_load_explicit (&e->sig, memory_order_acquire)) return 0;
		return e->parent_type;
	}
	AZTypeTable *tbl = atomic_load_explicit (&az_type_table, memory_order_acquire);
	if (idx >= tbl->n_allocated) return 0;
	AZTypeTableEntry *e = &tbl->slots[idx];
	if (!atomic_load_explicit (&e->klass, memory_order_acquire)) return 0;
	return e->parent_type;
}

uint32_t
az_type_get_head_type (unsigned int type)
{
	if (AZ_TYPE_IS_SIGNATURE (type)) {
		unsigned int idx = AZ_TYPE_SLOT(type);
		AZSigTable *tbl = atomic_load_explicit (&az_sig_table, memory_order_acquire);
		if (idx >= tbl->n_allocated) return 0;
		AZSigTableEntry *e = &tbl->slots[idx];
		if (!atomic_load_explicit (&e->sig, memory_order_acquire)) return 0;
		return e->head_type;
	}
	return type;
}

unsigned int
az_type_get_companion (unsigned int type)
{
	if (!type || AZ_TYPE_IS_SIGNATURE (type)) return 0;
	unsigned int idx = AZ_TYPE_SLOT(type);
	AZTypeTable *tbl = atomic_load_explicit (&az_type_table, memory_order_acquire);
	if (idx >= tbl->n_allocated) return 0;
	AZTypeTableEntry *e = &tbl->slots[idx];
	/* The klass acquire-load orders the construction-time companion write */
	if (!atomic_load_explicit (&e->klass, memory_order_acquire)) return 0;
	return e->head_type;
}

unsigned int
az_type_is_a (unsigned int type, unsigned int to_type)
{
#ifdef AZ_SAFETY_CHECKS
	ENSURE_INITIALIZED();
	if (!az_type_is_valid(type)) {
		fprintf(stderr, ".");
	}
	arikkei_return_val_if_fail (az_type_is_valid(type), 0);
	if (!az_type_is_valid(to_type)) {
		fprintf(stderr, ".");
	}
	arikkei_return_val_if_fail (az_type_is_valid(to_type), 0);
#endif
	if (!type) return 0;
	if (type == to_type) return 1;
	if (AZ_TYPE_IS_SIGNATURE (to_type)) {
		/* A parameterized supertype is satisfied only by the typed chain: head
		 * chains are plain (registration asserts plain parents), so a plain type
		 * matches only through its implicit signature (companion) - the typed
		 * walk then starts there (§6). Components match invariantly - interned
		 * typecodes compare with == (variance stays in assignability). */
		unsigned int t = type;
		if (!AZ_TYPE_IS_SIGNATURE (t)) t = az_type_get_companion (t);
		for (; t && AZ_TYPE_IS_SIGNATURE (t); t = az_type_get_parent_type (t)) {
			if (t == to_type) return 1;
		}
		return 0;
	}
	/* Plain supertype: the closure is the typed chain (a plain target can never
	 * match a signature member, so it is skipped) plus the entire plain chain of
	 * the ORIGINAL head - every erasure and the shared tail. The head itself must
	 * be tested (the raw-type rule, subsumed); the walk never forks because
	 * head(mapped_parent) == raw_parent (asserted at interning, signature.c). */
	if (AZ_TYPE_IS_SIGNATURE (type)) type = az_type_get_head_type (type);
	/* Lock-free table walk: every step acquire-loads the entry word (validating
	 * the slot and ordering the write-before-publish parent_type) */
	AZTypeTable *tbl = atomic_load_explicit (&az_type_table, memory_order_acquire);
	unsigned int t = type;
	for (;;) {
		if (t == to_type) return 1;
		unsigned int idx = AZ_TYPE_SLOT(t);
		if (idx >= tbl->n_allocated) return 0;
		AZTypeTableEntry *e = &tbl->slots[idx];
		if (!atomic_load_explicit (&e->klass, memory_order_acquire)) return 0;
		unsigned int parent = e->parent_type;
		if (!parent) return 0;
		t = parent;
	}
}

unsigned int
az_type_get_iface_entry_type (unsigned int type, unsigned int iface_idx)
{
	const AZClass *klass = az_type_get_head_class (type);
	if (!klass || iface_idx >= klass->n_ifaces_self) return 0;
	const AZIFEntry *self = az_class_ifaces_self (klass);
	if (!self[iface_idx].type) return 0;
	const AZClass *iface_class = AZ_CLASS_FROM_TYPE (self[iface_idx].type);
	const AZClassGenerics *g = (klass->generic_idx) ? az_generics[klass->generic_idx] : NULL;
	const AZClassGenerics *ig = (iface_class->generic_idx) ? az_generics[iface_class->generic_idx] : NULL;
	const AZSignature *sig = AZ_TYPE_IS_SIGNATURE (type) ? az_signature_from_type (type) : NULL;
	const uint32_t *params = sig ? sig->params : NULL;
	unsigned int n_params = sig ? sig->n_params : 0;
	uint32_t ibuf[256];
	unsigned int n_iparams = 0;
	const uint32_t *iparams = NULL;
	if (g && params && n_params == g->n_params && ig && ig->n_params &&
		g->iface_maps && g->iface_map_off && g->iface_map_off[iface_idx] != AZ_IFACE_MAP_NONE) {
		const uint8_t *map = g->iface_maps + g->iface_map_off[iface_idx];
		n_iparams = ig->n_params;
		for (unsigned int k = 0; k < n_iparams; k++) ibuf[k] = params[map[k]];
		iparams = ibuf;
	}
	return iparams ? az_signature_get_type (self[iface_idx].type, 0, n_iparams, iparams) : self[iface_idx].type;
}

/*
 * Mapped interface routing (Phase 2): enumerate the interface entry views of
 * klass parameterized by the actual query parameters.
 *
 * Interface maps (AZClassGenerics::iface_maps) give each self interface
 * entry's parameterization as indices into the class's own params (the
 * parent_param_map convention). The entries of a parameterized interface
 * compose through the interface class's own maps and inherited entries
 * through parent_param_map, so maps always resolve through the declaring
 * class's blob. The walk visits self entries and recurses into the declared
 * interface classes and the parent class - it does not depend on the
 * ifaces_all layout.
 */
static unsigned int
foreach_iface_view (const AZClass *klass, const uint32_t *params, unsigned int n_params,
	unsigned int (*cb) (uint32_t view_type, void *data), void *data)
{
	const AZClassGenerics *g = (klass->generic_idx) ? az_generics[klass->generic_idx] : NULL;
	const AZIFEntry *self = az_class_ifaces_self (klass);
	for (uint16_t i = 0; i < klass->n_ifaces_self; i++) {
		if (!self[i].type) continue;
		const AZClass *iface_class = AZ_CLASS_FROM_TYPE (self[i].type);
		const AZClassGenerics *ig = (iface_class->generic_idx) ? az_generics[iface_class->generic_idx] : NULL;
		uint32_t ibuf[256];
		unsigned int n_iparams = 0;
		const uint32_t *iparams = NULL;
		if (g && params && n_params == g->n_params && ig && ig->n_params &&
			g->iface_maps && g->iface_map_off && g->iface_map_off[i] != AZ_IFACE_MAP_NONE) {
			const uint8_t *map = g->iface_maps + g->iface_map_off[i];
			n_iparams = ig->n_params;
			for (unsigned int k = 0; k < n_iparams; k++) ibuf[k] = params[map[k]];
			iparams = ibuf;
		}
		uint32_t entry_type = iparams ? az_signature_get_type (self[i].type, 0, n_iparams, iparams) : self[i].type;
		if (cb (entry_type, data)) return 1;
		/* The interface's own entries (embedded sub-interfaces) compose through its maps */
		if (foreach_iface_view (iface_class, iparams, n_iparams, cb, data)) return 1;
	}
	/* Inherited declarations compose through parent_param_map */
	if (klass->parent) {
		uint32_t pbuf[256];
		unsigned int n_pparams = 0;
		const uint32_t *pparams = NULL;
		if (g && params && n_params == g->n_params && g->parent_param_map && g->parent_map_len) {
			n_pparams = g->parent_map_len;
			for (unsigned int k = 0; k < n_pparams; k++) pbuf[k] = params[g->parent_param_map[k]];
			pparams = pbuf;
		}
		if (foreach_iface_view (klass->parent, pparams, n_pparams, cb, data)) return 1;
	}
	/* Delegating families (ReferenceOf): the marked parameters' interface
	 * views propagate - the wrapper provides exactly what its parameter
	 * provides (the parameter itself never propagates) */
	if (g && params && n_params == g->n_params && g->iface_from_params) {
		for (unsigned int k = 0; k < n_params && k < 8; k++) {
			if (!(g->iface_from_params & (1u << k))) continue;
			uint32_t pt = params[k];
			const AZSignature *ps = AZ_TYPE_IS_SIGNATURE (pt) ? az_signature_from_type (pt) : NULL;
			if (foreach_iface_view (AZ_CLASS_FROM_TYPE (pt), ps ? ps->params : NULL, ps ? ps->n_params : 0, cb, data)) return 1;
		}
	}
	return 0;
}

static unsigned int
match_iface_cb (uint32_t view_type, void *data)
{
	unsigned int to_type = *(unsigned int *) data;
	return (view_type == to_type) || az_type_is_a (view_type, to_type);
}

unsigned int
az_type_implements (unsigned int type, unsigned int to_type)
{
	if (!type) return 0;
#ifdef AZ_SAFETY_CHECKS
	ENSURE_INITIALIZED();
	arikkei_return_val_if_fail (az_type_is_valid(type), 0);
	arikkei_return_val_if_fail (az_type_is_valid(to_type), 0);
	arikkei_return_val_if_fail (AZ_TYPE_IS_INTERFACE(to_type), 0);
#endif
	if (!type) return 0;
	if (!AZ_TYPE_IS_SIGNATURE (type)) {
		/* A plain instantiation provides through its implicit signature (§6) */
		unsigned int companion = az_type_get_companion (type);
		if (companion) type = companion;
	}
	if (AZ_TYPE_IS_SIGNATURE (type)) {
		/* Mapped interface routing: the class's interface entries parameterized
		 * by the signature's parameters, then the raw-type rule */
		const AZSignature *sig = az_signature_from_type (type);
		if (foreach_iface_view (az_type_get_head_class (type), sig->params, sig->n_params, match_iface_cb, &to_type)) return 1;
		return az_type_is_a (type, to_type);
	}
	/* Plain type without a companion: the structural check walks the class
	 * interface table directly - az_instance_get_interface must not be
	 * entered from here (its walk interns parameterized views, and the
	 * registration-time assignability guards land back in this function) */
	{
		const AZClass *klass = AZ_CLASS_FROM_TYPE (type);
		if (!klass) return 0;
		const AZIFEntry *ifentry = az_class_iface_all (klass, 0);
		for (uint16_t i = 0; i < klass->n_ifaces_all; i++) {
			if (ifentry->type && az_type_is_a (ifentry->type, to_type)) return 1;
			ifentry += 1;
		}
	}
	return 0;
}

/*
 * Assignability (typing semantics): dispatched once per (from, to) pair on
 * the target's class (the target defines what it accepts). The structural
 * worker finds the from-type's view at the target's head (the mapped-parent
 * chain, then the parameterized interface entries) and checks the components
 * under the requested variance; component recursion goes through the public
 * entry so nested custom rules are consulted at every level.
 */

enum { AZ_VARIANCE_INVARIANT, AZ_VARIANCE_COVARIANT, AZ_VARIANCE_CONTRAVARIANT };

typedef struct {
	unsigned int to_type;
	unsigned int to_head;
	const AZSignature *ts;
	unsigned int variance;
} AssignCheck;

static unsigned int
assignable_components (const AZSignature *vs, const AssignCheck *chk)
{
	if (vs->n_params != chk->ts->n_params) return 0;
	for (unsigned int i = 0; i < vs->n_params; i++) {
		unsigned int ok;
		if (chk->variance == AZ_VARIANCE_COVARIANT) {
			ok = az_type_is_assignable_to (vs->params[i], chk->ts->params[i]);
		} else if (chk->variance == AZ_VARIANCE_CONTRAVARIANT) {
			ok = az_type_is_assignable_to (chk->ts->params[i], vs->params[i]);
		} else {
			/* Invariant: exactly the same, or mutually assignable so nested
			 * custom rules are consulted */
			ok = (vs->params[i] == chk->ts->params[i]) ||
				(az_type_is_assignable_to (vs->params[i], chk->ts->params[i]) &&
				 az_type_is_assignable_to (chk->ts->params[i], vs->params[i]));
		}
		if (!ok) return 0;
	}
	return 1;
}

static unsigned int
assignable_chain_check (uint32_t v, const AssignCheck *chk)
{
	/* A view and everything below it in its own mapped-parent chain */
	for (; v; v = az_type_get_parent_type (v)) {
		if (az_type_get_head_type (v) == chk->to_head) {
			const AZSignature *vs = az_signature_from_type (v);
			if (vs && assignable_components (vs, chk)) return 1;
		}
		if (!AZ_TYPE_IS_SIGNATURE (v)) break;
	}
	return 0;
}

static unsigned int
assignable_view_cb (uint32_t view_type, void *data)
{
	return assignable_chain_check (view_type, (const AssignCheck *) data);
}

static unsigned int
assignable_structural (unsigned int from, unsigned int to, unsigned int variance)
{
	if (from == to) return 1;
	if (!AZ_TYPE_IS_SIGNATURE (to)) {
		if (az_type_is_a (from, to)) return 1;
		return AZ_TYPE_IS_INTERFACE (to) && az_type_implements (from, to);
	}
	if (!AZ_TYPE_IS_SIGNATURE (from)) {
		/* A plain instantiation views through its implicit signature (§6) */
		from = az_type_get_companion (from);
		if (!from) return 0;
	}
	AssignCheck chk = { to, az_type_get_head_type (to), az_signature_from_type (to), variance };
	/* Views of `from` at the target's head: the mapped-parent chain */
	if (assignable_chain_check (from, &chk)) return 1;
	/* then the parameterized interface entries (each with its own chain) */
	const AZSignature *fs = az_signature_from_type (from);
	if (foreach_iface_view (az_type_get_head_class (from), fs->params, fs->n_params, assignable_view_cb, &chk)) return 1;
	/* Interface targets also accept implementers */
	return AZ_TYPE_IS_INTERFACE (to) && az_type_implements (from, to);
}

unsigned int
az_assignable_invariant (const AZClass *klass, unsigned int from, unsigned int to)
{
	return assignable_structural (from, to, AZ_VARIANCE_INVARIANT);
}

unsigned int
az_assignable_covariant (const AZClass *klass, unsigned int from, unsigned int to)
{
	return assignable_structural (from, to, AZ_VARIANCE_COVARIANT);
}

unsigned int
az_assignable_contravariant (const AZClass *klass, unsigned int from, unsigned int to)
{
	return assignable_structural (from, to, AZ_VARIANCE_CONTRAVARIANT);
}

unsigned int
az_type_is_assignable_to (unsigned int type, unsigned int to_type)
{
#ifdef AZ_SAFETY_CHECKS
	ENSURE_INITIALIZED();
	arikkei_return_val_if_fail (!type || az_type_is_valid(type), 0);
	arikkei_return_val_if_fail (az_type_is_valid(to_type), 0);
#endif
	if (!type) {
		/* None can be assigned to any */
		if (to_type == AZ_TYPE_ANY) return 1;
		/* None can be assigned to blocks */
		if (AZ_TYPE_IS_BLOCK(to_type)) return 1;
		return 0;
	}
	if (type == to_type) return 1;
	/* Dispatch on the target's class (the target defines what it accepts) */
	const AZClass *to_class = AZ_TYPE_IS_SIGNATURE (to_type) ? az_type_get_head_class (to_type) : AZ_CLASS_FROM_TYPE (to_type);
	if (AZ_CLASS_HAS_ASSIGNABLE (to_class) && to_class->assignable) return to_class->assignable (to_class, type, to_type);
	return az_assignable_invariant (to_class, type, to_type);
}

AZClass *
az_register_type (unsigned int *type, const unsigned char *name, unsigned int parent_type, unsigned int class_size, unsigned int instance_size, unsigned int flags,
	unsigned int n_interfaces_self, unsigned int n_properties_self,
	void (*class_init) (AZClass *),
	void (*instance_init) (const AZImplementation *, void *),
	void (*instance_finalize) (const AZImplementation *, void *))
{
#ifdef AZ_SAFETY_CHECKS
	ENSURE_INITIALIZED();
#endif
	/* Top-level registrations construct eagerly, nested ones are deferred until first class access */
	return az_type_register_internal (type, name, parent_type, class_size, instance_size, flags,
		n_interfaces_self, n_properties_self,
		class_init, NULL, NULL,
		instance_init, instance_finalize,
		0, NULL, 0);
}

AZClass *
az_register_composite_type (unsigned int *type, const unsigned char *name, unsigned int parent_type, unsigned int class_size, unsigned int instance_size, unsigned int flags,
	unsigned int n_interfaces_self, unsigned int n_properties_self,
	void (*class_init) (AZClass *, void *),
	void (*instance_init) (const AZImplementation *, void *),
	void (*instance_finalize) (const AZImplementation *, void *),
	void *data)
{
#ifdef AZ_SAFETY_CHECKS
	ENSURE_INITIALIZED();
#endif
	/* Top-level registrations construct eagerly, nested ones are deferred until first class access */
	return az_type_register_internal (type, name, parent_type, class_size, instance_size, flags,
		n_interfaces_self, n_properties_self,
		NULL, class_init, data,
		instance_init, instance_finalize,
		0, NULL, 0);
}

