//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//

#include "CLRStartup.h"
#include <nanoCLR_Hardware.h>

#if defined(CONFIG_NF_FEATURE_HAS_MCUBOOT) && CONFIG_NF_FEATURE_HAS_MCUBOOT
#include <mcuboot_config/mcuboot_config.h>
#include <MCUboot_StartupPolicy.h>
#include <bootutil/image.h>
#endif

void ClrExit()
{
    NATIVE_PROFILE_CLR_STARTUP();
    CLR_EE_DBG_SET(ExitPending);
    ::Events_Set(SYSTEM_EVENT_FLAG_DEBUGGER_ACTIVITY);
}

void ClrReboot()
{
    NATIVE_PROFILE_CLR_STARTUP();
    CLR_EE_REBOOT_CLR;
    CLR_EE_DBG_SET(RebootPending);
    ::Events_Set(SYSTEM_EVENT_FLAG_DEBUGGER_ACTIVITY);
}

// the CLR Startup code on Windows version is different
#ifndef VIRTUAL_DEVICE

// Map a non-fatal (non-terminator) record classification to the HRESULT
static HRESULT HeaderStatusToHResult(CLR_RECORD_ASSEMBLY::HeaderStatus status)
{
    switch (status)
    {
        case CLR_RECORD_ASSEMBLY::HeaderStatus_BadHeaderCrc:
            return CLR_E_ASSM_WRONG_CHECKSUM;

        case CLR_RECORD_ASSEMBLY::HeaderStatus_UnsupportedVersion:
        case CLR_RECORD_ASSEMBLY::HeaderStatus_NotAnAssembly:
        case CLR_RECORD_ASSEMBLY::HeaderStatus_BadStringTableVersion:
        default:
            return CLR_E_ASSM_UNSUPPORTED_FORMAT;
    }
}

struct Settings
{
    CLR_SETTINGS m_clrOptions;
    bool m_fInitialized;

    //--//

    HRESULT Initialize(CLR_SETTINGS params)
    {
        NANOCLR_HEADER();

        m_clrOptions = params;

        NANOCLR_CHECK_HRESULT(CLR_RT_ExecutionEngine::CreateInstance());
#if !defined(BUILD_RTM)
        CLR_Debug::Printf("Created EE.\r\n");
#endif

#if !defined(BUILD_RTM)
        if (params.WaitForDebugger)
        {
            CLR_EE_DBG_SET(Stopped);
        }
#endif

        NANOCLR_CHECK_HRESULT(g_CLR_RT_ExecutionEngine.StartHardware());
#if !defined(BUILD_RTM)
        CLR_Debug::Printf("Started Hardware.\r\n");
#endif

        CLR_DBG_Debugger::Debugger_Discovery();

        m_fInitialized = true;

        NANOCLR_NOCLEANUP();
    }

    HRESULT LoadAssembly(const CLR_RECORD_ASSEMBLY *header, CLR_RT_Assembly *&assm)
    {
        NANOCLR_HEADER();

        const CLR_RT_NativeAssemblyData *pNativeAssmData;

        NANOCLR_CHECK_HRESULT(CLR_RT_Assembly::CreateInstance(header, assm));

        // Get handlers for native functions in assembly
        pNativeAssmData = GetAssemblyNativeData(assm->name);

        // If pNativeAssmData not nullptr - means this assembly has native calls and there is pointer to table with
        // native calls.
        if (pNativeAssmData != nullptr)
        {
            // First verify that the native contract hash in the assembly matches the one the firmware was built with.
            if (assm->header->nativeContractHash != pNativeAssmData->m_contractHash)
            {
#if !defined(BUILD_RTM)
                CLR_Debug::Printf(
                    "\r\n\r\n***********************************************************************\r\n");
                CLR_Debug::Printf("* ERROR: native contract mismatch for assembly '%s'\r\n", assm->name);
                CLR_Debug::Printf(
                    "*   deployed assembly (PE): native contract hash 0x%08X\r\n",
                    assm->header->nativeContractHash);
                CLR_Debug::Printf(
                    "*   firmware (nanoCLR)    : native contract hash 0x%08X\r\n",
                    pNativeAssmData->m_contractHash);
                CLR_Debug::Printf("* The assembly was built against a different native API than this firmware\r\n");
                CLR_Debug::Printf("* implements. Deploy the assembly version that matches this firmware\r\n");
                CLR_Debug::Printf("* (see native_assemblies.json) or update the firmware.\r\n");
                CLR_Debug::Printf("***********************************************************************\r\n");
#endif

                NANOCLR_SET_AND_LEAVE(CLR_E_ASSM_WRONG_CHECKSUM);
            }

            // Assembly has valid pointer to table with native methods. Save it.
            assm->nativeCode = (const CLR_RT_MethodHandler *)pNativeAssmData->m_pNativeMethods;
            assm->nativeCodeCount = pNativeAssmData->m_nativeMethodsCount;
        }
        else if (assm->header->nativeContractHash != 0)
        {
            // The assembly declares native methods (hash is 0 otherwise) but the firmware has no native
            // implementation for it: fail now instead of at the first native call.
#if !defined(BUILD_RTM)
            CLR_Debug::Printf("\r\n\r\n***********************************************************************\r\n");
            CLR_Debug::Printf(
                "* ERROR: assembly '%s' requires native code this firmware does not include\r\n",
                assm->name);
            CLR_Debug::Printf(
                "*   deployed assembly (PE): native contract hash 0x%08X\r\n",
                assm->header->nativeContractHash);
            CLR_Debug::Printf("*   firmware (nanoCLR)    : no native implementation for this assembly\r\n");
            CLR_Debug::Printf("* Use a firmware that includes this assembly or deploy a build without it.\r\n");
            CLR_Debug::Printf("***********************************************************************\r\n");
#endif

            NANOCLR_SET_AND_LEAVE(CLR_E_ASSM_WRONG_CHECKSUM);
        }
        g_CLR_RT_TypeSystem.Link(assm);
        NANOCLR_NOCLEANUP();
    }

    HRESULT Load()
    {
        NANOCLR_HEADER();

        // clear flag (in case EE wasn't restarted)
        CLR_EE_DBG_CLR(StateResolutionFailed);

#if !defined(BUILD_RTM)
        CLR_Debug::Printf("Create Type System.\r\n");
#endif

#if !defined(BUILD_RTM)
        CLR_Debug::Printf("Loading Deployment Assemblies.\r\n");
#endif

        NANOCLR_CHECK_HRESULT(LoadDeploymentAssemblies());

        //--//

#if !defined(BUILD_RTM)
        CLR_Debug::Printf("Resolving.\r\n");
#endif
        NANOCLR_CHECK_HRESULT(g_CLR_RT_TypeSystem.ResolveAll());

        NANOCLR_CHECK_HRESULT(g_CLR_RT_TypeSystem.PrepareForExecution());

#if defined(NANOCLR_PROFILE_HANDLER)
        CLR_PROF_Handler::Calibrate();
#endif

        NANOCLR_CLEANUP();

#if !defined(BUILD_RTM)
        if (FAILED(hr))
        {
            CLR_Debug::Printf("Error: %08x\r\n", hr);

            if (hr == CLR_E_TYPE_UNAVAILABLE)
            {
                // exception occurred during type resolution
                CLR_EE_DBG_SET(StateResolutionFailed);
            }
        }
#endif

        NANOCLR_CLEANUP_END();
    }

    HRESULT LoadKnownAssemblies(char *start, char *end)
    {
        //--//
        NANOCLR_HEADER();
        char *assStart = start;
        char *assEnd = end;
        const CLR_RECORD_ASSEMBLY *header;

#if !defined(BUILD_RTM)
        CLR_Debug::Printf(" Loading start at %p, end %p\r\n", assStart, assEnd);
#endif

        FAULT_ON_NULL_ARG(assStart);
        FAULT_ON_NULL_ARG(assEnd);

        if (assEnd < assStart)
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_FAIL);
        }

        g_buildCRC = SUPPORT_ComputeCRC(assStart, (unsigned int)((uintptr_t)assEnd - (uintptr_t)assStart), 0);

        header = (const CLR_RECORD_ASSEMBLY *)assStart;

        while ((char *)header + sizeof(CLR_RECORD_ASSEMBLY) < assEnd && header->GoodAssembly())
        {
            CLR_RT_Assembly *assm;

            // Creates instance of assembly, sets pointer to native functions, links to g_CLR_RT_TypeSystem
            NANOCLR_CHECK_HRESULT(LoadAssembly(header, assm));

            header = (const CLR_RECORD_ASSEMBLY *)ROUNDTOMULTIPLE((size_t)header + header->TotalSize(), CLR_UINT32);
        }

        NANOCLR_NOCLEANUP();
    }

    // Crawl the deployment region loading each contiguous assembly record.
    // See CLAUDE.md for details.
    HRESULT ContiguousBlockAssemblies(BlockStorageStream stream, uint32_t endIndex)
    {
        NANOCLR_HEADER();

        const CLR_RECORD_ASSEMBLY *header;
        unsigned char *assembliesBuffer;
        uint32_t headerInBytes = sizeof(CLR_RECORD_ASSEMBLY);
        unsigned char *headerBuffer = nullptr;
        int loadedCount = 0;
        (void)loadedCount;

        // for the context it's being used (read the assemblies)
        // XIP and memory mapped block regions are equivalent so they can be ORed
        bool isXIP = (stream.Flags & BLOCKSTORAGESTREAM_c_BlockStorageStream__XIP) ||
                     (stream.Flags & BLOCKSTORAGESTREAM_c_BlockStorageStream__MemoryMapped);

        if (endIndex > stream.Length)
        {
            endIndex = stream.Length;
        }

        if (!isXIP)
        {
            headerBuffer = (unsigned char *)platform_malloc(headerInBytes);

            if (headerBuffer == nullptr)
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_MEMORY);
            }

            // clear the buffer
            memset(headerBuffer, 0, headerInBytes);
        }

        while (stream.CurrentIndex < endIndex)
        {
            uint32_t recordIndex = stream.CurrentIndex;
            uint32_t recordAddress = BlockStorageStream_CurrentAddress(&stream);
            uint32_t remaining = endIndex - recordIndex;
            (void)recordAddress;

            // a partial record at the tail is treated as a clean end of the deployment
            if (remaining < headerInBytes)
            {
                break;
            }

            if (!BlockStorageStream_Read(&stream, &headerBuffer, headerInBytes))
            {
                if (!isXIP)
                {
                    platform_free(headerBuffer);
                }

                NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
            }

            header = (const CLR_RECORD_ASSEMBLY *)headerBuffer;

            CLR_RECORD_ASSEMBLY::HeaderStatus status = header->CheckHeader();

            // an erased/blank marker is the normal end of the deployment region
            if (status == CLR_RECORD_ASSEMBLY::HeaderStatus_Erased)
            {
                break;
            }

            if (status != CLR_RECORD_ASSEMBLY::HeaderStatus_Valid)
            {
                if (!isXIP)
                {
                    platform_free(headerBuffer);
                }
                NANOCLR_SET_AND_LEAVE(HeaderStatusToHResult(status));
            }

            unsigned int assemblySizeInByte = ROUNDTOMULTIPLE(header->TotalSize(), CLR_UINT32);

            // bounds check: a structurally invalid size must not drive a read past the region
            if (header->TotalSize() < headerInBytes || assemblySizeInByte > remaining)
            {
                if (!isXIP)
                {
                    platform_free(headerBuffer);
                }
                NANOCLR_SET_AND_LEAVE(CLR_E_ASSM_UNSUPPORTED_FORMAT);
            }

            if (!isXIP)
            {
                // setup buffer for assembly
                /////////////////////////////////////////////////////////////////////////////////////
                // because we need to map to the functions, the assembly needs to remain on memory //
                // so platform_free can't be called for this                                       //
                /////////////////////////////////////////////////////////////////////////////////////
                assembliesBuffer = (unsigned char *)platform_malloc(assemblySizeInByte);

                if (assembliesBuffer == nullptr)
                {
                    // release the headerBuffer which has being used and leave
                    platform_free(headerBuffer);

                    NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_MEMORY);
                }

                // clear the buffer
                memset(assembliesBuffer, 0, assemblySizeInByte);
            }

            // rewind to the start of the record and read the whole assembly (absolute, checked)
            if (!BlockStorageStream_Seek(&stream, recordIndex, BlockStorageStream_SeekBegin) ||
                !BlockStorageStream_Read(&stream, &assembliesBuffer, assemblySizeInByte))
            {
                if (!isXIP)
                {
                    platform_free(assembliesBuffer);
                    platform_free(headerBuffer);
                }

                NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
            }

            header = (const CLR_RECORD_ASSEMBLY *)assembliesBuffer;

            if (!header->GoodAssembly())
            {
                if (!isXIP)
                {
                    platform_free(assembliesBuffer);
                    platform_free(headerBuffer);
                }

                NANOCLR_SET_AND_LEAVE(CLR_E_ASSM_WRONG_CHECKSUM);
            }

            // we have a good Assembly
            CLR_RT_Assembly *assm;

            // Creates instance of assembly, sets pointer to native functions, links to g_CLR_RT_TypeSystem
            HRESULT loadHr = LoadAssembly(header, assm);
            if (FAILED(loadHr))
            {
                if (!isXIP)
                {
                    // release the assembliesBuffer which has being used and leave
                    platform_free(assembliesBuffer);
                    platform_free(headerBuffer);
                }

                NANOCLR_SET_AND_LEAVE(loadHr);
            }

            // load successful, mark as deployed
            assm->flags |= CLR_RT_Assembly::Deployed;

            // if header was malloced, set the flag to request freeing it
            if (!isXIP)
            {
                assm->flags |= CLR_RT_Assembly::FreeOnDestroy;
            }

            loadedCount++;
        }

        if (!isXIP)
        {
            // release the headerBuffer which has being used and leave
            platform_free(headerBuffer);
        }

        NANOCLR_NOCLEANUP();
    }

    HRESULT LoadDeploymentAssemblies()
    {
        NANOCLR_HEADER();

        // perform initialization of BlockStorageStream structure
        BlockStorageStream stream;
        memset(&stream, 0, sizeof(BlockStorageStream));

        // init the stream for deployment storage
        if (!BlockStorageStream_Initialize(&stream, BlockUsage_DEPLOYMENT))
        {
#if !defined(BUILD_RTM)
            CLR_Debug::Printf("ERROR: failed to initialize DEPLOYMENT storage\r\n");
#endif
            NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
        }

        uint32_t endIndex;
        endIndex = stream.Length;

#if defined(CONFIG_NF_FEATURE_HAS_MCUBOOT) && CONFIG_NF_FEATURE_HAS_MCUBOOT
        // MCUboot partitions have an image_header occupying the first MCUBOOT_HEADER_SIZE bytes.
        // Bound the crawl to the payload and skip the header to reach the first record.
        {
            // BlockStorageStream_Read returns a pointer into the mapped region for XIP/memory-mapped
            // storage and reads into the supplied buffer otherwise, so always go through the pointer.
            // (BlockStorageStream_ReadIntoBuffer is not implemented for on-device storage.)
            struct image_header imageHeader;
            unsigned char *imageHeaderPtr = (unsigned char *)&imageHeader;
            const struct image_header *hdr;

            if (!BlockStorageStream_Read(&stream, &imageHeaderPtr, sizeof(imageHeader)))
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
            }

            hdr = (const struct image_header *)imageHeaderPtr;

            if (hdr->ih_magic == 0xFFFFFFFF)
            {
                // erased slot: there is no deployment image, nothing to load
                NANOCLR_SET_AND_LEAVE(S_OK);
            }

            if (hdr->ih_magic != IMAGE_MAGIC || hdr->ih_hdr_size != MCUBOOT_HEADER_SIZE ||
                ((uint32_t)hdr->ih_hdr_size + hdr->ih_img_size) > stream.Length)
            {
#if !defined(BUILD_RTM)
                CLR_Debug::Printf(
                    "ERROR: invalid MCUboot image header in DEPLOYMENT storage (magic 0x%08X, header %u, image %u)\r\n",
                    (unsigned int)hdr->ih_magic,
                    (unsigned int)hdr->ih_hdr_size,
                    (unsigned int)hdr->ih_img_size);
#endif
                NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
            }

            endIndex = (uint32_t)hdr->ih_hdr_size + hdr->ih_img_size;

            // skip past the MCUboot image header to the first assembly record
            if (!BlockStorageStream_Seek(&stream, hdr->ih_hdr_size, BlockStorageStream_SeekBegin))
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
            }
        }
#endif

        NANOCLR_CHECK_HRESULT(ContiguousBlockAssemblies(stream, endIndex));

        NANOCLR_NOCLEANUP();
    }

    void Cleanup()
    {
        CLR_RT_ExecutionEngine::DeleteInstance();

        memset(&g_CLR_RT_ExecutionEngine, 0, sizeof(g_CLR_RT_ExecutionEngine));
        memset(&g_CLR_RT_WellKnownTypes, 0, sizeof(g_CLR_RT_WellKnownTypes));
        memset(&g_CLR_RT_WellKnownMethods, 0, sizeof(g_CLR_RT_WellKnownMethods));
        memset(&g_CLR_RT_TypeSystem, 0, sizeof(g_CLR_RT_TypeSystem));
        memset(&g_CLR_RT_EventCache, 0, sizeof(g_CLR_RT_EventCache));
        memset(&g_CLR_RT_GarbageCollector, 0, sizeof(g_CLR_RT_GarbageCollector));
        memset(&g_CLR_HW_Hardware, 0, sizeof(g_CLR_HW_Hardware));

        m_fInitialized = false;
    }

    Settings()
    {
        m_fInitialized = false;
    }
};

static Settings s_ClrSettings;

#if defined(CONFIG_NF_FEATURE_HAS_MCUBOOT) && CONFIG_NF_FEATURE_HAS_MCUBOOT

// Timeout (seconds) from [DeploymentConfirmationTimeout] on the entry point, 0 when absent.
// See MCUboot/docs/confirmation-timeout.md.
static uint32_t ReadDeploymentConfirmationTimeout()
{
    CLR_RT_MethodDef_Instance entryPoint{};
    CLR_RT_TypeDef_Index attributeIndex;
    CLR_RT_TypeDef_Instance attributeType{};
    CLR_RT_AttributeEnumerator enumerator{};

    if (NANOCLR_INDEX_IS_INVALID(g_CLR_RT_TypeSystem.m_entryPoint) ||
        !entryPoint.InitializeFromIndex(g_CLR_RT_TypeSystem.m_entryPoint) ||
        (entryPoint.target->flags & CLR_RECORD_METHODDEF::MD_HasAttributes) == 0)
    {
        return 0;
    }

    if (!g_CLR_RT_TypeSystem.FindTypeDef(
            "DeploymentConfirmationTimeoutAttribute",
            "nanoFramework.Runtime.InFieldUpdate",
            attributeIndex) ||
        !attributeType.InitializeFromIndex(attributeIndex))
    {
        return 0;
    }

    enumerator.Initialize(entryPoint);

    if (!enumerator.MatchNext(&attributeType, nullptr))
    {
        return 0;
    }

    CLR_RT_AttributeParser parser{};
    CLR_RT_AttributeParser::Value *value;

    if (FAILED(parser.Initialize(enumerator)) || FAILED(parser.Next(value)) || value == nullptr ||
        value->m_mode != CLR_RT_AttributeParser::Value::c_ConstructorArgument)
    {
        return 0;
    }

    return value->m_value.NumericByRef().u4;
}

// An unconfirmed deployment that can't start will never confirm itself: reset so MCUboot reverts it.
static void RevertUnconfirmedDeployment(HRESULT hr)
{
#if !defined(BUILD_RTM)
    CLR_Debug::Printf("Unconfirmed deployment can't start (0x%08X), rebooting to revert it\r\n", (unsigned int)hr);
#else
    (void)hr;
#endif

    CPU_Reset();
}

#endif

void ClrStartup(CLR_SETTINGS params)
{
    NATIVE_PROFILE_CLR_STARTUP();
    Settings settings;
    ASSERT(sizeof(CLR_RT_HeapBlock_Raw) == sizeof(struct CLR_RT_HeapBlock));
    bool softReboot;

#if defined(CONFIG_NF_FEATURE_HAS_MCUBOOT) && CONFIG_NF_FEATURE_HAS_MCUBOOT
    // Guard flag: confirm CLR image only once per power cycle,
    // even if ClrStartup loops for a soft reboot.
    static bool s_mcubootStartupConfirmed = false;
#endif

    do
    {
        softReboot = false;

        CLR_RT_Assembly::InitString();

#if !defined(BUILD_RTM)
        CLR_Debug::Printf(
            "\r\nnanoCLR (Build %d.%d.%d.%d)\r\n\r\n",
            VERSION_MAJOR,
            VERSION_MINOR,
            VERSION_BUILD,
            VERSION_REVISION);
        CLR_Debug::Printf("\r\n%s\r\n\r\n", OEMSYSTEMINFOSTRING);
#endif

        CLR_RT_Memory::Reset();

#if !defined(BUILD_RTM)
        CLR_Debug::Printf("Starting...\r\n");
#endif

        HRESULT hr;

        if (SUCCEEDED(hr = s_ClrSettings.Initialize(params)))
        {
#if defined(CONFIG_NF_FEATURE_HAS_MCUBOOT) && CONFIG_NF_FEATURE_HAS_MCUBOOT
            if (!s_mcubootStartupConfirmed)
            {
                // CLR core came up (EE created, hardware started, debugger discovery done).
                // Treat this as the CLR health check passing and confirm image 0
                nf_mcuboot_error_t mcubootConfirmResult = nf_mcuboot_startup_ok();
                s_mcubootStartupConfirmed = true;
#if !defined(BUILD_RTM)
                if (mcubootConfirmResult != NF_MCUBOOT_SUCCESS)
                {
                    CLR_Debug::Printf(
                        "CLR health checks passed but MCUboot confirm of image 0 failed (%d)\r\n",
                        (int)mcubootConfirmResult);
                }
                else if (nf_mcuboot_clr_confirm_paired())
                {
                    CLR_Debug::Printf("Image 0 updated with the deployment: confirmed together with it\r\n");
                }
#else
                (void)mcubootConfirmResult;
#endif
            }
#endif
            if (SUCCEEDED(hr = s_ClrSettings.Load()))
            {
#if defined(CONFIG_NF_FEATURE_HAS_MCUBOOT) && CONFIG_NF_FEATURE_HAS_MCUBOOT
                // armed before Execute() so static constructors and the wait for a debugger are covered
                if (nf_mcuboot_deploy_needs_confirmation())
                {
                    if (NANOCLR_INDEX_IS_INVALID(g_CLR_RT_TypeSystem.m_entryPoint))
                    {
                        RevertUnconfirmedDeployment(CLR_E_ENTRYPOINT_NOT_FOUND);
                    }

                    uint32_t confirmTimeout = ReadDeploymentConfirmationTimeout();

                    if (nf_mcuboot_deploy_watchdog_arm(confirmTimeout))
                    {
#if !defined(BUILD_RTM)
                        CLR_Debug::Printf(
                            "Deployment must be confirmed within %u s or it will be reverted\r\n",
                            (unsigned int)confirmTimeout);
#endif
                    }
                }
#endif

#if !defined(BUILD_RTM)
                CLR_Debug::Printf("Ready.\r\n");
#endif

                hr = g_CLR_RT_ExecutionEngine.Execute(nullptr, params.MaxContextSwitches);

#if !defined(BUILD_RTM)
                CLR_Debug::Printf("Done.\r\n");
#endif
            }
#if defined(CONFIG_NF_FEATURE_HAS_MCUBOOT) && CONFIG_NF_FEATURE_HAS_MCUBOOT
            else if (nf_mcuboot_deploy_needs_confirmation())
            {
                RevertUnconfirmedDeployment(hr);
            }
#endif
        }

        // process setting of power mode, if reboot was requested along with a power mode "higher" then
        // PowerLevel__Active
        if (CLR_EE_REBOOT_IS(ClrOnly) && g_CLR_HW_Hardware.m_powerLevel > PowerLevel__Active)
        {
            CPU_SetPowerMode(g_CLR_HW_Hardware.m_powerLevel);
        }

        if (CLR_EE_DBG_IS_NOT(RebootPending))
        {
            CLR_EE_DBG_SET_MASK(StateProgramExited, StateMask);
#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
            CLR_EE_DBG_EVENT_BROADCAST(CLR_DBG_Commands_c_Monitor_ProgramExit, 0, nullptr, WP_Flags_c_NonCritical);
#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

#if defined(BUILD_RTM)
            if (params.RevertToBooterOnFault)
            {
                // launch proprietary bootloader, if available
                if (!RequestToLaunchProprietaryBootloader())
                {
                    // no proprietary bootloader available, launch nanoBooter

#if CONFIG_NF_TARGET_HAS_NANOBOOTER

                    RequestToLaunchNanoBooter(hr);
                    CPU_Reset();
#endif // CONFIG_NF_TARGET_HAS_NANOBOOTER
                }
            }
#endif

            if (params.EnterDebuggerLoopAfterExit)
            {
                CLR_DBG_Debugger::Debugger_WaitForCommands();
            }
        }

        // DO NOT USE 'ELSE IF' here because the state can change in Debugger_WaitForCommands() call

        if (CLR_EE_DBG_IS(RebootPending))
        {
            if (CLR_EE_REBOOT_IS(ClrOnly))
            {
                softReboot = true;

                params.WaitForDebugger = CLR_EE_REBOOT_IS(WaitForDebugger);

                s_ClrSettings.Cleanup();

                nanoHAL_Uninitialize(false);

                // re-init the hal for the reboot (initially it is called in bootentry)
                nanoHAL_Initialize();
            }
            else if (CLR_EE_REBOOT_IS(EnterNanoBooter))
            {
                CPU_Reset();
            }
            else if (CLR_EE_REBOOT_IS(EnterProprietaryBooter))
            {
                LaunchProprietaryBootloader();
            }
        }

    } while (softReboot);

#if !defined(BUILD_RTM)
    CLR_Debug::Printf("Exiting.\r\n");
#endif

    CPU_Reset();
}

#endif // VIRTUAL_DEVICE
