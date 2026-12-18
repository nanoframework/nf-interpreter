//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//
#include "CorLib.h"

HRESULT Library_corlib_native_System_Threading_WaitHandle::WaitOne___BOOLEAN__I4__BOOLEAN(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_CHECK_HRESULT(Wait(stack, stack.Arg1(), stack.Arg2(), &stack.ThisRef(), 1, false));

    stack.SetResult_Boolean(stack.m_owningThread->m_waitForObject_Result != CLR_RT_Thread::TH_WAIT_RESULT_TIMEOUT);

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_Threading_WaitHandle::
    WaitMultiple___STATIC__I4__SZARRAY_SystemThreadingWaitHandle__I4__BOOLEAN__BOOLEAN(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock_Array *arr = stack.Arg0().DereferenceArray();
    FAULT_ON_NULL(arr);

    NANOCLR_CHECK_HRESULT(Wait(
        stack,
        stack.Arg1(),
        stack.Arg2(),
        (CLR_RT_HeapBlock *)arr->GetFirstElement(),
        arr->m_numOfElements,
        stack.Arg3().NumericByRef().s1 == 1));

    stack.SetResult_I4(stack.m_owningThread->m_waitForObject_Result);

    NANOCLR_NOCLEANUP();
}

//--//

static HRESULT GetSignalTarget(CLR_RT_HeapBlock &reference, CLR_RT_HeapBlock *&target)
{
    NANOCLR_HEADER();

    if (reference.DataType() != DATATYPE_OBJECT)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
    }

    target = reference.Dereference();

    if (target == nullptr)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_ARGUMENT_NULL);
    }

    if (target->DataType() == DATATYPE_REFLECTION)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
    }

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_Threading_WaitHandle::SignalObject___STATIC__VOID__OBJECT(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock *target;

    NANOCLR_CHECK_HRESULT(GetSignalTarget(stack.Arg0(), target));

    if (CLR_RT_ExecutionEngine::IsInstanceOf(stack.Arg0(), g_CLR_RT_WellKnownTypes.Thread))
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
    }

    CLR_RT_HeapBlock_WaitForObject::SignalObject(*target);

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_Threading_WaitHandle::ResetObject___STATIC__VOID__OBJECT(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock *target;

    NANOCLR_CHECK_HRESULT(GetSignalTarget(stack.Arg0(), target));

    if (CLR_RT_ExecutionEngine::IsInstanceOf(stack.Arg0(), g_CLR_RT_WellKnownTypes.Thread))
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
    }

    target->ResetFlags(CLR_RT_HeapBlock::HB_Signaled);

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_Threading_WaitHandle::WaitObject___STATIC__BOOLEAN__OBJECT__I4(
    CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock *target;

    NANOCLR_CHECK_HRESULT(GetSignalTarget(stack.Arg0(), target));

    NANOCLR_CHECK_HRESULT(Wait(stack, stack.Arg1(), stack.Arg1(), &stack.Arg0(), 1, false));

    stack.SetResult_Boolean(stack.m_owningThread->m_waitForObject_Result != CLR_RT_Thread::TH_WAIT_RESULT_TIMEOUT);

    NANOCLR_NOCLEANUP();
}

//--//

void Library_corlib_native_System_Threading_WaitHandle::Set(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock *pThis = stack.This();

    CLR_RT_HeapBlock_WaitForObject::SignalObject(*pThis);

    stack.SetResult_Boolean(true);
}

void Library_corlib_native_System_Threading_WaitHandle::Reset(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock *pThis = stack.This();

    pThis->ResetFlags(CLR_RT_HeapBlock::HB_Signaled);

    stack.SetResult_Boolean(true);
}

HRESULT Library_corlib_native_System_Threading_WaitHandle::Wait(
    CLR_RT_StackFrame &stack,
    CLR_RT_HeapBlock &blkTimeout,
    CLR_RT_HeapBlock &blkExitContext,
    CLR_RT_HeapBlock *objects,
    int cObjects,
    bool fWaitAll)
{
    (void)blkExitContext;

    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_INT64 timeExpire;

    NANOCLR_CHECK_HRESULT(g_CLR_RT_ExecutionEngine.InitTimeout(timeExpire, blkTimeout.NumericByRef().s4));

    NANOCLR_CHECK_HRESULT(
        CLR_RT_HeapBlock_WaitForObject::WaitForSignal(stack, timeExpire, objects, cObjects, fWaitAll));

    NANOCLR_NOCLEANUP();
}
