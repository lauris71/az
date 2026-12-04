#ifndef __AZ_CLASS_H__
#define __AZ_CLASS_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016-2025
*/

#include <stdint.h>

#include <az/az.h>

typedef struct _AZIFEntry AZIFEntry;
typedef struct _AZInstanceAllocator AZInstanceAllocator;
typedef struct _AZClassGenerics AZClassGenerics;

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Class allocations (heap and static) are aligned to the cache line boundary
 * and their allocation size is rounded up to a multiple of it, so the hot
 * prefix of a class never straddles two lines and two classes never share
 * a line tail.
 */
#define AZ_CLASS_ALIGNMENT 64
#ifdef __cplusplus
	#define AZ_CLASS_ALIGN alignas(AZ_CLASS_ALIGNMENT)
#else
	#define AZ_CLASS_ALIGN _Alignas(AZ_CLASS_ALIGNMENT)
#endif

/**
 * @brief Superclass of all implementations and classes
 * 
 * The flag AZ_FLAG_IMPL_IS_CLASS marks whether it is class or standalone implementation. In the
 * former case the union contains flags and type, otherwise pointer to the class.
 * We use the fact that pointers are aligned to 8 bytes and thus the 3 lowest bits, including the
 * flag bit, are always zero.
 */

struct _AZImplementation {
	union {
		struct {
			/**
			 * @brief A meaningful combination of `AZTypeFlags`
			 * 
			 */
			uint32_t flags;
			uint32_t type;
		};
		AZClass *klass;
	};
};

/**
 * @brief true if AZImplementation is standalone AZClass
 * 
 */
#define AZ_IMPL_IS_CLASS(i) ((i)->flags & AZ_FLAG_IMPL_IS_CLASS)
#define AZ_CLASS_FROM_IMPL(i) (AZ_IMPL_IS_CLASS(i) ? (AZClass *) (i) : (i)->klass)

#define AZ_IMPL_TYPE(i) (AZ_IMPL_IS_CLASS(i) ? (i)->type : (i)->klass->impl.type)
#define AZ_IMPL_FLAGS(i) (AZ_IMPL_IS_CLASS(i) ? (i)->flags : (i)->klass->impl.flags)
/* Interfaces are blocks */
#define AZ_IMPL_IS_BLOCK(i) (!AZ_IMPL_IS_CLASS(i) || ((i)->flags &  AZ_FLAG_BLOCK))
#define AZ_IMPL_IS_VALUE(i) (AZ_IMPL_IS_CLASS(i) && !((i)->flags & AZ_FLAG_BLOCK))
#define AZ_IMPL_IS_REFERENCE(i) (AZ_IMPL_IS_CLASS(i) && ((i)->flags & AZ_FLAG_REFERENCE))
#define AZ_IMPL_IS_BOXED_VALUE(i) ((i) == &AZBoxedValueKlass.klass.impl)
#define AZ_IMPL_IS_BOXED_INTERFACE(i) ((i) == &AZBoxedInterfaceKlass.klass.impl)

/*
 * Value type (struct) requirements
 *
 * Value instances are copied with plain memcpy and compared with memcmp
 * (az_value_copy/az_value_transfer/az_value_is_identical) and are cleared without
 * running any destructor (az_value_clear). Therefore a value class:
 *
 * - has to be trivially copiable: the instance may not own references and may
 *   not contain internal pointers (pointers into itself or to owned memory);
 * - must not rely on a destructor: anything stored as a value (AZValue,
 *   AZPackedValue, container elements) never gets instance_finalize run on it.
 *
 * The requirements are inherited by interface implementations: a value class
 * may only implement interfaces whose instance data is itself trivially
 * copiable and destructor-free (the interface instance region is embedded in
 * the value instance and gets the same treatment). az_class_declare_interface
 * warns about interface finalizers; the trivially-copiable part cannot be
 * checked mechanically and is the class author's responsibility.
 */

#define AZ_CLASS_TYPE(c) ((c)->impl.type)
#define AZ_CLASS_FLAGS(c) ((c)->impl.flags)
/* These mirror AZ_TYPE_IS_*(AZ_CLASS_TYPE(c)) exactly */
#define AZ_CLASS_IS_ABSTRACT(c) ((c)->impl.flags & AZ_FLAG_ABSTRACT)
#define AZ_CLASS_IS_BLOCK(c) ((c)->impl.flags & AZ_FLAG_BLOCK)
#define AZ_CLASS_IS_VALUE(c) !((c)->impl.flags & AZ_FLAG_BLOCK)
#define AZ_CLASS_IS_REFERENCE(c) ((c)->impl.flags & AZ_FLAG_REFERENCE)
#define AZ_CLASS_IS_OBJECT(c) ((c)->impl.flags & AZ_FLAG_OBJECT)
#define AZ_CLASS_IS_BOXED_VALUE(c) ((c) == (const AZClass *) &AZBoxedValueKlass)
#define AZ_CLASS_IS_BOXED_INTERFACE(c) ((c) == (const AZClass *) &AZBoxedInterfaceKlass)
#define AZ_CLASS_IS_INTERFACE(c) ((c)->impl.flags & AZ_FLAG_INTERFACE)

#define AZ_CLASS_IS_FINAL(c) ((c)->impl.flags & AZ_FLAG_FINAL)
#define AZ_CLASS_HAS_CONSTRUCT(c) ((c)->impl.flags & AZ_FLAG_CONSTRUCT)
#define AZ_CLASS_HAS_ASSIGNABLE(c) ((c)->impl.flags & AZ_FLAG_ASSIGNABLE)
#define AZ_CLASS_VALUE_SIZE(c) (((c)->impl.flags & AZ_FLAG_BLOCK) ? sizeof(void *) : (c)->instance_size)
#define AZ_CLASS_ELEMENT_SIZE(c) (((c)->impl.flags & AZ_FLAG_BLOCK) ? sizeof(void *) : ((c)->instance_size + (c)->alignment) & ~(c)->alignment)
#define AZ_IMPL_VALUE_SIZE(i) (AZ_IMPL_IS_BLOCK(i) ? sizeof(void *) : ((AZClass *) (i))->instance_size)
#define AZ_IMPL_ELEMENT_SIZE(i) (AZ_IMPL_IS_BLOCK(i) ? sizeof(void *) : (((AZClass *) (i))->instance_size + ((AZClass *) (i))->alignment) & ~((AZClass *) (i))->alignment)

struct _AZIFEntry {
	uint32_t type;
	uint16_t impl_offset;
	uint16_t inst_offset;
};

/*
 * Iteration callbacks return AZ_OK to continue, a positive value to stop the
 * iteration early (AZ_ITERATION_STOP is the generic token) or a negative error
 * code. The iteration function echoes the value: AZ_OK if everything was
 * iterated, the callback's stop token or the error code.
 */

/*
 * Generic manipulation data (side table)
 *
 * Only a small subset of classes is parameterizable or signature-carrying, so
 * the data lives beside the class: AZClass::generic_idx indexes the az_generics
 * table (0 = no generic manipulation). Registered during class construction
 * (az_register_generics) and immutable afterwards, like delegates and allocators.
 */
/* AZClassGenerics::iface_map_off sentinel: the entry is unparameterized */
#define AZ_IFACE_MAP_NONE 0xff

struct _AZClassGenerics {
	/* Generic parameter count (0 = not parameterizable; the entry may still answer instance signatures) */
	uint8_t n_params;
	/* Length of parent_param_map = the parent's param count (0 = plain parent) */
	uint8_t parent_map_len;
	/* Parent parameterization: the parent's params as indices into own params
	 * ([1] for map<K,V> -> collection<V>) */
	const uint8_t *parent_param_map;
	/*
	 * Interface entry parameterizations: the declared interface's params as
	 * indices into own params (the parent_param_map convention), one map per
	 * self interface entry. iface_map_off[i] is the offset of entry i's map
	 * into the iface_maps blob, or AZ_IFACE_MAP_NONE for an unparameterized
	 * entry; the map length is the declared interface head's n_params.
	 */
	const uint8_t *iface_maps;
	const uint8_t *iface_map_off;
	/*
	 * Interface views propagated from parameters (bitmask of own param
	 * indices, at most 8): each marked parameter's interface views are also
	 * views of this family (delegating wrappers - ReferenceOf<Dog> provides
	 * exactly the interfaces Dog provides). The parameter itself never
	 * propagates: a ReferenceOf<Dog> is not a Dog.
	 */
	uint8_t iface_from_params;
	/* Instance-side signature query (class-specific provenance); 0 = none */
	uint32_t (*get_signature) (const AZImplementation *impl, const void *inst);
	/* Escape hatch for computed parameterized parents (NULL = declarative maps) */
	unsigned int (*get_parent_sig) (const AZClass *klass, const uint32_t *params, unsigned int n_params);
	/* Materialization hook: an existing plain typecode, or 0 */
	unsigned int (*materialize) (const AZClass *klass, unsigned int n_params, const uint32_t *params);
};

/*
 * Class construction and circular type references
 *
 * Registering a type reserves its typecode immediately; the class itself is
 * constructed either eagerly (top-level registration, interfaces) or lazily on
 * first class access (registration nested inside another class construction).
 * Consequently, from a class constructor:
 *
 * - any type may be referenced by typecode (properties, method signatures),
 *   including types whose registration is still in progress
 * - any OTHER type's class may be accessed - it is constructed on demand
 *   (az_type_get_class), so e.g. interface implementation works for circular
 *   references regardless of registration order
 * - the class being constructed is NOT accessible by typecode until its
 *   construction finishes (self-references have to use the typecode)
 *
 * Genuine circular dependencies through extends/implements edges (A extends B
 * and B extends A, directly or transitively) are impossible by definition;
 * they are detected during construction and reported.
 */
struct _AZClass {
	AZImplementation impl;
	/**
	 * @brief Pointer to the parent class
	 *
	 */
	AZClass *parent;

	/**
	 * @brief The number of interfaces declared in this class
	 *
	 */
	uint8_t n_ifaces_self;
	/**
	 * @brief the alignment mask: 0 (1), 1 (2), 3 (4), 7 (8), 15 (16), 31 (32), 63 (64) or 127 (128)
	 *
	 */
	uint8_t alignment;
	/**
	 * @brief The number of interfaces implemented in this class
	 *
	 * The sum of interfaces declared in given class, in all it's parent classes,
	 * in all it's interfaces and in the parent classes of interfaces.
	 *
	 */
	uint16_t n_ifaces_all;
	/**
	 * @brief The number of properties declared in this class
	 *
	 */
	uint16_t n_props_self;
	/**
	 * @brief Index into the class delegate table (0 = no delegation)
	 *
	 * Delegation is an opt-in, cold-path feature (e.g. AZReferenceOf forwards
	 * interface and property queries to the contained type); the delegate
	 * holds the rarely used virtuals so they do not grow the class.
	 */
	uint8_t delegate_idx;
	/**
	 * @brief Index into the class allocator table (0 = default malloc/free)
	 *
	 * Custom allocators are rare (a single variant for a class subtree at
	 * most), so they are kept in a side table instead of a per-class pointer.
	 */
	uint8_t allocator_idx;
	union {
		/**
		 * @brief The interface list if n_ifaces_all <= 2
		 *
		 */
		AZIFEntry ifaces[2];
		/**
		 * @brief The interface list if n_ifaces_all > 2
		 *
		 * All interfaces of this class: the declarations of this class first,
		 * then their transitive closures, then the parent class interfaces.
		 *
		 */
		AZIFEntry *ifaces_all;
	};

	AZField *props_self;

	/**
	 * @brief The size of the instance of this type
	 *
	 */
	uint32_t instance_size;
	/**
	 * @brief The size of the class structure
	 *
	 */
	uint16_t class_size;
	/**
	 * @brief Reserved for future use
	 *
	 */
	uint16_t _reserved;

	/* ---- End of the first (hot) 64 bytes ---- */

	/**
	 * @brief Index into the class generics table (0 = no generic manipulation)
	 *
	 * Cold: consulted at signature interning/resolution and by the generic
	 * queries, never on the instance hot paths.
	 */
	uint16_t generic_idx;

	/**
	 * @brief Assignability rule (NULL = the structural default worker)
	 *
	 * Cold: consulted by az_type_is_assignable_to, dispatched once per
	 * (from, to) pair on the target's class (the target defines what it
	 * accepts). AZ_CLASS_HAS_ASSIGNABLE gates the dispatch; the stock workers
	 * az_assignable_invariant/covariant/contravariant are shared - variance is
	 * which stock implementation the class uses. Inherited unless the subclass
	 * sets its own.
	 */
	unsigned int (*assignable) (const AZClass *klass, unsigned int from, unsigned int to);

	/**
	* @brief Get property value
	*
	* Property is returned by value.
	* Any and non-final value type properties should accept NULL as prop_val to read exact type
	*
	* @param impl An implementation of query instance
	* @param inst A query instance
	* @param idx An index of the property as declared in query class
	* @param prop_val The returned value
	* @param val_size The size of the value container
	* @return The implementation of the property value (may be boxed)
	*/
	const AZImplementation *(*get_property) (const AZImplementation *impl, void *inst, unsigned int idx, AZValue *prop_val, unsigned int val_size);
	/**
	 * @brief Set property value
	 * 
	 * @param impl An implementation of query instance
	 * @param inst A query instance
	 * @param idx An index of the property as declared in query class
	 * @param prop_impl An implementation of the property value
	 * @param prop_inst A property value instance
	 * @return AZ_OK or error code
	 */
	int (*set_property) (const AZImplementation *impl, void *inst, unsigned int idx, const AZImplementation *prop_impl, void *prop_inst);

	/* Constructors and destructors */
	union {
		/**
		 * @brief The instance constructor
		 *
		 * Valid unless AZ_FLAG_HAS_DEFAULT is set (shares storage with default_value).
		 */
		void (*instance_init) (const AZImplementation *impl, void *inst);
		/**
		 * @brief The default value image (AZ_FLAG_HAS_DEFAULT)
		 *
		 * Construction copies instance_size bytes from here, replacing the
		 * constructor walk for this class and its ancestors (see the flag). Only
		 * concrete value types may carry a default value; set it in class_init.
		 */
		const void *default_value;
	};
	void (*instance_finalize) (const AZImplementation *impl, void *inst);

	/* Serialization is by instance */
	/* Return number of bytes that should have been written (regardless of dlen) */
	/* It is safe to set d to NULL */
	/* Returns the number of bytes that would have been written if there was enough room in destination, or error code*/
	int64_t (*serialize) (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t d_len);
	/* Deserialization is by value, i.e. new instances of reference types should be created */
	/* Returns the number of bytes consumed or error code */
	int64_t (*deserialize) (const AZImplementation *impl, AZValue *value, const uint8_t *s, uint64_t s_len);

	/**
	 * @brief Convert instance to string
	 * @param impl an implementation
	 * @param instance an instance
	 * @param d the destination buffer (may be NULL, nothing is written then)
	 * @param d_len the destination buffer size
	 * @return the required length of the string (excluding the terminating '\0', may be bigger than dlen) or error code
	 *
	 * Writes at most dlen bytes. If there is extra room (the required length is
	 * smaller than dlen) the string is terminated with '\0'.
	 */
	int64_t (*to_string) (const AZImplementation* impl, void *instance, uint8_t *d, uint64_t d_len);

	/**
	 * @brief The name of this class for convenience (not used by the library)
	 *
	 */
	const uint8_t *name;
};

/*
 * Interface list storage
 *
 * The interface declarations of a class are always the first n_ifaces_self
 * entries of the full interface list, so a single array serves both:
 *
 *   n_ifaces_all <= 2 : the list is inline in klass->ifaces
 *   n_ifaces_all > 2  : the list is the heap array klass->ifaces_all
 *
 * A class with no own declarations shares the inherited list content (the
 * union is copied from the parent class and n_ifaces_all is inherited).
 *
 * Rejected declarations (e.g. circular interface implementation) keep their
 * slots in the list with type == 0 and are skipped during iteration.
 */

static inline const AZIFEntry *
az_class_ifaces_all(const AZClass *klass)
{
	return (klass->n_ifaces_all <= 2) ? klass->ifaces : klass->ifaces_all;
}

static inline const AZIFEntry *
az_class_ifaces_self(const AZClass *klass)
{
	/* The self declarations are the first n_ifaces_self entries of the full list */
	return az_class_ifaces_all(klass);
}

static inline const AZIFEntry *
az_class_iface_self(const AZClass *klass, uint16_t idx)
{
	return az_class_ifaces_self(klass) + idx;
}

static inline const AZIFEntry *
az_class_iface_all(const AZClass *klass, uint16_t idx)
{
	return az_class_ifaces_all(klass) + idx;
}

static inline unsigned int
az_class_value_size(const AZClass *klass)
{
	return AZ_CLASS_IS_BLOCK(klass) ? sizeof(void *) : klass->instance_size;
}

static inline unsigned int
az_class_element_size(const AZClass *klass)
{
	return (az_class_value_size(klass) + klass->alignment) & ~klass->alignment;
}

static inline AZClass *
az_class_parent(const AZClass *klass) {
	return klass->parent;
}

/**
 * @brief Print class registry statistics to stdout
 *
 * Prints the distribution of classes by category (struct/block/interface/
 * reference/object), flags, interface list sizes, property counts, class and
 * instance sizes and alignments. Intended for evaluating class layout and
 * access-pattern optimizations.
 *
 * Lazily registered types whose classes have not been constructed yet are
 * counted separately and never constructed by this function.
 */
void az_classes_print_stats (void);

#ifdef __cplusplus
};
#endif

#endif
