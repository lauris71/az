#define __AZ_PRIVATE_C__

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <arikkei/arikkei-utils.h>

#include <az/base.h>
#include <az/class.h>
#include <az/extend.h>
#include <az/interface.h>

#include "private.h"

#if defined(AZ_GLOBALS_STATIC) || defined(AZ_GLOBALS_MULTI_THREAD)
	#include <arikkei/arikkei-threads.h>
#endif

/* Index 0 is the default (malloc/free) allocator */
const AZInstanceAllocator *az_allocators[AZ_MAX_CLASS_ALLOCATORS] = { NULL };
static unsigned int az_num_allocators = 1;

unsigned int
az_register_allocator (const AZInstanceAllocator *allocator)
{
	/* Library internal - a failure here is a programming error */
	assert (allocator != NULL);
	assert (az_num_allocators < AZ_MAX_CLASS_ALLOCATORS);
	unsigned int idx = az_num_allocators++;
	az_allocators[idx] = allocator;
	return idx;
}

/* Index 0 is reserved (no generics) */
const AZClassGenerics *az_generics[AZ_MAX_CLASS_GENERICS] = { NULL };
static unsigned int az_num_generics = 1;

unsigned int
az_register_generics (const AZClassGenerics *generics)
{
	/* Library internal - a failure here is a programming error */
	assert (generics != NULL);
	assert (az_num_generics < AZ_MAX_CLASS_GENERICS);
	unsigned int idx = az_num_generics++;
	az_generics[idx] = generics;
	return idx;
}

/* Index 0 is the default (no delegation) */
const AZClassDelegate *az_delegates[AZ_MAX_CLASS_DELEGATES] = { NULL };
static unsigned int az_num_delegates = 1;

unsigned int
az_register_delegate (const AZClassDelegate *delegate)
{
	/* Library internal - a failure here is a programming error */
	assert (delegate != NULL);
	assert (az_num_delegates < AZ_MAX_CLASS_DELEGATES);
	unsigned int idx = az_num_delegates++;
	az_delegates[idx] = delegate;
	return idx;
}

/*
 * Type slots hold one of:
 * - NULL - type not registered
 * - tagged (LSB set) pointer to AZTypeDescriptor - typecode reserved, class not yet constructed
 * - pointer to AZClass - fully constructed and published class
 *
 * Registration reserves the typecode immediately (descriptor in the slot); the class
 * is constructed eagerly for top-level registrations (and interfaces), or lazily by
 * az_type_get_class for registrations nested inside another class construction. This
 * makes class construction order independent of the registration entry point:
 * property/signature references are satisfied by the typecode alone, and the only
 * construction-forcing relations are extends/implements, which form a DAG in any
 * valid type graph (true cycles are detected and reported).
 */

struct _AZTypeDescriptor {
	/* Full typecode */
	uint32_t type;
	const uint8_t *name;
	uint32_t parent_type;
	uint32_t class_size;
	uint32_t instance_size;
	uint32_t flags;
	uint32_t n_ifaces_self;
	uint32_t n_props_self;
	void (*class_init) (AZClass *);
	void (*class_init_ex) (AZClass *, void *);
	void *data;
	void (*instance_init) (const AZImplementation *, void *);
	void (*instance_finalize) (const AZImplementation *, void *);
	/* Interfaces */
	uint32_t implementation_size;
	void (*implementation_init) (AZImplementation *);
	/* Construction is in progress (circular construction detection) */
	uint32_t constructing;
};

/*
 * The initial table capacity. The static initial table is the wrapper itself:
 * its inline array is sized to the real capacity (slots[1] would make reads at
 * idx > 0 formally undefined and lets aggressive compilers fold bounds away).
 */
#define AZ_TYPE_INITIAL_SIZE (AZ_NUM_BASE_TYPES + 32)

#if defined(AZ_GLOBALS_STATIC)
	static mtx_t mutex;
	/* The storage matches the AZTypeTable layout: header + inline slots */
	static struct {
		uint32_t n_allocated;
		uint32_t _reserved;
		AZTypeTableEntry slots[AZ_MAX_TYPES];
	} az_static_table = { AZ_MAX_TYPES, 0 };
	_Atomic unsigned int az_num_types = 0;
	#define REGISTRY_LOCK() mtx_lock(&mutex)
	#define REGISTRY_UNLOCK() mtx_unlock(&mutex)
	static inline void ensure_type (void) {
		/* Library internal - a failure here is a programming error */
		assert (az_num_types < AZ_MAX_TYPES);
	}
#elif defined(AZ_GLOBALS_SINGLE_THREAD)
	static struct {
		uint32_t n_allocated;
		uint32_t _reserved;
		AZTypeTableEntry slots[AZ_TYPE_INITIAL_SIZE];
	} az_static_table = { AZ_TYPE_INITIAL_SIZE, 0 };
	unsigned int az_num_types = 0;
	#define REGISTRY_LOCK()
	#define REGISTRY_UNLOCK()
#elif defined(AZ_GLOBALS_MULTI_THREAD)
	static mtx_t mutex;
	static struct {
		uint32_t n_allocated;
		uint32_t _reserved;
		AZTypeTableEntry slots[AZ_TYPE_INITIAL_SIZE];
	} az_static_table = { AZ_TYPE_INITIAL_SIZE, 0 };
	static unsigned int az_num_types = 0;
	#define REGISTRY_LOCK() mtx_lock(&mutex)
	#define REGISTRY_UNLOCK() mtx_unlock(&mutex)
	/* Abandoned tables are never freed during the run (bounded: doubling growth) */
	typedef struct _AZTypeTableGarbage AZTypeTableGarbage;
	struct _AZTypeTableGarbage { AZTypeTableGarbage *next; AZTypeTable *table; };
	static AZTypeTableGarbage *az_type_garbage = NULL;
#endif

#define AZ_INITIAL_TABLE ((AZTypeTable *) &az_static_table)

/* The live table; growth installs a new table and abandons the old one (see types.h) */
_Atomic(AZTypeTable *) az_type_table = AZ_INITIAL_TABLE;

#if defined(AZ_GLOBALS_SINGLE_THREAD) || defined(AZ_GLOBALS_MULTI_THREAD)
/* The registry lock is held by the caller (MT), or there are no threads (ST) */
static void
table_grow (void)
{
	AZTypeTable *tbl = atomic_load_explicit (&az_type_table, memory_order_relaxed);
	unsigned int new_allocated = tbl->n_allocated * 2;
	AZTypeTable *new_tbl = (AZTypeTable *) calloc (1, sizeof (AZTypeTable) + new_allocated * sizeof (AZTypeTableEntry));
	new_tbl->n_allocated = new_allocated;
	memcpy (new_tbl->slots, tbl->slots, tbl->n_allocated * sizeof (AZTypeTableEntry));
	/* Release: an acquire reader either sees the old snapshot or the new table */
	atomic_store_explicit (&az_type_table, new_tbl, memory_order_release);
	if (tbl != AZ_INITIAL_TABLE) {
#if defined(AZ_GLOBALS_MULTI_THREAD)
		/* Abandon: readers may still hold the old snapshot */
		AZTypeTableGarbage *g = (AZTypeTableGarbage *) malloc (sizeof (AZTypeTableGarbage));
		g->table = tbl;
		g->next = az_type_garbage;
		az_type_garbage = g;
#else
		free (tbl);
#endif
	}
}

static inline void
ensure_type (void)
{
	AZTypeTable *tbl = atomic_load_explicit (&az_type_table, memory_order_relaxed);
	if (az_num_types >= tbl->n_allocated) table_grow ();
}
#endif

static inline AZTypeTable *
table_live (void)
{
	return atomic_load_explicit (&az_type_table, memory_order_acquire);
}

static inline uintptr_t
slot_load (unsigned int idx)
{
	return atomic_load_explicit (&table_live()->slots[idx].klass, memory_order_acquire);
}

static inline void
slot_store (unsigned int idx, uintptr_t p)
{
	atomic_store_explicit (&table_live()->slots[idx].klass, p, memory_order_release);
}

/* Number of in-flight class construction frames (the registry lock is held) */
static unsigned int az_construction_depth = 0;

void
az_globals_init (void)
{
	if (az_num_types) return;

#if defined(AZ_GLOBALS_STATIC)
	/* Fixed-length array is zero-initialized statically */
	mtx_init(&mutex, mtx_plain | mtx_recursive);
#elif defined(AZ_GLOBALS_SINGLE_THREAD)
	/* The static initial table is already installed (slots empty: NULL klass = not registered) */
#elif defined(AZ_GLOBALS_MULTI_THREAD)
	mtx_init(&mutex, mtx_plain | mtx_recursive);
#endif

	az_num_types = AZ_NUM_BASE_TYPES;
}

void
az_class_publish (AZClass *klass)
{
	unsigned int idx = AZ_TYPE_SLOT(klass->impl.type);
#ifdef AZ_SAFETY_CHECKS
	/* The typecode CONSTRUCT bit is the coarse gate for the by-type entry points
	 * (az_instance_init_by_type/az_instance_finalize_by_type): any class-level
	 * construction work must be visible in the typecode (the reverse is allowed -
	 * the typecode bit is inherited and thus a conservative superset) */
	arikkei_return_if_fail (!(klass->impl.flags & (AZ_INIT_WORK_MASK | AZ_FINALIZE_WORK_MASK | AZ_FLAG_ZERO_MEMORY)) || AZ_TYPE_HAS_CONSTRUCT(klass->impl.type));
#endif
#if defined(AZ_GLOBALS_MULTI_THREAD)
	mtx_lock(&mutex);
#endif
#ifdef AZ_SAFETY_CHECKS
	uintptr_t old = slot_load (idx);
	/* The slot may be empty, hold this class, or hold the descriptor of the class under construction */
	arikkei_return_if_fail (!old || (old == (uintptr_t) klass) || (old & 1));
#endif
	/* Write-before-publish: static classes (az_class_new_with_value) never pass
	 * through az_type_reserve, so the parent typecode is (re)written here too.
	 * head_type is the companion slot (§6): zeroed at reservation, set at class
	 * construction - publishing must not clobber it */
	AZTypeTable *tbl = table_live();
	tbl->slots[idx].parent_type = klass->parent ? klass->parent->impl.type : 0;
	/* Release store pairs with the acquire load in the AZ_CLASS_FROM_TYPE fast path */
	slot_store (idx, (uintptr_t) klass);
#if defined(AZ_GLOBALS_MULTI_THREAD)
	mtx_unlock(&mutex);
#endif
}

void
az_type_set_companion (unsigned int type, unsigned int companion)
{
	/* Write-before-publish (see the declaration): construction serializes the
	 * writers, and the klass acquire-load in az_type_get_companion orders the
	 * read, so the field needs no lock of its own */
	AZTypeTable *tbl = table_live();
	tbl->slots[AZ_TYPE_SLOT(type)].head_type = companion;
}

/* The registry lock is held by the caller */
static uint32_t
canonical_typecode (unsigned int type)
{
	if (!type) return 0;
	uintptr_t p = slot_load (AZ_TYPE_SLOT(type));
	if (!p) return type;
	if (p & 1) return ((AZTypeDescriptor *) (p & ~(uintptr_t) 1))->type;
	return ((AZClass *) p)->impl.type;
}

/* The registry lock is held by the caller */
static AZTypeDescriptor *
az_type_reserve (unsigned int *type, const unsigned char *name, unsigned int parent_type, unsigned int class_size, unsigned int instance_size, unsigned int flags,
	unsigned int n_interfaces_self, unsigned int n_properties_self,
	void (*class_init) (AZClass *), void (*class_init_ex) (AZClass *, void *), void *data,
	void (*instance_init) (const AZImplementation *, void *),
	void (*instance_finalize) (const AZImplementation *, void *),
	unsigned int implementation_size, void (*implementation_init) (AZImplementation *))
{
#ifdef AZ_SAFETY_CHECKS
	/* Registration is plain-typecode only: signatures are interned, never registered */
	arikkei_return_val_if_fail (!(parent_type & AZ_FLAG_SIGNATURE), NULL);
	arikkei_return_val_if_fail (!(flags & AZ_FLAG_SIGNATURE), NULL);
#endif
	if ((flags & AZ_FLAG_ZERO_MEMORY) || (flags & AZ_FLAG_HAS_DEFAULT) || n_interfaces_self || instance_init || instance_finalize) {
		flags |= AZ_FLAG_CONSTRUCT;
	}
	ensure_type();
	unsigned int idx = az_num_types++;
	/* The typecode inherits the parent typecode flags plus the registration flags */
	/* (AZ_FLAG_ABSTRACT/AZ_FLAG_BOXED are class flags and never enter the typecode) */
	uint32_t typecode = idx | ((parent_type | flags) & ~AZ_TYPE_MASK);
	AZTypeDescriptor *desc = (AZTypeDescriptor *) calloc (1, sizeof (AZTypeDescriptor));
	desc->type = typecode;
	desc->name = name;
	desc->parent_type = parent_type;
	desc->class_size = class_size;
	desc->instance_size = instance_size;
	desc->flags = flags;
	desc->n_ifaces_self = n_interfaces_self;
	desc->n_props_self = n_properties_self;
	desc->class_init = class_init;
	desc->class_init_ex = class_init_ex;
	desc->data = data;
	desc->instance_init = instance_init;
	desc->instance_finalize = instance_finalize;
	desc->implementation_size = implementation_size;
	desc->implementation_init = implementation_init;
	/* The entry is write-before-publish: parent_type is set before the descriptor
	 * word is released, so a lock-free reader that sees the slot sees the parent */
	AZTypeTable *tbl = table_live();
	tbl->slots[idx].parent_type = canonical_typecode (parent_type);
	tbl->slots[idx].head_type = 0;
	/* The descriptor has to be in the slot before the typecode is published: a thread
	 * that sees the typecode is guaranteed to see the descriptor */
	slot_store (idx, (uintptr_t) desc | 1);
	/* The typecode is published before construction so it is available for circular
	 * type references in class constructors */
	atomic_store_explicit((_Atomic unsigned int *)type, typecode, memory_order_release);
	return desc;
}

static void
az_class_set_num_interfaces (AZClass *klass, unsigned int n_ifaces)
{
	arikkei_return_if_fail (n_ifaces <= UINT8_MAX);
	klass->n_ifaces_self = n_ifaces;
	if (n_ifaces > 2) {
		/* Temporary storage for the declarations; az_class_post_init either
		 * reuses it as the full interface list or frees it again */
		klass->ifaces_all = (AZIFEntry *) malloc(n_ifaces * sizeof(AZIFEntry));
#ifdef VERBOSE
		static unsigned int n_allocations = 0, allocated = 0;
		n_allocations += 1;
		allocated += n_ifaces;
		fprintf(stderr, "az_class_set_num_interfaces(): Allocated %u (%u %u)\n", n_ifaces, n_allocations, allocated);
#endif
#ifdef AZ_SAFETY_CHECKS
        memset (klass->ifaces_all, 0, n_ifaces * sizeof (AZIFEntry));
#endif
	} else {
#ifdef AZ_SAFETY_CHECKS
        memset (klass->ifaces, 0, n_ifaces * sizeof (AZIFEntry));
#endif
	}
}

/* The registry lock is held by the caller */
static AZClass *
az_type_construct (AZTypeDescriptor *desc)
{
	if (desc->constructing) {
		fprintf (stderr, "az_type_construct: circular class construction involving type 0x%08x (%s)\n",
			desc->type, (const char *) desc->name);
		return NULL;
	}
	desc->constructing = 1;
	az_construction_depth += 1;
	/* az_class_new force-constructs the parent class */
	AZClass *klass = az_class_new (desc->name, desc->parent_type, desc->class_size, desc->instance_size, desc->flags,
		desc->instance_init, desc->instance_finalize);
	if (klass) {
		klass->impl.type = desc->type;
		if (AZ_CLASS_IS_INTERFACE(klass)) {
			AZInterfaceClass *if_klass = (AZInterfaceClass *) klass;
			if_klass->implementation_size = desc->implementation_size;
			if_klass->implementation_init = desc->implementation_init;
		}
		if (desc->n_ifaces_self) az_class_set_num_interfaces (klass, desc->n_ifaces_self);
		if (desc->n_props_self) {
			//az_class_set_num_properties (klass, desc->n_props_self);
			klass->n_props_self = desc->n_props_self;
			klass->props_self = (AZField *) calloc (desc->n_props_self, sizeof (AZField));
		}
		if (desc->class_init) desc->class_init (klass);
		if (desc->class_init_ex) desc->class_init_ex (klass, desc->data);
		az_class_post_init (klass);
		az_class_publish (klass);
		free (desc);
	} else {
		desc->constructing = 0;
	}
	az_construction_depth -= 1;
	return klass;
}

AZClass *
az_type_register_internal (unsigned int *type, const unsigned char *name, unsigned int parent_type, unsigned int class_size, unsigned int instance_size, unsigned int flags,
	unsigned int n_interfaces_self, unsigned int n_properties_self,
	void (*class_init) (AZClass *), void (*class_init_ex) (AZClass *, void *), void *data,
	void (*instance_init) (const AZImplementation *, void *),
	void (*instance_finalize) (const AZImplementation *, void *),
	unsigned int implementation_size, void (*implementation_init) (AZImplementation *),
	unsigned int force_construct)
{
	AZClass *klass = NULL;
	REGISTRY_LOCK();
	AZTypeDescriptor *desc = az_type_reserve (type, name, parent_type, class_size, instance_size, flags,
		n_interfaces_self, n_properties_self,
		class_init, class_init_ex, data,
		instance_init, instance_finalize,
		implementation_size, implementation_init);
	/* Top-level registrations (and interfaces) construct eagerly, nested ones are deferred */
	if (desc && (force_construct || !az_construction_depth)) {
		klass = az_type_construct (desc);
	}
	REGISTRY_UNLOCK();
	return klass;
}

unsigned int
az_type_get_count (void)
{
#if defined(AZ_GLOBALS_SINGLE_THREAD)
	if (!az_num_types) az_init ();
#endif
	REGISTRY_LOCK();
	unsigned int count = az_num_types;
	REGISTRY_UNLOCK();
	return count;
}

AZClass *
az_type_get_class (unsigned int type)
{
	if (type & AZ_FLAG_SIGNATURE) return az_type_get_head_class (type);
#if defined(AZ_GLOBALS_SINGLE_THREAD)
	if (!az_num_types) az_init ();
#endif
	AZClass *klass = NULL;
	REGISTRY_LOCK();
	AZTypeTable *tbl = table_live();
	uintptr_t p = 0;
	if (AZ_TYPE_SLOT(type) < tbl->n_allocated) p = slot_load (AZ_TYPE_SLOT(type));
	if (p & 1) {
		/* Reserved but not yet constructed: construct on demand */
		klass = az_type_construct ((AZTypeDescriptor *) (p & ~(uintptr_t) 1));
	} else {
		klass = (AZClass *) p;
	}
	REGISTRY_UNLOCK();
#ifdef AZ_SAFETY_CHECKS
	arikkei_return_val_if_fail (AZ_TYPE_SLOT(type) < tbl->n_allocated, NULL);
#endif
	return klass;
}

#if defined(AZ_GLOBALS_MULTI_THREAD)
unsigned int
az_type_is_valid (uint32_t type)
#else
unsigned int
az_type_is_valid_deferred (uint32_t type)
#endif
{
	unsigned int valid = 0;
	if (type & AZ_FLAG_SIGNATURE) return az_signature_from_type (type) != NULL;
	unsigned int idx = AZ_TYPE_SLOT(type);
	REGISTRY_LOCK();
	uintptr_t p = 0;
	AZTypeTable *tbl = table_live();
	if (idx && (idx < tbl->n_allocated)) p = slot_load (idx);
	if (p & 1) {
		valid = (((AZTypeDescriptor *) (p & ~(uintptr_t) 1))->type == type);
	} else if (p) {
		AZClass *klass = (AZClass *) p;
		valid = (klass->impl.type == type);
	}
	REGISTRY_UNLOCK();
	return valid;
}

#if defined(AZ_GLOBALS_STATIC) || defined(AZ_GLOBALS_MULTI_THREAD)
	void
	az_types_lock()
	{
		mtx_lock(&mutex);
	}

	void
	az_types_unlock()
	{
		mtx_unlock(&mutex);
	}
#endif

/* The trailing-ones mask of the instance alignment (0 = 1 byte ... 127 = 128 bytes) */
static unsigned int
az_alignment_bucket (uint8_t alignment)
{
	unsigned int k = 0;
	while ((k < 7) && (alignment & (1u << k))) k += 1;
	return k;
}

void
az_classes_print_stats (void)
{
#ifdef AZ_SAFETY_CHECKS
	ENSURE_INITIALIZED();
#endif
	unsigned int n_classes = 0, n_reserved = 0, n_fundamental = 0;
	unsigned int n_struct = 0, n_block = 0, n_iface = 0, n_ref = 0, n_obj = 0;
	unsigned int n_abstract = 0, n_final = 0, n_zero_memory = 0, n_construct = 0, n_variable_size = 0;
	unsigned int n_init = 0, n_finalize = 0;
	unsigned int n_self_ifaces = 0, n_inherited_ifaces = 0;
	unsigned int n_props = 0;
	unsigned int n_struct_gt16 = 0, n_struct_gt64 = 0;
	unsigned int n_custom_allocator = 0, n_custom_delegate = 0;
	unsigned int max_ifaces_self = 0, max_ifaces_all = 0, max_props = 0;
	unsigned int max_class_size = 0, max_instance_size = 0;
	const AZClass *max_class_size_class = NULL, *max_instance_size_class = NULL;
	uint64_t sum_class_size = 0, sum_ifaces_all = 0, sum_props = 0;
	unsigned int n_class_le64 = 0, n_class_le128 = 0, n_class_gt128 = 0;
	unsigned int iface_hist[4] = { 0 }; /* n_ifaces_all: 0, 1, 2, >2 */
	unsigned int align_hist[8] = { 0 }; /* instance alignment 1 << k */
	for (unsigned int i = 0; i < az_num_types; i++) {
		uintptr_t p = slot_load (i);
		if (!p) continue;
		/* Tagged (LSB set) slot: reserved but not constructed yet */
		if (p & 1) {
			n_reserved += 1;
			continue;
		}
		const AZClass *klass = (const AZClass *) p;
		uint32_t flags = klass->impl.flags;
		n_classes += 1;
		if (i < AZ_NUM_FUNDAMENTAL_TYPES) n_fundamental += 1;
		/* Categories are exclusive by priority: iface > object > reference > block > struct */
		if (AZ_CLASS_IS_INTERFACE(klass)) {
			n_iface += 1;
		} else if (AZ_CLASS_IS_OBJECT(klass)) {
			n_obj += 1;
		} else if (AZ_CLASS_IS_REFERENCE(klass)) {
			n_ref += 1;
		} else if (AZ_CLASS_IS_BLOCK(klass)) {
			n_block += 1;
		} else if (!AZ_CLASS_IS_ABSTRACT(klass)) {
			unsigned int vsize = az_class_value_size (klass);
			n_struct += 1;
			if (vsize > 16) n_struct_gt16 += 1;
			if (vsize > 64) n_struct_gt64 += 1;
			if (klass->instance_size > max_instance_size) {
				max_instance_size = klass->instance_size;
				max_instance_size_class = klass;
			}
		}
		if (AZ_CLASS_IS_ABSTRACT(klass)) n_abstract += 1;
		if (AZ_CLASS_IS_FINAL(klass)) n_final += 1;
		if (flags & AZ_FLAG_ZERO_MEMORY) n_zero_memory += 1;
		if (flags & AZ_FLAG_VARIABLE_SIZE) n_variable_size += 1;
		if (AZ_CLASS_HAS_CONSTRUCT(klass)) n_construct += 1;
		if (klass->instance_init) n_init += 1;
		if (klass->instance_finalize) n_finalize += 1;
		if (klass->n_ifaces_self) n_self_ifaces += 1;
		if (klass->n_ifaces_all > klass->n_ifaces_self) n_inherited_ifaces += 1;
		if (klass->n_props_self) n_props += 1;
		if (klass->allocator_idx) n_custom_allocator += 1;
		if (klass->delegate_idx) n_custom_delegate += 1;
		if (klass->n_ifaces_self > max_ifaces_self) max_ifaces_self = klass->n_ifaces_self;
		if (klass->n_ifaces_all > max_ifaces_all) max_ifaces_all = klass->n_ifaces_all;
		if (klass->n_props_self > max_props) max_props = klass->n_props_self;
		if (klass->class_size > max_class_size) {
			max_class_size = klass->class_size;
			max_class_size_class = klass;
		}
		sum_class_size += klass->class_size;
		sum_ifaces_all += klass->n_ifaces_all;
		sum_props += klass->n_props_self;
		if (klass->class_size <= 64) {
			n_class_le64 += 1;
		} else if (klass->class_size <= 128) {
			n_class_le128 += 1;
		} else {
			n_class_gt128 += 1;
		}
		iface_hist[(klass->n_ifaces_all > 2) ? 3 : klass->n_ifaces_all] += 1;
		align_hist[az_alignment_bucket (klass->alignment)] += 1;
	}
	fprintf (stdout, "az class statistics\n");
	fprintf (stdout, "  classes: %u (%u fundamental, %u registered but not constructed)\n", n_classes, n_fundamental, n_reserved);
	fprintf (stdout, "  categories: %u structs, %u blocks, %u interfaces, %u references, %u objects\n", n_struct, n_block, n_iface, n_ref, n_obj);
	fprintf (stdout, "  struct value sizes: %u > 16 bytes, %u > 64 bytes\n", n_struct_gt16, n_struct_gt64);
	fprintf (stdout, "  flags: %u abstract, %u final, %u zero-memory, %u construct, %u variable-size\n", n_abstract, n_final, n_zero_memory, n_construct, n_variable_size);
	fprintf (stdout, "  lifecycle: %u instance_init, %u instance_finalize\n", n_init, n_finalize);
	fprintf (stdout, "  interfaces: %u with self, %u with inherited/transitive (all > self)\n", n_self_ifaces, n_inherited_ifaces);
	fprintf (stdout, "  iface list sizes: 0: %u, 1: %u, 2: %u, >2 (heap): %u\n", iface_hist[0], iface_hist[1], iface_hist[2], iface_hist[3]);
	fprintf (stdout, "  iface entries: %llu total, max self %u, max all %u\n", (unsigned long long) sum_ifaces_all, max_ifaces_self, max_ifaces_all);
	fprintf (stdout, "  properties: %u classes, %llu total fields, max %u per class\n", n_props, (unsigned long long) sum_props, max_props);
	fprintf (stdout, "  class size: max %u", max_class_size);
	if (max_class_size_class) fprintf (stdout, " (%s)", max_class_size_class->name);
	fprintf (stdout, ", avg %u, <=64: %u, 65..128: %u, >128: %u\n",
		(n_classes) ? (unsigned int) (sum_class_size / n_classes) : 0, n_class_le64, n_class_le128, n_class_gt128);
	fprintf (stdout, "  instance size: max %u", max_instance_size);
	if (max_instance_size_class) fprintf (stdout, " (%s)", max_instance_size_class->name);
	fprintf (stdout, "\n");
	fprintf (stdout, "  instance alignment: 1: %u, 2: %u, 4: %u, 8: %u, 16: %u, 32: %u, 64: %u, 128: %u\n",
		align_hist[0], align_hist[1], align_hist[2], align_hist[3], align_hist[4], align_hist[5], align_hist[6], align_hist[7]);
	fprintf (stdout, "  custom allocators: %u, delegates: %u\n", n_custom_allocator, n_custom_delegate);
}
