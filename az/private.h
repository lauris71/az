#ifndef __AZ_PRIVATE_H__
#define __AZ_PRIVATE_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016-2025
*/

/* Turn on internal/optimized/unchecked variants */
#define AZ_INTERNAL

#include <az/types.h>
#include <az/class.h>
#include <az/boxed-interface.h>

#define AZ_TYPE_VALUE_SIZE(t) az_class_value_size(az_type_get_class(t))

#if defined(AZ_GLOBALS_STATIC) || defined(AZ_GLOBALS_SINGLE_THREAD)
	/* Slow path for deferred (reserved but not yet constructed) types */
	unsigned int az_type_is_valid_deferred (uint32_t type);
	static inline unsigned int
	az_type_is_valid(uint32_t type)
	{
		if (type & AZ_FLAG_SIGNATURE) return az_signature_from_type (type) != NULL;
		unsigned int idx = AZ_TYPE_SLOT(type);
		if (idx == 0) return 0;
		AZTypeTable *tbl = atomic_load_explicit (&az_type_table, memory_order_acquire);
		if (idx >= tbl->n_allocated) return 0;
		/* The slot holds either the class, or a tagged construction descriptor */
		uintptr_t p = atomic_load_explicit (&tbl->slots[idx].klass, memory_order_acquire);
		if (!p) return 0;
		if (p & 1) return az_type_is_valid_deferred (type);
		return type == ((AZClass *) p)->impl.type;
	}
	#define ENSURE_INITIALIZED() if (!az_num_types) az_init()
#elif defined(AZ_GLOBALS_MULTI_THREAD)
	unsigned int az_type_is_valid(uint32_t type);
	/* fixme: Think if we can do multi-threaded initialization */
	#define ENSURE_INITIALIZED()
#endif

#ifdef AZ_SAFETY_CHECKS
#define AZ_CHECK_TYPE(t) arikkei_return_if_fail(az_type_is_valid(t))
#define AZ_CHECK_TYPE_RET(t,v) arikkei_return_val_if_fail(az_type_is_valid(t), v)
#else
#define AZ_CHECK_TYPE(t)
#define AZ_CHECK_TYPE_RET(t,v)
#endif

/* Library internals */
void az_globals_init (void);

typedef struct _AZReference AZReference;
typedef struct _AZReferenceClass AZReferenceClass;

/*
 * Lifecycle R/W lock (reference.c, docs/mt-reference-locking.md §6)
 *
 * Mutual exclusion between weak->strong promotion windows (read side) and the
 * object memory release (write side). Internal to the reference machinery;
 * the read side is used by weak-reference promotion.
 */
#ifdef AZ_MT_REFERENCES
void az_lc_read_lock (void);
void az_lc_read_unlock (void);
void az_lc_write_lock (void);
void az_lc_write_unlock (void);
#else
#define az_lc_read_lock()
#define az_lc_read_unlock()
#define az_lc_write_lock()
#define az_lc_write_unlock()
#endif

/**
 * @brief Publish a fully constructed class
 *
 * Writes the class to its az_types slot with release semantics (where applicable),
 * replacing the construction descriptor if the registration was deferred. After
 * this any thread may access the class via the AZ_CLASS_FROM_TYPE fast path.
 *
 * @param klass A class to publish
 */
void az_class_publish (AZClass *klass);

/**
 * @brief Set the implicit signature (companion) of a reserved plain typecode
 *
 * Construction-time only: the write must run before az_class_publish's release
 * store of the entry class, so lock-free readers never observe a published
 * class without its companion (the readers acquire-load the class word first).
 * The companion is a signature typecode interned for this instantiation (the
 * family head parameterized by this type, e.g. ReferenceOf<T>).
 *
 * @param type A plain typecode under construction
 * @param companion The interned implicit signature typecode
 */
void az_type_set_companion (unsigned int type, unsigned int companion);

/* Registration data for a reserved but not yet constructed class (private.c) */
typedef struct _AZTypeDescriptor AZTypeDescriptor;

/**
 * @brief Registers a type in the type system
 *
 * Reserves the typecode immediately (the slot gets a construction descriptor), so
 * the typecode is always valid from return. The class itself is constructed
 * immediately if force_construct is set or the call is not nested inside another
 * class construction; otherwise construction is deferred until the first class
 * access (az_type_get_class).
 *
 * @return The constructed class, or NULL if construction was deferred or failed
 */
AZClass *az_type_register_internal (unsigned int *type, const unsigned char *name, unsigned int parent_type, unsigned int class_size, unsigned int instance_size, unsigned int flags,
	unsigned int n_interfaces_self, unsigned int n_properties_self,
	void (*class_init) (AZClass *), void (*class_init_ex) (AZClass *, void *), void *data,
	void (*instance_init) (const AZImplementation *, void *),
	void (*instance_finalize) (const AZImplementation *, void *),
	unsigned int implementation_size, void (*implementation_init) (AZImplementation *),
	unsigned int force_construct);

/* Library internals */
void az_init_primitive_classes (void);
void az_construct_primitive_classes (void);

void az_init_interface_class (void);
void az_init_field_class(void);
void az_construct_field_class(void);
void az_init_signature_class (void);
void az_init_function_class (void);
void az_init_reference_class (void);
void az_init_string_class (void);
void az_init_boxed_value_class (void);
void az_init_boxed_interface_class (void);
void az_init_packed_value_class (void);
void az_init_object_class(void);
void az_init_output_stream_class();
void az_init_input_stream_class();

/* Allocates and initializes a new class; does NOT register it, call neither class constructor nor post_init */
/* The parent class is constructed on demand; the typecode is assigned by the caller (az_type_construct) */
AZClass *az_class_new (const unsigned char *name, unsigned int parent_type, unsigned int class_size, unsigned int instance_size, unsigned int flags,
	void (*instance_init) (const AZImplementation *, void *),
	void (*instance_finalize) (const AZImplementation *, void *));
/* Used internally for fundamental types: publishes the statically initialized class */
void az_class_new_with_value (AZClass *klass);

/* Called after class constructor has run (builds interface chain etc.) */
void az_class_post_init (AZClass *klass);

/* Constrained type */
typedef struct _AZTypeConstraint AZTypeConstraint;

struct _AZTypeConstraint {
	uint32_t is_a;
	uint32_t implements_a;
};

/*
 * Boxed interface construction (internal)
 *
 * The public interface-extraction frontends are az_instance_get_interface[_autobox]
 * and az_value_get_interface[_autobox] (the value-setting helper is folded into
 * az_instance_get_interface_autobox).
 *
 * All constructors enforce the Law B invariant: the container must be a value
 * (copied into the box) or a reference (reffed by it) - a box always owns its
 * container's lifetime. Plain blocks are caller-managed and are delivered as
 * naked interfaces instead. Boxed values/interfaces are not valid containers
 * (the frontends see through them).
 */
AZBoxedInterface *az_boxed_interface_new (const AZImplementation *impl, void *inst, const AZImplementation *if_impl, void *if_inst);
AZBoxedInterface *az_boxed_interface_new_from_impl_value (const AZImplementation *impl, const AZValue *val, unsigned int type);
AZBoxedInterface *az_boxed_interface_new_from_impl_instance (const AZImplementation *impl, void *inst, unsigned int type);
AZBoxedInterface *az_boxed_interface_new_from_object (AZObject *obj, unsigned int type);
AZBoxedInterface *az_boxed_interface_new_from_impl_value_autobox (const AZImplementation *impl, const AZValue *val, unsigned int type);

#ifdef __cplusplus
}
#endif

#endif /* PRIVATE_H */

