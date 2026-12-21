//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//
#include "Core.h"

////////////////////////////////////////////////////////////////////////////////////////////////////

HRESULT CLR_RT_StackFrame::Push(CLR_RT_Thread *th, const CLR_RT_MethodDef_Instance &callInst, CLR_INT32 extraBlocks)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_StackFrame *stack;
    CLR_RT_StackFrame *caller;
    CLR_RT_Assembly *assm;
    const CLR_RECORD_METHODDEF *md;
    const CLR_RT_MethodDef_Instance *callInstPtr = &callInst;
    CLR_UINT32 sizeLocals;
    CLR_UINT32 sizeEvalStack;
    CLR_RT_MethodHandler impl = nullptr;

#if defined(PLATFORM_WINDOWS_EMULATOR)
    if (s_CLR_RT_fTrace_SimulateSpeed > c_CLR_RT_Trace_None)
    {
        CLR_PROF_Handler::SuspendTime();

        HAL_Windows_FastSleep(g_HAL_Configuration_Windows.TicksPerMethodCall);

        CLR_PROF_Handler::ResumeTime();
    }
#endif

    assm = callInstPtr->assembly;
    md = callInstPtr->target;

    sizeLocals = md->localsCount;
#ifndef NANOCLR_NO_IL_INLINE
    sizeEvalStack = md->lengthEvalStack + CLR_RT_StackFrame::c_OverheadForNewObjOrInteropMethod + 1;
#else
    sizeEvalStack = md->lengthEvalStack + CLR_RT_StackFrame::c_OverheadForNewObjOrInteropMethod;
#endif

    //--//

    caller = th->CurrentFrame();

    //--//

    // fail before allocating: a frame that isn't linked to a thread stays in the heap and crashes compaction
    if (!(md->flags & CLR_RECORD_METHODDEF::MD_DelegateInvoke))
    {
        if (md->flags & CLR_RECORD_METHODDEF::MD_Native)
        {
            // rva holds the native slot index for native methods
            if (assm->nativeCode == nullptr || md->rva >= assm->nativeCodeCount ||
                (impl = assm->nativeCode[md->rva]) == nullptr)
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
            }
        }
        else if (md->rva == CLR_EmptyIndex)
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
        }
    }

    //--//

    //
    // Allocate memory for the runtime state.
    //
    {
        CLR_UINT32 memorySize = sizeLocals + sizeEvalStack;

        if (extraBlocks > 0)
            memorySize += extraBlocks;
#ifndef NANOCLR_NO_IL_INLINE
        if (memorySize < c_MinimumStack)
        {
            sizeEvalStack += c_MinimumStack - memorySize;
            memorySize = c_MinimumStack;
        }
#else
        if (memorySize < c_MinimumStack)
            memorySize = c_MinimumStack;
#endif

#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
#endif

        memorySize += CONVERTFROMSIZETOHEAPBLOCKS(offsetof(CLR_RT_StackFrame, m_extension));

#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif

        stack = EVENTCACHE_EXTRACT_NODE_AS_BLOCKS(
            g_CLR_RT_EventCache,
            CLR_RT_StackFrame,
            DATATYPE_STACK_FRAME,
            0,
            memorySize);
        CHECK_ALLOCATION(stack);
    }

    //--//

    { //
        stack->m_owningSubThread =
            th->CurrentSubThread();   // CLR_RT_SubThread*         m_owningSubThread;  // EVENT HEAP - NO RELOCATION -
        stack->m_owningThread = th;   // CLR_RT_Thread*            m_owningThread;     // EVENT HEAP - NO RELOCATION -
                                      // CLR_UINT32                m_flags;
                                      //
        stack->m_call = *callInstPtr; // CLR_RT_MethodDef_Instance m_call;
        stack->m_call.Normalize(*callInstPtr);
        //
        // CLR_RT_MethodHandler      m_nativeMethod;
        // CLR_PMETADATA             m_IPstart;          // ANY   HEAP - DO RELOCATION -
        // CLR_PMETADATA             m_IP;               // ANY   HEAP - DO RELOCATION -
        //
        stack->m_locals =
            stack->m_extension; // CLR_RT_HeapBlock*         m_locals;           // EVENT HEAP - NO RELOCATION -
        stack->m_evalStack =
            stack->m_extension +
            sizeLocals; // CLR_RT_HeapBlock*         m_evalStack;        // EVENT HEAP - NO RELOCATION -
        stack->m_evalStackPos =
            stack->m_evalStack; // CLR_RT_HeapBlock*         m_evalStackPos;     // EVENT HEAP - NO RELOCATION -
        stack->m_evalStackEnd =
            stack->m_evalStack +
            sizeEvalStack;            // CLR_RT_HeapBlock*         m_evalStackEnd;     // EVENT HEAP - NO RELOCATION -
        stack->m_arguments = nullptr; // CLR_RT_HeapBlock*         m_arguments;        // EVENT HEAP - NO RELOCATION -
                                      //
                                      // union
                                      // {
        stack->m_customState = 0;     //    CLR_UINT32             m_customState;
                                      //    void*                  m_customPointer;
                                      // };
                                      //
        // Initialize generic type context storage to invalid
        stack->m_genericTypeSpecStorage.Clear();

        // initialize localloc elements
        stack->m_localAllocCount = 0;
        for (CLR_INT32 i = 0; i < CLR_RT_StackFrame::c_Max_Localloc_Count; i++)
        {
            stack->m_localAllocs[i] = 0;
        }

        //
#ifndef NANOCLR_NO_IL_INLINE
        stack->m_inlineFrame = nullptr;
#endif
#if defined(NANOCLR_PROFILE_NEW_CALLS)
        stack->m_callchain.Enter(stack); // CLR_PROF_CounterCallChain m_callchain;
#endif
            //
            // CLR_RT_HeapBlock          m_extension[1];
            //
#if defined(ENABLE_NATIVE_PROFILER)
        stack->m_fNativeProfiled = stack->m_owningThread->m_fNativeProfiled;
#endif
#if defined(NANOCLR_APPDOMAINS)
        stack->m_appDomain = g_CLR_RT_ExecutionEngine.GetCurrentAppDomain();
#endif

        if (md->flags & CLR_RECORD_METHODDEF::MD_DelegateInvoke) // Special case for delegate calls.
        {
            stack->m_nativeMethod = (CLR_RT_MethodHandler)CLR_RT_Thread::Execute_DelegateInvoke;

            stack->m_flags = CLR_RT_StackFrame::c_MethodKind_Native;
            stack->m_IPstart = nullptr;
        }
        else if (md->flags & CLR_RECORD_METHODDEF::MD_Native)
        {
            stack->m_nativeMethod = impl;

            stack->m_flags = CLR_RT_StackFrame::c_MethodKind_Native;
            stack->m_IPstart = nullptr;
            stack->m_IP = nullptr;
        }
        else
        {
            stack->m_nativeMethod = (CLR_RT_MethodHandler)CLR_RT_Thread::Execute_IL;

            stack->m_flags = CLR_RT_StackFrame::c_MethodKind_Interpreted;
            stack->m_IPstart = assm->GetByteCode(md->rva);
            stack->m_IP = stack->m_IPstart;
        }

#if defined(ENABLE_NATIVE_PROFILER)
        if (stack->m_owningThread->m_fNativeProfiled == false && md->flags & CLR_RECORD_METHODDEF::MD_NativeProfiled)
        {
            stack->m_flags |= CLR_RT_StackFrame::c_NativeProfiled;
            stack->m_owningThread->m_fNativeProfiled = true;
        }
#endif

        //--//

        th->m_stackFrames.LinkAtBack(stack);

#if defined(NANOCLR_PROFILE_NEW_CALLS)
        g_CLR_PRF_Profiler.RecordFunctionCall(th, callInst);
#endif
    }

    if (md->localsCount)
    {
        NANOCLR_CHECK_HRESULT(g_CLR_RT_ExecutionEngine.InitializeLocals(stack->m_locals, callInst));
    }

    {
        CLR_UINT32 syncFlags = md->flags & (md->MD_Synchronized | md->MD_GloballySynchronized);

        if (syncFlags)
        {
            if (syncFlags & md->MD_Synchronized)
            {
                stack->m_flags |= c_NeedToSynchronize;
            }
            if (syncFlags & md->MD_GloballySynchronized)
            {
                stack->m_flags |= c_NeedToSynchronizeGlobally;
            }
        }
    }

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    stack->m_depth = stack->Caller()->Prev() ? stack->Caller()->m_depth + 1 : 0;

    if (g_CLR_RT_ExecutionEngine.m_breakpointsNum)
    {
        if (stack->m_call.DebuggingInfo().HasBreakpoint())
        {
            stack->m_flags |= CLR_RT_StackFrame::c_HasBreakpoint;
        }

        if (stack->m_owningThread->m_fHasJMCStepper || (stack->m_flags & c_HasBreakpoint) ||
            (caller->Prev() != nullptr && (caller->m_flags & c_HasBreakpoint)))
        {
            g_CLR_RT_ExecutionEngine.Breakpoint_StackFrame_Push(
                stack,
                CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_DEPTH_STEP_CALL);
        }
    }
#endif

    //--//

    if (caller->Prev() != nullptr && caller->m_nativeMethod == stack->m_nativeMethod)
    {
        if (stack->m_flags & CLR_RT_StackFrame::c_ProcessSynchronize)
        {
            stack->m_flags |= CLR_RT_StackFrame::c_CallerIsCompatibleForRet;
        }
        else
        {
            stack->m_flags |=
                CLR_RT_StackFrame::c_CallerIsCompatibleForCall | CLR_RT_StackFrame::c_CallerIsCompatibleForRet;
        }
    }

    //
    // If the arguments are in the caller's stack frame (var == 0), let's link the two.
    //
    if (extraBlocks < 0)
    {
#if defined(VIRTUAL_DEVICE)
        if (caller->m_evalStackPos > caller->m_evalStackEnd)
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_STACK_OVERFLOW);
        }
#endif

        //
        // Everything is set up correctly, pop the operands.
        //
        stack->m_arguments = &caller->m_evalStackPos[-md->argumentsCount];

        caller->m_evalStackPos = stack->m_arguments;

#if defined(VIRTUAL_DEVICE)
        if (stack->m_arguments < caller->m_evalStack)
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_STACK_UNDERFLOW);
        }
#endif
    }
    else
    {
        stack->m_arguments = stack->m_evalStackEnd;
    }

    NANOCLR_CLEANUP();

    NANOCLR_CLEANUP_END();
}

#ifndef NANOCLR_NO_IL_INLINE
bool CLR_RT_StackFrame::PushInline(
    CLR_PMETADATA &ip,
    CLR_RT_Assembly *&assm,
    CLR_RT_HeapBlock *&evalPos,
    CLR_RT_MethodDef_Instance &calleeInst,
    CLR_RT_HeapBlock *pThis)
{
    const CLR_RECORD_METHODDEF *md = calleeInst.target;

    if ((m_inlineFrame != nullptr) || // We can only support one inline at a time per stack call
        (m_evalStackEnd - evalPos) <= (md->argumentsCount + md->localsCount + md->lengthEvalStack +
                                       2) || // We must have enough space on the current stack for the inline method
        (m_nativeMethod != (CLR_RT_MethodHandler)CLR_RT_Thread::Execute_IL) || // We only support IL inlining
        (md->flags & ~CLR_RECORD_METHODDEF::MD_HasExceptionHandlers) >=
            CLR_RECORD_METHODDEF::MD_Constructor || // Do not try to inline constructors, etc because they require
                                                    // special processing
        (0 != (md->flags & CLR_RECORD_METHODDEF::MD_HasExceptionHandlers)) || // Exception handlers require a frame
        (0 != (md->flags & CLR_RECORD_METHODDEF::MD_Static)) || // Static methods also requires special processing
        (0 != (md->flags & CLR_RECORD_METHODDEF::MD_Native)) || // Make sure the callee is not an internal method
        (md->rva == CLR_EmptyIndex) ||                          // Make sure we have a valid IP address for the method
        !g_CLR_RT_EventCache.GetInlineFrameBuffer(
            &m_inlineFrame)) // Make sure we have an extra slot in the inline cache
    {
        return false;
    }

    CLR_PMETADATA ipTmp = calleeInst.assembly->GetByteCode(md->rva);

#if defined(PLATFORM_WINDOWS_EMULATOR)
    if (s_CLR_RT_fTrace_SimulateSpeed > c_CLR_RT_Trace_None)
    {
        CLR_PROF_Handler::SuspendTime();

        HAL_Windows_FastSleep(g_HAL_Configuration_Windows.TicksPerMethodCall);

        CLR_PROF_Handler::ResumeTime();
    }
#endif

    // make backup
    m_inlineFrame->m_frame.m_IP = ip;
    m_inlineFrame->m_frame.m_IPStart = m_IPstart;
    m_inlineFrame->m_frame.m_locals = m_locals;
    m_inlineFrame->m_frame.m_args = m_arguments;
    m_inlineFrame->m_frame.m_call = m_call;
    m_inlineFrame->m_frame.m_call.Normalize(m_call);
    m_inlineFrame->m_frame.m_evalStack = m_evalStack;
    m_inlineFrame->m_frame.m_evalPos = pThis;
    m_inlineFrame->m_frame.m_localAllocCount = m_localAllocCount;
    for (CLR_INT32 i = 0; i < c_Max_Localloc_Count; i++)
    {
        m_inlineFrame->m_frame.m_localAllocs[i] = m_localAllocs[i];
    }
    m_inlineFrame->m_frame.m_genericTypeSpecStorage = m_genericTypeSpecStorage;
    // Normalize: if the saved m_call.genericType was pointing at the live frame's storage,
    // redirect it to the copy inside the inline frame so the saved context is self-contained.
    if (m_call.genericType == &m_genericTypeSpecStorage)
    {
        m_inlineFrame->m_frame.m_call.genericType = &m_inlineFrame->m_frame.m_genericTypeSpecStorage;
    }

    // increment the evalPos pointer so that we don't corrupt the real stack
    evalPos++;
    evalPos[0].SetObjectReference(nullptr);
    assm = calleeInst.assembly;
    ip = ipTmp;

    m_arguments = pThis;
    m_locals = &m_evalStackEnd[-md->localsCount];
    m_call = calleeInst;
    m_call.Normalize(calleeInst);
    m_evalStackEnd = m_locals;
    m_evalStack = evalPos;
    m_evalStackPos = evalPos + 1;
    m_IPstart = ip;
    m_IP = ip;

    // initialize localloc for the inline frame
    m_localAllocCount = 0;
    for (CLR_INT32 i = 0; i < c_Max_Localloc_Count; i++)
    {
        m_localAllocs[i] = 0;
    }

    if (md->localsCount && FAILED(g_CLR_RT_ExecutionEngine.InitializeLocals(m_locals, calleeInst)))
    {
        // undo, so the regular Push runs and reports the failure
        RestoreFromInlineStack();
        g_CLR_RT_EventCache.FreeInlineBuffer(m_inlineFrame);
        m_inlineFrame = nullptr;

        ip = m_IP;
        assm = m_call.assembly;
        evalPos--;

        return false;
    }

    m_flags |= CLR_RT_StackFrame::c_MethodKind_Inlined;

    if (md->retValDataType != DATATYPE_VOID)
    {
        m_flags |= CLR_RT_StackFrame::c_InlineMethodHasReturnValue;
    }

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    m_depth++;

    if (g_CLR_RT_ExecutionEngine.m_breakpointsNum)
    {
        if (m_call.DebuggingInfo().HasBreakpoint())
        {
            m_flags |= CLR_RT_StackFrame::c_HasBreakpoint;
        }

        if (m_owningThread->m_fHasJMCStepper || (m_flags & CLR_RT_StackFrame::c_HasBreakpoint))
        {
            g_CLR_RT_ExecutionEngine.Breakpoint_StackFrame_Push(
                this,
                CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_DEPTH_STEP_CALL);
        }
    }
#endif

    return true;
}

void CLR_RT_StackFrame::PopInline()
{

    CLR_RT_HeapBlock &src = m_evalStackPos[0];

    RestoreFromInlineStack();

    if (m_flags & CLR_RT_StackFrame::c_InlineMethodHasReturnValue)
    {
        if (m_owningThread->m_currentException.Dereference() == nullptr)
        {
            CLR_RT_HeapBlock &dst = PushValueAndAssign(src);

            dst.Promote();
        }
    }

    g_CLR_RT_EventCache.FreeInlineBuffer(m_inlineFrame);
    m_inlineFrame = nullptr;
    m_flags &= ~(CLR_RT_StackFrame::c_MethodKind_Inlined | CLR_RT_StackFrame::c_InlineMethodHasReturnValue);

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    if (m_owningThread->m_fHasJMCStepper || (m_flags & CLR_RT_StackFrame::c_HasBreakpoint))
    {
        g_CLR_RT_ExecutionEngine.Breakpoint_StackFrame_Pop(this, false);
    }
    m_depth--;
#endif
}

void CLR_RT_StackFrame::RestoreFromInlineStack()
{
    m_arguments = m_inlineFrame->m_frame.m_args;
    m_locals = m_inlineFrame->m_frame.m_locals;
    m_evalStackEnd += m_call.target->localsCount;
    m_call = m_inlineFrame->m_frame.m_call;
    m_call.Normalize(m_inlineFrame->m_frame.m_call);
    m_IP = m_inlineFrame->m_frame.m_IP;
    m_IPstart = m_inlineFrame->m_frame.m_IPStart;
    m_evalStack = m_inlineFrame->m_frame.m_evalStack;
    m_evalStackPos = m_inlineFrame->m_frame.m_evalPos;
    m_localAllocCount = m_inlineFrame->m_frame.m_localAllocCount;
    for (CLR_INT32 i = 0; i < c_Max_Localloc_Count; i++)
    {
        m_localAllocs[i] = m_inlineFrame->m_frame.m_localAllocs[i];
    }
    m_genericTypeSpecStorage = m_inlineFrame->m_frame.m_genericTypeSpecStorage;
    // If the restored m_call.genericType pointed into m_genericTypeSpecStorage, fix the pointer.
    if (m_call.genericType == &m_inlineFrame->m_frame.m_genericTypeSpecStorage)
    {
        m_call.genericType = &m_genericTypeSpecStorage;
    }
}

void CLR_RT_StackFrame::RestoreStack(CLR_RT_InlineFrame &frame)
{
    m_arguments = frame.m_args;
    m_locals = frame.m_locals;
    m_call = frame.m_call;
    m_call.Normalize(frame.m_call);
    m_IP = frame.m_IP;
    m_IPstart = frame.m_IPStart;
    m_evalStack = frame.m_evalStack;
    m_evalStackPos = frame.m_evalPos;
    m_evalStackEnd -= m_call.target->localsCount;
    m_localAllocCount = frame.m_localAllocCount;
    for (CLR_INT32 i = 0; i < c_Max_Localloc_Count; i++)
    {
        m_localAllocs[i] = frame.m_localAllocs[i];
    }
    m_genericTypeSpecStorage = frame.m_genericTypeSpecStorage;
    // Normalize: if the restored m_call.genericType pointed at the saved frame storage, fix it up.
    if (m_call.genericType == &frame.m_genericTypeSpecStorage)
    {
        m_call.genericType = &m_genericTypeSpecStorage;
    }
}

void CLR_RT_StackFrame::SaveStack(CLR_RT_InlineFrame &frame)
{
    frame.m_args = m_arguments;
    frame.m_locals = m_locals;
    frame.m_call = m_call;
    frame.m_call.Normalize(m_call);
    frame.m_IP = m_IP;
    frame.m_IPStart = m_IPstart;
    frame.m_evalPos = m_evalStackPos;
    frame.m_evalStack = m_evalStack;
    frame.m_localAllocCount = m_localAllocCount;
    for (CLR_INT32 i = 0; i < c_Max_Localloc_Count; i++)
    {
        frame.m_localAllocs[i] = m_localAllocs[i];
    }
    frame.m_genericTypeSpecStorage = m_genericTypeSpecStorage;
    // Normalize: redirect saved genericType pointer to the frame's own storage copy.
    if (m_call.genericType == &m_genericTypeSpecStorage)
    {
        frame.m_call.genericType = &frame.m_genericTypeSpecStorage;
    }
}
#endif

#if defined(NANOCLR_APPDOMAINS)
HRESULT CLR_RT_StackFrame::PopAppDomainTransition()
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    bool fException = false;
    CLR_RT_HeapBlock exception;
    CLR_RT_StackFrame *caller = this->Caller();

    exception.SetObjectReference(nullptr);

    if (m_flags & CLR_RT_StackFrame::c_AppDomainInjectException)
    {
        // this is the last frame on the thread in a doomed AppDomain
        // Convert the current ThreadAbortException into an AppDomainUnloaded exception

        _ASSERTE(m_owningThread->m_flags & CLR_RT_Thread::TH_F_Aborted);
        _ASSERTE(m_owningThread->m_flags & CLR_RT_Thread::TH_F_ContainsDoomedAppDomain);
        _ASSERTE(m_owningThread->m_currentException.Dereference() != nullptr);
        _ASSERTE(
            m_owningThread->m_currentException.Dereference()->ObjectCls().m_data ==
            g_CLR_RT_WellKnownTypes.ThreadAbortException.m_data);
        _ASSERTE(!m_appDomain->IsLoaded());

        m_owningThread->m_flags &= ~(CLR_RT_Thread::TH_F_Aborted | CLR_RT_Thread::TH_F_ContainsDoomedAppDomain);

        hr = CLR_E_APPDOMAIN_EXITED;
    }
    else if (m_owningThread->m_currentException.Dereference() == nullptr)
    {
        _ASSERTE((m_flags & CLR_RT_StackFrame::c_AppDomainInjectException) == 0);

        // Normal return.  No exception is in flight

        if (m_flags & CLR_RT_StackFrame::c_AppDomainMethodInvoke)
        {
            //  For dynamic invoke,
            //  we do not marshal byRef parameters back to the calling AppDomain
            //  The caller is a native method (MethodBase::Invoke), and does not have the args on it's eval stack.
        }
        else
        {
            int cArgs = m_call.m_target->ArgumentsCount;

            // First marshal the ref parameters
            NANOCLR_CHECK_HRESULT(
                caller->m_appDomain->MarshalParameters(&caller->m_evalStackPos[-cArgs], m_arguments, cArgs, true));

            // Now, pop the caller's arguments off the eval stack
            caller->m_evalStackPos -= cArgs;
        }

        // Now, push the return, if any.
        if (m_call.m_target->RetVal != DATATYPE_VOID)
        {
            CLR_RT_HeapBlock &dst = caller->PushValueAndClear();
            CLR_RT_HeapBlock &src = this->TopValue();

            NANOCLR_CHECK_HRESULT(caller->m_appDomain->MarshalObject(src, dst));

            dst.Promote();
        }
    }
    else // Exception
    {
        // Normal exceptions must be marshaled to the caller's AppDomain
        NANOCLR_CHECK_HRESULT(caller->m_appDomain->MarshalObject(m_owningThread->m_currentException, exception));
        fException = true;
    }

    NANOCLR_CLEANUP();

    if (FAILED(hr) || fException)
    {
        if (FAILED(hr))
        {
            (void)Library_corlib_native_System_Exception::CreateInstance(exception, hr, caller);
        }

        m_owningThread->m_currentException.Assign(exception);
    }

    (void)g_CLR_RT_ExecutionEngine.SetCurrentAppDomain(caller->m_appDomain);

    NANOCLR_CLEANUP_END();
}

HRESULT CLR_RT_StackFrame::PushAppDomainTransition(
    CLR_RT_Thread *th,
    const CLR_RT_MethodDef_Instance &callInst,
    CLR_RT_HeapBlock *pThis,
    CLR_RT_HeapBlock *pArgs)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_StackFrame *frame = nullptr;
    int cArgs = callInst.m_target->ArgumentsCount;
    CLR_RT_HeapBlock *proxy;

    _ASSERTE(pThis->IsTransparentProxy());

    proxy = pThis->Dereference();

    NANOCLR_CHECK_HRESULT(proxy->TransparentProxyValidate());

    NANOCLR_CHECK_HRESULT(Push(th, callInst, cArgs));

    frame = th->CurrentFrame();

    frame->m_appDomain = proxy->TransparentProxyAppDomain();
    frame->m_flags |= CLR_RT_StackFrame::c_AppDomainTransition;
    frame->m_flags &= ~CLR_RT_StackFrame::c_CallerIsCompatibleForRet;

    // Marshal the arguments from the caller (on the eval stack) to the callee, unitialized heapblocks that
    // are set up by the extra blocks in CLR_RT_StackFrame::Push
    NANOCLR_CHECK_HRESULT(frame->m_appDomain->MarshalObject(*pThis, frame->m_arguments[0]));
    NANOCLR_CHECK_HRESULT(frame->m_appDomain->MarshalParameters(pArgs, &frame->m_arguments[1], cArgs - 1, false));

    (void)g_CLR_RT_ExecutionEngine.SetCurrentAppDomain(frame->m_appDomain);

    NANOCLR_NOCLEANUP();
}

#endif // NANOCLR_APPDOMAINS

HRESULT CLR_RT_StackFrame::MakeCall(
    CLR_RT_MethodDef_Instance md,
    CLR_RT_HeapBlock *obj,
    CLR_RT_HeapBlock *args,
    int nArgs)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    const CLR_RECORD_METHODDEF *mdR = md.target;
    bool fStatic = (mdR->flags & CLR_RECORD_METHODDEF::MD_Static) != 0;
    int ArgumentsCount = mdR->argumentsCount;
    int argsOffset = 0;
    CLR_RT_StackFrame *stackSub;
    CLR_RT_HeapBlock tmp;
    CLR_RT_HeapBlock *created = nullptr;
    bool valueTypeOwner = false;
    bool constructing = false;

    tmp.SetObjectReference(nullptr);
    CLR_RT_ProtectFromGC gc(tmp);

    if (mdR->flags & CLR_RECORD_METHODDEF::MD_Constructor)
    {
        CLR_RT_TypeDef_Instance owner{};
        owner.InitializeFromMethod(md);

        _SIDE_ASSERTE(owner.InitializeFromMethod(md));

        valueTypeOwner =
            (owner.target->flags & CLR_RECORD_TYPEDEF::TD_Semantics_Mask) == CLR_RECORD_TYPEDEF::TD_Semantics_ValueType;

        if (obj == nullptr)
        {
            {
                CLR_RT_TypeSpec_Instance ownerType{};
                bool isClosedOwner = md.genericType != nullptr && NANOCLR_INDEX_IS_VALID(*md.genericType) &&
                                     ownerType.InitializeFromIndex(*md.genericType) &&
                                     ownerType.genericTypeDef.data == owner.data;

                NANOCLR_CHECK_HRESULT(
                    g_CLR_RT_ExecutionEngine.NewObject(tmp, owner, isClosedOwner ? &ownerType : nullptr));
            }

            obj = &tmp;

            //
            // Make a copy of the object pointer.
            //
            created = &PushValueAndAssign(tmp);

            constructing = tmp.DataType() == DATATYPE_OBJECT;
        }
    }

    if (!fStatic)
    {
        FAULT_ON_NULL(obj);
        ArgumentsCount--;
        argsOffset = 1;
    }

    if (ArgumentsCount != nArgs)
        NANOCLR_SET_AND_LEAVE(CLR_E_TARGET_PARAMETER_COUNT);

    //
    // In case the invoked method is abstract or virtual, resolve it to the correct method implementation.
    //
    if (mdR->flags & (CLR_RECORD_METHODDEF::MD_Abstract | CLR_RECORD_METHODDEF::MD_Virtual))
    {
        CLR_RT_TypeDef_Index cls;
        CLR_RT_MethodDef_Index mdReal;

        _ASSERTE(obj);
        _ASSERTE(!fStatic);

        NANOCLR_CHECK_HRESULT(CLR_RT_TypeDescriptor::ExtractTypeIndexFromObject(*obj, cls));

        if (g_CLR_RT_EventCache.FindVirtualMethod(cls, md, mdReal, md.genericType, obj) == false)
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
        }

        CLR_RT_TypeSpec_Index ownerContext;
        CLR_RT_TypeDef_Instance declaring{};

        ownerContext.Clear();

        if (md.genericType != nullptr)
        {
            ownerContext = *md.genericType;
        }

        CLR_RT_MethodSpec_Index calledMethodSpec = md.methodSpec;

        md.InitializeFromIndex(mdReal);
        md.methodSpec = calledMethodSpec;

        if (declaring.InitializeFromMethod(md) && declaring.target->genericParamCount > 0)
        {
            CLR_RT_TypeSpec_Instance ownerType{};

            if (!NANOCLR_INDEX_IS_VALID(ownerContext) || !ownerType.InitializeFromIndex(ownerContext) ||
                ownerType.genericTypeDef.data != declaring.data)
            {
                HRESULT recoverHr = CLR_RT_Thread::TryGetReceiverTypeSpec(obj, &declaring, ownerContext);

                NANOCLR_CHECK_HRESULT(recoverHr);

                if (recoverHr != S_OK)
                {
                    ownerContext.Clear();
                }
            }

            if (NANOCLR_INDEX_IS_VALID(ownerContext))
            {
                md.m_typeSpecStorage = ownerContext;
                md.genericType = &md.m_typeSpecStorage;
            }
        }

        mdR = md.target;
    }

#if defined(NANOCLR_APPDOMAINS)

    if (!fStatic && obj->IsTransparentProxy())
    {
        NANOCLR_CHECK_HRESULT(CLR_RT_StackFrame::PushAppDomainTransition(m_owningThread, md, obj, args));

        stackSub = m_owningThread->CurrentFrame();

        stackSub->m_flags |= CLR_RT_StackFrame::c_AppDomainMethodInvoke;
    }
    else
#endif
    {
        NANOCLR_CHECK_HRESULT(CLR_RT_StackFrame::Push(m_owningThread, md, md.target->argumentsCount));

        stackSub = m_owningThread->CurrentFrame();

        if (md.genericType != nullptr && NANOCLR_INDEX_IS_VALID(*md.genericType))
        {
            stackSub->m_genericTypeSpecStorage = *md.genericType;
            stackSub->m_call.genericType = &stackSub->m_genericTypeSpecStorage;
        }

        if (!fStatic)
        {
            stackSub->m_arguments[0].Assign(*obj);

            // A value type constructor works on the object itself, not on a copy of it.
            if (valueTypeOwner)
            {
                if (stackSub->m_arguments[0].DataType() == DATATYPE_OBJECT)
                {
                    stackSub->m_arguments[0].ChangeDataType(DATATYPE_BYREF);
                }
                else
                {
                    stackSub->m_arguments[0].SetReference(*created);
                }
            }
        }

        if (ArgumentsCount)
        {
            memcpy(&stackSub->m_arguments[argsOffset], args, sizeof(struct CLR_RT_HeapBlock) * ArgumentsCount);
        }
    }

    NANOCLR_CHECK_HRESULT(stackSub->FixCall());

    // The constructor can recreate the object (strings); Pop() pushes it back.
    if (constructing)
    {
        m_flags |= c_ExecutingConstructor;
    }

    NANOCLR_SET_AND_LEAVE(CLR_E_RESTART_EXECUTION);

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_StackFrame::FixCall()
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    const CLR_RECORD_METHODDEF *target = m_call.target;
    CLR_UINT8 ArgumentsCount = target->argumentsCount;

    //
    // The copy of ValueTypes is delayed as much as possible.
    //
    // If an argument is a ValueType, now it's a good time to clone it.
    //
    if (ArgumentsCount)
    {
        CLR_RT_SignatureParser parser;
        parser.Initialize_MethodSignature(&m_call);
        CLR_RT_SignatureParser::Element res;
        CLR_RT_HeapBlock *args = m_arguments;

        if (parser.Flags & PIMAGE_CEE_CS_CALLCONV_HASTHIS)
        {
            args++;
        }

        //
        // Skip return value.
        //
        NANOCLR_CHECK_HRESULT(parser.AdvanceParameter(res));

        for (; parser.Available() > 0; args++)
        {
            NANOCLR_CHECK_HRESULT(parser.AdvanceParameter(res));

            if (res.Levels > 0)
                continue; // Array, no need to fix.

            {
                CLR_RT_SignatureParser argument;
                CLR_RT_SignatureParser::Element resolved;

                if (CLR_RT_TypeSystem::PositionAtParameterArgument(
                        res,
                        m_call.genericType,
                        &m_call.methodSpec,
                        argument))
                {
                    if (FAILED(argument.AdvanceParameter(resolved)) || resolved.Levels > 0)
                    {
                        continue;
                    }

                    res.Class = resolved.Class;
                    res.DataType = resolved.DataType;
                }
            }

            if (!NANOCLR_INDEX_IS_VALID(res.Class))
                continue; // VAR or MVAR, no generic context to resolve it.

            if (args->DataType() == DATATYPE_OBJECT)
            {
                CLR_RT_TypeDef_Instance inst;
                inst.InitializeFromIndex(res.Class);
                NanoCLRDataType dtT = (NanoCLRDataType)inst.target->dataType;
                const CLR_RT_DataTypeLookup &dtl = c_CLR_RT_DataTypeLookup[dtT];

                if (dtl.m_flags & (CLR_RT_DataTypeLookup::c_OptimizedValueType | CLR_RT_DataTypeLookup::c_ValueType))
                {
                    CLR_RT_HeapBlock *value = args->FixBoxingReference();
                    FAULT_ON_NULL(value);

                    if (value->DataType() == dtT)
                    {
                        // It's a boxed primitive/enum type.
                        args->Assign(*value);
                    }
                    else if (args->Dereference()->ObjectCls().data == res.Class.data)
                    {
                        if (args->Dereference()->IsBoxed())
                        {
                            NANOCLR_CHECK_HRESULT(args->PerformUnboxing(inst));
                        }
                    }
                    else
                    {
                        NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_PARAMETER);
                    }
                }
            }

            if (res.DataType == DATATYPE_VALUETYPE && res.IsByRef == false)
            {
                if (args->IsAReferenceOfThisType(DATATYPE_VALUETYPE))
                {
                    NANOCLR_CHECK_HRESULT(g_CLR_RT_ExecutionEngine.CloneObject(*args, *args));
                }
            }
        }
    }

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_StackFrame::HandleSynchronized(bool fAcquire, bool fGlobal)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock refType;
    CLR_RT_HeapBlock *obj;
    CLR_RT_HeapBlock ref;
    CLR_RT_HeapBlock **ppGlobalLock;
    CLR_RT_HeapBlock const *pGlobalLock;

    if (fGlobal)
    {
        obj = &ref;

#if defined(NANOCLR_APPDOMAINS)
        // With AppDomains enabled, the global lock is no longer global.  It is only global wrt the AppDomain/
        // Do we need a GlobalGlobalLock? (an attribute on GloballySynchronized (GlobalAcrossAppDomain?)
        ppGlobalLock = &g_CLR_RT_ExecutionEngine.GetCurrentAppDomain()->m_globalLock;
#else
        ppGlobalLock = &g_CLR_RT_ExecutionEngine.m_globalLock;
#endif

        pGlobalLock = *ppGlobalLock;

        if (pGlobalLock)
        {
            obj->SetObjectReference(pGlobalLock);
        }
        else
        {
            //
            // Create an private object to implement global locks.
            //
            NANOCLR_CHECK_HRESULT(g_CLR_RT_ExecutionEngine.NewObjectFromIndex(*obj, g_CLR_RT_WellKnownTypes.Object));

            *ppGlobalLock = obj->Dereference();
        }
    }
    else if (m_call.target->flags & CLR_RECORD_METHODDEF::MD_Static)
    {
        CLR_RT_TypeDef_Index index;

        index.Set(m_call.Assembly(), m_call.CrossReference().GetOwner());

        refType.SetReflection(index);

        obj = &refType;
    }
    else
    {
        obj = &Arg0();
    }

    if (fAcquire)
    {
        NANOCLR_SET_AND_LEAVE(g_CLR_RT_ExecutionEngine.LockObject(*obj, m_owningSubThread, TIMEOUT_INFINITE, false));
    }
    else
    {
        NANOCLR_SET_AND_LEAVE(g_CLR_RT_ExecutionEngine.UnlockObject(*obj, m_owningSubThread));
    }

    NANOCLR_NOCLEANUP();
}

void CLR_RT_StackFrame::Pop()
{
    NATIVE_PROFILE_CLR_CORE();

    if (m_call.target != nullptr && (m_call.target->flags & CLR_RECORD_METHODDEF::MD_StaticConstructor) != 0 &&
        (m_call.genericType == nullptr || !NANOCLR_INDEX_IS_VALID(*m_call.genericType)))
    {
        g_CLR_RT_ExecutionEngine.CompleteStaticConstructor(m_call, m_owningThread);
    }

    // Clear localloc references before popping
    for (CLR_INT32 i = 0; i < m_localAllocCount; i++)
    {
        platform_free((void *)m_localAllocs[i]);
        m_localAllocs[i] = 0;
    }
    m_localAllocCount = 0;

#if defined(NANOCLR_PROFILE_NEW_CALLS)
    {
        //
        // This passivates any outstanding handler.
        //
        CLR_PROF_HANDLER_CALLCHAIN(pm2, m_callchain);

        m_callchain.Leave();
    }
#endif

#if defined(NANOCLR_PROFILE_NEW_CALLS)
    g_CLR_PRF_Profiler.RecordFunctionReturn(m_owningThread, m_callchain);
#endif

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    if (m_owningThread->m_fHasJMCStepper || (m_flags & c_HasBreakpoint))
    {
        g_CLR_RT_ExecutionEngine.Breakpoint_StackFrame_Pop(this, false);
    }
#endif

    const CLR_UINT32 c_flagsToCheck = CLR_RT_StackFrame::c_CallOnPop | CLR_RT_StackFrame::c_Synchronized |
                                      CLR_RT_StackFrame::c_SynchronizedGlobally | CLR_RT_StackFrame::c_NativeProfiled;

    if (m_flags & c_flagsToCheck)
    {
        if (m_flags & CLR_RT_StackFrame::c_CallOnPop)
        {
            m_flags |= CLR_RT_StackFrame::c_CalledOnPop;

            if (m_nativeMethod)
            {
                (void)m_nativeMethod(*this);
            }
        }

        if (m_flags & CLR_RT_StackFrame::c_Synchronized)
        {
            m_flags &= ~CLR_RT_StackFrame::c_Synchronized;

            (void)HandleSynchronized(false, false);
        }

        if (m_flags & CLR_RT_StackFrame::c_SynchronizedGlobally)
        {
            m_flags &= ~CLR_RT_StackFrame::c_SynchronizedGlobally;

            (void)HandleSynchronized(false, true);
        }

#if defined(ENABLE_NATIVE_PROFILER)
        if (m_flags & CLR_RT_StackFrame::c_NativeProfiled)
        {
            m_owningThread->m_fNativeProfiled = false;
            m_flags &= ~CLR_RT_StackFrame::c_NativeProfiled;
            Native_Profiler_Stop();
        }
#endif
    }

    CLR_RT_StackFrame *caller = Caller();

    if (caller->Prev() != nullptr)
    {
#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
        if (caller->m_flags & CLR_RT_StackFrame::c_HasBreakpoint)
        {
            g_CLR_RT_ExecutionEngine.Breakpoint_StackFrame_Step(caller, caller->m_IP);
        }
#endif

        //
        // Constructors are slightly different, they push the 'this' pointer back into the caller stack.
        //
        // This is to enable the special case for strings, where the object can be recreated by the constructor...
        //
        if (caller->m_flags & CLR_RT_StackFrame::c_ExecutingConstructor)
        {
            CLR_RT_HeapBlock &src = this->Arg0();
            CLR_RT_HeapBlock &dst = caller->PushValueAndAssign(src);

            dst.Promote();

            //
            // Undo the special "object -> reference" hack done by CEE_NEWOBJ.
            //
            if (dst.DataType() == DATATYPE_BYREF)
            {
                dst.ChangeDataType(DATATYPE_OBJECT);
            }

            caller->m_flags &= ~CLR_RT_StackFrame::c_ExecutingConstructor;

            _ASSERTE((m_flags & CLR_RT_StackFrame::c_AppDomainTransition) == 0);
        }
        else
        { // Note that ExecutingConstructor is checked on 'caller', whereas the other two flags are checked on 'this'
            const CLR_UINT32 c_moreFlagsToCheck =
                CLR_RT_StackFrame::c_PseudoStackFrameForFilter | CLR_RT_StackFrame::c_AppDomainTransition;

            if (m_flags & c_moreFlagsToCheck)
            {
                if (m_flags & CLR_RT_StackFrame::c_PseudoStackFrameForFilter)
                {
                    // Do nothing here. Pushing return values onto stack frames that don't expect them are a bad idea.
                }
#if defined(NANOCLR_APPDOMAINS)
                else if ((m_flags & CLR_RT_StackFrame::c_AppDomainTransition) != 0)
                {
                    (void)PopAppDomainTransition();
                }
#endif
            }
            else //! c_moreFlagsToCheck
            {
                //
                // Push the return, if any.
                //
                if (m_call.target->retValDataType != DATATYPE_VOID)
                {
                    if (m_owningThread->m_currentException.Dereference() == nullptr)
                    {
                        CLR_RT_HeapBlock &src = this->TopValue();
                        CLR_RT_HeapBlock &dst = caller->PushValueAndAssign(src);

                        dst.Promote();
                    }
                }
            }
        }
    }
#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    else
    {
        int index = m_owningThread->m_scratchPad;

        if (index >= 0)
        {
            CLR_RT_HeapBlock_Array *array = g_CLR_RT_ExecutionEngine.m_scratchPadArray;

            if (array && array->m_numOfElements > (CLR_UINT32)index)
            {
                CLR_RT_HeapBlock *dst = (CLR_RT_HeapBlock *)array->GetElement((CLR_UINT32)index);
                CLR_RT_HeapBlock *exception = m_owningThread->m_currentException.Dereference();

                dst->SetObjectReference(nullptr);

                if (exception != nullptr)
                {
                    dst->SetObjectReference(exception);
                }
                else if (
                    (m_call.target->flags & (CLR_RECORD_METHODDEF::MD_Constructor | CLR_RECORD_METHODDEF::MD_Static)) ==
                    CLR_RECORD_METHODDEF::MD_Constructor)
                {
                    dst->Assign(m_arguments[0]);
                }
                else if (m_call.target->retValDataType != DATATYPE_VOID)
                {
                    CLR_RT_SignatureParser sig;
                    sig.Initialize_MethodSignature(&this->m_call);
                    CLR_RT_SignatureParser::Element res;
                    CLR_RT_TypeDescriptor desc{};

                    dst->Assign(this->TopValue());

                    // Perform boxing, if needed.

                    // Box to the return value type
                    HRESULT hrType = sig.AdvanceParameter(res);

                    if (SUCCEEDED(hrType) && (res.DataType == DATATYPE_VAR || res.DataType == DATATYPE_MVAR))
                    {
                        CLR_RT_SignatureParser argument;
                        int levels = res.Levels;

                        hrType = CLR_RT_TypeSystem::PositionAtParameterArgument(
                                     res,
                                     m_call.genericType,
                                     &m_call.methodSpec,
                                     argument)
                                     ? argument.AdvanceParameter(res)
                                     : CLR_E_WRONG_TYPE;

                        res.Levels += levels;
                    }

                    if (SUCCEEDED(hrType) && res.Levels == 0 && SUCCEEDED(desc.InitializeFromType(res.Class)))
                    {
                        if (c_CLR_RT_DataTypeLookup[this->DataType()].m_flags &
                                CLR_RT_DataTypeLookup::c_OptimizedValueType ||
                            desc.m_handlerCls.target->IsEnum())
                        {
                            if (FAILED(dst->PerformBoxing(desc.m_handlerCls)))
                            {
                                dst->SetObjectReference(nullptr);
                            }
                        }
                    }
                }
            }
        }
    }
#endif

    //
    // We could be jumping outside of a nested exception handler.
    //

    m_owningThread->PopEH(this, nullptr);

    //
    // If this StackFrame owns a SubThread, kill it.
    //
    {
        CLR_RT_SubThread *sth = (CLR_RT_SubThread *)m_owningSubThread->Next();

        if (sth->Next() && sth->m_owningStackFrame == this)
        {
            CLR_RT_SubThread::DestroyInstance(sth->m_owningThread, sth, CLR_RT_SubThread::MODE_IncludeSelf);
        }
    }

    g_CLR_RT_EventCache.Append_Node(this);
}

//--//

void CLR_RT_StackFrame::SetResult(CLR_INT32 val, NanoCLRDataType dataType)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = PushValue();

    top.SetInteger(val, dataType);
}

#if !defined(NANOCLR_EMULATED_FLOATINGPOINT)

void CLR_RT_StackFrame::SetResult_R4(float val)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = PushValue();

    top.SetFloat(val);
}

void CLR_RT_StackFrame::SetResult_R8(double val)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = PushValue();

    top.SetDouble(val);
}

#else

void CLR_RT_StackFrame::SetResult_R4(CLR_INT32 val)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = PushValue();

    top.SetFloat(val);
}

void CLR_RT_StackFrame::SetResult_R8(CLR_INT64 val)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = PushValue();

    top.SetDouble(val);
}

#endif

void CLR_RT_StackFrame::SetResult_I1(CLR_UINT8 val)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = PushValue();

    top.SetInteger(val);
}

void CLR_RT_StackFrame::SetResult_I2(CLR_INT16 val)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = PushValue();

    top.SetInteger(val);
}

void CLR_RT_StackFrame::SetResult_I4(CLR_INT32 val)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = PushValue();

    top.SetInteger(val);
}

void CLR_RT_StackFrame::SetResult_I8(const CLR_INT64 &val)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = PushValue();

    top.SetInteger(val);
}

void CLR_RT_StackFrame::SetResult_U1(CLR_INT8 val)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = PushValue();

    top.SetInteger(val);
}

void CLR_RT_StackFrame::SetResult_U2(CLR_UINT16 val)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = PushValue();

    top.SetInteger(val);
}

void CLR_RT_StackFrame::SetResult_U4(CLR_UINT32 val)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = PushValue();

    top.SetInteger(val);
}

void CLR_RT_StackFrame::SetResult_U8(const CLR_UINT64 &val)
{
    CLR_RT_HeapBlock &top = PushValue();

    top.SetInteger(val);
}

void CLR_RT_StackFrame::SetResult_Boolean(bool val)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = PushValue();

    top.SetBoolean(val);
}

void CLR_RT_StackFrame::SetResult_Object(CLR_RT_HeapBlock *val)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = PushValue();

    top.SetObjectReference(val);
}

HRESULT CLR_RT_StackFrame::SetResult_String(const char *val)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock &top = PushValue();

    NANOCLR_SET_AND_LEAVE(CLR_RT_HeapBlock_String::CreateInstance(top, val));

    NANOCLR_NOCLEANUP();
}

void CLR_RT_StackFrame::ConvertResultToBoolean()
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = TopValue();

    top.SetBoolean(top.NumericByRef().s4 == 0);
}

void CLR_RT_StackFrame::NegateResult()
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &top = TopValue();

    top.NumericByRef().s4 = top.NumericByRef().s4 ? 0 : 1;
}

//--//

// input HeapBlock has timeout value **IN TICKS**
// sometimes you have to force a cast to (CLR_INT64) otherwise the set operations will fail because of the var size
// mismatch
HRESULT CLR_RT_StackFrame::SetupTimeoutFromTicks(CLR_RT_HeapBlock &input, CLR_INT64 *&output)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    if (m_customState == 0)
    {
        CLR_RT_HeapBlock &ref = PushValueAndClear();
        CLR_INT64 timeExpire;

        //
        // Initialize timeout and save it on the stack.
        //
        NANOCLR_CHECK_HRESULT(g_CLR_RT_ExecutionEngine.InitTimeout(timeExpire, input.NumericByRef().s8));

        ref.SetInteger(timeExpire);

        m_customState = 1;
    }

    output = (CLR_INT64 *)&m_evalStack[0].NumericByRef().s8;

    NANOCLR_NOCLEANUP();
}

// input HeapBlock is TimeSpan
HRESULT CLR_RT_StackFrame::SetupTimeoutFromTimeSpan(CLR_RT_HeapBlock &inputTimeSpan, CLR_INT64 *&output)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    if (m_customState == 0)
    {
        CLR_RT_HeapBlock &ref = PushValueAndClear();
        CLR_INT64 timeExpire;

        CLR_INT64 *debounceValue = Library_corlib_native_System_TimeSpan::GetValuePtr(inputTimeSpan);
        FAULT_ON_NULL(debounceValue);

        //
        // Initialize timeout and save it on the stack.
        //
        NANOCLR_CHECK_HRESULT(g_CLR_RT_ExecutionEngine.InitTimeout(timeExpire, *debounceValue));

        ref.SetInteger(timeExpire);

        m_customState = 1;
    }

    output = (CLR_INT64 *)&m_evalStack[0].NumericByRef().s8;

    NANOCLR_NOCLEANUP();
}

//--//

void CLR_RT_StackFrame::Relocate()
{
    NATIVE_PROFILE_CLR_CORE();

#ifndef NANOCLR_NO_IL_INLINE
    if (m_inlineFrame)
    {
        CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_inlineFrame->m_frame.m_call.assembly);
        CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_inlineFrame->m_frame.m_call.target);
        CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_inlineFrame->m_frame.m_IPStart);
        CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_inlineFrame->m_frame.m_IP);

        CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_call.assembly);
        CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_call.target);
        CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_nativeMethod);
        CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_IPstart);
        CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_IP);

        CLR_RT_GarbageCollector::Heap_Relocate(
            m_inlineFrame->m_frame.m_args,
            m_inlineFrame->m_frame.m_call.target->argumentsCount);
        CLR_RT_GarbageCollector::Heap_Relocate(
            m_inlineFrame->m_frame.m_locals,
            m_inlineFrame->m_frame.m_call.target->localsCount);
        CLR_RT_GarbageCollector::Heap_Relocate(
            m_inlineFrame->m_frame.m_evalStack,
            (int)(m_evalStackPos - m_inlineFrame->m_frame.m_evalStack));
        CLR_RT_GarbageCollector::Heap_Relocate(m_locals, m_call.target->localsCount);
    }
    else
#endif
    {
        CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_call.assembly);
        CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_call.target);
        CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_nativeMethod);
        CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_IPstart);
        CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_IP);

        CLR_RT_GarbageCollector::Heap_Relocate(m_arguments, m_call.target->argumentsCount);
        CLR_RT_GarbageCollector::Heap_Relocate(m_locals, m_call.target->localsCount);
        CLR_RT_GarbageCollector::Heap_Relocate(m_evalStack, TopValuePosition());
    }
}

//--//

HRESULT CLR_RT_StackFrame::NotImplementedStub()
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    if (m_call.target->retValDataType != DATATYPE_VOID)
    {
        SetResult_I4(0);
    }

    NANOCLR_SET_AND_LEAVE(CLR_E_NOTIMPL);

    NANOCLR_NOCLEANUP();
}
