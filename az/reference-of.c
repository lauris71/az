#define __AZ_REFERENCE_OF_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <arikkei/arikkei-strlib.h>

#include <az/private.h>
#include <az/properties.h>
#include <az/extend.h>
#include <az/signature.h>

#include <az/reference-of.h>

static unsigned int abstract_reference_of_type = 0;

/* ReferenceOf<T>: the generic family head. The marked parameter's interface
 * views propagate (the reference answers as the contained type provides); no
 * mapped parents - instantiations are never implicit subtypes of each other
 * (ReferenceOf<Dog> is not ReferenceOf<Animal>, nominally or at the signature
 * level), so the implicit signature serves overload keys and exact-
 * parameterization slot assignability only */
static const AZClassGenerics reference_of_generics = {
	.n_params = 1,
	.iface_from_params = 1,
};

static uint32_t reference_of_get_signature (const AZImplementation *impl, const void *inst);

/* One shared entry for all materialized instantiations: the class is not
 * parameterizable (the parameter is fixed in the class), but answers its
 * instance signature */
static const AZClassGenerics reference_of_instance_generics = {
	.get_signature = reference_of_get_signature,
};

static unsigned int reference_of_instance_generics_idx = 0;

static void
abstract_reference_of_class_init (AZClass *klass)
{
	klass->generic_idx = (uint16_t) az_register_generics (&reference_of_generics);
}

/* Composite types interned by full instance typecode (the type slot alone is not
 * unique - e.g. signature typecodes share the head class slot) */
typedef struct _ReferenceOfSubtype ReferenceOfSubtype;

struct _ReferenceOfSubtype {
	ReferenceOfSubtype *next;
	unsigned int instance_type;
	unsigned int type;
};

static unsigned int num_subtypes = 0;
static ReferenceOfSubtype **subtypes = NULL;

unsigned int
az_abstract_reference_of_get_type (void)
{
	unsigned int t = AZ_TYPE_READ(abstract_reference_of_type);
	if (t) return t;
	AZ_TYPES_LOCK();
	if (!abstract_reference_of_type) {
		az_register_type (&abstract_reference_of_type, (const uint8_t *) "ReferenceOf", AZ_TYPE_REFERENCE, sizeof (AZReferenceOfClass), sizeof (AZReferenceOf), AZ_FLAG_ABSTRACT,
			0, 0,
			abstract_reference_of_class_init, NULL, NULL);
	}
	t = abstract_reference_of_type;
	AZ_TYPES_UNLOCK();
	return t;
}

static void reference_of_class_init (AZReferenceOfClass *klass, uintptr_t instance_type);
static void reference_of_instance_init (AZReferenceOfClass *klass, AZReferenceOf *ref_of);
static void reference_of_instance_finalize (AZReferenceOfClass *klass, AZReferenceOf *ref_of);
/* AZClass implementation */
static int64_t reference_of_to_string (const AZImplementation* impl, void *instance, uint8_t *buf, uint64_t len);

unsigned int
az_reference_of_get_type (unsigned int instance_type)
{
	/* Values are embedded in place. Blocks are not wrapped: a block needs an
	 * initialization path with arbitrary arguments, which the composite cannot
	 * offer without a varargs minefield - a plain reference constructor is the
	 * clean answer for those */
	arikkei_return_val_if_fail (AZ_TYPE_IS_VALUE (instance_type), 0);
	AZ_TYPES_LOCK();
	unsigned int slot = AZ_TYPE_SLOT(instance_type);
	if (slot >= num_subtypes) {
		unsigned int new_size = (slot + 1 + 255) & 0xffffff00;
		ReferenceOfSubtype **nsubtypes = realloc (subtypes, new_size * sizeof (ReferenceOfSubtype *));
		if (!nsubtypes) {
			AZ_TYPES_UNLOCK();
			return 0;
		}
		subtypes = nsubtypes;
		memset (&subtypes[num_subtypes], 0, (new_size - num_subtypes) * sizeof (ReferenceOfSubtype *));
		num_subtypes = new_size;
	}
	ReferenceOfSubtype *entry = subtypes[slot];
	while (entry && entry->instance_type != instance_type) entry = entry->next;
	if (!entry) {
		entry = (ReferenceOfSubtype *) malloc (sizeof (ReferenceOfSubtype));
		if (!entry) {
			AZ_TYPES_UNLOCK();
			return 0;
		}
		entry->instance_type = instance_type;
		entry->type = 0;
		entry->next = subtypes[slot];
		subtypes[slot] = entry;
		/* The instance typecode is passed as data and resolved at class
		 * construction (sizes and name are derived there), so reserving the
		 * composite type does not force construction of the instance type */
		az_register_composite_type (&entry->type, (const uint8_t *) "ReferenceOf", AZ_TYPE_ABSTRACT_REFERENCE_OF, sizeof (AZReferenceOfClass), sizeof (AZReferenceOf), AZ_FLAG_FINAL,
			0, 0,
			(void (*) (AZClass *, void *)) reference_of_class_init,
			(void (*) (const AZImplementation *, void *)) reference_of_instance_init,
			(void (*) (const AZImplementation *, void *)) reference_of_instance_finalize,
			(void *) (uintptr_t) instance_type);
	}
	unsigned int type = entry->type;
	AZ_TYPES_UNLOCK();
	return type;
}

/*
 * Delegation: the reference answers interface/property queries and structural
 * enumeration on behalf of the contained value. inst may be NULL for
 * type-level queries (e.g. from az_type_implements); the contained instance is
 * only computed when inst is non-NULL.
 */

static unsigned int az_reference_of_delegate_idx = 0;

static const AZImplementation *
reference_of_delegate_get_interface (const AZClass *klass, const AZImplementation *impl, void *inst, unsigned int if_type, void **if_inst)
{
	const AZReferenceOfClass *ref_class = (const AZReferenceOfClass *) klass;
	AZClass *inst_class = AZ_CLASS_FROM_TYPE (ref_class->instance_type);
	void *sub_inst = (inst) ? az_reference_of_get_instance ((AZReferenceOfClass *) ref_class, (AZReferenceOf *) inst) : NULL;
	return az_instance_get_interface (&inst_class->impl, sub_inst, if_type, if_inst);
}

static int
reference_of_delegate_lookup_property (unsigned int type, const AZImplementation *impl, void *inst, const AZString *key, unsigned int *def_type, const AZImplementation **sub_impl, void **sub_inst)
{
	const AZReferenceOfClass *ref_class = (const AZReferenceOfClass *) AZ_CLASS_FROM_IMPL (impl);
	AZClass *inst_class = AZ_CLASS_FROM_TYPE (ref_class->instance_type);
	void *content_inst = (inst) ? az_reference_of_get_instance ((AZReferenceOfClass *) ref_class, (AZReferenceOf *) inst) : NULL;
	return az_lookup_property (0, &inst_class->impl, content_inst, key, def_type, sub_impl, sub_inst);
}

static int
reference_of_delegate_lookup_function (unsigned int type, const AZImplementation *impl, void *inst, const AZString *key, unsigned int sig_type, unsigned int *def_type, const AZImplementation **sub_impl, void **sub_inst)
{
	const AZReferenceOfClass *ref_class = (const AZReferenceOfClass *) AZ_CLASS_FROM_IMPL (impl);
	AZClass *inst_class = AZ_CLASS_FROM_TYPE (ref_class->instance_type);
	void *content_inst = (inst) ? az_reference_of_get_instance ((AZReferenceOfClass *) ref_class, (AZReferenceOf *) inst) : NULL;
	return az_lookup_function (0, &inst_class->impl, content_inst, key, sig_type, def_type, sub_impl, sub_inst);
}

static int
reference_of_delegate_foreach_property (unsigned int type, const AZImplementation *impl, void *inst, AZPropertyForeachFunc cb, void *data)
{
	const AZReferenceOfClass *ref_class = (const AZReferenceOfClass *) AZ_CLASS_FROM_IMPL (impl);
	AZClass *inst_class = AZ_CLASS_FROM_TYPE (ref_class->instance_type);
	void *sub_inst = (inst) ? az_reference_of_get_instance ((AZReferenceOfClass *) ref_class, (AZReferenceOf *) inst) : NULL;
	return az_foreach_property (0, &inst_class->impl, sub_inst, cb, data);
}

static int
reference_of_delegate_foreach_interface (unsigned int type, const AZImplementation *impl, void *inst, AZInterfaceForeachFunc cb, void *data)
{
	const AZReferenceOfClass *ref_class = (const AZReferenceOfClass *) AZ_CLASS_FROM_IMPL (impl);
	AZClass *inst_class = AZ_CLASS_FROM_TYPE (ref_class->instance_type);
	void *sub_inst = (inst) ? az_reference_of_get_instance ((AZReferenceOfClass *) ref_class, (AZReferenceOf *) inst) : NULL;
	return az_foreach_interface (0, &inst_class->impl, sub_inst, cb, data);
}

static const AZClassDelegate az_reference_of_delegate = {
	reference_of_delegate_get_interface,
	reference_of_delegate_lookup_property,
	reference_of_delegate_lookup_function,
	reference_of_delegate_foreach_property,
	reference_of_delegate_foreach_interface
};

static void
reference_of_class_init (AZReferenceOfClass *klass, uintptr_t instance_type)
{
	/* The class is under construction; deriving name and sizes may force the
	 * construction of the instance type (safe: the instance type cannot reference
	 * this composite by anything but typecode) */
	AZClass *inst_class = az_type_get_class ((unsigned int) instance_type);
	unsigned int len = (unsigned int) strlen ((const char *) inst_class->name);
	uint8_t *name = (uint8_t *) malloc (len + 12);
	snprintf ((char *) name, len + 12, "ReferenceOf%s", inst_class->name);
	((AZClass *) klass)->name = name;
	unsigned int pos = (sizeof (AZReferenceOf) + inst_class->alignment) & ~(inst_class->alignment);
	((AZClass *) klass)->instance_size = pos + inst_class->instance_size;
	if (inst_class->alignment > klass->reference_klass.klass.alignment) klass->reference_klass.klass.alignment = inst_class->alignment;
	/* The full instance typecode - a parameterized contained type (a signature)
	 * keeps its parameterization (the erasure would lose it) */
	klass->instance_type = (unsigned int) instance_type;
	klass->reference_klass.klass.to_string = reference_of_to_string;
	/* Answer interface/property queries and enumeration on behalf of the contained value */
	if (!az_reference_of_delegate_idx) az_reference_of_delegate_idx = az_register_delegate (&az_reference_of_delegate);
	klass->reference_klass.klass.delegate_idx = az_reference_of_delegate_idx;
	/* The implicit signature ReferenceOf<T> is the class's companion: the
	 * signature-level views and the instance signature query answer through it
	 * (set before publish, az_type_set_companion contract) */
	uint32_t param = (uint32_t) instance_type;
	uint32_t sig = az_signature_get_type (AZ_TYPE_ABSTRACT_REFERENCE_OF, 0, 1, &param);
	if (sig) az_type_set_companion (((AZClass *) klass)->impl.type, sig);
	if (!reference_of_instance_generics_idx) reference_of_instance_generics_idx = az_register_generics (&reference_of_instance_generics);
	((AZClass *) klass)->generic_idx = (uint16_t) reference_of_instance_generics_idx;
}

static void
reference_of_instance_init (AZReferenceOfClass *klass, AZReferenceOf *ref_of)
{
	az_instance_init_by_type (az_reference_of_get_instance (klass, ref_of), klass->instance_type);
}

static void
reference_of_instance_finalize (AZReferenceOfClass *klass, AZReferenceOf *ref_of)
{
	az_instance_finalize_by_type (az_reference_of_get_instance (klass, ref_of), klass->instance_type);
}

/* The instantiation's implicit signature (the class's companion) */
static uint32_t
reference_of_get_signature (const AZImplementation *impl, const void *inst)
{
	return az_type_get_companion (AZ_IMPL_TYPE (impl));
}

static int64_t
reference_of_to_string (const AZImplementation* impl, void *instance, uint8_t *buf, uint64_t len)
{
	AZReferenceOfClass *ref_class = (AZReferenceOfClass *) impl;
	AZClass* inst_class = AZ_CLASS_FROM_TYPE(ref_class->instance_type);
	unsigned int pos;
	/* Nothing is written when destination is NULL */
	if (!buf) len = 0;
	pos = arikkei_memcpy_str (buf, len, (const uint8_t *) "Reference of ");
	pos += arikkei_memcpy_str (buf + pos, (len > pos) ? len - pos : 0, inst_class->name);
	pos += arikkei_memcpy_str (buf + pos, (len > pos) ? len - pos : 0, (const uint8_t *) " (");
	pos += az_instance_to_string (&inst_class->impl, az_reference_of_get_instance (ref_class, instance), buf + pos, (len > pos) ? len - pos : 0);
	pos += arikkei_memcpy_str (buf + pos, (len > pos) ? len - pos : 0, (const uint8_t *) ")");
	if (buf && (pos < len)) buf[pos] = 0;
	return pos;
}

AZReferenceOf *
az_reference_of_new (unsigned int inst_type)
{
	return az_instance_new (AZ_TYPE_REFERENCE_OF (inst_type));
}

AZReferenceOf *
az_reference_of_new_value (unsigned int inst_type, const AZValue *value)
{
	/* Bitwise copy of a value instance; block handles are pointers to
	 * elsewhere-owned instances, so blocks are initialized in place instead */
	arikkei_return_val_if_fail (AZ_TYPE_IS_VALUE (inst_type), NULL);
	unsigned int type = AZ_TYPE_REFERENCE_OF (inst_type);
	AZReferenceOf *ref = (AZReferenceOf *) az_instance_new (type);
	memcpy (az_reference_of_get_instance ((AZReferenceOfClass *) AZ_CLASS_FROM_TYPE(type), ref), value, AZ_CLASS_FROM_TYPE(inst_type)->instance_size);
	return ref;
}
