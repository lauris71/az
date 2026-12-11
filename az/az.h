#ifndef __AZ_H__
#define __AZ_H__

/*
 * A run-time type library
 *
 * Copyright (C) 2016-2025 Lauris Kaplinski <lauris@kaplinski.com>
 * 
 * Licensed under GNU General Public License version 3 or any later version.
 */

#include <az/config.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Error codes
 */
enum AZErrorCode {
	/**
	 * @brief Success
	 * 
	 */
	AZ_OK = 0,
	/**
	 * @brief The requested item was not found
	 * 
	 */
	AZ_NOT_FOUND = -1,
	/**
	 * @brief Function is not supported by given class
	 * 
	 */
	AZ_NOT_IMPLEMENTED = -2,
	/**
	 * @brief Memory allocation returned NULL
	 * 
	 */
	AZ_OUT_OF_MEMORY = -3,
	/**
	 * @brief Generic IO error
	 * 
	 */
	AZ_IO_ERROR = -4,
	/**
	 * @brief The destination address is NULL
	 * 
	 */
	AZ_NULL_DESTINATION = -5,
	/**
	 * @brief The type is not valid for given operation
	 * 
	 */
	AZ_INVALID_TYPE = -6,
	/**
	 * @brief The value is not valid for given operation
	 * 
	 */
	AZ_INVALID_VALUE = -7,
	/**
	 * @brief The provided value is NULL
	 * 
	 */
	AZ_NULL_VALUE = -8,
	/**
	 * @brief The property with given name does not exist
	 * 
	 */
	AZ_NO_SUCH_PROPERTY = -9,
	/**
	 * @brief The property value is not readable
	 * 
	 */
	AZ_VALUE_NOT_READABLE = -10,
	/**
	 * @brief The property value is not writable
	 * 
	 */
	AZ_VALUE_NOT_WRITABLE = -11,
	/**
	 * @brief The property value is final
	 * 
	 */
	AZ_VALUE_IS_FINAL = -12,
	/**
	 * @brief A caller signature does not match the function
	 * 
	 */
	AZ_SIGNATURE_MISMATCH = -13,
	/**
	 * @brief The buffer is too small
	 *
	 * The source buffer is too small for the value being deserialized
	 * (the serialization family - serialize reports the required size instead)
	 */
	AZ_INSUFFICIENT_SPACE = -14,
	/**
	 * @brief The index or offset is out of bounds
	 *
	 */
	AZ_OUT_OF_BOUNDS = -15,
	/**
	 * @brief The conversion between the given types is not possible
	 *
	 * Moved here from AZConversionResult so every error a conversion reports
	 * is an AZErrorCode.
	 */
	AZ_CONVERSION_FAILED = -16,
	/**
	 * @brief The values cannot be compared
	 *
	 * Reported by comparison helpers (e.g. az_primitive_compare) when IEEE
	 * semantics do not define the result - comparing a NaN.
	 */
	AZ_NON_COMPARABLE = -17,
	/**
	 * @brief Internal inconsistency of az data
	 * 
	 */
	AZ_INTERNAL_INCONSISTENCY = -1000000000
};

/**
 * @brief Generic early stop token for iteration callbacks
 *
 * Iteration callbacks and the iteration functions echoing them return:
 * - AZ_OK - continue (callback) or iterated everything (function)
 * - negative AZErrorCode - error, propagated by the iteration
 * - positive - early stop; AZ_ITERATION_STOP is the generic token and
 *   callers may define their own positive values to pass data along
 */
#define AZ_ITERATION_STOP 1

/**
 * @brief Conversion category between two types
 *
 * A conversion type is a (directed) relation between two types and has the following possible values:
 */
typedef enum AZConversionType {
    /**
     * @brief Value-preserving conversion is possible regardless of the actual value
     *
     * Everything can be converted to itself, it's supertype and to an interface implemented by it.
     * Integers of smaller bit width can be automatically converted to larger ones. The larger
     * one has to fit the full value range of the smaller one.
     * E.g. int8 -> int16, uint8 -> int16, but NOT int8 -> uint16
     * Float can be converted to double, complex float or complex double
     * Double can be converted to complex double
     * Complex float can be converted to complex double
     * NONE can be converted to typed null, i.e. block type with null block pointer
     * Result is always EXACT
     */
    AZ_CONVERT_SAME,
    AZ_CONVERT_AUTO = AZ_CONVERT_SAME,
    /**
     * @brief Value-preserving conversion may be possible depending on actual value
     *
     * All numeric types can be converted to each other given that the actual value is exactly representable by the target type.
     */
    AZ_CONVERT_CONDITIONAL,
    /**
     * @brief Conversion is possible but the value or type semantics may change
     *
     * All numeric types can be converted to each other, result is either EXACT, ROUNDED or CLAMPED.
     * Uint64 can be converted to pointer and vice-versa.
     * Block types can be converted to pointers.
     */
    AZ_CONVERT_EXPLICIT,
    /**
     * @brief No conversion is possible
     *
     * No conversion is possible between these types.
     */
    AZ_CANNOT_CONVERT
} AZConversionType;

/**
 * @brief The result quality of a successful conversion
 *
 * A conversion that is not possible reports AZ_CONVERSION_FAILED, which is an
 * AZErrorCode, not a member of this family.
 */
typedef enum AZConversionResult {
    /**
     * @brief The conversion preserved the exact value
     */
    AZ_CONVERSION_EXACT,
    /**
     * @brief The conversion resulted in rounding of value
     */
    AZ_CONVERSION_ROUNDED,
    /**
     * @brief The conversion resulted in clamping of value
     */
    AZ_CONVERSION_CLAMPED
} AZConversionResult;

/** @ingroup types
 * @brief Type flags
 * 
 * These are high-level flags that describe the most important type/class attributes.
 * 
 * They are stored in the typecode (bits 31-24), so they are available directly from typecode without accessing the
 * class array (saving pointer dereference and potential thread synchronization).
 */
enum AZTypeFlags {
	/**
	 * @brief Type is a block, value is a pointer to the instance (not the instance itself)
	 * 
	 */
	AZ_FLAG_BLOCK = 0x01000000,
	/**
	 * @brief Type is an interface, implementation is not class
	 * 
	 */
	AZ_FLAG_INTERFACE = 0x02000000,
	/**
	 * @brief Type is a reference, value creation/destruction involves reference counting
	 * 
	 */
	AZ_FLAG_REFERENCE = 0x04000000,
	/**
	 * @brief A special reference type that contains a pointer to it's class
	 * 
	 */
	AZ_FLAG_OBJECT = 0x08000000,
	/**
	 * @brief Type is final, no further subclassing is allowed
	 * 
	 */
	AZ_FLAG_FINAL = 0x10000000,
	/**
	 * @brief The type instances have constructor or destructor
	 * 
	 * Typecode flags are inherited by subclasses (az_type_reserve) and this flag
	 * is additionally set during type registration if:
	 * - the type has constructor (init) or destructor (finalize)
	 * - AZ_FLAGS_ZERO_MEMORY is set
	 * - class implements interfaces or has properties
	 *
	 * This is the typecode-level gate: az_instance_init_by_type /
	 * az_instance_finalize_by_type are no-ops without it (no class lookup, no
	 * locking). It is a conservative superset of the actual construction work;
	 * the precise work is described by the class-level flags below.
	 */
	AZ_FLAG_CONSTRUCT = 0x20000000,
};

/**
 * @brief Type represents signature
 *
 * Class resolving (get_class) and tests (is_a, implements) have to go through signature path
 *
 * NB: defined outside the enum so the constant keeps an unsigned type - 0x80000000
 * does not fit into int, so an enum constant would become negative on MSVC
 */
#define AZ_FLAG_SIGNATURE 0x80000000u

/** @ingroup types
 * @brief Implementation/Class flags
 *
 * These are stored in lower-order bits (bits 23-0) and either describe the implementation behaviour or less-used type
 * hierarchy information and are stored only in the class (implementation) flags field.
 *
 * The AZ_FLAG_IMPL_IS_CLASS flag is a special case: it is stored in the implementation flags and marks
 * whether the implementation is a class (containing flags field) or a standalone implementation of an
 * interface (containing pointer to the class instead).
 */

/**
 * @brief Marks that an implementation is a standalone class
 *
 * It exploits the feature that classes are aligned to 8 bytes. Thus, if any of the 3
 * lowest bits is set, the AZImplementation union contains flags and type, not a
 * pointer to the AZClass
 */
#define AZ_FLAG_IMPL_IS_CLASS 0x01
/**
 * @brief Type is abstract, no instancing is allowed
 *
 * This flag is NOT propagated to subclasses.
 */
#define AZ_FLAG_ABSTRACT 0x02
/**
 * @brief Instance construction should be preceded by filling memory by zeroes
 *
 * Subclasses should not clear this flag if set set by parent. If set the type can still implement
 * constructor - which can then rely on the instance being zero-filled.
 */
#define AZ_FLAG_ZERO_MEMORY 0x04
/**
 * @brief Instance is a container of another value (_AZBoxedValue) or interface (_AZBoxedInterface) type
 *
 * Only a class marker; typecode-level checks should compare against AZ_TYPE_BOXED_VALUE /
 * AZ_TYPE_BOXED_INTERFACE directly (see AZ_TYPE_IS_BOXED).
 */
#define AZ_FLAG_BOXED 0x08

/* Instance construction/finalization work flags (computed by az_class_post_init)
 *
 * These describe the precise construction work a class needs, so the hot paths
 * can test a single class-flags word (cache line 1 of AZClass) instead of
 * walking the parent chain and interface list. They are all recomputed in
 * az_class_post_init and are NOT inherited verbatim (az_class_new masks them
 * off after copying the parent class).
 */

/**
 * @brief The class has a default value image
 *
 * The instance is initialized by copying the instance_size bytes starting at
 * AZClass::default_value. Such classes must be concrete value types (structs);
 * the whole subtree initialization and finalization is replaced by the copy,
 * so the class, its ancestors and its interfaces must have trivially copiable,
 * destructor-free instance state (see "Value type (struct) requirements").
 *
 * The flag itself is NOT propagated to subclasses (the image only covers this
 * class's instance prefix); a subclass that wants a default must provide its own.
 * The flag may be passed at type registration; the image pointer is set in
 * class_init (AZClass::default_value).
 */
#define AZ_FLAG_HAS_DEFAULT 0x10
/**
 * @brief The class has a non-NULL instance_init
 *
 * Set by az_class_post_init. instance_init lives in the second cache line of
 * AZClass, so testing this flag avoids touching that line for classes without
 * a constructor.
 */
#define AZ_FLAG_HAS_INSTANCE_INIT 0x20
/**
 * @brief The class has a non-NULL instance_finalize
 *
 * Set by az_class_post_init.
 */
#define AZ_FLAG_HAS_INSTANCE_FINALIZE 0x40
/**
 * @brief At least one self interface needs construction work
 *
 * Set by az_class_post_init: an interface typecode has AZ_FLAG_CONSTRUCT iff the
 * interface (or a super-interface) has instance_init/instance_finalize/zero-memory
 * (az_type_reserve guarantees this), so this flag means the interface walk has
 * actual work to do.
 */
#define AZ_FLAG_HAS_IFACE_CONSTRUCT 0x80
/**
 * @brief The parent class chain needs initialization work
 *
 * Set by az_class_post_init if the parent class has any init work of its own
 * (by flags, recursively). Lets az_instance_init_recursive skip the parent
 * recursion - and the parent class cache line - entirely for leaf-constructed
 * classes.
 */
#define AZ_FLAG_PARENT_CONSTRUCT 0x800
/**
 * @brief The parent class chain needs finalization work
 *
 * Like AZ_FLAG_PARENT_CONSTRUCT, but for the finalize walk.
 */
#define AZ_FLAG_PARENT_FINALIZE 0x1000
/**
 * @brief The class has been post-initialized
 *
 * Set by az_class_post_init; guards against running it twice (static classes
 * are post-initialized at publish time, heap classes after class_init).
 * NOT propagated to subclasses.
 */
#define AZ_FLAG_POST_INITED 0x2000
/**
 * @brief The class has dynamically-sized instances
 *
 * For such classes instance_size is the *minimum* instance size; actual
 * instances may carry an allocation tail past the struct end. Allocation must
 * go through az_instance_new_sized (az_instance_new allocates the minimum).
 * Arrays of variable-size instances are not supported (az_instance_new_array /
 * az_instance_delete_array reject them).
 *
 * NOT propagated to subclasses.
 */
#define AZ_FLAG_VARIABLE_SIZE 0x4000
/**
 * @brief The class has a custom assignability rule (AZClass::assignable)
 *
 * Set by az_class_post_init when the virtual is non-NULL. az_type_is_assignable_to
 * dispatches on the target's class: flag clear -> the structural default worker
 * (nominal is_a + invariant per-component walk), set -> the class's own rule
 * (a custom worker or one of the stock variance workers).
 *
 * NOT propagated verbatim (like the other computed flags; the virtual itself is
 * inherited unless the subclass sets its own).
 */
#define AZ_FLAG_ASSIGNABLE 0x8000

/* Masks for "has any init/finalize work" (single test against class flags) */
#define AZ_INIT_WORK_MASK (AZ_FLAG_HAS_DEFAULT | AZ_FLAG_HAS_INSTANCE_INIT | AZ_FLAG_HAS_IFACE_CONSTRUCT | AZ_FLAG_PARENT_CONSTRUCT)
#define AZ_FINALIZE_WORK_MASK (AZ_FLAG_HAS_INSTANCE_FINALIZE | AZ_FLAG_HAS_IFACE_CONSTRUCT | AZ_FLAG_PARENT_FINALIZE)
/* The flags computed by az_class_post_init (masked off in az_class_new) */
#define AZ_COMPUTED_FLAG_MASK (AZ_FLAG_HAS_INSTANCE_INIT | AZ_FLAG_HAS_INSTANCE_FINALIZE | AZ_FLAG_HAS_IFACE_CONSTRUCT | AZ_FLAG_PARENT_CONSTRUCT | AZ_FLAG_PARENT_FINALIZE | AZ_FLAG_ASSIGNABLE)

/* Miscellaneous info flags */
#define AZ_FLAG_ARITHMETIC 0x100
#define AZ_FLAG_INTEGRAL 0x200
#define AZ_FLAG_SIGNED 0x400

/** @ingroup types
 * @brief Predefined type indices
 *
 * These are stored in the upper-order bits (bits 31-24) of the typecode. The index is used to
 * access the type information (class) in the single global array.
 */

#define AZ_TYPE_IDX_NONE 0
#define AZ_TYPE_IDX_ANY 1
#define AZ_TYPE_IDX_BOOLEAN 2
#define AZ_TYPE_IDX_INT8 3
#define AZ_TYPE_IDX_UINT8 4
#define AZ_TYPE_IDX_INT16 5
#define AZ_TYPE_IDX_UINT16 6
#define AZ_TYPE_IDX_INT32 7
#define AZ_TYPE_IDX_UINT32 8
#define AZ_TYPE_IDX_INT64 9
#define AZ_TYPE_IDX_UINT64 10
#define AZ_TYPE_IDX_FLOAT 11
#define AZ_TYPE_IDX_DOUBLE 12
#define AZ_TYPE_IDX_COMPLEX_FLOAT 13
#define AZ_TYPE_IDX_COMPLEX_DOUBLE 14
#define AZ_TYPE_IDX_POINTER 15
#define AZ_TYPE_IDX_STRUCT 16
#define AZ_TYPE_IDX_BLOCK 17
#define AZ_TYPE_IDX_IMPLEMENTATION 18
#define AZ_TYPE_IDX_CLASS 19
#define AZ_TYPE_IDX_INTERFACE 20
#define AZ_TYPE_IDX_FIELD 21
#define AZ_TYPE_IDX_FUNCTION_SIGNATURE 22
#define AZ_TYPE_IDX_FUNCTION 23
#define AZ_TYPE_IDX_REFERENCE 24
#define AZ_TYPE_IDX_STRING 25
#define AZ_TYPE_IDX_BOXED_VALUE 26
#define AZ_TYPE_IDX_BOXED_INTERFACE 27
#define AZ_TYPE_IDX_PACKED_VALUE 28
#define AZ_TYPE_IDX_OBJECT 29
#define AZ_TYPE_IDX_INPUT_STREAM 30
#define AZ_TYPE_IDX_OUTPUT_STREAM 31

/* Fundamental types have ANY as parent */
#define AZ_NUM_FUNDAMENTAL_TYPES (AZ_TYPE_IDX_BLOCK + 1)
/* All base classes with predefined typecodes (registered by az_init) */
#define AZ_NUM_BASE_TYPES (AZ_TYPE_IDX_OUTPUT_STREAM + 1)

/** @ingroup types
 * @brief Predefined typecodes
 *
 * The actual typecodes (index plus flags).
 * 
 * These are used througout the api as a more compact type identifier than class pointer.
 * Semantically they are synonymous to a class, NOT an implementation - the interfaces have to
 * be accessed through an Implementation/Instance pointer pair because typecode only gives access
 * to the class of the interface, not to it's actual implementation.
 */

enum AZType {
	/**
	 * @brief Invalid or missing type, typecode 0
	 * 
	 */
	AZ_TYPE_NONE = AZ_TYPE_IDX_NONE,
	/**
	 * @brief The abstract base class of all types
	 * 
	 */
	AZ_TYPE_ANY = AZ_TYPE_IDX_ANY,

	/* Primitives */
	AZ_TYPE_BOOLEAN = AZ_TYPE_IDX_BOOLEAN | AZ_FLAG_FINAL,
	AZ_TYPE_INT8 = AZ_TYPE_IDX_INT8 | AZ_FLAG_FINAL,
	AZ_TYPE_UINT8 = AZ_TYPE_IDX_UINT8 | AZ_FLAG_FINAL,
	AZ_TYPE_INT16 = AZ_TYPE_IDX_INT16 | AZ_FLAG_FINAL,
	AZ_TYPE_UINT16 = AZ_TYPE_IDX_UINT16 | AZ_FLAG_FINAL,
	AZ_TYPE_INT32 = AZ_TYPE_IDX_INT32 | AZ_FLAG_FINAL,
	AZ_TYPE_UINT32 = AZ_TYPE_IDX_UINT32 | AZ_FLAG_FINAL,
	AZ_TYPE_INT64 = AZ_TYPE_IDX_INT64 | AZ_FLAG_FINAL,
	AZ_TYPE_UINT64 = AZ_TYPE_IDX_UINT64 | AZ_FLAG_FINAL,
	AZ_TYPE_FLOAT = AZ_TYPE_IDX_FLOAT | AZ_FLAG_FINAL,
	AZ_TYPE_DOUBLE = AZ_TYPE_IDX_DOUBLE | AZ_FLAG_FINAL,
	AZ_TYPE_COMPLEX_FLOAT = AZ_TYPE_IDX_COMPLEX_FLOAT | AZ_FLAG_FINAL,
	AZ_TYPE_COMPLEX_DOUBLE = AZ_TYPE_IDX_COMPLEX_DOUBLE | AZ_FLAG_FINAL,
	AZ_TYPE_POINTER = AZ_TYPE_IDX_POINTER | AZ_FLAG_FINAL,

	/* Fundamental types */
	/**
	 * @brief The abstract base class of all composite value types
	 * 
	 */
	AZ_TYPE_STRUCT = AZ_TYPE_IDX_STRUCT,
	/**
	 * @brief The abstract base class of all block types
	 * 
	 */
	AZ_TYPE_BLOCK = AZ_TYPE_IDX_BLOCK | AZ_FLAG_BLOCK,

	/* Special types */
	/**
	 * @brief The abstract base class of the semantics of a type
	 * 
	 * An instance of _AZImplementation. Specialized for interface types, _AZClass for standalone types
	 * 
	 */
	AZ_TYPE_IMPLEMENTATION = AZ_TYPE_IDX_IMPLEMENTATION | AZ_FLAG_BLOCK,
	/**
	 * @brief The semantics of a type
	 * 
	 * An instance of _AZClass, a subclass of _AZImplementation
	 * 
	 */
	AZ_TYPE_CLASS = AZ_TYPE_IDX_CLASS | AZ_FLAG_BLOCK | AZ_FLAG_FINAL,
	/**
	 * @brief An abstract base class of an instance of interface type
	 * 
	 */
	AZ_TYPE_INTERFACE = AZ_TYPE_IDX_INTERFACE | AZ_FLAG_BLOCK | AZ_FLAG_INTERFACE,
	AZ_TYPE_FIELD = AZ_TYPE_IDX_FIELD | AZ_FLAG_BLOCK | AZ_FLAG_FINAL,
	AZ_TYPE_FUNCTION_SIGNATURE = AZ_TYPE_IDX_FUNCTION_SIGNATURE | AZ_FLAG_BLOCK | AZ_FLAG_FINAL,
	AZ_TYPE_FUNCTION = AZ_TYPE_IDX_FUNCTION | AZ_FLAG_BLOCK | AZ_FLAG_INTERFACE,
	/* Predefined composite types */
	/**
	 * @brief A block type that implements reference counting
	 * 
	 */
	AZ_TYPE_REFERENCE = AZ_TYPE_IDX_REFERENCE | AZ_FLAG_BLOCK | AZ_FLAG_REFERENCE | AZ_FLAG_CONSTRUCT,
	/**
	 * @brief An immutable reference-counted utf8 string type
	 * 
	 * The strings having the same textual value are collated using an hash table. Thus string equality
	 * can be checked by comparing the pointers.
	 * 
	 */
	AZ_TYPE_STRING = AZ_TYPE_IDX_STRING | AZ_FLAG_BLOCK | AZ_FLAG_FINAL | AZ_FLAG_REFERENCE | AZ_FLAG_CONSTRUCT,
	/**
	 * @brief A reference that can contain an arbitrary value-type
	 * 
	 * These are mostly used to fit any value type into predefined storage space
	 * 
	 */
	AZ_TYPE_BOXED_VALUE = AZ_TYPE_IDX_BOXED_VALUE | AZ_FLAG_BLOCK | AZ_FLAG_FINAL | AZ_FLAG_REFERENCE | AZ_FLAG_CONSTRUCT,
	/**
	 * @brief A reference that contain a value and resolved interface of it
	 * 
	 * These are used to store interfaces by guaranteeing that the containing instance remains alive (and
	 * in case of value types at the same place) during the interface lifecycle.
	 */
	AZ_TYPE_BOXED_INTERFACE = AZ_TYPE_IDX_BOXED_INTERFACE | AZ_FLAG_BLOCK | AZ_FLAG_FINAL | AZ_FLAG_REFERENCE | AZ_FLAG_CONSTRUCT,
	/**
	 * @brief A convenience container that stores both a value and a pointer to it's implementation
	 * 
	 */
	AZ_TYPE_PACKED_VALUE = AZ_TYPE_IDX_PACKED_VALUE | AZ_FLAG_BLOCK | AZ_FLAG_FINAL | AZ_FLAG_CONSTRUCT,
	/**
	 * @brief A special reference type that contains a pointer to it's own class
	 * 
	 * Objects can be used without specifying their implementations.
	 * 
	 */
	AZ_TYPE_OBJECT = AZ_TYPE_IDX_OBJECT | AZ_FLAG_BLOCK | AZ_FLAG_REFERENCE | AZ_FLAG_OBJECT | AZ_FLAG_CONSTRUCT,
	/**
	 * @brief An abstract interface for reading serialized data
	 * 
	 */
	AZ_TYPE_INPUT_STREAM = AZ_TYPE_IDX_INPUT_STREAM | AZ_FLAG_BLOCK | AZ_FLAG_INTERFACE,
	/**
	 * @brief An abstract interface for writing serialized data
	 * 
	 */
	AZ_TYPE_OUTPUT_STREAM = AZ_TYPE_IDX_OUTPUT_STREAM | AZ_FLAG_BLOCK | AZ_FLAG_INTERFACE
};

#define AZ_TYPE_IS_ARITHMETIC(t) ((AZ_TYPE_INDEX(t) >= AZ_TYPE_IDX_INT8) && (AZ_TYPE_INDEX(t) <= AZ_TYPE_IDX_COMPLEX_DOUBLE))
#define AZ_TYPE_IS_INTEGRAL(t) ((AZ_TYPE_INDEX(t) >= AZ_TYPE_IDX_INT8) && (AZ_TYPE_INDEX(t) <= AZ_TYPE_IDX_UINT64))
#define AZ_TYPE_IS_SIGNED(t) (((t) == AZ_TYPE_INT8) || ((t) == AZ_TYPE_INT16) || ((t) == AZ_TYPE_INT32) || ((t) == AZ_TYPE_INT64) || ((t) == AZ_TYPE_FLOAT) || ((t) == AZ_TYPE_DOUBLE) || ((t) == AZ_TYPE_COMPLEX_FLOAT) || ((t) == AZ_TYPE_COMPLEX_DOUBLE))
#define AZ_TYPE_IS_UNSIGNED(t) (((t) == AZ_TYPE_UINT8) || ((t) == AZ_TYPE_UINT16) || ((t) == AZ_TYPE_UINT32) || ((t) == AZ_TYPE_UINT64))
#define AZ_TYPE_IS_PRIMITIVE(t) ((AZ_TYPE_INDEX(t) >= AZ_TYPE_IDX_BOOLEAN) && (AZ_TYPE_INDEX(t) <= AZ_TYPE_IDX_POINTER))
#define AZ_TYPE_IS_BASE(t) ((AZ_TYPE_INDEX(t) >= AZ_TYPE_IDX_ANY) && (AZ_TYPE_INDEX(t) <= AZ_TYPE_IDX_OBJECT))

/*
 * Every entity instance is a collection of bits in memory
 * The layout, meaning and basic handling of these bits is described by class
 * Classes are accessible either by class pointer or integer type
 * Polymorphic parts of an entity is described either in class or implementation
 * For standalone types class is the implementation (no implementation declared separately)
 * Implementations of interface types can be nested in other classes and implementations
 * Class is itself an instance of standalone type
 * Both classes and implementation can contain sub-implementations of other types
 */

/**
 * @brief Polymorphic parts of a type
 */
typedef struct _AZImplementation AZImplementation;

/**
 * @brief Semantics of a type
 * 
 */
typedef struct _AZClass AZClass;

/* Instance is accessed via void pointer */

/* Transferable instance */
typedef struct _AZValue AZValue;
typedef struct _AZValue64 AZValue64;

/* Members and properties */
typedef struct _AZField AZField;

/* Embeddable type, interface instance does not have members */
typedef struct _AZInterfaceClass AZInterfaceClass;

/* Class machinery */
typedef struct _AZIFEntry AZIFEntry;
typedef struct _AZInstanceAllocator AZInstanceAllocator;
typedef struct _AZClassGenerics AZClassGenerics;
typedef struct _AZClassDelegate AZClassDelegate;
typedef struct _AZStoreElement AZStoreElement;
typedef struct _AZPropertyDef AZPropertyDef;

/* Base types */
typedef struct _AZReference AZReference;
typedef struct _AZReferenceClass AZReferenceClass;
typedef struct _AZString AZString;
typedef struct _AZStringClass AZStringClass;
typedef struct _AZBoxedValue AZBoxedValue;
typedef struct _AZBoxedInterface AZBoxedInterface;
typedef struct _AZPackedValue AZPackedValue;
typedef struct _AZObject AZObject;
typedef struct _AZObjectClass AZObjectClass;
typedef struct _AZActiveObject AZActiveObject;
typedef struct _AZWeakReference AZWeakReference;
typedef struct _AZReferenceOf AZReferenceOf;
typedef struct _AZReferenceOfClass AZReferenceOfClass;

/* Interface machinery */
typedef struct _AZInterfaceValue AZInterfaceValue;

/* Function family */
typedef struct _AZSignature AZSignature;
typedef struct _AZSignature AZFunctionSignature;
typedef struct _AZFunctionImplementation AZFunctionImplementation;
typedef struct _AZFunctionInstance AZFunctionInstance;
typedef struct _AZFunctionValue AZFunctionValue;
typedef struct _AZFunctionValueClass AZFunctionValueClass;
typedef struct _AZFunctionNative AZFunctionNative;
typedef struct _AZFunctionNativeClass AZFunctionNativeClass;
typedef struct _AZSpecializedMethod AZSpecializedMethod;
typedef struct _AZSpecializedMethodClass AZSpecializedMethodClass;

/* Collections */
typedef struct _AZCollection AZCollection;
typedef struct _AZCollectionImplementation AZCollectionImplementation;
typedef struct _AZCollectionClass AZCollectionClass;
typedef struct _AZList AZList;
typedef struct _AZListImplementation AZListImplementation;
typedef struct _AZListClass AZListClass;
typedef struct _AZMap AZMap;
typedef struct _AZMapImplementation AZMapImplementation;
typedef struct _AZMapClass AZMapClass;
typedef struct _AZSet AZSet;
typedef struct _AZSetImplementation AZSetImplementation;
typedef struct _AZSetClass AZSetClass;
typedef struct _AZArrayList AZArrayList;
typedef struct _AZArrayListClass AZArrayListClass;
typedef struct _AZHashMap AZHashMap;
typedef struct _AZHashMapClass AZHashMapClass;
typedef struct _AZHashSet AZHashSet;
typedef struct _AZHashSetClass AZHashSetClass;

/* IO */
typedef struct _AZOutputStream AZOutputStream;
typedef struct _AZInputStream AZInputStream;

/* Execution context - higher-level code, the C API reports error codes */
typedef struct _AZException AZException;
typedef struct _AZContext AZContext;

/**
 * @brief Initialize type system
 * 
 * If AZ_SAFETY_CHECKS is set during the compilation of the library, it is called automatically
 * in AZ_GLOBALS_STATIC and AZ_GLOBALS_SINGLE_THREAD modes whenever any method involving types is called.
 * 
 * It is safe to call it more than once
 */

void az_init (void);

#ifdef __cplusplus
}
#endif

#endif
