#ifndef __AZ_INSTANCE_H__
#define __AZ_INSTANCE_H__

/*
 * A run-time type library
 *
 * Copyright (C) 2016-2025 Lauris Kaplinski <lauris@kaplinski.com>
 * 
 * Licensed under GNU General Public License version 3 or any later version.
 */

#include <az/az.h>
#include <az/class.h>
#include <az/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief initialize a new instance
 * 
 * Initializes a new type instance. The order of operations is:
 * If AZ_FLAG_ZERO_MEMORY is set clear instance memoery.
 * If AZ_FLAG CONSTRUCT is set, call:
 * 1. the superclass constructor
 * 2. constructors of all interfaces
 * 3. instance_init virtual method
 * 
 * @param impl type implementation
 * @param inst uninitialized instance
 */
/* Boxed values/interfaces: operates on the box itself - lifecycle is never forwarded to the content */
void az_instance_init (const AZImplementation *impl, void *inst);
/**
 * @brief destroy an instance
 * 
 * Destroys an type instance. The order of operations is:
 * If AZ_FLAG CONSTRUCT is set, call:
 * 1. instance_finalize virtual method
 * 2. destructos of all interfaces
 * 2. the superclass destructor
 * 
 * @param impl type implementation
 * @param inst type instance
 */
/* Boxed values/interfaces: operates on the box itself - lifecycle is never forwarded to the content */
void az_instance_finalize (const AZImplementation *impl, void *inst);

/**
 * @brief Initialize a new instance
 * 
 * Convenience frontent to az_instance_init
 * @param inst pointer to instance
 * @param type instance type
 */
static inline void
az_instance_init_by_type (void *inst, unsigned int type)
{
	if (AZ_TYPE_HAS_CONSTRUCT(type)) az_instance_init(AZ_IMPL_FROM_TYPE(type), inst);
}
static inline void
az_instance_finalize_by_type (void *inst, unsigned int type)
{
	if (AZ_TYPE_HAS_CONSTRUCT(type)) az_instance_finalize(AZ_IMPL_FROM_TYPE(type), inst);
}

/**
 * @brief Allocate and initialize a new instance
 * 
 * Class must be:
 * - Not abstract (AZ_FLAG_ABSTRACT not set)
 * - Fixed size instance (AZ_FLAG_VARIABLE_SIZE not set)
 * - Instance size > 0
 * If class has an allocator, it's allocate method is used, otherwise the generic malloc
 * 
 * @param type the typecode
 * @return the new instance
 */
void *az_instance_new (unsigned int type);
/**
 * @brief Allocate and initialize a variable-size instance
 *
 * Only valid for classes with AZ_FLAG_VARIABLE_SIZE; size must be at least the
 * class's (minimum) instance_size. The class allocator, if any, decides
 * between pooled and generic allocation based on the size.
 *
 * @param type the typecode
 * @param size the allocation size in bytes
 * @return the new instance
 */
void *az_instance_new_sized (unsigned int type, unsigned int size);
void *az_instance_new_array (unsigned int type, unsigned int nelements);
void az_instance_delete (unsigned int type, void *inst);
/**
 * @brief Release the instance memory without finalizing it
 *
 * The free half of az_instance_delete (which is az_instance_finalize +
 * az_instance_free). Used by the reference destruction tail, which finalizes
 * unlocked but releases memory under the lifecycle write lock.
 */
void az_instance_free (unsigned int type, void *inst);
/**
 * @brief Class-based variant of az_instance_free
 *
 * Avoids the registry lookup when the class is already known (e.g. the
 * reference destruction tail, which calls this under the lifecycle write lock).
 */
void az_instance_free_with_class (AZClass *klass, void *inst);
void az_instance_delete_array (unsigned int type, void *elements, unsigned int nelements);
/**
 * @brief Check if an instance is of a given type
 * 
 * Boxed interfaces are checked as the presented view. Boxed values are not
 * part of the contract (R2, docs/boxed-api-rules.md) - the caller unboxes
 * first (az_value_get_inst). A signature target is also matched by the
 * instance's inherent signature (the instantiation naming of a parameterized
 * instance), in addition to the nominal type - never instead of it (for
 * function values the inherent signature is call provenance, not the nominal
 * type).
 * 
 * @param impl The type implementation
 * @param inst The instance to check
 * @param type The typecode to compare against
 * @return unsigned int 
 */
unsigned int az_instance_is_a(const AZImplementation *impl, const void *inst, unsigned int type);
/**
 * @brief Check if an instance implements a given interface
 * 
 * Same box rule and inherent-signature rule as az_instance_is_a.
 * 
 * @param impl The type implementation
 * @param inst The instance to check
 * @param type The interface type to check for
 * @return unsigned int 
 */
unsigned int az_instance_implements(const AZImplementation *impl, const void *inst, unsigned int type);

/**
 * @brief Test two instances for identity
 *
 * Identity is bitwise equality of the instance data (values) or pointer
 * equality (blocks); real equality is the job of a future AZClass::equals
 * virtual. Boxed interfaces are dug into: a box presents (view impl,
 * container). Identity of interface views depends on the container:
 * - reference containers (and naked views in general): the presented
 *   pointer - interfaces are identical only inside the same container (the
 *   naked iface is just the iface part of the same box, so boxing and
 *   unboxing preserve identity);
 * - boxed value containers: the container content - the same iface impl and
 *   value impl plus bitwise-equal data (empty containers have no content and
 *   collapse to the two implementations). A naked presentation is a
 *   different identity class and is never identical to a box.
 *
 * Known deviation from boxing transparency: unboxing a box of a value
 * container yields its iface part, which is NOT identical to the box - the
 * content identity of the box has no unary naked counterpart. Boxed value
 * containers are identified by content (e.g. counting equal handlers); naked
 * views and reference containers by pointer.
 *
 * Nulls: (NULL, *) is the untyped null (the instance is not checked at all)
 * and is identical only to another untyped null; (impl, NULL) is a typed null,
 * identical to another typed null iff the implementations match. A typed null
 * of boxed interface type presents no view and is therefore only identical to
 * another one - never to a real box or a naked view.
 *
 * @param lhs_impl the left instance implementation
 * @param lhs the left instance
 * @param rhs_impl the right instance implementation
 * @param rhs the right instance
 * @return 1 if identical, 0 if not
 */
unsigned int az_instance_is_identical (const AZImplementation *lhs_impl, const void *lhs, const AZImplementation *rhs_impl, const void *rhs);

/**
 * @brief Compare two instances by value
 *
 * The value relation, for equality-based hash tables and user-level logical
 * comparisons (a superset of identity: identity is the fallback for classes
 * without a rule):
 * - all nulls are equal - untyped (NULL, *) and typed (impl, NULL) alike
 *   (this is deliberately coarser than az_instance_is_identical, where a
 *   typed null matches only another typed null with the same implementation);
 *   a null equals no real value
 * - primitives compare by value across types (5 == 5.0 == 5+0i), obeying the
 *   primitive rules and flags (AZ_PRIM_EQ_NAN_EQUAL folds all NaN values into
 *   one equality class for map keys)
 * - mixed primitive/non-primitive pairs are dispatched to the non-primitive
 *   side's AZClass::equals - primitives have no class rule of their own, so a
 *   BigInt-like class may establish equality with primitives in either
 *   operand order (and must then also hash like the equivalent primitive);
 *   without ::equals the identity fallback answers, so a plain class never
 *   equals a primitive
 * - a class AZClass::equals overrides the fallback when present
 * - the identity fallback keeps the identity view/container rules, so boxed
 *   and naked views of a value container are never equal (value interfaces
 *   used as map keys have to be boxed; the corner case only surfaces when
 *   probing a hash table with a naked interface)
 *
 * @param lhs_impl the left instance implementation
 * @param lhs the left instance
 * @param rhs_impl the right instance implementation
 * @param rhs the right instance
 * @param flags equality mode flags (see AZ_PRIM_EQ_NAN_EQUAL)
 * @return 1 if equal, 0 if not
 */
unsigned int az_instance_is_equal (const AZImplementation *lhs_impl, const void *lhs, const AZImplementation *rhs_impl, const void *rhs, unsigned int flags);

/**
 * @brief Order two instances (only arithmetic primitives are orderable)
 *
 * The ordering relation, for user-level comparisons and constant folding:
 * - nulls are not orderable - AZ_NON_COMPARABLE is returned
 * - primitives order by value across types via az_primitive_compare: exact
 *   integer-to-floating comparison, IEEE semantics (+0 == -0) and NaN reported
 *   as AZ_NON_COMPARABLE (distinct from every ordering result)
 * - everything else (booleans, pointers, blocks, values, complex) is not
 *   orderable - AZ_NON_COMPARABLE is returned
 *
 * @param lhs_impl the left instance implementation
 * @param lhs the left instance
 * @param rhs_impl the right instance implementation
 * @param rhs the right instance
 * @return an AZPrimitiveOrder value, or AZ_NON_COMPARABLE when the instances
 *         are not orderable
 */
int az_instance_compare (const AZImplementation *lhs_impl, const void *lhs, const AZImplementation *rhs_impl, const void *rhs);

/**
 * @brief Hash an instance for equality-based hash tables
 *
 * The hash is a function of az_instance_is_equal: values that compare equal
 * always hash equal. Dispatch order:
 * - all nulls (untyped and typed) hash as one constant - they compare equal
 * - primitives hash by value via az_primitive_hash (5 == 5.0 == 5+0i; the
 *   result is also a valid identity hash - identical primitives are
 *   value-equal or both NaN, which fold together)
 * - a class AZClass::hash overrides the default when present (must stay in
 *   sync with AZClass::equals)
 * - the default is exactly parallel to az_instance_is_identical: boxed
 *   interfaces are dug into (the box presents (view impl, container)); boxed
 *   value containers hash the presented view, the value impl and the
 *   container data (empty containers hash the two impls only); value views
 *   hash their data (zero-sized values hash by view only); everything else -
 *   interface and reference views - hash the presented pointer. The seed is
 *   folded into every case; pass a constant for seed-independent hashes.
 *
 * @param impl the instance implementation
 * @param inst the instance
 * @param seed the hash seed
 * @return the hash
 */
uint64_t az_instance_hash (const AZImplementation *impl, const void *inst, uint64_t seed);

int64_t az_instance_serialize (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen);
/**
 * @brief writes a string representation of instance to the buffer
 * 
 * Returns the number of content bytes (excluding the terminating 0) needed for the full representation.
 * If dlen is less than required, the string is truncated.
 * Unless len is 0 or d is NULL, the terminating 0 is always written
 * 
 * @param impl type implementation
 * @param inst type instance
 * @param d destination buffer (may be NULL, nothing is written then)
 * @param dlen destination buffer size
 * @return the required length of the string (excluding the terminating '\0', may be bigger than dlen)
 */
int64_t az_instance_to_string (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t dlen);

/**
 * @brief get a newly allocated string representation of instance
 *
 * Convenience frontend to az_instance_to_string. To speed things up for the
 * normal case the instance is first rendered into a local buffer and copied,
 * only if the representation does not fit there an exact size buffer is
 * allocated and the instance is rendered again.
 *
 * @param impl type implementation
 * @param inst type instance
 * @return the newly allocated terminated string (free with free())
 */
uint8_t *az_instance_to_string_new (const AZImplementation *impl, void *inst);

/**
 * @brief Get the first interface of given type as naked interface
 * 
 * The search order is:
 * - the instance itself (if it is an interface of right type)
 * - all interfaces implemented by given class (self-interfaces)
 * - all sub-interfaces implemented by self-interfaces (recursively)
 * - all interfaces (first self-interfaces, then sub-interfaces) implemented by parent
 * As the same interface type may be implemented at different places, only the first will be returned.
 * Boxed interfaces and boxed values are transparently delegated.
 * 
 * @param impl The type implementation
 * @param inst The type instance
 * @param if_type The interface type
 * @param if_inst The output value for interface instance
 * @return The implementation of an interface
 */
const AZImplementation *az_instance_get_interface(const AZImplementation *impl, void *inst, unsigned int if_type, void **if_inst);
/**
 * @brief Get the first interface of given type as a boxed interface handle value, if boxing is possible, otherwise as naked interface
 *
 * The destination value receives the interface handle: a boxed interface
 * (AZ_BOXED_INTERFACE_IMPL + owned reference) when a box can own the container
 * lifecycle, or the naked view (interface implementation + borrowed instance).
 * The result may hold a reference and has to be cleared by the caller.
 *
 * A sub or same interface of a naked interface remains naked
 * The same interface of the boxed interface returns a reference to the same box
 * A subinterface of a boxed interface returns a new box
 * An interface of a value or reference container creates a new box
 * An interface of a plain block container remains naked (caller-managed lifetime)
 *
 * @param impl The type implementation
 * @param inst The type instance
 * @param if_type The interface type
 * @param dst The destination value for the interface handle (has to be cleared by the caller)
 * @return The implementation stored in dst (AZ_BOXED_INTERFACE_IMPL if boxed), or NULL if there is no such interface
 */
const AZImplementation *az_instance_get_interface_autobox(const AZImplementation *impl, void *inst, unsigned int if_type, AZValue *dst);

static inline const AZImplementation *
az_instance_get_interface_from_type (unsigned int type, void *inst, unsigned int if_type, void **if_inst)
{
	return az_instance_get_interface(AZ_IMPL_FROM_TYPE(type), inst, if_type, if_inst);
}

/**
 * @brief Get the signature typecode of an instance
 *
 * The generic instance-side signature query: dispatches through the class's
 * AZClassGenerics::get_signature (class-specific provenance - e.g. functions
 * answer with their declared signature). Instances of classes without generic
 * manipulation data have no signature.
 *
 * @param impl The type implementation
 * @param inst The type instance
 * @return the signature typecode, or 0 if the instance has no signature
 */
uint32_t az_instance_get_signature (const AZImplementation *impl, const void *inst);


/**
 * @brief Fallback to_string method
 *
 * Prints "Any" for pure Any, or "Instance of <class name> (<instance pointer>)" for subclasses.
 * The inst should not be NULL, use az_null_to_string for null instances.
 * Writes at most d_len bytes. Unless d == NULL or d_len == 0 the string is terminated with '\0'.
 *
 * @param impl an implementation
 * @param inst an instance
 * @param d the destination buffer (may be NULL, nothing is written then)
 * @param d_len the destination buffer length
 * @return the required length of the string (excluding the terminating '\0', may be bigger than d_len)
 */
int64_t az_any_to_string (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t d_len);
/**
 * @brief Prints typed or untyped null
 *
 * Writes at most d_len bytes. Unless d == NULL or d_len == 0 the string is terminated with '\0'.
 *
 * @param impl an implementation
 * @param inst an instance
 * @param d the destination buffer (may be NULL, nothing is written then)
 * @param d_len the destination buffer length
 * @return the required length of the string (excluding the terminating '\0', may be bigger than d_len)
 */
int64_t az_null_to_string (const AZImplementation *impl, void *inst, uint8_t *d, uint64_t d_len);

#ifdef __cplusplus
}
#endif

#endif
