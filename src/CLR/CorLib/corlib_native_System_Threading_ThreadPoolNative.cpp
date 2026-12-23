//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//
#include "CorLib.h"

HRESULT Library_corlib_native_System_Threading_ThreadPoolNative::Enqueue___STATIC__VOID__OBJECT__OBJECT(
    CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock *callback = stack.Arg0().Dereference();

    if (callback == nullptr)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_ARGUMENT_NULL);
    }

    if (callback->DataType() != DATATYPE_DELEGATE_HEAD)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_PARAMETER);
    }

    NANOCLR_CHECK_HRESULT(g_CLR_RT_ExecutionEngine.EnqueueThreadPoolWork(stack.Arg0(), stack.Arg1()));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_Threading_ThreadPoolNative::GetInfo___STATIC__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    stack.SetResult_I4((CLR_INT32)g_CLR_RT_ExecutionEngine.GetThreadPoolInfo(stack.Arg0().NumericByRef().s4));

    NANOCLR_NOCLEANUP_NOLABEL();
}

HRESULT Library_corlib_native_System_Threading_ThreadPoolNative::SetMaxThreads___STATIC__BOOLEAN__I4(
    CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_INT32 maxThreads = stack.Arg0().NumericByRef().s4;

    if (maxThreads < 1 || maxThreads > NANOCLR_THREADPOOL_MAX_THREADS)
    {
        stack.SetResult_Boolean(false);
    }
    else
    {
        g_CLR_RT_ExecutionEngine.m_threadPoolMax = (CLR_UINT32)maxThreads;
        g_CLR_RT_ExecutionEngine.SpawnThreadPoolWork();
        stack.SetResult_Boolean(true);
    }

    NANOCLR_NOCLEANUP_NOLABEL();
}
