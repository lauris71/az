#ifndef __AZ_SIGNATURE_H__
#define __AZ_SIGNATURE_H__

/*
* A run-time type library
*
* Copyright (C) Lauris Kaplinski 2016
*/

#include <az/class.h>

#ifdef __cplusplus
extern "C" {
#endif

extern AZClass AZSignatureKlass;

enum AZSignatureFlags {
	/**
	 * @brief Function is pure
	 * 
	 */
	AZ_SIGNATURE_FLAG_PURE = 1,
	/**
	 * @brief Function accepts variable number of arguments
	 * 
	 * The last argument type is the type of variadic arguments (0 or more)
	 */
	AZ_SIGNATURE_FLAG_VA_ARGS = 2,
	/**
	 * @brief Type variable reference (pseudo-signature)
	 * 
	 * A variable reference is not a class signature: head_type is AZ_TYPE_NONE
	 * and params[0] is the variable index. Signature slots 0..AZ_VAR_COUNT-1
	 * are reserved for the plain variables, so AZ_TYPE_VAR(i) are compile-time
	 * literals; larger indices intern at regular slots and are discriminated
	 * by this flag (head_type == AZ_TYPE_NONE is only the coarse 'not a class
	 * signature' test - future pseudo-signatures may share it).
	 */
	AZ_SIGNATURE_FLAG_VAR = 4,
	/**
	 * @brief Signature is a template (is or contains a type variable reference)
	 * 
	 * Derived at interning - a node is generic iff it is or contains a VAR
	 * reference - and recomputed canonically, so callers cannot forge or
	 * suppress it. A generic signature is not a complete type: it must be
	 * specialized against a query typecode's parameters before it is used as
	 * a value, instance or property type (leak detection at the boundaries).
	 */
	AZ_SIGNATURE_FLAG_GENERIC = 8
};

#define AZ_SIGNATURE_SIZE(sig) (sizeof(AZFunctionSignature) + ((sig)->n_params) * 4)

/*
 * Convenience macros for function signature
 */
#define AZ_SIGNATURE_N_ARGS(sig) ((sig)->n_params - 1)
#define AZ_SIGNATURE_ARG_TYPES(sig) (&(sig)->params[1])
#define AZ_SIGNATURE_ARG_TYPE(sig,i) ((sig)->params[i + 1])
#define AZ_SIGNATURE_RET_TYPE(sig) ((sig)->params[0])
#define AZ_SIGNATURE_IS_PURE(sig) (((sig)->sig_flags & AZ_SIGNATURE_FLAG_PURE) != 0)
#define AZ_SIGNATURE_IS_VA_ARGS(sig) (((sig)->sig_flags & AZ_SIGNATURE_FLAG_VA_ARGS) != 0)
#define AZ_SIGNATURE_IS_VAR(sig) (((sig)->sig_flags & AZ_SIGNATURE_FLAG_VAR) != 0)
#define AZ_SIGNATURE_IS_GENERIC(sig) (((sig)->sig_flags & AZ_SIGNATURE_FLAG_GENERIC) != 0)
/* Number of fixed arguments (excludes the varargs tail type) */
#define AZ_SIGNATURE_N_FIXED_ARGS(sig) (AZ_SIGNATURE_N_ARGS(sig) - (AZ_SIGNATURE_IS_VA_ARGS(sig) ? 1u : 0u))
/* Type of the varargs tail (VA_ARGS signatures only) */
#define AZ_SIGNATURE_VA_ARG_TYPE(sig) ((sig)->params[(sig)->n_params - 1])

struct _AZSignature {
	uint32_t sig_type;
	uint32_t head_type;
	uint8_t n_params;
	/* Must be 0 */
	uint8_t _reserved;
	uint16_t sig_flags;
	uint32_t params[];
};

/**
 * @brief Get the typecode of a signature, interning it if needed
 *
 * The generic signature creation entry. The head must be registered before
 * interning (its class provides the parameterized parent resolution). Signature
 * nodes are interned (hash-consed) and permanent; equal (head, flags, params)
 * share one node and one typecode.
 *
 * @param head_type the plain typecode of the signature head
 * @param flags the signature flags (AZSignatureFlags)
 * @param n_params the number of head parameters (<= 255); must equal the
 *        head's declared parameter count (AZClassGenerics::n_params, 0 when
 *        the head is not parameterizable) - the function head is the
 *        variable-arity unchecked path, and its return type is params[0]
 *        (a function signature has no separate return argument)
 * @param params the head parameter typecodes (may contain signature typecodes)
 * @return the signature typecode, or 0 on error
 */
uint32_t az_signature_get_type (unsigned int head_type, unsigned int flags, unsigned int n_params, const uint32_t *params);

/**
 * @brief Get the typecode of the class's own signature, interning it if needed
 *
 * The class_init-time variant of az_signature_get_type: the head is the
 * given class and is taken from the argument instead of the table, so a
 * class can declare its own parameterized signatures (property/method
 * templates) while it is still under construction. Call it after
 * registering the generics and interfaces. Nodes minted here are canonical -
 * the normal path dedupes them. The normal path requires the head to be
 * published.
 *
 * @param klass the class under construction (the signature head)
 * @param flags the signature flags (AZSignatureFlags)
 * @param n_params the number of head parameters (<= 255); must equal the
 *        class's declared parameter count (AZClassGenerics::n_params)
 * @param params the head parameter typecodes (may contain signature typecodes)
 * @return the signature typecode, or 0 on error
 */
uint32_t az_signature_get_type_self (const AZClass *klass, unsigned int flags, unsigned int n_params, const uint32_t *params);

/**
 * @brief Get the typecode of a type variable reference
 *
 * Canonical for idx < AZ_VAR_COUNT (the reserved literals, no interning
 * cost); larger indices intern a pseudo-signature node at a regular slot
 * (AZ_SIGNATURE_FLAG_VAR, head_type AZ_TYPE_NONE, params[0] = idx).
 *
 * @param idx the variable index
 * @return the variable reference typecode
 */
uint32_t az_signature_get_var (unsigned int idx);

/**
 * @brief Instantiate a declared typecode against type arguments
 *
 * Substitutes VAR references in the node tree with the given parameter
 * typecodes and re-interns the result (specialized signatures fall out
 * interned). A concrete typecode is returned unchanged; the result may
 * itself be generic (partial instantiation - arguments may be VAR
 * references). Variable indices are validated against n_params.
 *
 * @param declared the declared typecode (may contain VAR references)
 * @param n_params the number of type arguments
 * @param params the type argument typecodes
 * @return the instantiated typecode, or 0 on error
 */
uint32_t az_signature_instantiate (unsigned int declared, unsigned int n_params, const uint32_t *params);

/**
 * @brief Specialize a declared typecode against a context typecode
 *
 * Substitutes the context typecode's parameters for the VAR references of
 * the declared type. A concrete declared type is returned unchanged; a
 * context without parameters (a plain typecode) leaves the template
 * standing (bare-family semantics).
 *
 * @param declared the declared typecode (may contain VAR references)
 * @param context the context typecode (the query or defining type)
 * @return the specialized typecode (possibly still generic)
 */
uint32_t az_type_specialize (unsigned int declared, unsigned int context);

/**
 * @brief Elide the hidden receiver parameter of a receiver-first signature
 *
 * A hidden-receiver slot (AZ_FIELD_FLAG_HIDDEN_RECEIVER) declares its
 * receiver as parameter 0 (after the return); the call shape omits it.
 *
 * @param sig_type the (specialized) signature typecode
 * @return the call-shape signature typecode
 */
uint32_t az_signature_elide_receiver (unsigned int sig_type);

/**
 * @brief Get the typecode of a signature, interning it if needed (varargs)
 *
 * Identical to az_signature_get_type up to the parameter list, which is
 * passed as n_params unsigned int varargs instead of an array.
 *
 * @param head_type the plain typecode of the signature head
 * @param flags the signature flags (AZSignatureFlags)
 * @param n_params the number of head parameters (<= 255)
 * @param ... n_params parameter typecodes
 * @return the signature typecode, or 0 on error
 */
uint32_t az_signature_get_type_va (unsigned int head_type, unsigned int flags, unsigned int n_params, ...);

/**
 * @brief Format a signature into a human-readable form
 *
 * Two shapes: the function head prints as
 * function(arg1, arg2, tail...) ret - the varargs dots attach to the last
 * (varargs) argument and there is no arrow (azo uses '=>' to designate a
 * function body) - every other head as head_name<p1, p2, ...>. Parameter
 * types print recursively through this function, so signature parameters
 * keep their parameterization.
 *
 * @param sig the signature node
 * @param d the destination buffer (may be NULL, nothing is written then)
 * @param d_len the destination buffer size
 * @return the required length of the string (excluding the terminating '\0',
 *         may be bigger than d_len)
 */
int64_t az_signature_to_string (const AZSignature *sig, uint8_t *d, uint64_t d_len);

/**
 * @brief Number of entries used in the signature table (stats counter)
 *
 * The per-table companion of az_type_get_count.
 */
unsigned int az_signature_get_count (void);

const AZFunctionSignature* az_function_signature_new(unsigned int flags, unsigned int ret_type, unsigned int n_args, const unsigned int arg_types[]);
const AZFunctionSignature *az_function_signature_new_va(unsigned int flags, unsigned int ret_type, unsigned int n_args, ...);
const AZFunctionSignature* az_function_signature_new_with_this(unsigned int flags, unsigned int this_type, unsigned int ret_type, unsigned int n_args, const unsigned int arg_types[]);

#define az_function_signature_delete(sig)

#ifdef __cplusplus
};
#endif

#endif
