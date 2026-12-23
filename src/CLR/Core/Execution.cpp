//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//
#include "Core.h"
#include <nanoHAL_Power.h>
#include <nanoHAL_Time.h>

#include <inttypes.h>
#include <stdint.h>

////////////////////////////////////////////////////////////////////////////////////////////////////

static const CLR_INT64 c_MaximumTimeToActive = (TIME_CONVERSION__ONEMINUTE * TIME_CONVERSION__TO_SECONDS);

//--//

CLR_RT_ExecutionEngine::ExecutionConstraintCompensation CLR_RT_ExecutionEngine::s_compensation = {0, 0, 0};

//--//

#if defined(VIRTUAL_DEVICE)

HRESULT CLR_RT_ExecutionEngine::CreateInstance(CLR_SETTINGS params)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_CLEAR(g_CLR_RT_ExecutionEngine);

    // config from CLR settings
    g_CLR_RT_ExecutionEngine.m_fPerformGarbageCollection = params.PerformGarbageCollection;
    g_CLR_RT_ExecutionEngine.m_fPerformHeapCompaction = params.PerformHeapCompaction;

    NANOCLR_CHECK_HRESULT(g_CLR_RT_ExecutionEngine.ExecutionEngine_Initialize());

    NANOCLR_NOCLEANUP();
}

#else

HRESULT CLR_RT_ExecutionEngine::CreateInstance()
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_CLEAR(g_CLR_RT_ExecutionEngine);

    NANOCLR_CHECK_HRESULT(g_CLR_RT_ExecutionEngine.ExecutionEngine_Initialize());

    NANOCLR_NOCLEANUP();
}

#endif

//--//

HRESULT CLR_RT_ExecutionEngine::ExecutionEngine_Initialize()
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    m_maximumTimeToActive = c_MaximumTimeToActive; // CLR_INT64                           m_maximumTimeToActive
                                                   // int                                 m_iDebugger_Conditions;
                                                   //

    // CLR_INT64                           m_currentNextActivityTime;
    m_timerCache = false;                           // bool                                m_timerCache;
                                                    // CLR_INT64                           m_timerCacheNextTimeout;
                                                    //
    m_heap.DblLinkedList_Initialize();              // CLR_RT_DblLinkedList                m_heap;
                                                    // CLR_RT_HeapCluster*                 m_lastHcUsed;
    m_heapState = c_HeapState_Normal;               // int                                 m_heapState;
                                                    //
    m_weakReferences.DblLinkedList_Initialize();    // CLR_RT_DblLinkedList                m_weakReferences;
                                                    //
    m_timers.DblLinkedList_Initialize();            // CLR_RT_DblLinkedList                m_timers;
    m_raisedEvents = 0;                             // CLR_UINT32                          m_raisedEvents;
                                                    //
    m_threadsReady.DblLinkedList_Initialize();      // CLR_RT_DblLinkedList                m_threadsReady;
    m_threadsWaiting.DblLinkedList_Initialize();    // CLR_RT_DblLinkedList                m_threadsWaiting;
    m_threadsZombie.DblLinkedList_Initialize();     // CLR_RT_DblLinkedList                m_threadsZombie;
                                                    // int                                 m_lastPid;
                                                    //
    m_finalizersAlive.DblLinkedList_Initialize();   // CLR_RT_DblLinkedList                m_finalizersAlive;
    m_finalizersPending.DblLinkedList_Initialize(); // CLR_RT_DblLinkedList                m_finalizersPending;
                                                    // CLR_RT_Thread*                      m_finalizerThread;
                                                    // CLR_RT_Thread*                      m_cctorThread;
                                                    //
#if !defined(NANOCLR_APPDOMAINS)
    m_globalLock = nullptr;           // CLR_RT_HeapBlock*                  m_globalLock;
    m_outOfMemoryException = nullptr; // CLR_RT_HeapBlock*                   m_outOfMemoryException;
#endif

    m_currentUICulture = nullptr; // CLR_RT_HeapBlock*                   m_currentUICulture;

    m_threadPoolQueue = nullptr;
    m_threadPoolHead = 0;
    m_threadPoolCount = 0;
    m_threadPoolMax = NANOCLR_THREADPOOL_DEFAULT_THREADS;
    m_threadPoolCompleted = 0;
    memset(m_threadPoolThreads, 0, sizeof(m_threadPoolThreads));

    CLR_RT_HeapBlock_EndPoint::HandlerMethod_Initialize();
    CLR_RT_HeapBlock_NativeEventDispatcher::HandlerMethod_Initialize();

    m_interruptThread = nullptr; // CLR_RT_Thread                       m_interruptThread;

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    m_scratchPadArray = nullptr; // CLR_RT_HeapBlock_Array*             m_scratchPadArray;
#endif                           // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

#if defined(NANOCLR_APPDOMAINS)
    m_appDomains.DblLinkedList_Initialize(); // CLR_RT_DblLinkedList                m_appDomains;

    m_appDomainCurrent = nullptr;                  // CLR_AppDomainCurrent*               m_appDomainCurrent;
    m_appDomainIdNext = c_AppDomainId_Invalid + 1; // int                                 m_appDomainIdNext;
#endif

    m_currentThread = nullptr;

    m_GlobalExecutionCounter = 0;

#if !defined(BUILD_RTM)
    m_fShuttingDown = false; // bool                                m_fShuttingDown;
#endif

    //--//

    NANOCLR_CHECK_HRESULT(AllocateHeaps());

    g_CLR_RT_TypeSystem.TypeSystem_Initialize();
    g_CLR_RT_EventCache.EventCache_Initialize();

    //--//

    NANOCLR_CHECK_HRESULT(CLR_HW_Hardware::CreateInstance());

    //--//

    NANOCLR_CHECK_HRESULT(CLR_Messaging::CreateInstance());

    NANOCLR_CHECK_HRESULT(CLR_DBG_Debugger::CreateInstance());

#if defined(NANOCLR_PROFILE_NEW)
    NANOCLR_CHECK_HRESULT(CLR_PRF_Profiler::CreateInstance());
#endif

#if defined(NANOCLR_APPDOMAINS)
    NANOCLR_CHECK_HRESULT(CLR_RT_AppDomain::CreateInstance("default", m_appDomainCurrent));
#endif

    m_startTime = HAL_Time_CurrentTime();

    CLR_RT_HeapBlock_WeakReference::RecoverObjects(m_heap);

    //--//

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_ExecutionEngine::AllocateHeaps()
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    const CLR_UINT32 c_HeapClusterSize = sizeof(struct CLR_RT_HeapBlock) * CLR_RT_HeapBlock::HB_MaxSize;

    CLR_UINT8 *heapFirstFree = s_CLR_RT_Heap.location;
    CLR_UINT32 heapFree = s_CLR_RT_Heap.size;
    CLR_INT32 i = 0;
    CLR_UINT32 blockSize = 1;

    if (heapFree <= sizeof(CLR_RT_HeapCluster))
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_MEMORY);
    }

    while (heapFree > sizeof(CLR_RT_HeapCluster))
    {
        CLR_RT_HeapCluster *hc = (CLR_RT_HeapCluster *)heapFirstFree;
        CLR_UINT32 size = (heapFree < c_HeapClusterSize) ? heapFree : c_HeapClusterSize;

#if NANOCLR_VALIDATE_HEAP >= NANOCLR_VALIDATE_HEAP_1_HeapBlocksAndUnlink

        CLR_Debug::Printf("Heap Cluster information\r\n");

        CLR_Debug::Printf("Start:       0x%" PRIxPTR "\r\n", (uintptr_t)heapFirstFree);
        CLR_Debug::Printf("Free:        %08x\r\n", (unsigned int)heapFree);
        CLR_Debug::Printf("Block size:  %d\r\n", (int)sizeof(struct CLR_RT_HeapBlock));

#endif
        ///
        /// Speed up heap initialization for devices with very large heaps > 1MB
        /// Exponentially increase the size of a default heap block
        ///
        if (i > 100 * 1024 * 1024)
        {
            blockSize = CLR_RT_HeapBlock::HB_MaxSize;
        }
        else if (i > 10 * 1024 * 1024)
        {
            blockSize = 10 * 1024;
        }
        else if (i > 1024 * 1024)
        {
            blockSize = 1 * 1024;
        }

        hc->HeapCluster_Initialize(size, blockSize);

        m_heap.LinkAtBack(hc);

        heapFirstFree += size;
        heapFree -= size;
        i += size;
    }

    NANOCLR_NOCLEANUP();
}

//--//

HRESULT CLR_RT_ExecutionEngine::DeleteInstance()
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    g_CLR_RT_ExecutionEngine.ExecutionEngine_Cleanup();

    NANOCLR_NOCLEANUP_NOLABEL();
}

void CLR_RT_ExecutionEngine::ExecutionEngine_Cleanup()
{
    /////////////////////////////////////////////////////////////////////////////////////////////////
    // developer notes:
    // Most of the following calls are just for pure ceremony and gracefully terminating stuff,
    // cleaning collections and such.
    // In particular the previous existing calls to Abort threads and ReleaseAllThreads is completely irrelevant
    // because the execution engine wasn't running anymore. Whatever code that is on those threads
    // there to be executed wouldn't never be executed anyways.
    /////////////////////////////////////////////////////////////////////////////////////////////////

    NATIVE_PROFILE_CLR_CORE();
    m_fShuttingDown = true;

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    m_scratchPadArray = nullptr;
    m_breakpointsNum = 0;

    CLR_DBG_Debugger::DeleteInstance();
#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

#if defined(NANOCLR_PROFILE_NEW)
    CLR_PRF_Profiler::DeleteInstance();
#endif

    CLR_Messaging::DeleteInstance();

    CLR_HW_Hardware::DeleteInstance();

    m_finalizersAlive.DblLinkedList_PushToCache();
    m_finalizersPending.DblLinkedList_PushToCache();
    m_finalizerThread = nullptr;
    m_cctorThread = nullptr;
    m_timerThread = nullptr;
    memset(m_threadPoolThreads, 0, sizeof(m_threadPoolThreads));
    m_threadPoolQueue = nullptr;
    m_threadPoolHead = 0;
    m_threadPoolCount = 0;

    g_CLR_RT_TypeSystem.TypeSystem_Cleanup();
    g_CLR_RT_EventCache.EventCache_Cleanup();

#if !defined(NANOCLR_APPDOMAINS)
    m_globalLock = nullptr;
#endif

    CLR_RT_HeapBlock_EndPoint::HandlerMethod_CleanUp();
    CLR_RT_HeapBlock_NativeEventDispatcher::HandlerMethod_CleanUp();

    m_interruptThread = nullptr;

    m_heap.DblLinkedList_Initialize();
}

//--//

HRESULT CLR_RT_ExecutionEngine::StartHardware()
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(g_CLR_HW_Hardware.Hardware_Initialize());

    NANOCLR_NOCLEANUP();
}

void CLR_RT_ExecutionEngine::Reboot(uint16_t rebootOptions)
{
    NATIVE_PROFILE_CLR_CORE();

    if (CLR_DBG_Commands::Monitor_Reboot::c_EnterNanoBooter ==
        (rebootOptions & CLR_DBG_Commands::Monitor_Reboot::c_EnterNanoBooter))
    {
        RequestToLaunchNanoBooter(0);
    }
    else if (
        CLR_DBG_Commands::Monitor_Reboot::c_EnterMcubootSerial ==
        (rebootOptions & CLR_DBG_Commands::Monitor_Reboot::c_EnterMcubootSerial))
    {
        RequestToLaunchNanoBooter(0);
    }
    else if (
        CLR_DBG_Commands::Monitor_Reboot::c_EnterProprietaryBooter ==
        (rebootOptions & CLR_DBG_Commands::Monitor_Reboot::c_EnterProprietaryBooter))
    {
        RequestToLaunchProprietaryBootloader();
    }

    // apply reboot options and set reboot pending flag
    g_CLR_RT_ExecutionEngine.m_iReboot_Options = rebootOptions;
    CLR_EE_DBG_SET(RebootPending);

    ::Events_Set(SYSTEM_EVENT_FLAG_DEBUGGER_ACTIVITY);
}

CLR_INT64 CLR_RT_ExecutionEngine::GetUptime()
{
    return HAL_Time_CurrentTime() - g_CLR_RT_ExecutionEngine.m_startTime;
}

void CLR_RT_ExecutionEngine::JoinAllThreadsAndExecuteFinalizer()
{
}

void CLR_RT_ExecutionEngine::LoadDownloadedAssemblies()
{
    NATIVE_PROFILE_CLR_CORE();
    PerformGarbageCollection();
    PerformHeapCompaction();

    //
    // Load any patch or similar!
    //
    NANOCLR_FOREACH_NODE(CLR_RT_HeapBlock_WeakReference, weak, m_weakReferences)
    {
        if ((weak->m_identity.m_flags & CLR_RT_HeapBlock_WeakReference::WR_ArrayOfBytes) != 0 &&
            weak->m_targetSerialized)
        {
            CLR_RECORD_ASSEMBLY *header;

            header = (CLR_RECORD_ASSEMBLY *)weak->m_targetSerialized->GetFirstElement();

            if (header->GoodAssembly())
            {
                CLR_RT_Assembly *assm = nullptr;

                if (SUCCEEDED(CLR_RT_Assembly::CreateInstance(header, assm)))
                {
                    assm->file = weak->m_targetSerialized;

                    g_CLR_RT_TypeSystem.Link(assm);
                }
            }
        }
    }
    NANOCLR_FOREACH_NODE_END();

    (void)g_CLR_RT_TypeSystem.ResolveAll();

    NANOCLR_FOREACH_ASSEMBLY(g_CLR_RT_TypeSystem)
    {
        if (pASSM->file)
        {
            //
            // For those assemblies that failed to load (missing dependency?), clean up.
            //
            if ((pASSM->flags & CLR_RT_Assembly::ResolutionCompleted) == 0)
            {
                pASSM->file = nullptr;

                pASSM->DestroyInstance();
            }
        }
    }
    NANOCLR_FOREACH_ASSEMBLY_END();

    g_CLR_RT_TypeSystem.PrepareForExecution();
}

//--//

void CLR_RT_ExecutionEngine::ExecutionConstraint_Suspend()
{
    NATIVE_PROFILE_CLR_CORE();
    s_compensation.Suspend();
}

void CLR_RT_ExecutionEngine::ExecutionConstraint_Resume()
{
    NATIVE_PROFILE_CLR_CORE();
    s_compensation.Resume();
}

//--//

CLR_UINT32 CLR_RT_ExecutionEngine::PerformGarbageCollection()
{
    NATIVE_PROFILE_CLR_CORE();
    m_heapState = c_HeapState_UnderGC;

    CLR_UINT32 freeMem = g_CLR_RT_GarbageCollector.ExecuteGarbageCollection();

    m_heapState = c_HeapState_Normal;

    m_lastHcUsed = nullptr;

#if !defined(BUILD_RTM) || defined(VIRTUAL_DEVICE)
    if (m_fPerformHeapCompaction)
    {
        CLR_EE_SET(Compaction_Pending);
    }
#endif

    g_CLR_RT_ExecutionEngine.SpawnFinalizer();

    return freeMem;
}

void CLR_RT_ExecutionEngine::PerformHeapCompaction()
{
    NATIVE_PROFILE_CLR_CORE();

    if (CLR_EE_DBG_IS(NoCompaction))
        return;

    g_CLR_RT_GarbageCollector.ExecuteCompaction();

    CLR_EE_CLR(Compaction_Pending);

    m_lastHcUsed = nullptr;
}

void CLR_RT_ExecutionEngine::Relocate()
{
    NATIVE_PROFILE_CLR_CORE();

#if defined(NANOCLR_TRACE_MEMORY_STATS)
    if (s_CLR_RT_fTrace_MemoryStats >= c_CLR_RT_Trace_Verbose)
    {
        CLR_Debug::Printf("\r\nGC: performing EE relocation\r\n");
    }
#endif

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_scratchPadArray);
#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

#if !defined(NANOCLR_APPDOMAINS)
    CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_globalLock);
    CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_outOfMemoryException);
#endif

    CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_currentUICulture);
    CLR_RT_GarbageCollector::Heap_Relocate((void **)&m_threadPoolQueue);

    m_weakReferences.Relocate();

    g_CLR_RT_TypeSystem.Relocate();
}

//--//

#if defined(NANOCLR_APPDOMAINS)

void CLR_RT_ExecutionEngine::TryToUnloadAppDomains_Helper_Threads(CLR_RT_DblLinkedList &threads)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_FOREACH_NODE(CLR_RT_Thread, th, threads)
    {
        if (th->m_flags & CLR_RT_Thread::TH_F_ContainsDoomedAppDomain)
        {
            NANOCLR_FOREACH_NODE(CLR_RT_StackFrame, stack, th->m_stackFrames)
            {
                stack->m_appDomain->m_fCanBeUnloaded = false;
            }
            NANOCLR_FOREACH_NODE_END();
        }
    }
    NANOCLR_FOREACH_NODE_END();
}

void CLR_RT_ExecutionEngine::TryToUnloadAppDomains_Helper_Finalizers(CLR_RT_DblLinkedList &finalizers, bool fAlive)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_FOREACH_NODE(CLR_RT_HeapBlock_Finalizer, fin, finalizers)
    {
        if (!fin->m_appDomain->IsLoaded())
        {
            if (fAlive)
            {
                // When an AppDomain is being unloaded, all live finalizers are run, regardless
                // of whether or not they are still reachable.
                m_finalizersPending.LinkAtBack(fin);
            }

            fin->m_appDomain->m_fCanBeUnloaded = false;
        }
    }
    NANOCLR_FOREACH_NODE_END();
}

bool CLR_RT_ExecutionEngine::TryToUnloadAppDomains()
{
    NATIVE_PROFILE_CLR_CORE();
    bool fAnyAppDomainsUnloaded = false;

    NANOCLR_FOREACH_NODE(CLR_RT_AppDomain, appDomain, m_appDomains)
    {
        appDomain->m_fCanBeUnloaded = true;
    }
    NANOCLR_FOREACH_NODE_END();

    TryToUnloadAppDomains_Helper_Finalizers(m_finalizersAlive, true);
    TryToUnloadAppDomains_Helper_Finalizers(m_finalizersPending, false);

    TryToUnloadAppDomains_Helper_Threads(m_threadsReady);
    TryToUnloadAppDomains_Helper_Threads(m_threadsWaiting);

    CLR_EE_CLR(UnloadingAppDomain);

    NANOCLR_FOREACH_NODE(CLR_RT_AppDomain, appDomain, m_appDomains)
    {
        if (appDomain->m_state == CLR_RT_AppDomain::AppDomainState_Unloading)
        {
            if (appDomain->m_fCanBeUnloaded)
            {
                appDomain->m_state = CLR_RT_AppDomain::AppDomainState_Unloaded;
                appDomain->AppDomain_Uninitialize();
                fAnyAppDomainsUnloaded = true;
            }
            else
            {
                CLR_EE_SET(UnloadingAppDomain);
            }
        }
    }
    NANOCLR_FOREACH_NODE_END();

    if (fAnyAppDomainsUnloaded)
    {
        SignalEvents(Event_AppDomain);
#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
        Breakpoint_Assemblies_Loaded();
#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    }

    return fAnyAppDomainsUnloaded;
}

#endif

HRESULT CLR_RT_ExecutionEngine::WaitForDebugger()
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    while (CLR_EE_DBG_IS(Stopped) && !CLR_EE_DBG_IS(RebootPending) && !CLR_EE_DBG_IS(ExitPending))
    {
        // TODO: Generalize this as a standard HAL API
#if defined(VIRTUAL_DEVICE)
        if (HAL_Windows_IsShutdownPending())
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_SHUTTING_DOWN);
        }
#endif

        DebuggerLoop();
    }

#if defined(VIRTUAL_DEVICE)
    NANOCLR_NOCLEANUP();
#else
    NANOCLR_NOCLEANUP_NOLABEL();
#endif
}

#if defined(VIRTUAL_DEVICE)
HRESULT CLR_RT_ExecutionEngine::CreateEntryPointArgs(CLR_RT_HeapBlock &argsBlk, wchar_t *szCommandLineArgs)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    std::list<std::wstring> args;
    CLR_RT_HeapBlock_Array *array;
    CLR_UINT32 iArg;

    wchar_t *szArgNext = nullptr;
    wchar_t *szArg = szCommandLineArgs;
    const wchar_t *sep = L" ";
    wchar_t *context = nullptr;

    szArg = wcstok_s(szArg, sep, &context);

    while (szArg != nullptr)
    {
        std::wstring arg = szArg;
        args.insert(args.end(), arg);

        szArg = wcstok_s(nullptr, sep, &context);
    }

    NANOCLR_CHECK_HRESULT(
        CLR_RT_HeapBlock_Array::CreateInstance(argsBlk, (CLR_UINT32)args.size(), g_CLR_RT_WellKnownTypes.String));

    array = argsBlk.Array();
    iArg = 0;

    for (std::list<std::wstring>::iterator it = args.begin(); it != args.end(); it++, iArg++)
    {
        std::string arg;

        CLR_RT_HeapBlock *blk = (CLR_RT_HeapBlock *)array->GetElement(iArg);
        CLR_RT_UnicodeHelper::ConvertToUTF8((*it).c_str(), arg);

        NANOCLR_CHECK_HRESULT(CLR_RT_HeapBlock_String::CreateInstance(*blk, arg.c_str()));
    }

    NANOCLR_NOCLEANUP();
}

#endif

HRESULT CLR_RT_ExecutionEngine::Execute(wchar_t *entryPointArgs, int maxContextSwitch)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock ref;
    CLR_RT_Thread *thMain = nullptr;

    if (NANOCLR_INDEX_IS_INVALID(g_CLR_RT_TypeSystem.m_entryPoint))
    {
#if !defined(BUILD_RTM) || defined(VIRTUAL_DEVICE)
        CLR_Debug::Printf("Cannot find any entrypoint!\r\n");
#endif
        NANOCLR_SET_AND_LEAVE(CLR_E_ENTRYPOINT_NOT_FOUND);
    }

    NANOCLR_CHECK_HRESULT(WaitForDebugger());

    CLR_EE_DBG_SET_MASK(StateProgramRunning, StateMask);

    NANOCLR_CHECK_HRESULT(CLR_RT_HeapBlock_Delegate::CreateInstance(ref, g_CLR_RT_TypeSystem.m_entryPoint, nullptr));

    {
        CLR_RT_ProtectFromGC gc(ref);

        NANOCLR_CHECK_HRESULT(NewThread(thMain, ref.DereferenceDelegate(), ThreadPriority::Normal, -1));
    }

    {
        CLR_RT_StackFrame *stack = thMain->CurrentFrame();

        if (stack->m_call.target->argumentsCount > 0)
        {
            // Main entrypoint takes an optional String[] parameter.
            // Set the arg to nullptr, if that's the case.

#if defined(VIRTUAL_DEVICE)
            if (entryPointArgs != nullptr)
            {
                NANOCLR_CHECK_HRESULT(CreateEntryPointArgs(stack->m_arguments[0], entryPointArgs));
            }
            else
#else
            (void)entryPointArgs;
#endif
            {
                NANOCLR_CHECK_HRESULT(
                    CLR_RT_HeapBlock_Array::CreateInstance(stack->m_arguments[0], 0, g_CLR_RT_WellKnownTypes.String));
            }
        }
    }

    // To debug static constructors, the thread should be created after the entrypoint thread.
    NANOCLR_CHECK_HRESULT(WaitForDebugger());

    // m_cctorThread is nullptr before call and inialized by the SpawnStaticConstructor
    // This will execute both non-generic and generic type static constructors
    SpawnStaticConstructor(m_cctorThread);

    while (true)
    {
        HRESULT hr2 = ScheduleThreads(maxContextSwitch);
        NANOCLR_CHECK_HRESULT(hr2);

        if (CLR_EE_DBG_IS(RebootPending) || CLR_EE_DBG_IS(ExitPending) || CLR_EE_REBOOT_IS(ClrOnly))
        {
            NANOCLR_SET_AND_LEAVE(S_FALSE);
        }

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
        if (CLR_EE_DBG_IS(Stopped))
        {
            CLR_RT_ExecutionEngine::ExecutionConstraint_Suspend();

            NANOCLR_CHECK_HRESULT(WaitForDebugger());

            CLR_RT_ExecutionEngine::ExecutionConstraint_Resume();
        }
#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

        if (CLR_EE_IS(Compaction_Pending))
        {
            PerformHeapCompaction();
            _ASSERTE(FIMPLIES(CLR_EE_DBG_IS_NOT(NoCompaction), CLR_EE_IS_NOT(Compaction_Pending)));
        }

        if (hr2 == CLR_S_NO_READY_THREADS)
        {
            WaitForActivity();
        }
        else if (hr2 == CLR_S_QUANTUM_EXPIRED)
        {
#if !defined(BUILD_RTM) || defined(VIRTUAL_DEVICE)
            if (m_fPerformGarbageCollection)
            {
#if defined(NANOCLR_GC_VERBOSE)
                if (s_CLR_RT_fTrace_GC >= c_CLR_RT_Trace_Info)
                {
                    CLR_Debug::Printf("    Memory: Forcing GC.\r\n");
                }
#endif
                PerformGarbageCollection();

#if defined(NANOCLR_GC_VERBOSE)
                if (s_CLR_RT_fTrace_Memory > c_CLR_RT_Trace_Info)
                {
                    CLR_UINT32 inUse = g_CLR_RT_GarbageCollector.m_totalBytes - g_CLR_RT_GarbageCollector.m_freeBytes;

                    CLR_Debug::Printf("    Memory: INUSE: %d\r\n", (int)inUse);
                }
#endif
            }
#endif
        }
        else
        {
            break;
        }
    }

    NANOCLR_CLEANUP();

#if defined(NANOCLR_PROFILE_NEW)
    /* g_CLR_RT_ExecutionEngine.Cleanup() gets called too late to flush things out on the emulator since it
     * only gets called when the finalizer dealing with the managed half of the emulator runs.
     */
    g_CLR_PRF_Profiler.Stream_Flush();
#endif

#if defined(VIRTUAL_DEVICE)
#if defined(NANOCLR_PROFILE_NEW)
    if (CLR_EE_PRF_IS(Enabled))
    {
        // Clients do not get all the messages they want if a program happens to end and the emulator terminates before
        // the pipe can be read; furthermore the emulator must be able to persist until all required data is requested.
        CLR_EE_DBG_SET(Stopped);
    }
#endif

    // By skipping the whole CLRStartup routine, the Monitor_Program_Exit message never gets sent to clients.
    if (CLR_EE_DBG_IS_NOT(RebootPending))
    {
        CLR_EE_DBG_EVENT_BROADCAST(CLR_DBG_Commands::c_Monitor_ProgramExit, 0, nullptr, WP_Flags_c_NonCritical);
    }

    WaitForDebugger();
#endif

    NANOCLR_CLEANUP_END();
}

bool CLR_RT_ExecutionEngine::EnsureSystemThread(CLR_RT_Thread *&thread, int priority)
{
    NATIVE_PROFILE_CLR_CORE();

    if (thread == nullptr)
    {
        return SUCCEEDED(NewThread(thread, nullptr, priority, -1, CLR_RT_Thread::TH_F_System));
    }
    else
    {
        return thread->CanThreadBeReused();
    }
}

void CLR_RT_ExecutionEngine::SpawnTimer()
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_FOREACH_NODE(CLR_RT_HeapBlock_Timer, timer, m_timers)
    {
        if (timer->m_flags & CLR_RT_HeapBlock_Timer::c_Triggered)
        {
            if (EnsureSystemThread(m_timerThread, ThreadPriority::Normal))
            {
                // only fire one timer at a time

                timer->SpawnTimer(m_timerThread);

                // put at the back of the queue to allow for fairness of the timers.
                m_timers.LinkAtBack(timer);
            }
            break;
        }
    }
    NANOCLR_FOREACH_NODE_END();
}

HRESULT CLR_RT_ExecutionEngine::EnqueueThreadPoolWork(CLR_RT_HeapBlock &callback, CLR_RT_HeapBlock &state)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock newQueue;
    CLR_RT_HeapBlock_Array *queue;
    CLR_RT_HeapBlock *slots;
    CLR_UINT32 capacity;
    CLR_UINT32 tail;
    HRESULT spawn;

    newQueue.SetObjectReference(nullptr);

    {
        CLR_RT_ProtectFromGC gc(newQueue);

        queue = (m_threadPoolQueue == nullptr) ? nullptr : (CLR_RT_HeapBlock_Array *)m_threadPoolQueue;
        capacity = (queue == nullptr) ? 0 : queue->m_numOfElements / 2;

        if (m_threadPoolCount == capacity)
        {
            CLR_UINT32 newCapacity = (capacity == 0) ? 8 : capacity * 2;

            NANOCLR_CHECK_HRESULT(
                CLR_RT_HeapBlock_Array::CreateInstance(newQueue, newCapacity * 2, g_CLR_RT_WellKnownTypes.Object));

            CLR_RT_HeapBlock *newSlots = (CLR_RT_HeapBlock *)newQueue.DereferenceArray()->GetFirstElement();

            if (queue != nullptr)
            {
                // the allocation may have compacted the heap: read the queue again
                queue = (CLR_RT_HeapBlock_Array *)m_threadPoolQueue;
                slots = (CLR_RT_HeapBlock *)queue->GetFirstElement();

                for (CLR_UINT32 i = 0; i < m_threadPoolCount; i++)
                {
                    CLR_UINT32 source = ((m_threadPoolHead + i) % capacity) * 2;

                    newSlots[i * 2].Assign(slots[source]);
                    newSlots[i * 2 + 1].Assign(slots[source + 1]);
                }
            }

            m_threadPoolQueue = newQueue.Dereference();
            m_threadPoolHead = 0;
            queue = (CLR_RT_HeapBlock_Array *)m_threadPoolQueue;
            capacity = newCapacity;
        }

        slots = (CLR_RT_HeapBlock *)queue->GetFirstElement();
        tail = ((m_threadPoolHead + m_threadPoolCount) % capacity) * 2;

        slots[tail].Assign(callback);
        slots[tail + 1].Assign(state);
        m_threadPoolCount++;
    }

    spawn = SpawnThreadPoolWork();

    if (FAILED(spawn) && !IsThreadPoolBusy())
    {
        queue = (CLR_RT_HeapBlock_Array *)m_threadPoolQueue;
        capacity = queue->m_numOfElements / 2;
        slots = (CLR_RT_HeapBlock *)queue->GetFirstElement();
        tail = ((m_threadPoolHead + m_threadPoolCount - 1) % capacity) * 2;

        slots[tail].SetObjectReference(nullptr);
        slots[tail + 1].SetObjectReference(nullptr);
        m_threadPoolCount--;

        NANOCLR_SET_AND_LEAVE(spawn);
    }

    NANOCLR_NOCLEANUP();
}

CLR_UINT32 CLR_RT_ExecutionEngine::CountBusyThreadPoolThreads()
{
    NATIVE_PROFILE_CLR_CORE();

    CLR_UINT32 busy = 0;

    for (CLR_UINT32 i = 0; i < NANOCLR_THREADPOOL_MAX_THREADS; i++)
    {
        if (m_threadPoolThreads[i] != nullptr && !m_threadPoolThreads[i]->CanThreadBeReused())
        {
            busy++;
        }
    }

    return busy;
}

bool CLR_RT_ExecutionEngine::IsThreadPoolBusy()
{
    NATIVE_PROFILE_CLR_CORE();

    return CountBusyThreadPoolThreads() > 0;
}

void CLR_RT_ExecutionEngine::DropThreadPoolHead()
{
    NATIVE_PROFILE_CLR_CORE();

    CLR_RT_HeapBlock_Array *queue = (CLR_RT_HeapBlock_Array *)m_threadPoolQueue;
    CLR_RT_HeapBlock *slots = (CLR_RT_HeapBlock *)queue->GetFirstElement();

    slots[m_threadPoolHead * 2].SetObjectReference(nullptr);
    slots[m_threadPoolHead * 2 + 1].SetObjectReference(nullptr);

    m_threadPoolHead = (m_threadPoolHead + 1) % (queue->m_numOfElements / 2);
    m_threadPoolCount--;
}

HRESULT CLR_RT_ExecutionEngine::SpawnThreadPoolWork()
{
    NATIVE_PROFILE_CLR_CORE();

    while (m_threadPoolCount > 0)
    {
        CLR_RT_Thread *th = nullptr;
        bool creationFailed = false;

        if (CountBusyThreadPoolThreads() >= m_threadPoolMax)
        {
            return S_OK;
        }

        for (CLR_UINT32 i = 0; i < m_threadPoolMax; i++)
        {
            if (EnsureSystemThread(m_threadPoolThreads[i], ThreadPriority::Normal))
            {
                th = m_threadPoolThreads[i];
                break;
            }

            if (m_threadPoolThreads[i] == nullptr)
            {
                creationFailed = true;
                break;
            }
        }

        if (th == nullptr)
        {
            return creationFailed ? CLR_E_OUT_OF_MEMORY : S_OK;
        }

        CLR_RT_HeapBlock delegateRef;
        CLR_RT_HeapBlock stateRef;

        delegateRef.SetObjectReference(nullptr);
        stateRef.SetObjectReference(nullptr);

        CLR_RT_ProtectFromGC gcDelegate(delegateRef);
        CLR_RT_ProtectFromGC gcState(stateRef);

        CLR_RT_HeapBlock_Array *queue = (CLR_RT_HeapBlock_Array *)m_threadPoolQueue;
        CLR_RT_HeapBlock *slots = (CLR_RT_HeapBlock *)queue->GetFirstElement();
        CLR_UINT32 index = m_threadPoolHead * 2;

        delegateRef.Assign(slots[index]);
        stateRef.Assign(slots[index + 1]);

        CLR_UINT32 status = th->m_status;
        HRESULT hr = th->PushThreadProcDelegate(delegateRef.DereferenceDelegate());

        if (SUCCEEDED(hr))
        {
            // the push may have moved the heap
            DropThreadPoolHead();

            CLR_RT_StackFrame *stack = th->FirstFrame();

            if (stack->Next() != nullptr)
            {
                int argumentsCount = stack->m_call.target->argumentsCount;
                int firstArgument = (stack->m_call.target->flags & CLR_RECORD_METHODDEF::MD_Static) ? 0 : 1;

                if (argumentsCount > firstArgument)
                {
                    stack->m_arguments[argumentsCount - 1].Assign(stateRef);
                }
            }

            th->m_terminationCallback = CLR_RT_ExecutionEngine::ThreadPoolTerminationCallback;
            th->m_terminationParameter = th;
        }
        else
        {
            while (th->CurrentFrame()->Prev() != nullptr)
            {
                th->CurrentFrame()->Pop();
            }

            th->m_status = status;
            th->m_dlg = nullptr;

            if (hr == CLR_E_OUT_OF_MEMORY)
            {
                // the item stays queued and is retried when a worker ends, on the next enqueue or by the scheduler
                return hr;
            }

            // a failure that retrying won't fix: drop the item so it can't block the queue
            DropThreadPoolHead();
        }
    }

    return S_OK;
}

void CLR_RT_ExecutionEngine::ThreadPoolTerminationCallback(void *param)
{
    NATIVE_PROFILE_CLR_CORE();

    CLR_RT_Thread *th = (CLR_RT_Thread *)param;

    CLR_RT_SubThread::DestroyInstance(th, (CLR_RT_SubThread *)th->m_subThreads.FirstNode(), 0);

    g_CLR_RT_ExecutionEngine.m_threadPoolCompleted++;
    g_CLR_RT_ExecutionEngine.SpawnThreadPoolWork();
}

CLR_UINT32 CLR_RT_ExecutionEngine::GetThreadPoolInfo(int what)
{
    NATIVE_PROFILE_CLR_CORE();

    CLR_UINT32 threads = 0;
    CLR_UINT32 busy = 0;

    for (CLR_UINT32 i = 0; i < NANOCLR_THREADPOOL_MAX_THREADS; i++)
    {
        if (m_threadPoolThreads[i] != nullptr)
        {
            threads++;

            if (!m_threadPoolThreads[i]->CanThreadBeReused())
            {
                busy++;
            }
        }
    }

    switch (what)
    {
        case 0:
            return m_threadPoolMax;
        case 1:
            return threads;
        case 2:
            return busy;
        case 3:
            return m_threadPoolCount;
        default:
            return m_threadPoolCompleted;
    }
}

CLR_UINT8 CLR_RT_ExecutionEngine::GetStaticConstructorState(
    const CLR_RT_TypeDef_Instance &type,
    CLR_RT_Thread *thread
#if defined(NANOCLR_APPDOMAINS)
    ,
    CLR_RT_AppDomain *appDomain
#endif
)
{
#if defined(NANOCLR_APPDOMAINS)
    if (appDomain == nullptr && thread != nullptr)
    {
        appDomain = thread->CurrentAppDomain();
    }

    if (appDomain == nullptr)
    {
        appDomain = GetCurrentAppDomain();
    }

    if (appDomain == nullptr)
    {
        return StaticConstructorFailed;
    }

    CLR_RT_AppDomainAssembly *appDomainAssembly = appDomain->FindAppDomainAssembly(type.assembly);
    if (appDomainAssembly == nullptr)
    {
        return StaticConstructorFailed;
    }

    CLR_UINT8 *states =
        (CLR_UINT8 *)(appDomainAssembly->m_pStaticFields + appDomainAssembly->m_assembly->m_iStaticFields);
    return states[type.Type()];
#else
    (void)thread;

    const CLR_UINT32 flags = type.CrossReference().flags;
    if (flags & CLR_RT_TypeDef_CrossReference::TD_CR_StaticConstructorRunning)
    {
        return StaticConstructorRunning;
    }
    if (flags & CLR_RT_TypeDef_CrossReference::TD_CR_StaticConstructorFailed)
    {
        return StaticConstructorFailed;
    }
    if (flags & CLR_RT_TypeDef_CrossReference::TD_CR_StaticConstructorCalled)
    {
        return StaticConstructorCompleted;
    }

    return StaticConstructorNotStarted;
#endif
}

void CLR_RT_ExecutionEngine::SetStaticConstructorState(
    const CLR_RT_TypeDef_Instance &type,
    CLR_RT_Thread *thread,
    CLR_UINT8 state
#if defined(NANOCLR_APPDOMAINS)
    ,
    CLR_RT_AppDomain *appDomain
#endif
)
{
#if defined(NANOCLR_APPDOMAINS)
    if (appDomain == nullptr && thread != nullptr)
    {
        appDomain = thread->CurrentAppDomain();
    }

    if (appDomain == nullptr)
    {
        appDomain = GetCurrentAppDomain();
    }

    if (appDomain == nullptr)
    {
        return;
    }

    CLR_RT_AppDomainAssembly *appDomainAssembly = appDomain->FindAppDomainAssembly(type.assembly);
    if (appDomainAssembly == nullptr)
    {
        return;
    }

    CLR_UINT8 *states =
        (CLR_UINT8 *)(appDomainAssembly->m_pStaticFields + appDomainAssembly->m_assembly->m_iStaticFields);
    states[type.Type()] = state;
#else
    (void)thread;

    CLR_RT_TypeDef_CrossReference &crossReference = type.CrossReference();
    crossReference.flags &=
        ~(CLR_RT_TypeDef_CrossReference::TD_CR_StaticConstructorCalled |
          CLR_RT_TypeDef_CrossReference::TD_CR_StaticConstructorRunning |
          CLR_RT_TypeDef_CrossReference::TD_CR_StaticConstructorFailed);

    switch (state)
    {
        case StaticConstructorRunning:
            crossReference.flags |= CLR_RT_TypeDef_CrossReference::TD_CR_StaticConstructorRunning;
            break;
        case StaticConstructorCompleted:
            crossReference.flags |= CLR_RT_TypeDef_CrossReference::TD_CR_StaticConstructorCalled;
            break;
        case StaticConstructorFailed:
            crossReference.flags |= CLR_RT_TypeDef_CrossReference::TD_CR_StaticConstructorFailed;
            break;
        default:
            break;
    }
#endif
}

HRESULT CLR_RT_ExecutionEngine::EnsureStaticConstructorCompleted(CLR_RT_TypeDef_Instance &type, CLR_RT_Thread *thread)
{
    NATIVE_PROFILE_CLR_CORE();

    if (type.target == nullptr || !type.assembly->HasStaticConstructor(type))
    {
        return S_OK;
    }

    CLR_UINT8 state = GetStaticConstructorState(type, thread);
    if (state == StaticConstructorCompleted)
    {
        return S_OK;
    }
    if (state == StaticConstructorFailed)
    {
        return CLR_E_WRONG_TYPE;
    }

    if (state == StaticConstructorRunning)
    {
        CLR_RT_StackFrame *frame = thread->CurrentFrame();
        while (frame != nullptr && frame->Caller() != nullptr)
        {
            if (frame->m_call.target != nullptr &&
                (frame->m_call.target->flags & CLR_RECORD_METHODDEF::MD_StaticConstructor) != 0 &&
                (frame->m_call.genericType == nullptr || !NANOCLR_INDEX_IS_VALID(*frame->m_call.genericType)))
            {
                CLR_RT_TypeDef_Instance frameType{};
                if (frameType.InitializeFromMethod(frame->m_call) && frameType.data == type.data)
                {
                    return S_OK;
                }
            }

            frame = frame->Caller();
        }

        return CLR_E_RESCHEDULE;
    }

    const CLR_RECORD_TYPEDEF *typeDef = type.target;
    const CLR_RECORD_METHODDEF *method = type.assembly->GetMethodDef(typeDef->firstMethod);
    int methodCount = typeDef->virtualMethodCount + typeDef->instanceMethodCount + typeDef->staticMethodCount;
    CLR_RT_MethodDef_Index cctorIndex{};
    bool foundCctor = false;

    for (int i = 0; i < methodCount; i++, method++)
    {
        if (method->flags & CLR_RECORD_METHODDEF::MD_StaticConstructor)
        {
            cctorIndex.Set(type.assembly->assemblyIndex, typeDef->firstMethod + i);
            foundCctor = true;
            break;
        }
    }

    if (!foundCctor)
    {
        return S_OK;
    }

    CLR_RT_MethodDef_Instance cctor{};
    if (!cctor.InitializeFromIndex(cctorIndex))
    {
        return CLR_E_WRONG_TYPE;
    }

    SetStaticConstructorState(type, thread, StaticConstructorRunning);

    HRESULT hr = CLR_RT_StackFrame::Push(thread, cctor, -1);
    if (FAILED(hr))
    {
        SetStaticConstructorState(type, thread, StaticConstructorNotStarted);
        return hr;
    }

    return CLR_E_PROCESS_EXCEPTION;
}

void CLR_RT_ExecutionEngine::CompleteStaticConstructor(CLR_RT_MethodDef_Instance method, CLR_RT_Thread *thread)
{
    if (method.target == nullptr || (method.target->flags & CLR_RECORD_METHODDEF::MD_StaticConstructor) == 0 ||
        (method.genericType != nullptr && NANOCLR_INDEX_IS_VALID(*method.genericType)))
    {
        return;
    }

    CLR_RT_TypeDef_Instance type{};
    if (type.InitializeFromMethod(method))
    {
        SetStaticConstructorState(
            type,
            thread,
            thread->m_currentException.Dereference() == nullptr ? StaticConstructorCompleted : StaticConstructorFailed
#if defined(NANOCLR_APPDOMAINS)
            ,
            thread->CurrentAppDomain()
#endif
        );
    }
}

void CLR_RT_ExecutionEngine::StaticConstructorTerminationCallback(void *arg)
{
    (void)arg;

    NATIVE_PROFILE_CLR_CORE();

    // If the completed .cctor was for a generic type, mark it as executed
    CLR_RT_HeapBlock_Delegate *dlg = g_CLR_RT_ExecutionEngine.m_cctorThread->m_dlg;
    if (dlg != nullptr && dlg->m_genericTypeSpec.data != 0)
    {
        // This was a generic type .cctor - compute hash and mark as executed
        CLR_RT_TypeSpec_Instance genericTypeInstance{};
        if (genericTypeInstance.InitializeFromIndex(dlg->m_genericTypeSpec))
        {
            CLR_RT_MethodDef_Instance contextMethod{};
            contextMethod.ClearInstance();
            contextMethod.methodSpec = dlg->m_genericMethodSpec;

            CLR_RT_GenericInstance *record =
                CLR_RT_TypeSystem::FindOrCreateGenericInstance(genericTypeInstance, nullptr, &contextMethod);

            if (record != nullptr)
            {
                record->m_flags &= ~CLR_RT_GenericInstance::c_Scheduled;
                record->m_flags |= CLR_RT_GenericInstance::c_Executed;
            }
        }
    }

    g_CLR_RT_ExecutionEngine.SpawnStaticConstructor(g_CLR_RT_ExecutionEngine.m_cctorThread);
}

#if defined(NANOCLR_APPDOMAINS)
bool CLR_RT_ExecutionEngine::SpawnStaticConstructorHelper(
    CLR_RT_AppDomain *appDomain,
    CLR_RT_AppDomainAssembly *appDomainAssembly,
    const CLR_RT_MethodDef_Index &index)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_MethodDef_Index indexNext;

    _ASSERTE(m_cctorThread != nullptr);
    //_ASSERTE(m_cctorThread->CanThreadBeReused());

    indexNext.data = index.data;

    _ASSERTE(appDomainAssembly != nullptr);

    while (appDomainAssembly->m_assembly->FindNextStaticConstructor(indexNext))
    {
        CLR_RT_MethodDef_Instance cctor{};
        CLR_RT_TypeDef_Instance type{};
        if (!cctor.InitializeFromIndex(indexNext) || !type.InitializeFromMethod(cctor))
        {
            indexNext.data++;
            continue;
        }

        if (GetStaticConstructorState(type, m_cctorThread, appDomain) != StaticConstructorNotStarted)
        {
            indexNext.data++;
            continue;
        }

        CLR_RT_HeapBlock_Delegate *dlg;
        CLR_RT_HeapBlock refDlg;
        refDlg.SetObjectReference(nullptr);
        CLR_RT_ProtectFromGC gc(refDlg);

        if (SUCCEEDED(CLR_RT_HeapBlock_Delegate::CreateInstance(refDlg, indexNext, nullptr)))
        {
            dlg = refDlg.DereferenceDelegate();
            dlg->m_appDomain = appDomain;

            if (SUCCEEDED(m_cctorThread->PushThreadProcDelegate(dlg)))
            {
                SetStaticConstructorState(type, m_cctorThread, StaticConstructorRunning, appDomain);
                m_cctorThread->m_terminationCallback = CLR_RT_ExecutionEngine::StaticConstructorTerminationCallback;

                return true;
            }
        }
    }

    appDomainAssembly->m_flags |= CLR_RT_AppDomainAssembly::StaticConstructorsExecuted;
    return false;
}

void CLR_RT_ExecutionEngine::SpawnStaticConstructor(CLR_RT_Thread *&pCctorThread)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock_Delegate *dlg = nullptr;

    if (!EnsureSystemThread(pCctorThread, ThreadPriority::System_Highest))
        return;

    dlg = pCctorThread->m_dlg;

    if (dlg != nullptr)
    {
        CLR_RT_AppDomainAssembly *appDomainAssembly;
        CLR_RT_MethodDef_Index index = dlg->DelegateFtn();
        CLR_RT_MethodDef_Instance inst;

        // Find next static constructor for given index
        _ASSERTE(NANOCLR_INDEX_IS_VALID(index));
        _SIDE_ASSERTE(inst.InitializeFromIndex(index));

        appDomainAssembly = dlg->m_appDomain->FindAppDomainAssembly(inst.m_assm);

        _ASSERTE(appDomainAssembly != nullptr);
        _ASSERTE(appDomainAssembly->m_assembly == inst.m_assm);

        // This is ok if index is no longer valid.  SpawnStaticConstructorHelper will call FindNextStaticConstructor
        // which will fail
        index.m_data++;

        // This is not the first static constructor run in this appDomain
        if (SpawnStaticConstructorHelper(dlg->m_appDomain, appDomainAssembly, index))
            return;
    }

    // first, find the AppDomainAssembly to run. (what about appdomains!!!)
    NANOCLR_FOREACH_NODE(CLR_RT_AppDomain, appDomain, g_CLR_RT_ExecutionEngine.m_appDomains)
    {
        NANOCLR_FOREACH_NODE(CLR_RT_AppDomainAssembly, appDomainAssembly, appDomain->m_appDomainAssemblies)
        {
            CLR_RT_Assembly *assembly = appDomainAssembly->m_assembly;

            // Find an AppDomainAssembly that does not have it's static constructor bit set...
            if ((appDomainAssembly->m_flags & CLR_RT_AppDomainAssembly::StaticConstructorsExecuted) == 0)
            {
                CLR_RT_MethodDef_Index index;
                index.Set(assembly->m_index, 0);

#ifdef DEBUG

                // Check that all dependent assemblies have had static constructors run.
                CLR_RT_AssemblyRef_CrossReference *ar = assembly->m_pCrossReference_AssemblyRef;
                for (int i = 0; i < assembly->m_pTablesSize[TBL_AssemblyRef]; i++, ar++)
                {
                    CLR_RT_AppDomainAssembly *appDomainAssemblyRef = appDomain->FindAppDomainAssembly(ar->m_target);

                    _ASSERTE(appDomainAssemblyRef != nullptr);
                    _ASSERTE(appDomainAssemblyRef->m_flags & CLR_RT_AppDomainAssembly::StaticConstructorsExecuted);
                }
#endif

                if (SpawnStaticConstructorHelper(appDomain, appDomainAssembly, index))
                    return;
            }
        }
        NANOCLR_FOREACH_NODE_END();
    }
    NANOCLR_FOREACH_NODE_END();

    // No more static constructors needed...
    // Perform 1 action:
    // 1. Destroy constructor thread.
    pCctorThread->DestroyInstance();
}
#else  // NANOCLR_APPDOMAINS

bool CLR_RT_ExecutionEngine::SpawnStaticConstructorHelper(
    CLR_RT_Assembly *assembly,
    const CLR_RT_MethodDef_Index &index)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_MethodDef_Index indexNext;

    _ASSERTE(m_cctorThread != nullptr);
    _ASSERTE(m_cctorThread->CanThreadBeReused());

    indexNext.data = index.data;

    _ASSERTE(assembly != nullptr);

    while (assembly->FindNextStaticConstructor(indexNext))
    {
        CLR_RT_MethodDef_Instance cctor{};
        CLR_RT_TypeDef_Instance type{};
        if (!cctor.InitializeFromIndex(indexNext) || !type.InitializeFromMethod(cctor))
        {
            indexNext.data++;
            continue;
        }

        if (GetStaticConstructorState(type, m_cctorThread) != StaticConstructorNotStarted)
        {
            indexNext.data++;
            continue;
        }

        CLR_RT_HeapBlock_Delegate *dlg;
        CLR_RT_HeapBlock refDlg;

        refDlg.SetObjectReference(nullptr);
        CLR_RT_ProtectFromGC gc(refDlg);

        if (SUCCEEDED(CLR_RT_HeapBlock_Delegate::CreateInstance(refDlg, indexNext, nullptr)))
        {
            dlg = refDlg.DereferenceDelegate();

            if (SUCCEEDED(m_cctorThread->PushThreadProcDelegate(dlg)))
            {
                SetStaticConstructorState(type, m_cctorThread, StaticConstructorRunning);
                m_cctorThread->m_terminationCallback = CLR_RT_ExecutionEngine::StaticConstructorTerminationCallback;

                return true;
            }
        }
    }

    // Set flag to indicate regular static constructors have been processed
    assembly->flags |= CLR_RT_Assembly::StaticConstructorsExecuted;
    return false;
}

bool CLR_RT_ExecutionEngine::SpawnGenericTypeStaticConstructorsHelper(
    CLR_RT_Assembly *assembly,
    const CLR_RT_TypeSpec_Index &startTypeSpecIndex)
{
    NATIVE_PROFILE_CLR_CORE();

    _ASSERTE(m_cctorThread != nullptr);
    _ASSERTE(m_cctorThread->CanThreadBeReused());
    _ASSERTE(assembly != nullptr);

    // Crawl TypeSpecs to schedule .cctors for closed generic types — resumable from
    // startTypeSpecIndex. See CLAUDE.md "Generic .cctor lifecycle".
    int numTypeSpec = assembly->tablesSize[TBL_TypeSpec];
    CLR_UINT32 startIndex = startTypeSpecIndex.TypeSpec();
    CLR_RT_TypeSpec_CrossReference *tsCross = assembly->crossReferenceTypeSpec + startIndex;

    for (int iTs = startIndex; iTs < numTypeSpec; iTs++, tsCross++)
    {
        // Build a TypeSpec_Instance to check if this is a closed generic instantiation
        CLR_RT_TypeSpec_Instance genericTypeInstance{};
        CLR_RT_TypeSpec_Index tsIndex;
        tsIndex.Set(assembly->assemblyIndex, iTs);

        if (!genericTypeInstance.InitializeFromIndex(tsIndex))
        {
            continue;
        }

        // Only for closed generic instantiations (have genericTypeDef)
        if (!genericTypeInstance.IsClosedGenericType())
        {
            continue;
        }

        // Get the generic type definition
        CLR_RT_TypeDef_Index typeDef = genericTypeInstance.genericTypeDef;

        // Check if the generic type definition has a static constructor
        CLR_RT_Assembly *ownerAsm = g_CLR_RT_TypeSystem.m_assemblies[typeDef.Assembly() - 1];
        if (!ownerAsm->HasStaticConstructor(typeDef))
        {
            continue;
        }

        // Find the static constructor method for this generic type definition
        const CLR_RECORD_TYPEDEF *ownerTd = ownerAsm->GetTypeDef(typeDef.Type());
        const CLR_RECORD_METHODDEF *md = ownerAsm->GetMethodDef(ownerTd->firstMethod);

        // Calculate total method count for this type
        int methodCount = ownerTd->virtualMethodCount + ownerTd->instanceMethodCount + ownerTd->staticMethodCount;

        CLR_RT_MethodDef_Index cctorIndex;
        bool foundCctor = false;

        for (int i = 0; i < methodCount; i++, md++)
        {
            if (md->flags & CLR_RECORD_METHODDEF::MD_StaticConstructor)
            {
                cctorIndex.Set(ownerAsm->assemblyIndex, ownerTd->firstMethod + i);
                foundCctor = true;
                break;
            }
        }

        if (!foundCctor)
        {
            continue;
        }

        // Over the limits or out of memory: skip this .cctor
        CLR_RT_GenericInstance *record = CLR_RT_TypeSystem::FindOrCreateGenericInstance(genericTypeInstance);

        if (record == nullptr)
        {
            continue;
        }

        if (record->m_flags & (CLR_RT_GenericInstance::c_Scheduled | CLR_RT_GenericInstance::c_Executed))
        {
            continue;
        }

        // Mark as scheduled to prevent duplicate scheduling
        record->m_flags |= CLR_RT_GenericInstance::c_Scheduled;

        // Create delegate for the generic type .cctor
        CLR_RT_HeapBlock_Delegate *dlg;
        CLR_RT_HeapBlock refDlg;

        refDlg.SetObjectReference(nullptr);
        CLR_RT_ProtectFromGC gc(refDlg);

        if (SUCCEEDED(CLR_RT_HeapBlock_Delegate::CreateInstance(refDlg, cctorIndex, nullptr)))
        {
            dlg = refDlg.DereferenceDelegate();

            // Store the current closed generic TypeSpec index for correct resumption
            dlg->m_genericTypeSpec = tsIndex;

            if (SUCCEEDED(m_cctorThread->PushThreadProcDelegate(dlg)))
            {
                m_cctorThread->m_terminationCallback = StaticConstructorTerminationCallback;
                return true;
            }
        }

        // If we failed to schedule, clear the scheduled flag
        record->m_flags &= ~CLR_RT_GenericInstance::c_Scheduled;
    }

    // no more generic type .cctors for this assembly - set flag
    assembly->flags |= CLR_RT_Assembly::StaticGenericConstructorsExecuted;
    return false;
}

void CLR_RT_ExecutionEngine::SpawnStaticConstructor(CLR_RT_Thread *&pCctorThread)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock_Delegate *dlg = nullptr;

    if (!EnsureSystemThread(pCctorThread, ThreadPriority::System_Highest))
        return;

    dlg = pCctorThread->m_dlg;

    if (dlg != nullptr)
    {
        CLR_RT_MethodDef_Index index = dlg->DelegateFtn();
        CLR_RT_MethodDef_Instance inst{};

        // Find next static constructor for given index
        _ASSERTE(NANOCLR_INDEX_IS_VALID(index));
        _SIDE_ASSERTE(inst.InitializeFromIndex(index));

        // Check if this is a generic type .cctor (has m_genericTypeSpec.data != 0 in the delegate)
        if (dlg->m_genericTypeSpec.data != 0)
        {
            // One reached at runtime has no row to resume the crawl after.
            if (!dlg->m_genericTypeSpec.IsRuntime())
            {
                // Extract the TypeSpec index from the delegate and increment to next TypeSpec
                CLR_RT_TypeSpec_Index tsIndex = dlg->m_genericTypeSpec;
                CLR_RT_Assembly *assembly = g_CLR_RT_TypeSystem.m_assemblies[tsIndex.Assembly() - 1];

                // Increment to next TypeSpec (same pattern as regular .cctor)
                tsIndex.data++;

                if (SpawnGenericTypeStaticConstructorsHelper(assembly, tsIndex))
                {
                    return;
                }
            }
        }
        else
        {
            // Regular static constructor - increment to next method index
            index.data++;

            if (SpawnStaticConstructorHelper(inst.assembly, index))
            {
                return;
            }
        }
    }

    // keep iterating until no more static constructors can be spawned
    // note that multiple passes may be needed to satisfy all dependencies
    bool anySpawned;

    do
    {
        anySpawned = false;

        NANOCLR_FOREACH_ASSEMBLY(g_CLR_RT_TypeSystem)
        {
            // Check if regular static constructors need to be executed
            if ((pASSM->flags & CLR_RT_Assembly::StaticConstructorsExecuted) == 0)
            {
                CLR_RT_MethodDef_Index index;
                index.Set(pASSM->assemblyIndex, 0);
                bool dependenciesSatisfied = true;

                // Check that all dependent assemblies have had regular static constructors run
                CLR_RT_AssemblyRef_CrossReference *ar = pASSM->crossReferenceAssemblyRef;
                for (int i = 0; i < pASSM->tablesSize[TBL_AssemblyRef]; i++, ar++)
                {
                    if ((ar->target->flags & CLR_RT_Assembly::StaticConstructorsExecuted) == 0)
                    {
                        dependenciesSatisfied = false;
                        break;
                    }
                }

                if (dependenciesSatisfied)
                {
                    if (SpawnStaticConstructorHelper(pASSM, index))
                    {
                        return;
                    }

                    // returned false, meaning it set the flag and there are no more cctors for this assembly.
                    // flag that progress was made and we should re-iterate
                    anySpawned = true;
                }

                // if there are dependencies not satisfied, just continue to next assembly
                continue;
            }

            // Check if generic type static constructors need to be executed
            if ((pASSM->flags & CLR_RT_Assembly::StaticGenericConstructorsExecuted) == 0)
            {
                bool dependenciesSatisfied = true;

                // Check that all dependent assemblies have had regular static constructors run
                CLR_RT_AssemblyRef_CrossReference *ar = pASSM->crossReferenceAssemblyRef;
                for (int i = 0; i < pASSM->tablesSize[TBL_AssemblyRef]; i++, ar++)
                {
                    if ((ar->target->flags & CLR_RT_Assembly::StaticConstructorsExecuted) == 0)
                    {
                        dependenciesSatisfied = false;
                        break;
                    }
                }

                if (dependenciesSatisfied)
                {
                    CLR_RT_TypeSpec_Index startIndex;
                    startIndex.Set(pASSM->assemblyIndex, 0);

                    if (SpawnGenericTypeStaticConstructorsHelper(pASSM, startIndex))
                    {
                        return;
                    }

                    // returned false, meaning it set the flag and there are no more generic cctors for this assembly.
                    // flag that progress was made and we should re-iterate
                    anySpawned = true;
                }
            }
        }
        NANOCLR_FOREACH_ASSEMBLY_END();

    } while (anySpawned);

    pCctorThread->DestroyInstance();
}
#endif // NANOCLR_APPDOMAINS

void CLR_RT_ExecutionEngine::FinalizerTerminationCallback(void *arg)
{
    (void)arg;

    NATIVE_PROFILE_CLR_CORE();
    g_CLR_RT_ExecutionEngine.SpawnFinalizer();
}

void CLR_RT_ExecutionEngine::SpawnFinalizer()
{
    NATIVE_PROFILE_CLR_CORE();

    CLR_RT_HeapBlock_Finalizer *fin = (CLR_RT_HeapBlock_Finalizer *)m_finalizersPending.FirstNode();

    if (fin->Next() != nullptr)
    {
        CLR_RT_HeapBlock delegate;

        delegate.SetObjectReference(nullptr);
        CLR_RT_ProtectFromGC gc(delegate);

#if defined(NANOCLR_APPDOMAINS)
        (void)SetCurrentAppDomain(fin->m_appDomain);
#endif

        if (EnsureSystemThread(m_finalizerThread, ThreadPriority::BelowNormal))
        {
            if (SUCCEEDED(CLR_RT_HeapBlock_Delegate::CreateInstance(delegate, fin->m_md, nullptr)))
            {
                CLR_RT_HeapBlock_Delegate *dlg = delegate.DereferenceDelegate();

                dlg->m_object.SetObjectReference(fin->m_object);

                if (SUCCEEDED(m_finalizerThread->PushThreadProcDelegate(dlg)))
                {
                    g_CLR_RT_EventCache.Append_Node(fin);
                    m_finalizerThread->m_terminationCallback = CLR_RT_ExecutionEngine::FinalizerTerminationCallback;
                }
            }
        }
    }
}

void CLR_RT_ExecutionEngine::AdjustExecutionCounter(CLR_RT_DblLinkedList &threadList, int iUpdateValue)

{ // Iterate over threads in increase executioin counter by iUpdateValue
    NANOCLR_FOREACH_NODE(CLR_RT_Thread, pThread, threadList)
    {
        pThread->m_executionCounter += iUpdateValue;
        // Update m_executionCounter if thread is too behind of m_GlobalExecutionCounter
        pThread->BringExecCounterToDate(m_GlobalExecutionCounter);
    }
    NANOCLR_FOREACH_NODE_END()
}

void CLR_RT_ExecutionEngine::UpdateToLowestExecutionCounter(CLR_RT_Thread *pThread) const
{
    // Set the m_executionCounter in thread to lowest value among ready threads.
    // Thus it will be executed last.
    pThread->m_executionCounter = m_GlobalExecutionCounter - 1;
}

void CLR_RT_ExecutionEngine::RetrieveCurrentMethod(CLR_UINT32 &assmIndex, CLR_UINT32 &methodIndex)
{
    assmIndex = 0;
    methodIndex = 0;

    if (m_currentThread != nullptr)
    {
        CLR_RT_StackFrame *stack = m_currentThread->CurrentFrame();

        if (stack)
        {
            assmIndex = stack->m_call.Assembly();
            methodIndex = stack->m_call.Method();
        }
    }
}

void CLR_RetrieveCurrentMethod(CLR_UINT32 &assmIndex, CLR_UINT32 &methodIndex)
{
    g_CLR_RT_ExecutionEngine.RetrieveCurrentMethod(assmIndex, methodIndex);
}

void CLR_SoftReboot()
{
    CLR_EE_DBG_SET(RebootPending);
    ::Events_Set(SYSTEM_EVENT_FLAG_DEBUGGER_ACTIVITY);
}

void CLR_DebuggerBreak()
{
    if (g_CLR_RT_ExecutionEngine.m_currentThread != nullptr)
    {
        CLR_RT_HeapBlock *obj = g_CLR_RT_ExecutionEngine.m_currentThread->m_currentException.Dereference();

        ///
        /// Only inject the exception once -- if the dereference is not null then the exception is already set on the
        /// current thread
        ///
        if (obj == nullptr)
        {
            Library_corlib_native_System_Exception::CreateInstance(
                g_CLR_RT_ExecutionEngine.m_currentThread->m_currentException,
                g_CLR_RT_WellKnownTypes.WatchdogException,
                CLR_E_WATCHDOG_TIMEOUT,
                g_CLR_RT_ExecutionEngine.m_currentThread->CurrentFrame());
        }
    }
}

HRESULT CLR_RT_ExecutionEngine::ScheduleThreads(int maxContextSwitch)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

#if defined(NANOCLR_APPDOMAINS)
    CLR_RT_AppDomain *appDomainSav = g_CLR_RT_ExecutionEngine.GetCurrentAppDomain();
#endif

    // We run threads based on the m_executionCounter.
    // The thread with highest m_executionCounter is chosen for execution.
    // The highest value of m_executionCounter of any thread is stored in m_GlobalExecutionCounter
    // We need to check that m_GlobalExecutionCounter does not underflow ( runs below - -2147483647 ) This would be very
    // rare condition, but it may happen. We put threshold at - 0x40000000
    if (m_GlobalExecutionCounter < -EXECUTION_COUNTER_MAXIMUM)
    { // Iterate over threads in all queues and bump the execution counter by MAX_EXECUTION_COUNTER_ADJUSTMENT

        m_GlobalExecutionCounter += EXECUTION_COUNTER_ADJUSTMENT;

        // For each list of threads runs over it and updates execution counter.
        // AdjustExecutionCounter gets const & to list of threads.
        // List of threads is not modified, but m_executionCounter is bumped up in each thread.

        AdjustExecutionCounter(m_threadsReady, EXECUTION_COUNTER_ADJUSTMENT);
        AdjustExecutionCounter(m_threadsWaiting, EXECUTION_COUNTER_ADJUSTMENT);
        AdjustExecutionCounter(m_threadsZombie, EXECUTION_COUNTER_ADJUSTMENT);
    }

    while (maxContextSwitch-- > 0)
    {

#if defined(VIRTUAL_DEVICE)
        if (HAL_Windows_IsShutdownPending())
        {
            NANOCLR_SET_AND_LEAVE(CLR_S_NO_THREADS);
        }
#endif

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
        if (CLR_EE_DBG_IS(Stopped))
        {
            NANOCLR_SET_AND_LEAVE(CLR_S_NO_READY_THREADS);
        }
#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

        CLR_RT_Thread *th = nullptr;

        //  If a static constructor thread exists, we should be running it.
        //  What about func-eval?
        if (m_cctorThread == nullptr)
        {
            // This is normal case execution. Looks for first ready thread.
            th = (CLR_RT_Thread *)m_threadsReady.FirstNode();
        }
        else // If a static constructor thread exists, we should be running it.
        {
            //  This is special case executed during initialization of static constructors.
            if (m_cctorThread->m_status == CLR_RT_Thread::TH_S_Ready &&
                !(m_cctorThread->m_flags & CLR_RT_Thread::TH_F_Suspended))
            {
                th = m_cctorThread;
            }
            else
            {
                // The m_cctorThread is exists, but not ready - means entered blocking call.
                // We do not want to preempt constructor thread, so stay idle.
                NANOCLR_SET_AND_LEAVE(CLR_S_NO_READY_THREADS);
            }
        }

        // If th->Next() is nullptr, then there are no Ready to run threads in the system.
        // In this case we spawn finalizer and make finalizer thread as ready one.
        if (th->Next() == nullptr)
        {
            g_CLR_RT_ExecutionEngine.SpawnFinalizer();

            // Now finalizer thread might be in ready state if there are object that need call to finalizer.
            // th might point to finilizer thread.
            th = (CLR_RT_Thread *)m_threadsReady.FirstNode();

            // Thread create can cause stopping debugging event
#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
            if (CLR_EE_DBG_IS(Stopped))
            {
                NANOCLR_SET_AND_LEAVE(CLR_S_NO_READY_THREADS);
            }
#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
        }

        // If there is ready thread - decrease m_executionCounter for this (th) thread.
        if (th->Next() != nullptr)
        {
            // The value to update m_executionCounter for each run. See comment for GetQuantumDebit for possible values
            int debitForEachRun = th->GetQuantumDebit();

            // If thread is way too much behind on its execution, we cut off extra credit.
            // We guarantee the thread will not be scheduled more than 4 consecutive times.
            th->BringExecCounterToDate(m_GlobalExecutionCounter);

            // Subtract the execution counter by debit value ( for executing thread )
            th->m_executionCounter -= debitForEachRun;

            // Keep the track of lowest execution counter.
            if (th->m_executionCounter < m_GlobalExecutionCounter)
            {
                m_GlobalExecutionCounter = th->m_executionCounter;
            }
        }
        else
        {
            if (m_threadsWaiting.IsEmpty() && m_threadPoolCount == 0)
            {
                NANOCLR_SET_AND_LEAVE(CLR_S_NO_THREADS);
            }

            NANOCLR_SET_AND_LEAVE(CLR_S_NO_READY_THREADS);
        }

        Watchdog_Reset();

        {
            // Runs the tread until expiration of its quantum or until thread is blocked.
            hr = th->Execute();
        }

        if (FAILED(hr))
        {
            switch (hr)
            {
                case CLR_E_RESCHEDULE:
                    break;

                case CLR_E_THREAD_WAITING:
                    th->m_status = CLR_RT_Thread::TH_S_Waiting;
                    break;

                default:
                    th->m_status = CLR_RT_Thread::TH_S_Terminated;
                    break;
            }
        }

        Watchdog_Reset();

        PutInProperList(th);

        (void)ProcessTimer();
    }

    NANOCLR_SET_AND_LEAVE(CLR_S_QUANTUM_EXPIRED);

    NANOCLR_CLEANUP();

#if defined(NANOCLR_APPDOMAINS)

    if (CLR_EE_IS(UnloadingAppDomain))
    {
        if (TryToUnloadAppDomains())
        {
            // If we are successful in unloading an AppDomain, return CLR_S_QUANTUM_EXPIRED
            // to cause ScheduleThreads to be called again.  This allows the somewhat expensive operation
            // of trying to unload an AppDomain once every ScheduleThread call, rather than once every context switch

            hr = CLR_S_QUANTUM_EXPIRED;
        }
    }

    g_CLR_RT_ExecutionEngine.SetCurrentAppDomain(appDomainSav);
#endif

    NANOCLR_CLEANUP_END();
}

CLR_UINT32 CLR_RT_ExecutionEngine::WaitForActivity()
{
    NATIVE_PROFILE_CLR_CORE();

    CLR_INT64 timeoutMin = ProcessTimer();

    if (m_threadsReady.IsEmpty() == false)
        return 0; // Someone woke up...

    if (timeoutMin > 0LL)
    {
        NANOCLR_FOREACH_NODE(CLR_RT_Thread, th, m_threadsWaiting)
        {
            if ((th->m_waitForEvents & Event_IdleCPU) != 0 && th->m_waitForEvents_IdleTimeWorkItem < timeoutMin)
            {
                th->m_waitForEvents_IdleTimeWorkItem = TIMEOUT_ZERO;

                th->Restart(true);

                return SYSTEM_EVENT_FLAG_ALL; // Someone woke up...
            }
        }
        NANOCLR_FOREACH_NODE_END();

        return WaitForActivity(SLEEP_LEVEL__SLEEP, g_CLR_HW_Hardware.m_wakeupEvents, timeoutMin);
    }

    return 0;
}

CLR_UINT32 CLR_RT_ExecutionEngine::WaitForActivity(CLR_UINT32 powerLevel, CLR_UINT32 events, CLR_INT64 timeout_ms)
{
    NATIVE_PROFILE_CLR_CORE();

    return WaitSystemEvents(powerLevel, events, timeout_ms);
}

//--//

void CLR_RT_ExecutionEngine::PutInProperList(CLR_RT_Thread *th)
{
    NATIVE_PROFILE_CLR_CORE();
    switch (th->m_status)
    {
        case CLR_RT_Thread::TH_S_Ready:
            if ((th->m_flags & CLR_RT_Thread::TH_F_Suspended) == 0)
            {
                InsertThreadRoundRobin(m_threadsReady, th);
                break;
            }
            //
            // Fall-through...
            //
        case CLR_RT_Thread::TH_S_Waiting:
            m_threadsWaiting.LinkAtBack(th);
            break;

        case CLR_RT_Thread::TH_S_Terminated:
            th->Passivate();
            break;

        case CLR_RT_Thread::TH_S_Unstarted:
            m_threadsZombie.LinkAtFront(th);
            break;
    }
}

void CLR_RT_ExecutionEngine::AbortAllThreads(CLR_RT_DblLinkedList &threads)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_FOREACH_NODE(CLR_RT_Thread, th, threads)
    {
        if ((th->m_flags & CLR_RT_Thread::TH_F_Aborted) == 0)
        {
            th->Abort();

            NANOCLR_FOREACH_NODE_RESTART(CLR_RT_Thread, th, threads);
        }
    }
    NANOCLR_FOREACH_NODE_END();
}

void CLR_RT_ExecutionEngine::ReleaseAllThreads(CLR_RT_DblLinkedList &threads)
{
    NATIVE_PROFILE_CLR_CORE();
    while (true)
    {
        CLR_RT_Thread *th = (CLR_RT_Thread *)threads.ExtractFirstNode();
        if (!th)
            break;

        th->DestroyInstance();
    }
}

void CLR_RT_ExecutionEngine::InsertThreadRoundRobin(CLR_RT_DblLinkedList &threads, CLR_RT_Thread *thTarget)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_Thread *th;

    thTarget->Unlink();

    if (threads.IsEmpty())
    {
        th = (CLR_RT_Thread *)threads.Tail();
    }
    else
    {
        int priTarget = thTarget->GetExecutionCounter();

        NANOCLR_FOREACH_NODE__NODECL(CLR_RT_Thread, th, threads)
        {
            if (th->GetExecutionCounter() < priTarget)
                break;
        }
        NANOCLR_FOREACH_NODE_END();
    }

    thTarget->m_waitForEvents = 0;
    thTarget->m_waitForEvents_Timeout = TIMEOUT_INFINITE;

    if (thTarget->m_waitForObject != nullptr)
    {
        g_CLR_RT_EventCache.Append_Node(thTarget->m_waitForObject);

        thTarget->m_waitForObject = nullptr;
    }

    threads.InsertBeforeNode(th, thTarget);
}

//--//

HRESULT CLR_RT_ExecutionEngine::NewThread(
    CLR_RT_Thread *&thRes,
    CLR_RT_HeapBlock_Delegate *pDelegate,
    int priority,
    CLR_INT32 id,
    CLR_UINT32 flags)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_CHECK_HRESULT(
        CLR_RT_Thread::CreateInstance(id != -1 ? id : ++m_lastPid, pDelegate, priority, thRes, flags));

    PutInProperList(thRes);

    NANOCLR_CLEANUP();

    if (FAILED(hr))
    {
        if (thRes)
        {
            thRes->DestroyInstance();

            thRes = nullptr;
        }
    }

    NANOCLR_CLEANUP_END();
}

CLR_INT32 CLR_RT_ExecutionEngine::GetNextThreadId()
{
    return ++m_lastPid;
}

//--//

CLR_RT_HeapBlock *CLR_RT_ExecutionEngine::ExtractHeapBlocksForArray(
    CLR_RT_TypeDef_Instance &inst,
    CLR_UINT32 length,
    const CLR_RT_ReflectionDef_Index &reflex,
    CLR_UINT32 extraBytes)
{
    NATIVE_PROFILE_CLR_CORE();
    NanoCLRDataType dt = (NanoCLRDataType)inst.target->dataType;
    const CLR_RT_DataTypeLookup &dtl = c_CLR_RT_DataTypeLookup[dt];

    const CLR_UINT32 maxArraySize = CLR_RT_HeapBlock::HB_MaxSize * (CLR_UINT32)sizeof(CLR_RT_HeapBlock);
    const CLR_UINT32 arrayHeaderSize = (CLR_UINT32)sizeof(CLR_RT_HeapBlock_Array);
    const CLR_UINT32 elementSize = dtl.m_sizeInBytes;

    if (elementSize == 0 || arrayHeaderSize > maxArraySize || extraBytes > maxArraySize - arrayHeaderSize ||
        length > (maxArraySize - arrayHeaderSize - extraBytes) / elementSize)
    {
        return nullptr;
    }

    CLR_UINT32 totLength = arrayHeaderSize + length * elementSize + extraBytes;
    CLR_UINT32 lengthHB = CONVERTFROMSIZETOHEAPBLOCKS(totLength);

    if (lengthHB > CLR_RT_HeapBlock::HB_MaxSize)
    {
        return nullptr;
    }

    CLR_RT_HeapBlock_Array *pArray = (CLR_RT_HeapBlock_Array *)ExtractHeapBlocks(m_heap, DATATYPE_SZARRAY, 0, lengthHB);

    if (pArray)
    {
        pArray->ReflectionData() = reflex;
        pArray->m_numOfElements = length;

        pArray->m_typeOfElement = dt;
        pArray->m_sizeOfElement = dtl.m_sizeInBytes;
        pArray->m_fReference = (dtl.m_flags & CLR_RT_DataTypeLookup::c_Numeric) == 0;
        pArray->m_StoragePointer = 0;

#if defined(NANOCLR_PROFILE_NEW_ALLOCATIONS)
        g_CLR_PRF_Profiler.TrackObjectCreation(pArray);
#endif
    }

    return pArray;
}

CLR_RT_HeapBlock *CLR_RT_ExecutionEngine::ExtractHeapBlocksForClassOrValueTypes(
    CLR_UINT32 dataType,
    CLR_UINT32 flags,
    const CLR_RT_TypeDef_Index &cls,
    CLR_UINT32 length)
{
    NATIVE_PROFILE_CLR_CORE();

    if (length > CLR_RT_HeapBlock::HB_MaxSize)
    {
        return nullptr;
    }

    _ASSERTE(dataType == DATATYPE_CLASS || dataType == DATATYPE_VALUETYPE);

    flags = flags | CLR_RT_HeapBlock::HB_InitializeToZero;
    CLR_RT_HeapBlock *hb = ExtractHeapBlocks(m_heap, dataType, flags, length);

    if (hb)
    {
        hb->SetObjectCls(cls);

#if defined(NANOCLR_PROFILE_NEW_ALLOCATIONS)
        g_CLR_PRF_Profiler.TrackObjectCreation(hb);
#endif
    }

    return hb;
}

CLR_RT_HeapBlock *CLR_RT_ExecutionEngine::ExtractHeapBytesForObjects(
    CLR_UINT32 dataType,
    CLR_UINT32 flags,
    CLR_UINT32 length)
{
    NATIVE_PROFILE_CLR_CORE();
    return ExtractHeapBlocksForObjects(dataType, flags, CONVERTFROMSIZETOHEAPBLOCKS(length));
}

CLR_RT_HeapBlock *CLR_RT_ExecutionEngine::ExtractHeapBlocksForObjects(
    CLR_UINT32 dataType,
    CLR_UINT32 flags,
    CLR_UINT32 length)
{
    NATIVE_PROFILE_CLR_CORE();

    if (length > CLR_RT_HeapBlock::HB_MaxSize)
    {
        return nullptr;
    }

    _ASSERTE(dataType != DATATYPE_CLASS && dataType != DATATYPE_VALUETYPE && dataType != DATATYPE_SZARRAY);

    flags &= ~CLR_RT_HeapBlock::HB_Alive;

    CLR_RT_HeapBlock *hb = ExtractHeapBlocks(m_heap, dataType, flags, length);

#if defined(NANOCLR_PROFILE_NEW_ALLOCATIONS)
    if (hb)
    {
        g_CLR_PRF_Profiler.TrackObjectCreation(hb);
    }
#endif

    return hb;
}

//--//

CLR_RT_HeapBlock_Node *CLR_RT_ExecutionEngine::ExtractHeapBlocksForEvents(
    CLR_UINT32 dataType,
    CLR_UINT32 flags,
    CLR_UINT32 length)
{
    NATIVE_PROFILE_CLR_CORE();

    if (length > CLR_RT_HeapBlock::HB_MaxSize)
    {
        return nullptr;
    }

    flags |= CLR_RT_HeapBlock::HB_Alive | CLR_RT_HeapBlock::HB_Event;

    CLR_RT_HeapBlock_Node *hb = (CLR_RT_HeapBlock_Node *)ExtractHeapBlocks(m_heap, dataType, flags, length);

    if (hb)
    {
        hb->GenericNode_Initialize();

#if defined(NANOCLR_PROFILE_NEW_ALLOCATIONS)
        g_CLR_PRF_Profiler.TrackObjectCreation(hb);
#endif
    }

    return hb;
}

CLR_RT_HeapBlock *CLR_RT_ExecutionEngine::ExtractHeapBlocks(
    CLR_RT_DblLinkedList &heap,
    CLR_UINT32 dataType,
    CLR_UINT32 flags,
    CLR_UINT32 length)
{
    NATIVE_PROFILE_CLR_CORE();
#if !defined(BUILD_RTM)
    if (m_heapState == c_HeapState_UnderGC && ((flags & CLR_RT_HeapBlock::HB_SpecialGCAllocation) == 0))
    {

#if defined(NANOCLR_GC_VERBOSE)
        if (s_CLR_RT_fTrace_Memory >= c_CLR_RT_Trace_Info)
        {
            CLR_Debug::Printf("Internal error: call to memory allocation during garbage collection!!!\r\n");
        }
#endif

        // Getting here during a GC is possible, since the watchdog ISR may now require
        // dynamic memory allocation for logging.  Returning nullptr means the watchdog log will
        // be lost, but without major restructuring there is not much we can do.
        return nullptr;
    }
#endif

#if defined(NANOCLR_FORCE_GC_BEFORE_EVERY_ALLOCATION)
    if (m_heapState != c_HeapState_UnderGC)
    {
        g_CLR_RT_EventCache.EventCache_Cleanup();
        PerformGarbageCollection();
    }
#endif

    for (int phase = 0;; phase++)
    {
        {
            CLR_RT_HeapBlock *hb;

            if (flags & CLR_RT_HeapBlock::HB_Event)
            {
                NANOCLR_FOREACH_NODE_BACKWARD(CLR_RT_HeapCluster, hc, heap)
                {
                    hb = hc->ExtractBlocks(dataType, flags, length);
                    if (hb)
                    {
                        return hb;
                    }
                }
                NANOCLR_FOREACH_NODE_BACKWARD_END();
            }
            else
            {
                if (m_lastHcUsed != nullptr)
                {
                    hb = m_lastHcUsed->ExtractBlocks(dataType, flags, length);
                    if (hb)
                    {
                        return hb;
                    }
                }

                NANOCLR_FOREACH_NODE(CLR_RT_HeapCluster, hc, heap)
                {
                    hb = hc->ExtractBlocks(dataType, flags, length);
                    if (hb)
                    {
#if defined(NANOCLR_GC_VERBOSE)
                        if (s_CLR_RT_fTrace_Memory >= c_CLR_RT_Trace_Info)
                        {
                            if (phase != 0)
                            {
                                CLR_Debug::Printf("\r\n\r\nExtractHeapBlocks succeeded at phase %d\r\n", phase);
                            }
                        }
#endif
                        m_lastHcUsed = hc;
                        return hb;
                    }
                }
                NANOCLR_FOREACH_NODE_END();
            }

            m_lastHcUsed = nullptr;
        }

        if (flags & CLR_RT_HeapBlock::HB_NoGcOnFailedAllocation)
        {
            return nullptr;
        }

        switch (phase)
        {
            // perform garbage collection to try to free up some memory
            case 0:

#if defined(NANOCLR_GC_VERBOSE)
                if (s_CLR_RT_fTrace_Memory >= c_CLR_RT_Trace_Info)
                {
                    CLR_Debug::Printf(
                        "\r\n\r\n    Memory: ExtractHeapBlocks: %d bytes needed.\r\n",
                        length * sizeof(struct CLR_RT_HeapBlock));
                }
#endif

                PerformGarbageCollection();

                break;

            // total failure on reclaiming enough memory
            default:

                if (g_CLR_RT_GarbageCollector.m_freeBytes >= (length * sizeof(struct CLR_RT_HeapBlock)))
                {
                    // A compaction probably would have saved this OOM
                    // Compaction will occur for Bitmaps, Arrays, etc. if this function returns nullptr, so lets not
                    // through an assert here

                    // Throw the OOM, and schedule a compaction at a safe point
                    CLR_EE_SET(Compaction_Pending);

#if defined(NANOCLR_GC_VERBOSE)
                    if (s_CLR_RT_fTrace_Memory >= c_CLR_RT_Trace_Info)
                    {
                        CLR_Debug::Printf(
                            "\r\n\r\nFailed allocation for %d blocks, %d bytes.\r\nThere's enough free memory, heap "
                            "compaction scheduled.\r\n\r\n",
                            length,
                            length * sizeof(struct CLR_RT_HeapBlock));
                    }
#endif
                }
                else
                {

#if defined(NANOCLR_GC_VERBOSE)
                    if (s_CLR_RT_fTrace_Memory >= c_CLR_RT_Trace_Info)
                    {
                        CLR_Debug::Printf(
                            "\r\n\r\nFailed allocation for %d blocks, %d bytes\r\n\r\n",
                            length,
                            length * sizeof(struct CLR_RT_HeapBlock));
                    }
#endif
                }

                return nullptr;
        }
    }
}

CLR_RT_HeapBlock *CLR_RT_ExecutionEngine::AccessStaticField(const CLR_RT_FieldDef_Index &fd)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_FieldDef_Instance inst;

    if (inst.InitializeFromIndex(fd) && inst.target->flags & CLR_RECORD_FIELDDEF::FD_Static)
    {
#if defined(NANOCLR_APPDOMAINS)
        {
            CLR_RT_AppDomainAssembly *appDomainAssembly =
                g_CLR_RT_ExecutionEngine.GetCurrentAppDomain()->FindAppDomainAssembly(inst.m_assm);

            if (appDomainAssembly)
            {
                return &appDomainAssembly->m_pStaticFields[inst.CrossReference().m_offset];
            }
        }
#else
        return &inst.assembly->staticFields[inst.CrossReference().offset];
#endif
    }

    return nullptr;
}

static HRESULT FindRuntimeArgumentTypeSpec(const CLR_RT_SignatureParser &argParser, CLR_RT_TypeSpec_Index &argTypeSpec)
{
    const CLR_RT_GenericInstanceNode *argNodes = (const CLR_RT_GenericInstanceNode *)argParser.Signature;
    int pending = 1;
    int count = 0;

    while (pending > 0 && count < argParser.m_runtimeNodesLeft)
    {
        pending += argNodes[count++].ArgCount - 1;
    }

    CLR_RT_GenericInstance *argInstance =
        pending == 0 ? CLR_RT_TypeSystem::FindOrCreateGenericInstanceByNodes(argNodes, count) : nullptr;

    if (argInstance == nullptr)
    {
        return CLR_E_WRONG_TYPE;
    }

    argTypeSpec = argInstance->m_self;

    return S_OK;
}

// Resolves a VAR to its whole argument in the closed TypeSpec. See CLAUDE.md "Bare T fields and locals".
static HRESULT ResolveGenericTypeParameter(
    const CLR_RT_TypeSpec_Index &genericTypeIndex,
    CLR_INT32 paramPosition,
    const CLR_RT_TypeSpec_Index *contextTypeSpec,
    const CLR_RT_MethodSpec_Index *contextMethodSpec,
    CLR_RT_SignatureParser::Element &arg,
    CLR_RT_TypeSpec_Index &argTypeSpec)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_TypeSpec_Instance typeSpec;
    CLR_RT_MethodSpec_Instance methodSpec;
    CLR_RT_SignatureParser argParser;
    CLR_RT_Assembly *argAssembly;
    CLR_PMETADATA argSignature;
    CLR_PMETADATA argStart;
    bool argIsGenericInst;
    bool argIsRuntime;
    int argNodesLeft;
    bool varResolved = false;
    bool mvarResolved = false;
    int outerLevels = 0;

    argTypeSpec.Clear();

    if (!NANOCLR_INDEX_IS_VALID(genericTypeIndex) || !typeSpec.InitializeFromIndex(genericTypeIndex) ||
        !typeSpec.PositionAtGenericParam(paramPosition, argParser))
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_FAIL);
    }

    argAssembly = typeSpec.assembly;

    // An open owner's argument can be a VAR or MVAR of the caller: each is resolved at most once.
    while (true)
    {
        argSignature = argParser.Signature;
        argStart = argSignature;
        argIsRuntime = argParser.Type == CLR_RT_SignatureParser::c_RuntimeTypeSpec;
        argNodesLeft = argIsRuntime ? argParser.m_runtimeNodesLeft : 0;

        argIsGenericInst = argIsRuntime
                               ? (argNodesLeft > 0 && ((const CLR_RT_GenericInstanceNode *)argSignature)->ArgCount > 0)
                               : CLR_UncompressElementType(argStart) == DATATYPE_GENERICINST;

        NANOCLR_CHECK_HRESULT(argParser.AdvanceParameter(arg));

        arg.Levels += outerLevels;
        outerLevels = arg.Levels;

        if (arg.DataType == DATATYPE_VAR && !varResolved && contextTypeSpec != nullptr &&
            NANOCLR_INDEX_IS_VALID(*contextTypeSpec))
        {
            varResolved = true;

            if (!typeSpec.InitializeFromIndex(*contextTypeSpec) ||
                !typeSpec.PositionAtGenericParam(arg.GenericParamPosition, argParser))
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_FAIL);
            }

            argAssembly = typeSpec.assembly;
            continue;
        }

        if (arg.DataType == DATATYPE_MVAR && !mvarResolved && contextMethodSpec != nullptr &&
            NANOCLR_INDEX_IS_VALID(*contextMethodSpec))
        {
            mvarResolved = true;

            if (!methodSpec.InitializeFromIndex(*contextMethodSpec) ||
                !methodSpec.PositionAtGenericArgument(arg.GenericParamPosition, argParser))
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_FAIL);
            }

            argAssembly = methodSpec.assembly;
            continue;
        }

        break;
    }

    // Fail here so the caller's allowUnresolvedVarFallback path handles it.
    if (arg.DataType == DATATYPE_VAR || arg.DataType == DATATYPE_MVAR)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_FAIL);
    }

    if (argIsGenericInst && arg.Levels == 0 && arg.DataType == DATATYPE_VALUETYPE)
    {
        if (argIsRuntime)
        {
            const CLR_RT_GenericInstanceNode *argNodes = (const CLR_RT_GenericInstanceNode *)argSignature;
            int pending = 1;
            int count = 0;

            while (pending > 0 && count < argNodesLeft)
            {
                pending += argNodes[count++].ArgCount - 1;
            }

            CLR_RT_GenericInstance *argInstance =
                pending == 0 ? CLR_RT_TypeSystem::FindOrCreateGenericInstanceByNodes(argNodes, count) : nullptr;

            if (argInstance == nullptr)
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
            }

            argTypeSpec = argInstance->m_self;
        }
        else if (!argAssembly->FindTypeSpec(argSignature, argTypeSpec))
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
        }
    }

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_ExecutionEngine::InitializeReference(
    CLR_RT_HeapBlock &ref,
    CLR_RT_SignatureParser &parser,
    const CLR_RT_TypeSpec_Instance *genericInstance,
    bool allowUnresolvedVarFallback,
    const CLR_RT_TypeSpec_Index *contextTypeSpec,
    const CLR_RT_MethodSpec_Index *contextMethodSpec)
{
    NATIVE_PROFILE_CLR_CORE();
    //
    // WARNING!!!
    //
    // If you change this method, change "CLR_RT_ExecutionEngine::InitializeLocals" too.
    //

    NANOCLR_HEADER();

    CLR_RT_SignatureParser internalParser{};
    CLR_RT_SignatureParser::Element res;
    NanoCLRDataType dt;
    CLR_RT_TypeDef_Index realTypeDef{};
    CLR_RT_TypeSpec_Instance internalGenericInstance{};

    NANOCLR_CHECK_HRESULT(parser.Advance(res));

    dt = res.DataType;
    realTypeDef.data = res.Class.data;

    if (res.Levels > 0) // Array
    {
        dt = DATATYPE_OBJECT;
    }
    else
    {
    process_datatype:

        if (dt == DATATYPE_VAR)
        {
            if (genericInstance == nullptr || !NANOCLR_INDEX_IS_VALID(*genericInstance))
            {
                if (allowUnresolvedVarFallback)
                {
                    // Unresolvable VAR (open generic, pre-allocation) → null object ref;
                    // subsequent stfld overwrites. See CLAUDE.md "VAR / MVAR resolution".
                    dt = DATATYPE_OBJECT;
                }
                else
                {
                    NANOCLR_SET_AND_LEAVE(CLR_E_FAIL);
                }
            }
            else
            {
                CLR_RT_SignatureParser::Element arg;
                CLR_RT_TypeSpec_Index argTypeSpec;
                HRESULT hrParam = ResolveGenericTypeParameter(
                    *genericInstance,
                    res.GenericParamPosition,
                    contextTypeSpec,
                    contextMethodSpec,
                    arg,
                    argTypeSpec);

                if (FAILED(hrParam))
                {
                    if (allowUnresolvedVarFallback)
                    {
                        dt = DATATYPE_OBJECT;
                    }
                    else
                    {
                        NANOCLR_CHECK_HRESULT(hrParam);
                    }
                }
                else if (arg.Levels > 0)
                {
                    dt = DATATYPE_OBJECT;
                }
                else
                {
                    dt = arg.DataType;
                    realTypeDef = arg.Class;

                    if (NANOCLR_INDEX_IS_VALID(argTypeSpec))
                    {
                        internalGenericInstance.InitializeFromIndex(argTypeSpec);
                    }

                    goto process_datatype;
                }
            }
        }
        else if (dt == DATATYPE_MVAR)
        {
            // MVAR cannot be resolved without method-spec context in InitializeReference.
            // Treat as an object reference (null) so local initialization can proceed.
            dt = DATATYPE_OBJECT;
        }
        else if (dt == DATATYPE_GENERICINST)
        {
            // need to unwind one position in the signature to have the complete one to seach TypeSpecs
            CLR_PMETADATA typeSpecSignature = parser.Signature;
            typeSpecSignature--;

            CLR_RT_TypeSpec_Index genericTSIndex = {};
            if (!parser.Assembly->FindTypeSpec(typeSpecSignature, genericTSIndex))
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
            }

            // copy over to parameter
            internalGenericInstance.InitializeFromIndex(genericTSIndex);

            internalParser.Initialize_TypeSpec(
                parser.Assembly,
                parser.Assembly->GetTypeSpec(internalGenericInstance.TypeSpec()));

            CLR_RT_SignatureParser::Element element;
            NANOCLR_CHECK_HRESULT(internalParser.Advance(element));

            // if this is another generic instance, need to advance to get the type
            if (dt == DATATYPE_GENERICINST)
            {
                NANOCLR_CHECK_HRESULT(internalParser.Advance(element));
            }

            dt = element.DataType;
            realTypeDef.data = element.Class.data;

            goto process_datatype;
        }
        else if (dt == DATATYPE_VALUETYPE)
        {
            CLR_RT_TypeDef_Instance inst{};
            inst.InitializeFromIndex(realTypeDef);

            if ((inst.target->flags & CLR_RECORD_TYPEDEF::TD_Semantics_Mask) == CLR_RECORD_TYPEDEF::TD_Semantics_Enum)
            {
                dt = (NanoCLRDataType)inst.target->dataType;
            }
            else
            {
                // prefer the generic instance contained in the signature
                const CLR_RT_TypeSpec_Instance *instanceToUse = nullptr;

                if (NANOCLR_INDEX_IS_VALID(internalGenericInstance))
                {
                    instanceToUse = &internalGenericInstance;
                }
                else if (inst.target->genericParamCount > 0)
                {
                    instanceToUse = genericInstance;
                }

                NANOCLR_SET_AND_LEAVE(NewObject(ref, inst, instanceToUse));
            }
        }
        else
        {
            if (c_CLR_RT_DataTypeLookup[dt].m_flags & CLR_RT_DataTypeLookup::c_Reference)
            {
                dt = DATATYPE_OBJECT;
            }
        }
    }

    ref.SetDataId(CLR_RT_HEAPBLOCK_RAW_ID(dt, CLR_RT_HeapBlock::HB_Alive, 1));
    ref.ClearData();

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_ExecutionEngine::InitializeReference(
    CLR_RT_HeapBlock &ref,
    const CLR_RECORD_FIELDDEF *target,
    CLR_RT_Assembly *assm,
    const CLR_RT_TypeSpec_Instance *genericInstance,
    bool allowUnresolvedVarFallback,
    const CLR_RT_TypeSpec_Index *contextTypeSpec,
    const CLR_RT_MethodSpec_Index *contextMethodSpec)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_SignatureParser parser{};
    parser.Initialize_FieldDef(assm, target);

    NANOCLR_SET_AND_LEAVE(InitializeReference(
        ref,
        parser,
        genericInstance,
        allowUnresolvedVarFallback,
        contextTypeSpec,
        contextMethodSpec));

    NANOCLR_NOCLEANUP();
}

//--//

// leaves slots that the GC can safely mark
static void NeutralizeLocals(CLR_RT_HeapBlock *locals, CLR_UINT32 count)
{
    for (CLR_UINT32 i = 0; i < count; i++)
    {
        locals[i].SetDataId(CLR_RT_HEAPBLOCK_RAW_ID(DATATYPE_I4, 0, 1));
    }
}

HRESULT CLR_RT_ExecutionEngine::InitializeLocals(
    CLR_RT_HeapBlock *locals,
    const CLR_RT_MethodDef_Instance &methodDefInstance)
{
    NATIVE_PROFILE_CLR_CORE();

    //////////////////////////////////////////////////////////////////////
    //                                                                  //
    //                       ***** WARNING *****                        //
    //                                                                  //
    // Changes here must be ported to "CLR_RT_SignatureParser::Advance" //
    //////////////////////////////////////////////////////////////////////

    NANOCLR_HEADER();

    CLR_RT_Assembly *assembly = methodDefInstance.assembly;
    const CLR_RECORD_METHODDEF *methodDef = methodDefInstance.target;
    CLR_PMETADATA sig = assembly->GetSignature(methodDef->locals);
    CLR_UINT32 count = methodDef->localsCount;
    bool fZeroed = false;

    while (count)
    {
        NanoCLRDataType dt = DATATYPE_VOID;
        CLR_RT_TypeDef_Index cls;
        CLR_UINT32 levels = 0;
        NanoCLRDataType dtModifier = DATATYPE_VOID;

        // per local: a stale TypeSpec here would stamp the next local as a generic instance
        CLR_RT_TypeSpec_Instance genericInstance = {};

        while (true)
        {
            dt = CLR_UncompressElementType(sig);
            switch (dt)
            {
                case DATATYPE_TYPE_PINNED:
                    dtModifier = DATATYPE_TYPE_PINNED;
                    break;

                // Array declared on stack        .locals init [0] int16[] foo,
                case DATATYPE_SZARRAY:
                // Reference declared on stack - .locals init [1] int16& pinned pShort,
                case DATATYPE_BYREF:
                    levels++;
                    break;

                case DATATYPE_CLASS:
                case DATATYPE_VALUETYPE:
                {
                    CLR_UINT32 tk = CLR_TkFromStream(sig);
                    CLR_UINT32 index = CLR_DataFromTk(tk);

                    switch (CLR_TypeFromTk(tk))
                    {
                        case TBL_TypeRef:
                            cls = assembly->crossReferenceTypeRef[index].target;
                            break;

                        case TBL_TypeDef:
                            cls.Set(assembly->assemblyIndex, index);
                            break;

                        default:
                            NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
                    }

                    goto done;
                }

                case DATATYPE_GENERICINST:
                {
                    // need to unwind one position in the signature to have the complete one to seach TypeSpecs
                    CLR_PMETADATA typeSpecSignature = sig;
                    typeSpecSignature--;

                    CLR_RT_SignatureParser varParser;
                    varParser.Initialize_LocalVar(assembly, typeSpecSignature);

                    CLR_RT_SignatureParser::Element varElement;
                    NANOCLR_CHECK_HRESULT(varParser.Advance(varElement));

                    if (varElement.DataType != DATATYPE_GENERICINST)
                    {
                        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
                    }

                    NANOCLR_CHECK_HRESULT(varParser.Advance(varElement));

                    cls = varElement.Class;
                    dt = varElement.DataType;

                    // only a struct value needs the closed type, every other local starts as null
                    if (dt == DATATYPE_VALUETYPE && levels == 0)
                    {
                        CLR_RT_TypeSpec_Index genericTSIndex = {};
                        bool foundGenericTypeSpec = false;

                        CLR_RT_TypeSpec_Instance localRow;

                        if (assembly->FindTypeSpec(typeSpecSignature, genericTSIndex) &&
                            localRow.InitializeFromIndex(genericTSIndex))
                        {
                            const CLR_RT_TypeSpec_Index *ownerContext = nullptr;

                            if (methodDefInstance.genericType &&
                                NANOCLR_INDEX_IS_VALID(*methodDefInstance.genericType) &&
                                methodDefInstance.genericType->data != CLR_EmptyToken)
                            {
                                ownerContext = methodDefInstance.genericType;
                            }

                            if (ownerContext == nullptr && (!NANOCLR_INDEX_IS_VALID(methodDefInstance.methodSpec) ||
                                                            localRow.IsClosedGenericType()))
                            {
                                genericInstance = localRow;
                                foundGenericTypeSpec = true;
                            }
                            else
                            {
                                CLR_RT_TypeSpec_Instance ownerInstance;
                                bool reuseOwner = false;

                                if (ownerContext != nullptr &&
                                    (localRow.target->flags & CLR_RECORD_TYPESPEC::TS_OverOwnParameters) != 0 &&
                                    ownerInstance.InitializeFromIndex(*ownerContext))
                                {
                                    CLR_RT_SignatureParser ownerClassParser;
                                    CLR_RT_SignatureParser localClassParser;
                                    CLR_RT_SignatureParser::Element ownerClass;
                                    CLR_RT_SignatureParser::Element localClass;

                                    ownerClassParser.Initialize_TypeSpec(ownerInstance);
                                    localClassParser.Initialize_LocalVar(assembly, typeSpecSignature);

                                    reuseOwner = SUCCEEDED(ownerClassParser.Advance(ownerClass)) &&
                                                 SUCCEEDED(ownerClassParser.Advance(ownerClass)) &&
                                                 SUCCEEDED(localClassParser.Advance(localClass)) &&
                                                 SUCCEEDED(localClassParser.Advance(localClass)) &&
                                                 ownerClass.Class.data == localClass.Class.data;
                                }

                                if (reuseOwner)
                                {
                                    genericInstance.InitializeFromIndex(*ownerContext);
                                    foundGenericTypeSpec = true;
                                }
                                else
                                {
                                    HRESULT closeResult = S_OK;

                                    CLR_RT_GenericInstance *closed = CLR_RT_TypeSystem::FindOrCreateGenericInstance(
                                        localRow,
                                        ownerContext,
                                        &methodDefInstance,
                                        &closeResult,
                                        !NANOCLR_INDEX_IS_VALID(methodDefInstance.methodSpec)
                                            ? &methodDefInstance.arrayElementType
                                            : nullptr);

                                    if (closed != nullptr)
                                    {
                                        genericInstance.InitializeFromIndex(closed->m_self);
                                        foundGenericTypeSpec = true;
                                    }
                                    else if (closeResult == CLR_E_OUT_OF_MEMORY)
                                    {
                                        NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_MEMORY);
                                    }
                                }
                            }
                        }

                        if (!foundGenericTypeSpec)
                        {
                            NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
                        }
                    }

                    // done, now consume the remaining of the local var signature
                    // Drain via Available() — handles nested GENERICINSTs that a fixed
                    // GenParamCount loop would mis-count. See CLAUDE.md "Signature parsing".
                    while (varParser.Available() > 0)
                    {
                        NANOCLR_CHECK_HRESULT(varParser.Advance(varElement));
                    }

                    // advance locals signature
                    while (sig < varParser.Signature)
                    {
                        sig++;
                    }

                    goto done;
                }

                case DATATYPE_VAR:
                {
                    // type-level generic parameter in a locals signature (e.g. 'T' inside a generic type)
                    CLR_INT8 genericParamPosition = *sig++;

                    // A propagated runtime element type can also bind the first type generic parameter
                    // on helper objects whose closed generic context is inferred at runtime.
                    if (methodDefInstance.UsesArrayElementType(DATATYPE_VAR, genericParamPosition))
                    {
                        CLR_RT_TypeDef_Instance td;
                        if (!td.InitializeFromIndex(methodDefInstance.arrayElementType))
                        {
                            NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
                        }

                        cls = methodDefInstance.arrayElementType;
                        dt = (NanoCLRDataType)td.target->dataType;
                    }
                    // Resolve type-level generic parameter (VAR) using the method's enclosing type context
                    else if (
                        methodDefInstance.genericType && NANOCLR_INDEX_IS_VALID(*methodDefInstance.genericType) &&
                        methodDefInstance.genericType->data != CLR_EmptyToken)
                    {
                        CLR_RT_SignatureParser::Element arg;
                        CLR_RT_TypeSpec_Index argTypeSpec;

                        NANOCLR_CHECK_HRESULT(ResolveGenericTypeParameter(
                            *methodDefInstance.genericType,
                            genericParamPosition,
                            nullptr,
                            &methodDefInstance.methodSpec,
                            arg,
                            argTypeSpec));

                        cls = arg.Class;
                        dt = arg.DataType;
                        levels += arg.Levels;

                        if (NANOCLR_INDEX_IS_VALID(argTypeSpec))
                        {
                            genericInstance.InitializeFromIndex(argTypeSpec);
                        }
                    }
                    else
                    {
                        NANOCLR_SET_AND_LEAVE(CLR_E_FAIL);
                    }

                    goto done;
                }
                case DATATYPE_MVAR:
                {
                    // See CLAUDE.md "VAR / MVAR resolution".
                    CLR_UINT8 genericParamPosition = *sig++;

                    if (methodDefInstance.UsesArrayElementType(DATATYPE_MVAR, genericParamPosition))
                    {
                        CLR_RT_TypeDef_Instance td;
                        if (!td.InitializeFromIndex(methodDefInstance.arrayElementType))
                        {
                            NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
                        }

                        cls = methodDefInstance.arrayElementType;
                        dt = (NanoCLRDataType)td.target->dataType;
                    }
                    else if (NANOCLR_INDEX_IS_VALID(methodDefInstance.methodSpec))
                    {
                        CLR_RT_MethodSpec_Instance methodSpec;
                        CLR_RT_SignatureParser::Element element;
                        CLR_RT_SignatureParser argParser;

                        if (!methodSpec.InitializeFromIndex(methodDefInstance.methodSpec) ||
                            !methodSpec.PositionAtGenericArgument(genericParamPosition, argParser))
                        {
                            NANOCLR_SET_AND_LEAVE(CLR_E_FAIL);
                        }

                        CLR_PMETADATA argSignature = argParser.Signature;
                        CLR_PMETADATA argStart = argSignature;
                        bool argIsRuntime = argParser.Type == CLR_RT_SignatureParser::c_RuntimeTypeSpec;
                        CLR_RT_SignatureParser argBefore = argParser;
                        bool argIsGenericInst = argIsRuntime
                                                    ? (argParser.m_runtimeNodesLeft > 0 &&
                                                       ((const CLR_RT_GenericInstanceNode *)argSignature)->ArgCount > 0)
                                                    : CLR_UncompressElementType(argStart) == DATATYPE_GENERICINST;

                        NANOCLR_CHECK_HRESULT(argParser.AdvanceParameter(element));

                        cls = element.Class;
                        dt = element.DataType;
                        levels += element.Levels;

                        if (argIsGenericInst && dt == DATATYPE_VALUETYPE)
                        {
                            CLR_RT_TypeSpec_Index argTypeSpec;

                            if (argIsRuntime)
                            {
                                NANOCLR_CHECK_HRESULT(FindRuntimeArgumentTypeSpec(argBefore, argTypeSpec));
                            }
                            else if (!methodSpec.assembly->FindTypeSpec(argSignature, argTypeSpec))
                            {
                                NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
                            }

                            genericInstance.InitializeFromIndex(argTypeSpec);
                        }
                    }
                    else
                    {
                        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
                    }

                    goto done;
                }

                default:
                {
                    const CLR_RT_TypeDef_Index *cls2 = c_CLR_RT_DataTypeLookup[dt].m_cls;

                    if (cls2 == nullptr)
                    {
                        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
                    }

                    cls = *cls2;

                    goto done;
                }
            }
        }

    done:
        if (levels > 0) // Array or reference
        {
            locals->SetObjectReference(nullptr);

            // If local variable has DATATYPE_TYPE_PINNED, we mark heap block as
            if (dtModifier == DATATYPE_TYPE_PINNED)
            {
                locals->Pin();
            }
        }
        else
        {
            if (dt == DATATYPE_VALUETYPE)
            {
                CLR_RT_TypeDef_Instance inst{};
                inst.InitializeFromIndex(cls);

                if (inst.target->dataType != DATATYPE_VALUETYPE)
                {
                    locals->SetDataId(CLR_RT_HEAPBLOCK_RAW_ID(inst.target->dataType, CLR_RT_HeapBlock::HB_Alive, 1));
                    locals->ClearData();
                }
                else
                {
                    //
                    // Before we allocate anything, we need to make sure the rest of the local variables are in a
                    // consistent state.
                    //
                    if (fZeroed == false)
                    {
                        fZeroed = true;

                        NeutralizeLocals(locals, count);
                    }

                    NANOCLR_CHECK_HRESULT(NewObject(*locals, inst, &genericInstance));
                }
            }
            else
            {
                if (c_CLR_RT_DataTypeLookup[dt].m_flags & CLR_RT_DataTypeLookup::c_Reference)
                {
                    dt = DATATYPE_OBJECT;
                }

                locals->SetDataId(CLR_RT_HEAPBLOCK_RAW_ID(dt, CLR_RT_HeapBlock::HB_Alive, 1));
                locals->ClearData();
            }
        }

        locals++;
        count--;
    }

    NANOCLR_CLEANUP();

    if (FAILED(hr))
    {
        // the frame stays linked, and the GC marks all of its locals
        NeutralizeLocals(locals, count);
    }

    NANOCLR_CLEANUP_END();
}

//--//

HRESULT CLR_RT_ExecutionEngine::NewObjectFromIndex(
    CLR_RT_HeapBlock &reference,
    const CLR_RT_TypeDef_Index &cls,
    const CLR_RT_TypeSpec_Instance *genericInstance)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_TypeDef_Instance inst{};

    if (inst.InitializeFromIndex(cls) == false)
        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);

    NANOCLR_SET_AND_LEAVE(NewObject(reference, inst, genericInstance));

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_ExecutionEngine::NewObject(
    CLR_RT_HeapBlock &reference,
    const CLR_RT_TypeDef_Instance &inst,
    const CLR_RT_TypeSpec_Instance *genericInstance)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    reference.SetObjectReference(nullptr);

    NanoCLRDataType dt = (NanoCLRDataType)inst.target->dataType;

    //
    // You cannot create an array this way.
    //
    if (inst.data == g_CLR_RT_WellKnownTypes.Array.data)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
    }

    if ((c_CLR_RT_DataTypeLookup[dt].m_flags & CLR_RT_DataTypeLookup::c_Reference) == 0)
    {
        reference.SetDataId(CLR_RT_HEAPBLOCK_RAW_ID(dt, 0, 1));
    }
    else
    {
        switch (dt)
        {
            case DATATYPE_STRING:
                //
                // Special case for strings.
                //
                break;

            case DATATYPE_WEAKCLASS:
            {
                CLR_RT_HeapBlock_WeakReference *weakref;

                // this used to be a call to CLR_RT_HeapBlock_WeakReference::CreateInstance
                weakref = (CLR_RT_HeapBlock_WeakReference *)g_CLR_RT_ExecutionEngine.ExtractHeapBytesForObjects(
                    DATATYPE_WEAKCLASS,
                    CLR_RT_HeapBlock::HB_InitializeToZero,
                    sizeof(*weakref));
                CHECK_ALLOCATION(weakref);

                reference.SetObjectReference(weakref);
            }
            break;

            case DATATYPE_CLASS:
            case DATATYPE_VALUETYPE:
            {
                int clsFields = inst.target->instanceFieldsCount;
                int totFields = inst.CrossReference().totalFields + CLR_RT_HeapBlock::HB_Object_Fields_Offset;

                CLR_UINT32 flags = 0;

                if (genericInstance != nullptr && NANOCLR_INDEX_IS_VALID(*genericInstance))
                {
                    flags |= CLR_RT_HeapBlock::HB_GenericInstance;
                }

                CLR_RT_HeapBlock *obj = ExtractHeapBlocksForClassOrValueTypes(dt, flags, inst, totFields);
                CHECK_ALLOCATION(obj);

                reference.SetObjectReference(obj);

                {
                    const CLR_RECORD_FIELDDEF *target = nullptr;
                    CLR_RT_Assembly *assm = nullptr;
                    CLR_RT_TypeDef_Instance instSub = inst;
                    const CLR_RT_TypeSpec_Instance *levelInstance = genericInstance;
                    CLR_RT_TypeSpec_Instance baseInstance{};
                    CLR_RT_TypeSpec_Index levelContext;

                    levelContext.Clear();

                    if (genericInstance != nullptr && NANOCLR_INDEX_IS_VALID(*genericInstance))
                    {
                        levelContext.data = genericInstance->data;
                    }

                    NANOCLR_CHECK_HRESULT(obj->SetObjectCls(inst));

                    if (genericInstance != nullptr && NANOCLR_INDEX_IS_VALID(*genericInstance))
                    {
                        // If we have a generic instance, we need to set the corresponding TypeSpec
                        obj->SetGenericInstanceType(*genericInstance);
                    }

                    //
                    // Initialize field types, from last to first.
                    //
                    // We do the decrement BEFORE the comparison because we want to stop short of the first field,
                    // the object descriptor (already initialized).
                    //

                    obj += totFields;
                    while (--totFields > 0)
                    {
                        while (clsFields == 0)
                        {
                            CLR_RT_TypeSpec_Index base;
                            HRESULT hrBase;

                            base.Clear();

                            NANOCLR_CHECK_HRESULT(
                                hrBase = CLR_RT_TypeSystem::GetClosedGenericBase(instSub, &levelContext, base));

                            if (instSub.SwitchToParent() == false)
                            {
                                NANOCLR_SET_AND_LEAVE(CLR_E_FAIL);
                            }

                            levelContext = base;
                            levelInstance = nullptr;

                            if (hrBase == S_OK)
                            {
                                if (!baseInstance.InitializeFromIndex(base))
                                {
                                    NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
                                }

                                levelInstance = &baseInstance;
                            }

                            clsFields = instSub.target->instanceFieldsCount;
                            target = nullptr;
                        }

                        if (target == nullptr)
                        {
                            assm = instSub.assembly;
                            target = assm->GetFieldDef(instSub.target->firstInstanceField + clsFields);
                        }

                        obj--;
                        target--;
                        clsFields--;

#if defined(NANOCLR_INSTANCE_NAMES)
                        const char *typeName = assm->GetString(target->type);
                        const char *fieldName = assm->GetString(target->name);
#endif

                        NANOCLR_CHECK_HRESULT(InitializeReference(*obj, target, assm, levelInstance, true));
                    }
                }

                if (inst.HasFinalizer())
                {
                    NANOCLR_CHECK_HRESULT(CLR_RT_HeapBlock_Finalizer::CreateInstance(reference.Dereference(), inst));
                }
            }
            break;

            default:
                NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
        }
    }

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_ExecutionEngine::NewObject(CLR_RT_HeapBlock &reference, CLR_UINT32 tk, CLR_RT_Assembly *assm)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_TypeDef_Instance res{};

    if (res.ResolveToken(tk, assm) == false)
        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);

    NANOCLR_CHECK_HRESULT(NewObjectFromIndex(reference, res));

    NANOCLR_NOCLEANUP();
}

//--//

HRESULT CLR_RT_ExecutionEngine::CloneObject(CLR_RT_HeapBlock &reference, const CLR_RT_HeapBlock &source)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    const CLR_RT_HeapBlock *obj = &source;
    NanoCLRDataType dt;

    while (true)
    {
        dt = (NanoCLRDataType)obj->DataType();

        if (dt == DATATYPE_BYREF || dt == DATATYPE_OBJECT)
        {
            obj = obj->Dereference();
            FAULT_ON_NULL(obj);
        }
        else
        {
            break;
        }
    }

    switch (dt)
    {

        case DATATYPE_VALUETYPE:
        case DATATYPE_CLASS:
        {
            //
            // Save the pointer to the object to clone, in case 'reference' and 'source' point to the same block.
            //
            CLR_RT_HeapBlock safeSource;
            CLR_RT_TypeSpec_Instance genericInstance = {};

            safeSource.SetObjectReference(obj);
            CLR_RT_ProtectFromGC gc(safeSource);

            if (obj->IsAGenericInstance())
            {
                // instanciate the generic type
                genericInstance.InitializeFromIndex(obj->ObjectGenericType());
            }

            NANOCLR_CHECK_HRESULT(NewObjectFromIndex(reference, obj->ObjectCls(), &genericInstance));
            NANOCLR_CHECK_HRESULT(CopyValueType(reference.Dereference(), obj));
        }
        break;

        default:
            if ((c_CLR_RT_DataTypeLookup[dt].m_flags & CLR_RT_DataTypeLookup::c_OptimizedValueType) == 0)
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
            }

            //
            // Non-reference type, straight copy.
            //
            reference.Assign(source);
            break;
    }

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_ExecutionEngine::CopyValueType(CLR_RT_HeapBlock *destination, const CLR_RT_HeapBlock *source)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    if (destination != source)
    {
        const CLR_RT_TypeDef_Index &cls = source->ObjectCls();
        if (cls.data == destination->ObjectCls().data)
        {
            CLR_RT_TypeDef_Instance inst{};
            inst.InitializeFromIndex(cls);
            CLR_UINT32 totFields = inst.CrossReference().totalFields;

            if (source->IsBoxed())
                destination->Box();

            while (true)
            {
                if (totFields-- == 0)
                    break;

                //
                // We increment the two pointers to skip the header of the objects.
                //
                source++;
                destination++;

                NANOCLR_CHECK_HRESULT(destination->Reassign(*source));
            }

            NANOCLR_SET_AND_LEAVE(S_OK);
        }

        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
    }

    NANOCLR_NOCLEANUP();
}

//--//

HRESULT CLR_RT_ExecutionEngine::NewArrayList(CLR_RT_HeapBlock &ref, int size, CLR_RT_HeapBlock_Array *&array)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    const int minCapacity = CLR_RT_ArrayListHelper::c_defaultCapacity;
    int count = size;
    int capacity = size < minCapacity ? minCapacity : size;

    NANOCLR_CHECK_HRESULT(NewObjectFromIndex(ref, g_CLR_RT_WellKnownTypes.ArrayList));

    NANOCLR_CHECK_HRESULT(CLR_RT_ArrayListHelper::PrepareArrayList(ref, count, capacity));
    NANOCLR_CHECK_HRESULT(CLR_RT_ArrayListHelper::ExtractArrayFromArrayList(ref, array, count, capacity));

    NANOCLR_NOCLEANUP();
}

//--//

HRESULT CLR_RT_ExecutionEngine::FindFieldDef(
    CLR_RT_TypeDef_Instance &inst,
    const char *szText,
    CLR_RT_FieldDef_Index &res)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_TypeDef_Instance local = inst;

    do
    {
        if (local.assembly->FindFieldDef(local.target, szText, nullptr, 0, res))
            NANOCLR_SET_AND_LEAVE(S_OK);
    } while (local.SwitchToParent());

    NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_ExecutionEngine::FindFieldDef(
    CLR_RT_HeapBlock &reference,
    const char *szText,
    CLR_RT_FieldDef_Index &res)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock *obj;
    CLR_RT_TypeDef_Instance inst{};

    if (reference.DataType() != DATATYPE_OBJECT)
        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);

    obj = reference.Dereference();
    FAULT_ON_NULL(obj);

    if (inst.InitializeFromIndex(obj->ObjectCls()) == false)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
    }

    NANOCLR_SET_AND_LEAVE(FindFieldDef(inst, szText, res));

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_ExecutionEngine::FindField(CLR_RT_HeapBlock &reference, const char *szText, CLR_RT_HeapBlock *&field)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_FieldDef_Instance inst;
    CLR_RT_FieldDef_Index index;
    CLR_RT_HeapBlock *res;

    field = nullptr;

    NANOCLR_CHECK_HRESULT(FindFieldDef(reference, szText, index));

    inst.InitializeFromIndex(index);

    if (inst.target->flags & CLR_RECORD_FIELDDEF::FD_Static)
    {
        res = CLR_RT_ExecutionEngine::AccessStaticField(index);

        if (res == nullptr)
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
        }
    }
    else
    {
        res = reference.Dereference();
        FAULT_ON_NULL(res);

        res += inst.CrossReference().offset;
    }

    field = res;

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_ExecutionEngine::SetField(CLR_RT_HeapBlock &reference, const char *szText, CLR_RT_HeapBlock &value)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock *field;

    NANOCLR_CHECK_HRESULT(FindField(reference, szText, field));

    field->Assign(value);

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_ExecutionEngine::GetField(CLR_RT_HeapBlock &reference, const char *szText, CLR_RT_HeapBlock &value)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock *field;

    NANOCLR_CHECK_HRESULT(FindField(reference, szText, field));

    value.Assign(*field);

    NANOCLR_NOCLEANUP();
}

//--//

CLR_RT_HeapBlock_Lock *CLR_RT_ExecutionEngine::FindLockObject(CLR_RT_DblLinkedList &threads, CLR_RT_HeapBlock &object)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_FOREACH_NODE(CLR_RT_Thread, th, threads)
    {
        NANOCLR_FOREACH_NODE(CLR_RT_HeapBlock_Lock, lock, th->m_locks)
        {
            CLR_RT_HeapBlock &res = lock->m_resource;

#if defined(NANOCLR_APPDOMAINS)
            if (lock->m_appDomain != GetCurrentAppDomain())
                continue;
#endif

            if (CLR_RT_HeapBlock::ObjectsEqual(res, object, true))
            {
                return lock;
            }
        }
        NANOCLR_FOREACH_NODE_END();
    }
    NANOCLR_FOREACH_NODE_END();

    return nullptr;
}

CLR_RT_HeapBlock_Lock *CLR_RT_ExecutionEngine::FindLockObject(CLR_RT_HeapBlock &object)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock_Lock *lock;

    if (object.DataType() == DATATYPE_OBJECT)
    {
        CLR_RT_HeapBlock *ptr = object.Dereference();

        // for these the header slot is authoritative: nullptr means "not locked". Everything else
        // (strings, arrays, generic instances) falls through to the thread list search below.
        // See CLAUDE.md "Object header aliasing"
        if (ptr && ptr->HasObjectLockSlot())
        {
            return ptr->ObjectLock();
        }
    }

    lock = FindLockObject(m_threadsReady, object);
    if (lock)
        return lock;
    lock = FindLockObject(m_threadsWaiting, object);
    return lock;
}

//--//

void CLR_RT_ExecutionEngine::DeleteLockRequests(CLR_RT_Thread *thTarget, CLR_RT_SubThread *sthTarget)
{
    NATIVE_PROFILE_CLR_CORE();
    if ((thTarget && thTarget->m_lockRequestsCount) || (sthTarget && sthTarget->m_lockRequestsCount))
    {
        DeleteLockRequests(thTarget, sthTarget, m_threadsReady);
        DeleteLockRequests(thTarget, sthTarget, m_threadsWaiting);
    }
}

void CLR_RT_ExecutionEngine::DeleteLockRequests(
    CLR_RT_Thread *thTarget,
    CLR_RT_SubThread *sthTarget,
    CLR_RT_DblLinkedList &threads)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_FOREACH_NODE(CLR_RT_Thread, th, threads)
    {
        NANOCLR_FOREACH_NODE(CLR_RT_HeapBlock_Lock, lock, th->m_locks)
        {
            NANOCLR_FOREACH_NODE(CLR_RT_HeapBlock_LockRequest, req, lock->m_requests)
            {
                CLR_RT_SubThread *sth = req->m_subthreadWaiting;

                if (sth == sthTarget || sth->m_owningThread == thTarget)
                {
                    g_CLR_RT_EventCache.Append_Node(req);

                    if (sth->ChangeLockRequestCount(-1))
                        return;
                }
            }
            NANOCLR_FOREACH_NODE_END();
        }
        NANOCLR_FOREACH_NODE_END();
    }
    NANOCLR_FOREACH_NODE_END();
}

//--//

void CLR_RT_ExecutionEngine::ProcessHardware()
{
    NATIVE_PROFILE_CLR_CORE();
    Watchdog_Reset();
    RtosYield();

    g_CLR_HW_Hardware.ProcessActivity();
}

CLR_INT64 CLR_RT_ExecutionEngine::ProcessTimer()
{
    NATIVE_PROFILE_CLR_CORE();

    CLR_INT64 timeoutMin;

    ProcessHardware();

    timeoutMin = m_maximumTimeToActive; // max sleep.

    ////////////////////////////////////////////////
    // WARNING
    //
    // The check on the 'Stopped' condition, and the 'else'
    // condition below cause a race condition when the application is running under debugger
    // and there are no ready threads in the app.  teh desktop side debugger in facts is prodigal
    // of Stopped commands and so is the runtime itself.  Since the commands come asynchronously
    // though and there is no co-ordination it is possible that
    // a) a 'Stopped' condition reset get lost or
    // b) waiting threads whose timers are expired are never moved to the ready queue
    //

    if (CLR_EE_DBG_IS(Stopped) && m_threadsWaiting.IsEmpty())
    {
        // Don't process events while the debugger is stopped and no thread was waiting.
        // if some thread was waiting we might need to transfer it to the ready queue
    }
    else
    {
        if (m_timerCache && m_timerCacheNextTimeout > HAL_Time_CurrentTime())
        {
            timeoutMin = m_timerCacheNextTimeout - HAL_Time_CurrentTime();
        }
        // else
        {
            CheckTimers(timeoutMin);

            if (m_threadPoolCount > 0 && !IsThreadPoolBusy())
            {
                SpawnThreadPoolWork();
            }

            CheckThreads(timeoutMin, m_threadsReady);
            CheckThreads(timeoutMin, m_threadsWaiting);

            m_timerCacheNextTimeout = timeoutMin + HAL_Time_CurrentTime();
            m_timerCache = (m_timerCacheNextTimeout > HAL_Time_CurrentTime());
        }
    }

    // if the system timer is not set as one of the wakeup events then just return the max time to active
    if (0 == (g_CLR_HW_Hardware.m_wakeupEvents & SYSTEM_EVENT_FLAG_SYSTEM_TIMER))
    {
        timeoutMin = m_maximumTimeToActive;
    }

    return timeoutMin;
}

void CLR_RT_ExecutionEngine::ProcessTimeEvent(CLR_UINT32 event)
{
    NATIVE_PROFILE_CLR_CORE();
    SYSTEMTIME systemTime;

    HAL_Time_ToSystemTime(HAL_Time_CurrentTime(), &systemTime);

    NANOCLR_FOREACH_NODE(CLR_RT_HeapBlock_Timer, timer, m_timers)
    {
        if (timer->m_flags & CLR_RT_HeapBlock_Timer::c_EnabledTimer)
        {
            CLR_UINT32 val = timer->m_flags & CLR_RT_HeapBlock_Timer::c_AnyChange;

            if (val)
            {
                timer->AdjustNextFixedExpire(systemTime, true);

                if (val == event && (timer->m_flags & CLR_RT_HeapBlock_Timer::c_Recurring) == 0)
                {
                    timer->Trigger();
                }
            }
        }
    }
    NANOCLR_FOREACH_NODE_END();

    SpawnTimer();
}

void CLR_RT_ExecutionEngine::InvalidateTimerCache()
{
    NATIVE_PROFILE_CLR_CORE();
    g_CLR_RT_ExecutionEngine.m_timerCache = false;
}

//--//--//

bool CLR_RT_ExecutionEngine::IsTimeExpired(const CLR_INT64 &timeExpire, CLR_INT64 &timeoutMin)
{
    NATIVE_PROFILE_CLR_CORE();

    if (timeExpire <= (CLR_INT64)HAL_Time_CurrentTime())
        return true;

    CLR_INT64 diff = timeExpire - HAL_Time_CurrentTime();

    if (diff < timeoutMin)
    {
        timeoutMin = diff;
    }

    return false;
}

bool CLR_RT_ExecutionEngine::IsThereEnoughIdleTime(CLR_UINT32 expectedMsec)
{
    NATIVE_PROFILE_CLR_CORE();
    if (::Events_MaskedRead(g_CLR_HW_Hardware.m_wakeupEvents))
        return false;

    CLR_INT64 now = HAL_Time_CurrentTime();

    if (now + expectedMsec * TIME_CONVERSION__TO_MILLISECONDS >= m_currentNextActivityTime)
        return false;

    return true;
}

//--//

void CLR_RT_ExecutionEngine::CheckTimers(CLR_INT64 &timeoutMin)
{
    NATIVE_PROFILE_CLR_CORE();
    bool fAnyTimersExpired = false;

    NANOCLR_FOREACH_NODE(CLR_RT_HeapBlock_Timer, timer, m_timers)
    {
        if (timer->m_flags & CLR_RT_HeapBlock_Timer::c_EnabledTimer)
        {
            CLR_INT64 expire = timer->m_timeExpire;
            if (IsTimeExpired(expire, timeoutMin))
            {

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
                if (CLR_EE_DBG_IS_NOT(PauseTimers))
#endif
                {
                    timer->Trigger();
                    fAnyTimersExpired = true;
                }
            }
        }
    }
    NANOCLR_FOREACH_NODE_END();

    if (fAnyTimersExpired)
    {
        SpawnTimer();
    }
}

void CLR_RT_ExecutionEngine::CheckThreads(CLR_INT64 &timeoutMin, CLR_RT_DblLinkedList &threads)
{
    NATIVE_PROFILE_CLR_CORE();

    NANOCLR_FOREACH_NODE(CLR_RT_Thread, th, threads)
    {
        CLR_INT64 expire;

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
        if (th->m_flags & CLR_RT_Thread::TH_F_Suspended)
        {
            continue;
        }
#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

        //
        // Check events.
        //
        expire = th->m_waitForEvents_Timeout;
        if (IsTimeExpired(expire, timeoutMin))
        {
            th->m_waitForEvents_Timeout = TIMEOUT_INFINITE;

            th->Restart(false);
        }

        //
        // Check wait for object.
        //

        {
            CLR_RT_HeapBlock_WaitForObject *wait = th->m_waitForObject;

            if (wait)
            {
                if (IsTimeExpired(wait->m_timeExpire, timeoutMin))
                {
                    th->m_waitForObject_Result = CLR_RT_Thread::TH_WAIT_RESULT_TIMEOUT;

                    th->Restart(true);
                }
            }
        }

        //
        // Check lock requests.
        //
        NANOCLR_FOREACH_NODE(CLR_RT_HeapBlock_Lock, lock, th->m_locks)
        {
            NANOCLR_FOREACH_NODE(CLR_RT_HeapBlock_LockRequest, req, lock->m_requests)
            {
                if (IsTimeExpired(req->m_timeExpire, timeoutMin))
                {
                    CLR_RT_SubThread *sth = req->m_subthreadWaiting;

                    sth->ChangeLockRequestCount(-1);

                    g_CLR_RT_EventCache.Append_Node(req);
                }
            }
            NANOCLR_FOREACH_NODE_END();
        }
        NANOCLR_FOREACH_NODE_END();

        //
        // Check constraints.
        //
        NANOCLR_FOREACH_NODE_BACKWARD(CLR_RT_SubThread, sth, th->m_subThreads)
        {
            if (sth->m_timeConstraint != TIMEOUT_INFINITE)
            {
                if (IsTimeExpired(s_compensation.Adjust(sth->m_timeConstraint), timeoutMin))
                {
                    (void)Library_corlib_native_System_Exception::CreateInstance(
                        th->m_currentException,
                        g_CLR_RT_WellKnownTypes.ConstraintException,
                        S_OK,
                        th->CurrentFrame());

                    if ((sth->m_status & CLR_RT_SubThread::STATUS_Triggered) == 0)
                    {
                        sth->m_status |= CLR_RT_SubThread::STATUS_Triggered;

                        //
                        // This is the first time, give it 500msec to clean before killing it.
                        //
                        sth->m_timeConstraint += TIME_CONVERSION__TO_MILLISECONDS * 500;
                        CLR_RT_ExecutionEngine::InvalidateTimerCache();
                    }
                    else
                    {
                        CLR_RT_SubThread::DestroyInstance(th, sth, CLR_RT_SubThread::MODE_CheckLocks);

                        //
                        // So it doesn't fire again...
                        //
                        sth->m_timeConstraint = TIMEOUT_INFINITE;
                    }

                    th->Restart(true);
                }
            }
        }
        NANOCLR_FOREACH_NODE_END();
    }
    NANOCLR_FOREACH_NODE_END();
}

//--//

HRESULT CLR_RT_ExecutionEngine::LockObject(
    CLR_RT_HeapBlock &reference,
    CLR_RT_SubThread *sth,
    const CLR_INT64 &timeExpire,
    bool fForce)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock_Lock *lock;

    lock = FindLockObject(reference);

    if (lock == nullptr)
    {
        NANOCLR_CHECK_HRESULT(CLR_RT_HeapBlock_Lock::CreateInstance(lock, sth->m_owningThread, reference));
    }

    NANOCLR_SET_AND_LEAVE(CLR_RT_HeapBlock_Lock::IncrementOwnership(lock, sth, timeExpire, fForce));

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_ExecutionEngine::UnlockObject(CLR_RT_HeapBlock &reference, CLR_RT_SubThread *sth)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock_Lock *lock;

    lock = FindLockObject(reference);

    NANOCLR_SET_AND_LEAVE(CLR_RT_HeapBlock_Lock::DecrementOwnership(lock, sth));

    NANOCLR_NOCLEANUP();
}

//--//

HRESULT CLR_RT_ExecutionEngine::Sleep(CLR_RT_Thread *caller, const CLR_INT64 &timeExpire)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    caller->m_waitForEvents_Timeout = timeExpire;
    CLR_RT_ExecutionEngine::InvalidateTimerCache();
    caller->m_status = CLR_RT_Thread::TH_S_Waiting;

    NANOCLR_SET_AND_LEAVE(CLR_E_THREAD_WAITING);

    NANOCLR_NOCLEANUP();
}

//--//

HRESULT CLR_RT_ExecutionEngine::WaitEvents(
    CLR_RT_Thread *caller,
    const CLR_INT64 &timeExpire,
    CLR_UINT32 events,
    bool &fSuccess)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    if (m_raisedEvents & events)
    {
        m_raisedEvents &= ~events;

        fSuccess = true;
    }
    else
    {
        fSuccess = false;

        if ((CLR_INT64)HAL_Time_CurrentTime() < timeExpire)
        {
            caller->m_waitForEvents = events;
            caller->m_waitForEvents_Timeout = timeExpire;
            CLR_RT_ExecutionEngine::InvalidateTimerCache();
            caller->m_status = CLR_RT_Thread::TH_S_Waiting;

            NANOCLR_SET_AND_LEAVE(CLR_E_THREAD_WAITING);
        }
    }

    NANOCLR_NOCLEANUP();
}

void CLR_RT_ExecutionEngine::SignalEvents(CLR_RT_DblLinkedList &threads, CLR_UINT32 events)
{
    NATIVE_PROFILE_CLR_CORE();
    m_raisedEvents |= events;

    NANOCLR_FOREACH_NODE(CLR_RT_Thread, th, threads)
    {
        if ((th->m_waitForEvents & events) != 0)
        {
            _ASSERTE(&threads == &m_threadsWaiting);
            _ASSERTE(th->m_status == CLR_RT_Thread::TH_S_Waiting);

            th->Restart(true);
        }
    }
    NANOCLR_FOREACH_NODE_END();
}

void CLR_RT_ExecutionEngine::SignalEvents(CLR_UINT32 events)
{
    NATIVE_PROFILE_CLR_CORE();
    // Why does the ready queue need to be checked.
    SignalEvents(m_threadsReady, events);
    SignalEvents(m_threadsWaiting, events);
}

//--//

static bool IsAssignableByHierarchy(CLR_RT_TypeDescriptor desc, CLR_RT_TypeDescriptor descTarget)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_TypeDef_Instance &inst = desc.m_handlerCls;
    CLR_RT_TypeDef_Instance &instTarget = descTarget.m_handlerCls;
    bool fArray = false;

#if defined(NANOCLR_TRACE_GENERICS)
    if (s_CLR_RT_fTrace_GenericFields >= c_CLR_RT_Trace_Info)
    {
        CLR_Debug::Printf(
            "[DIAG] IsInstanceOf desc DT=%d hCls=%08X hGT=%08X lvl=%d  target DT=%d hCls=%08X hGT=%08X lvl=%d\r\n",
            (int)desc.GetDataType(),
            (unsigned)desc.m_handlerCls.data,
            (unsigned)desc.m_handlerGenericType.data,
            (int)desc.m_reflex.levels,
            (int)descTarget.GetDataType(),
            (unsigned)descTarget.m_handlerCls.data,
            (unsigned)descTarget.m_handlerGenericType.data,
            (int)descTarget.m_reflex.levels);
    }
#endif

    // GENERICINST descriptors have m_handlerCls cleared — delegate to the generic-aware
    // helper to avoid dereferencing a null handler.
    if (desc.GetDataType() == DATATYPE_GENERICINST || descTarget.GetDataType() == DATATYPE_GENERICINST)
    {
        return CLR_RT_HeapBlock::TypeDescriptorsMatch(descTarget, desc);
    }

    // Reflection objects and array element references carry array levels in m_reflex without being arrays themselves.
    // Compare them using their runtime class.
    if (desc.m_reflex.levels > 0 && (desc.m_flags & CLR_RT_DataTypeLookup::c_Array) == 0)
    {
        CLR_RT_TypeDef_Index runtimeType = desc.m_handlerCls;

        if (FAILED(desc.InitializeFromType(runtimeType)))
        {
            return false;
        }
    }

    while (desc.m_reflex.levels > 0 && descTarget.m_reflex.levels > 0)
    {
        desc.GetElementType(desc);
        descTarget.GetElementType(descTarget);

        fArray = true;
    }

    if (desc.m_reflex.levels < descTarget.m_reflex.levels)
    {
        return false;
    }

    // If the source still has array levels here, inst is System.Array and the walk below checks its base types and
    // interfaces.

    CLR_UINT32 semanticTarget = (instTarget.target->flags & CLR_RECORD_TYPEDEF::TD_Semantics_Mask);

    if (fArray)
    {
        const CLR_UINT32 valueTypeFlags =
            CLR_RT_DataTypeLookup::c_OptimizedValueType | CLR_RT_DataTypeLookup::c_ValueType;

        // Value-type elements are invariant, except types of the same size (integral types and enums).
        if ((c_CLR_RT_DataTypeLookup[inst.target->dataType].m_flags & valueTypeFlags) != 0 ||
            (c_CLR_RT_DataTypeLookup[instTarget.target->dataType].m_flags & valueTypeFlags) != 0)
        {
            int size = CLR_RT_TypeSystem::IntegralSize(inst.target->dataType);

            return inst.data == instTarget.data ||
                   (size != 0 && size == CLR_RT_TypeSystem::IntegralSize(instTarget.target->dataType));
        }

        // Interface elements have no parent chain to reach System.Object.
        if (instTarget.data == g_CLR_RT_WellKnownTypes.Object.data)
        {
            return true;
        }
    }

    do
    {
        if (inst.data == instTarget.data)
        {
            return true;
        }

        //
        // Scan the list of interfaces. The compiler emits the transitive closure, so there's no need to recurse.
        //
        if (semanticTarget == CLR_RECORD_TYPEDEF::TD_Semantics_Interface && inst.target->interfaces != CLR_EmptyIndex)
        {
            CLR_RT_SignatureParser parser{};
            parser.Initialize_Interfaces(inst.assembly, inst.target);
            CLR_RT_SignatureParser::Element res;

            while (parser.Available() > 0)
            {
                if (FAILED(parser.Advance(res)))
                    break;

                if (res.Class.data == instTarget.data)
                {
                    return true;
                }
            }
        }
    } while (inst.SwitchToParent());

    return false;
}

bool CLR_RT_ExecutionEngine::IsInstanceOf(CLR_RT_TypeDescriptor desc, CLR_RT_TypeDescriptor descTarget)
{
    NATIVE_PROFILE_CLR_CORE();

    if (IsAssignableByHierarchy(desc, descTarget))
    {
        return true;
    }

    // See CLAUDE.md "Reflection invocation and casts".
    if ((desc.m_flags & CLR_RT_DataTypeLookup::c_Array) == 0 || descTarget.GetDataType() == DATATYPE_GENERICINST)
    {
        return false;
    }

    while (desc.m_reflex.levels > 0 && descTarget.m_reflex.levels > 0)
    {
        desc.GetElementType(desc);
        descTarget.GetElementType(descTarget);
    }

    const CLR_RT_TypeDef_Instance &instTarget = descTarget.m_handlerCls;

    return desc.m_reflex.levels > 0 && descTarget.m_reflex.levels == 0 && instTarget.target->IsInterface() &&
           CLR_RT_TypeSystem::IsArrayGenericInterface(instTarget);
}

bool CLR_RT_ExecutionEngine::IsInstanceOf(const CLR_RT_TypeDef_Index &cls, const CLR_RT_TypeDef_Index &clsTarget)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_TypeDescriptor desc{};
    CLR_RT_TypeDescriptor descTarget;

    if (FAILED(desc.InitializeFromType(cls)))
        return false;
    if (FAILED(descTarget.InitializeFromType(clsTarget)))
        return false;

    return IsInstanceOf(desc, descTarget);
}

bool CLR_RT_ExecutionEngine::IsInstanceOf(CLR_RT_HeapBlock &ref, const CLR_RT_TypeDef_Index &clsTarget)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_TypeDescriptor desc{};
    CLR_RT_TypeDescriptor descTarget;

    if (FAILED(desc.InitializeFromObject(ref)))
        return false;
    if (FAILED(descTarget.InitializeFromType(clsTarget)))
        return false;

    return IsInstanceOf(desc, descTarget);
}

bool CLR_RT_ExecutionEngine::IsInstanceOf(
    CLR_RT_HeapBlock &obj,
    CLR_RT_Assembly *assm,
    CLR_UINT32 token,
    const CLR_RT_MethodDef_Instance *caller)
{
    NATIVE_PROFILE_CLR_CORE();

    CLR_RT_TypeDescriptor desc{};
    CLR_RT_TypeDescriptor descTarget{};

    if (FAILED(desc.InitializeFromObject(obj)))
        return false;

    // Use InitializeFromSignatureToken to properly resolve VAR/MVAR tokens
    if (FAILED(descTarget.InitializeFromSignatureToken(assm, token, caller)))
        return false;

    return IsInstanceOf(desc, descTarget);
}

/// <summary>
/// Checks whether the heap-object 'obj' satisfies exactly the type encoded by
/// the compressed token 'token' in the IL stream, under the current generic
/// instantiation in 'caller'.  Supports DATATYPE_VAR slots and full GENERICINST.
/// </summary>
bool CLR_RT_ExecutionEngine::IsInstanceOfToken(
    CLR_UINT32 token,
    CLR_RT_HeapBlock &obj,
    const CLR_RT_MethodDef_Instance &caller)
{
    // Resolve the *expected* signature into a TypeDescriptor
    CLR_RT_TypeDescriptor expectedDesc;
    HRESULT hr = expectedDesc.InitializeFromSignatureToken(caller.assembly, token, &caller);

    if (FAILED(hr))
    {
        return false;
    }

    // Extract the *actual* runtime type of the object
    CLR_RT_TypeDescriptor actualDesc;
    hr = actualDesc.InitializeFromObject(obj);

    if (FAILED(hr))
    {
        return false;
    }

    if (CLR_RT_HeapBlock::TypeDescriptorsMatch(expectedDesc, actualDesc))
    {
        return true;
    }

    // derived instances are valid for a base or interface type
    return IsInstanceOf(actualDesc, expectedDesc);
}

// An array with a known element instantiation cast to an array of another instantiation.
static HRESULT ArrayElementDiffers(
    const CLR_RT_HeapBlock &ref,
    CLR_UINT32 tk,
    CLR_RT_Assembly *assm,
    const CLR_RT_MethodDef_Instance *caller,
    bool &differs)
{
    const CLR_RT_HeapBlock *obj = ref.Dereference();

    differs = false;

    if (obj == nullptr || obj->DataType() != DATATYPE_SZARRAY)
    {
        return S_OK;
    }

    const CLR_RT_TypeSpec_Index *actual = ((const CLR_RT_HeapBlock_Array *)obj)->ElementTypeSpec();
    CLR_RT_TypeSpec_Instance requested{};
    CLR_RT_TypeSpec_Index row;
    CLR_RT_TypeSpec_Index element;

    row.Set(assm->assemblyIndex, CLR_DataFromTk(tk));

    CLR_RT_TypeDef_Index innermost;
    bool handled;
    int levels;
    const CLR_RT_TypeSpec_Index *context = caller != nullptr ? caller->genericType : nullptr;

    if (actual == nullptr || !requested.InitializeFromIndex(row))
    {
        return S_OK;
    }

    // a type parameter row has its array levels in the argument
    HRESULT hr =
        CLR_RT_TypeSystem::ResolveArrayRow(assm, tk, caller, context, handled, innermost, levels, element, true);

    if (SUCCEEDED(hr) && !handled)
    {
        hr = requested.levels == 0 ? CLR_E_WRONG_TYPE
                                   : CLR_RT_TypeSystem::GetElementGenericInstance(assm, tk, caller, context, element);
    }

    if (FAILED(hr))
    {
        return hr == CLR_E_NOT_SUPPORTED ? hr : S_OK;
    }

    if (!NANOCLR_INDEX_IS_VALID(element))
    {
        return S_OK;
    }

    // levels of the array beyond the requested ones are arrays of the element, assigned to its interface
    int arrayLevels = ((const CLR_RT_HeapBlock_Array *)obj)->ReflectionDataConst().levels;
    int requestedLevels = handled ? levels : requested.levels;

    differs = !CLR_RT_TypeSystem::IsElementInstanceAssignable(
        *actual,
        element,
        arrayLevels > requestedLevels ? arrayLevels - requestedLevels : 0);

    return S_OK;
}

bool CLR_RT_ExecutionEngine::IsBoxedNullableValue(CLR_RT_HeapBlock &ref, const CLR_RT_GenericInstance &nullable)
{
    NATIVE_PROFILE_CLR_CORE();

    CLR_RT_TypeDescriptor desc{};
    CLR_RT_GenericTarget target;

    if (FAILED(desc.InitializeFromObject(ref)) || desc.m_reflex.levels > 0 ||
        desc.m_handlerCls.data != nullable.m_nodes[1].Class.data)
    {
        return false;
    }

    if (nullable.m_nodes[1].ArgCount == 0)
    {
        return true;
    }

    target.m_count = nullable.m_nodeCount - 1;
    memcpy(target.m_nodes, &nullable.m_nodes[1], target.m_count * sizeof(target.m_nodes[0]));

    return CLR_RT_TypeSystem::MatchGenericArguments(ref, target) != GenericMatch_Different;
}

HRESULT CLR_RT_ExecutionEngine::UnboxNullable(CLR_RT_HeapBlock &ref, const CLR_RT_GenericInstance &nullable)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_TypeDef_Instance type{};
    CLR_RT_TypeDef_Instance valueType{};
    CLR_RT_TypeSpec_Instance typeSpec{};
    CLR_RT_HeapBlock result;
    bool hasValue;

    if (ref.DataType() != DATATYPE_OBJECT)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
    }

    hasValue = ref.Dereference() != nullptr;

    if (hasValue && !IsBoxedNullableValue(ref, nullable))
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_CAST);
    }

    if (!type.InitializeFromIndex(nullable.m_nodes[0].Class) ||
        !valueType.InitializeFromIndex(nullable.m_nodes[1].Class) || !typeSpec.InitializeFromIndex(nullable.m_self))
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
    }

    result.SetObjectReference(nullptr);

    {
        CLR_RT_ProtectFromGC gc(result);

        NANOCLR_CHECK_HRESULT(g_CLR_RT_ExecutionEngine.NewObject(result, type, &typeSpec));

        if (hasValue)
        {
            NANOCLR_CHECK_HRESULT(ref.PerformUnboxing(valueType));

            result.Dereference()[Library_corlib_native_System_Nullable_1::FIELD__value].Assign(ref);
        }

        result.Dereference()[Library_corlib_native_System_Nullable_1::FIELD__hasValue].SetBoolean(hasValue);

        ref.SetObjectReference(result.Dereference());
    }

    NANOCLR_NOCLEANUP();
}

// Whether 'ref' is of the type of the token. 'match' tells if the generic arguments could be compared and are the same.
HRESULT CLR_RT_ExecutionEngine::MatchTypeToken(
    CLR_RT_HeapBlock &ref,
    CLR_UINT32 tk,
    CLR_RT_Assembly *assm,
    const CLR_RT_MethodDef_Instance *caller,
    bool &isInstance,
    CLR_RT_GenericMatch &match)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_SignatureParser parser{};
    CLR_RT_GenericTarget target;
    HRESULT collected;
    bool different = false;

    match = GenericMatch_Same;
    isInstance = IsInstanceOf(ref, assm, tk, caller);

    if (!isInstance || CLR_TypeFromTk(tk) != TBL_TypeSpec)
    {
        NANOCLR_SET_AND_LEAVE(S_OK);
    }

    parser.Initialize_TypeSpec(assm, assm->GetTypeSpec(CLR_DataFromTk(tk)));

    collected = CLR_RT_TypeSystem::CollectGenericTarget(
        parser,
        caller != nullptr ? caller->genericType : nullptr,
        caller,
        target);

    if (collected == CLR_E_NOT_SUPPORTED)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
    }

    if (collected != S_OK)
    {
        match = GenericMatch_Unresolved;
    }
    else if (target.m_count > 0)
    {
        match = CLR_RT_TypeSystem::MatchGenericArguments(ref, target);
    }
    else
    {
        NANOCLR_CHECK_HRESULT(ArrayElementDiffers(ref, tk, assm, caller, different));

        if (different)
        {
            match = GenericMatch_Different;
        }
    }

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_ExecutionEngine::CastToType(
    CLR_RT_HeapBlock &ref,
    CLR_UINT32 tk,
    CLR_RT_Assembly *assm,
    bool isInstInstruction,
    const CLR_RT_MethodDef_Instance *caller)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    bool isInstance = false;
    CLR_RT_GenericMatch match = GenericMatch_Same;

    if (ref.DataType() == DATATYPE_OBJECT && ref.Dereference() == nullptr)
    {
        NANOCLR_SET_AND_LEAVE(S_OK);
    }

    NANOCLR_CHECK_HRESULT(MatchTypeToken(ref, tk, assm, caller, isInstance, match));

    if (isInstance)
    {
        if (match == GenericMatch_Different)
        {
            if (isInstInstruction == false)
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_CAST);
            }

            ref.SetObjectReference(nullptr);
        }
    }
    else
    {
        const CLR_RT_GenericInstance *nullable;

        NANOCLR_CHECK_HRESULT(CLR_RT_TypeSystem::GetNullableInstance(assm, tk, caller, nullable));

        if (nullable == nullptr || !IsBoxedNullableValue(ref, *nullable))
        {
            if (isInstInstruction == false)
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_CAST);
            }

            ref.SetObjectReference(nullptr);
        }
    }

    NANOCLR_NOCLEANUP();
}

////////////////////////////////////////////////////////////////////////////////////////////////////

HRESULT CLR_RT_ExecutionEngine::InitTimeout(CLR_INT64 &timeExpire, const CLR_INT64 &timeout)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    if (timeout < 0)
    {
        // because we are expecting the timeout value to be in ticks
        // need to check for two possible infinite timeouts:
        // 1. when coding in native it's supposed to use -1L as a timeout infinite
        // 2. in managed code the constant System.Threading.Timeout.Infinite is -1 milliseconds, therefore needs to be
        // converted to ticks
        if ((timeout != -1L) && (timeout != -1L * TIME_CONVERSION__TO_MILLISECONDS))
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);
        }

        timeExpire = TIMEOUT_INFINITE;
    }
    else
    {
        timeExpire = timeout + HAL_Time_CurrentTime();
    }

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_RT_ExecutionEngine::InitTimeout(CLR_INT64 &timeExpire, CLR_INT32 timeout)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    if (timeout < 0)
    {
        if (timeout != -1)
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);
        }

        timeExpire = TIMEOUT_INFINITE;
    }
    else
    {
        timeExpire = timeout;
        timeExpire *= TIME_CONVERSION__TO_MILLISECONDS;
        timeExpire += HAL_Time_CurrentTime();
    }

    NANOCLR_NOCLEANUP();
}

////////////////////////////////////////////////////////////////////////////////////////////////////

void CLR_RT_ExecutionEngine::DebuggerLoop()
{
    NATIVE_PROFILE_CLR_CORE();
    ProcessHardware();

    WaitSystemEvents(SLEEP_LEVEL__SLEEP, g_CLR_HW_Hardware.m_wakeupEvents, TIME_CONVERSION__TO_MILLISECONDS * 100);
}

//--//

////////////////////////////////////////////////////////////////////////////////////////////////////

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

void CLR_RT_ExecutionEngine::SetDebuggingInfoBreakpoints(bool fSet)
{
    NATIVE_PROFILE_CLR_CORE();
    for (size_t pos = 0; pos < m_breakpointsNum; pos++)
    {
        CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def = m_breakpoints[pos];

        if (def.m_flags & CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_HARD)
        {
            CLR_RT_MethodDef_Instance inst{};

            if (inst.InitializeFromIndex(def.m_md))
            {
                inst.DebuggingInfo().SetBreakpoint(fSet);
            }
        }
    }
}

void CLR_RT_ExecutionEngine::InstallBreakpoints(CLR_DBG_Commands::Debugging_Execution_BreakpointDef *data, size_t num)
{
    NATIVE_PROFILE_CLR_CORE();
    SetDebuggingInfoBreakpoints(false);

    if (m_breakpoints)
    {
        CLR_RT_Memory::Release(m_breakpoints);

        m_breakpoints = nullptr;
        m_breakpointsNum = 0;
    }

    if (num)
    {
        size_t len = num * sizeof(CLR_DBG_Commands::Debugging_Execution_BreakpointDef);

        m_breakpoints = (CLR_DBG_Commands::Debugging_Execution_BreakpointDef *)CLR_RT_Memory::Allocate(
            len,
            CLR_RT_HeapBlock::HB_CompactOnFailure);
        if (m_breakpoints)
        {
            memcpy(m_breakpoints, data, len);

            m_breakpointsNum = num;
        }
    }

    SetDebuggingInfoBreakpoints(true);

    Breakpoint_Threads_Prepare(m_threadsReady);
    Breakpoint_Threads_Prepare(m_threadsWaiting);
}

void CLR_RT_ExecutionEngine::StopOnBreakpoint(
    CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def,
    CLR_RT_Thread *th)
{
    NATIVE_PROFILE_CLR_CORE();
    if (CLR_EE_DBG_IS_NOT(BreakpointsDisabled))
    {
        if (m_breakpointsActiveNum < ARRAYSIZE(m_breakpointsActive))
        {
            CLR_DBG_Commands::Debugging_Execution_BreakpointDef &bp = m_breakpointsActive[m_breakpointsActiveNum++];

            bp = def;

            CLR_EE_DBG_SET(Stopped);

            if (th)
            {
                bp.m_pid = th->m_pid;
                th->m_timeQuantumExpired = true;
            }

            if (m_breakpointsActiveNum == 1)
            {
                CLR_EE_DBG_EVENT_SEND(
                    CLR_DBG_Commands::c_Debugging_Execution_BreakpointHit,
                    sizeof(CLR_DBG_Commands::Debugging_Execution_BreakpointDef),
                    &m_breakpointsActive[0],
                    WP_Flags_c_NonCritical);
            }
        }
        else
        {
            _ASSERTE(false);
        }
    }
}

void CLR_RT_ExecutionEngine::StopOnBreakpoint(
    CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def,
    CLR_RT_StackFrame *stack,
    CLR_PMETADATA ip)
{
    NATIVE_PROFILE_CLR_CORE();

    if (ip == nullptr)
    {
        ip = stack->m_IP;
    }

    def.m_depth = stack->m_depth;
    def.m_md = stack->m_call;
    def.m_IP = (CLR_UINT32)(ip - stack->m_IPstart);

    // Don't fail for special cases regarding messages dealing with exception handling.
    _ASSERTE(def.m_IP == 0xffffffff || ip >= stack->m_IPstart);
    // we don't actually know the end of the method.

    StopOnBreakpoint(def, stack->m_owningThread);
}

bool CLR_RT_ExecutionEngine::DequeueActiveBreakpoint(CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def)
{
    NATIVE_PROFILE_CLR_CORE();
    if (m_breakpointsActiveNum)
    {
        def = m_breakpointsActive[0];

        if (--m_breakpointsActiveNum == 0)
        {
            def.m_flags |= CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_LAST_BREAKPOINT;
        }

        memmove(
            &m_breakpointsActive[0],
            &m_breakpointsActive[1],
            sizeof(m_breakpointsActive[0]) * m_breakpointsActiveNum);

        return true;
    }

    return false;
}

//--//

void CLR_RT_ExecutionEngine::Breakpoint_System_Event(
    CLR_DBG_Commands::Debugging_Execution_BreakpointDef &hit,
    CLR_UINT16 event,
    CLR_RT_Thread *th,
    CLR_RT_StackFrame *stack,
    CLR_PMETADATA ip)
{
    NATIVE_PROFILE_CLR_CORE();
    for (size_t pos = 0; pos < m_breakpointsNum; pos++)
    {
        CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def = m_breakpoints[pos];

        if (stack != nullptr)
        {
            _ASSERTE(FIMPLIES(th != nullptr, th == stack->m_owningThread));

            th = stack->m_owningThread;
        }

        if (th == nullptr || (def.m_pid == th->m_pid) ||
            def.m_pid == CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_PID_ANY)
        {
            if (def.m_flags & event)
            {
                hit.m_id = def.m_id;
                hit.m_flags = event;

                if (stack != nullptr)
                {
                    StopOnBreakpoint(hit, stack, ip);
                }
                else
                {
                    StopOnBreakpoint(hit, th);
                }
            }
        }
    }
}

void CLR_RT_ExecutionEngine::Breakpoint_Assemblies_Loaded()
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_DBG_Commands::Debugging_Execution_BreakpointDef hit;
    NANOCLR_CLEAR(hit);

    for (size_t i = 0; i < this->m_breakpointsActiveNum; i++)
    {
        CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def = this->m_breakpointsActive[i];

        if (def.m_flags & CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_ASSEMBLIES_LOADED)
        {
            // There is already one queued AssembliesLoaded breakpoint.  No need to send another one.
            return;
        }
    }

    Breakpoint_System_Event(
        hit,
        CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_ASSEMBLIES_LOADED,
        m_currentThread,
        nullptr,
        nullptr);
}

void CLR_RT_ExecutionEngine::Breakpoint_Threads_Prepare(CLR_RT_DblLinkedList &threads)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_FOREACH_NODE(CLR_RT_Thread, th, threads)
    {
        th->m_fHasJMCStepper = false;

        for (size_t pos = 0; pos < m_breakpointsNum; pos++)
        {
            CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def = m_breakpoints[pos];

            if (def.m_flags & CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP_JMC)
            {
                if (def.m_pid == th->m_pid)
                {
                    th->m_fHasJMCStepper = true;
                    break;
                }
            }
        }

        NANOCLR_FOREACH_NODE(CLR_RT_StackFrame, call, th->m_stackFrames)
        {
            call->m_flags &= ~CLR_RT_StackFrame::c_HasBreakpoint;

            if (call->m_call.DebuggingInfo().HasBreakpoint())
            {
                call->m_flags |= CLR_RT_StackFrame::c_HasBreakpoint;
            }
            else
            {
                for (size_t pos = 0; pos < m_breakpointsNum; pos++)
                {
                    CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def = m_breakpoints[pos];

                    if (def.m_flags & CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP)
                    {
                        if (def.m_pid == th->m_pid && def.m_depth == call->m_depth)
                        {
                            call->m_flags |= CLR_RT_StackFrame::c_HasBreakpoint;
                            break;
                        }
                    }
                }
            }
#ifndef NANOCLR_NO_IL_INLINE
            if (call->m_inlineFrame)
            {
                if (call->m_inlineFrame->m_frame.m_call.DebuggingInfo().HasBreakpoint())
                {
                    call->m_flags |= CLR_RT_StackFrame::c_HasBreakpoint;
                }
                else
                {
                    for (size_t pos = 0; pos < m_breakpointsNum; pos++)
                    {
                        CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def = m_breakpoints[pos];

                        if (def.m_flags & CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP)
                        {
                            if (def.m_pid == th->m_pid && def.m_depth == (call->m_depth - 1))
                            {
                                call->m_flags |= CLR_RT_StackFrame::c_HasBreakpoint;
                                break;
                            }
                        }
                    }
                }
            }
#endif
        }
        NANOCLR_FOREACH_NODE_END();
    }
    NANOCLR_FOREACH_NODE_END();
}

void CLR_RT_ExecutionEngine::Breakpoint_Thread_Terminated(CLR_RT_Thread *th)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_DBG_Commands::Debugging_Execution_BreakpointDef hit;
    NANOCLR_CLEAR(hit);
    CLR_UINT16 evt = CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_THREAD_TERMINATED;

    hit.m_depth = 0xFFFFFFFF;

    if (th->m_scratchPad >= 0)
    {
        evt |= CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_EVAL_COMPLETE;
    }

    Breakpoint_System_Event(hit, evt, th, nullptr, nullptr);
}

void CLR_RT_ExecutionEngine::Breakpoint_Thread_Created(CLR_RT_Thread *th)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_DBG_Commands::Debugging_Execution_BreakpointDef hit;
    NANOCLR_CLEAR(hit);

    Breakpoint_System_Event(
        hit,
        CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_THREAD_CREATED,
        th,
        nullptr,
        nullptr);
}

//--//

void CLR_RT_ExecutionEngine::Breakpoint_StackFrame_Push(CLR_RT_StackFrame *stack, CLR_UINT32 reason)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_Thread *th = stack->m_owningThread;
    int pid = th->m_pid;
    CLR_UINT32 depthMax = stack->m_depth - 1;
    CLR_UINT16 flags = CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP_IN;
    CLR_UINT32 depthMin = depthMax;

    if (stack->m_flags & CLR_RT_StackFrame::c_PseudoStackFrameForFilter)
    {
        // If a filter frame is being pushed on (assuming the InterceptMask for filters is set), we want to intercept
        // the frame in certain special cases.
        _ASSERTE(th->m_nestedExceptionsPos);
        CLR_RT_Thread::UnwindStack &us = th->m_nestedExceptions[th->m_nestedExceptionsPos - 1];
        _ASSERTE(us.m_stack == stack);
        depthMin = us.m_handlerStack->m_depth;
        // If we popped off frames from AppDomain transitions that had steppers, we want to break there as well.
        depthMax = 0xffffffff;
        flags |= CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP_OVER |
                 CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP_OUT;
    }

    for (size_t pos = 0; pos < m_breakpointsNum; pos++)
    {
        CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def = m_breakpoints[pos];

        if (def.m_flags & flags)
        {
            if (def.m_pid == pid)
            {
                bool fStop;

                if (def.m_flags & CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP_JMC)
                {
                    fStop = stack->m_call.DebuggingInfo().IsJMC();
                }
                else
                {
                    fStop = (def.m_depth >= depthMin && def.m_depth <= depthMax);
                }

                if (def.m_depth == depthMin &&
                    (def.m_flags & CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP) ==
                        CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP_OUT)
                {
                    // In the case a user did a step out in a frame, we don't want to break if a filter gets pushed from
                    // that frame. However, if there is a step in or over on that frame, we should break.
                    fStop = false;
                }

                if (fStop)
                {
                    CLR_DBG_Commands::Debugging_Execution_BreakpointDef hit = def;

                    hit.m_flags = CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP_IN;
                    hit.m_depthExceptionHandler = reason;

                    StopOnBreakpoint(hit, stack, nullptr);
                }
            }
        }
    }

    Breakpoint_StackFrame_Hard(stack, stack->m_IP);
}

void CLR_RT_ExecutionEngine::Breakpoint_StackFrame_Pop(CLR_RT_StackFrame *stack, bool stepEH)
{
    NATIVE_PROFILE_CLR_CORE();
    int pid = stack->m_owningThread->m_pid;
    CLR_UINT32 depth = stack->m_depth;
    CLR_RT_StackFrame *caller = stack->Caller();

    if (caller->Prev() || stepEH)
    {
        for (size_t pos = 0; pos < m_breakpointsNum; pos++)
        {
            CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def = m_breakpoints[pos];

            if (def.m_flags & CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP_OUT)
            {
                if (def.m_pid == pid)
                {
                    bool fStop;

                    if (def.m_flags & CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP_JMC)
                    {
                        fStop = (depth <= def.m_depth) && caller->m_call.DebuggingInfo().IsJMC();
                    }
                    else
                    {
                        fStop = (depth <= def.m_depth);
                    }

                    if (fStop)
                    {
                        CLR_DBG_Commands::Debugging_Execution_BreakpointDef hit = def;

                        hit.m_flags = CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP_OUT;

                        if (stepEH)
                        {
                            hit.m_depthExceptionHandler =
                                CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_DEPTH_STEP_EXCEPTION_HANDLER;
                        }
                        else
                        {
                            hit.m_depthExceptionHandler =
                                CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_DEPTH_STEP_RETURN;
                        }

                        StopOnBreakpoint(hit, (stepEH) ? stack : caller, nullptr);
                    }
                }
            }
        }
    }
}

void CLR_RT_ExecutionEngine::Breakpoint_StackFrame_Step(CLR_RT_StackFrame *stack, CLR_PMETADATA ip)
{
    NATIVE_PROFILE_CLR_CORE();
    int pid = stack->m_owningThread->m_pid;
    CLR_UINT32 depth = stack->m_depth;
    CLR_UINT32 IPoffset = (CLR_UINT32)(ip - stack->m_IPstart);

    for (size_t pos = 0; pos < m_breakpointsNum; pos++)
    {
        CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def = m_breakpoints[pos];

        if (def.m_flags & CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP_OVER)
        {
            if (def.m_pid == pid && def.m_depth == depth && (IPoffset < def.m_IPStart || IPoffset >= def.m_IPEnd))
            {
                if (def.m_flags & CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP_JMC)
                {
                    if (!stack->m_call.DebuggingInfo().IsJMC())
                    {
                        continue;
                    }
                }

                CLR_DBG_Commands::Debugging_Execution_BreakpointDef hit = def;

                hit.m_flags = CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_STEP_OVER;

                StopOnBreakpoint(hit, stack, ip);
            }
        }
    }

    Breakpoint_StackFrame_Hard(stack, ip);
}

void CLR_RT_ExecutionEngine::Breakpoint_StackFrame_Hard(CLR_RT_StackFrame *stack, CLR_PMETADATA ip)
{
    NATIVE_PROFILE_CLR_CORE();
    if (stack->Prev() != nullptr && ip != nullptr)
    {
        CLR_UINT32 IPoffset = (CLR_UINT32)(ip - stack->m_IPstart);

        for (size_t pos = 0; pos < m_breakpointsNum; pos++)
        {
            CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def = m_breakpoints[pos];

            if (def.m_flags & CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_HARD)
            {
                if (def.m_pid == stack->m_owningThread->m_pid ||
                    def.m_pid == CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_PID_ANY)
                {
                    if (def.m_md.data == stack->m_call.data && def.m_IP == IPoffset)
                    {
                        CLR_DBG_Commands::Debugging_Execution_BreakpointDef hit = def;

                        hit.m_flags = CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_HARD;

                        StopOnBreakpoint(hit, stack, ip);
                    }
                }
            }
        }
    }
}

void CLR_RT_ExecutionEngine::Breakpoint_StackFrame_Break(CLR_RT_StackFrame *stack)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_DBG_Commands::Debugging_Execution_BreakpointDef hit;
    NANOCLR_CLEAR(hit);

    Breakpoint_System_Event(hit, CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_BREAK, nullptr, stack, nullptr);
}

//--//

void CLR_RT_ExecutionEngine::Breakpoint_Exception(CLR_RT_StackFrame *stack, CLR_UINT32 reason, CLR_PMETADATA ip)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_DBG_Commands::Debugging_Execution_BreakpointDef hit;
    NANOCLR_CLEAR(hit);
    hit.m_depthExceptionHandler = reason;

    Breakpoint_System_Event(
        hit,
        CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_EXCEPTION_THROWN,
        nullptr,
        stack,
        ip);
}

void CLR_RT_ExecutionEngine::Breakpoint_Exception_Uncaught(CLR_RT_Thread *th)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_DBG_Commands::Debugging_Execution_BreakpointDef hit;
    NANOCLR_CLEAR(hit);

    hit.m_depth = CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_DEPTH_UNCAUGHT;
    hit.m_depthExceptionHandler = CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_DEPTH_UNCAUGHT;

    Breakpoint_System_Event(
        hit,
        CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_EXCEPTION_THROWN,
        th,
        nullptr,
        nullptr);
}

void CLR_RT_ExecutionEngine::Breakpoint_Exception_Intercepted(CLR_RT_StackFrame *stack)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_DBG_Commands::Debugging_Execution_BreakpointDef hit;
    NANOCLR_CLEAR(hit);
    CLR_UINT16 event = CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_EXCEPTION_CAUGHT |
                       CLR_DBG_Commands::Debugging_Execution_BreakpointDef::c_EXCEPTION_UNWIND;

    hit.m_depthExceptionHandler = stack->m_depth;

    Breakpoint_System_Event(hit, event, nullptr, stack, nullptr);
}

#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

////////////////////////////////////////////////////////////////////////////////////////////////////

#if defined(NANOCLR_APPDOMAINS)

CLR_RT_AppDomain *CLR_RT_ExecutionEngine::SetCurrentAppDomain(CLR_RT_AppDomain *appDomain)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_AppDomain *ad = m_appDomainCurrent;

    m_appDomainCurrent = appDomain;

    return ad;
}

CLR_RT_AppDomain *CLR_RT_ExecutionEngine::GetCurrentAppDomain()
{
    NATIVE_PROFILE_CLR_CORE();
    return m_appDomainCurrent;
}

void CLR_RT_ExecutionEngine::PrepareThreadsForAppDomainUnload(
    CLR_RT_AppDomain *appDomain,
    CLR_RT_DblLinkedList &threads)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_FOREACH_NODE(CLR_RT_Thread, th, threads)
    {
        bool fFoundDoomedAppDomain = false;
        bool fInjectThreadAbort = false;

        NANOCLR_FOREACH_NODE(CLR_RT_StackFrame, stack, th->m_stackFrames)
        {
            if (!fFoundDoomedAppDomain)
            {
                if (stack->m_appDomain == appDomain)
                {
                    // The first stack frame found in a doomed AppDomain
                    fFoundDoomedAppDomain = true;
                    fInjectThreadAbort = true;
                    stack->m_flags |= CLR_RT_StackFrame::c_AppDomainInjectException;
                    th->m_flags |= CLR_RT_Thread::TH_F_ContainsDoomedAppDomain;
                }
            }
            else // fFoundDoomedAppDomain
            {
                if (stack->m_flags & CLR_RT_StackFrame::c_AppDomainInjectException)
                {
                    // This thread is already being unwound due to an unloading AppDomain
                    stack->m_flags &= ~CLR_RT_StackFrame::c_AppDomainInjectException;
                    fInjectThreadAbort = false;
                }
            }
        }
        NANOCLR_FOREACH_NODE_END();

        if (fInjectThreadAbort)
        {
            (void)th->Abort();
        }
    }
    NANOCLR_FOREACH_NODE_END();
}

HRESULT CLR_RT_ExecutionEngine::UnloadAppDomain(CLR_RT_AppDomain *appDomain, CLR_RT_Thread *th)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    // Check to make sure the current thread does not contain any doomed AppDomains
    NANOCLR_FOREACH_NODE(CLR_RT_StackFrame, stack, th->m_stackFrames)
    {
        if (!stack->m_appDomain->IsLoaded() || stack->m_appDomain == appDomain)
            NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_PARAMETER);
    }
    NANOCLR_FOREACH_NODE_END();

    PrepareThreadsForAppDomainUnload(appDomain, m_threadsReady);
    PrepareThreadsForAppDomainUnload(appDomain, m_threadsWaiting);

    appDomain->m_state = CLR_RT_AppDomain::AppDomainState_Unloading;
    CLR_EE_SET(UnloadingAppDomain);

    NANOCLR_NOCLEANUP();
}

#endif

////////////////////////////////////////////////////////////////////////////////////////////////////

CLR_UINT32 CLR_RT_ExecutionEngine::WaitSystemEvents(CLR_UINT32 powerLevel, CLR_UINT32 events, CLR_INT64 timeExpire)
{
    NATIVE_PROFILE_CLR_CORE();
    uint32_t timeout;

    CLR_UINT32 res = 0;

    m_currentNextActivityTime = timeExpire + HAL_Time_CurrentTime();

    CLR_INT64 timeoutMs = timeExpire / TIME_CONVERSION__TO_MILLISECONDS;

    if (timeoutMs < 1)
    {
        timeout = 1;
    }
    else if (timeoutMs > (CLR_INT64)UINT32_MAX)
    {
        timeout = UINT32_MAX;
    }
    else
    {
        timeout = (uint32_t)timeoutMs;
    }

#if defined(NANOCLR_TRACE_SYSTEMEVENTWAIT)
    CLR_INT64 start = HAL_Time_CurrentTime();
#endif

#if defined(NANOCLR_STRESS_GC)
    if (timeout > 100)
    {
        CLR_INT64 startGC = HAL_Time_CurrentTime();

        g_CLR_RT_ExecutionEngine.PerformHeapCompaction();

        CLR_INT64 endGC = HAL_Time_CurrentTime();

        uint32_t gcMs = (uint32_t)((endGC - startGC) / TIME_CONVERSION__TO_MILLISECONDS);

        timeout = gcMs < timeout ? timeout - gcMs : 1;
    }
#endif

    // UNDONE: FIXME
    // ::Watchdog_GetSetEnabled( bool, bool );
    // TODO check if the watchdog needs to be feed here... don't think so
    Watchdog_Reset();

    res = ::Events_WaitForEvents(powerLevel, events, timeout);
    // UNDONE: FIXME
    // ::Watchdog_GetSetEnabled( bool, bool );
    // TODO check if the watchdog needs to be feed here... don't think so
    Watchdog_Reset();

#if defined(NANOCLR_TRACE_SYSTEMEVENTWAIT)
    CLR_INT64 stop = HAL_Time_CurrentTime();
    CLR_INT64 stop2 = HAL_Time_CurrentTime();

    static CLR_INT64 totalRequested = 0;
    static CLR_INT64 totalActual = 0;
    static CLR_INT64 samples = 0;

    totalRequested += timeout;
    totalActual += (stop - start) - (stop2 - stop);
    samples += 1;

    if (samples == 10000)
    {
        CLR_Debug::Printf("Wait %lld %lld\r\n", totalRequested / samples, totalActual / samples);

        totalRequested = 0;
        totalActual = 0;
        samples = 0;
    }
#endif

    m_currentNextActivityTime = 0;

    return res;
}
