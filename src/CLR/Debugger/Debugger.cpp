//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//

#include <nanoCLR_Runtime.h>
#include <nanoCLR_Debugging.h>
#include <WireProtocol.h>
#include <WireProtocol_Message.h>
#include <WireProtocol_MonitorCommands.h>
#include <WireProtocol_Transport.h>
#include "Debugger.h"
#include <corlib_native.h>
#include <target_common.h>
#include <nanoHAL_StorageOperation.h>

#if CONFIG_NF_FEATURE_HAS_MCUBOOT
#include <mcuboot_config/mcuboot_config.h>
#include <MCUboot_StartupPolicy.h>
#endif

#define __min(a, b) (((a) < (b)) ? (a) : (b))

//--//

CLR_DBG_Debugger *g_CLR_DBG_Debugger;

BlockStorageDevice *CLR_DBG_Debugger::m_deploymentStorageDevice = nullptr;

//--//

// The wire protocol structs exchanging heap block references must have the same layout on 32 and 64 bit platforms.
static_assert(sizeof(CLR_DBG_Commands::Debugging_Value) == 180, "Debugging_Value layout changed");
static_assert(sizeof(CLR_DBG_Commands::Debugging_Value_GetField) == 12, "Debugging_Value_GetField layout changed");
static_assert(sizeof(CLR_DBG_Commands::Debugging_Value_GetArray) == 8, "Debugging_Value_GetArray layout changed");
static_assert(sizeof(CLR_DBG_Commands::Debugging_Value_GetBlock) == 4, "Debugging_Value_GetBlock layout changed");
static_assert(sizeof(CLR_DBG_Commands::Debugging_Value_SetBlock) == 16, "Debugging_Value_SetBlock layout changed");
static_assert(sizeof(CLR_DBG_Commands::Debugging_Value_SetArray) == 16, "Debugging_Value_SetArray layout changed");
static_assert(sizeof(CLR_DBG_Commands::Debugging_Value_Assign) == 8, "Debugging_Value_Assign layout changed");
static_assert(
    sizeof(CLR_DBG_Commands::Debugging_Resolve_VirtualMethod) == 8,
    "Debugging_Resolve_VirtualMethod layout changed");

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

#if !defined(UINTPTR_MAX)
#error "UINTPTR_MAX is required to select the heap block handle encoding"
#endif

// Heap block references exchanged with the debugger over the wire protocol are 32-bit handles.
// On 32-bit platforms the handle is the pointer itself.
// On 64-bit platforms it's the offset from the managed heap base, biased so that 0 stays reserved for nullptr.
// The mapping is linear, so the debugger can do arithmetic on handles (e.g. +4/-4) and still round-trip them.
// 0xFFFFFFFF is reserved for the "no reference" sentinel (CLR_RT_HeapBlock *)-1 and never decodes to a heap block.

static const CLR_UINT32 c_HeapBlockHandleSentinel = 0xFFFFFFFFu;

// Handles coming from the debugger are only turned into pointers when they land on a heap block inside the heap.
static CLR_RT_HeapBlock *ValidateHeapBlockAddress(uintptr_t address)
{
    uintptr_t base = (uintptr_t)s_CLR_RT_Heap.location;

    if (address >= base && (address - base) <= s_CLR_RT_Heap.size &&
        (s_CLR_RT_Heap.size - (address - base)) >= sizeof(CLR_RT_HeapBlock) && (address % sizeof(CLR_UINT32)) == 0)
    {
        return (CLR_RT_HeapBlock *)address;
    }

    return nullptr;
}

#if UINTPTR_MAX > 0xFFFFFFFFu

static const uintptr_t c_HeapBlockHandleBias = 4;

static CLR_UINT32 HeapBlockToHandle(const void *ptr)
{
    if (ptr == nullptr)
    {
        return 0;
    }

    if (ptr == (const void *)-1)
    {
        return c_HeapBlockHandleSentinel;
    }

    uintptr_t base = (uintptr_t)s_CLR_RT_Heap.location;
    uintptr_t address = (uintptr_t)ptr;

    if (address < base || (address - base) > (uintptr_t)(c_HeapBlockHandleSentinel - 1 - c_HeapBlockHandleBias))
    {
        // outside the range that can be represented by a handle
        ASSERT(false);
        return 0;
    }

    return (CLR_UINT32)(address - base + c_HeapBlockHandleBias);
}

static CLR_RT_HeapBlock *HandleToHeapBlock(CLR_UINT32 handle)
{
    if (handle < c_HeapBlockHandleBias || handle == c_HeapBlockHandleSentinel)
    {
        return nullptr;
    }

    return ValidateHeapBlockAddress((uintptr_t)s_CLR_RT_Heap.location + (uintptr_t)handle - c_HeapBlockHandleBias);
}

#else

static CLR_UINT32 HeapBlockToHandle(const void *ptr)
{
    // the (CLR_RT_HeapBlock *)-1 sentinel maps to c_HeapBlockHandleSentinel as is
    return (CLR_UINT32)(uintptr_t)ptr;
}

static CLR_RT_HeapBlock *HandleToHeapBlock(CLR_UINT32 handle)
{
    if (handle == 0 || handle == c_HeapBlockHandleSentinel)
    {
        return nullptr;
    }

    return ValidateHeapBlockAddress((uintptr_t)handle);
}

#endif

#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

//--//

void CLR_DBG_Debugger::Debugger_WaitForCommands()
{
    NATIVE_PROFILE_CLR_DEBUGGER();

#if !defined(BUILD_RTM)
    CLR_Debug::Printf("Waiting for debug commands...\r\n");
#endif

    while (!CLR_EE_DBG_IS(RebootPending) && !CLR_EE_DBG_IS(ExitPending))
    {
        g_CLR_RT_ExecutionEngine.DebuggerLoop();
    }
}

void CLR_DBG_Debugger::Debugger_Discovery()
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_INT32 wait_sec = 5;

    uint8_t loopCounter = 1;

    CLR_INT64 expire = HAL_Time_CurrentTime() + (wait_sec * TIME_CONVERSION__TO_SECONDS);

    // Send "presence" ping.
    Monitor_Ping_Command cmd;
    cmd.Source = Monitor_Ping_c_Ping_Source_NanoCLR;

    while (true)
    {
        CLR_EE_DBG_EVENT_BROADCAST(
            CLR_DBG_Commands::c_Monitor_Ping,
            0,
            &cmd,
            WP_Flags_c_NoCaching | WP_Flags_c_NonCritical);

        // if we support soft reboot and the debugger is not stopped then we don't need to connect the debugger
        if (!CLR_EE_DBG_IS(Stopped) && ::CPU_IsSoftRebootSupported())
        {
            break;
        }

        g_CLR_RT_ExecutionEngine.DebuggerLoop();

        if (CLR_EE_DBG_IS(Enabled))
        {
            // Debugger on the other side, let's exit the discovery loop.
            CLR_Debug::Printf("Debugger found. Resuming boot sequence.\r\n");
            break;
        }

        CLR_INT64 now = HAL_Time_CurrentTime();

        if (expire < now)
        {
            // no response after timeout...
            CLR_Debug::Printf("No debugger found...\r\n");
            break;
        }

        // pause for multiples of 250ms so this is not flooding the channel with PING packets
        PLATFORM_DELAY(loopCounter * 250);

        loopCounter++;
    }

    g_CLR_RT_ExecutionEngine.WaitForDebugger();
}

////////////////////////////////////////////////////////////////////////////////////////////////////

HRESULT CLR_DBG_Debugger::CreateInstance()
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    NANOCLR_HEADER();

    // alloc memory for debugger
    g_CLR_DBG_Debugger = (CLR_DBG_Debugger *)platform_malloc(sizeof(CLR_DBG_Debugger));

    // sanity check...
    FAULT_ON_NULL(g_CLR_DBG_Debugger);

    //... and clear memory
    memset(g_CLR_DBG_Debugger, 0, sizeof(CLR_DBG_Debugger));

    // alloc memory for debugger messaging
    g_CLR_DBG_Debugger->m_messaging = (CLR_Messaging *)platform_malloc(sizeof(CLR_Messaging));

    // sanity check...
    FAULT_ON_NULL(g_CLR_DBG_Debugger->m_messaging);

    //... and clear memory
    memset(g_CLR_DBG_Debugger->m_messaging, 0, sizeof(CLR_Messaging));

    NANOCLR_CHECK_HRESULT(g_CLR_DBG_Debugger->Debugger_Initialize(HalSystemConfig.DebuggerPort));

    BlockStorageStream stream;
    memset(&stream, 0, sizeof(BlockStorageStream));

    if (BlockStorageStream_Initialize(&stream, BlockUsage_DEPLOYMENT))
    {
        m_deploymentStorageDevice = stream.Device;
    }
    else
    {
        m_deploymentStorageDevice = nullptr;
    }

    // UNDONE: FIXME: MFUpdate_Initialize();

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_DBG_Debugger::Debugger_Initialize(COM_HANDLE port)
{
    (void)port;

    NATIVE_PROFILE_CLR_DEBUGGER();
    NANOCLR_HEADER();

    m_messaging->Initialize(
        c_Debugger_Lookup_Request,
        c_Debugger_Lookup_Request_count,
        c_Debugger_Lookup_Reply,
        c_Debugger_Lookup_Reply_count);

    NANOCLR_NOCLEANUP_NOLABEL();
}

//--//

HRESULT CLR_DBG_Debugger::DeleteInstance()
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    NANOCLR_HEADER();

    g_CLR_DBG_Debugger->Debugger_Cleanup();

    // free messaging
    platform_free(g_CLR_DBG_Debugger->m_messaging);

    // free debugger
    platform_free(g_CLR_DBG_Debugger);

    g_CLR_DBG_Debugger = nullptr;

    NANOCLR_NOCLEANUP_NOLABEL();
}

void CLR_DBG_Debugger::Debugger_Cleanup()
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    m_messaging->Cleanup();
}

//--//

// void CLR_DBG_Debugger::ProcessCommands()
// {
//     NATIVE_PROFILE_CLR_DEBUGGER();
//     m_messaging->m_controller.AdvanceState();
// }

void CLR_DBG_Debugger::BroadcastEvent(
    unsigned int cmd,
    unsigned int payloadSize,
    unsigned char *payload,
    unsigned int flags)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    WP_PrepareAndSendProtocolMessage(cmd, payloadSize, payload, flags);
}

//--//

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

#if defined(NANOCLR_APPDOMAINS)

CLR_RT_AppDomain *CLR_DBG_Debugger::GetAppDomainFromID(CLR_UINT32 id)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    NANOCLR_FOREACH_NODE(CLR_RT_AppDomain, appDomain, g_CLR_RT_ExecutionEngine.m_appDomains)
    {
        if (appDomain->m_id == id)
            return appDomain;
    }
    NANOCLR_FOREACH_NODE_END();

    return nullptr;
}
#endif // NANOCLR_APPDOMAINS

CLR_RT_Thread *CLR_DBG_Debugger::GetThreadFromPid(CLR_INT32 pid)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    NANOCLR_FOREACH_NODE(CLR_RT_Thread, th, g_CLR_RT_ExecutionEngine.m_threadsReady)
    {
        if (th->m_pid == pid)
            return th;
    }
    NANOCLR_FOREACH_NODE_END();

    NANOCLR_FOREACH_NODE(CLR_RT_Thread, th, g_CLR_RT_ExecutionEngine.m_threadsWaiting)
    {
        if (th->m_pid == pid)
            return th;
    }
    NANOCLR_FOREACH_NODE_END();

    return nullptr;
}

HRESULT CLR_DBG_Debugger::CreateListOfThreads(CLR_DBG_Commands::Debugging_Thread_List::Reply *&cmdReply, int &totLen)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    NANOCLR_HEADER();

    CLR_UINT32 *pidDst;
    int num;

    num = g_CLR_RT_ExecutionEngine.m_threadsReady.NumOfNodes() + g_CLR_RT_ExecutionEngine.m_threadsWaiting.NumOfNodes();

    totLen = sizeof(*cmdReply) + (num - 1) * sizeof(CLR_UINT32);

    cmdReply = (CLR_DBG_Commands::Debugging_Thread_List::Reply *)CLR_RT_Memory::Allocate_And_Erase(totLen, true);
    CHECK_ALLOCATION(cmdReply);

    cmdReply->m_num = num;

    pidDst = cmdReply->m_pids;

    NANOCLR_FOREACH_NODE(CLR_RT_Thread, thSrc, g_CLR_RT_ExecutionEngine.m_threadsReady)
    {
        *pidDst++ = thSrc->m_pid;
    }
    NANOCLR_FOREACH_NODE_END();

    NANOCLR_FOREACH_NODE(CLR_RT_Thread, thSrc, g_CLR_RT_ExecutionEngine.m_threadsWaiting)
    {
        *pidDst++ = thSrc->m_pid;
    }
    NANOCLR_FOREACH_NODE_END();

    NANOCLR_NOCLEANUP();
}

HRESULT CLR_DBG_Debugger::CreateListOfCalls(
    CLR_INT32 pid,
    CLR_DBG_Commands::Debugging_Thread_Stack::Reply *&cmdReply,
    int &totLen)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    NANOCLR_HEADER();

    CLR_RT_Thread *th = GetThreadFromPid(pid);
    FAULT_ON_NULL(th);

    for (int pass = 0; pass < 2; pass++)
    {
        int num = 0;

        NANOCLR_FOREACH_NODE(CLR_RT_StackFrame, call, th->m_stackFrames)
        {
            if (pass == 1)
            {
                int tmp = num;

#ifndef NANOCLR_NO_IL_INLINE
                if (call->m_inlineFrame)
                {
                    CLR_DBG_Commands::Debugging_Thread_Stack::Reply::Call &dst = cmdReply->m_data[tmp++];

                    dst.m_md = call->m_inlineFrame->m_frame.m_call;
                    dst.m_IP = (CLR_UINT32)(call->m_inlineFrame->m_frame.m_IP - call->m_inlineFrame->m_frame.m_IPStart);
#if defined(NANOCLR_APPDOMAINS)
                    dst.m_appDomainID = call->m_appDomain->m_id;
                    dst.Flags = call->m_flags;
#endif
                }
#endif
                CLR_DBG_Commands::Debugging_Thread_Stack::Reply::Call &dst = cmdReply->m_data[tmp];

                dst.m_md = call->m_call;
                dst.m_IP = (CLR_UINT32)(call->m_IP - call->m_IPstart);

                if (dst.m_IP && call != th->CurrentFrame())
                {
                    // With the exception of when the IP is 0, for a breakpoint on Push,
                    // The call->m_IP is the next instruction to execute, not the currently executing one.
                    // For non-leaf frames, this will return the IP within the call.
                    dst.m_IP--;
                }

#if defined(NANOCLR_APPDOMAINS)
                dst.m_appDomainID = call->m_appDomain->m_id;
                dst.Flags = call->m_flags;
#endif
            }

#ifndef NANOCLR_NO_IL_INLINE
            if (call->m_inlineFrame)
            {
                num++;
            }
#endif

            num++;
        }
        NANOCLR_FOREACH_NODE_END();

        if (pass == 0)
        {
            totLen = sizeof(*cmdReply) + (num - 1) * sizeof(CLR_DBG_Commands::Debugging_Thread_Stack::Reply::Call);

            cmdReply = (CLR_DBG_Commands::Debugging_Thread_Stack::Reply *)CLR_RT_Memory::Allocate_And_Erase(
                totLen,
                CLR_RT_HeapBlock::HB_CompactOnFailure);
            CHECK_ALLOCATION(cmdReply);

            cmdReply->m_num = num;
            cmdReply->m_status = th->m_status;
            cmdReply->m_flags = th->m_flags;
        }
    }

    NANOCLR_NOCLEANUP();
}

#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

////////////////////////////////////////////////////////////////////////////////////////////////////

// developer note:
// all Monitor_nnnnnnn, Debugger_nnnnn and Profiller_nnnn handlers have to execute the respective reply
// if the handler fails to execute, it will return false and then the caller will reply with a failed reply

bool CLR_DBG_Debugger::Monitor_Authenticate(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    // only requests are handled
    if ((msg->m_header.m_flags & WP_Flags_c_Reply) != 0)
    {
        return true;
    }

    uint32_t result = WP_AuthResult_Ok;

    // a session that doesn't require authentication (serial, or no token set) is always authenticated
    if (WP_Auth_IsRequired())
    {
        uint32_t length = 0;
        const uint8_t *token = msg->m_payload;

        if (token != nullptr && msg->m_header.m_size >= sizeof(length))
        {
            memcpy(&length, token, sizeof(length));
            token += sizeof(length);

            if (length > msg->m_header.m_size - sizeof(length))
            {
                // malformed request, count it as a failure
                length = WP_AUTH_TOKEN_MAX_LENGTH + 1;
                token = nullptr;
            }
        }
        else
        {
            length = WP_AUTH_TOKEN_MAX_LENGTH + 1;
            token = nullptr;
        }

        result = WP_Auth_Verify(token, length);
    }

    // always acknowledged, the outcome is the result in the payload
    WP_ReplyToCommand(msg, true, false, &result, sizeof(result));

    if (result == WP_AuthResult_Dropped)
    {
        // too many failures
        WP_Transport_DropClient();
    }

    return true;
}

bool CLR_DBG_Debugger::Monitor_Ping(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    bool fStopOnBoot = true;

#if !defined(BUILD_RTM) && CONFIG_NF_TRACE_TO_STDIO
    CLR_Debug::Printf("CLR_DBG_Debugger::Monitor_Ping...\r\n");
#endif
    //
    // There's someone on the other side!!
    //
    CLR_EE_DBG_SET(Enabled);

    if ((msg->m_header.m_flags & WP_Flags_c_Reply) == 0)
    {
        Monitor_Ping_Reply cmdReply;
        auto *cmd = (Monitor_Ping_Command *)msg->m_payload;

        // default is to stop the debugger (backwards compatibility)
        fStopOnBoot = (cmd != nullptr) && (cmd->Flags & Monitor_Ping_c_Ping_DbgFlag_Stop);

        cmdReply.Source = Monitor_Ping_c_Ping_Source_NanoCLR;

        // now fill in the flags
        cmdReply.Flags = CLR_EE_DBG_IS(StateProgramExited) != 0 ? Monitor_Ping_c_Ping_DbgFlag_AppExit : 0;

#if CONFIG_NF_WP_ENABLE_CRC32
        cmdReply.Flags |= Monitor_Ping_c_Ping_WPFlag_SupportsCRC32;
#endif

        // Wire Protocol packet size
#if (WP_PACKET_SIZE == 512)
        cmdReply.Flags |= Monitor_Ping_c_PacketSize_0512;
#elif (WP_PACKET_SIZE == 256)
        cmdReply.Flags |= Monitor_Ping_c_PacketSize_0256;
#elif (WP_PACKET_SIZE == 128)
        cmdReply.Flags |= Monitor_Ping_c_PacketSize_0128;
#elif (WP_PACKET_SIZE == 1024)
        cmdReply.Flags |= Monitor_Ping_c_PacketSize_1024;
#endif

        // capability flags
#if CONFIG_NF_FEATURE_HAS_MCUBOOT
        // MCUboot target: MCUboot is the bootloader
        cmdReply.Flags |= Monitor_Ping_c_HasMCUboot;

        // report MCUBOOT_HEADER_SIZE so the debugger can compose a valid image around deployments
#if (MCUBOOT_HEADER_SIZE == 0x200)
        cmdReply.Flags |= Monitor_Ping_c_HeaderSize_0x200;
#elif (MCUBOOT_HEADER_SIZE == 0x400)
        cmdReply.Flags |= Monitor_Ping_c_HeaderSize_0x400;
#elif (MCUBOOT_HEADER_SIZE == 0x800)
        cmdReply.Flags |= Monitor_Ping_c_HeaderSize_0x800;
#elif (MCUBOOT_HEADER_SIZE == 0x1000)
        cmdReply.Flags |= Monitor_Ping_c_HeaderSize_0x1000;
#else
#error "MCUBOOT_HEADER_SIZE value is not reportable over Wire Protocol; add a Monitor_Ping_c_HeaderSize_* flag for it."
#endif
#else
        if (::Target_HasNanoBooter())
        {
            cmdReply.Flags |= Monitor_Ping_c_HasNanoBooter;
        }

        if (::Target_HasProprietaryBooter())
        {
            cmdReply.Flags |= Monitor_Ping_c_HasProprietaryBooter;
        }
#endif

        if (::Target_ConfigUpdateRequiresErase())
        {
            cmdReply.Flags |= Monitor_Ping_c_ConfigBlockRequiresErase;
        }

        // done, send reply
        WP_ReplyToCommand(msg, true, false, &cmdReply, sizeof(cmdReply));
    }
    else
    {
        auto *pingReply = (Monitor_Ping_Reply *)msg->m_payload;

        // default is to stop the debugger (backwards compatibility)
        fStopOnBoot = (pingReply != nullptr) && (pingReply->Flags & Monitor_Ping_c_Ping_DbgFlag_Stop);

        // done, send reply
        WP_ReplyToCommand(msg, true, false, nullptr, 0);
    }

    if (CLR_EE_DBG_IS_MASK(StateInitialize, StateMask))
    {
        if (fStopOnBoot)
        {
            CLR_EE_DBG_SET(Stopped);
        }
        else
        {
            CLR_EE_DBG_CLR(Stopped);
        }
    }

    ::Events_Set(SYSTEM_EVENT_FLAG_DEBUGGER_ACTIVITY);

    return true;
}

bool CLR_DBG_Debugger::Monitor_FlashSectorMap(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    BlockStorageDevice *storageDevices = nullptr;
    BlockStorageDevice *device = nullptr;
    DeviceBlockInfo *devicesBlockInfos = nullptr;
    Flash_BlockRegionInfo *pData = nullptr;
    bool success = false;
    unsigned int rangeCount = 0;
    unsigned int rangeIndex = 0;
    uint32_t size = 0;

    if ((msg->m_header.m_flags & WP_Flags_c_Reply) == 0)
    {
        // get the number of available block storage devices
        unsigned int numDevices = BlockStorageList_GetNumDevices();

        // get an array of pointer to all the storage devices in the list and then request the device info
        storageDevices = (BlockStorageDevice *)platform_malloc(numDevices * sizeof(BlockStorageDevice));
        if (storageDevices == nullptr)
        {
            // allocation failed
            goto cmd_executed;
        }

        devicesBlockInfos = (DeviceBlockInfo *)platform_malloc(numDevices * sizeof(DeviceBlockInfo));
        if (devicesBlockInfos == nullptr)
        {
            // allocation failed
            goto cmd_executed;
        }

        // clear memory
        memset(storageDevices, 0, numDevices * sizeof(BlockStorageDevice));
        memset(devicesBlockInfos, 0, numDevices * sizeof(DeviceBlockInfo));

        for (unsigned int i = 0; i < numDevices; i++)
        {
            if (i == 0)
            {
                storageDevices[i] = *BlockStorageList_GetFirstDevice();
            }
            else
            {
                storageDevices[i] = *BlockStorageList_GetNextDevice(&storageDevices[i - 1]);
            }

            // sanity check
            device = &storageDevices[i];
            if (device == nullptr)
            {
                // failed
                goto cmd_executed;
            }

            devicesBlockInfos[i] = *BlockStorageDevice_GetDeviceInfo(&storageDevices[i]);
        }

        for (int cnt = 0; cnt < 2; cnt++)
        {
            if (cnt == 1)
            {
                size = rangeCount * sizeof(struct Flash_BlockRegionInfo);

                pData = (Flash_BlockRegionInfo *)platform_malloc(size);

                if (pData == nullptr)
                {
                    goto cmd_executed;
                }

                // clear memory
                memset(pData, 0, size);
            }

            for (unsigned int i = 0; i < numDevices; i++)
            {
                for (unsigned int j = 0; j < devicesBlockInfos[i].NumRegions; j++)
                {
                    const BlockRegionInfo *pRegion = &devicesBlockInfos[i].Regions[j];

                    for (unsigned int k = 0; k < pRegion->NumBlockRanges; k++)
                    {

                        if (cnt == 0)
                        {
                            rangeCount++;
                        }
                        else
                        {
                            pData[rangeIndex].StartAddress =
                                BlockRegionInfo_BlockAddress(pRegion, pRegion->BlockRanges[k].StartBlock);
                            pData[rangeIndex].NumBlocks = BlockRange_GetBlockCount(pRegion->BlockRanges[k]);
                            pData[rangeIndex].BytesPerBlock = pRegion->BytesPerBlock;
                            pData[rangeIndex].Flags = pRegion->BlockRanges[k].RangeType & BlockRange_USAGE_MASK;
                            // add the media attributes to the flags
                            pData[rangeIndex].Flags |= pRegion->Attributes & BlockRegionAttributes_MASK;

                            rangeIndex++;
                        }
                    }
                }
            }

            // done here
            success = true;
        }
    }

cmd_executed:
    WP_ReplyToCommand(msg, success, false, (void *)pData, size);

    // free memory, when needed
    if (pData)
    {
        platform_free(pData);
    }

    if (storageDevices)
    {
        platform_free(storageDevices);
    }

    if (devicesBlockInfos)
    {
        platform_free(devicesBlockInfos);
    }

    return true;
}

bool CLR_DBG_Debugger::Monitor_TargetInfo(WP_Message *msg)
{
    Monitor_TargetInfo_Reply cmdReply;

    bool fOK = (bool)nanoBooter_GetTargetInfo(&cmdReply.m_TargetInfo) == true;

    WP_ReplyToCommand(msg, fOK, false, &cmdReply, sizeof(Monitor_TargetInfo_Reply));

    return true;
}

//--//

bool CLR_DBG_Debugger::CheckPermission(ByteAddress address, int mode)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    bool hasPermission = false;
    unsigned int regionIndex, rangeIndex;

    BlockStorageDevice_FindRegionFromAddress(m_deploymentStorageDevice, address, &regionIndex, &rangeIndex);
    const BlockRange &range =
        BlockStorageDevice_GetDeviceInfo(m_deploymentStorageDevice)->Regions[regionIndex].BlockRanges[rangeIndex];

    switch (mode)
    {
        case AccessMemory_Check:
            // a CRC of a small range reveals its content, so the configuration region can't be checked either
            hasPermission = !BlockRange_IsConfig(range);
            break;
        case AccessMemory_Read:
            // the configuration region can't be read: it holds certificates, private keys and passwords
            // configuration blocks are managed with Monitor_ConfigurationOperation
            switch (range.RangeType)
            {
                // fall through
                case BlockRange_BLOCKTYPE_BOOTSTRAP:
                case BlockRange_BLOCKTYPE_DIRTYBIT:
                case BlockRange_BLOCKTYPE_FILESYSTEM:
                case BlockRange_BLOCKTYPE_STORAGE_A:
                case BlockRange_BLOCKTYPE_STORAGE_B:
                case BlockRange_BLOCKTYPE_SIMPLE_A:
                case BlockRange_BLOCKTYPE_SIMPLE_B:
                case BlockRange_BLOCKTYPE_UPDATE:

                    hasPermission = true;
                    break;
            }
            break;
        case AccessMemory_Write:
            if (BlockRange_IsDeployment(range))
            {
                hasPermission = true;
            }
            else if (BlockRange_IsConfig(range))
            {
                // configuration blocks are managed with Monitor_ConfigurationOperation
                hasPermission = false;
            }
            else
            {
                hasPermission = DebuggerPort_IsUsingSsl(HalSystemConfig.DebuggerPort) == true;
            }
            break;
        case AccessMemory_Erase:
            switch (range.RangeType)
            {
                case BlockRange_BLOCKTYPE_DEPLOYMENT:
                case BlockRange_BLOCKTYPE_FILESYSTEM:
                case BlockRange_BLOCKTYPE_STORAGE_A:
                case BlockRange_BLOCKTYPE_STORAGE_B:
                case BlockRange_BLOCKTYPE_SIMPLE_A:
                case BlockRange_BLOCKTYPE_SIMPLE_B:
                case BlockRange_BLOCKTYPE_UPDATE:
                    hasPermission = true;
                    break;
            }
            break;
        default:
            hasPermission = false;
            break;
    }

    return hasPermission;
}

void CLR_DBG_Debugger::AccessMemory(
    uint32_t location,
    uint32_t lengthInBytes,
    uint8_t *buf,
    uint32_t mode,
    uint32_t *errorCode)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    bool proceed = false;

    // reset error code
    *errorCode = AccessMemoryErrorCode_RequestedOperationFailed;

    //--//
    unsigned int iRegion, iRange;
    uint32_t crc32 = 0;

    if (BlockStorageDevice_FindRegionFromAddress(m_deploymentStorageDevice, location, &iRegion, &iRange))
    {
        const DeviceBlockInfo *deviceInfo = BlockStorageDevice_GetDeviceInfo(m_deploymentStorageDevice);

        // start from the block where the sector sits.
        ByteAddress accessAddress = location;

        uint8_t *bufPtr = buf;
        signed int accessLenInBytes = lengthInBytes;
        bool isMemoryMapped;
        signed int blockOffset =
            BlockRegionInfo_OffsetFromBlock(((BlockRegionInfo *)(&deviceInfo->Regions[iRegion])), accessAddress);

        for (; iRegion < deviceInfo->NumRegions; iRegion++)
        {
            const BlockRegionInfo *pRegion = &deviceInfo->Regions[iRegion];

            unsigned int blockIndex = BlockRegionInfo_BlockIndexFromAddress(pRegion, accessAddress);
            unsigned int accessMaxLength = pRegion->BytesPerBlock - blockOffset;

            blockOffset = 0;

            for (; blockIndex < pRegion->NumBlocks; blockIndex++)
            {
                // accessMaxLength =the current largest number of bytes can be read from the block from the address to
                // its block boundary.
                unsigned int NumOfBytes = __min(accessMaxLength, (unsigned int)accessLenInBytes);

                accessMaxLength = pRegion->BytesPerBlock;

                if (blockIndex > pRegion->BlockRanges[iRange].EndBlock)
                {
                    iRange++;

                    if (iRange >= pRegion->NumBlockRanges)
                    {
                        ASSERT(false);
                        break;
                    }
                }

                // since AccessMemory_Check is always true and will not break from here, no need to check
                // AccessMemory_Check to free memory.
                if (!CheckPermission(accessAddress, mode))
                {
                    // Permission check failed

                    // set error code
                    *errorCode = AccessMemoryErrorCode_PermissionDenied;

                    // done here
                    return;
                }

                switch (mode)
                {
                    case AccessMemory_Check:
                    case AccessMemory_Read:

                        // command execute
                        proceed = true;

                        if (deviceInfo->Attribute & MediaAttribute_SupportsXIP)
                        {
                            // memory block support XIP, OK to read directly from address
                            if (mode == AccessMemory_Check)
                            {
                                // compute CRC32 of the memory segment
                                crc32 = SUPPORT_ComputeCRC((const void *)(uintptr_t)accessAddress, NumOfBytes, crc32);
                                *(CLR_DBG_Commands_Monitor_CheckMemory_Reply *)buf = crc32;
                            }
                            else
                            {
                                // copy memory segment to buffer
                                memcpy((unsigned char *)bufPtr, (const void *)(uintptr_t)accessAddress, NumOfBytes);
                            }
                        }
                        else
                        {
                            // no XIP, need to figure out the best way to read storage block
                            isMemoryMapped = pRegion->Attributes & BlockRegionAttribute_MemoryMapped;

                            if (isMemoryMapped)
                            {
                                // memory mapped region, get mapped address for read
                                BlockStorageDevice_GetMemoryMappedAddress(
                                    m_deploymentStorageDevice,
                                    iRegion,
                                    iRange,
                                    &accessAddress);
                            }

                            if (mode == AccessMemory_Check && !isMemoryMapped)
                            {
                                // allocate buffer large enough to read the block
                                // for READ memory access, the buffer has already been allocated in the caller
                                bufPtr = (unsigned char *)platform_malloc(lengthInBytes);

                                if (!bufPtr)
                                {
                                    // Failed to allocate data buffer

                                    // set error code
                                    *errorCode = AccessMemoryErrorCode_FailedToAllocateReadBuffer;

                                    // done here
                                    return;
                                }
                            }

                            if (!isMemoryMapped)
                            {
                                // read block from storage
                                proceed = BlockStorageDevice_Read(
                                    m_deploymentStorageDevice,
                                    accessAddress,
                                    NumOfBytes,
                                    (unsigned char *)bufPtr);
                            }

                            if (mode == AccessMemory_Read && isMemoryMapped)
                            {
                                // copy memory segment to buffer
                                memcpy((unsigned char *)bufPtr, (const void *)(uintptr_t)accessAddress, NumOfBytes);

                                // done here
                                return;
                            }

                            if (isMemoryMapped)
                            {
                                // adjust buffer pointer to match access address
                                bufPtr = (unsigned char *)(uintptr_t)accessAddress;
                            }

                            // compute CRC32 of the memory segment
                            crc32 = SUPPORT_ComputeCRC((const void *)bufPtr, NumOfBytes, crc32);
                            *(CLR_DBG_Commands_Monitor_CheckMemory_Reply *)buf = crc32;

                            // free buffer if allocated
                            if (!isMemoryMapped)
                            {
                                platform_free(bufPtr);
                            }
                        }
                        break;

                    case AccessMemory_Write:
                        proceed = BlockStorageDevice_Write(
                            m_deploymentStorageDevice,
                            accessAddress,
                            NumOfBytes,
                            (unsigned char *)bufPtr,
                            false);
                        break;

                    case AccessMemory_Erase:
                        if (BlockStorageDevice_IsBlockErased(m_deploymentStorageDevice, accessAddress, NumOfBytes))
                        {
                            // block is already erased, we are good
                            proceed = true;
                        }
                        else
                        {
                            // need to erase block
                            proceed = BlockStorageDevice_EraseBlock(m_deploymentStorageDevice, accessAddress);
                        }
                        break;

                    default:
                        break;
                }

                if (!proceed)
                {
                    return;
                }

                accessLenInBytes -= NumOfBytes;

                if (accessLenInBytes <= 0)
                {
                    break;
                }

                bufPtr += NumOfBytes;
                accessAddress += NumOfBytes;
            }

            blockIndex = 0;
            iRange = 0;

            if ((accessLenInBytes <= 0) || (!proceed))
            {
                break;
            }
        }
    }
    else
    {
        //--// RAM write
        ByteAddress sectAddr = location;

#if defined(VIRTUAL_DEVICE)

        proceed = false;
        void *temp;
        temp = (void *)(uintptr_t)sectAddr;

        switch (mode)
        {
            case AccessMemory_Check:
                break;

            case AccessMemory_Read:
                proceed = IsBadReadPtr(temp, lengthInBytes) == false;
                break;

            case AccessMemory_Write:
                proceed = IsBadWritePtr(temp, lengthInBytes) == false;
                break;
        }

        if (proceed)
#else

        unsigned int sectAddrEnd = sectAddr + lengthInBytes;
        unsigned int ramStartAddress = HalSystemConfig.RAM1.Base;
        unsigned int ramEndAddress = ramStartAddress + HalSystemConfig.RAM1.Size;

        if ((sectAddr < ramStartAddress) || (sectAddr >= ramEndAddress) || (sectAddrEnd > ramEndAddress))
        {
            // Invalid address and range
            return;
        }
        else
#endif
        {
            switch (mode)
            {
                case AccessMemory_Check:
                    break;

                case AccessMemory_Read:
                    memcpy(buf, (const void *)(uintptr_t)sectAddr, lengthInBytes);
                    break;

                case AccessMemory_Write:
                    unsigned char *memPtr;
                    memPtr = (unsigned char *)(uintptr_t)sectAddr;
                    memcpy(memPtr, buf, lengthInBytes);
                    break;

                case AccessMemory_Erase:
                    memPtr = (unsigned char *)(uintptr_t)sectAddr;
                    if (lengthInBytes != 0)
                        memset(memPtr, 0xFF, lengthInBytes);
                    break;

                default:
                    break;
            }
        }
    }

    *errorCode = AccessMemoryErrorCode_NoError;
}

bool CLR_DBG_Debugger::Monitor_ReadMemory(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands_Monitor_ReadMemory *)msg->m_payload;
    uint8_t *buffer;
    uint32_t errorCode;

    uint32_t allocationSize = 0;
    uint32_t len = cmd->length;

    // adjust length, if bigger than the WP packet size
    if (len > WP_PACKET_SIZE)
    {
        len = WP_PACKET_SIZE;
    }

    // start computing allocation size, fist the ErrorCode field...
    allocationSize = sizeof(uint32_t);
    // ... and the buffer
    allocationSize += len;

    // allocate memory
    buffer = (uint8_t *)platform_malloc(allocationSize);

    // sanity check
    if (buffer != nullptr)
    {
        // clear allocated memory
        memset(buffer, 0, allocationSize);

        g_CLR_DBG_Debugger->AccessMemory(cmd->address, len, (buffer + sizeof(uint32_t)), AccessMemory_Read, &errorCode);

        // the reply starts with the error code, so a refused read isn't taken as data
        memcpy(buffer, &errorCode, sizeof(uint32_t));

        if (errorCode != AccessMemoryErrorCode_NoError)
        {
            // don't send back anything that may have been copied before the failure
            memset(buffer + sizeof(uint32_t), 0, len);
        }

        WP_ReplyToCommand(msg, true, false, buffer, allocationSize);

        // free allocated memory
        platform_free(buffer);

        // done here
        return true;
    }

    return false;
}

bool CLR_DBG_Debugger::Monitor_WriteMemory(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_DBG_Commands_Monitor_WriteMemory *cmd = (CLR_DBG_Commands_Monitor_WriteMemory *)msg->m_payload;
    CLR_DBG_Commands_Monitor_WriteMemory_Reply cmdReply;
    uint32_t errorCode;

    // command reply is to be loaded with the error code and sent back to the caller
    g_CLR_DBG_Debugger->AccessMemory(cmd->address, cmd->length, cmd->data, AccessMemory_Write, &errorCode);

    // copy over the error code to the command reply
    cmdReply = errorCode;

    // the execution of this command is always successful, and the reply carries the error code
    WP_ReplyToCommand(msg, true, false, &cmdReply, sizeof(cmdReply));

    return true;
}

bool CLR_DBG_Debugger::Monitor_CheckMemory(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_DBG_Commands_Monitor_CheckMemory *cmd = (CLR_DBG_Commands_Monitor_CheckMemory *)msg->m_payload;
    CLR_DBG_Commands_Monitor_CheckMemory_Reply cmdReply;
    uint32_t errorCode;

    // access memory execution will load the command reply with the error code
    g_CLR_DBG_Debugger
        ->AccessMemory(cmd->address, cmd->length, (unsigned char *)&cmdReply, AccessMemory_Check, &errorCode);

    // the execution of this command will fail if there is an error code, never the less, the error code is returned to
    // the caller
    WP_ReplyToCommand(msg, errorCode == AccessMemoryErrorCode_NoError, false, &cmdReply, sizeof(cmdReply));

    return true;
}

bool CLR_DBG_Debugger::Monitor_EraseMemory(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    (void)msg;

    CLR_DBG_Commands_Monitor_EraseMemory *cmd = (CLR_DBG_Commands_Monitor_EraseMemory *)msg->m_payload;
    CLR_DBG_Commands_Monitor_EraseMemory_Reply cmdReply;
    uint32_t errorCode;

    // command reply is to be loaded with the error code and sent back to the caller
    g_CLR_DBG_Debugger->AccessMemory(cmd->address, cmd->length, NULL, AccessMemory_Erase, &errorCode);

    // copy over the error code to the command reply
    cmdReply = errorCode;

    // the execution of this command is always successful, and the reply carries the error code
    WP_ReplyToCommand(msg, true, false, &cmdReply, sizeof(cmdReply));

    return true;
}

bool CLR_DBG_Debugger::Monitor_Execute(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Monitor_Execute *)msg->m_payload;

#if defined(BUILD_RTM)
    if (!DebuggerPort_IsUsingSsl(HalSystemConfig.DebuggerPort))
        return false;
#endif

    WP_ReplyToCommand(msg, true, false, nullptr, 0);

    ((void (*)())(size_t)cmd->m_address)();

    return true;
}

bool CLR_DBG_Debugger::Monitor_Reboot(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    bool success = true;

    auto *cmd = (CLR_DBG_Commands::Monitor_Reboot *)msg->m_payload;

    if (CLR_DBG_Commands::Monitor_Reboot::c_EnterNanoBooter ==
        (cmd->m_flags & CLR_DBG_Commands::Monitor_Reboot::c_EnterNanoBooter))
    {
        success = RequestToLaunchNanoBooter(0);
    }
    else if (
        CLR_DBG_Commands::Monitor_Reboot::c_EnterMcubootSerial ==
        (cmd->m_flags & CLR_DBG_Commands::Monitor_Reboot::c_EnterMcubootSerial))
    {
        success = RequestToLaunchNanoBooter(0);
    }
    else if (
        CLR_DBG_Commands::Monitor_Reboot::c_EnterProprietaryBooter ==
        (cmd->m_flags & CLR_DBG_Commands::Monitor_Reboot::c_EnterProprietaryBooter))
    {
        success = RequestToLaunchProprietaryBootloader();
    }

    WP_ReplyToCommand(msg, success, false, nullptr, 0);

    // on success, apply reboot options and set reboot pending flag
    if (success)
    {
        WP_Transport_Flush();

        g_CLR_RT_ExecutionEngine.m_iReboot_Options = cmd->m_flags;

        CLR_EE_DBG_SET(RebootPending);

        ::Events_Set(SYSTEM_EVENT_FLAG_DEBUGGER_ACTIVITY);
    }

    return true;
}

bool CLR_DBG_Debugger::Monitor_MemoryMap(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    MemoryMap_Range map[2];

    map[0].m_address = HalSystemConfig.RAM1.Base;
    map[0].m_length = HalSystemConfig.RAM1.Size;
    map[0].m_flags = Monitor_MemoryMap_c_RAM;

    map[1].m_address = HalSystemConfig.FLASH1.Base;
    map[1].m_length = HalSystemConfig.FLASH1.Size;
    map[1].m_flags = Monitor_MemoryMap_c_FLASH;

    WP_ReplyToCommand(msg, true, false, map, sizeof(map));

    return true;
}

bool CLR_DBG_Debugger::Monitor_DeploymentMap(WP_Message *msg)
{
    (void)msg;

    WP_ReplyToCommand(msg, true, false, nullptr, 0);

    return true;
}

bool CLR_DBG_Debugger::Monitor_QueryConfiguration(WP_Message *message)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    // include handling of configuration block only if feature is available
#if CONFIG_NF_FEATURE_HAS_CONFIG_BLOCK

    Monitor_QueryConfiguration_Command *cmd = (Monitor_QueryConfiguration_Command *)message->m_payload;
    uint32_t sizeOfBlock;
    uint8_t *configurationBlock;
    bool found;

    ///////////////////////////////////////////////////////////////////////////////////////
    // certificates (and the private keys in the device certificates) can't be read back //
    ///////////////////////////////////////////////////////////////////////////////////////
    switch ((DeviceConfigurationOption)cmd->Configuration)
    {
        case DeviceConfigurationOption_Network:
            sizeOfBlock = sizeof(HAL_Configuration_NetworkInterface);
            break;

        case DeviceConfigurationOption_Wireless80211Network:
            sizeOfBlock = sizeof(HAL_Configuration_Wireless80211);
            break;

        case DeviceConfigurationOption_WirelessNetworkAP:
            sizeOfBlock = sizeof(HAL_Configuration_WirelessAP);
            break;

        default:
            return false;
    }

    configurationBlock = (uint8_t *)platform_malloc(sizeOfBlock);

    if (configurationBlock == nullptr)
    {
        return false;
    }

    memset(configurationBlock, 0, sizeOfBlock);

    found = ConfigurationManager_GetConfigurationBlock(
        configurationBlock,
        (DeviceConfigurationOption)cmd->Configuration,
        cmd->BlockIndex);

    if (found)
    {
        //////////////////////////////////
        // passwords can't be read back //
        //////////////////////////////////
        if ((DeviceConfigurationOption)cmd->Configuration == DeviceConfigurationOption_Wireless80211Network)
        {
            memset(
                ((HAL_Configuration_Wireless80211 *)configurationBlock)->Password,
                0,
                sizeof(((HAL_Configuration_Wireless80211 *)configurationBlock)->Password));
        }
        else if ((DeviceConfigurationOption)cmd->Configuration == DeviceConfigurationOption_WirelessNetworkAP)
        {
            memset(
                ((HAL_Configuration_WirelessAP *)configurationBlock)->Password,
                0,
                sizeof(((HAL_Configuration_WirelessAP *)configurationBlock)->Password));
        }

        WP_ReplyToCommand(message, true, false, configurationBlock, sizeOfBlock);
    }

    // clear the block, it may hold a password
    memset(configurationBlock, 0, sizeOfBlock);
    platform_free(configurationBlock);

    return found;

#else

    (void)message;

    // got here, something wrong
    return false;

#endif // CONFIG_NF_FEATURE_HAS_CONFIG_BLOCK
}

bool CLR_DBG_Debugger::Monitor_ConfigurationInfo(WP_Message *message)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    Monitor_ConfigurationInfo_Reply cmdReply;
    HAL_ConfigurationBlockInfo blockInfo;
    uint32_t totalSize;
    uint32_t freeSize;
    uint32_t flags;

    memset(&cmdReply, 0, sizeof(cmdReply));

    cmdReply.Version = CONFIGURATION_STORAGE_API_VERSION;

    ConfigurationManager_GetStorageInfo(&totalSize, &freeSize, &flags);

    cmdReply.TotalSize = totalSize;
    cmdReply.FreeSize = freeSize;
    cmdReply.Flags = flags;

    cmdReply.BlockInfoCount = MONITOR_CONFIGURATION_INFO_BLOCK_TYPES;

    for (uint32_t i = 0; i < MONITOR_CONFIGURATION_INFO_BLOCK_TYPES; i++)
    {
        DeviceConfigurationOption configuration = (DeviceConfigurationOption)(i + 1);

        ConfigurationManager_GetBlockInfo(configuration, &blockInfo);

        cmdReply.Blocks[i].Configuration = (uint8_t)configuration;
        cmdReply.Blocks[i].Count = (uint8_t)ConfigurationManager_GetBlockCount(configuration);
        cmdReply.Blocks[i].MaxCount = blockInfo.MaxCount;
        cmdReply.Blocks[i].Flags = blockInfo.Flags;
        cmdReply.Blocks[i].MaxBlockSize = blockInfo.MaxBlockSize;
    }

    WP_ReplyToCommand(message, true, false, &cmdReply, sizeof(cmdReply));

    return true;
}

bool CLR_DBG_Debugger::Monitor_ConfigurationOperation(WP_Message *message)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    Monitor_ConfigurationOperation_Command *cmd = (Monitor_ConfigurationOperation_Command *)message->m_payload;
    Monitor_ConfigurationOperation_Reply cmdReply;
    uint32_t blockIndex;
    uint32_t id;
    uint32_t count;

    // sanity check
    if (message->m_header.m_size < offsetof(Monitor_ConfigurationOperation_Command, Data) ||
        cmd->Length > message->m_header.m_size - offsetof(Monitor_ConfigurationOperation_Command, Data))
    {
        return false;
    }

    cmdReply.ErrorCode = ConfigurationManager_ProcessConfigurationOperationChunk(
        (ConfigurationOperation)cmd->Operation,
        (DeviceConfigurationOption)cmd->Configuration,
        cmd->BlockIndex,
        cmd->Flags,
        cmd->TotalLength,
        cmd->Offset,
        cmd->Data,
        cmd->Length,
        &blockIndex,
        &id,
        &count);

    cmdReply.BlockIndex = blockIndex;
    cmdReply.Id = id;
    cmdReply.Count = count;

#if CONFIG_NF_WP_CHANNEL_NETWORK
    if (cmd->Configuration == DeviceConfigurationOption_WPAuthToken &&
        cmdReply.ErrorCode == ConfigurationOperationError_Success)
    {
        // the authentication token changed, it applies from now on
        WP_Network_ReloadAuthToken();
    }
#endif

    WP_ReplyToCommand(message, true, false, &cmdReply, sizeof(cmdReply));

    return true;
}

bool CLR_DBG_Debugger::Monitor_StorageOperation(WP_Message *message)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

#if CONFIG_NF_FEATURE_HAS_ACCESSIBLE_STORAGE

    Monitor_StorageOperation_Command *cmd = (Monitor_StorageOperation_Command *)message->m_payload;
    Monitor_StorageOperation_Reply cmdReply;

    cmdReply.ErrorCode = HAL_StorageOperation(cmd->Operation, cmd->DataLength, cmd->Offset, cmd->Data);

    WP_ReplyToCommand(message, true, false, &cmdReply, sizeof(cmdReply));

    return true;

#endif

    (void)message;
    return false;
}

//--//

bool CLR_DBG_Debugger::Debugging_Execution_BasePtr(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_DBG_Commands::Debugging_Execution_BasePtr::Reply cmdReply;

    cmdReply.m_EE = (CLR_UINT32)(size_t)&g_CLR_RT_ExecutionEngine;

    WP_ReplyToCommand(msg, true, false, &cmdReply, sizeof(CLR_DBG_Commands::Debugging_Execution_BasePtr::Reply));

    return true;
}

bool CLR_DBG_Debugger::Debugging_Execution_ChangeConditions(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Execution_ChangeConditions *)msg->m_payload;

    // save current value
    int32_t newConditions = g_CLR_RT_ExecutionEngine.m_iDebugger_Conditions;

    // apply received flags
    newConditions |= cmd->FlagsToSet;
    newConditions &= ~cmd->FlagsToReset;

    // send confirmation reply
    if ((msg->m_header.m_flags & WP_Flags_c_NonCritical) == 0)
    {
        CLR_DBG_Commands::Debugging_Execution_ChangeConditions::Reply cmdReply;

        cmdReply.CurrentState = (CLR_UINT32)newConditions;

        WP_ReplyToCommand(
            msg,
            true,
            false,
            &cmdReply,
            sizeof(CLR_DBG_Commands::Debugging_Execution_ChangeConditions::Reply));
    }

    // if there is anything to change, apply the changes
    if (cmd->FlagsToSet || cmd->FlagsToReset)
    {
        // update conditions
        g_CLR_RT_ExecutionEngine.m_iDebugger_Conditions = newConditions;

#if CONFIG_NF_FEATURE_HAS_MCUBOOT
        // a debug session would be cut short by the deployment confirmation watchdog
        if (newConditions & CLR_RT_ExecutionEngine::c_fDebugger_SourceLevelDebugging)
        {
            nf_mcuboot_deploy_watchdog_cancel();
        }
#endif

        // fire event with update on debugger activity
        ::Events_Set(SYSTEM_EVENT_FLAG_DEBUGGER_ACTIVITY);
    }

    return true;
}

//--//

static void GetClrReleaseInfo(CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::ClrInfo &clrInfo)
{
    NFReleaseInfo::Init(
        clrInfo.m_clrReleaseInfo,
        VERSION_MAJOR,
        VERSION_MINOR,
        VERSION_BUILD,
        VERSION_REVISION,
        OEMSYSTEMINFOSTRING,
        ARRAYSIZE(OEMSYSTEMINFOSTRING),
        TARGETNAMESTRING,
        ARRAYSIZE(TARGETNAMESTRING),
        PLATFORMNAMESTRING,
        ARRAYSIZE(PLATFORMNAMESTRING));

    if (g_CLR_RT_TypeSystem.m_assemblyMscorlib && g_CLR_RT_TypeSystem.m_assemblyMscorlib->header)
    {
        const CLR_RECORD_VERSION *mscorlibVer = &(g_CLR_RT_TypeSystem.m_assemblyMscorlib->header->version);
        NFVersion::Init(
            clrInfo.m_TargetFrameworkVersion,
            mscorlibVer->majorVersion,
            mscorlibVer->minorVersion,
            mscorlibVer->buildNumber,
            mscorlibVer->revisionNumber);
    }
    else
    {
        NFVersion::Init(clrInfo.m_TargetFrameworkVersion, 0, 0, 0, 0);
    }
}

static bool GetInteropNativeAssemblies(uint8_t *&data, uint32_t *size, uint32_t startIndex, uint32_t count)
{
    uint32_t index = 0;

    CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::NativeAssemblyDetails *interopNativeAssemblies;

    // sanity checks on the requested size
    // - if 0, adjust to the assemblies count to make the execution backwards compatible
    // - trim if over the available assembly count
    // (max possible page size is 255)
    if (startIndex == 0 && count == 0)
    {
        // adjust to the assemblies count to make the execution backwards compatible
        count = g_CLR_InteropAssembliesCount;
    }
    else if (count > 255 || count + startIndex > g_CLR_InteropAssembliesCount)
    {
        // adjust to the assemblies count so it doesn't overflow
        count = g_CLR_InteropAssembliesCount - startIndex;
    }

    // set buffer size which matches the allocation size
    *size = (sizeof(CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::NativeAssemblyDetails) * count);

    // alloc buffer to hold the requested number of assemblies
    data = (uint8_t *)platform_malloc(*size);

    // check for malloc failure
    if (data == nullptr)
    {
        return false;
    }

    // copy pointer to ease handling ahead
    interopNativeAssemblies = (CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::NativeAssemblyDetails *)data;

    // clear buffer memory
    memset(interopNativeAssemblies, 0, *size);

    // fill the array
    for (uint32_t i = 0; i < g_CLR_InteropAssembliesCount; i++)
    {
        // check if the assembly at this position it's on the requested range
        if (i >= startIndex && i < (startIndex + count))
        {
            interopNativeAssemblies[index].ContractHash = g_CLR_InteropAssembliesNativeData[i]->m_contractHash;
            hal_strcpy_s(
                (char *)interopNativeAssemblies[index].AssemblyName,
                ARRAYSIZE(interopNativeAssemblies[index].AssemblyName),
                g_CLR_InteropAssembliesNativeData[i]->m_szAssemblyName);

            index++;
        }
    }

    return true;
}

//--//

bool CLR_DBG_Debugger::Debugging_Execution_QueryCLRCapabilities(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities *)msg->m_payload;

    CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::ReplyUnion reply;
    reply.u_capsFlags = 0;

    CLR_UINT8 *data = nullptr;
    uint32_t size = 0;
    bool fSuccess = true;
    bool freeAllocFlag = false;
    uint32_t startIndex = 0;
    uint32_t count = 0xFF;

    // set the compiler info string here
#if defined(__GNUC__)
#define COMPILER_INFO "GNU ARM GCC"
    const size_t len = MIN(sizeof(COMPILER_INFO), sizeof(reply.u_SoftwareVersion.CompilerInfo) - 1);
#else
#define COMPILER_INFO "UNKNOWN"
    const size_t len = 0;
#endif

    memset(&reply, 0, sizeof(reply));

    // need to mask the command to get only the lower byte with the command code
    uint32_t cmdCode = 0x000000FF & cmd->m_cmd;

    switch (cmdCode)
    {
        case CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags:

#if !defined(NANOCLR_EMULATED_FLOATINGPOINT)
            reply.u_capsFlags |=
                CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags_FloatingPoint;
#endif

            reply.u_capsFlags |=
                CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags_ExceptionFilters;

            // the current version ONLY suports incremental deployment
            reply.u_capsFlags |=
                CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags_IncrementalDeployment;

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
            reply.u_capsFlags |=
                CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags_SourceLevelDebugging;

            reply.u_capsFlags |=
                CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags_ThreadCreateEx;
#endif

#if defined(NANOCLR_PROFILE_NEW)
            reply.u_capsFlags |=
                CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags_Profiling;
#if defined(NANOCLR_PROFILE_NEW_CALLS)
            reply.u_capsFlags |=
                CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags_Profiling_Calls;
#endif
#if defined(NANOCLR_PROFILE_NEW_ALLOCATIONS)
            reply.u_capsFlags |=
                CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags_Profiling_Allocations;
#endif
#endif

#if defined(NANOCLR_APPDOMAINS)
            reply.u_capsFlags |=
                CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags_AppDomains;
#endif

            if (CPU_IsSoftRebootSupported())
            {
                reply.u_capsFlags |=
                    CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags_SoftReboot;
            }

            if (::Target_ConfigUpdateRequiresErase())
            {
                reply.u_capsFlags |= CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::
                    c_CapabilityFlags_ConfigBlockRequiresErase;
            }

#if CONFIG_NF_TARGET_HAS_NANOBOOTER
            if (::Target_HasNanoBooter())
            {
                reply.u_capsFlags |=
                    CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags_HasNanoBooter;
            }
#endif

            if (::Target_CanChangeMacAddress())
            {
                reply.u_capsFlags |=
                    CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags_CanChangeMacAddress;
            }

            reply.u_capsFlags |=
                (::GetPlatformCapabilities() &
                 CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags_PlatformCapabiliy_Mask);

            reply.u_capsFlags |=
                (::GetTargetCapabilities() &
                 CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityFlags_TargetCapabiliy_Mask);

            data = (CLR_UINT8 *)&reply.u_capsFlags;
            size = sizeof(reply.u_capsFlags);
            break;

        case CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_CapabilityVersion:
#if defined(__GNUC__)
            // this is returning the GNU GCC compiler version in coded format: MAJOR x 10000 + MINOR x 100 + PATCH
            // example: v6.3.1 shows as 6 x 10000 + 3 x 100 + 1 = 60301
            reply.u_SoftwareVersion.CompilerVersion = (__GNUC__ * 10000 + __GNUC_MINOR__ * 100 + __GNUC_PATCHLEVEL__);
#else
            reply.u_SoftwareVersion.CompilerVersion = -1;
#endif

#if defined(__DATE__)
            hal_strncpy_s(
                reply.u_SoftwareVersion.BuildDate,
                sizeof(reply.u_SoftwareVersion.BuildDate),
                __DATE__,
                hal_strlen_s(__DATE__));
#else
#error "__DATE__ with build timestamp needs to be  defined"
#endif

            hal_strncpy_s(
                (char *)&reply.u_SoftwareVersion.CompilerInfo[0],
                sizeof(reply.u_SoftwareVersion.CompilerInfo),
                COMPILER_INFO,
                len);

            data = (CLR_UINT8 *)&reply.u_SoftwareVersion;
            size = sizeof(reply.u_SoftwareVersion);
            break;

        case CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_HalSystemInfo:
            if (GetHalSystemInfo(reply.u_HalSystemInfo) == true)
            {
                data = (CLR_UINT8 *)&reply.u_HalSystemInfo;
                size = sizeof(reply.u_HalSystemInfo);
            }
            else
            {
                fSuccess = false;
            }
            break;

        case CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_ClrInfo:
            GetClrReleaseInfo(reply.u_ClrInfo);
            data = (CLR_UINT8 *)&reply.u_ClrInfo;
            size = sizeof(reply.u_ClrInfo);
            break;

        case CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_TargetReleaseInfo:
            if (Target_GetReleaseInfo(reply.u_TargetReleaseInfo) == true)
            {
                data = (CLR_UINT8 *)&reply.u_TargetReleaseInfo;
                size = sizeof(reply.u_TargetReleaseInfo);
            }
            else
            {
                fSuccess = false;
            }
            break;

        case CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_InteropNativeAssemblies:

            // the start index and count are encoded on the MSBytes of the command, like this: 0xCCSSxxxx
            // SS: index of the 1st assembly to list
            // CC: how many assemblies to add to the list

            // getting the upper bytes (to save on the rotate operations)
            startIndex = (cmd->m_cmd >> 16);
            // get the count from the above
            count = startIndex >> 8;
            // now fix the start index by masking the count byte
            startIndex &= 0x000000FF;

            if (GetInteropNativeAssemblies(data, &size, startIndex, count) == true)
            {
                // signal need to free memory
                freeAllocFlag = true;
            }
            else
            {
                fSuccess = false;
            }
            break;

        case CLR_DBG_Commands::Debugging_Execution_QueryCLRCapabilities::c_InteropNativeAssembliesCount:
            // reusing the struct field to return the assemblies count
            // because GCC optimizations prevent using the variable directly
            reply.u_capsFlags = g_CLR_InteropAssembliesCount;
            data = (CLR_UINT8 *)&reply.u_capsFlags;
            size = sizeof(reply.u_capsFlags);
            break;

        default:
            fSuccess = false;
            break;
    }

    WP_ReplyToCommand(msg, fSuccess, false, data, size);

    // check if we need to free data pointer
    if (freeAllocFlag && data != nullptr)
    {
        platform_free(data);
    }

    return true;
}

bool CLR_DBG_Debugger::Debugging_Execution_Allocate(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_DBG_Commands::Debugging_Execution_Allocate *cmd =
        (CLR_DBG_Commands::Debugging_Execution_Allocate *)msg->m_payload;
    CLR_DBG_Commands::Debugging_Execution_Allocate::Reply reply;

    reply.m_address = (CLR_UINT32)(size_t)CLR_RT_Memory::Allocate(cmd->m_size, CLR_RT_HeapBlock::HB_CompactOnFailure);

    if (!reply.m_address)
    {
        return false;
    }

    WP_ReplyToCommand(msg, true, false, &reply, sizeof(CLR_DBG_Commands::Debugging_Execution_Allocate::Reply));

    return true;
}

bool CLR_DBG_Debugger::Debugging_UpgradeToSsl(WP_Message *msg)
{

    auto *cmd = (CLR_DBG_Commands::Debugging_UpgradeToSsl *)msg->m_payload;
    CLR_DBG_Commands::Debugging_UpgradeToSsl::Reply reply;

    if (!DebuggerPort_IsSslSupported(HalSystemConfig.DebuggerPort))
    {
        return false;
    }

    reply.m_success = 1;

    WP_ReplyToCommand(msg, true, true, &reply, sizeof(CLR_DBG_Commands::Debugging_UpgradeToSsl::Reply));

    PLATFORM_DELAY(300);

    return true == DebuggerPort_UpgradeToSsl(HalSystemConfig.DebuggerPort, cmd->m_flags);
}

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

static bool FillValues(
    CLR_RT_HeapBlock *ptr,
    CLR_DBG_Commands::Debugging_Value *&array,
    size_t num,
    CLR_RT_HeapBlock *reference,
    CLR_RT_TypeDef_Instance *pTD)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    if (!ptr)
    {
        return true;
    }

    if (!array || num == 0)
    {
        return false;
    }

    CLR_DBG_Commands::Debugging_Value *dst = array++;
    num--;
    CLR_RT_TypeDescriptor desc{};

    memset(dst, 0, sizeof(*dst));

    dst->m_referenceID = HeapBlockToHandle((reference != nullptr) ? reference : ptr);
    dst->m_dt = ptr->DataType();
    dst->m_flags = ptr->DataFlags();
    dst->m_size = ptr->DataSize();

    if (pTD != nullptr)
    {
        dst->m_td.data = pTD->data;
    }
    else if (SUCCEEDED(desc.InitializeFromObject(*ptr)))
    {
        dst->m_td = desc.m_handlerCls;
    }

    switch (dst->m_dt)
    {
        case DATATYPE_BOOLEAN:
        case DATATYPE_I1:
        case DATATYPE_U1:

        case DATATYPE_CHAR:
        case DATATYPE_I2:
        case DATATYPE_U2:

        case DATATYPE_I4:
        case DATATYPE_U4:
        case DATATYPE_R4:

        case DATATYPE_I8:
        case DATATYPE_U8:
        case DATATYPE_R8:
        case DATATYPE_DATETIME:
        case DATATYPE_TIMESPAN:
        case DATATYPE_REFLECTION:
            //
            // Primitives or optimized value types.
            //
            memcpy(dst->m_builtinValue, (void *)&ptr->NumericByRefConst().u1, 8);
            break;

        case DATATYPE_STRING:
        {
            const char *text = ptr->StringText();

            if (text != nullptr)
            {
                dst->m_charsInString = (CLR_UINT32)(uintptr_t)text;
                dst->m_bytesInString = (CLR_UINT32)hal_strlen_s(text);

                hal_strncpy_s(
                    (char *)dst->m_builtinValue,
                    ARRAYSIZE(dst->m_builtinValue),
                    text,
                    __min(dst->m_bytesInString, MAXSTRLEN(dst->m_builtinValue)));
            }
            else
            {
                // equivalent to a null string
                dst->m_charsInString = 0;
                dst->m_bytesInString = 0;
                dst->m_builtinValue[0] = 0;
            }
        }
        break;

        case DATATYPE_OBJECT:
        case DATATYPE_BYREF:
            return FillValues(ptr->Dereference(), array, num, nullptr, pTD);

        case DATATYPE_CLASS:
        case DATATYPE_VALUETYPE:
            dst->m_td = ptr->ObjectCls();

            if (ptr->IsAGenericInstance())
            {
                dst->m_ts = ptr->ObjectGenericType();

                // The debugger only knows TypeSpec rows.
                if (dst->m_ts.IsRuntime())
                {
                    CLR_RT_GenericInstance *instance = CLR_RT_TypeSystem::GetGenericInstance(dst->m_ts);
                    dst->m_ts.data = instance != nullptr ? instance->m_origin.data : 0;
                }
            }
            break;

        case DATATYPE_SZARRAY:
        {
            CLR_RT_HeapBlock_Array const *ptr2 = (CLR_RT_HeapBlock_Array *)ptr;

            dst->m_array_numOfElements = ptr2->m_numOfElements;
            dst->m_array_depth = ptr2->ReflectionDataConst().levels;
            dst->m_array_typeIndex = ptr2->ReflectionDataConst().data.type;
        }
        break;

            ////////////////////////////////////////

        case DATATYPE_WEAKCLASS:
            break;

        case DATATYPE_ARRAY_BYREF:
            dst->m_arrayref_referenceID = HeapBlockToHandle(ptr->Array());
            dst->m_arrayref_index = ptr->ArrayIndex();

            break;

        case DATATYPE_DELEGATE_HEAD:
            break;

        case DATATYPE_DELEGATELIST_HEAD:
            break;

        case DATATYPE_FREEBLOCK:
        case DATATYPE_CACHEDBLOCK:
        case DATATYPE_ASSEMBLY:
        case DATATYPE_OBJECT_TO_EVENT:
        case DATATYPE_BINARY_BLOB_HEAD:

        case DATATYPE_THREAD:
        case DATATYPE_SUBTHREAD:
        case DATATYPE_STACK_FRAME:
        case DATATYPE_TIMER_HEAD:
        case DATATYPE_LOCK_HEAD:
        case DATATYPE_LOCK_OWNER_HEAD:
        case DATATYPE_LOCK_REQUEST_HEAD:
        case DATATYPE_WAIT_FOR_OBJECT_HEAD:
        case DATATYPE_FINALIZER_HEAD:
        case DATATYPE_MEMORY_STREAM_HEAD:
        case DATATYPE_MEMORY_STREAM_DATA:

        case DATATYPE_SERIALIZER_HEAD:
        case DATATYPE_SERIALIZER_DUPLICATE:
        case DATATYPE_SERIALIZER_STATE:

        case DATATYPE_ENDPOINT_HEAD:

#if defined(NANOCLR_APPDOMAINS)
        case DATATYPE_APPDOMAIN_HEAD:
        case DATATYPE_TRANSPARENT_PROXY:
        case DATATYPE_APPDOMAIN_ASSEMBLY:
#endif

            break;
        default:
            return false;

            break;
    }

    return true;
}

bool CLR_DBG_Debugger::GetValue(
    WP_Message *msg,
    CLR_RT_HeapBlock *ptr,
    CLR_RT_HeapBlock *reference,
    CLR_RT_TypeDef_Instance *pTD)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    CLR_DBG_Commands::Debugging_Value reply[4];
    CLR_DBG_Commands::Debugging_Value *array = reply;

    if (FillValues(ptr, array, ARRAYSIZE(reply), reference, pTD))
    {
        WP_ReplyToCommand(msg, true, false, reply, (int)((size_t)array - (size_t)reply));

        return true;
    }

    WP_ReplyToCommand(msg, false, false, nullptr, 0);

    return false;
}

//--//

bool CLR_DBG_Debugger::Debugging_Execution_SetCurrentAppDomain(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
#if defined(NANOCLR_APPDOMAINS)

    CLR_DBG_Commands::Debugging_Execution_SetCurrentAppDomain *cmd =
        (CLR_DBG_Commands::Debugging_Execution_SetCurrentAppDomain *)msg->m_payload;
    CLR_RT_AppDomain *appDomain = g_CLR_DBG_Debugger->GetAppDomainFromID(cmd->m_id);

    if (appDomain)
    {
        g_CLR_RT_ExecutionEngine.SetCurrentAppDomain(appDomain);
    }

    WP_ReplyToCommand(msg, appDomain != nullptr, false, nullptr, 0);

    return true;
#else
    (void)msg;
    return false;
#endif
}

bool CLR_DBG_Debugger::Debugging_Execution_Breakpoints(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Execution_Breakpoints *)msg->m_payload;

    g_CLR_RT_ExecutionEngine.InstallBreakpoints(
        cmd->m_data,
        (msg->m_header.m_size - sizeof(cmd->m_flags)) / sizeof(CLR_DBG_Commands::Debugging_Execution_BreakpointDef));

    WP_ReplyToCommand(msg, true, false, nullptr, 0);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Execution_BreakpointStatus(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_DBG_Commands::Debugging_Execution_BreakpointStatus::Reply reply;

    if (g_CLR_RT_ExecutionEngine.DequeueActiveBreakpoint(reply.m_lastHit) == false)
    {
        memset(&reply.m_lastHit, 0, sizeof(reply.m_lastHit));
    }

    WP_ReplyToCommand(msg, true, false, &reply, sizeof(CLR_DBG_Commands::Debugging_Execution_BreakpointStatus::Reply));

    return true;
}

//--//

CLR_RT_Assembly *CLR_DBG_Debugger::IsGoodAssembly(CLR_INDEX indexAssm)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    NANOCLR_FOREACH_ASSEMBLY(g_CLR_RT_TypeSystem)
    {
        if (pASSM->assemblyIndex == indexAssm)
            return pASSM;
    }
    NANOCLR_FOREACH_ASSEMBLY_END();

    return nullptr;
}

bool CLR_DBG_Debugger::CheckTypeDef(const CLR_RT_TypeDef_Index &td, CLR_RT_TypeDef_Instance &inst)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    CLR_RT_Assembly *assm = IsGoodAssembly(td.Assembly());

    if (assm && td.Type() < assm->tablesSize[TBL_TypeDef])
    {
        return inst.InitializeFromIndex(td);
    }

    return false;
}

bool CLR_DBG_Debugger::CheckFieldDef(const CLR_RT_FieldDef_Index &fd, CLR_RT_FieldDef_Instance &inst)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    CLR_RT_Assembly *assm = IsGoodAssembly(fd.Assembly());

    if (assm && fd.Field() < assm->tablesSize[TBL_FieldDef])
    {
        return inst.InitializeFromIndex(fd);
    }

    return false;
}

bool CLR_DBG_Debugger::CheckMethodDef(const CLR_RT_MethodDef_Index &md, CLR_RT_MethodDef_Instance &inst)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    CLR_RT_Assembly *assm = IsGoodAssembly(md.Assembly());

    if (assm && md.Method() < assm->tablesSize[TBL_MethodDef])
    {
        return inst.InitializeFromIndex(md);
    }

    return false;
}

CLR_RT_StackFrame *CLR_DBG_Debugger::CheckStackFrame(CLR_INT32 pid, CLR_UINT32 depth, bool &isInline)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    CLR_RT_Thread *th = GetThreadFromPid(pid);

    isInline = false;

    if (th)
    {
        NANOCLR_FOREACH_NODE(CLR_RT_StackFrame, call, th->m_stackFrames)
        {
#ifndef NANOCLR_NO_IL_INLINE
            if (call->m_inlineFrame)
            {
                if (depth-- == 0)
                {
                    isInline = true;
                    return call;
                }
            }
#endif

            if (depth-- == 0)
                return call;
        }
        NANOCLR_FOREACH_NODE_END();
    }

    return nullptr;
}

//--//

static HRESULT InitializeGenericArgument(
    CLR_RT_HeapBlock &ref,
    const CLR_RT_SignatureParser::Element &element,
    const CLR_RT_TypeSpec_Index &typeSpec,
    const CLR_RT_MethodSpec_Index &methodSpec)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    NANOCLR_HEADER();

    CLR_RT_SignatureParser argument;
    CLR_RT_SignatureParser::Element res;
    CLR_RT_TypeDef_Instance inst{};
    NanoCLRDataType dt = DATATYPE_OBJECT;

    if (!CLR_RT_TypeSystem::PositionAtParameterArgument(element, &typeSpec, &methodSpec, argument))
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
    }

    NANOCLR_CHECK_HRESULT(argument.AdvanceParameter(res));

    if (element.Levels == 0 && res.Levels == 0)
    {
        if (!inst.InitializeFromIndex(res.Class))
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
        }

        dt = (NanoCLRDataType)inst.target->dataType;

        if (dt == DATATYPE_VALUETYPE)
        {
            if (inst.target->genericParamCount > 0)
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
            }

            NANOCLR_SET_AND_LEAVE(g_CLR_RT_ExecutionEngine.NewObject(ref, inst));
        }

        if (c_CLR_RT_DataTypeLookup[dt].m_flags & CLR_RT_DataTypeLookup::c_Reference)
        {
            dt = DATATYPE_OBJECT;
        }
    }

    ref.SetDataId(CLR_RT_HEAPBLOCK_RAW_ID(dt, CLR_RT_HeapBlock::HB_Alive, 1));
    ref.ClearData();

    NANOCLR_NOCLEANUP();
}

static HRESULT Debugging_Thread_Create_Helper(
    CLR_RT_MethodDef_Index &md,
    CLR_RT_Thread *&th,
    CLR_INT32 pid,
    const CLR_RT_TypeSpec_Index &typeSpec,
    const CLR_RT_MethodSpec_Index &methodSpec)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock ref;
    ref.SetObjectReference(nullptr);
    CLR_RT_ProtectFromGC gc(ref);
    CLR_RT_Thread *realThread = (pid != 0) ? CLR_DBG_Debugger::GetThreadFromPid(pid) : nullptr;

    th = nullptr;

    NANOCLR_CHECK_HRESULT(CLR_RT_HeapBlock_Delegate::CreateInstance(ref, md, nullptr));

    ref.DereferenceDelegate()->m_genericTypeSpec = typeSpec;
    ref.DereferenceDelegate()->m_genericMethodSpec = methodSpec;

    NANOCLR_CHECK_HRESULT(
        g_CLR_RT_ExecutionEngine.NewThread(th, ref.DereferenceDelegate(), ThreadPriority::Highest, -1));

    if (realThread)
    {
        th->m_realThread = realThread;
    }

    {
        CLR_RT_StackFrame *stack = th->CurrentFrame();
        const CLR_RECORD_METHODDEF *target = stack->m_call.target;
        CLR_UINT8 numArgs = target->argumentsCount;

        if (numArgs)
        {
            CLR_RT_SignatureParser parser{};
            parser.Initialize_MethodSignature(&stack->m_call);
            CLR_RT_SignatureParser::Element res;
            CLR_RT_HeapBlock *args = stack->m_arguments;

            if (parser.Flags & PIMAGE_CEE_CS_CALLCONV_HASTHIS)
            {
                args->SetObjectReference(nullptr);

                numArgs--;
                args++;
            }

            //
            // Skip return value.
            //
            NANOCLR_CHECK_HRESULT(parser.AdvanceParameter(res));

            //
            // None of the arguments can be ByRef.
            //
            {
                CLR_RT_SignatureParser parser2 = parser;

                for (; parser2.Available() > 0;)
                {
                    NANOCLR_CHECK_HRESULT(parser2.AdvanceParameter(res));

                    if (res.IsByRef)
                    {
                        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
                    }
                }
            }

            for (CLR_UINT8 i = 0; i < numArgs; i++, args++)
            {
                CLR_RT_SignatureParser argument = parser;

                CLR_RT_SignatureParser peek = parser;

                NANOCLR_CHECK_HRESULT(peek.Advance(res));

                if (res.DataType == DATATYPE_VAR || res.DataType == DATATYPE_MVAR)
                {
                    NANOCLR_CHECK_HRESULT(InitializeGenericArgument(*args, res, typeSpec, methodSpec));
                }
                else
                {
                    CLR_RT_TypeSpec_Instance owner{};

                    owner.InitializeFromIndex(typeSpec);

                    NANOCLR_CHECK_HRESULT(g_CLR_RT_ExecutionEngine.InitializeReference(
                        *args,
                        argument,
                        NANOCLR_INDEX_IS_VALID(typeSpec) ? &owner : nullptr));
                }

                NANOCLR_CHECK_HRESULT(parser.AdvanceParameter(res));
            }
        }
    }

    NANOCLR_CLEANUP();

    if (FAILED(hr))
    {
        if (th)
        {
            th->Terminate();
            th = nullptr;
        }
    }

    NANOCLR_CLEANUP_END();
}

bool CLR_DBG_Debugger::Debugging_Thread_CreateEx(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_DBG_Commands::Debugging_Thread_CreateEx *cmd = (CLR_DBG_Commands::Debugging_Thread_CreateEx *)msg->m_payload;
    CLR_DBG_Commands::Debugging_Thread_CreateEx::Reply cmdReply;
    CLR_RT_Thread *th;

    CLR_RT_TypeSpec_Index typeSpec;
    CLR_RT_MethodSpec_Index methodSpec;
    typeSpec.Clear();
    methodSpec.Clear();

    if (SUCCEEDED(Debugging_Thread_Create_Helper(cmd->m_md, th, cmd->m_pid, typeSpec, methodSpec)))
    {
        th->m_scratchPad = cmd->m_scratchPad;

        cmdReply.m_pid = th->m_pid;
    }
    else
    {
        cmdReply.m_pid = -1;
    }

    ::Events_Set(SYSTEM_EVENT_FLAG_DEBUGGER_ACTIVITY);

    WP_ReplyToCommand(msg, true, false, &cmdReply, sizeof(CLR_DBG_Commands::Debugging_Thread_CreateEx::Reply));

    return true;
}

bool CLR_DBG_Debugger::CheckTypeNodes(const CLR_RT_GenericInstanceNode *nodes, int count, int trees)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    int pending = trees;

    for (int i = 0; i < count; i++)
    {
        CLR_RT_TypeDef_Instance inst{};

        if (pending <= 0 || nodes[i].DataType == DATATYPE_VAR || nodes[i].DataType == DATATYPE_MVAR ||
            !g_CLR_DBG_Debugger->CheckTypeDef(nodes[i].Class, inst) ||
            nodes[i].ArgCount != inst.target->genericParamCount)
        {
            return false;
        }

        pending += nodes[i].ArgCount - 1;
    }

    return pending == 0;
}

bool CLR_DBG_Debugger::FindClosedType(
    const CLR_DBG_Commands::Debugging_Stack_GenericContext::Node *wireNodes,
    CLR_UINT32 count,
    const CLR_RT_TypeDef_Index &declaring,
    CLR_RT_GenericInstance *&record)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *nodes = (const CLR_RT_GenericInstanceNode *)wireNodes;

    if (count == 0 || count > CLR_RT_GenericInstance::c_MaxNodes || nodes[0].Class.data != declaring.data ||
        !CheckTypeNodes(nodes, count, 1))
    {
        return false;
    }

    record = CLR_RT_TypeSystem::FindOrCreateGenericInstanceByNodes(nodes, count);

    return record != nullptr;
}

bool CLR_DBG_Debugger::FindMethodArguments(
    const CLR_DBG_Commands::Debugging_Stack_GenericContext::Node *wireNodes,
    CLR_UINT32 count,
    CLR_UINT32 arguments,
    CLR_RT_MethodSpec_Index &methodSpec)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *source = (const CLR_RT_GenericInstanceNode *)wireNodes;
    CLR_RT_GenericInstanceNode nodes[CLR_RT_GenericInstance::c_MaxNodes];

    if (count == 0 || count >= CLR_RT_GenericInstance::c_MaxNodes || !CheckTypeNodes(source, count, arguments))
    {
        return false;
    }

    nodes[0].Class.Clear();
    nodes[0].DataType = DATATYPE_VOID;
    nodes[0].Levels = 0;
    nodes[0].ArgCount = (CLR_UINT8)arguments;
    nodes[0].Position = 0;
    memcpy(&nodes[1], source, count * sizeof(CLR_RT_GenericInstanceNode));

    CLR_RT_GenericInstance *record = CLR_RT_TypeSystem::FindOrCreateGenericInstanceByNodes(nodes, count + 1);

    if (record == nullptr)
    {
        return false;
    }

    methodSpec.data = record->m_self.data;

    return true;
}

static bool HasGenericNodes(const WP_Message *msg, size_t offset, CLR_UINT32 typeNodes, CLR_UINT32 methodNodes = 0)
{
    const CLR_UINT32 max = CLR_DBG_Commands::Debugging_Stack_GenericContext::c_MaxNodes;

    return typeNodes <= max && methodNodes <= max - typeNodes &&
           msg->m_header.m_size >=
               offset + (typeNodes + methodNodes) * sizeof(CLR_DBG_Commands::Debugging_Stack_GenericContext::Node);
}

bool CLR_DBG_Debugger::Debugging_Thread_CreateGeneric(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Thread_CreateGeneric *)msg->m_payload;
    CLR_DBG_Commands::Debugging_Thread_CreateGeneric::Reply cmdReply;
    CLR_RT_MethodDef_Instance inst{};
    CLR_RT_TypeDef_Instance declaring{};
    CLR_RT_TypeSpec_Index typeSpec;
    CLR_RT_MethodSpec_Index methodSpec;
    CLR_RT_Thread *th;
    typeSpec.Clear();
    methodSpec.Clear();

    const size_t nodesOffset = offsetof(CLR_DBG_Commands::Debugging_Thread_CreateGeneric, m_nodes);

    if (msg->m_header.m_size < nodesOffset || !HasGenericNodes(msg, nodesOffset, cmd->m_typeNodes, cmd->m_methodNodes))
    {
        return false;
    }

    cmdReply.m_pid = -1;

    bool valid = g_CLR_DBG_Debugger->CheckMethodDef(cmd->m_md, inst) && declaring.InitializeFromMethod(inst);

    if (valid && declaring.target->genericParamCount > 0)
    {
        CLR_RT_GenericInstance *record = nullptr;

        valid = g_CLR_DBG_Debugger->FindClosedType(cmd->m_nodes, cmd->m_typeNodes, declaring, record);

        if (valid)
        {
            typeSpec = record->m_self;
        }
    }

    if (valid && inst.target->genericParamCount > 0)
    {
        valid = cmd->m_methodArguments == inst.target->genericParamCount && g_CLR_DBG_Debugger->FindMethodArguments(
                                                                                &cmd->m_nodes[cmd->m_typeNodes],
                                                                                cmd->m_methodNodes,
                                                                                cmd->m_methodArguments,
                                                                                methodSpec);
    }

    if (valid && SUCCEEDED(Debugging_Thread_Create_Helper(cmd->m_md, th, cmd->m_pid, typeSpec, methodSpec)))
    {
        th->m_scratchPad = cmd->m_scratchPad;

        cmdReply.m_pid = th->m_pid;
    }

    ::Events_Set(SYSTEM_EVENT_FLAG_DEBUGGER_ACTIVITY);

    WP_ReplyToCommand(msg, true, false, &cmdReply, sizeof(cmdReply));

    return true;
}

bool CLR_DBG_Debugger::Debugging_Thread_List(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_DBG_Commands::Debugging_Thread_List::Reply *cmdReply = nullptr;
    int len = 0;

    if (FAILED(g_CLR_DBG_Debugger->CreateListOfThreads(cmdReply, len)))
    {
        return false;
    }
    else
    {
        WP_ReplyToCommand(msg, true, false, cmdReply, len);
    }

    CLR_RT_Memory::Release(cmdReply);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Thread_Stack(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Thread_Stack *)msg->m_payload;
    CLR_DBG_Commands::Debugging_Thread_Stack::Reply *cmdReply = nullptr;
    int len = 0;

    if (FAILED(g_CLR_DBG_Debugger->CreateListOfCalls(cmd->m_pid, cmdReply, len)))
    {
        return false;
    }
    else
    {
        WP_ReplyToCommand(msg, true, false, cmdReply, len);
    }

    CLR_RT_Memory::Release(cmdReply);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Thread_Kill(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Thread_Kill *)msg->m_payload;
    CLR_DBG_Commands::Debugging_Thread_Kill::Reply cmdReply;
    CLR_RT_Thread *th = g_CLR_DBG_Debugger->GetThreadFromPid(cmd->m_pid);

    if (th)
    {
        th->Terminate();

        cmdReply.m_result = 1;
    }
    else
    {
        cmdReply.m_result = 0;
    }

    ::Events_Set(SYSTEM_EVENT_FLAG_DEBUGGER_ACTIVITY);

    WP_ReplyToCommand(msg, true, false, &cmdReply, sizeof(CLR_DBG_Commands::Debugging_Thread_Kill::Reply));

    return true;
}

bool CLR_DBG_Debugger::Debugging_Thread_Suspend(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Thread_Suspend *)msg->m_payload;
    CLR_RT_Thread *th = g_CLR_DBG_Debugger->GetThreadFromPid(cmd->m_pid);

    if (th)
    {
        th->Suspend();
    }

    ::Events_Set(SYSTEM_EVENT_FLAG_DEBUGGER_ACTIVITY);

    WP_ReplyToCommand(msg, th != nullptr, false, nullptr, 0);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Thread_Resume(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Thread_Resume *)msg->m_payload;
    CLR_RT_Thread *th = g_CLR_DBG_Debugger->GetThreadFromPid(cmd->m_pid);

    if (th)
    {
        th->Resume();
    }

    ::Events_Set(SYSTEM_EVENT_FLAG_DEBUGGER_ACTIVITY);

    WP_ReplyToCommand(msg, th != nullptr, false, nullptr, 0);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Thread_Get(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    CLR_DBG_Debugger *dbg = g_CLR_DBG_Debugger;
    auto *cmd = (CLR_DBG_Commands::Debugging_Thread_Get *)msg->m_payload;
    CLR_RT_Thread *th = dbg->GetThreadFromPid(cmd->m_pid);
    CLR_RT_HeapBlock *pThread;
    bool fFound = false;

    if (th == nullptr)
    {
        return false;
    }

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    // If we are a thread spawned by the debugger to perform evaluations,
    // return the thread object that correspond to thread that has focus in debugger.
    th = th->m_realThread;
#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

    // Find an existing managed thread, if it exists
    // making sure to only return the managed object association with the current appdomain
    // to prevent leaking of managed Thread objects across AD boundaries.

    NANOCLR_FOREACH_NODE(CLR_RT_ObjectToEvent_Source, src, th->m_references)
    {
        CLR_RT_HeapBlock *pManagedThread = src->m_objectPtr;
        _ASSERTE(pManagedThread != nullptr);

#if defined(NANOCLR_APPDOMAINS)
        {
            CLR_RT_ObjectToEvent_Source *appDomainSrc = CLR_RT_ObjectToEvent_Source::ExtractInstance(
                pManagedThread[Library_corlib_native_System_Threading_Thread::FIELD___appDomain]);

            if (appDomainSrc == nullptr)
            {
                break;
            }

            fFound = (appDomainSrc->m_eventPtr == g_CLR_RT_ExecutionEngine.GetCurrentAppDomain());
        }
#else
        fFound = true;
#endif

        if (fFound)
        {
            pThread = pManagedThread;

            break;
        }
    }
    NANOCLR_FOREACH_NODE_END();

    if (!fFound)
    {
        CLR_RT_HeapBlock managedThreadRef;
        managedThreadRef.SetObjectReference(nullptr);
        CLR_RT_ProtectFromGC gc(managedThreadRef);

        // Create the managed thread.
        // This implies that there is no state in the managed object.  This is not exactly true, as the managed thread
        // contains the priority as well as the delegate to start.  However, that state is really just used as a
        // placeholder for the data before the thread is started.  Once the thread is started, they are copied over to
        // the unmanaged thread object and no longer used.  The managed object is then used simply as a wrapper for the
        // unmanaged thread.  Therefore, it is safe to simply make another managed thread here.
        if (SUCCEEDED(g_CLR_RT_ExecutionEngine.NewObjectFromIndex(managedThreadRef, g_CLR_RT_WellKnownTypes.Thread)))
        {
            CLR_RT_HeapBlock *pRes = managedThreadRef.Dereference();

            int pri = th->GetThreadPriority();

            pRes[Library_corlib_native_System_Threading_Thread::FIELD___priority].NumericByRef().s4 = pri;

            if (SUCCEEDED(
                    CLR_RT_ObjectToEvent_Source::CreateInstance(
                        th,
                        *pRes,
                        pRes[Library_corlib_native_System_Threading_Thread::FIELD___thread])))
            {
#if defined(NANOCLR_APPDOMAINS)
                CLR_RT_ObjectToEvent_Source::CreateInstance(
                    g_CLR_RT_ExecutionEngine.GetCurrentAppDomain(),
                    *pRes,
                    pRes[Library_corlib_native_System_Threading_Thread::FIELD___appDomain]);
#endif
                // re-read: the allocations above may have let the GC move the object
                pThread = managedThreadRef.Dereference();
                fFound = true;
            }
        }
    }

    if (!fFound)
    {
        return false;
    }

    // try to get value
    // WP_ReplyToCommand(msg, g_CLR_DBG_Debugger->GetValue(msg, pThread, nullptr, nullptr), false, nullptr, 0);
    return g_CLR_DBG_Debugger->GetValue(msg, pThread, nullptr, nullptr);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Thread_GetException(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Thread_GetException *)msg->m_payload;
    CLR_RT_Thread *th = g_CLR_DBG_Debugger->GetThreadFromPid(cmd->m_pid);
    CLR_RT_HeapBlock *blk = nullptr;

    if (th)
    {
        blk = &th->m_currentException;
    }

    // try to get value
    // WP_ReplyToCommand(msg, g_CLR_DBG_Debugger->GetValue(msg, blk, nullptr, nullptr), false, nullptr, 0);
    return g_CLR_DBG_Debugger->GetValue(msg, blk, nullptr, nullptr);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Thread_Unwind(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Thread_Unwind *)msg->m_payload;
    CLR_RT_StackFrame *call;
    CLR_RT_Thread *th;
    bool isInline = false;

    if ((call = g_CLR_DBG_Debugger->CheckStackFrame(cmd->m_pid, cmd->m_depth, isInline)) != nullptr)
    {
        _ASSERTE((call->m_flags & CLR_RT_StackFrame::c_MethodKind_Native) == 0);

        th = call->m_owningThread;
        _ASSERTE(th->m_nestedExceptionsPos);

        CLR_RT_Thread::UnwindStack &us = th->m_nestedExceptions[th->m_nestedExceptionsPos - 1];
        _ASSERTE(th->m_currentException.Dereference() == us.m_exception);
        _ASSERTE(us.m_flags & CLR_RT_Thread::UnwindStack::c_ContinueExceptionHandler);

        us.m_handlerStack = call;
        us.m_flags |= CLR_RT_Thread::UnwindStack::c_MagicCatchForInteceptedException;

        us.SetPhase(CLR_RT_Thread::UnwindStack::p_2_RunningFinallys_0);
    }

    ::Events_Set(SYSTEM_EVENT_FLAG_DEBUGGER_ACTIVITY);

    WP_ReplyToCommand(msg, true, false, nullptr, 0);

    return true;
}

//--//

bool CLR_DBG_Debugger::Debugging_Stack_Info(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Stack_Info *)msg->m_payload;
    CLR_DBG_Commands::Debugging_Stack_Info::Reply cmdReply;
    CLR_RT_StackFrame *call;
    bool isInline = false;

    if ((call = g_CLR_DBG_Debugger->CheckStackFrame(cmd->m_pid, cmd->m_depth, isInline)) != nullptr)
    {
#ifndef NANOCLR_NO_IL_INLINE
        if (isInline)
        {
            cmdReply.m_md = call->m_inlineFrame->m_frame.m_call;
            cmdReply.m_IP = (CLR_UINT32)(call->m_inlineFrame->m_frame.m_IP - call->m_inlineFrame->m_frame.m_IPStart);
            cmdReply.m_numOfArguments = call->m_inlineFrame->m_frame.m_call.target->argumentsCount;
            cmdReply.m_numOfLocals = call->m_inlineFrame->m_frame.m_call.target->localsCount;
            cmdReply.m_depthOfEvalStack = (CLR_UINT32)(call->m_evalStack - call->m_inlineFrame->m_frame.m_evalStack);
        }
        else
#endif
        {
            cmdReply.m_md = call->m_call;
            cmdReply.m_IP = (CLR_UINT32)(call->m_IP - call->m_IPstart);
            cmdReply.m_numOfArguments = call->m_call.target->argumentsCount;
            cmdReply.m_numOfLocals = call->m_call.target->localsCount;
            cmdReply.m_depthOfEvalStack = (CLR_UINT32)call->TopValuePosition();
        }

        WP_ReplyToCommand(msg, true, false, &cmdReply, sizeof(CLR_DBG_Commands::Debugging_Stack_Info::Reply));

        return true;
    }

    return false;
}

bool CLR_DBG_Debugger::Debugging_Stack_SetIP(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Stack_SetIP *)msg->m_payload;
    CLR_RT_StackFrame *call;
    bool isInline = false;

    if ((call = g_CLR_DBG_Debugger->CheckStackFrame(cmd->m_pid, cmd->m_depth, isInline)) != nullptr)
    {
#ifndef NANOCLR_NO_IL_INLINE
        if (isInline)
        {
            return false;
        }
        else
#endif
        {
            call->m_IP = call->m_IPstart + cmd->m_IP;
            call->m_evalStackPos = call->m_evalStack + cmd->m_depthOfEvalStack;
        }

        call->m_flags &= ~CLR_RT_StackFrame::c_InvalidIP;

        WP_ReplyToCommand(msg, true, false, nullptr, 0);

        return true;
    }

    return false;
}

//--//

static bool IsBlockEnumMaybe(CLR_RT_HeapBlock *blk)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    const CLR_UINT32 c_MaskForPrimitive = CLR_RT_DataTypeLookup::c_Integer | CLR_RT_DataTypeLookup::c_Numeric;

    CLR_RT_TypeDescriptor desc{};

    if (FAILED(desc.InitializeFromObject(*blk)))
    {
        return false;
    }

    // can only check for data type if the class handler is not null
    if (desc.m_handlerCls.target == nullptr)
    {
        return false;
    }

    const CLR_RT_DataTypeLookup &dtl = c_CLR_RT_DataTypeLookup[desc.m_handlerCls.target->dataType];

    return (dtl.m_flags & c_MaskForPrimitive) == c_MaskForPrimitive;
}

static bool SetBlockHelper(CLR_RT_HeapBlock *blk, NanoCLRDataType dt, CLR_UINT8 *builtinValue)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    bool fCanAssign = false;

    if (blk)
    {
        NanoCLRDataType dtDst;
        CLR_RT_HeapBlock src;

        dtDst = blk->DataType();

        src.SetDataId(CLR_RT_HEAPBLOCK_RAW_ID(dt, 0, 1));
        memcpy((void *)&src.NumericByRef().u1, builtinValue, sizeof(CLR_UINT64));

        if (dtDst == dt)
        {
            fCanAssign = true;
        }
        else
        {
            if (dt == DATATYPE_REFLECTION)
            {
                fCanAssign = (dtDst == DATATYPE_OBJECT && blk->Dereference() == nullptr);
            }
            else if (dt == DATATYPE_OBJECT)
            {
                fCanAssign = (src.Dereference() == nullptr && dtDst == DATATYPE_REFLECTION);
            }
            else
            {
                _ASSERTE(c_CLR_RT_DataTypeLookup[dtDst].m_flags & CLR_RT_DataTypeLookup::c_Numeric);

                if (c_CLR_RT_DataTypeLookup[dtDst].m_sizeInBytes == sizeof(CLR_INT32) &&
                    c_CLR_RT_DataTypeLookup[dt].m_sizeInBytes < sizeof(CLR_INT32))
                {
                    dt = dtDst;
                    fCanAssign = true;
                }
            }
        }

        if (fCanAssign)
        {
            blk->ChangeDataType(dt);
            memcpy((void *)&blk->NumericByRef().u1, builtinValue, sizeof(CLR_UINT64));
        }
    }

    return fCanAssign;
}

static CLR_RT_HeapBlock *GetScratchPad_Helper(int index)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    CLR_RT_HeapBlock_Array *array = g_CLR_RT_ExecutionEngine.m_scratchPadArray;
    CLR_RT_HeapBlock tmp;
    CLR_RT_HeapBlock ref;

    tmp.SetObjectReference(array);

    if (SUCCEEDED(ref.InitializeArrayReference(tmp, index)))
    {
        return (CLR_RT_HeapBlock *)array->GetElement(index);
    }

    return nullptr;
}

//--//

static bool GetClosedOwner(
    CLR_RT_TypeDef_Index type,
    CLR_RT_TypeSpec_Index context,
    const CLR_RT_TypeDef_Index &declaring,
    CLR_RT_TypeSpec_Index &owner)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_RT_TypeDef_Instance inst{};

    if (!inst.InitializeFromIndex(type))
    {
        return false;
    }

    while (inst.data != declaring.data)
    {
        CLR_RT_TypeSpec_Index base;
        base.Clear();

        if (FAILED(CLR_RT_TypeSystem::GetClosedGenericBase(inst, &context, base)) || !inst.SwitchToParent())
        {
            return false;
        }

        context = base;
    }

    owner = context;

    return NANOCLR_INDEX_IS_VALID(owner);
}

static bool GetClosedOwnerFromObject(
    const CLR_RT_HeapBlock *obj,
    const CLR_RT_TypeDef_Index &declaring,
    CLR_RT_TypeSpec_Index &owner)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    while (obj != nullptr && (obj->DataType() == DATATYPE_OBJECT || obj->DataType() == DATATYPE_BYREF))
    {
        obj = obj->Dereference();
    }

    if (obj == nullptr || (obj->DataType() != DATATYPE_CLASS && obj->DataType() != DATATYPE_VALUETYPE))
    {
        return false;
    }

    CLR_RT_TypeSpec_Index context;
    context.Clear();

    if (obj->IsAGenericInstance())
    {
        context = obj->ObjectGenericType();
    }

    return GetClosedOwner(obj->ObjectCls(), context, declaring, owner);
}

// Closed instance of the method's declaring type in a stack frame
static bool GetFrameOwner(CLR_RT_MethodDef_Instance &md, const CLR_RT_HeapBlock *args, CLR_RT_TypeSpec_Index &owner)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_RT_TypeDef_Instance declaring{};

    if (!declaring.InitializeFromMethod(md))
    {
        return false;
    }

    if ((md.target->flags & CLR_RECORD_METHODDEF::MD_Static) == 0 && GetClosedOwnerFromObject(args, declaring, owner))
    {
        return true;
    }

    CLR_RT_TypeSpec_Instance spec{};

    return md.genericType != nullptr && NANOCLR_INDEX_IS_VALID(*md.genericType) &&
           spec.InitializeFromIndex(*md.genericType) &&
           GetClosedOwner(spec.genericTypeDef, *md.genericType, declaring, owner);
}

static HRESULT GetStackSlotType(
    CLR_RT_MethodDef_Instance &md,
    const CLR_RT_HeapBlock *args,
    bool isArgument,
    CLR_UINT32 index,
    CLR_RT_TypeDescriptor &desc,
    NanoCLRDataType &dataType)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    NANOCLR_HEADER();

    CLR_RT_SignatureParser parser{};
    CLR_RT_SignatureParser::Element res;
    bool hasThis = false;

    if (isArgument)
    {
        parser.Initialize_MethodSignature(&md);

        hasThis = (parser.Flags & PIMAGE_CEE_CS_CALLCONV_HASTHIS) != 0;

        if (hasThis)
        {
            if (index == 0)
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
            }

            index--;
        }

        index++;
    }
    else
    {
        parser.Initialize_MethodLocals(md.assembly, md.target);
    }

    while (index-- > 0)
    {
        NANOCLR_CHECK_HRESULT(parser.AdvanceParameter(res));
    }

    {
        CLR_RT_SignatureParser at = parser;

        NANOCLR_CHECK_HRESULT(parser.AdvanceParameter(res));

        if (res.DataType == DATATYPE_VAR || res.DataType == DATATYPE_MVAR)
        {
            CLR_RT_TypeSpec_Index owner;
            owner.Clear();

            if (res.DataType == DATATYPE_VAR && !GetFrameOwner(md, args, owner))
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
            }

            NANOCLR_CHECK_HRESULT(desc.InitializeFromClosedSignature(at, &owner, nullptr, nullptr, nullptr, &md));

            dataType = (NanoCLRDataType)desc.m_handlerCls.target->dataType;
        }
        else
        {
            NANOCLR_CHECK_HRESULT(desc.InitializeFromType(res.Class));

            dataType = res.DataType;
        }
    }

    NANOCLR_NOCLEANUP();
}

static_assert(
    sizeof(CLR_DBG_Commands::Debugging_Stack_GenericContext::Node) == sizeof(CLR_RT_GenericInstanceNode),
    "Debugging_Stack_GenericContext node layout changed");

static bool AppendContextNodes(
    CLR_DBG_Commands::Debugging_Stack_GenericContext::Reply &reply,
    CLR_UINT32 &used,
    const CLR_RT_GenericInstanceNode *nodes,
    int count)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    if (count <= 0 || used + count > CLR_DBG_Commands::Debugging_Stack_GenericContext::c_MaxNodes)
    {
        return false;
    }

    memcpy(&reply.m_nodes[used], nodes, count * sizeof(CLR_RT_GenericInstanceNode));
    used += count;

    return true;
}

static void AppendOwnerNodes(
    CLR_DBG_Commands::Debugging_Stack_GenericContext::Reply &reply,
    CLR_UINT32 &used,
    const CLR_RT_TypeSpec_Index &owner)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_RT_TypeSpec_Instance spec{};

    if (!spec.InitializeFromIndex(owner))
    {
        return;
    }

    CLR_RT_GenericInstance *record = CLR_RT_TypeSystem::FindOrCreateGenericInstance(spec);

    if (record != nullptr && (record->m_flags & CLR_RT_GenericInstance::c_Open) == 0 &&
        AppendContextNodes(reply, used, record->m_nodes, record->m_nodeCount))
    {
        reply.m_typeNodes = used;
    }
}

static void ReplyGenericContext(WP_Message *msg, CLR_DBG_Commands::Debugging_Stack_GenericContext::Reply &reply)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    WP_ReplyToCommand(
        msg,
        true,
        false,
        &reply,
        (int)(offsetof(CLR_DBG_Commands::Debugging_Stack_GenericContext::Reply, m_nodes) +
              (reply.m_typeNodes + reply.m_methodNodes) * sizeof(reply.m_nodes[0])));
}

static bool AppendMethodArgument(
    CLR_DBG_Commands::Debugging_Stack_GenericContext::Reply &reply,
    CLR_UINT32 &used,
    CLR_RT_MethodSpec_Instance &spec,
    int position)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_RT_SignatureParser argument;

    if (!spec.PositionAtGenericArgument(position, argument))
    {
        return false;
    }

    CLR_RT_SignatureParser peek = argument;
    CLR_RT_SignatureParser::Element res;

    if (FAILED(peek.Advance(res)))
    {
        return false;
    }

    if (res.DataType == DATATYPE_GENERICINST)
    {
        CLR_RT_GenericTarget target;

        return CLR_RT_TypeSystem::CollectGenericTarget(argument, nullptr, nullptr, target, true) == S_OK &&
               AppendContextNodes(reply, used, target.m_nodes, target.m_count);
    }

    if (res.DataType == DATATYPE_VAR || res.DataType == DATATYPE_MVAR || !NANOCLR_INDEX_IS_VALID(res.Class))
    {
        return false;
    }

    CLR_RT_GenericInstanceNode node{};
    node.Class = res.Class;
    node.DataType = (CLR_UINT8)res.DataType;
    node.Levels = (CLR_UINT8)res.Levels;

    return AppendContextNodes(reply, used, &node, 1);
}

bool CLR_DBG_Debugger::Debugging_Stack_GenericContext(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Stack_GenericContext *)msg->m_payload;
    CLR_DBG_Commands::Debugging_Stack_GenericContext::Reply reply{};
    CLR_RT_StackFrame *call;
    bool isInline = false;

    if (msg->m_header.m_size < sizeof(*cmd) ||
        (call = g_CLR_DBG_Debugger->CheckStackFrame(cmd->m_pid, cmd->m_depth, isInline)) == nullptr)
    {
        return false;
    }

#ifndef NANOCLR_NO_IL_INLINE
    CLR_RT_MethodDef_Instance &md = isInline ? call->m_inlineFrame->m_frame.m_call : call->m_call;
    const CLR_RT_HeapBlock *args = isInline ? call->m_inlineFrame->m_frame.m_args : call->m_arguments;
#else
    CLR_RT_MethodDef_Instance &md = call->m_call;
    const CLR_RT_HeapBlock *args = call->m_arguments;
#endif

    CLR_UINT32 used = 0;
    CLR_RT_TypeSpec_Index owner;
    owner.Clear();

    if (GetFrameOwner(md, args, owner))
    {
        AppendOwnerNodes(reply, used, owner);
    }

    CLR_RT_MethodSpec_Instance methodSpec{};

    if (md.target->genericParamCount > 0 && NANOCLR_INDEX_IS_VALID(md.methodSpec) &&
        methodSpec.InitializeFromIndex(md.methodSpec))
    {
        int position = 0;

        while (position < md.target->genericParamCount && AppendMethodArgument(reply, used, methodSpec, position))
        {
            position++;
        }

        // all of the method's arguments or none
        if (position == md.target->genericParamCount)
        {
            reply.m_methodArguments = position;
            reply.m_methodNodes = used - reply.m_typeNodes;
        }
    }

    ReplyGenericContext(msg, reply);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Value_GenericContext(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_GenericContext *)msg->m_payload;
    CLR_DBG_Commands::Debugging_Stack_GenericContext::Reply reply{};
    CLR_RT_MethodDef_Instance inst{};
    CLR_RT_TypeDef_Instance declaring{};
    CLR_RT_HeapBlock tmp;
    CLR_RT_TypeSpec_Index owner;
    CLR_UINT32 used = 0;
    owner.Clear();

    if (msg->m_header.m_size < sizeof(*cmd) || !g_CLR_DBG_Debugger->CheckMethodDef(cmd->m_md, inst) ||
        !declaring.InitializeFromMethod(inst))
    {
        return false;
    }

    tmp.SetObjectReference(HandleToHeapBlock(cmd->m_heapblock));

    if (GetClosedOwnerFromObject(&tmp, declaring, owner))
    {
        AppendOwnerNodes(reply, used, owner);
    }

    ReplyGenericContext(msg, reply);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Value_ResizeScratchPad(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_ResizeScratchPad *)msg->m_payload;
    CLR_RT_HeapBlock ref;

    if (cmd->m_size == 0)
    {
        g_CLR_RT_ExecutionEngine.m_scratchPadArray = nullptr;
    }
    else
    {
        if (SUCCEEDED(CLR_RT_HeapBlock_Array::CreateInstance(ref, cmd->m_size, g_CLR_RT_WellKnownTypes.Object)))
        {
            CLR_RT_HeapBlock_Array *pOld = g_CLR_RT_ExecutionEngine.m_scratchPadArray;
            CLR_RT_HeapBlock_Array *pNew = ref.DereferenceArray();

            if (pOld)
            {
                memcpy(
                    pNew->GetFirstElement(),
                    pOld->GetFirstElement(),
                    sizeof(struct CLR_RT_HeapBlock) * __min(pNew->m_numOfElements, pOld->m_numOfElements));
            }

            g_CLR_RT_ExecutionEngine.m_scratchPadArray = pNew;

            // done
            WP_ReplyToCommand(msg, true, false, nullptr, 0);
        }
        else
        {
            // failed to create instance
        }
    }

    return false;
}

bool CLR_DBG_Debugger::Debugging_Value_GetStack(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_GetStack *)msg->m_payload;
    CLR_RT_StackFrame *call;
    bool isInline = false;

    if ((call = g_CLR_DBG_Debugger->CheckStackFrame(cmd->m_pid, cmd->m_depth, isInline)) != nullptr)
    {
        CLR_RT_HeapBlock *array;
        CLR_UINT32 num;
#ifndef NANOCLR_NO_IL_INLINE
        CLR_RT_MethodDef_Instance &md = isInline ? call->m_inlineFrame->m_frame.m_call : call->m_call;
#else
        CLR_RT_MethodDef_Instance &md = call->m_call;
#endif

        switch (cmd->m_kind)
        {
            case CLR_DBG_Commands::Debugging_Value_GetStack::c_Argument:
#ifndef NANOCLR_NO_IL_INLINE
                array = isInline ? call->m_inlineFrame->m_frame.m_args : call->m_arguments;
                num = isInline ? md.target->argumentsCount : md.target->argumentsCount;
#else
                array = call->m_arguments;
                num = call->m_call.target->argumentsCount;
#endif
                break;

            case CLR_DBG_Commands::Debugging_Value_GetStack::c_Local:
#ifndef NANOCLR_NO_IL_INLINE
                array = isInline ? call->m_inlineFrame->m_frame.m_locals : call->m_locals;
                num = isInline ? md.target->localsCount : md.target->localsCount;
#else
                array = call->m_locals;
                num = call->m_call.target->localsCount;
#endif
                break;

            case CLR_DBG_Commands::Debugging_Value_GetStack::c_EvalStack:
#ifndef NANOCLR_NO_IL_INLINE
                array = isInline ? call->m_inlineFrame->m_frame.m_evalStack : call->m_evalStack;
                num = isInline ? (CLR_UINT32)(call->m_evalStack - call->m_inlineFrame->m_frame.m_evalStack)
                               : (CLR_UINT32)call->TopValuePosition();
#else
                array = call->m_evalStack;
                num = (CLR_UINT32)call->TopValuePosition();
#endif
                break;

            default:
                return false;
        }

        if (cmd->m_index >= num)
        {
            return false;
        }

        CLR_RT_HeapBlock *blk = &array[cmd->m_index];
        CLR_RT_HeapBlock *reference = nullptr;
        CLR_RT_HeapBlock tmp;
        CLR_RT_TypeDef_Instance *pTD = nullptr;
        CLR_RT_TypeDef_Instance td;

        if (cmd->m_kind != CLR_DBG_Commands::Debugging_Value_GetStack::c_EvalStack && IsBlockEnumMaybe(blk))
        {
            CLR_RT_TypeDescriptor desc{};
            NanoCLRDataType targetDataType;

#ifndef NANOCLR_NO_IL_INLINE
            const CLR_RT_HeapBlock *args = isInline ? call->m_inlineFrame->m_frame.m_args : call->m_arguments;
#else
            const CLR_RT_HeapBlock *args = call->m_arguments;
#endif

            if (SUCCEEDED(GetStackSlotType(
                    md,
                    args,
                    cmd->m_kind == CLR_DBG_Commands::Debugging_Value_GetStack::c_Argument,
                    cmd->m_index,
                    desc,
                    targetDataType)))
            {
                if (c_CLR_RT_DataTypeLookup[blk->DataType()].m_sizeInBytes == sizeof(CLR_INT32) &&
                    c_CLR_RT_DataTypeLookup[targetDataType].m_sizeInBytes < sizeof(CLR_INT32))
                {
                    tmp.Assign(*blk);
                    tmp.ChangeDataType(targetDataType);

                    reference = blk;
                    blk = &tmp;
                }

                // Check for enum
                if (desc.m_handlerCls.target->IsEnum())
                {
                    td = desc.m_handlerCls;
                    pTD = &td;
                }
            }
        }

        // WP_ReplyToCommand(msg, g_CLR_DBG_Debugger->GetValue(msg, blk, reference, pTD), false, nullptr, 0);
        return g_CLR_DBG_Debugger->GetValue(msg, blk, reference, pTD);

        return true;
    }

    return false;
}

bool CLR_DBG_Debugger::Debugging_Value_GetField(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_GetField *)msg->m_payload;
    CLR_RT_HeapBlock *blk = HandleToHeapBlock(cmd->m_heapblock);
    CLR_RT_HeapBlock *reference = nullptr;
    CLR_RT_HeapBlock tmp;
    CLR_RT_TypeDescriptor desc;
    CLR_RT_TypeDef_Instance td;
    CLR_RT_TypeDef_Instance *pTD = nullptr;
    CLR_RT_FieldDef_Instance inst;
    CLR_UINT32 offset;

    if (blk != nullptr && cmd->m_offset > 0)
    {
        if (FAILED(desc.InitializeFromObject(*blk)))
        {
            return false;
        }

        td = desc.m_handlerCls;
        offset = cmd->m_offset - 1;

        while (true)
        {
            CLR_UINT32 iFields = td.target->instanceFieldsCount;
            CLR_UINT32 totalFields = td.CrossReference().totalFields;
            CLR_UINT32 dFields = totalFields - iFields;

            if (offset >= dFields)
            {
                offset -= dFields;
                break;
            }

            if (!td.SwitchToParent())
            {
                return false;
            }
        }

        cmd->m_fd.Set(td.Assembly(), td.target->firstInstanceField + offset);
    }

    if (!g_CLR_DBG_Debugger->CheckFieldDef(cmd->m_fd, inst))
    {
        return false;
    }

    CLR_RT_TypeSpec_Index owner;
    owner.Clear();

    if (blk == nullptr)
    {
        CLR_RT_TypeDef_Instance declaring{};

        if (!declaring.InitializeFromField(inst) || declaring.target->genericParamCount > 0)
        {
            return false;
        }

        blk = CLR_RT_ExecutionEngine::AccessStaticField(cmd->m_fd);
    }
    else
    {
        if (cmd->m_offset == 0)
        {
            cmd->m_offset = inst.CrossReference().offset;
        }

        if (cmd->m_offset == 0)
        {
            return false;
        }

        switch (blk->DataType())
        {
            case DATATYPE_CLASS:
            case DATATYPE_VALUETYPE:
                break;

            default:
                if (FAILED(blk->EnsureObjectReference(blk)))
                    return false;
                break;
        }

        CLR_RT_TypeDef_Instance declaring{};

        if (declaring.InitializeFromField(inst))
        {
            GetClosedOwnerFromObject(blk, declaring, owner);
        }

        switch (blk->DataType())
        {
            case DATATYPE_DATETIME: // Special case.
            case DATATYPE_TIMESPAN: // Special case.
                tmp.SetInteger((CLR_INT64)blk->NumericByRefConst().s8);
                reference = blk;
                blk = &tmp;
                break;

            default:
                blk = &blk[cmd->m_offset];
                break;
        }
    }

    if (IsBlockEnumMaybe(blk))
    {
        if (SUCCEEDED(desc.InitializeFromFieldDefinition(inst, NANOCLR_INDEX_IS_VALID(owner) ? &owner : nullptr)))
        {
            if (desc.m_handlerCls.target->IsEnum())
            {
                pTD = &desc.m_handlerCls;
            }
        }
    }

    // WP_ReplyToCommand(msg, g_CLR_DBG_Debugger->GetValue(msg, blk, reference, pTD), false, nullptr, 0);
    return g_CLR_DBG_Debugger->GetValue(msg, blk, reference, pTD);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Value_GetGenericStaticField(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_GetGenericStaticField *)msg->m_payload;
    CLR_RT_FieldDef_Instance inst{};
    CLR_RT_TypeDef_Instance declaring{};
    CLR_RT_GenericInstance *record = nullptr;
    CLR_RT_HeapBlock *blk = nullptr;
    CLR_RT_TypeDescriptor desc{};
    CLR_RT_TypeDef_Instance *pTD = nullptr;
    const size_t nodesOffset = offsetof(CLR_DBG_Commands::Debugging_Value_GetGenericStaticField, m_nodes);

    if (msg->m_header.m_size < nodesOffset || !HasGenericNodes(msg, nodesOffset, cmd->m_typeNodes) ||
        !g_CLR_DBG_Debugger->CheckFieldDef(cmd->m_fd, inst) || !declaring.InitializeFromField(inst) ||
        !g_CLR_DBG_Debugger->FindClosedType(cmd->m_nodes, cmd->m_typeNodes, declaring, record))
    {
        return false;
    }

    for (CLR_UINT32 i = 0; record->m_fields != nullptr && i < record->m_count; i++)
    {
        if (record->m_fieldDefs[i].data == cmd->m_fd.data)
        {
            blk = &record->m_fields[i];
        }
    }

    if (blk == nullptr)
    {
        return false;
    }

    if (IsBlockEnumMaybe(blk) && SUCCEEDED(desc.InitializeFromFieldDefinition(inst, &record->m_self)) &&
        desc.m_handlerCls.target->IsEnum())
    {
        pTD = &desc.m_handlerCls;
    }

    return g_CLR_DBG_Debugger->GetValue(msg, blk, nullptr, pTD);
}

bool CLR_DBG_Debugger::Debugging_Value_GetArray(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_GetArray *)msg->m_payload;
    CLR_RT_HeapBlock *blk = nullptr;
    CLR_RT_HeapBlock *reference = nullptr;
    CLR_RT_HeapBlock tmp;
    CLR_RT_HeapBlock ref;
    CLR_RT_TypeDef_Instance *pTD = nullptr;
    CLR_RT_TypeDef_Instance td;

    tmp.SetObjectReference(HandleToHeapBlock(cmd->m_heapblock));

    if (SUCCEEDED(ref.InitializeArrayReference(tmp, cmd->m_index)))
    {
        CLR_RT_HeapBlock_Array *array = ref.Array();

        if (array->m_fReference)
        {
            blk = (CLR_RT_HeapBlock *)array->GetElement(cmd->m_index);
        }
        else if (array->IsStoragePointer())
        {
            // TODO need to handle this case properly
            ASSERT(FALSE);
        }
        else
        {
            if (FAILED(tmp.LoadFromReference(ref)))
            {
                return false;
            }

            blk = &tmp;
            reference = (CLR_RT_HeapBlock *)-1;
        }

        if (IsBlockEnumMaybe(blk))
        {
            if (td.InitializeFromIndex(array->ReflectionDataConst().data.type))
            {
                if (td.target->IsEnum())
                {
                    pTD = &td;
                }
            }
        }
    }

    // WP_ReplyToCommand(msg, g_CLR_DBG_Debugger->GetValue(msg, blk, reference, pTD), false, nullptr, 0);
    return g_CLR_DBG_Debugger->GetValue(msg, blk, reference, pTD);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Value_GetBlock(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_GetBlock *)msg->m_payload;
    CLR_RT_HeapBlock *blk = HandleToHeapBlock(cmd->m_heapblock);

    // WP_ReplyToCommand(msg, g_CLR_DBG_Debugger->GetValue(msg, blk, nullptr, nullptr), false, nullptr, 0);
    return g_CLR_DBG_Debugger->GetValue(msg, blk, nullptr, nullptr);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Value_GetScratchPad(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_GetScratchPad *)msg->m_payload;
    CLR_RT_HeapBlock *blk = GetScratchPad_Helper(cmd->m_index);

    WP_ReplyToCommand(msg, g_CLR_DBG_Debugger->GetValue(msg, blk, nullptr, nullptr), false, nullptr, 0);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Value_SetBlock(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_SetBlock *)msg->m_payload;
    CLR_RT_HeapBlock *blk = HandleToHeapBlock(cmd->m_heapblock);

    bool success =
        cmd->m_dt < DATATYPE_FIRST_INVALID && SetBlockHelper(blk, (NanoCLRDataType)cmd->m_dt, cmd->m_builtinValue);

    WP_ReplyToCommand(msg, success, false, nullptr, 0);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Value_SetArray(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_SetArray *)msg->m_payload;
    auto *array = (CLR_RT_HeapBlock_Array *)HandleToHeapBlock(cmd->m_heapblock);
    CLR_RT_HeapBlock tmp;

    tmp.SetObjectReference(HandleToHeapBlock(cmd->m_heapblock));

    //
    // We can only set values in arrays of primitive types.
    //
    if (array != nullptr && !array->m_fReference)
    {
        CLR_RT_HeapBlock ref;

        if (SUCCEEDED(ref.InitializeArrayReference(tmp, cmd->m_index)))
        {
            if (SUCCEEDED(tmp.LoadFromReference(ref)))
            {
                if (SetBlockHelper(&tmp, tmp.DataType(), cmd->m_builtinValue))
                {
                    if (SUCCEEDED(tmp.StoreToReference(ref, 0)))
                    {
                        WP_ReplyToCommand(msg, true, false, nullptr, 0);
                    }
                }
            }
        }
    }

    return false;
}

//--//

bool CLR_DBG_Debugger::Debugging_Value_AllocateObject(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_AllocateObject *)msg->m_payload;
    CLR_RT_HeapBlock *blk = nullptr;
    CLR_RT_HeapBlock *ptr = GetScratchPad_Helper(cmd->m_index);

    if (ptr)
    {
        if (SUCCEEDED(g_CLR_RT_ExecutionEngine.NewObjectFromIndex(*ptr, cmd->m_td)))
        {
            blk = ptr;
        }
    }

    // WP_ReplyToCommand(msg, g_CLR_DBG_Debugger->GetValue(msg, blk, nullptr, nullptr), false, nullptr, 0);
    return g_CLR_DBG_Debugger->GetValue(msg, blk, nullptr, nullptr);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Value_AllocateGenericObject(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_AllocateGenericObject *)msg->m_payload;
    const size_t nodesOffset = offsetof(CLR_DBG_Commands::Debugging_Value_AllocateGenericObject, m_nodes);

    if (msg->m_header.m_size < nodesOffset || cmd->m_typeNodes == 0 ||
        !HasGenericNodes(msg, nodesOffset, cmd->m_typeNodes))
    {
        return false;
    }

    CLR_RT_HeapBlock *ptr = GetScratchPad_Helper(cmd->m_index);
    CLR_RT_GenericInstance *record = nullptr;
    CLR_RT_TypeSpec_Instance spec{};
    CLR_RT_TypeDef_Index td = cmd->m_nodes[0].m_td;

    if (ptr == nullptr || !g_CLR_DBG_Debugger->FindClosedType(cmd->m_nodes, cmd->m_typeNodes, td, record) ||
        !spec.InitializeFromIndex(record->m_self) ||
        FAILED(g_CLR_RT_ExecutionEngine.NewObjectFromIndex(*ptr, td, &spec)))
    {
        return false;
    }

    return g_CLR_DBG_Debugger->GetValue(msg, ptr, nullptr, nullptr);
}

bool CLR_DBG_Debugger::Debugging_Value_AllocateString(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_AllocateString *)msg->m_payload;
    CLR_RT_HeapBlock *blk = nullptr;
    CLR_RT_HeapBlock *ptr = GetScratchPad_Helper(cmd->m_index);

    if (ptr)
    {
        CLR_RT_HeapBlock_String *str = CLR_RT_HeapBlock_String::CreateInstance(*ptr, cmd->m_size);

        if (str)
        {
            auto *dst = (char *)str->StringText();

            //
            // Fill the string with spaces, it will be set at a later stage.
            //
            memset(dst, ' ', cmd->m_size);
            dst[cmd->m_size] = 0;

            blk = ptr;
        }
    }

    // WP_ReplyToCommand(msg, g_CLR_DBG_Debugger->GetValue(msg, blk, nullptr, nullptr), false, nullptr, 0);
    return g_CLR_DBG_Debugger->GetValue(msg, blk, nullptr, nullptr);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Value_AllocateArray(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_AllocateArray *)msg->m_payload;
    CLR_RT_HeapBlock *blk = nullptr;
    CLR_RT_HeapBlock *ptr = GetScratchPad_Helper(cmd->m_index);

    if (ptr)
    {
        CLR_RT_ReflectionDef_Index reflex;

        reflex.kind = REFLECTION_TYPE;
        reflex.levels = cmd->m_depth;
        reflex.data.type = cmd->m_td;

        if (SUCCEEDED(CLR_RT_HeapBlock_Array::CreateInstance(*ptr, cmd->m_numOfElements, reflex)))
        {
            blk = ptr;
        }
    }

    // WP_ReplyToCommand(msg, g_CLR_DBG_Debugger->GetValue(msg, blk, nullptr, nullptr), false, nullptr, 0);
    return g_CLR_DBG_Debugger->GetValue(msg, blk, nullptr, nullptr);

    return true;
}

#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

#if defined(NANOCLR_PROFILE_NEW)
bool CLR_DBG_Debugger::Profiling_Command(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    CLR_DBG_Debugger *dbg = g_CLR_DBG_Debugger;
    auto *cmd = (CLR_DBG_Commands::Profiling_Command *)msg->m_payload;
    CLR_UINT8 command = cmd->m_command;

    switch (command)
    {
        case CLR_DBG_Commands::Profiling_Command::c_Command_ChangeConditions:
            WP_ReplyToCommand(msg, dbg->Profiling_ChangeConditions(msg), false, nullptr, 0);
            break;

        case CLR_DBG_Commands::Profiling_Command::c_Command_FlushStream:
            WP_ReplyToCommand(msg, dbg->Profiling_FlushStream(msg), false, nullptr, 0);
            break;

        default:
            return false;
    }

    return true;
}

bool CLR_DBG_Debugger::Profiling_ChangeConditions(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    auto *parent_cmd = (CLR_DBG_Commands::Profiling_Command *)msg->m_payload;
    auto *cmd = (CLR_DBG_Commands::Profiling_ChangeConditions *)&parent_cmd[1];

    g_CLR_RT_ExecutionEngine.m_iProfiling_Conditions |= cmd->m_set;
    g_CLR_RT_ExecutionEngine.m_iProfiling_Conditions &= ~cmd->m_reset;

    CLR_DBG_Commands::Profiling_Command::Reply cmdReply;

    cmdReply.m_raw = g_CLR_RT_ExecutionEngine.m_iProfiling_Conditions;

    WP_ReplyToCommand(msg, true, false, &cmdReply, sizeof(cmdReply));

    _ASSERTE(FIMPLIES(CLR_EE_PRF_IS(Allocations), CLR_EE_PRF_IS(Enabled)));
    _ASSERTE(FIMPLIES(CLR_EE_PRF_IS(Calls), CLR_EE_PRF_IS(Enabled)));

    if ((cmd->m_set & CLR_RT_ExecutionEngine::c_fProfiling_Enabled) != 0)
    {
        g_CLR_PRF_Profiler.SendMemoryLayout();
    }

    return true;
}

bool CLR_DBG_Debugger::Profiling_FlushStream(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    CLR_DBG_Commands::Profiling_Command::Reply cmdReply;

    g_CLR_PRF_Profiler.Stream_Flush();

    cmdReply.m_raw = 0;

    WP_ReplyToCommand(msg, true, false, &cmdReply, sizeof(CLR_DBG_Commands::Profiling_Command::Reply));

    return true;
}

#endif // #if defined(NANOCLR_PROFILE_NEW)

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

//--//

struct AnalyzeObject
{
    CLR_RT_HeapBlock *m_ptr;
    bool m_fNull;
    bool m_fBoxed;
    bool m_fCanBeNull;
    CLR_RT_TypeDescriptor m_desc;
    CLR_RT_HeapBlock m_value;
};

static HRESULT AnalyzeObject_Helper(CLR_RT_HeapBlock *ptr, AnalyzeObject &ao)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    NANOCLR_HEADER();

    if (ptr && ptr->DataType() == DATATYPE_BYREF)
        ptr = ptr->Dereference();

    ao.m_ptr = ptr;

    if (ptr == nullptr || (ptr->DataType() == DATATYPE_OBJECT && ptr->Dereference() == nullptr))
    {
        ao.m_fNull = true;
        ao.m_fBoxed = false;
        ao.m_fCanBeNull = true;
    }
    else
    {
        NANOCLR_CHECK_HRESULT(ao.m_desc.InitializeFromObject(*ptr));

        ao.m_fNull = false;
        ao.m_fBoxed = (ptr->DataType() == DATATYPE_OBJECT && ptr->Dereference()->IsBoxed());

        switch (ao.m_desc.m_flags & CLR_RT_DataTypeLookup::c_SemanticMask2 & ~CLR_RT_DataTypeLookup::c_SemanticMask)
        {
            case CLR_RT_DataTypeLookup::c_Array:
            case CLR_RT_DataTypeLookup::c_ArrayList:
                ao.m_fCanBeNull = true;
                break;
            default:
            {
                switch (ao.m_desc.m_flags & CLR_RT_DataTypeLookup::c_SemanticMask)
                {
                    case CLR_RT_DataTypeLookup::c_Primitive:
                    case CLR_RT_DataTypeLookup::c_ValueType:
                    case CLR_RT_DataTypeLookup::c_Enum:
                        ao.m_fCanBeNull =
                            ao.m_fBoxed || (ao.m_desc.m_handlerCls.data == g_CLR_RT_WellKnownTypes.String.data);
                        break;

                    default:
                        ao.m_fCanBeNull = true;
                        break;
                }

                break;
            }
        }
    }

    NANOCLR_NOCLEANUP();
}

static HRESULT Assign_Helper(CLR_RT_HeapBlock *blkDst, CLR_RT_HeapBlock *blkSrc)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    NANOCLR_HEADER();

    AnalyzeObject aoDst;
    AnalyzeObject aoSrc;
    CLR_RT_HeapBlock srcVal;

    srcVal.SetObjectReference(nullptr);
    CLR_RT_ProtectFromGC gc(srcVal);

    NANOCLR_CHECK_HRESULT(AnalyzeObject_Helper(blkDst, aoDst));
    NANOCLR_CHECK_HRESULT(AnalyzeObject_Helper(blkSrc, aoSrc));

    if (aoSrc.m_fNull)
    {
        if (aoDst.m_fCanBeNull == false)
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
        }

        NANOCLR_CHECK_HRESULT(srcVal.StoreToReference(*blkDst, 0));
    }
    else
    {
        NANOCLR_CHECK_HRESULT(srcVal.LoadFromReference(*blkSrc));

        if (aoDst.m_fNull)
        {
            if (aoSrc.m_fCanBeNull == false)
            {
                NANOCLR_CHECK_HRESULT(srcVal.PerformBoxing(aoSrc.m_desc.m_handlerCls));
            }

            blkDst->Assign(srcVal);
        }
        else
        {
            if (srcVal.IsAValueType())
            {
                if (blkDst->IsAValueType() == false)
                {
                    NANOCLR_CHECK_HRESULT(srcVal.PerformBoxing(aoSrc.m_desc.m_handlerCls));
                }
            }
            else
            {
                if (blkDst->IsAValueType() == true)
                {
                    NANOCLR_CHECK_HRESULT(srcVal.PerformUnboxing(aoSrc.m_desc.m_handlerCls));
                }
            }

            NANOCLR_CHECK_HRESULT(blkDst->Reassign(srcVal));
        }
    }

    NANOCLR_NOCLEANUP();
}

bool CLR_DBG_Debugger::Debugging_Value_Assign(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Value_Assign *)msg->m_payload;
    CLR_RT_HeapBlock *blkDst = HandleToHeapBlock(cmd->m_heapblockDst);
    CLR_RT_HeapBlock *blkSrc = HandleToHeapBlock(cmd->m_heapblockSrc);

    if (blkDst && FAILED(Assign_Helper(blkDst, blkSrc)))
    {
        blkDst = nullptr;
    }

    // WP_ReplyToCommand(msg, g_CLR_DBG_Debugger->GetValue(msg, blkDst, nullptr, nullptr), false, nullptr, 0);
    return g_CLR_DBG_Debugger->GetValue(msg, blkDst, nullptr, nullptr);

    return true;
}

//--//

bool CLR_DBG_Debugger::Debugging_TypeSys_Assemblies(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    int num = 0;
    CLR_RT_Assembly_Index assemblies[CLR_RT_TypeSystem::c_MaxAssemblies];

    memset(assemblies, 0, sizeof(assemblies));

    NANOCLR_FOREACH_ASSEMBLY(g_CLR_RT_TypeSystem)
    {
        assemblies[num++].Set(pASSM->assemblyIndex);
    }
    NANOCLR_FOREACH_ASSEMBLY_END();

    WP_ReplyToCommand(msg, true, false, assemblies, sizeof(CLR_RT_Assembly_Index) * num);

    return true;
}

bool CLR_DBG_Debugger::Debugging_TypeSys_AppDomains(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
#if defined(NANOCLR_APPDOMAINS)

    int num = 0;
    CLR_UINT32 appDomainIDs[256];

    NANOCLR_FOREACH_NODE(CLR_RT_AppDomain, appDomain, g_CLR_RT_ExecutionEngine.m_appDomains)
    {
        appDomainIDs[num++] = appDomain->m_id;

        if (num >= ARRAYSIZE(appDomainIDs))
        {
            break;
        }
    }
    NANOCLR_FOREACH_NODE_END();

    WP_ReplyToCommand(msg, true, false, appDomainIDs, sizeof(CLR_UINT32) * num);

    return true;
#else
    (void)msg;
    return false;
#endif
}

//--//

bool CLR_DBG_Debugger::Debugging_Resolve_AppDomain(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
#if defined(NANOCLR_APPDOMAINS)

    CLR_DBG_Commands::Debugging_Resolve_AppDomain *cmd =
        (CLR_DBG_Commands::Debugging_Resolve_AppDomain *)msg->m_payload;
    CLR_RT_AppDomain *appDomain = g_CLR_DBG_Debugger->GetAppDomainFromID(cmd->m_id);
    CLR_UINT32 numAssemblies = 0;
    CLR_DBG_Commands::Debugging_Resolve_AppDomain::Reply *cmdReply;
    CLR_UINT8
    buf[sizeof(CLR_DBG_Commands::Debugging_Resolve_AppDomain::Reply) +
        sizeof(CLR_RT_Assembly_Index) * CLR_RT_TypeSystem::c_MaxAssemblies];
    size_t count;
    const char *name;
    CLR_RT_Assembly_Index *pAssemblyIndex;

    if (appDomain)
    {
        cmdReply = (CLR_DBG_Commands::Debugging_Resolve_AppDomain::Reply *)&buf;

        cmdReply->m_state = appDomain->m_state;

        name = appDomain->m_strName->StringText();
        count = __min(hal_strlen_s(name) + 1, sizeof(cmdReply->m_szName) - 1);

        hal_strncpy_s(cmdReply->m_szName, ARRAYSIZE(cmdReply->m_szName), name, count);

        pAssemblyIndex = (CLR_RT_Assembly_Index *)(&cmdReply->m_assemblies);

        NANOCLR_FOREACH_ASSEMBLY_IN_APPDOMAIN(appDomain)
        {
            pAssemblyIndex->Set(pASSM->m_index);
            pAssemblyIndex++;
            numAssemblies++;
        }
        NANOCLR_FOREACH_ASSEMBLY_IN_APPDOMAIN_END();

        WP_ReplyToCommand(
            msg,
            true,
            false,
            cmdReply,
            sizeof(*cmdReply) + sizeof(CLR_RT_Assembly_Index) * (numAssemblies - 1));
    }
    else
    {
        // no app
        return false;
    }

    return true;
#else
    (void)msg;
    return false;
#endif
}

bool CLR_DBG_Debugger::Debugging_Resolve_Assembly(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_DBG_Commands::Debugging_Resolve_Assembly::Reply *cmdReply;

    auto *cmd = (CLR_DBG_Commands::Debugging_Resolve_Assembly *)msg->m_payload;
    CLR_RT_Assembly *assm = g_CLR_DBG_Debugger->IsGoodAssembly(cmd->m_index.Assembly());

#ifdef TARGET_RAM_CONSTRAINED
    // try allocating memory for reply struct
    cmdReply = (CLR_DBG_Commands::Debugging_Resolve_Assembly::Reply *)platform_malloc(
        sizeof(CLR_DBG_Commands::Debugging_Resolve_Assembly::Reply));
#else
    CLR_DBG_Commands::Debugging_Resolve_Assembly::Reply reply;
    cmdReply = &reply;
#endif

    // sanity check
    if (cmdReply != nullptr)
    {
        if (assm)
        {
#if defined(VIRTUAL_DEVICE)
            // append path
            if (assm->path != nullptr)
            {
                sprintf_s(cmdReply->m_szName, ARRAYSIZE(cmdReply->m_szName), "%s,%s", assm->name, assm->path->c_str());
            }
            else
#endif
            {
                hal_strncpy_s(
                    cmdReply->m_szName,
                    ARRAYSIZE(cmdReply->m_szName),
                    assm->name,
                    MAXSTRLEN(cmdReply->m_szName));
            }

            cmdReply->m_flags = assm->flags;
            cmdReply->m_version = assm->header->version;

            WP_ReplyToCommand(msg, true, false, cmdReply, sizeof(CLR_DBG_Commands::Debugging_Resolve_Assembly::Reply));

#ifdef TARGET_RAM_CONSTRAINED
            // free memory
            platform_free(cmdReply);
#endif

            return true;
        }
    }

    return false;
}

bool CLR_DBG_Debugger::Debugging_Resolve_Type(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_RT_TypeDef_Instance inst;
    CLR_DBG_Commands::Debugging_Resolve_Type::Reply *cmdReply;

    auto *cmd = (CLR_DBG_Commands::Debugging_Resolve_Type *)msg->m_payload;

#ifdef TARGET_RAM_CONSTRAINED
    // try allocating memory for reply struct
    cmdReply = (CLR_DBG_Commands::Debugging_Resolve_Type::Reply *)platform_malloc(
        sizeof(CLR_DBG_Commands::Debugging_Resolve_Type::Reply));
#else
    CLR_DBG_Commands::Debugging_Resolve_Type::Reply reply;
    cmdReply = &reply;
#endif

    // sanity check
    if (cmdReply != nullptr)
    {
        if (g_CLR_DBG_Debugger->CheckTypeDef(cmd->m_td, inst))
        {
            char *szBuffer = cmdReply->m_type;
            size_t iBuffer = MAXSTRLEN(cmdReply->m_type);

            if (SUCCEEDED(g_CLR_RT_TypeSystem.BuildTypeName(inst, szBuffer, iBuffer)))
            {
                WP_ReplyToCommand(msg, true, false, cmdReply, sizeof(CLR_DBG_Commands::Debugging_Resolve_Type::Reply));

#ifdef TARGET_RAM_CONSTRAINED
                // free memory
                platform_free(cmdReply);
#endif

                return true;
            }
        }
    }

    return false;
}

bool CLR_DBG_Debugger::Debugging_Resolve_Field(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_DBG_Commands::Debugging_Resolve_Field::Reply *cmdReply;
    CLR_RT_FieldDef_Instance inst;

    auto *cmd = (CLR_DBG_Commands::Debugging_Resolve_Field *)msg->m_payload;

#ifdef TARGET_RAM_CONSTRAINED
    // try allocating memory for reply struct
    cmdReply = (CLR_DBG_Commands::Debugging_Resolve_Field::Reply *)platform_malloc(
        sizeof(CLR_DBG_Commands::Debugging_Resolve_Field::Reply));
#else
    CLR_DBG_Commands::Debugging_Resolve_Field::Reply reply;
    cmdReply = &reply;
#endif

    // sanity check
    if (cmdReply != nullptr)
    {

        if (g_CLR_DBG_Debugger->CheckFieldDef(cmd->m_fd, inst))
        {
            char *szBuffer = cmdReply->m_name;
            size_t iBuffer = MAXSTRLEN(cmdReply->m_name);

            if (SUCCEEDED(g_CLR_RT_TypeSystem.BuildFieldName(inst, szBuffer, iBuffer)))
            {
                CLR_RT_TypeDef_Instance instClass{};
                instClass.InitializeFromField(inst);

                cmdReply->m_td = instClass;
                cmdReply->m_index = inst.CrossReference().offset;

                WP_ReplyToCommand(msg, true, false, cmdReply, sizeof(CLR_DBG_Commands::Debugging_Resolve_Field::Reply));

#ifdef TARGET_RAM_CONSTRAINED
                // free memory
                platform_free(cmdReply);
#endif

                return true;
            }
        }
    }

    return false;
}

bool CLR_DBG_Debugger::Debugging_Resolve_Method(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_DBG_Commands::Debugging_Resolve_Method::Reply *cmdReply;
    CLR_RT_MethodDef_Instance inst;
    CLR_RT_TypeDef_Instance instOwner{};

    auto *cmd = (CLR_DBG_Commands::Debugging_Resolve_Method *)msg->m_payload;

#ifdef TARGET_RAM_CONSTRAINED
    // try allocating memory for reply struct
    cmdReply = (CLR_DBG_Commands::Debugging_Resolve_Method::Reply *)platform_malloc(
        sizeof(CLR_DBG_Commands::Debugging_Resolve_Method::Reply));
#else
    CLR_DBG_Commands::Debugging_Resolve_Method::Reply reply;
    cmdReply = &reply;
#endif

    // sanity check
    if (cmdReply != nullptr)
    {

        if (g_CLR_DBG_Debugger->CheckMethodDef(cmd->m_md, inst) && instOwner.InitializeFromMethod(inst))
        {
            char *szBuffer = cmdReply->m_method;
            size_t iBuffer = MAXSTRLEN(cmdReply->m_method);

            cmdReply->m_td.data = instOwner.data;

            CLR_SafeSprintf(szBuffer, iBuffer, "%s", inst.assembly->GetString(inst.target->name));

            WP_ReplyToCommand(msg, true, false, cmdReply, sizeof(CLR_DBG_Commands::Debugging_Resolve_Method::Reply));

#ifdef TARGET_RAM_CONSTRAINED
            // free memory
            platform_free(cmdReply);
#endif
            return true;
        }
    }

    return false;
}

bool CLR_DBG_Debugger::Debugging_Resolve_VirtualMethod(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Resolve_VirtualMethod *)msg->m_payload;
    CLR_DBG_Commands::Debugging_Resolve_VirtualMethod::Reply cmdReply{};
    CLR_RT_TypeDef_Index cls;
    CLR_RT_MethodDef_Index md;
    CLR_RT_HeapBlock *obj = HandleToHeapBlock(cmd->m_obj);

    cmdReply.m_md.Clear();

    if (obj != nullptr && SUCCEEDED(CLR_RT_TypeDescriptor::ExtractTypeIndexFromObject(*obj, cls)))
    {
        if (g_CLR_RT_EventCache.FindVirtualMethod(cls, cmd->m_md, md))
        {
            cmdReply.m_md = md;
        }
    }

    WP_ReplyToCommand(msg, true, false, &cmdReply, sizeof(cmdReply));

    return true;
}

#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

//--//

bool CLR_DBG_Debugger::Debugging_Deployment_Status(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    CLR_DBG_Commands::Debugging_Deployment_Status::Reply *cmdReply;
    CLR_UINT32 totLength;
    CLR_UINT32 deploySectorsNum = 0;
    CLR_UINT32 deploySectorStart = 0;
    CLR_UINT32 deployLength = 0;

    // find the first device in list with DEPLOYMENT blocks
    if (m_deploymentStorageDevice != nullptr)
    {
        BlockStorageStream stream;

        if (BlockStorageStream_InitializeWithBlockStorageDevice(
                &stream,
                BlockUsage_DEPLOYMENT,
                m_deploymentStorageDevice))
        {
            do
            {
                if (deploySectorsNum == 0)
                {
                    deploySectorStart = BlockStorageStream_CurrentAddress(&stream);
                }

                deployLength += stream.Length;
                deploySectorsNum++;

            } while (BlockStorageStream_NextStream(&stream) &&
                     stream.BaseAddress == (deploySectorStart + deployLength));
        }

        totLength = sizeof(CLR_DBG_Commands::Debugging_Deployment_Status::Reply);

        cmdReply = (CLR_DBG_Commands::Debugging_Deployment_Status::Reply *)CLR_RT_Memory::Allocate(totLength, true);

        if (!cmdReply)
        {
            return false;
        }

        CLR_RT_Memory::ZeroFill(cmdReply, totLength);

        cmdReply->EntryPoint = g_CLR_RT_TypeSystem.m_entryPoint.data;
        cmdReply->StorageStart = deploySectorStart;
        cmdReply->StorageLength = deployLength;

        WP_ReplyToCommand(msg, true, false, cmdReply, totLength);

        CLR_RT_Memory::Release(cmdReply);

        return true;
    }
    else
    {
        WP_ReplyToCommand(msg, true, false, NULL, 0);

        return false;
    }
}

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

bool CLR_DBG_Debugger::Debugging_Info_SetJMC_Method(const CLR_RT_MethodDef_Index &idx, bool fJMC)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    CLR_RT_MethodDef_Instance inst;

    if (!CheckMethodDef(idx, inst))
    {
        return false;
    }

    if (!inst.target->HasILBody())
    {
        return false;
    }

    inst.DebuggingInfo().SetJMC(fJMC);

    return true;
}

bool CLR_DBG_Debugger::Debugging_Info_SetJMC_Type(const CLR_RT_TypeDef_Index &idx, bool fJMC)
{
    NATIVE_PROFILE_CLR_DEBUGGER();
    const CLR_RECORD_TYPEDEF *td;
    CLR_RT_TypeDef_Instance inst;
    int totMethods;
    CLR_RT_MethodDef_Index md{};

    if (!CheckTypeDef(idx, inst))
        return false;

    td = inst.target;
    totMethods = td->virtualMethodCount + td->instanceMethodCount + td->staticMethodCount;

    for (int i = 0; i < totMethods; i++)
    {
        md.Set(idx.Assembly(), td->firstMethod + i);

        Debugging_Info_SetJMC_Method(md, fJMC);
    }

    return true;
}

bool CLR_DBG_Debugger::Debugging_Info_SetJMC(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    auto *cmd = (CLR_DBG_Commands::Debugging_Info_SetJMC *)msg->m_payload;
    bool fJMC = (cmd->m_fIsJMC != 0);

    switch (cmd->m_kind)
    {
        case REFLECTION_ASSEMBLY:
        {
            CLR_RT_Assembly *assm = g_CLR_DBG_Debugger->IsGoodAssembly(cmd->m_data.m_assm.Assembly());

            if (!assm)
            {
                return false;
            }

            for (int i = 0; i < assm->tablesSize[TBL_TypeDef]; i++)
            {
                CLR_RT_TypeDef_Index idx;

                idx.Set(cmd->m_data.m_assm.Assembly(), i);

                g_CLR_DBG_Debugger->Debugging_Info_SetJMC_Type(idx, fJMC);
            }

            WP_ReplyToCommand(msg, true, false, nullptr, 0);

            return true;
        }

        case REFLECTION_TYPE:
            WP_ReplyToCommand(
                msg,
                g_CLR_DBG_Debugger->Debugging_Info_SetJMC_Type(cmd->m_data.m_type, fJMC),
                false,
                nullptr,
                0);
            return true;

        case REFLECTION_METHOD:
            WP_ReplyToCommand(
                msg,
                g_CLR_DBG_Debugger->Debugging_Info_SetJMC_Method(cmd->m_data.m_method, fJMC),
                false,
                nullptr,
                0);
            return true;

        default:
            return false;
    }
}

#endif // NANOCLR_ENABLE_SOURCELEVELDEBUGGING

#if (CONFIG_NF_FEATURE_HAS_MCUBOOT)

//
// IFU (In-Field Update) Wire Protocol command handlers.
//
// These commands manage MCUboot images over the existing Wire Protocol transport
// during nanoCLR application time. They are only compiled for MCUboot enabled targets.
//
// The MCUboot porting layer (flash_map_backend) and the bootutil public API are
// reached directly here. The required include paths are added to the nanoCLR
// target by the board CMake when NF_FEATURE_HAS_MCUBOOT is enabled.
//

#include <stddef.h>
#include <flash_map_backend/flash_map_backend.h>
#include <sysflash/sysflash.h>
#include <mcuboot_config/mcuboot_config.h>
#include <bootutil/bootutil_public.h>
#include <bootutil/image.h>
#include <MCUboot_ImageSlotInfo.h>
#include <MCUboot_UpdateSession.h>

// The WP keeps no session state: the token of the session it holds is read back from the registry
static uint32_t Ifu_WireSessionToken(uint8_t image)
{
    return Ifu_SessionToken(image, UpdateSessionOwner_WireProtocol);
}

// Map a session outcome onto the wire error codes.
static uint32_t Ifu_StatusToWireError(UpdateSessionResult status)
{
    switch (status)
    {
        case UpdateSessionResult_Success:
            return Monitor_Image_Error_Success;
        case UpdateSessionResult_Busy:
        case UpdateSessionResult_BadToken:
            return Monitor_Image_Error_Busy;
        case UpdateSessionResult_BadOffset:
            return Monitor_Image_Error_BadOffset;
        case UpdateSessionResult_TooLarge:
            return Monitor_Image_Error_TooLarge;
        case UpdateSessionResult_BadMagic:
            return Monitor_Image_Error_BadMagic;
        case UpdateSessionResult_NoSlot:
        case UpdateSessionResult_BadArgument:
            return Monitor_Image_Error_BadArgument;
        case UpdateSessionResult_SwapInFlight:
            return Monitor_Image_Error_SetPending;
        case UpdateSessionResult_Incomplete:
        case UpdateSessionResult_BadTlv:
        case UpdateSessionResult_HashMismatch:
        case UpdateSessionResult_NoImage:
        case UpdateSessionResult_HeaderMismatch:
            return Monitor_Image_Error_BadImage;
        case UpdateSessionResult_FlashError:
        default:
            return Monitor_Image_Error_Write;
    }
}

bool CLR_DBG_Debugger::Monitor_ImageInfo(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    // number of MCUboot images on this target (CLR + optional deployment)
    const uint8_t imageCount = (uint8_t)MCUBOOT_IMAGE_NUMBER;

    // primary + secondary slot reported for each image
    const uint8_t slotsPerImage = 2;
    const uint8_t entryCount = (uint8_t)(imageCount * slotsPerImage);

    uint32_t replySize = sizeof(Monitor_ImageInfo_Reply) + (entryCount - 1) * sizeof(Monitor_ImageInfo_Entry);

    Monitor_ImageInfo_Reply *reply = (Monitor_ImageInfo_Reply *)platform_malloc(replySize);
    if (reply == NULL)
    {
        WP_ReplyToCommand(msg, false, false, NULL, 0);
        return false;
    }

    memset(reply, 0, replySize);
    reply->ImageCount = entryCount;

    uint8_t idx = 0;
    for (uint8_t image = 0; image < imageCount; image++)
    {
        // Derive confirmed/pending purely from boot_swap_type_multi()
        int swapType = boot_swap_type_multi(image);

        for (uint8_t slot = 0; slot < slotsPerImage; slot++)
        {
            Monitor_ImageInfo_Entry *entry = &reply->Images[idx++];

            Ifu_SlotSnapshot snapshot;
            Ifu_ReadSlotInfo(image, slot, &snapshot);

            entry->ImageIndex = image;
            entry->SlotIndex = slot;
            entry->ValidHeader = snapshot.TlvValid ? 1 : 0;
            entry->Version.majorVersion = snapshot.MajorVersion;
            entry->Version.minorVersion = snapshot.MinorVersion;
            entry->Version.revisionNumber = snapshot.RevisionNumber;
            entry->Version.buildNumber = snapshot.BuildNumber;

            if (snapshot.HeaderValid && snapshot.Bootable)
            {
                entry->Flags |= Monitor_Image_State_Bootable;
            }

            if (snapshot.HasHash)
            {
                memcpy(entry->Hash, snapshot.Hash, sizeof(entry->Hash));
            }

            if (slot == Monitor_Image_Slot_Primary)
            {
                // the primary slot holds the running image
                entry->Flags |= Monitor_Image_State_Active;

                if (swapType != BOOT_SWAP_TYPE_REVERT)
                {
                    entry->Flags |= Monitor_Image_State_Confirmed;
                }
            }
            else
            {
                if (swapType == BOOT_SWAP_TYPE_TEST || swapType == BOOT_SWAP_TYPE_PERM)
                {
                    // a scheduled swap from this slot is pending on the next reboot
                    entry->Flags |= Monitor_Image_State_Pending;

                    if (swapType == BOOT_SWAP_TYPE_PERM)
                    {
                        // the pending swap is permanent (no revert)
                        entry->Flags |= Monitor_Image_State_Permanent;
                    }
                }
                else if (swapType == BOOT_SWAP_TYPE_REVERT)
                {
                    // this slot holds the last known-good image, to be restored on revert
                    entry->Flags |= Monitor_Image_State_Confirmed;
                }
            }
        }
    }

    WP_ReplyToCommand(msg, true, false, reply, replySize);

    platform_free(reply);

    return true;
}

bool CLR_DBG_Debugger::Monitor_ImageWrite(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    Monitor_ImageWrite_Command *cmd = (Monitor_ImageWrite_Command *)msg->m_payload;

    Monitor_ImageWrite_Reply cmdReply;
    memset(&cmdReply, 0, sizeof(cmdReply));
    cmdReply.NextOffset = cmd->Offset;

    // number of data bytes carried in this chunk
    uint32_t headerBytes = offsetof(Monitor_ImageWrite_Command, Data);
    uint32_t dataLen = (msg->m_header.m_size > headerBytes) ? (msg->m_header.m_size - headerBytes) : 0;

    if (cmd->ImageIndex >= MCUBOOT_IMAGE_NUMBER)
    {
        cmdReply.ErrorCode = Monitor_Image_Error_BadArgument;
    }
    else if (cmd->SlotIndex == Monitor_Image_Slot_Secondary)
    {
        UpdateSessionResult status = UpdateSessionResult_Success;
        Ifu_Session session;

        if (cmd->Offset == 0)
        {
            status = Ifu_SessionStart(
                cmd->ImageIndex,
                UpdateSessionOwner_WireProtocol,
                cmd->TotalSize,
                (uint32_t)HAL_Time_CurrentSysTicks(),
                &session);
        }

        if (status == UpdateSessionResult_Success)
        {
            uint32_t nextOffset = 0;
            uint32_t token = Ifu_WireSessionToken(cmd->ImageIndex);

            // a zero-length write just reports the current position
            status = Ifu_SessionWrite(cmd->ImageIndex, token, cmd->Data, 0, &nextOffset);

            if (status == UpdateSessionResult_Success && cmd->Offset != nextOffset)
            {
                status = UpdateSessionResult_BadOffset;
                cmdReply.NextOffset = nextOffset;
            }

            if (status == UpdateSessionResult_Success)
            {
                status = Ifu_SessionWrite(cmd->ImageIndex, token, cmd->Data, dataLen, &nextOffset);
                cmdReply.NextOffset = nextOffset;
            }

            // final chunk: verify the staged image and schedule a one-time test-swap on the next reboot
            if (status == UpdateSessionResult_Success && cmd->TotalSize > 0 && nextOffset >= cmd->TotalSize)
            {
                status = Ifu_SessionComplete(cmd->ImageIndex, token, true, NULL);
            }
        }

        cmdReply.ErrorCode = Ifu_StatusToWireError(status);
    }
    else
    {
        // Primary slot (developer write path): direct, unverified, image at offset 0.
        int faId = Ifu_FlashAreaId(cmd->ImageIndex, cmd->SlotIndex);
        const struct flash_area *fa = NULL;

        if (faId == FLASH_SLOT_DOES_NOT_EXIST || flash_area_open((uint8_t)faId, &fa) != 0 || fa == NULL)
        {
            cmdReply.ErrorCode = Monitor_Image_Error_FlashOpen;
        }
        else
        {
            // first chunk: validate the MCUboot header magic, bounds-check, and erase the slot
            if (cmd->Offset == 0)
            {
                uint32_t magic = 0;

                if (dataLen >= sizeof(magic))
                {
                    memcpy(&magic, cmd->Data, sizeof(magic));
                }

                if (magic != IMAGE_MAGIC)
                {
                    cmdReply.ErrorCode = Monitor_Image_Error_BadMagic;
                }
                else if (cmd->TotalSize > fa->fa_size)
                {
                    cmdReply.ErrorCode = Monitor_Image_Error_TooLarge;
                }
                else if (flash_area_erase(fa, 0, fa->fa_size) != 0)
                {
                    cmdReply.ErrorCode = Monitor_Image_Error_Erase;
                }
            }

            if (cmdReply.ErrorCode == Monitor_Image_Error_Success)
            {
                if (cmd->Offset + dataLen > fa->fa_size)
                {
                    cmdReply.ErrorCode = Monitor_Image_Error_TooLarge;
                }
                else if (dataLen > 0 && flash_area_write(fa, cmd->Offset, cmd->Data, dataLen) != 0)
                {
                    cmdReply.ErrorCode = Monitor_Image_Error_Write;
                }
                else
                {
                    cmdReply.NextOffset = cmd->Offset + dataLen;
                }
            }

            flash_area_close(fa);
        }
    }

    WP_ReplyToCommand(msg, true, false, &cmdReply, sizeof(cmdReply));

    return true;
}

bool CLR_DBG_Debugger::Monitor_ImageConfirm(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    Monitor_ImageConfirm_Command *cmd = (Monitor_ImageConfirm_Command *)msg->m_payload;

    Monitor_ImageConfirm_Reply cmdReply;
    memset(&cmdReply, 0, sizeof(cmdReply));

    // imageIndex defaults to 0 (nanoCLR) when the payload is empty
    uint32_t imageIndex = (msg->m_header.m_size >= sizeof(Monitor_ImageConfirm_Command)) ? cmd->ImageIndex : 0;

    // the deployment goes through nf_mcuboot_deploy_ok() so its confirmation watchdog is stopped
    int confirmResult = (imageIndex == NF_MCUBOOT_IMAGE_DEPLOY)
                            ? (nf_mcuboot_deploy_ok() == NF_MCUBOOT_SUCCESS ? 0 : -1)
                            : boot_set_confirmed_multi((int)imageIndex);

    if (confirmResult != 0)
    {
        cmdReply.ErrorCode = Monitor_Image_Error_Confirm;
    }
    else
    {
        // need to read the trailer back to make sure image_ok is actually set
        struct boot_swap_state state;
        int faId = Ifu_FlashAreaId((uint8_t)imageIndex, Monitor_Image_Slot_Primary);

        if (faId == FLASH_SLOT_DOES_NOT_EXIST || boot_read_swap_state_by_id(faId, &state) != 0 ||
            state.image_ok != BOOT_FLAG_SET)
        {
            cmdReply.ErrorCode = Monitor_Image_Error_Confirm;
        }
    }

    WP_ReplyToCommand(msg, true, false, &cmdReply, sizeof(cmdReply));

    return true;
}

bool CLR_DBG_Debugger::Monitor_ImageErase(WP_Message *msg)
{
    NATIVE_PROFILE_CLR_DEBUGGER();

    Monitor_ImageErase_Command *cmd = (Monitor_ImageErase_Command *)msg->m_payload;

    Monitor_ImageErase_Reply cmdReply;
    memset(&cmdReply, 0, sizeof(cmdReply));

    if (cmd->ImageIndex >= MCUBOOT_IMAGE_NUMBER)
    {
        cmdReply.ErrorCode = Monitor_Image_Error_BadArgument;
    }
    else if (cmd->SlotIndex == Monitor_Image_Slot_Secondary)
    {
        // refused with Busy while any update session (managed, wire, native) is open on the image
        UpdateSessionResult status = Ifu_EraseSecondary((uint8_t)cmd->ImageIndex);

        cmdReply.ErrorCode = (status == UpdateSessionResult_FlashError) ? (uint32_t)Monitor_Image_Error_Erase
                                                                        : Ifu_StatusToWireError(status);
    }
    else if (cmd->ImageIndex != NF_MCUBOOT_IMAGE_DEPLOY)
    {
        // the running nanoCLR (image 0 primary) must never be erased
        cmdReply.ErrorCode = Monitor_Image_Error_BadArgument;
    }
    else
    {
        int faId = Ifu_FlashAreaId((uint8_t)cmd->ImageIndex, (uint8_t)cmd->SlotIndex);
        const struct flash_area *fa = NULL;

        if (faId == FLASH_SLOT_DOES_NOT_EXIST || flash_area_open((uint8_t)faId, &fa) != 0 || fa == NULL)
        {
            cmdReply.ErrorCode = Monitor_Image_Error_FlashOpen;
        }
        else
        {
            if (flash_area_erase(fa, 0, fa->fa_size) != 0)
            {
                cmdReply.ErrorCode = Monitor_Image_Error_Erase;
            }

            flash_area_close(fa);
        }
    }

    WP_ReplyToCommand(msg, true, false, &cmdReply, sizeof(cmdReply));

    return true;
}

#endif // CONFIG_NF_FEATURE_HAS_MCUBOOT
