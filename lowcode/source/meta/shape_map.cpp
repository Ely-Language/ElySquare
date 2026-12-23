// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Chebishh

#include "meta/shape_map.h"
#include "meta/starid.h"

namespace ESLowcode {

namespace {
void appendShapeToArena(MetaArena* arena, Shape* shape) {
    shape->nextShapeInArena = nullptr;
    shape->prevShapeInArena = arena->getLastAllocatedShape();
    if (shape->prevShapeInArena) {
        shape->prevShapeInArena->nextShapeInArena = shape;
    }
    arena->setLastAllocatedShape(shape);
}
}

Shape* createRootShape(MetaArena* arena) {
    if (!arena) [[unlikely]] return nullptr;

    void* ptr = arena->metalloc(sizeof(Shape), alignof(Shape));
    if (!ptr) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "Error while allocating the memory for root shape",
            __FILE__, __LINE__
        );
    }

    Shape* shape = new (ptr) Shape();
    shape->parentShape = nullptr;
    shape->arena = arena;
    shape->shapeFlags = 0;
    shape->propertyCount = 0;
    shape->propArray = nullptr;
    shape->transitionCount = 0;
    shape->transitionCapacity = 0;
    shape->transitionTable = nullptr;

    appendShapeToArena(arena, shape);
    return shape;
}

Shape* makeShape(Shape* parent, uint16_t atomFlags) {
    if (!parent || !parent->arena) [[unlikely]] return nullptr;
    if (parent->propertyCount == UINT16_MAX) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::RuntimeError,
            "Shape property count overflow",
            __FILE__, __LINE__
        );
    }

    void* ptr = parent->arena->metalloc(sizeof(Shape), alignof(Shape));
    if (!ptr) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "Failed to get memory for new Shape",
            __FILE__, __LINE__
        );
    }

    Shape* child = new (ptr) Shape();
    child->parentShape = parent;
    child->arena = parent->arena;
    child->shapeFlags = getShapeFlags(parent, atomFlags);
    child->transitionCount = 0;
    child->transitionCapacity = 0;
    child->transitionTable = nullptr;
    child->propertyCount = static_cast<uint16_t>(parent->propertyCount + 1);

    void* propArrayPtr = child->arena->metalloc(
        sizeof(PropertyDescriptor) * child->propertyCount,
        alignof(PropertyDescriptor)
    );
    if (!propArrayPtr) [[unlikely]] {
        child->arena->metarecycle(child, sizeof(Shape));
        ::es::raiseble::panic(
            ::es::ErrorCode::OutOfMemory,
            "Failed to get memory for new Shape properties",
            __FILE__, __LINE__
        );
    }

    PropertyDescriptor* propDescArr =
        new (propArrayPtr) PropertyDescriptor[child->propertyCount]();
    if (parent->propertyCount) {
        for (uint16_t i = 0; i < parent->propertyCount; i++) {
            propDescArr[i] = parent->propArray[i];
        }
    }
    child->propArray = propDescArr;

    appendShapeToArena(parent->arena, child);
    return child;
}

PropertyDescriptor makePropertyInShape(
    atom nameAtom,
    uint16_t propertyValueOffsetIndex,
    bool isReadonly,
    bool isHidden,
    bool isGetter,
    bool isSetter
) {
    if (!nameAtom) [[unlikely]] {
        ::es::raiseble::warning(
            ::es::ErrorCode::TypeNotRegistered,
            "Invalid attempt to create Shape property descriptor",
            __FILE__, __LINE__
        );
        return PropertyDescriptor();
    }

    PropertyDescriptor property = PropertyDescriptor();
    // Shapes outlive ordinary str values; keep the key atom interned while
    // the property descriptor/transition references it.
    ::ESLowcode::pinCurrentAtom(nameAtom);
    property.nameAtom = nameAtom;
    property.offsetIndex = propertyValueOffsetIndex;
    property.attributes = 0U;
    if (isReadonly) property.attributes |= stuff::accessFlags::READONLY;
    if (isHidden) property.attributes |= stuff::accessFlags::HIDDEN;
    if (isGetter) property.attributes |= stuff::accessFlags::IS_GETTER;
    if (isSetter) property.attributes |= stuff::accessFlags::IS_SETTER;
    return property;
}

Shape* createTransition(
    Shape* currentShape,
    atom propertyAtom,
    uint16_t offset,
    bool isReadonly,
    bool isHidden,
    bool isGetter,
    bool isSetter
) {
    if (currentShape == nullptr) [[unlikely]] return nullptr;
    if (isShapeFrozen(currentShape)) [[unlikely]] return nullptr;

    uint16_t transitionIdx = currentShape->transitionCount;

    if (static_cast<size_t>(currentShape->transitionCount) + 1 >
        currentShape->transitionCapacity) {
        const sizeT newCapacity = stuff::getNextTransitionCapacity(
            currentShape->transitionCapacity
        );
        if (newCapacity > UINT16_MAX) [[unlikely]] {
            ::es::raiseble::panic(
                ::es::ErrorCode::OutOfMemory,
                "Shape transition table too large (> UINT16_MAX entries)",
                __FILE__, __LINE__
            );
        }

        void* ptr = currentShape->arena->metalloc(
            sizeof(TransitionEntry) * newCapacity,
            alignof(TransitionEntry)
        );
        if (!ptr) [[unlikely]] {
            ::es::raiseble::panic(
                ::es::ErrorCode::OutOfMemory,
                "Failed to get memory for Shape transition",
                __FILE__, __LINE__
            );
        }

        TransitionEntry* newTransitionTable =
            new (ptr) TransitionEntry[newCapacity]();
        for (size_t i = 0; i < currentShape->transitionCount; i++) {
            newTransitionTable[i] = currentShape->transitionTable[i];
        }
        if (currentShape->transitionTable) {
            currentShape->arena->metarecycle(
                currentShape->transitionTable,
                sizeof(TransitionEntry) * currentShape->transitionCapacity
            );
        }
        currentShape->transitionTable = newTransitionTable;
        currentShape->transitionCapacity = static_cast<uint16_t>(newCapacity);
        transitionIdx = currentShape->transitionCount;
    }

    PropertyDescriptor property = makePropertyInShape(
        propertyAtom, offset, isReadonly, isHidden, isGetter, isSetter
    );
    if (!property.nameAtom) return nullptr;

    Shape* child = makeShape(currentShape, property.attributes);
    if (!child) return nullptr;

    child->propArray[child->propertyCount - 1] = property;
    currentShape->transitionTable[transitionIdx] = transiteTo(child, propertyAtom);
    currentShape->transitionCount++;
    return child;
}

Shape* transitionShape(
    Shape* currentShape,
    atom propertyAtom,
    uint16_t offset,
    bool isReadonly,
    bool isHidden,
    bool isGetter,
    bool isSetter
) {
    if (currentShape == nullptr) [[unlikely]] return nullptr;
    if (isShapeFrozen(currentShape)) [[unlikely]] return nullptr;

    uint16_t attributes = 0U;
    if (isReadonly) attributes |= stuff::accessFlags::READONLY;
    if (isHidden) attributes |= stuff::accessFlags::HIDDEN;
    if (isGetter) attributes |= stuff::accessFlags::IS_GETTER;
    if (isSetter) attributes |= stuff::accessFlags::IS_SETTER;

    if (currentShape->transitionTable != nullptr) {
        TransitionEntry* transition =
            findTransition(currentShape, propertyAtom, attributes);
        if (transition != nullptr) return transition->targetShape;
    }

    return createTransition(
        currentShape, propertyAtom, offset,
        isReadonly, isHidden, isGetter, isSetter
    );
}

void killShape(Shape* shape) {
    if (shape == nullptr) [[unlikely]] return;

    // Unlink the tail pointer if this shape was the most recent allocation.
    if (shape->arena && shape->arena->getLastAllocatedShape() == shape) {
        shape->arena->setLastAllocatedShape(shape->prevShapeInArena);
    }

    if (shape->propertyCount != 0 && shape->propArray) {
        shape->arena->metarecycle(
            shape->propArray,
            sizeof(PropertyDescriptor) * shape->propertyCount
        );
    }
    if (shape->transitionCapacity != 0 && shape->transitionTable) {
        shape->arena->metarecycle(
            shape->transitionTable,
            sizeof(TransitionEntry) * shape->transitionCapacity
        );
    }
    shape->arena->metarecycle(shape, sizeof(Shape));
}

void forgetShape(Shape* shape) {
    if (shape == nullptr) [[unlikely]] return;
    if (shape->prevShapeInArena == nullptr && shape->parentShape == nullptr) {
        return; // root shape
    }

    if (shape->prevShapeInArena == nullptr) [[unlikely]] {
        ::es::raiseble::panic(
            ::es::ErrorCode::InternalError,
            "Non-root shape with null prevShapeInArena (corrupted list)",
            __FILE__, __LINE__
        );
    }

    if (shape->arena && shape == shape->arena->getLastAllocatedShape()) {
        shape->arena->setLastAllocatedShape(shape->prevShapeInArena);
    }

    if (shape->nextShapeInArena != nullptr) {
        shape->nextShapeInArena->prevShapeInArena = shape->prevShapeInArena;
    }
    if (shape->prevShapeInArena) {
        shape->prevShapeInArena->nextShapeInArena = shape->nextShapeInArena;
    }
    shape->nextShapeInArena = nullptr;
    shape->prevShapeInArena = nullptr;

    if (shape->parentShape) {
        const uint16_t count = shape->parentShape->transitionCount;
        for (uint16_t i = 0; i < count; ++i) {
            if (shape->parentShape->transitionTable[i].targetShape == shape) {
                shape->parentShape->transitionTable[i] =
                    shape->parentShape->transitionTable[count - 1];
                shape->parentShape->transitionCount = static_cast<uint16_t>(count - 1);
                shape->parentShape = nullptr;
                return;
            }
        }
    }
    shape->parentShape = nullptr;
}

sizeT sweepOrphanedShapes(MetaArena* metaArena) {
    if (!metaArena) return 0;
    Shape* last = metaArena->getLastAllocatedShape();
    if (!last) [[unlikely]] return 0;

    sizeT killed = 0;
    Shape* current = last;
    while (current != nullptr) {
        Shape* prev = current->prevShapeInArena;
        const bool isRoot = (current->parentShape == nullptr);
        if (!isShapeAlive(current) && !isRoot) {
            forgetShape(current);
            killShape(current);
            killed++;
        } else {
            current->shapeFlags &= ~(stuff::shapeFlags::IS_MARKED_ALIVE);
        }
        current = prev;
    }
    return killed;
}

}