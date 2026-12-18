//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//

#include "CorLib.h"

HRESULT Library_corlib_native_System_Threading_Interlocked::Increment___STATIC__I4__BYREF_I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();
    {
        CLR_RT_HeapBlock heapLocation;

        NANOCLR_CHECK_HRESULT(heapLocation.LoadFromReference(stack.Arg0()));
        signed int &location = heapLocation.NumericByRef().s4;

        // Increment the value passed by reference
        location++;

        SetResult_INT32(stack, location);

        NANOCLR_CHECK_HRESULT(heapLocation.StoreToReference(stack.Arg0(), 0));
    }
    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_Threading_Interlocked::Decrement___STATIC__I4__BYREF_I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();
    {
        CLR_RT_HeapBlock heapLocation;

        NANOCLR_CHECK_HRESULT(heapLocation.LoadFromReference(stack.Arg0()));
        signed int &location = heapLocation.NumericByRef().s4;

        // Decrement the value passed by reference
        location--;

        SetResult_INT32(stack, location);

        NANOCLR_CHECK_HRESULT(heapLocation.StoreToReference(stack.Arg0(), 0));
    }
    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_Threading_Interlocked::Exchange___STATIC__I4__BYREF_I4__I4(
    CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();
    {
        CLR_RT_HeapBlock heapLocation;

        NANOCLR_CHECK_HRESULT(heapLocation.LoadFromReference(stack.Arg0()));
        signed int &location = heapLocation.NumericByRef().s4;

        // Always return value of first parameter
        signed int retVal = location;
        // Move second parameter into the first.
        location = stack.Arg1().NumericByRef().s4;

        SetResult_INT32(stack, retVal);

        NANOCLR_CHECK_HRESULT(heapLocation.StoreToReference(stack.Arg0(), 0));
    }
    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_Threading_Interlocked::CompareExchange___STATIC__I4__BYREF_I4__I4__I4(
    CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();
    {
        CLR_RT_HeapBlock heapLocation;

        NANOCLR_CHECK_HRESULT(heapLocation.LoadFromReference(stack.Arg0()));
        signed int &location = heapLocation.NumericByRef().s4;

        // Always return value of first parameter
        signed int retVal = location;
        // Exchange value if first and third parameters has equal value.
        if (stack.Arg2().NumericByRef().s4 == location)
        {
            location = stack.Arg1().NumericByRef().s4;
        }

        SetResult_INT32(stack, retVal);

        NANOCLR_CHECK_HRESULT(heapLocation.StoreToReference(stack.Arg0(), 0));
    }
    NANOCLR_NOCLEANUP();
}

static HRESULT ExchangeReference(CLR_RT_StackFrame &stack, const CLR_RT_HeapBlock *comparand)
{
    NANOCLR_HEADER();
    {
        CLR_RT_HeapBlock current;

        NANOCLR_CHECK_HRESULT(current.LoadFromReference(stack.Arg0()));

        stack.PushValueAndAssign(current);

        if (comparand == nullptr || CLR_RT_HeapBlock::ObjectsEqual(current, *comparand, true))
        {
            NANOCLR_CHECK_HRESULT(stack.Arg1().StoreToReference(stack.Arg0(), 0));
        }
    }
    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_Threading_Interlocked::Exchange___STATIC__OBJECT__BYREF_OBJECT__OBJECT(
    CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return ExchangeReference(stack, nullptr);
}

HRESULT Library_corlib_native_System_Threading_Interlocked::
    CompareExchange___STATIC__OBJECT__BYREF_OBJECT__OBJECT__OBJECT(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return ExchangeReference(stack, &stack.Arg2());
}

HRESULT Library_corlib_native_System_Threading_Interlocked::
    Exchange___STATIC__GENERICTYPE__BYREF_GENERICTYPE__GENERICTYPE(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return ExchangeReference(stack, nullptr);
}

HRESULT Library_corlib_native_System_Threading_Interlocked::
    CompareExchange___STATIC__GENERICTYPE__BYREF_GENERICTYPE__GENERICTYPE__GENERICTYPE(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return ExchangeReference(stack, &stack.Arg2());
}
