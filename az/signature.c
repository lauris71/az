#define __AZ_SIGNATURE_C__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016-2026
*/

#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>

#include <arikkei/arikkei-strlib.h>
#include <arikkei/arikkei-dict.h>
#include <az/base.h>
#include <az/extend.h>
#include <az/instance.h>
#include <az/private.h>
#include <az/signature.h>
#include <az/types.h>

#ifdef AZ_MT_REFERENCES
#include <arikkei/arikkei-threads.h>
#endif

#ifdef AZ_MT_REFERENCES
static mtx_t dict_mutex;
#define AZ_SIGNATURE_LOCK() mtx_lock (&dict_mutex)
#define AZ_SIGNATURE_UNLOCK() mtx_unlock (&dict_mutex)
#else
#define AZ_SIGNATURE_LOCK()
#define AZ_SIGNATURE_UNLOCK()
#endif

#define SIG_SEED 1234567890

static uint64_t
sig_hash (const void *key_ptr, uint64_t seed)
{
    AZFunctionSignature *sig = *((AZFunctionSignature **) key_ptr);
    unsigned int size = AZ_SIGNATURE_SIZE(sig) - 4;
    return arikkei_memory_hash(&sig->head_type, size, seed);
}

static unsigned int
sig_equal (const void *lhs, const void *rhs)
{
    AZFunctionSignature *sig1 = *((AZFunctionSignature **) lhs);
    AZFunctionSignature *sig2 = *((AZFunctionSignature **) rhs);
    if (sig1->n_params != sig2->n_params) return 0;
    unsigned int size = AZ_SIGNATURE_SIZE(sig1) - 4;
	return memcmp(&sig1->head_type, &sig2->head_type, size) == 0;
}

static void
sig_copy_value (void *dst, const void *src)
{
	/* An interned signature is both a key and a value, no need to double-copy */
}

static ArikkeiDict sig_dict = {
	.seed = SIG_SEED,
    .key_offset = 8,
    .key_size = 8,
    .val_offset = 8,
    .val_size = 8,
    .hash = sig_hash,
    .equal = sig_equal,
    .copy_key = NULL,
    .free_key = NULL,
    .copy_value = sig_copy_value,
    .free_value = NULL,
    .root_size = 0,
    .size = 0,
    .free = 0,
    .entry_size = 0,
    .entries = NULL
};

static int64_t
type_to_string (unsigned int type, uint8_t *d, uint64_t d_len)
{
	if (AZ_TYPE_IS_SIGNATURE (type)) {
		const AZSignature *sig = az_signature_from_type (type);
		if (sig) return az_signature_to_string (sig, d, d_len);
		return 0;
	}
	return arikkei_strncpy (d, d_len, (type) ? AZ_CLASS_FROM_TYPE (type)->name : (const uint8_t *) "void");
}

int64_t
az_signature_to_string (const AZSignature *sig, uint8_t *d, uint64_t d_len)
{
	/* Nothing is written when destination is NULL */
	if (!d) d_len = 0;
	if (AZ_SIGNATURE_IS_VAR (sig)) {
		/* Type variable reference: %index */
		uint8_t buf[16];
		snprintf ((char *) buf, sizeof (buf), "%%%u", (unsigned int) sig->params[0]);
		return arikkei_strncpy (d, d_len, buf);
	}
	uint64_t len = 0, l = 0;
	len += arikkei_strncpy (d + l, d_len - l, AZ_CLASS_FROM_TYPE (sig->head_type)->name);
	l = (len <= d_len) ? len : d_len;
	if (sig->head_type == AZ_TYPE_FUNCTION) {
		/* function(arg1, arg2, tail...) ret */
		len += arikkei_strncpy (d + l, d_len - l, (const uint8_t *) "(");
		l = (len <= d_len) ? len : d_len;
		unsigned int n_args = AZ_SIGNATURE_N_ARGS (sig);
		for (unsigned int i = 0; i < n_args; i++) {
			if (i > 0) {
				len += arikkei_strncpy (d + l, d_len - l, (const uint8_t *) ", ");
				l = (len <= d_len) ? len : d_len;
			}
			len += type_to_string (AZ_SIGNATURE_ARG_TYPE (sig, i), d + l, d_len - l);
			l = (len <= d_len) ? len : d_len;
			if (AZ_SIGNATURE_IS_VA_ARGS (sig) && (i == n_args - 1)) {
				len += arikkei_strncpy (d + l, d_len - l, (const uint8_t *) "...");
				l = (len <= d_len) ? len : d_len;
			}
		}
		len += arikkei_strncpy (d + l, d_len - l, (const uint8_t *) ") ");
		l = (len <= d_len) ? len : d_len;
		len += type_to_string (AZ_SIGNATURE_RET_TYPE (sig), d + l, d_len - l);
	} else {
		/* head_name<p1, p2> */
		if (sig->n_params) {
			len += arikkei_strncpy (d + l, d_len - l, (const uint8_t *) "<");
			l = (len <= d_len) ? len : d_len;
			for (unsigned int i = 0; i < sig->n_params; i++) {
				if (i > 0) {
					len += arikkei_strncpy (d + l, d_len - l, (const uint8_t *) ", ");
					l = (len <= d_len) ? len : d_len;
				}
				len += type_to_string (sig->params[i], d + l, d_len - l);
				l = (len <= d_len) ? len : d_len;
			}
			len += arikkei_strncpy (d + l, d_len - l, (const uint8_t *) ">");
		}
	}
	if (d && (len < d_len)) d[len] = 0;
	return (int64_t) len;
}

static int64_t
function_signature_to_string(const AZImplementation *impl, void *inst, uint8_t *d, uint64_t d_len)
{
	return az_signature_to_string ((const AZSignature *) inst, d, d_len);
}

AZ_CLASS_ALIGN AZClass AZSignatureKlass = {
	.impl = { .flags = AZ_FLAG_BLOCK | AZ_FLAG_FINAL | AZ_FLAG_IMPL_IS_CLASS, .type = AZ_TYPE_FUNCTION_SIGNATURE },
	.parent = &AZBlockKlass,
	.name = (const uint8_t *) "signature",
	.alignment = 7,
	.class_size = sizeof(AZClass),
	.instance_size = 0,
	.to_string = function_signature_to_string
};

void
az_init_signature_class (void)
{
#ifdef AZ_MT_REFERENCES
	mtx_init (&dict_mutex, mtx_plain);
#endif
	az_class_new_with_value(&AZSignatureKlass);
    arikkei_dict_setup(&sig_dict, 701);
	/* Reserve the first AZ_VAR_COUNT signature slots for the VAR
	 * pseudo-signatures (docs/type-signature-migration.md, Phase 4.1):
	 * pre-intern them before any other interning so the AZ_TYPE_VAR(i)
	 * literals name the canonical nodes */
	for (unsigned int i = 0; i < AZ_VAR_COUNT; i++) {
		uint32_t vtype = az_signature_get_var (i);
		arikkei_return_if_fail (vtype == AZ_TYPE_VAR (i));
	}
}

#define SIGNATURE_POOL_SIZE 4096

/*
 * The signature table: typecode slot -> interned node + chain data.
 * Single-allocation snapshots (see types.h); growth installs a new table under
 * the interning lock and abandons (or frees, single-threaded) the old one.
 *
 * The static initial table is the wrapper itself: its inline array is sized to
 * the real capacity (slots[1] would make reads at idx > 0 formally undefined
 * and lets aggressive compilers fold bounds away).
 */
#define AZ_SIG_INITIAL_SIZE 64
static struct {
	uint32_t n_allocated;
	uint32_t _reserved;
	AZSigTableEntry slots[AZ_SIG_INITIAL_SIZE];
} az_sig_static_table = { AZ_SIG_INITIAL_SIZE, 0 };
#define AZ_SIG_INITIAL_TABLE ((AZSigTable *) &az_sig_static_table)

_Atomic(AZSigTable *) az_sig_table = AZ_SIG_INITIAL_TABLE;

static unsigned int n_signatures = 0;

#ifdef AZ_MT_REFERENCES
/* Abandoned tables are never freed during the run (bounded: doubling growth) */
typedef struct _AZSigTableGarbage AZSigTableGarbage;
struct _AZSigTableGarbage { AZSigTableGarbage *next; AZSigTable *table; };
static AZSigTableGarbage *az_sig_table_garbage = NULL;
#endif

/* The interning lock is held by the caller */
static void
sig_table_grow (void)
{
	AZSigTable *tbl = atomic_load_explicit (&az_sig_table, memory_order_relaxed);
	unsigned int new_allocated = tbl->n_allocated * 2;
	AZSigTable *new_tbl = (AZSigTable *) calloc (1, sizeof (AZSigTable) + new_allocated * sizeof (AZSigTableEntry));
	new_tbl->n_allocated = new_allocated;
	memcpy (new_tbl->slots, tbl->slots, tbl->n_allocated * sizeof (AZSigTableEntry));
	/* Release: an acquire reader either sees the old snapshot or the new table */
	atomic_store_explicit (&az_sig_table, new_tbl, memory_order_release);
	if (tbl != AZ_SIG_INITIAL_TABLE) {
#ifdef AZ_MT_REFERENCES
		AZSigTableGarbage *g = (AZSigTableGarbage *) malloc (sizeof (AZSigTableGarbage));
		g->table = tbl;
		g->next = az_sig_table_garbage;
		az_sig_table_garbage = g;
#else
		free (tbl);
#endif
	}
}

/* The parameterized parent of a signature, resolved before interning (recursion
 * must happen outside the interning lock). Non-generic heads answer with the raw
 * parent; generic heads resolve the mapped parent through the class's param map.
 * The erasure property - head(mapped_parent) == raw parent - is what keeps the
 * is_a closure walk (types.c) fork-free, so it is asserted here. */
static uint32_t
signature_parent_type (unsigned int head, unsigned int n_params, const uint32_t *params, const AZClass *head_klass)
{
	/* Pseudo-signatures (VAR and friends) have no class and no parent */
	if (head == AZ_TYPE_NONE) return 0;
	const AZClass *klass = head_klass ? head_klass : AZ_CLASS_FROM_TYPE (head);
	const AZClass *pklass = klass->parent;
	if (!pklass) return 0;
	const AZClassGenerics *generics = az_class_generics (klass);
	if (generics && generics->parent_map_len) {
		uint32_t pparams[256];
		for (unsigned int i = 0; i < generics->parent_map_len; i++) {
			pparams[i] = params[generics->parent_param_map[i]];
		}
		uint32_t parent_type = az_signature_get_type (AZ_CLASS_TYPE (pklass), 0, generics->parent_map_len, pparams);
#ifdef AZ_SAFETY_CHECKS
		arikkei_return_val_if_fail (parent_type && (az_type_get_head_type (parent_type) == AZ_CLASS_TYPE (pklass)), pklass->impl.type);
#endif
		return parent_type;
	}
	return pklass->impl.type;
}

static AZFunctionSignature *
signature_new_from_template(AZFunctionSignature *sig, const AZClass *head_klass)
{
	/*
	 * Fixed-arity check at the interning choke point (every interned node
	 * passes through here, so the dict hash/equal stay purely structural).
	 * The declared arity is the head's AZClassGenerics::n_params (0 = not
	 * parameterizable); the function head is the variable-arity unchecked
	 * path (ret + optional this + args). Pseudo-signature heads
	 * (AZ_TYPE_NONE) have no class and no arity.
	 */
	if ((sig->head_type != AZ_TYPE_FUNCTION) && (sig->head_type != AZ_TYPE_NONE)) {
		const AZClass *klass = head_klass ? head_klass : AZ_CLASS_FROM_TYPE (sig->head_type);
		const AZClassGenerics *generics = az_class_generics (klass);
		arikkei_return_val_if_fail (sig->n_params == (generics ? generics->n_params : 0), NULL);
	}
	/*
	 * AZ_SIGNATURE_FLAG_GENERIC is derived structure, not caller state: a
	 * node is generic iff it is or contains a variable reference. The value
	 * is recomputed canonically before hashing so equal shapes intern
	 * together regardless of the passed flags.
	 */
	uint16_t gen_flags = sig->sig_flags & (uint16_t) ~AZ_SIGNATURE_FLAG_GENERIC;
	if (sig->sig_flags & AZ_SIGNATURE_FLAG_VAR) {
		gen_flags |= AZ_SIGNATURE_FLAG_GENERIC;
	} else {
		for (unsigned int i = 0; i < sig->n_params; i++) {
			uint32_t p = sig->params[i];
			if (az_type_is_var (p)) {
				gen_flags |= AZ_SIGNATURE_FLAG_GENERIC;
				break;
			}
			if (p & AZ_FLAG_SIGNATURE) {
				const AZSignature *psig = az_signature_from_type (p);
				if (psig && AZ_SIGNATURE_IS_GENERIC (psig)) {
					gen_flags |= AZ_SIGNATURE_FLAG_GENERIC;
					break;
				}
			}
		}
	}
	sig->sig_flags = gen_flags;
    /* Recursive interning (mapped parents) happens outside the lock */
    uint32_t parent_type = signature_parent_type (sig->head_type, sig->n_params, sig->params, head_klass);
    AZ_SIGNATURE_LOCK();
    AZFunctionSignature **known = (AZFunctionSignature **) arikkei_dict_lookup(&sig_dict, &sig);
    if (!known) {
        static uint8_t *pool = NULL;
        static uint8_t *pool_end = NULL;
        unsigned int sig_size = AZ_SIGNATURE_SIZE(sig);
        if (!pool || pool + sig_size > pool_end) {
            pool = (uint8_t *) malloc(SIGNATURE_POOL_SIZE);
            pool_end = pool + SIGNATURE_POOL_SIZE;
        }
        AZFunctionSignature *new_sig = (AZFunctionSignature *) pool;
        pool += sig_size;
        memcpy(new_sig, sig, sig_size);
		if (n_signatures >= atomic_load_explicit (&az_sig_table, memory_order_relaxed)->n_allocated) sig_table_grow ();
		AZSigTable *tbl = atomic_load_explicit (&az_sig_table, memory_order_relaxed);
		unsigned int idx = n_signatures++;
		/* Create signature type (index + head flags + signature flag) */
		new_sig->sig_type = (sig->head_type & ~AZ_TYPE_MASK) | idx | AZ_FLAG_SIGNATURE;
		/* The entry is write-before-publish (see types.h) */
		tbl->slots[idx].parent_type = parent_type;
		tbl->slots[idx].head_type = sig->head_type;
		atomic_store_explicit (&tbl->slots[idx].sig, new_sig, memory_order_release);
        arikkei_dict_insert(&sig_dict, &new_sig, &new_sig);
		AZ_SIGNATURE_UNLOCK();
		return new_sig;
    }
    AZ_SIGNATURE_UNLOCK();
    return *known;
}

uint32_t
az_signature_get_type (unsigned int head_type, unsigned int flags, unsigned int n_params, const uint32_t *params)
{
	arikkei_return_val_if_fail (n_params <= 255, 0);
	arikkei_return_val_if_fail (!n_params || params != NULL, 0);
	/* The head must be PUBLISHED: a class under construction is not yet in the
	 * table - class_init declarations use az_signature_get_type_self */
	if ((head_type != AZ_TYPE_FUNCTION) && (head_type != AZ_TYPE_NONE)) {
		arikkei_return_val_if_fail (AZ_CLASS_FROM_TYPE (head_type) != NULL, 0);
	}
	uint32_t buf[260] = {0};
	AZFunctionSignature *sig = (AZFunctionSignature *) buf;
	sig->head_type = head_type;
	sig->n_params = (uint8_t) n_params;
	sig->sig_flags = (uint16_t) flags;
	if (n_params) memcpy (sig->params, params, n_params * sizeof (uint32_t));
	const AZFunctionSignature *interned = signature_new_from_template (sig, NULL);
	return interned ? interned->sig_type : 0;
}

uint32_t
az_signature_get_type_va (unsigned int head_type, unsigned int flags, unsigned int n_params, ...)
{
	arikkei_return_val_if_fail (n_params <= 255, 0);
	uint32_t params[255];
	va_list ap;
	va_start (ap, n_params);
	for (unsigned int i = 0; i < n_params; i++) {
		params[i] = va_arg (ap, unsigned int);
	}
	va_end (ap);
	return az_signature_get_type (head_type, flags, n_params, params);
}

uint32_t
az_signature_get_type_self (const AZClass *klass, unsigned int flags, unsigned int n_params, const uint32_t *params)
{
	arikkei_return_val_if_fail (klass != NULL, 0);
	arikkei_return_val_if_fail (n_params <= 255, 0);
	arikkei_return_val_if_fail (!n_params || params != NULL, 0);
	/* The class is the head of its own declarations while it is still under
	 * construction (class_init, after generics and interfaces): the class is
	 * passed directly because it is not in the table yet. Nodes minted here
	 * are canonical - the normal path dedupes them. */
	uint32_t buf[260] = {0};
	AZFunctionSignature *sig = (AZFunctionSignature *) buf;
	sig->head_type = AZ_CLASS_TYPE (klass);
	sig->n_params = (uint8_t) n_params;
	sig->sig_flags = (uint16_t) flags;
	if (n_params) memcpy (sig->params, params, n_params * sizeof (uint32_t));
	const AZFunctionSignature *interned = signature_new_from_template (sig, klass);
	return interned ? interned->sig_type : 0;
}

uint32_t
az_signature_get_var (unsigned int idx)
{
	uint32_t params[1] = { idx };
	return az_signature_get_type (AZ_TYPE_NONE, AZ_SIGNATURE_FLAG_VAR, 1, params);
}

unsigned int
az_type_is_var (unsigned int type)
{
	if (!(type & AZ_FLAG_SIGNATURE)) return 0;
	/* Fast path: the reserved slots hold exactly the plain VAR nodes */
	if (AZ_TYPE_SLOT (type) < AZ_VAR_COUNT) return 1;
	const AZSignature *sig = az_signature_from_type (type);
	return (sig && AZ_SIGNATURE_IS_VAR (sig)) ? 1 : 0;
}

unsigned int
az_type_is_generic (unsigned int type)
{
	if (!(type & AZ_FLAG_SIGNATURE)) return 0;
	/* Fast path: the reserved slots hold exactly the plain VAR nodes,
	 * and every VAR node is generic */
	if (AZ_TYPE_SLOT (type) < AZ_VAR_COUNT) return 1;
	const AZSignature *sig = az_signature_from_type (type);
	return (sig && AZ_SIGNATURE_IS_GENERIC (sig)) ? 1 : 0;
}

static uint32_t
signature_instantiate_recursive (unsigned int type, unsigned int n_params, const uint32_t *params)
{
	/* Variable reference: substitute */
	if (az_type_is_var (type)) {
		const AZSignature *sig = az_signature_from_type (type);
		unsigned int idx = sig->params[0];
		arikkei_return_val_if_fail (idx < n_params, 0);
		return params[idx];
	}
	/* Plain typecodes carry no variables */
	if (!(type & AZ_FLAG_SIGNATURE)) return type;
	const AZSignature *sig = az_signature_from_type (type);
	if (!sig) return type;
	uint32_t buf[260] = {0};
	AZFunctionSignature *tsig = (AZFunctionSignature *) buf;
	tsig->head_type = sig->head_type;
	tsig->n_params = sig->n_params;
	tsig->sig_flags = sig->sig_flags;
	unsigned int changed = 0;
	for (unsigned int i = 0; i < sig->n_params; i++) {
		tsig->params[i] = signature_instantiate_recursive (sig->params[i], n_params, params);
		if (tsig->params[i] != sig->params[i]) changed = 1;
	}
	/* Untouched nodes are their own instantiation */
	if (!changed) return type;
	return az_signature_get_type (sig->head_type, sig->sig_flags, sig->n_params, tsig->params);
}

uint32_t
az_signature_instantiate (unsigned int declared, unsigned int n_params, const uint32_t *params)
{
	arikkei_return_val_if_fail (!n_params || params != NULL, 0);
	/* Fast path: a concrete type carries no variables to substitute */
	if (!az_type_is_generic (declared)) return declared;
	return signature_instantiate_recursive (declared, n_params, params);
}

uint32_t
az_type_specialize (unsigned int declared, unsigned int context)
{
	/* Fast path: a concrete type carries no variables to substitute */
	if (!az_type_is_generic (declared)) return declared;
	/* A context without parameters cannot specialize - the template stands */
	const AZSignature *ctx = AZ_TYPE_IS_SIGNATURE (context) ? az_signature_from_type (context) : NULL;
	if (!ctx || !ctx->n_params) return declared;
	return signature_instantiate_recursive (declared, ctx->n_params, ctx->params);
}

uint32_t
az_signature_elide_receiver (unsigned int sig_type)
{
	const AZSignature *sig = az_signature_from_type (sig_type);
	/* Keep the return (params[0]), drop the receiver (params[1]) */
	if (!sig || sig->n_params < 2) return sig_type;
	uint32_t buf[260];
	buf[0] = sig->params[0];
	if (sig->n_params > 2) memcpy (&buf[1], &sig->params[2], (sig->n_params - 2) * sizeof (uint32_t));
	return az_signature_get_type (sig->head_type, sig->sig_flags, sig->n_params - 1, buf);
}

const AZSignature *
az_signature_from_type (unsigned int type)
{
	if (!(type & AZ_FLAG_SIGNATURE)) return NULL;
	unsigned int idx = AZ_TYPE_SLOT(type);
	/* Lock-free fast path: a release-published node is complete and permanent */
	AZSigTable *tbl = atomic_load_explicit (&az_sig_table, memory_order_acquire);
	if (idx < tbl->n_allocated) {
		const AZSignature *sig = atomic_load_explicit (&tbl->slots[idx].sig, memory_order_acquire);
		if (sig) return sig;
	}
	/* Stale snapshot or not yet interned: authoritative re-read under the interning lock */
	AZ_SIGNATURE_LOCK();
	tbl = atomic_load_explicit (&az_sig_table, memory_order_relaxed);
	const AZSignature *sig = (idx < tbl->n_allocated) ? tbl->slots[idx].sig : NULL;
	AZ_SIGNATURE_UNLOCK();
	return sig;
}

unsigned int
az_signature_get_count (void)
{
	AZ_SIGNATURE_LOCK();
	unsigned int count = n_signatures;
	AZ_SIGNATURE_UNLOCK();
	return count;
}

AZClass *
az_type_get_head_class (unsigned int type)
{
	if (type & AZ_FLAG_SIGNATURE) {
		const AZSignature *sig = az_signature_from_type (type);
		arikkei_return_val_if_fail (sig != NULL, NULL);
		type = sig->head_type;
		/* Pseudo-signatures (VAR and friends) have no head class */
		if (type == AZ_TYPE_NONE) return NULL;
	}
	return AZ_CLASS_FROM_TYPE (type);
}

const AZFunctionSignature *
az_function_signature_new(unsigned int flags, unsigned int ret_type, unsigned int n_args, const unsigned int arg_types[])
{
	arikkei_return_val_if_fail(n_args <= 255, NULL);
	/* The varargs tail type is the last declared argument */
	arikkei_return_val_if_fail(!(flags & AZ_SIGNATURE_FLAG_VA_ARGS) || (n_args >= 1), NULL);
	uint32_t buf[260] = {0};
    AZFunctionSignature *sig = (AZFunctionSignature *) buf;
	sig->head_type = AZ_TYPE_FUNCTION;
	sig->n_params = n_args + 1;
	sig->sig_flags = flags;
	sig->params[0] = ret_type;
	memcpy (AZ_SIGNATURE_ARG_TYPES(sig), arg_types, n_args * sizeof (uint32_t));
    return signature_new_from_template(sig, NULL);
}

const AZFunctionSignature *
az_function_signature_new_va(unsigned int flags, unsigned int ret_type, unsigned int n_args, ...)
{
	arikkei_return_val_if_fail(n_args <= 255, NULL);
	/* The varargs tail type is the last declared argument */
	arikkei_return_val_if_fail(!(flags & AZ_SIGNATURE_FLAG_VA_ARGS) || (n_args >= 1), NULL);
	uint32_t buf[260] = {0};
	AZFunctionSignature *sig = (AZFunctionSignature *) buf;
	sig->head_type = AZ_TYPE_FUNCTION;
	sig->n_params = n_args + 1;
	sig->sig_flags = flags;
	sig->params[0] = ret_type;
	uint32_t *dst_args = AZ_SIGNATURE_ARG_TYPES(sig);
	va_list ap;
	va_start (ap, n_args);
	for (unsigned int i = 0; i < n_args; i++) {
		dst_args[i] = va_arg (ap, unsigned int);
	}
	va_end (ap);
	return signature_new_from_template(sig, NULL);
}

const AZFunctionSignature *
az_function_signature_new_with_this(unsigned int flags, unsigned int this_type, unsigned int ret_type, unsigned int n_args, const unsigned int arg_types[])
{
	arikkei_return_val_if_fail(n_args < 255, NULL);
	/* The varargs tail type is the last declared argument */
	arikkei_return_val_if_fail(!(flags & AZ_SIGNATURE_FLAG_VA_ARGS) || (n_args >= 1), NULL);
	uint32_t buf[260] = {0};
    AZFunctionSignature *sig = (AZFunctionSignature *) buf;
	unsigned int n_total = (this_type) ? n_args + 1 : n_args;
	unsigned int i;
	sig->head_type = AZ_TYPE_FUNCTION;
	sig->n_params = 1;
	sig->sig_flags = flags;
	sig->params[0] = ret_type;
	if (this_type) sig->params[sig->n_params++] = this_type;
	for (i = 0; i < n_args; i++) sig->params[sig->n_params++] = arg_types[i];
    return signature_new_from_template(sig, NULL);
}
