#ifndef __AZ_PROPERTIES_H__
#define __AZ_PROPERTIES_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016-2026
*/

#include <stdint.h>

#include <az/class.h>
#include <az/value.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Property access
 *
 * Properties are class members, but access goes through an implementation and
 * optionally an instance - the class is always derived from the implementation
 * (AZ_CLASS_FROM_IMPL), and an implementation is either the class itself or an
 * interface implementation whose class is known. A class-level query therefore
 * simply passes the class implementation (&klass->impl) with a NULL instance.
 *
 * This is the common user-level API: looking up properties and reading,
 * writing and enumerating them. The property specification used during class
 * construction lives in az/field.h.
 *
 * Null/zero rules used throughout this header:
 * - type may be 0 - it is then derived from impl/inst (the instance's inherent
 *   signature, else AZ_IMPL_TYPE(impl))
 * - impl is never NULL (except where explicitly noted as optional)
 * - inst may be NULL - class and implementation storage properties are served
 *   without an instance
 * - key is never NULL
 * - out-parameters (def, dst_impl, dst_val, prop_impl, prop_val) are never NULL
 * - optional out-parameters are named and documented as such
 */

/**
 * @brief The defining location of a property
 *
 * The lookup result: where a property is defined and through which
 * implementation/instance pair it is accessed. Passed back to the fetch and
 * store functions to read or write the property value. The type is
 * predeclared in az/az.h.
 */
struct _AZPropertyDef {
	/**
	 * The defining type as parameterized by the query (a collection property
	 * of a hash-map<string,int32> query answers collection<int32>); the
	 * property specification is
	 * az_type_get_head_class(def_type)->props_self[the property index]
	 */
	unsigned int def_type;
	/**
	 * The actual implementation to access the property through: either the
	 * queried impl or the interface sub-implementation carrying the property.
	 * NULL only when the queried impl is NULL.
	 */
	const AZImplementation *sub_impl;
	/**
	 * The actual instance to access the property through: either the queried
	 * inst or an interface sub-instance. NULL for class/implementation level
	 * queries.
	 */
	void *sub_inst;
};

/**
 * @brief Property enumeration callback
 *
 * @param def the defining location of the property (never NULL)
 * @param prop_idx the property index within the defining class
 * @param data user data passed to the callback
 * @return AZ_OK to continue, a positive value to stop the enumeration, or a
 *         negative error code to abort it
 */
typedef int (*AZPropertyForeachFunc) (const AZPropertyDef *def, unsigned int prop_idx, void *data);
/**
 * @brief Interface enumeration callback
 *
 * @param iface_impl the resolved interface implementation (never NULL)
 * @param iface_inst the resolved interface instance (NULL for type-level calls)
 * @param if_type the interface typecode
 * @param level the depth in the interface tree (0 for direct interfaces)
 * @param data user data passed to the callback
 * @return AZ_OK to continue, a positive value to stop the enumeration, or a
 *         negative error code to abort it
 */
typedef int (*AZInterfaceForeachFunc) (const AZImplementation *iface_impl, void *iface_inst, unsigned int if_type, unsigned int level, void *data);

/**
 * @brief Find a property by name
 *
 * Searches class and interface definitions recursively for a property.
 * The order is class->interface[0]->superinterfaces->interface[1]...->superclasses
 * If the return value is >= 0, the property specification is
 * az_type_get_head_class(def->def_type)->props_self[the return value].
 *
 * The class is derived from the implementation (AZ_CLASS_FROM_IMPL): a class
 * implementation searches its own class, an interface implementation searches
 * the interface class.
 *
 * @param type the query typecode (0 - derived from impl/inst)
 * @param impl the type implementation - the class implementation for class-level queries (never NULL)
 * @param inst the type instance (NULL - class/implementation level queries)
 * @param key the property name (never NULL)
 * @param def result: the defining location (never NULL; all members set on success)
 * @return the property index in the defining class (>= 0), or a negative error
 *         code (AZ_NO_SUCH_PROPERTY when there is no such property)
 */
int az_lookup_property (unsigned int type, const AZImplementation *impl, void *inst, const AZString *key, AZPropertyDef *def);
/**
 * @brief Find a callable property (function or method) by name and call signature
 *
 * Same walk as az_lookup_property, but matches only function-valued properties
 * whose signature can serve the requested call shape (is_callable_as). For
 * hidden-receiver slots (methods with a bound receiver parameter) the request
 * excludes the receiver; for generic templates the request carries the
 * specialized types.
 *
 * @param type the query typecode (0 - derived from impl/inst)
 * @param impl the type implementation (never NULL)
 * @param inst the type instance (NULL - class/implementation level queries)
 * @param key the property name (never NULL)
 * @param sig_type the requested call signature typecode (never 0 - a zero
 *        typecode is rejected with AZ_NULL_VALUE)
 * @param def result: the defining location (never NULL; all members set on success)
 * @return the property index in the defining class (>= 0), or a negative error
 *         code (AZ_NO_SUCH_PROPERTY when there is no match)
 */
int az_lookup_function (unsigned int type, const AZImplementation *impl, void *inst, const AZString *key, unsigned int sig_type, AZPropertyDef *def);
/**
 * @brief Iterate over all visible properties of an instance or type
 *
 * Enumerates the properties in lookup order: own properties, then interface
 * properties (recursively), then the parent class. The callback receives the
 * defining location (the base instance or one of the interface views; inst
 * locations are NULL for type-level calls). A property belongs to an interface
 * iff its def->sub_impl/sub_inst matches that interface view from
 * az_foreach_interface.
 *
 * Duplicates are not suppressed: a property reachable by multiple paths is
 * reported once per path, with the respective location.
 *
 * @param type the query typecode (0 - derived from impl/inst)
 * @param impl the implementation (and class) to enumerate (never NULL)
 * @param inst the instance (NULL - type-level enumeration)
 * @param cb the callback (never NULL)
 * @param data user data passed to the callback (may be NULL)
 * @return AZ_OK if the enumeration ran to completion, the callback's positive stop token, or the negative error code
 */
int az_foreach_property (unsigned int type, const AZImplementation *impl, void *inst, AZPropertyForeachFunc cb, void *data);
/**
 * @brief Iterate over all visible interfaces of an instance or type
 *
 * Enumerates the interface tree in pre-order: direct interfaces (level 0),
 * then under each its declared sub-interfaces and super-interfaces (increasing
 * levels). The callback receives the resolved interface view
 * (iface_impl/iface_inst; inst locations are NULL for type-level calls).
 * Super-interfaces share the impl/inst of the sub-interface (offset 0).
 * The same interface type may appear multiple times through different paths;
 * the occurrences are distinguished by their locations.
 *
 * @param type the query typecode (0 - derived from impl/inst)
 * @param impl the implementation (and class) to enumerate (never NULL)
 * @param inst the instance (NULL - type-level enumeration)
 * @param cb the callback (never NULL)
 * @param data user data passed to the callback (may be NULL)
 * @return AZ_OK if the enumeration ran to completion, the callback's positive stop token, or the negative error code
 */
int az_foreach_interface (unsigned int type, const AZImplementation *impl, void *inst, AZInterfaceForeachFunc cb, void *data);

/**
 * @brief Get a property value by name
 *
 * Looks up the property (az_lookup_property) and fetches its value (the
 * az_get_property_by_id presentation).
 *
 * @param type the query typecode (0 - derived from impl/inst)
 * @param impl the type implementation (never NULL)
 * @param inst the type instance (NULL - class/implementation level queries)
 * @param key the property name (never NULL)
 * @param dst_impl result: the value implementation (never NULL; NULL value answer only for empty static slots)
 * @param dst_val result: the value (never NULL)
 * @param dst_size the available result size in bytes (values larger than this are autoboxed)
 * @return AZ_OK or a negative error code
 */
int az_get_property_by_key (unsigned int type, const AZImplementation *impl, void *inst, const uint8_t *key, const AZImplementation **dst_impl, AZValue *dst_val, unsigned int dst_size);
/**
 * @brief Get a callable property value by name and call signature
 *
 * Looks up the property (az_lookup_function) and fetches it as a callable:
 * hidden-receiver slots come back as specialized-method adapters and generic
 * templates with their signature specialized against the defining type (the
 * az_get_property_by_id presentation).
 *
 * @param type the query typecode (0 - derived from impl/inst)
 * @param impl the type implementation (never NULL)
 * @param inst the type instance (NULL - class/implementation level queries)
 * @param key the property name (never NULL)
 * @param sig_type the requested call signature typecode (never 0 - a zero
 *        typecode is rejected with AZ_NULL_VALUE)
 * @param dst_impl result: the callable implementation (never NULL)
 * @param dst_val result: the callable value (never NULL)
 * @param dst_size the available result size in bytes (must fit an AZSpecializedMethod, i.e. sizeof(AZValue))
 * @return AZ_OK or a negative error code
 */
int az_get_function_by_key (unsigned int type, const AZImplementation *impl, void *inst, const uint8_t *key, unsigned int sig_type, const AZImplementation **dst_impl, AZValue *dst_val, unsigned int dst_size);
/**
 * @brief Set a property value by name
 *
 * Looks up the property (az_lookup_property) and stores the value (the
 * az_set_property_by_id contract). The value must be assignable to the
 * property type; no automatic conversions are performed. Setting an instance
 * property to a function value replaces the stored callable.
 *
 * @param type the query typecode (0 - derived from impl/inst)
 * @param impl the type implementation (never NULL)
 * @param inst the type instance (NULL is valid only when the property has no instance storage)
 * @param key the property name (never NULL)
 * @param prop_impl the value implementation (NULL - store a typed null of prop_inst's type; both NULL stores an untyped null)
 * @param prop_inst the value instance (NULL - store a typed null)
 * @return AZ_OK or a negative error code
 */
int az_set_property_by_key (unsigned int type, const AZImplementation *impl, void *inst, const uint8_t *key, const AZImplementation *prop_impl, void *prop_inst);

/**
 * @brief Fetch a property value by its lookup result
 *
 * This is the most generic method that can retrieve any kind of property given
 * the defining location and the property index. The normal order of execution
 * is to first call az_lookup_property/az_lookup_function and, if the property
 * is found, pass its result here.
 *
 * The implementation determines which property specifications can be served:
 * - a class implementation (AZ_IMPL_IS_CLASS) provides class and instance
 *   storage only
 * - an interface implementation (the class is AZ_CLASS_FROM_IMPL(def->sub_impl))
 *   additionally provides implementation storage
 *
 * Function-valued properties are presented as callables: hidden-receiver slots
 * (methods with a bound receiver parameter) come back as specialized-method
 * adapters, and generic templates with their signature specialized against
 * def->def_type (the substitution source).
 *
 * @param query_type the queried typecode - the hidden receiver bound into adapter values (0 - falls back to def->def_type)
 * @param def the defining location from the lookup (never NULL)
 * @param id the property index in the defining class (>= 0, from the lookup)
 * @param prop_impl result: the value implementation (never NULL; may answer NULL only for an empty static slot)
 * @param prop_val result: the value (never NULL)
 * @param val_size the available result size in bytes (values larger than this are autoboxed)
 * @return AZ_OK or a negative error code
 */
int az_get_property_by_id (unsigned int query_type, const AZPropertyDef *def, unsigned int id, const AZImplementation **prop_impl, AZValue *prop_val, unsigned int val_size);
/**
 * @brief Store a property value by its lookup result
 *
 * The value must be assignable to the specialized property type
 * (az_type_specialize of the property type against def->def_type); no
 * automatic conversions are performed. A final property answers
 * AZ_VALUE_IS_FINAL and a property without write access answers
 * AZ_VALUE_NOT_WRITABLE.
 *
 * @param def the defining location from the lookup (never NULL)
 * @param id the property index in the defining class (>= 0, from the lookup)
 * @param prop_impl the value implementation (NULL - store a typed null of prop_inst's type; both NULL stores an untyped null)
 * @param prop_inst the value instance (NULL - store a typed null)
 * @return AZ_OK or a negative error code
 */
int az_set_property_by_id (const AZPropertyDef *def, unsigned int id, const AZImplementation *prop_impl, void *prop_inst);

#ifdef __cplusplus
};
#endif

#endif
