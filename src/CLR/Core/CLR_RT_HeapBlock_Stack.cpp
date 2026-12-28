//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//

#include "Core.h"

#if CONFIG_API_NANOFRAMEWORK_SYSTEM_COLLECTIONS
#include <nf_system_collections.h>

////////////////////////////////////////////////////////////////////////////////////////////////////
HRESULT CLR_RT_HeapBlock_Stack::Pop(CLR_RT_HeapBlock *&value)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock_Array *array = GetArray();
    CLR_INT32 size = GetSize();
    CLR_RT_HeapBlock *removed;

    if (size == 0)
        NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_OPERATION);

    removed = (CLR_RT_HeapBlock *)array->GetElement(array->m_numOfElements - size);

    value = removed->Dereference();

    removed->SetObjectReference(nullptr);

    SetSize(size - 1);
    IncrementVersion();

    NANOCLR_NOCLEANUP();
}

// May Trigger GC, but parameter value will be protected
HRESULT CLR_RT_HeapBlock_Stack::Push(CLR_RT_HeapBlock *value)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock_Array *array = GetArray();
    CLR_INT32 size = GetSize();
    CLR_INT32 capacity = array->m_numOfElements;

    if (size == capacity)
    {
        // Set new capacity
        CLR_RT_HeapBlock newArrayHB;
        CLR_RT_HeapBlock_Array *newArray;

        // Protect value from GC, in case CreateInstance triggers one
        CLR_RT_HeapBlock valueHB;

        valueHB.SetObjectReference(value);
        CLR_RT_ProtectFromGC gc(valueHB);

        capacity *= 2;

        NANOCLR_CHECK_HRESULT(
            CLR_RT_HeapBlock_Array::CreateInstance(newArrayHB, capacity, g_CLR_RT_WellKnownTypes.Object));

        newArray = newArrayHB.DereferenceArray();

        memcpy(newArray->GetElement(size), array->GetFirstElement(), size * sizeof(CLR_RT_HeapBlock));

        SetArray(newArray);
        array = newArray;
    }

    size++;

    ((CLR_RT_HeapBlock *)array->GetElement(capacity - size))->SetObjectReference(value);

    SetSize(size);
    IncrementVersion();

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_HeapBlock_Stack::Peek(CLR_RT_HeapBlock *&value)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock_Array *array = GetArray();
    CLR_INT32 size = GetSize();

    if (size == 0)
        NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_OPERATION);

    value = ((CLR_RT_HeapBlock *)array->GetElement(array->m_numOfElements - size))->Dereference();

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_HeapBlock_Stack::Clear()
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock_Array *array = GetArray();
    CLR_INT32 size = GetSize();

    NANOCLR_CHECK_HRESULT(array->ClearElements(array->m_numOfElements - size, size));

    SetSize(0);
    IncrementVersion();

    NANOCLR_NOCLEANUP();
}

//--//

CT_ASSERT(
    Library_nf_system_collections_System_Collections_Stack__FIELD___array ==
    Library_nf_system_collections_System_Collections_Stack::FIELD___array);
CT_ASSERT(
    Library_nf_system_collections_System_Collections_Stack__FIELD___size ==
    Library_nf_system_collections_System_Collections_Stack::FIELD___size);
CT_ASSERT(
    Library_nf_system_collections_System_Collections_Stack__FIELD___version ==
    Library_nf_system_collections_System_Collections_Stack::FIELD___version);

#endif
