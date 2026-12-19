// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

// Shape map — dynamic object shape system with transition tables.
// Each object carries a Shape pointer that describes its layout (property
// offsets, flags, accessors). Adding a new property triggers a shape
// transition, creating a new Shape in a DAG — enabling fast offset-based
// field access without per-object hash lookups.

#pragma once

#include <cstdint>
#include <new>

#include "typing/typing.hpp"
#include "meta/exbox_core.h"
#include "meta/meta_arena.h"
#include "errors/panic.h"

namespace ESLowcode {

namespace stuff {

/**
 * @brief Attribute flags for PropertyDescriptor.
 *
 * These flags describe the mutability and visibility of a property
 * within a Shape's property array. They are stored in
 * PropertyDescriptor::attributes as individual bits.
 */
namespace accessFlags {

/** Property cannot be deleted or reassigned after creation. */
const uint16_t READONLY = 0x01;  // ...0001 = 1

/** Property is hidden from enumeration / reflection. */
const uint16_t HIDDEN = 0x02;    // ...0010 = 2

/** Property is backed by a getter accessor function. */
const uint16_t IS_GETTER = 0x04; // ...0100 = 4

/** Property is backed by a setter accessor function. */
const uint16_t IS_SETTER = 0x08; // ...1000 = 8

}

/**
 * @brief Per-Shap flags stored in Shape::shapeFlags (lower 4 bits).
 *
 * These bits control GC liveness, accessor presence, immutability,
 * and the storage mode (array vs. hash table) of the shape's
 * transition table.
 */
namespace shapeFlags {

/** Mask covering all valid shape flag bits (bits 0-3). */
const uint16_t MASK = 0x0F;              // ...1111 = 15

/** Shape is marked reachable during the GC mark phase. */
const uint16_t IS_MARKED_ALIVE = 0x01;   // ...0001 = 1

/** Shape has at least one property with getter/setter accessors. */
const uint16_t HAS_ACCESSORS = 0x02;     // ...0010 = 2

/** Shape is frozen — no further property transitions allowed. */
const uint16_t IS_FROZEN = 0x04;         // ...0100 = 4

/** Transition table uses hash-table mode instead of linear array. */
const uint16_t IS_HASH_TABLE_MODE = 0x08;// ...1000 = 8

}

/**
 * @brief Computes the next transition-table capacity for a Shape.
 *
 * Grows the transition table capacity using a hybrid strategy:
 *  - 0 → 2        (initial allocation)
 *  - < 32 → *2    (exponential growth)
 *  - >= 32 → +4   (linear growth to avoid over-allocation)
 *
 * @param currentCapacity  Current transition table capacity (0 or positive).
 * @return                 The recommended next capacity.
 */
inline sizeT getNextTransitionCapacity(sizeT currentCapacity) {
    if (currentCapacity == 0) [[unlikely]] return 2;

    if (currentCapacity < 32) return currentCapacity * 2;

    return currentCapacity + 4;
}

}

/**
 * @brief Descriptor for a single property within a Shape.
 *
 * Each instance describes one property owned by its parent Shape,
 * including the property name (as an atom), its byte-offset index
 * inside objects of this Shape, and attribute flags.
 *
 * Size: 8 bytes (64 bits).
 */
struct PropertyDescriptor {
    atom nameAtom;        ///< Hash/atom identifying the property name.
    uint16_t offsetIndex; ///< Index (byte offset) of the property in object layout.
    uint16_t attributes;  ///< Bitmask of stuff::accessFlags (READONLY, HIDDEN, IS_GETTER, IS_SETTER).
};

/**
 * @brief A single entry in a Shape's transition table.
 *
 * Records that adding a specific property to the parent Shape
 * results in a transition to the target Shape. Stored in the
 * Shape::transitionTable array.
 *
 * Size: 16 bytes (128 bits).
 */
struct TransitionEntry {
    Shape* targetShape;  ///< The Shape that results after the transition.
    atom propertyAtom;   ///< The property atom being added to trigger this transition.
    atom _padding;       ///< Padding to maintain 16-byte alignment.
};

/**
 * @brief Represents an object shape — its property layout and transition graph node.
 *
 * A Shape is a node in a DAG of object layouts. Each Shape carries:
 *  - A linked list of PropertyDescriptors describing its own properties.
 *  - A transition table mapping property additions to child Shapes.
 *  - Flags controlling GC liveness, accessor presence, frozen state, and storage mode.
 *
 * Objects hold a pointer to their current Shape, enabling O(1) field access
 * via precomputed offsets. Adding a property triggers a shape transition,
 * creating (or reusing) a child Shape in the DAG.
 *
 * Size: 64 bytes (512 bits).
 */
struct Shape {
    Shape* parentShape;         ///< Pointer to the parent Shape in the transition DAG (nullptr for root).
    MetaArena* arena;           ///< MetaArena that owns this Shape's memory.

    Shape* nextShapeInArena;    ///< Next Shape in the MetaArena's free-list / doubly-linked chain.
    Shape* prevShapeInArena;    ///< Previous Shape in the MetaArena's free-list / doubly-linked chain (used by GC).

    uint16_t shapeFlags;        ///< Bitmask of stuff::shapeFlags + epoch bits (shifted right by 4).

    uint16_t propertyCount;     ///< Number of PropertyDescriptor entries in propArray.
    PropertyDescriptor* propArray; ///< Pointer to the array of property descriptors for this Shape.

    uint16_t transitionCount;   ///< Number of valid entries in transitionTable.
    uint16_t transitionCapacity;///< Allocated capacity of transitionTable (transitionCount <= transitionCapacity).
    TransitionEntry* transitionTable; ///< Array of transition entries mapping property atoms to child Shapes.
};

static_assert(sizeof(Shape) == 64, "Shape layout changed");
static_assert(sizeof(TransitionEntry) == 16, "TransitionEntry layout changed");
static_assert(sizeof(PropertyDescriptor) == 8, "PropertyDescriptor layout changed");

/**
 * @brief Creates the root Shape for a type, with zero properties.
 *
 * The root Shape is the base of the shape DAG — every other Shape
 * is reachable from it via transitions. It has no parent and an
 * empty property array.
 *
 * @param arena  The MetaArena to allocate the root Shape in.
 * @return       Pointer to the newly created root Shape.
 */
Shape* createRootShape(MetaArena* arena);

/**
 * @brief Computes the shape flags for a child Shape based on the parent and atom attributes.
 *
 * If the parent is nullptr returns 0. Otherwise, propagates the HAS_ACCESSORS flag
 * from the parent or sets it if the new atom carries IS_GETTER or IS_SETTER.
 *
 * @param parent     The parent Shape (nullptr for root-level shapes).
 * @param atomFlags  Attribute flags of the atom being added (e.g. IS_GETTER, IS_SETTER).
 * @return           The computed shapeFlags value for the child Shape.
 */
inline uint16_t getShapeFlags(Shape* parent, uint16_t atomFlags) {
    if (!parent) [[unlikely]] return 0U;
    
    uint16_t shapeFlags = 0U;
    if (
        (atomFlags & stuff::accessFlags::IS_GETTER) != 0 || 
        (atomFlags & stuff::accessFlags::IS_SETTER) != 0 ||
        (parent->shapeFlags & stuff::shapeFlags::HAS_ACCESSORS)
    ) {
        shapeFlags |= stuff::shapeFlags::HAS_ACCESSORS;
    }

    return shapeFlags;
}

/**
 * @brief Constructs a TransitionEntry pointing from a parent to a target Shape.
 *
 * This is a helper that builds a transition record for the given property atom
 * and destination Shape.
 *
 * @param shapeTo      The Shape that is the target of this transition.
 * @param propertyAtom The atom of the property that triggers the transition.
 * @return             A fully initialized TransitionEntry.
 */
inline TransitionEntry transiteTo(Shape* shapeTo, atom propertyAtom) {
    TransitionEntry transition = TransitionEntry();
    transition.propertyAtom = propertyAtom;
    transition.targetShape = shapeTo;

    return transition;
}

/**
 * @brief Allocates and initializes a new Shape as a child of the given parent.
 *
 * The new Shape inherits the parent's arena and derives its shapeFlags
 * from the parent's flags and the provided atom attributes.
 *
 * @param parent     The parent Shape in the transition DAG.
 * @param atomFlags  Attribute flags influencing the child's shapeFlags.
 * @return           Pointer to the newly created child Shape.
 */
Shape* makeShape(Shape* parent, uint16_t atomFlags);

/**
 * @brief Creates a PropertyDescriptor for insertion into a Shape's property array.
 *
 * @param nameAtom    The atom identifying the property name.
 * @param offset      The byte-offset index of the property in object layout.
 * @param isReadonly  If true, sets the READONLY attribute.
 * @param isHidden    If true, sets the HIDDEN attribute.
 * @param isGetter    If true, sets the IS_GETTER attribute.
 * @param isSetter    If true, sets the IS_SETTER attribute.
 * @return            A fully initialized PropertyDescriptor.
 */
PropertyDescriptor makePropertyInShape(
    atom nameAtom,
    uint16_t offset,
    bool isReadonly = false,
    bool isHidden = false,
    bool isGetter = false,
    bool isSetter = false
);

/**
 * @brief Creates a shape transition: adds a property and returns the resulting child Shape.
 *
 * Combines makeShape, makePropertyInShape, and transition table insertion into one
 * operation. If a matching transition already exists, returns the existing child Shape.
 *
 * @param currentShape  The parent Shape to transition from.
 * @param propertyAtom  The atom of the property being added.
 * @param offset        The byte-offset index for the new property.
 * @param isReadonly    If true, sets the READONLY attribute on the property.
 * @param isHidden      If true, sets the HIDDEN attribute on the property.
 * @param isGetter      If true, sets the IS_GETTER attribute on the property.
 * @param isSetter      If true, sets the IS_SETTER attribute on the property.
 * @return              Pointer to the resulting child Shape (new or pre-existing).
 */
Shape* createTransition(
    Shape* currentShape,
    atom propertyAtom,
    uint16_t offset,
    bool isReadonly = false,
    bool isHidden = false,
    bool isGetter = false,
    bool isSetter = false
);

/**
 * @brief Executes a shape transition when a new property is dynamically attached to an object.
 *
 * This is the core runtime operation for shape transitions. It checks whether the
 * transition already exists in the shape's transition table; if so, returns the
 * existing child Shape. Otherwise, it creates a new Shape, adds the property,
 * inserts the transition entry, and returns the new child Shape.
 *
 * @param currentShape  The Shape of the object receiving the new property.
 * @param propertyAtom  The atom of the property being added.
 * @param offset        The byte-offset index for the new property in object layout.
 * @param isReadonly    If true, sets the READONLY attribute on the property.
 * @param isHidden      If true, sets the HIDDEN attribute on the property.
 * @param isGetter      If true, sets the IS_GETTER attribute on the property.
 * @param isSetter      If true, sets the IS_SETTER attribute on the property.
 * @return              Pointer to the resulting child Shape.
 */
Shape* transitionShape(
    Shape* currentShape,
    atom propertyAtom,
    uint16_t offset,
    bool isReadonly = false,
    bool isHidden = false,
    bool isGetter = false,
    bool isSetter = false
);

/**
 * @brief Looks up a PropertyDescriptor by atom within a Shape's property array.
 *
 * Performs a linear scan over the property array. Returns nullptr if the
 * property is not found or the shape has no properties.
 *
 * @param shape        The Shape to search.
 * @param propertyAtom The atom of the property to find.
 * @return             Pointer to the PropertyDescriptor, or nullptr if not found.
 */
inline PropertyDescriptor* getProperty(Shape* shape, atom propertyAtom) {
    if (!shape || shape->propertyCount == 0) [[unlikely]] return nullptr;
    for (sizeT i = 0; i < shape->propertyCount; i++) {
        if (shape->propArray[i].nameAtom == propertyAtom) {
            return &shape->propArray[i];
        }
    }
    return nullptr;
}

/**
 * @brief Checks whether a given property atom exists in the Shape.
 *
 * @param shape        The Shape to check.
 * @param propertyAtom The atom of the property to look for.
 * @return             true if the property exists in the Shape, false otherwise.
 */
inline bool hasProperty(Shape* shape, atom propertyAtom) {
    if (!shape) return false;
    return getProperty(shape, propertyAtom) != nullptr;
}

/**
 * @brief Finds the byte-offset index for a property atom within a Shape.
 *
 * Looks up the property descriptor and returns its offsetIndex.
 * Returns invalidIndex if the property is not found.
 *
 * @param shape        The Shape to search.
 * @param propertyAtom The atom of the property.
 * @return             The property's offset index, or invalidIndex if not found.
 */
inline uint16_t findPropertyOffset(Shape* shape, atom propertyAtom) {
    PropertyDescriptor* property = getProperty(shape, propertyAtom);
    if (property) {
        return property->offsetIndex;
    } else return invalidIndex;
}

/**
 * @brief Marks a Shape as reachable during the GC mark phase.
 *
 * Sets the IS_MARKED_ALIVE flag on the given Shape. This is NOT recursive —
 * only the specified Shape is marked, not its children or parent.
 *
 * @param shape  The Shape to mark. nullptr is silently ignored.
 */
inline void markShapeAlive(Shape* shape) {
    if (shape == nullptr) [[unlikely]] return;
    shape->shapeFlags |= stuff::shapeFlags::IS_MARKED_ALIVE;
}

/**
 * @brief Destroys and removes a Shape from the graph.
 *
 * Frees the Shape's transition table, property array, and unlinks it from
 * the MetaArena's doubly-linked chain. The Shape's parent is not modified.
 *
 * @param shape  The Shape to destroy.
 */
void killShape(Shape* shape);

/**
 * @brief Unlinks a Shape from its neighbors in the MetaArena's doubly-linked list.
 *
 * Clears the prev/next pointers of this Shape's adjacent Shapes, effectively
 * detaching this Shape from the arena's free list.
 *
 * @param shape  The Shape to unlink.
 */
void forgetShape(Shape* shape);

/**
 * @brief Sweeps orphaned (unreachable) Shapes from the MetaArena.
 *
 * Traverses the MetaArena's Shape list, removes all Shapes not marked alive
 * during the GC mark phase, and frees their memory. Called at the end of
 * the GC sweep phase.
 *
 * @param metaArena  The MetaArena to sweep.
 * @return           The number of Shapes that were removed.
 */
sizeT sweepOrphanedShapes(MetaArena* metaArena);



/**
 * @brief Checks whether a Shape is marked as alive by the GC.
 *
 * @param shape  The Shape to check.
 * @return       true if the Shape has IS_MARKED_ALIVE set, false otherwise.
 */
inline bool isShapeAlive(Shape* shape) {
    if (!shape) return false;
    return (
        (shape->shapeFlags & stuff::shapeFlags::IS_MARKED_ALIVE) != 0
    );
}

/**
 * @brief Checks whether a Shape is the root Shape (has no parent).
 *
 * @param shape  The Shape to check.
 * @return       true if the Shape's parentShape is nullptr, false otherwise.
 */
inline bool isRootShape(Shape* shape) {
    return shape && shape->parentShape == nullptr;
}

/**
 * @brief Checks whether a Shape has any accessor properties.
 *
 * @param shape  The Shape to check.
 * @return       true if HAS_ACCESSORS is set, false otherwise.
 */
inline bool hasShapeAccessors(Shape* shape) {
    return shape && (shape->shapeFlags & stuff::shapeFlags::HAS_ACCESSORS) != 0;
}

/**
 * @brief Checks whether a Shape is frozen.
 *
 * A frozen Shape cannot accept new property transitions.
 *
 * @param shape  The Shape to check.
 * @return       true if IS_FROZEN is set, false otherwise.
 */
inline bool isShapeFrozen(Shape* shape) {
    return shape && (shape->shapeFlags & stuff::shapeFlags::IS_FROZEN) != 0;
}

/**
 * @brief Sets or clears the frozen flag on a Shape.
 *
 * @param shape      The Shape to modify.
 * @param isFrozen   If true, sets IS_FROZEN; if false, clears it.
 */
inline void setShapeFrozen(Shape* shape, bool isFrozen = true) {
    if (isFrozen) {
        shape->shapeFlags |= stuff::shapeFlags::IS_FROZEN;
    } else {
        shape->shapeFlags &= ~stuff::shapeFlags::IS_FROZEN;
    }
}

/**
 * @brief Checks whether a Shape uses hash-table mode for its transition table.
 *
 * @param shape  The Shape to check.
 * @return       true if IS_HASH_TABLE_MODE is set, false otherwise.
 */
inline bool isShapeHashTableMode(Shape* shape) {
    return shape && (shape->shapeFlags & stuff::shapeFlags::IS_HASH_TABLE_MODE) != 0;
}

/**
 * @brief Sets or clears the hash-table mode flag on a Shape.
 *
 * @param shape           The Shape to modify.
 * @param isHashTableMode If true, sets IS_HASH_TABLE_MODE; if false, clears it.
 */
inline void setShapeHashTableMode(Shape* shape, bool isHashTableMode = true) {
    if (isHashTableMode) {
        shape->shapeFlags |= stuff::shapeFlags::IS_HASH_TABLE_MODE;
    } else {
        shape->shapeFlags &= ~stuff::shapeFlags::IS_HASH_TABLE_MODE;
    }
}

/**
 * @brief Checks whether a property is read-only.
 *
 * @param prop  The PropertyDescriptor to check.
 * @return      true if READONLY is set, false otherwise.
 */
inline bool isPropertyReadonly(const PropertyDescriptor* prop) {
    return prop && (prop->attributes & stuff::accessFlags::READONLY) != 0;
}

/**
 * @brief Checks whether a property is hidden from enumeration.
 *
 * @param prop  The PropertyDescriptor to check.
 * @return      true if HIDDEN is set, false otherwise.
 */
inline bool isPropertyHidden(const PropertyDescriptor* prop) {
    return prop && (prop->attributes & stuff::accessFlags::HIDDEN) != 0;
}

/**
 * @brief Checks whether a property is a getter accessor.
 *
 * @param prop  The PropertyDescriptor to check.
 * @return      true if IS_GETTER is set, false otherwise.
 */
inline bool isPropertyGetter(const PropertyDescriptor* prop) {
    return prop && (prop->attributes & stuff::accessFlags::IS_GETTER) != 0;
}

/**
 * @brief Checks whether a property is a setter accessor.
 *
 * @param prop  The PropertyDescriptor to check.
 * @return      true if IS_SETTER is set, false otherwise.
 */
inline bool isPropertySetter(const PropertyDescriptor* prop) {
    return prop && (prop->attributes & stuff::accessFlags::IS_SETTER) != 0;
}

/**
 * @brief Returns the PropertyDescriptor at a given index in a Shape.
 *
 * @param shape  The Shape to query.
 * @param index  The zero-based index into the property array.
 * @return       Pointer to the PropertyDescriptor, or nullptr if out of bounds.
 */
inline PropertyDescriptor* getPropertyAt(Shape* shape, uint16_t index) {
    if (!shape || index >= shape->propertyCount) return nullptr;
    return &shape->propArray[index];
}

/**
 * @brief Returns the TransitionEntry at a given index in a Shape's transition table.
 *
 * @param shape  The Shape to query.
 * @param index  The zero-based index into the transition table.
 * @return       Pointer to the TransitionEntry, or nullptr if out of bounds.
 */
inline TransitionEntry* getTransitionAt(Shape* shape, uint16_t index) {
    if (!shape || index >= shape->transitionCount) return nullptr;
    return &shape->transitionTable[index];
}

/**
 * @brief Returns the last PropertyDescriptor in a Shape's property array.
 *
 * @param shape  The Shape to query.
 * @return       Pointer to the last PropertyDescriptor, or nullptr if the Shape has no properties.
 */
inline PropertyDescriptor* getLastProperty(Shape* shape) {
    if (!shape || shape->propertyCount == 0) return nullptr;
    return &shape->propArray[shape->propertyCount - 1];
}

/**
 * @brief Finds a transition in a Shape whose target Shape ends with a property matching the given attributes.
 *
 * Scans the transition table for an entry where the property atom matches and the
 * last property of the target Shape has the expected attribute flags. Used by
 * transitionShape to detect reusable transition paths.
 *
 * @param shape       The Shape whose transition table to search.
 * @param propertyAtom The atom to match in the transition entry.
 * @param attributes  The expected attribute flags of the last property in the target Shape.
 * @return            Pointer to the matching TransitionEntry, or nullptr if not found.
 */
inline TransitionEntry* findTransition(
    Shape* shape, 
    atom propertyAtom, 
    uint16_t attributes
) {
    if (!shape || !shape->transitionTable) return nullptr;

    for (uint16_t i = 0; i < shape->transitionCount; i++) {
        TransitionEntry* transition = &shape->transitionTable[i];
        if (!transition->targetShape || transition->propertyAtom != propertyAtom) continue;

        PropertyDescriptor* lastProp = getLastProperty(transition->targetShape);
        if (lastProp && lastProp->attributes == attributes) return transition;
    }
    return nullptr;
}

/**
 * @brief Checks whether a Shape has any transition entry for the given property atom.
 *
 * @param shape        The Shape to check.
 * @param propertyAtom The atom to look for in the transition table.
 * @return             true if a transition on this atom exists, false otherwise.
 */
inline bool hasTransitionOn(Shape* shape, atom propertyAtom) {
    if (!shape || !shape->transitionTable) return false;

    for (uint16_t i = 0; i < shape->transitionCount; i++) {
        if (shape->transitionTable[i].propertyAtom == propertyAtom) return true;
    }

    return false;
}

/**
 * @brief Computes the depth of a Shape in the shape DAG (count of ancestors).
 *
 * Walks up the parentShape chain from the given Shape to the root.
 * The root Shape has depth 0, its direct children have depth 1, etc.
 *
 * @param shape  The Shape to measure.
 * @return       The number of parent hops to reach the root Shape.
 */
inline uint16_t getShapeChainDepth(Shape* shape) {
    uint16_t depth = 0;
    while (shape && shape->parentShape) { 
        shape = shape->parentShape; 
        depth++; 
    }
    return depth;
}

/**
 * @brief Mask for the 12-bit epoch value stored in Shape::shapeFlags.
 *
 * The epoch occupies bits 4-15 of shapeFlags (a 12-bit field supporting
 * values 0–4095). The lower 4 bits hold stuff::shapeFlags constants.
 * This mask isolates the raw 12-bit value before shifting.
 */
#define SHAPE_EPOCH_RAW_MASK 0x0FFF // 12 low bits

/**
 * @brief Retrieves the 12-bit epoch value from a Shape's flags.
 *
 * The epoch is stored in bits 4-15 of shapeFlags and is used for
 * versioning / cache invalidation of shape-related data.
 *
 * @param shape  The Shape to query.
 * @return       The epoch value (0–4095). Emits a warning and returns 4095 if shape is nullptr.
 */
inline uint16_t getShapeEpoche(Shape* shape) {
    if (shape == nullptr) [[unlikely]] {
        ::es::raiseble::warning(
            ::es::ErrorCode::InternalError,
            "Couldn't return epoche of non-exist shape!",
            __FILE__,
            __LINE__ - 4
        );
        return 4095;
    }
    return (shape->shapeFlags >> 4);
}

/**
 * @brief Sets the 12-bit epoch value on a Shape's flags.
 *
 * The epoch value is masked to 12 bits, shifted left by 4 positions,
 * and OR-ed into shapeFlags. Bits 0-3 (stuff::shapeFlags) are preserved.
 *
 * @param shape                The Shape to modify.
 * @param int12ValueOfEpoche   The new epoch value (0–4095).
 */
inline void setShapeEpoche(
    Shape* shape, // shape
    uint16_t int12ValueOfEpoche // new epoche (0-4095)
) {
    if (shape == nullptr) [[unlikely]] {
        ::es::raiseble::warning(
            ::es::ErrorCode::InternalError,
            "Couldn't set epoche of non-exist shape!",
            __FILE__,
            __LINE__ - 4
        );
        return;
    }

    int12ValueOfEpoche &= SHAPE_EPOCH_RAW_MASK;

    // Clear the old epoch while preserving the low flag bits.
    shape->shapeFlags = static_cast<uint16_t>(
        (shape->shapeFlags & 0x000Fu) |
        static_cast<uint16_t>((int12ValueOfEpoche & SHAPE_EPOCH_RAW_MASK) << 4)
    );
    return;
}

/**
 * @brief Creates a fully "baked" Shape by applying an array of properties at once.
 *
 * @details This bypasses the sequential transition DAG creation. Instead of 
 *          triggering multiple shape transitions, it directly allocates and 
 *          initializes a Shape with the provided property descriptors in a single step.
 *          The new Shape is appended to the end of the MetaArena's doubly-linked shape list.
 * 
 * @param arena        The MetaArena to allocate the Shape and its arrays in.
 * @param props        Pointer to the array of PropertyDescriptors to bake.
 * @param propCount    Number of properties in the array.
 * @param parentShape  Optional parent Shape in the transition DAG (can be nullptr for root-like formed shapes).
 * @return             Pointer to the newly created and baked Shape, or nullptr if arena is invalid.
 *
 * @code
 * PropertyDescriptor props[] = {
 *     makePropertyInShape(atom("x"), 0, false, false, false, false),
 *     makePropertyInShape(atom("y"), 1, false, false, false, false)
 * };
 * Shape* bakedShape = formShape(arena, props, 2, rootShape);
 * @endcode
 */
inline Shape* formShape(
    MetaArena* arena,
    const PropertyDescriptor* props,
    sizeT propCount,
    Shape* parentShape = nullptr
) {
    if (!arena) [[unlikely]] return nullptr;
    if (propCount > UINT16_MAX) return nullptr;

    Shape* newShape = static_cast<Shape*>(arena->metalloc(sizeof(Shape), alignof(Shape)));
    if (!newShape) [[unlikely]] return nullptr;

    newShape->parentShape = parentShape;
    newShape->arena = arena;
    newShape->propertyCount = static_cast<uint16_t>(propCount);
    newShape->transitionCount = 0;
    newShape->transitionCapacity = 0;
    newShape->transitionTable = nullptr;
    
    uint16_t flags = 0;
    if (parentShape && (parentShape->shapeFlags & stuff::shapeFlags::HAS_ACCESSORS)) {
        flags |= stuff::shapeFlags::HAS_ACCESSORS;
    }
    for (sizeT i = 0; i < propCount; ++i) {
        if ((props[i].attributes & (stuff::accessFlags::IS_GETTER | stuff::accessFlags::IS_SETTER)) != 0) {
            flags |= stuff::shapeFlags::HAS_ACCESSORS;
            break;
        }
    }
    newShape->shapeFlags = flags;

    if (propCount > 0) {
        sizeT propArrayBytes = propCount * sizeof(PropertyDescriptor);
        newShape->propArray = static_cast<PropertyDescriptor*>(arena->metalloc(propArrayBytes));
        if (!newShape->propArray) [[unlikely]] {
            arena->metarecycle(newShape, sizeof(Shape));
            return nullptr;
        }

        for (sizeT i = 0; i < propCount; ++i) {
            newShape->propArray[i] = props[i];
        }
    } else {
        newShape->propArray = nullptr;
    }

    {
        newShape->nextShapeInArena = nullptr;
        
        Shape* tail = arena->getLastAllocatedShape();
        
        if (tail) {
            tail->nextShapeInArena = newShape;
            newShape->prevShapeInArena = tail;
        } else {
            newShape->prevShapeInArena = nullptr;
        }
        arena->setLastAllocatedShape(newShape);
    }

    return newShape;
}

}