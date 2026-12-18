//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//
#include "CorLib.h"

HRESULT Library_corlib_native_System_Runtime_ExceptionServices_ExceptionDispatchInfo::Throw___VOID(
    CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_Thread *th = stack.m_owningThread;
    CLR_RT_HeapBlock *pThis = stack.This();
    HRESULT traceResult;
    FAULT_ON_NULL(pThis);

    th->m_currentException.Assign(pThis[FIELD___exception]);

    // this frame is not part of the trace, as in .NET
    traceResult = Library_corlib_native_System_Exception::SetStackTrace(
        th->m_currentException,
        stack.Caller(),
        &pThis[FIELD___stackTrace]);

    if (FAILED(traceResult))
    {
        pThis = stack.This();

        th->m_currentException.Dereference()[Library_corlib_native_System_Exception::FIELD___stackTrace].Assign(
            pThis[FIELD___stackTrace]);
    }

    NANOCLR_SET_AND_LEAVE(CLR_E_PROCESS_EXCEPTION);

    NANOCLR_NOCLEANUP();
}
