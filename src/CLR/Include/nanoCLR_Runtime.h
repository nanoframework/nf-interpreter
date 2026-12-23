//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//
#ifndef NANOCLR_RUNTIME_H
#define NANOCLR_RUNTIME_H

////////////////////////////////////////////////////////////////////////////////////////////////////

#include <type_traits>
#include <nanoCLR_Types.h>
#include <nanoCLR_Interop.h>
#include <nanoCLR_ErrorCodes.h>
#include <nanoSupport.h>
#include <nanoWeak.h>

struct CLR_RADIAN
{
    short cos;
    short sin;
};

extern const CLR_RADIAN c_CLR_radians[];

//--//

#if defined(_WIN32)

#include <set>
#include <map>
#include <list>
#include <string>
#include <vector>
#include <comutil.h>
#include <comip.h>

typedef std::set<std::wstring> CLR_RT_StringSet;
typedef CLR_RT_StringSet::iterator CLR_RT_StringSetIter;

typedef std::map<std::string, int> CLR_RT_StringMap;
typedef CLR_RT_StringMap::iterator CLR_RT_StringMapIter;

typedef std::vector<std::wstring> CLR_RT_StringVector;
typedef CLR_RT_StringVector::iterator CLR_RT_StringVectorIter;

typedef std::map<std::wstring, CLR_UINT32> CLR_RT_SymbolToAddressMap;
typedef CLR_RT_SymbolToAddressMap::iterator CLR_RT_SymbolToAddressMapIter;

typedef std::map<CLR_UINT32, std::wstring> CLR_RT_AddressToSymbolMap;
typedef CLR_RT_AddressToSymbolMap::iterator CLR_RT_AddressToSymbolMapIter;

#else

#if NANOCLR_VALIDATE_HEAP >= NANOCLR_VALIDATE_HEAP_4_CompactionPlus
#include <list>
#include <map>
#endif

#endif // _WIN32

#if defined(_MSC_VER)
#pragma pack(push, __NANOCLR_RUNTIME_H__, 4)
#endif

#if defined(_WIN32)
//--//

#define _COM_SMRT_PTR(i)      typedef _com_ptr_t<_com_IIID<i, &__uuidof(i)>> i##Ptr
#define _COM_SMRT_PTR_2(i, u) typedef _com_ptr_t<_com_IIID<i, &u>> i##Ptr

_COM_SMRT_PTR(IXMLDOMDocument);
_COM_SMRT_PTR(IXMLDOMNode);

class CLR_XmlUtil
{
    IXMLDOMDocumentPtr m_xddDoc;
    IXMLDOMNodePtr m_xdnRoot;
    HANDLE m_hEvent;           // Used to abort a download.
    unsigned long m_dwTimeout; // Used to limit a download.

    void Init();
    void Clean();

    HRESULT LoadPost(
        /*[in] */ const wchar_t *szRootTag,
        /*[out]*/ bool &fLoaded,
        /*[out]*/ bool *fFound);

    HRESULT CreateParser();

  public:
    CLR_XmlUtil(/*[in]*/ const CLR_XmlUtil &xml);
    CLR_XmlUtil(/*[in]*/ IXMLDOMDocument *xddDoc, /*[in]*/ const wchar_t *szRootTag = nullptr);
    CLR_XmlUtil(/*[in]*/ IXMLDOMNode *xdnRoot = nullptr, /*[in]*/ const wchar_t *szRootTag = nullptr);

    ~CLR_XmlUtil();

    CLR_XmlUtil &operator=(/*[in]*/ const CLR_XmlUtil &xml);
    CLR_XmlUtil &operator=(/*[in]*/ IXMLDOMNode *xdnRoot);

    HRESULT DumpError();

    HRESULT New(/*[in]*/ IXMLDOMNode *xdnRoot, /*[in] */ bool fDeep = false);
    HRESULT New(/*[in]*/ const wchar_t *szRootTag, /*[in] */ const wchar_t *szEncoding = L"utf-8" /*L"unicode"*/);
    HRESULT Load(
        /*[in ]*/ const wchar_t *szFile,
        /*[in]*/ const wchar_t *szRootTag,
        /*[out]*/ bool &fLoaded,
        /*[out]*/ bool *fFound = nullptr);
    HRESULT LoadAsStream(
        /*[in ]*/ IUnknown *pStream,
        /*[in]*/ const wchar_t *szRootTag,
        /*[out]*/ bool &fLoaded,
        /*[out]*/ bool *fFound = nullptr);
    HRESULT LoadAsString(
        /*[in ]*/ BSTR bstrData,
        /*[in]*/ const wchar_t *szRootTag,
        /*[out]*/ bool &fLoaded,
        /*[out]*/ bool *fFound = nullptr);
    HRESULT Save(/*[in ]*/ const wchar_t *szFile);
    HRESULT SaveAsStream(/*[out]*/ IUnknown **ppStream);
    HRESULT SaveAsString(/*[out]*/ BSTR *pbstrData);

    HRESULT SetTimeout(/*[in]*/ unsigned long dwTimeout);
    HRESULT Abort();

    HRESULT SetVersionAndEncoding(/*[in]*/ const wchar_t *szVersion, /*[in]*/ const wchar_t *szEncoding);

    HRESULT GetDocument(/*[out]*/ IXMLDOMDocument **pVal) const;
    HRESULT GetRoot(/*[out]*/ IXMLDOMNode **pVal) const;
    HRESULT GetNodes(/*[in]*/ const wchar_t *szTag, /*[out]*/ IXMLDOMNodeList **pVal) const;
    HRESULT GetNode(/*[in]*/ const wchar_t *szTag, /*[out]*/ IXMLDOMNode **pVal) const;
    HRESULT CreateNode(
        /*[in]*/ const wchar_t *szTag,
        /*[out]*/ IXMLDOMNode **pVal,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);

    HRESULT GetAttribute(
        /*[in]*/ const wchar_t *szTag,
        /*[in]*/ const wchar_t *szAttr,
        /*[out]*/ IXMLDOMAttribute **pValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT GetAttribute(
        /*[in]*/ const wchar_t *szTag,
        /*[in]*/ const wchar_t *szAttr,
        /*[out]*/ _bstr_t &bstrValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT GetAttribute(
        /*[in]*/ const wchar_t *szTag,
        /*[in]*/ const wchar_t *szAttr,
        /*[out]*/ std::wstring &szValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT GetAttribute(
        /*[in]*/ const wchar_t *szTag,
        /*[in]*/ const wchar_t *szAttr,
        /*[out]*/ signed int &lValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT GetValue(
        /*[in]*/ const wchar_t *szTag,
        /*[out]*/ _variant_t &vValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT GetValue(
        /*[in]*/ const wchar_t *szTag,
        /*[out]*/ _bstr_t &bstrValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT GetValue(
        /*[in]*/ const wchar_t *szTag,
        /*[out]*/ std::wstring &szValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);

    HRESULT ModifyAttribute(
        /*[in]*/ const wchar_t *szTag,
        /*[in]*/ const wchar_t *szAttr,
        /*[in] */ const _bstr_t &bstrValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT ModifyAttribute(
        /*[in]*/ const wchar_t *szTag,
        /*[in]*/ const wchar_t *szAttr,
        /*[in] */ const std::wstring &szValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT ModifyAttribute(
        /*[in]*/ const wchar_t *szTag,
        /*[in]*/ const wchar_t *szAttr,
        /*[in] */ const wchar_t *szValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT ModifyAttribute(
        /*[in]*/ const wchar_t *szTag,
        /*[in]*/ const wchar_t *szAttr,
        /*[in] */ signed int lValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT ModifyValue(
        /*[in]*/ const wchar_t *szTag,
        /*[in] */ const _variant_t &vValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT ModifyValue(
        /*[in]*/ const wchar_t *szTag,
        /*[in] */ const _bstr_t &bstrValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT ModifyValue(
        /*[in]*/ const wchar_t *szTag,
        /*[in] */ const std::wstring &szValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);

    HRESULT PutAttribute(
        /*[in]*/ const wchar_t *szTag,
        /*[in]*/ const wchar_t *szAttr,
        /*[in] */ IXMLDOMAttribute **pValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT PutAttribute(
        /*[in]*/ const wchar_t *szTag,
        /*[in]*/ const wchar_t *szAttr,
        /*[in] */ const _bstr_t &bstrValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT PutAttribute(
        /*[in]*/ const wchar_t *szTag,
        /*[in]*/ const wchar_t *szAttr,
        /*[in] */ const std::wstring &szValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT PutAttribute(
        /*[in]*/ const wchar_t *szTag,
        /*[in]*/ const wchar_t *szAttr,
        /*[in] */ const wchar_t *szValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT PutAttribute(
        /*[in]*/ const wchar_t *szTag,
        /*[in]*/ const wchar_t *szAttr,
        /*[in] */ signed int lValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT PutValue(
        /*[in]*/ const wchar_t *szTag,
        /*[in] */ const _variant_t &vValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT PutValue(
        /*[in]*/ const wchar_t *szTag,
        /*[in] */ const _bstr_t &bstrValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT PutValue(
        /*[in]*/ const wchar_t *szTag,
        /*[in] */ const std::wstring &szValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT PutValue(
        /*[in]*/ const wchar_t *szTag,
        /*[in] */ const wchar_t *szValue,
        /*[out]*/ bool &fFound,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);

    HRESULT RemoveAttribute(
        /*[in]*/ const wchar_t *szTag,
        /*[in]*/ const wchar_t *szAttr,
        /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT RemoveValue(/*[in]*/ const wchar_t *szTag, /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
    HRESULT RemoveNode(/*[in]*/ const wchar_t *szTag, /*[in]*/ IXMLDOMNode *pxdnNode = nullptr);
};

//--//

typedef std::vector<CLR_UINT8> CLR_RT_Buffer;

struct CLR_RT_FileStore
{
    static HRESULT LoadFile(const wchar_t *szFile, CLR_RT_Buffer &vec);
    static HRESULT SaveFile(const wchar_t *szFile, const CLR_RT_Buffer &vec);
    static HRESULT SaveFile(const wchar_t *szFile, const CLR_UINT8 *buf, size_t size);

    static HRESULT ExtractTokensFromFile(
        const wchar_t *szFileName,
        CLR_RT_StringVector &vec,
        const wchar_t *separators = L" \t",
        bool fNoComments = true);

    static void ExtractTokens(
        const CLR_RT_Buffer &buf,
        CLR_RT_StringVector &vec,
        const wchar_t *separators = L" \t",
        bool fNoComments = true);
    static void ExtractTokensFromBuffer(
        wchar_t *szLine,
        CLR_RT_StringVector &vec,
        const wchar_t *separators = L" \t",
        bool fNoComments = true);
    static void ExtractTokensFromString(
        const wchar_t *szLine,
        CLR_RT_StringVector &vec,
        const wchar_t *separators = L" \t");
};

#endif

////////////////////////////////////////////////////////////////////////////////////////////////////
#if !defined(MAX)
#define MAX(a, b) (a > b ? a : b)
#endif
#if !defined(MIN)
#define MIN(a, b) (a < b ? a : b)
#endif
#define ABS(x)     (x > 0 ? x : (-x))
#define FLOOR32(x) ((CLR_INT32)x)
#define FRAC(x)    (x - FLOOR32(x))

////////////////////////////////////////////////////////////////////////////////////////////////////

struct CLR_RT_HeapBlock;
struct CLR_RT_HeapBlock_Node;

struct CLR_RT_HeapBlock_WeakReference;
struct CLR_RT_HeapBlock_String;
struct CLR_RT_HeapBlock_Array;
struct CLR_RT_HeapBlock_Delegate;
struct CLR_RT_HeapBlock_Delegate_List;
struct CLR_RT_HeapBlock_BinaryBlob;

struct CLR_RT_HeapBlock_Button;
struct CLR_RT_HeapBlock_Lock;
struct CLR_RT_HeapBlock_LockRequest;
struct CLR_RT_HeapBlock_Timer;
struct CLR_RT_HeapBlock_WaitForObject;
struct CLR_RT_HeapBlock_Finalizer;
struct CLR_RT_HeapBlock_MemoryStream;

struct CLR_RT_HeapCluster;
struct CLR_RT_GarbageCollector;

struct CLR_RT_DblLinkedList;

#if defined(NANOCLR_APPDOMAINS)
struct CLR_RT_AppDomain;
struct CLR_RT_AppDomainAssembly;
#endif // NANOCLR_APPDOMAINS

struct CLR_RT_Assembly;
struct CLR_RT_TypeSystem;
struct CLR_RT_TypeDescriptor;

struct CLR_RT_Assembly_Instance;
struct CLR_RT_TypeSpec_Instance;
struct CLR_RT_GenericInstance;
struct CLR_RT_TypeDef_Instance;
struct CLR_RT_MethodDef_Instance;
struct CLR_RT_FieldDef_Instance;
struct CLR_RT_MethodSpec_Instance;

struct CLR_RT_StackFrame;
struct CLR_RT_SubThread;
struct CLR_RT_Thread;
struct CLR_RT_ExecutionEngine;

#ifndef NANOCLR_THREADPOOL_MAX_THREADS
#ifdef CONFIG_NF_THREADPOOL_MAX_THREADS
#define NANOCLR_THREADPOOL_MAX_THREADS CONFIG_NF_THREADPOOL_MAX_THREADS
#else
#define NANOCLR_THREADPOOL_MAX_THREADS 4
#endif
#endif

#ifndef NANOCLR_THREADPOOL_DEFAULT_THREADS
#define NANOCLR_THREADPOOL_DEFAULT_THREADS ((NANOCLR_THREADPOOL_MAX_THREADS) < 2 ? (NANOCLR_THREADPOOL_MAX_THREADS) : 2)
#endif

struct CLR_RT_ExecutionEngine_PerfCounters;

struct CLR_HW_Hardware;

typedef void (*CLR_RT_MarkingHandler)(CLR_RT_HeapBlock_BinaryBlob *ptr);
typedef void (*CLR_RT_RelocationHandler)(CLR_RT_HeapBlock_BinaryBlob *ptr);
typedef void (*CLR_RT_HardwareHandler)();

////////////////////////////////////////////////////////////////////////////////////////////////////

#if defined(NANOCLR_PROFILE_HANDLER)

struct CLR_PROF_CounterSimple;
struct CLR_PROF_Counter;
struct CLR_PROF_Counter_Value;
struct CLR_PROF_Counter_Value2;
struct CLR_PROF_Handler;

#if defined(NANOCLR_PROFILE_NEW_CALLS)

struct CLR_PROF_CounterCallChain
{
    CLR_UINT64 m_time_exclusive;
    CLR_RT_StackFrame *m_owningStackFrame;
    CLR_PROF_Handler *m_owningHandler;

    //--//

    void *Prepare(CLR_PROF_Handler *handler);
    void Complete(CLR_UINT64 &t, CLR_PROF_Handler *handler);

    void Enter(CLR_RT_StackFrame *stack);
    void Leave();

    //--//

    PROHIBIT_COPY_CONSTRUCTORS(CLR_PROF_CounterCallChain);
};
#endif

//--//

struct CLR_PROF_Handler
{
    static const int c_Mode_Ignore = 0;
    static const int c_Mode_Plain = 1;
    static const int c_Mode_Simple = 2;
#if defined(NANOCLR_PROFILE_NEW_CALLS)
    static const int c_Mode_CallChain = 3;
#endif

    static bool s_initialized;
    static CLR_PROF_Handler *s_current;
    static volatile CLR_UINT64 s_time_overhead;
    static volatile CLR_UINT64 s_time_freeze;
    static volatile CLR_UINT64 s_time_adjusted;

    int m_target_Mode;
    void *m_target;

    CLR_PROF_Handler *m_containing;
    CLR_UINT64 m_time_correction;
    CLR_UINT64 m_time_start;

    //--//

    CLR_PROF_Handler()
    {
        Constructor();
    }

#if defined(NANOCLR_PROFILE_NEW_CALLS)
    CLR_PROF_Handler(CLR_PROF_CounterCallChain &target)
    {
        Constructor(target);
    }
#endif

    ~CLR_PROF_Handler()
    {
        Destructor();
    }

    //--//

    static void Calibrate();
    static void SuspendTime();
    static CLR_UINT64 GetFrozenTime();
    static CLR_UINT64 ResumeTime();
    static CLR_UINT64 ResumeTime(CLR_INT64 t);

    //--//

  private:
    void Constructor();
#if defined(NANOCLR_PROFILE_NEW_CALLS)
    void Constructor(CLR_PROF_CounterCallChain &target);
#endif

    void Destructor();

    void Init(void *target);

    PROHIBIT_COPY_CONSTRUCTORS2(CLR_PROF_Handler);
};

//--//

#define CLR_PROF_HANDLER_SUSPEND_TIME() CLR_PROF_Handler::SuspendTime()
#define CLR_PROF_HANDLER_RESUME_TIME()  CLR_PROF_Handler::ResumeTime()

#else

#define CLR_PROF_HANDLER_SUSPEND_TIME()
#define CLR_PROF_HANDLER_RESUME_TIME()

#endif

#if defined(NANOCLR_PROFILE_NEW_CALLS)

#define CLR_PROF_HANDLER_CALLCHAIN_VOID(v) CLR_PROF_Handler v
#define CLR_PROF_HANDLER_CALLCHAIN(v, t)   CLR_PROF_Handler v(t)

#else

#define CLR_PROF_HANDLER_CALLCHAIN_VOID(v)
#define CLR_PROF_HANDLER_CALLCHAIN(v, t)

#endif

////////////////////////////////////////////////////////////////////////////////////////////////////

struct CLR_RT_MemoryRange
{
    unsigned char *location;
    unsigned int size;

    bool LimitToRange(CLR_RT_MemoryRange &filtered, unsigned char *address, unsigned int length) const;
};

extern CLR_RT_MemoryRange s_CLR_RT_Heap;

//--//

struct CLR_RT_Memory
{
    static void ZeroFill(void *buf, size_t len)
    {
        memset(buf, 0, len);
    }

    template <typename T> static void Clear(T &ref)
    {
        // A type with a non-trivial destructor owns something that has to be released
        // for example, an entry in the CLR_RT_ProtectFromGC chain on which zero-filling it silently orphans that.
        static_assert(std::is_trivially_destructible<T>::value, "NANOCLR_CLEAR on a type that owns resources");

        ZeroFill(&ref, sizeof(T));
    }

    //--//

    static void Reset();
    static void *SubtractFromSystem(size_t len);
    static void Release(void *ptr);
    static void *Allocate(size_t len, CLR_UINT32 flags = 0);
    static void *ReAllocate(void *ptr, size_t len);
    static void *Allocate_And_Erase(size_t len, CLR_UINT32 flags = 0);
};

//--//

struct CLR_RT_Random
{
  public:
    void Initialize();
    void Initialize(int seed);

    uint32_t Next();

#if !defined(NANOCLR_EMULATED_FLOATINGPOINT)
    double NextDouble();
#else
    CLR_INT64 NextDouble();
#endif
    void NextBytes(unsigned char *buffer, unsigned int count);
};

//--//

extern void CLR_RT_GetVersion(
    unsigned short int *pMajor,
    unsigned short int *pMinor,
    unsigned short int *pBuild,
    unsigned short int *pRevision);

#define NANOCLR_CLEAR(ref) CLR_RT_Memory::Clear(ref)

//--//

static const int c_CLR_RT_Trace_None = 0;
static const int c_CLR_RT_Trace_Info = 1;
static const int c_CLR_RT_Trace_Verbose = 2;
static const int c_CLR_RT_Trace_Annoying = 3;
static const int c_CLR_RT_Trace_Obnoxious = 4;

extern int s_CLR_RT_fTrace_Errors;
extern int s_CLR_RT_fTrace_Exceptions;
extern int s_CLR_RT_fTrace_Instructions;
extern int s_CLR_RT_fTrace_Memory;
extern int s_CLR_RT_fTrace_MemoryStats;
extern int s_CLR_RT_fTrace_StopOnFAILED;
extern int s_CLR_RT_fTrace_GC;
extern int s_CLR_RT_fTrace_GC_Depth;
extern int s_CLR_RT_fTrace_SimulateSpeed;
extern int s_CLR_RT_fTrace_AssemblyOverhead;

#if defined(NANOCLR_TRACE_GENERICS)
extern int s_CLR_RT_fTrace_GenericFields;
#endif

#if defined(VIRTUAL_DEVICE)
extern int s_CLR_RT_fTrace_ARM_Execution;

extern int s_CLR_RT_fTrace_RedirectLinesPerFile;
extern std::wstring s_CLR_RT_fTrace_RedirectOutput;
extern std::wstring s_CLR_RT_fTrace_RedirectCallChain;

extern std::wstring s_CLR_RT_fTrace_HeapDump_FilePrefix;
extern bool s_CLR_RT_fTrace_HeapDump_IncludeCreators;

extern bool s_CLR_RT_fTimeWarp;

#endif

static const int MAXHOSTNAMELEN = 256; // Typical of many sockets implementations, incl. Windows
static const int MAXTYPENAMELEN = 256; // Including terminating null byte. Enforced in MetadataProcessor. The standard
                                       // imposes no limit, but we necessarily do.

////////////////////////////////////////////////////////////////////////////////////////////////////

#define NANOCLR_INDEX_IS_VALID(index)   ((index).data != 0)
#define NANOCLR_INDEX_IS_INVALID(index) ((index).data == 0)

//
// IMPORTANT: THE ASSEMBLY IDX IN ALL THE CLR_RT_*_Index STRUCTURES SHOULD ALWAYS BE ENCODED THE SAME WAY!!!
//
// For details, go to "bool CLR_RT_GarbageCollector::ComputeReachabilityGraphForMultipleBlocks( CLR_RT_HeapBlock*
// lstExt, CLR_UINT32 numExt )"
//

struct CLR_RT_Assembly_Index
{
    CLR_UINT32 data;

    //--//

    void Clear()
    {
        data = 0;
    }

    void Set(CLR_UINT32 indexAssm)
    {
        data = indexAssm << 24;
    }

    //--//

    CLR_INDEX Assembly() const
    {
        return (CLR_INDEX)(data >> 24);
    }
};

struct CLR_RT_TypeSpec_Index
{
    CLR_UINT32 data;

    //--//

    void Clear()
    {
        data = 0;
    }

    void Set(CLR_UINT32 indexAssm, CLR_UINT32 indexType)
    {
        data = indexAssm << 24 | indexType;
    }

    //--//

    CLR_INDEX Assembly() const
    {
        return (CLR_INDEX)(data >> 24);
    }

    CLR_INDEX TypeSpec() const
    {
        return (CLR_INDEX)(data);
    }

    // A closed instantiation with no TypeSpec row, see CLAUDE.md "Runtime-closed instantiations".
    static const CLR_UINT32 c_RuntimeAssembly = 0xFF;

    bool IsRuntime() const
    {
        return (data >> 24) == c_RuntimeAssembly;
    }
};

struct CLR_RT_TypeDef_Index
{
    CLR_UINT32 data;

    //--//

    void Clear()
    {
        data = 0;
    }

    void Set(CLR_UINT32 indexAssm, CLR_UINT32 indexType)
    {
        data = indexAssm << 24 | indexType;
    }

    //--//

    CLR_INDEX Assembly() const
    {
        return (CLR_INDEX)(data >> 24);
    }

    CLR_INDEX Type() const
    {
        return (CLR_INDEX)(data);
    }
};

struct CLR_RT_MethodSpec_Index
{
    CLR_UINT32 data;

    //--//

    void Clear()
    {
        data = 0;
    }

    void Set(CLR_UINT32 indexAssm, CLR_UINT32 indexMethod)
    {
        data = indexAssm << 24 | indexMethod;
    }

    //--//

    CLR_INDEX Assembly() const
    {
        return (CLR_INDEX)(data >> 24);
    }

    CLR_INDEX Method() const
    {
        return (CLR_INDEX)data;
    }

    bool IsRuntime() const
    {
        return (data >> 24) == 0xFF;
    }
};

struct CLR_RT_FieldDef_Index
{
    CLR_UINT32 data;

    //--//

    void Clear()
    {
        data = 0;
    }

    void Set(CLR_UINT32 indexAssm, CLR_UINT32 indexField)
    {
        data = indexAssm << 24 | indexField;
    }

    //--//

    CLR_INDEX Assembly() const
    {
        return (CLR_INDEX)(data >> 24);
    }

    CLR_INDEX Field() const
    {
        return (CLR_INDEX)(data);
    }
};

struct CLR_RT_MethodDef_Index
{
    CLR_UINT32 data;

    //--//

    void Clear()
    {
        data = 0;
    }

    void Set(CLR_UINT32 indexAssm, CLR_UINT32 indexMethod)
    {
        data = indexAssm << 24 | indexMethod;
    }

    //--//

    CLR_INDEX Assembly() const
    {
        return (CLR_INDEX)(data >> 24);
    }

    CLR_INDEX Method() const
    {
        return (CLR_INDEX)(data);
    }
};

struct CLR_RT_MethodRef_Index
{
    CLR_UINT32 data;

    //--//

    void Clear()
    {
        data = 0;
    }

    void Set(CLR_UINT32 indexAssm, CLR_UINT32 indexMethod)
    {
        data = indexAssm << 24 | indexMethod;
    }

    //--//

    CLR_INDEX Assembly() const
    {
        return (CLR_INDEX)(data >> 24);
    }

    CLR_INDEX Method() const
    {
        return (CLR_INDEX)(data);
    }
};

struct CLR_RT_ReflectionDef_Index
{
    // CLR_ReflectionType
    CLR_UINT16 kind;

    union {
        // array levels of a type
        CLR_UINT16 levels;
        // method, constructor and field: registry slot + 1 of the owner's closed generic type, 0 if none
        CLR_UINT16 genericOwner;
    };

    union {
        CLR_RT_Assembly_Index assembly;
        CLR_RT_TypeDef_Index type;
        CLR_RT_MethodDef_Index method;
        CLR_RT_FieldDef_Index field;
        CLR_RT_TypeSpec_Index typeSpec;
        CLR_RT_TypeDef_Index genericParam;
        CLR_UINT32 raw;
    } data;

    //--//

    void Clear();

    CLR_UINT32 GetTypeHash() const;

    void InitializeFromHash(CLR_UINT32 hash);

    bool GetGenericOwner(CLR_RT_TypeSpec_Index &typeSpec) const;
    bool GetGenericMethodSpec(CLR_RT_MethodSpec_Index &methodSpec) const;

    CLR_UINT64 GetRawData() const;
    void SetRawData(CLR_UINT64 data);

    //--//

    static bool Convert(CLR_RT_HeapBlock &ref, CLR_RT_Assembly_Instance &inst);
    static bool Convert(CLR_RT_HeapBlock &ref, CLR_RT_TypeDef_Instance &inst, CLR_UINT32 *levels);
    static bool Convert(CLR_RT_HeapBlock &ref, CLR_RT_MethodDef_Instance &inst);
    static bool Convert(CLR_RT_HeapBlock &ref, CLR_RT_FieldDef_Instance &inst);
    static bool Convert(CLR_RT_HeapBlock &ref, CLR_RT_TypeSpec_Instance &inst);
    static bool Convert(CLR_RT_HeapBlock &ref, CLR_UINT32 &hash);
};

//--//

struct CLR_RT_AssemblyRef_CrossReference
{
    CLR_RT_Assembly *target; // EVENT HEAP - NO RELOCATION -
};

struct CLR_RT_TypeRef_CrossReference
{
    CLR_RT_TypeDef_Index target;
};

struct CLR_RT_FieldRef_CrossReference
{
    CLR_RT_FieldDef_Index target;
    CLR_RT_TypeSpec_Index genericType;
};

struct CLR_RT_MethodRef_CrossReference
{
    CLR_RT_MethodDef_Index target;
    CLR_RT_TypeSpec_Index genericType;
};

struct CLR_RT_FieldDef_CrossReference
{
    CLR_INDEX offset;
};

struct CLR_RT_TypeDef_CrossReference
{
    static const CLR_UINT32 TD_CR_StaticConstructorCalled = 0x0001;
    static const CLR_UINT32 TD_CR_HasFinalizer = 0x0002;
    static const CLR_UINT32 TD_CR_IsMarshalByRefObject = 0x0004;
    static const CLR_UINT32 TD_CR_StaticConstructorRunning = 0x0008;
    static const CLR_UINT32 TD_CR_StaticConstructorFailed = 0x0010;

    CLR_UINT16 flags;
    CLR_INDEX totalFields;
    CLR_UINT32 hash;
};

struct CLR_RT_MethodDef_CrossReference
{
    static const CLR_UINT16 MD_CR_Patched = 0x8000;
    static const CLR_UINT16 MD_CR_OwnerMask = 0x7FFF;

    CLR_UINT16 data;

    CLR_INDEX GetOwner() const
    {
        return (CLR_INDEX)(data);
    }
};

struct CLR_RT_MethodSpec_CrossReference
{
    CLR_RT_TypeSpec_Index genericType;

    CLR_RT_MethodDef_Index methodDef;
    CLR_RT_MethodRef_Index methodRef;

    CLR_INDEX signature;

    CLR_UINT16 data;

    // CLR_INDEX GetMethod() const
    //{
    //     return (CLR_INDEX)(m_data);
    // }
};

struct CLR_RT_TypeSpec_CrossReference
{
    CLR_RT_TypeSpec_Index genericType;
    CLR_RT_TypeDef_Index ownerType;

    /// @brief Instantiation of a closed row, set on first use. Never set for an open row.
    ///
    CLR_RT_GenericInstance *genericInstance;
};

struct CLR_RT_MethodDef_Patch
{
    CLR_INDEX original;
    CLR_INDEX patched;
};

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

struct CLR_RT_MethodDef_DebuggingInfo
{
    static const CLR_UINT8 MD_DI_JustMyCode = 0x01;
    static const CLR_UINT8 MD_DI_HasBreakpoint = 0x02;

    CLR_UINT8 flags;

    bool IsJMC() const
    {
        return IsFlagSet(MD_DI_JustMyCode);
    }
    bool HasBreakpoint() const
    {
        return IsFlagSet(MD_DI_HasBreakpoint);
    }

    void SetJMC(bool b)
    {
        SetResetFlags(b, MD_DI_JustMyCode);
    }
    void SetBreakpoint(bool b)
    {
        SetResetFlags(b, MD_DI_HasBreakpoint);
    }

  private:
    void SetFlags(CLR_UINT8 newFlags)
    {
        flags |= newFlags;
    }
    void ResetFlags(CLR_UINT8 newFlags)
    {
        flags &= ~newFlags;
    }
    bool IsFlagSet(CLR_UINT8 newFlags) const
    {
        return (flags & newFlags) != 0;
    }
    void SetResetFlags(bool b, CLR_UINT8 newFlags)
    {
        if (b)
            SetFlags(newFlags);
        else
            ResetFlags(newFlags);
    }
};

#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

////////////////////////////////////////////////////////////////////////////////////////////////////

#include "nanoCLR_Runtime__HeapBlock.h"

// TODO: Change this to an extern method that is defined in the HAL
#if defined(PLATFORM_WINDOWS_EMULATOR)
#define SYSTEM_CLOCK_HZ        g_HAL_Configuration_Windows.SystemClock
#define SLOW_CLOCKS_PER_SECOND g_HAL_Configuration_Windows.SlowClockPerSecond
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////

struct CLR_RT_UnicodeHelper
{
    static const CLR_UINT32 SURROGATE_HALFSHIFT = 10;
    static const CLR_UINT32 SURROGATE_HALFBASE = 0x00010000;
    static const CLR_UINT32 SURROGATE_HALFMASK = 0x000003FF;

#ifdef HIGH_SURROGATE_START
#undef HIGH_SURROGATE_START
#undef HIGH_SURROGATE_END
#undef LOW_SURROGATE_START
#undef LOW_SURROGATE_END
#endif
    static const CLR_UINT16 HIGH_SURROGATE_START = 0xD800;
    static const CLR_UINT16 HIGH_SURROGATE_END = 0xDBFF;
    static const CLR_UINT16 LOW_SURROGATE_START = 0xDC00;
    static const CLR_UINT16 LOW_SURROGATE_END = 0xDFFF;

    const CLR_UINT8 *m_inputUTF8;
    const CLR_UINT16 *m_inputUTF16;

    CLR_UINT8 *m_outputUTF8;
    int m_outputUTF8_size;

    CLR_UINT16 *m_outputUTF16;
    int m_outputUTF16_size;

    //--//

    void SetInputUTF8(const char *src)
    {
        m_inputUTF8 = (const CLR_UINT8 *)src;
    }
    void SetInputUTF16(const CLR_UINT16 *src)
    {
        m_inputUTF16 = src;
    }

    int CountNumberOfCharacters(int max = -1);
    int CountNumberOfBytes(int max = -1);

    //--//

    bool ConvertFromUTF8(int iMaxChars, bool fJustMove, int iMaxBytes = -1, bool fFlush = true);
    bool ConvertToUTF8(int iMaxChars, bool fJustMove);

    bool MoveBackwardInUTF8(const char *utf8StringStart, int iMaxChars);

#if defined(VIRTUAL_DEVICE)
    static void ConvertToUTF8(const std::wstring &src, std::string &dst);
    static void ConvertFromUTF8(const std::string &src, std::wstring &dst);
#endif
};

class UnicodeString
{
  private:
    CLR_RT_UnicodeHelper m_unicodeHelper;
    CLR_UINT16 *m_wCharArray;
    int m_length; /// Length in wide characters (not bytes).

  public:
    UnicodeString();
    ~UnicodeString();

    HRESULT Assign(const char *string);
    operator const wchar_t *()
    {
        return (const wchar_t *)m_wCharArray;
    }
    unsigned int Length()
    {
        return m_length;
    }

  private:
    void Release();
};

//--//

struct CLR_RT_ArrayListHelper
{
    static const int c_defaultCapacity = 2;

    static const int FIELD___items = 1;
    static const int FIELD___size = 2;

    //--//

    static HRESULT PrepareArrayList(CLR_RT_HeapBlock &pThisRef, int count, int capacity);
    static HRESULT ExtractArrayFromArrayList(
        CLR_RT_HeapBlock &pThisRef,
        CLR_RT_HeapBlock_Array *&array,
        int &count,
        int &capacity);
};

//--//

struct CLR_RT_ByteArrayReader
{
    HRESULT Init(const unsigned char *src, unsigned int srcSize);

    HRESULT Read(void *dst, unsigned int size);
    HRESULT Read1Byte(void *dst);

    HRESULT Skip(unsigned int size);

    bool IsValid()
    {
        return (source && sourceSize > 0);
    }

    const unsigned char *source;
    unsigned int sourceSize;
};

////////////////////////////////////////////////////////////////////////////////////////////////////

struct CLR_RT_SignatureParser
{
    static const int c_TypeSpec = 0;
    static const int c_Interfaces = 1;
    static const int c_Field = 2;
    static const int c_Method = 3;
    static const int c_Locals = 4;
    static const int c_Object = 5;
    static const int c_MethodSpec = 7;
    static const int c_LocalVar = 8;
    static const int c_RuntimeTypeSpec = 9;

    struct Element
    {
        bool IsByRef;
        int Levels;
        NanoCLRDataType DataType;
        CLR_RT_TypeDef_Index Class;
        CLR_RT_TypeSpec_Index TypeSpec;

        /// @brief Generic Parameter position
        CLR_INDEX GenericParamPosition;

        /// @brief Signature is from a GenericInstance
        bool IsGenericInst;

        /// @brief Generic parameters count
        int GenParamCount;
    };

    CLR_RT_HeapBlock *ObjectList;
    CLR_RT_Assembly *Assembly;
    CLR_PMETADATA Signature;

    /// @brief Signature type being processed, from the constants.
    int Type;

    /// @brief Flags for signature parsing. For methods this is the ECMA-335 calling convention.
    CLR_UINT8 Flags;

    /// @brief Parameters count
    int ParamCount;

    /// @brief Generic parameters count
    int GenParamCount;

    /// @brief Index into MetodDef table
    CLR_INDEX Method;

    /// @brief When true the next CLASS/VALUETYPE element must read its arg-count byte unconditionally.
    /// Set by DATATYPE_GENERICINST and cleared after the following class element is consumed.
    /// This is required for nested generic types (e.g. List<T>.Enumerator) whose TypeDef has
    /// genericParamCount == 0 (no own generic params) even though the metadata processor writes
    /// cumulative enclosing-type arg counts into the signature.
    /// Always reset to false by every Initialize_* function.
    bool m_pendingGenericInst;

    /// @brief Nodes left to read in c_RuntimeTypeSpec mode.
    CLR_UINT8 m_runtimeNodesLeft;

    //--//

    void Initialize_TypeSpec(CLR_RT_Assembly *assm, CLR_PMETADATA ts);
    void Initialize_TypeSpec(CLR_RT_Assembly *assm, const CLR_RECORD_TYPESPEC *ts);
    void Initialize_TypeSpec(CLR_RT_TypeSpec_Instance tsInstance);

    void Initialize_Interfaces(CLR_RT_Assembly *assm, const CLR_RECORD_TYPEDEF *td);
    void Initialize_MethodLocals(CLR_RT_Assembly *assm, const CLR_RECORD_METHODDEF *md);
    void Initialize_LocalVar(CLR_RT_Assembly *assm, const CLR_PMETADATA sig);

    void Initialize_FieldDef(CLR_RT_Assembly *assm, const CLR_RECORD_FIELDDEF *fd);
    void Initialize_FieldDef(CLR_RT_Assembly *assm, CLR_PMETADATA fd);

    void Initialize_FieldSignature(CLR_RT_Assembly *assm, CLR_PMETADATA md);

    void Initialize_MethodSignature(CLR_RT_Assembly *assm, const CLR_RECORD_METHODDEF *md);
    void Initialize_MethodSignature(CLR_RT_Assembly *assm, CLR_PMETADATA md);
    void Initialize_MethodSignature(CLR_RT_MethodDef_Instance *mdInstance);
    void Initialize_MethodSignature(CLR_RT_MethodSpec_Instance *msInstance);

    void Initialize_Objects(CLR_RT_HeapBlock *lst, int count, bool fTypes);

    int Available() const
    {
        return ParamCount;
    }

    HRESULT Advance(Element &res);

    /// @brief Advances over one whole parameter, returning a generic instantiation as a single element.
    HRESULT AdvanceParameter(Element &res);
};

////////////////////////////////////////////////////////////////////////////////////////////////////

#define NANOCLR_FOREACH_ASSEMBLY(ts)                                                                                   \
    {                                                                                                                  \
        CLR_RT_Assembly **ppASSM = (ts).m_assemblies;                                                                  \
        size_t iASSM = (ts).m_assembliesMax;                                                                           \
        for (; iASSM--; ppASSM++)                                                                                      \
        {                                                                                                              \
            CLR_RT_Assembly *pASSM = *ppASSM;                                                                          \
            if (pASSM)

#define NANOCLR_FOREACH_ASSEMBLY_END()                                                                                 \
    }                                                                                                                  \
    }

#define NANOCLR_FOREACH_ASSEMBLY_NULL(ts)                                                                              \
    {                                                                                                                  \
        CLR_RT_Assembly **ppASSM = (ts).m_assemblies;                                                                  \
        size_t iASSM = ARRAYSIZE((ts).m_assemblies);                                                                   \
        CLR_INDEX index = 1;                                                                                           \
        for (; iASSM--; ppASSM++, index++)                                                                             \
        {                                                                                                              \
            if (*ppASSM == nullptr)

#define NANOCLR_FOREACH_ASSEMBLY_NULL_END()                                                                            \
    }                                                                                                                  \
    }

#if defined(NANOCLR_APPDOMAINS)
#define NANOCLR_FOREACH_ASSEMBLY_IN_APPDOMAIN(ad)                                                                      \
    NANOCLR_FOREACH_NODE(CLR_RT_AppDomainAssembly, appDomainAssembly, (ad)->m_appDomainAssemblies)                     \
    {                                                                                                                  \
        CLR_RT_Assembly *pASSM = appDomainAssembly->m_assembly;

#define NANOCLR_FOREACH_ASSEMBLY_IN_APPDOMAIN_END()                                                                    \
    }                                                                                                                  \
    NANOCLR_FOREACH_NODE_END()

#define NANOCLR_FOREACH_ASSEMBLY_IN_CURRENT_APPDOMAIN(ts)                                                              \
    NANOCLR_FOREACH_ASSEMBLY_IN_APPDOMAIN(g_CLR_RT_ExecutionEngine.GetCurrentAppDomain())
#define NANOCLR_FOREACH_ASSEMBLY_IN_CURRENT_APPDOMAIN_END() NANOCLR_FOREACH_ASSEMBLY_IN_APPDOMAIN_END()
#else
#define NANOCLR_FOREACH_ASSEMBLY_IN_APPDOMAIN(ts, ad)       NANOCLR_FOREACH_ASSEMBLY(ts)
#define NANOCLR_FOREACH_ASSEMBLY_IN_APPDOMAIN_END()         NANOCLR_FOREACH_ASSEMBLY_END()
#define NANOCLR_FOREACH_ASSEMBLY_IN_CURRENT_APPDOMAIN(ts)   NANOCLR_FOREACH_ASSEMBLY(ts)
#define NANOCLR_FOREACH_ASSEMBLY_IN_CURRENT_APPDOMAIN_END() NANOCLR_FOREACH_ASSEMBLY_END()
#endif
// This type is needed on PC only for Interop code generation. For device code forward declaration only
class CLR_RT_VectorOfManagedElements;

#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif

struct CLR_RT_Assembly : public CLR_RT_HeapBlock_Node // EVENT HEAP - NO RELOCATION -
{
    struct Offsets
    {
        size_t base;
        size_t assemblyRef;
        size_t typeRef;
        size_t fieldRef;
        size_t methodRef;
        size_t typeDef;
        size_t fieldDef;
        size_t methodDef;
        size_t methodSpec;
        size_t typeSpec;

#if !defined(NANOCLR_APPDOMAINS)
        size_t staticFieldsCount;
#endif

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
        size_t debuggingInfoMethods;
#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    };

    //--//

    //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // NEED TO KEEP THESE IN SYNC WITH Enum 'Commands.DebuggingResolveAssembly.ResolvedStatus' on debugger library code
    // //
    //////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    static const CLR_UINT32 Resolved = 0x00000001;
    static const CLR_UINT32 ResolutionCompleted = 0x00000002;
    static const CLR_UINT32 PreparedForExecution = 0x00000004;
    static const CLR_UINT32 Deployed = 0x00000008;
    static const CLR_UINT32 PreparingForExecution = 0x00000010;
    static const CLR_UINT32 StaticConstructorsExecuted = 0x00000020;
    static const CLR_UINT32 StaticGenericConstructorsExecuted = 0x00000040;
    // this flag should be set when the m_header was malloc'ed
    static const CLR_UINT32 FreeOnDestroy = 0x00000100;

    // Relative to the type system (for static fields access).
    CLR_UINT32 assemblyIndex;
    CLR_UINT32 flags;

    // ANY HEAP - DO RELOCATION -
    const CLR_RECORD_ASSEMBLY *header;
    // ANY HEAP - DO RELOCATION -
    const char *name;

    const CLR_RT_MethodHandler *nativeCode;
    CLR_UINT32 nativeCodeCount;

    int tablesSize[TBL_Max];

#if !defined(NANOCLR_APPDOMAINS)
    // EVENT HEAP - NO RELOCATION - (but the data they point to has to be relocated)
    CLR_RT_HeapBlock *staticFields;
#endif

    int staticFieldsCount;

    // ANY HEAP - DO RELOCATION -
    CLR_RT_HeapBlock_Array *file;

    // EVENT HEAP - NO RELOCATION - (but the data they point to has to be relocated)
    CLR_RT_AssemblyRef_CrossReference *crossReferenceAssemblyRef;
    // EVENT HEAP - NO RELOCATION - (but the data they point to has to be relocated)
    CLR_RT_TypeRef_CrossReference *crossReferenceTypeRef;
    // EVENT HEAP - NO RELOCATION - (but the data they point to has to be relocated)
    CLR_RT_FieldRef_CrossReference *crossReferenceFieldRef;
    // EVENT HEAP - NO RELOCATION - (but the data they point to has to be relocated)
    CLR_RT_MethodRef_CrossReference *crossReferenceMethodRef;
    // EVENT HEAP - NO RELOCATION - (but the data they point to has to be relocated)
    CLR_RT_TypeDef_CrossReference *crossReferenceTypeDef;
    // EVENT HEAP - NO RELOCATION - (but the data they point to has to be relocated)
    CLR_RT_FieldDef_CrossReference *crossReferenceFieldDef;
    // EVENT HEAP - NO RELOCATION - (but the data they point to has to be relocated)
    CLR_RT_MethodDef_CrossReference *crossReferenceMethodDef;
    // EVENT HEAP - NO RELOCATION - (but the data they point to has to be relocated)
    CLR_RT_MethodSpec_CrossReference *crossReferenceMethodSpec;
    // EVENT HEAP - NO RELOCATION - (but the data they point to has to be relocated)
    CLR_RT_TypeSpec_CrossReference *crossReferenceTypeSpec;

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    // EVENT HEAP - NO RELOCATION - (but the data they point to has to be relocated)
    CLR_RT_MethodDef_DebuggingInfo *debuggingInfoMethodDef;
#endif // NANOCLR_ENABLE_SOURCELEVELDEBUGGING

#if defined(NANOCLR_TRACE_STACK_HEAVY) && defined(VIRTUAL_DEVICE)
    int maxOpcodes;
    int *stackDepth;
#endif

#if defined(VIRTUAL_DEVICE)
    std::string *path;
#endif

    //--//

    static void InitString();

    bool IsSameAssembly(const CLR_RT_Assembly &assm) const;

#if defined(VIRTUAL_DEVICE)

    static void InitString(std::map<std::string, CLR_OFFSET> &map);
    static HRESULT CreateInstance(const CLR_RECORD_ASSEMBLY *data, CLR_RT_Assembly *&assm, const wchar_t *szName);

#endif

    //--//

    static HRESULT CreateInstance(const CLR_RECORD_ASSEMBLY *data, CLR_RT_Assembly *&assm);
    void DestroyInstance();

    void AssemblyInitialize(CLR_RT_Assembly::Offsets &offsets);

    bool ResolveAssemblyRef(bool fOutput);
    HRESULT ResolveTypeRef();
    HRESULT ResolveFieldRef();
    HRESULT ResolveMethodRef();
    HRESULT ResolveTypeSpec();
    void ResolveTypeDef();
    void ResolveMethodDef();
    void ResolveLink();
    HRESULT ResolveComputeHashes();
    HRESULT ResolveAllocateStaticFields(CLR_RT_HeapBlock *pStaticFields);
    HRESULT ResolveAllocateGenericTypeStaticFields();
    CLR_RT_HeapBlock *GetStaticFieldByFieldDef(
        const CLR_RT_FieldDef_Index &fdIndex,
        const CLR_RT_TypeSpec_Index *genericType,
        const CLR_RT_TypeSpec_Index *contextTypeSpec = nullptr,
        const CLR_RT_MethodDef_Instance *contextMethod = nullptr);
    HRESULT PrepareForExecution();

    CLR_UINT32 ComputeAssemblyHash();
    CLR_UINT32 ComputeAssemblyHash(const CLR_RECORD_ASSEMBLYREF *ar);

    bool FindTypeDef(
        const char *name,
        const char *nameSpace,
        CLR_RT_TypeDef_Index &index,
        CLR_STRING nameId = 0,
        CLR_STRING nameSpaceId = 0);
    bool FindTypeDef(const char *name, CLR_INDEX scope, CLR_RT_TypeDef_Index &index, CLR_STRING nameId = 0);
    bool FindTypeDef(CLR_UINT32 hash, CLR_RT_TypeDef_Index &index);

    bool FindTypeSpec(const CLR_PMETADATA sig, CLR_RT_TypeSpec_Index &index);
    bool FindMethodSpecFromTypeSpec(CLR_INDEX typeSpecIndex, CLR_RT_MethodSpec_Index &index);

    bool FindFieldDef(
        const CLR_RECORD_TYPEDEF *src,
        const char *name,
        CLR_RT_Assembly *base,
        CLR_SIG sig,
        CLR_RT_FieldDef_Index &index,
        CLR_STRING nameId = 0);
    bool FindFieldDef(
        const CLR_RT_TypeSpec_Index *tsIndex,
        const char *name,
        CLR_RT_Assembly *base,
        CLR_SIG sig,
        CLR_RT_FieldDef_Index &index,
        CLR_STRING nameId = 0);
    bool FindMethodDef(
        const CLR_RECORD_TYPEDEF *src,
        const char *name,
        CLR_RT_Assembly *base,
        CLR_SIG sig,
        CLR_RT_MethodDef_Index &index,
        CLR_STRING nameId = 0);
    bool FindMethodDef(
        const CLR_RECORD_TYPESPEC *ts,
        const char *name,
        CLR_RT_Assembly *base,
        CLR_SIG sig,
        CLR_RT_MethodDef_Index &index,
        CLR_UINT32 &assmIndex,
        CLR_STRING nameId = 0);

    bool FindNextStaticConstructor(CLR_RT_MethodDef_Index &index);
    bool HasStaticConstructor(const CLR_RT_TypeDef_Index &typeDef) const;

    bool FindMethodBoundaries(CLR_INDEX i, CLR_OFFSET &start, CLR_OFFSET &end);

    void Relocate();

    //--//

    CLR_RT_TypeDef_Index GenericDefFromHash(CLR_UINT32 hash);
    CLR_RT_HeapBlock *GetStaticField(const int index);

    //--//

    CLR_PMETADATA GetTable(NanoCLRTable tbl) const
    {
        return (CLR_PMETADATA)header + header->startOfTables[tbl];
    }

#define NANOCLR_ASSEMBLY_RESOLVE(cls, tbl, index)                                                                      \
    (const cls *)((CLR_UINT8 *)header + header->startOfTables[tbl] + (sizeof(cls) * index))
    const CLR_RECORD_ASSEMBLYREF *GetAssemblyRef(CLR_INDEX i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_RECORD_ASSEMBLYREF, TBL_AssemblyRef, i);
    }
    const CLR_RECORD_TYPEREF *GetTypeRef(CLR_INDEX i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_RECORD_TYPEREF, TBL_TypeRef, i);
    }
    const CLR_RECORD_FIELDREF *GetFieldRef(CLR_INDEX i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_RECORD_FIELDREF, TBL_FieldRef, i);
    }
    const CLR_RECORD_METHODREF *GetMethodRef(CLR_INDEX i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_RECORD_METHODREF, TBL_MethodRef, i);
    }
    const CLR_RECORD_TYPEDEF *GetTypeDef(CLR_INDEX i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_RECORD_TYPEDEF, TBL_TypeDef, i);
    }
    const CLR_RECORD_FIELDDEF *GetFieldDef(CLR_INDEX i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_RECORD_FIELDDEF, TBL_FieldDef, i);
    }
    const CLR_RECORD_METHODDEF *GetMethodDef(CLR_INDEX i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_RECORD_METHODDEF, TBL_MethodDef, i);
    }
    CLR_INDEX FirstGenericParam(const CLR_RECORD_METHODDEF *md) const;

    const CLR_RECORD_GENERICPARAM *GetGenericParam(CLR_INDEX i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_RECORD_GENERICPARAM, TBL_GenericParam, i);
    }
    const CLR_RECORD_METHODSPEC *GetMethodSpec(CLR_INDEX i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_RECORD_METHODSPEC, TBL_MethodSpec, i);
    }
    const CLR_RECORD_ATTRIBUTE *GetAttribute(CLR_INDEX i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_RECORD_ATTRIBUTE, TBL_Attributes, i);
    }
    const CLR_RECORD_TYPESPEC *GetTypeSpec(CLR_INDEX i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_RECORD_TYPESPEC, TBL_TypeSpec, i);
    }
    const CLR_RECORD_RESOURCE_FILE *GetResourceFile(CLR_INDEX i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_RECORD_RESOURCE_FILE, TBL_ResourcesFiles, i);
    }
    const CLR_RECORD_RESOURCE *GetResource(CLR_INDEX i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_RECORD_RESOURCE, TBL_Resources, i);
    }
    CLR_PMETADATA GetResourceData(CLR_UINT32 i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_UINT8, TBL_ResourcesData, i);
    }
    const char *GetString(CLR_STRING i);
    static bool IsSharedString(CLR_STRING i);
    bool StringEquals(CLR_STRING i, const char *text, CLR_STRING textId);
    CLR_PMETADATA GetSignature(CLR_SIG i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_UINT8, TBL_Signatures, i);
    }
    CLR_PMETADATA GetByteCode(CLR_OFFSET i) const
    {
        return NANOCLR_ASSEMBLY_RESOLVE(CLR_UINT8, TBL_ByteCode, i);
    }
#undef NANOCLR_ASSEMBLY_RESOLVE

    //--//

#undef DECL_POSTFIX
#if defined(NANOCLR_TRACE_INSTRUCTIONS)
#define DECL_POSTFIX
#else
#define DECL_POSTFIX                                                                                                   \
    {                                                                                                                  \
    }
#endif

  public:
    void DumpOpcode(CLR_RT_StackFrame *stack, CLR_PMETADATA ip) DECL_POSTFIX;
    void DumpOpcodeDirect(
        CLR_RT_MethodDef_Instance &call,
        CLR_PMETADATA ip,
        CLR_PMETADATA ipStart,
        int pid,
        const CLR_RT_TypeSpec_Index *parentCtx = nullptr) DECL_POSTFIX;

  private:
    void DumpToken(
        CLR_UINT32 tk,
        const CLR_RT_MethodDef_Instance &methodDefInstance,
        const CLR_RT_TypeSpec_Index *contextTypeSpec) DECL_POSTFIX;
    void DumpSignature(CLR_SIG sig) DECL_POSTFIX;
    void DumpSignature(CLR_PMETADATA &p) DECL_POSTFIX;
    void DumpSignatureToken(CLR_PMETADATA &p) DECL_POSTFIX;
    void DumpFieldOwner(CLR_UINT32 index) DECL_POSTFIX;
    void DumpMethodOwner(CLR_UINT32 index) DECL_POSTFIX;

    //--//

#if defined(VIRTUAL_DEVICE)
    static FILE *s_output;
    static FILE *s_toclose;
#endif // VIRTUAL_DEVICE

    //--//

    PROHIBIT_ALL_CONSTRUCTORS(CLR_RT_Assembly);

    //--//

  private:
    CLR_UINT32 ComputeHashForName(const CLR_RT_TypeDef_Index &td, CLR_UINT32 hash);
    static CLR_UINT32 ComputeHashForType(NanoCLRDataType dt, CLR_UINT32 hash);
};

#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif

//--//

#if defined(NANOCLR_APPDOMAINS)

struct CLR_RT_AppDomain : public CLR_RT_ObjectToEvent_Destination // EVENT HEAP - NO RELOCATION -
{
    enum AppDomainState
    {
        AppDomainState_Loaded,
        AppDomainState_Unloading,
        AppDomainState_Unloaded
    };

    AppDomainState m_state;
    int m_id;
    CLR_RT_DblLinkedList m_appDomainAssemblies;
    CLR_RT_HeapBlock *m_globalLock;                          // OBJECT HEAP - DO RELOCATION -
    CLR_RT_HeapBlock_String *m_strName;                      // OBJECT HEAP - DO RELOCATION -
    CLR_RT_HeapBlock *m_outOfMemoryException;                // OBJECT HEAP - DO RELOCATION -
    CLR_RT_AppDomainAssembly *m_appDomainAssemblyLastAccess; // EVENT HEAP  - NO RELOCATION -
    bool m_fCanBeUnloaded;

    static HRESULT CreateInstance(const char *szName, CLR_RT_AppDomain *&appDomain);

    void DestroyInstance();
    void AppDomain_Initialize();
    void AppDomain_Uninitialize();
    bool IsLoaded();

    void Relocate();
    void RecoverFromGC();

    CLR_RT_AppDomainAssembly *FindAppDomainAssembly(CLR_RT_Assembly *assm);

    HRESULT MarshalObject(CLR_RT_HeapBlock &src, CLR_RT_HeapBlock &dst, CLR_RT_AppDomain *appDomainSrc = nullptr);
    HRESULT MarshalParameters(
        CLR_RT_HeapBlock *callerArgs,
        CLR_RT_HeapBlock *calleeArgs,
        int count,
        bool fOnReturn,
        CLR_RT_AppDomain *appDomainSrc = nullptr);

    HRESULT VerifyTypeIsLoaded(const CLR_RT_TypeDef_Index &index);
    HRESULT GetAssemblies(CLR_RT_HeapBlock &ref);
    HRESULT LoadAssembly(CLR_RT_Assembly *assm);
    HRESULT GetManagedObject(CLR_RT_HeapBlock &obj);
};

struct CLR_RT_AppDomainAssembly : public CLR_RT_HeapBlock_Node // EVENT HEAP - NO RELOCATION -
{
    static const CLR_UINT32 StaticConstructorsExecuted = 0x00000001;

    CLR_UINT32 m_flags;
    CLR_RT_AppDomain *m_appDomain;     // EVENT HEAP - NO RELOCATION -
    CLR_RT_Assembly *m_assembly;       // EVENT HEAP - NO RELOCATION -
    CLR_RT_HeapBlock *m_pStaticFields; // EVENT HEAP - NO RELOCATION - (but the data they point to has to be relocated)

    static HRESULT CreateInstance(
        CLR_RT_AppDomain *appDomain,
        CLR_RT_Assembly *assm,
        CLR_RT_AppDomainAssembly *&appDomainAssembly);

    void DestroyInstance();
    HRESULT AppDomainAssembly_Initialize(CLR_RT_AppDomain *appDomain, CLR_RT_Assembly *assm);

    void Relocate();
};

#endif // NANOCLR_APPDOMAINS

//--//

struct CLR_RT_WellKnownTypes
{
    CLR_RT_TypeDef_Index Boolean;
    CLR_RT_TypeDef_Index Int8;
    CLR_RT_TypeDef_Index UInt8;

    CLR_RT_TypeDef_Index Char;
    CLR_RT_TypeDef_Index Int16;
    CLR_RT_TypeDef_Index UInt16;

    CLR_RT_TypeDef_Index Int32;
    CLR_RT_TypeDef_Index UInt32;
    CLR_RT_TypeDef_Index Single;

    CLR_RT_TypeDef_Index Int64;
    CLR_RT_TypeDef_Index UInt64;
    CLR_RT_TypeDef_Index Double;
    CLR_RT_TypeDef_Index DateTime;
    CLR_RT_TypeDef_Index TimeSpan;
    CLR_RT_TypeDef_Index String;

    // need this prefix to disambiguate type in TI plaform
    CLR_RT_TypeDef_Index n_Void;
    CLR_RT_TypeDef_Index Object;
    CLR_RT_TypeDef_Index ValueType;
    CLR_RT_TypeDef_Index Enum;
    CLR_RT_TypeDef_Index Nullable;
    CLR_RT_TypeDef_Index IFormattable;

    CLR_RT_TypeDef_Index AppDomainUnloadedException;
    CLR_RT_TypeDef_Index ArgumentNullException;
    CLR_RT_TypeDef_Index ArgumentException;
    CLR_RT_TypeDef_Index ArgumentOutOfRangeException;
    CLR_RT_TypeDef_Index Exception;
    CLR_RT_TypeDef_Index IndexOutOfRangeException;
    CLR_RT_TypeDef_Index ArrayTypeMismatchException;
    CLR_RT_TypeDef_Index TargetException;
    CLR_RT_TypeDef_Index TargetParameterCountException;
    CLR_RT_TypeDef_Index MemberAccessException;
    CLR_RT_TypeDef_Index MissingMethodException;
    CLR_RT_TypeDef_Index ThreadAbortException;
    CLR_RT_TypeDef_Index InvalidOperationException;
    CLR_RT_TypeDef_Index InvalidCastException;
    CLR_RT_TypeDef_Index FormatException;
    CLR_RT_TypeDef_Index OverflowException;
    CLR_RT_TypeDef_Index NotSupportedException;
    CLR_RT_TypeDef_Index NotImplementedException;
    CLR_RT_TypeDef_Index NullReferenceException;
    CLR_RT_TypeDef_Index OutOfMemoryException;
    CLR_RT_TypeDef_Index TimeoutException;
    CLR_RT_TypeDef_Index ObjectDisposedException;
    CLR_RT_TypeDef_Index ConstraintException;
    CLR_RT_TypeDef_Index WatchdogException;

    CLR_RT_TypeDef_Index Delegate;
    CLR_RT_TypeDef_Index MulticastDelegate;

    CLR_RT_TypeDef_Index Array;
    CLR_RT_TypeDef_Index SZArrayHelper;
    CLR_RT_TypeDef_Index ArrayList;
    CLR_RT_TypeDef_Index ICloneable;
    CLR_RT_TypeDef_Index IList;

    CLR_RT_TypeDef_Index Assembly;
    CLR_RT_TypeDef_Index TypeStatic;
    CLR_RT_TypeDef_Index Type;
    CLR_RT_TypeDef_Index ConstructorInfo;
    CLR_RT_TypeDef_Index MethodInfo;
    CLR_RT_TypeDef_Index FieldInfo;

    CLR_RT_TypeDef_Index WeakReference;

    CLR_RT_TypeDef_Index Guid;

    CLR_RT_TypeDef_Index SerializationHintsAttribute;
    CLR_RT_TypeDef_Index Bitmap;
    CLR_RT_TypeDef_Index Font;

    CLR_RT_TypeDef_Index TouchEvent;
    CLR_RT_TypeDef_Index TouchInput;

    CLR_RT_TypeDef_Index NetworkInterface;
    CLR_RT_TypeDef_Index Wireless80211Configuration;
    CLR_RT_TypeDef_Index WirelessAPConfiguration;
    CLR_RT_TypeDef_Index WirelessAPStation;

#if defined(NANOCLR_APPDOMAINS)
    CLR_RT_TypeDef_Index m_AppDomain;
    CLR_RT_TypeDef_Index m_MarshalByRefObject;
#endif

    CLR_RT_TypeDef_Index Thread;
    CLR_RT_TypeDef_Index ResourceManager;

    CLR_RT_TypeDef_Index SocketException;

    CLR_RT_TypeDef_Index CryptographicException;
    CLR_RT_TypeDef_Index I2cTransferResult;

    CLR_RT_TypeDef_Index RmtSymbol;

    PROHIBIT_COPY_CONSTRUCTORS(CLR_RT_WellKnownTypes);
};

extern CLR_RT_WellKnownTypes g_CLR_RT_WellKnownTypes;

struct CLR_RT_WellKnownMethods
{
    CLR_RT_MethodDef_Index m_ResourceManager_GetObjectFromId;
    CLR_RT_MethodDef_Index m_ResourceManager_GetObjectChunkFromId;

    PROHIBIT_COPY_CONSTRUCTORS(CLR_RT_WellKnownMethods);
};

extern CLR_RT_WellKnownMethods g_CLR_RT_WellKnownMethods;

//--//

typedef void (CLR_RT_HeapBlock::*CLR_RT_HeapBlockRelocate)();

// clang-format off

struct CLR_RT_DataTypeLookup
{
    static const CLR_UINT8 c_NA =                   0x00;
    static const CLR_UINT8 c_VariableSize =         0xFF;

    static const CLR_UINT32 c_Primitive =           0x00000001;
    static const CLR_UINT32 c_Interface =           0x00000002;
    static const CLR_UINT32 c_Class =               0x00000004;
    static const CLR_UINT32 c_ValueType =           0x00000008;
    static const CLR_UINT32 c_Enum =                0x00000010;
    static const CLR_UINT32 c_SemanticMask =        0x0000001F;

    static const CLR_UINT32 c_Array =               0x00000020;
    static const CLR_UINT32 c_ArrayList =           0x00000040;
    static const CLR_UINT32 c_SemanticMask2 =       0x0000007F;

    static const CLR_UINT32 c_Var =                 0x00000100;
    static const CLR_UINT32 c_GenericInstance =     0x00000200;
    static const CLR_UINT32 c_MVar =                0x00000400;

    static const CLR_UINT32 c_Reference =           0x00010000;
    static const CLR_UINT32 c_Numeric =             0x00020000;
    static const CLR_UINT32 c_Integer =             0x00040000;
    static const CLR_UINT32 c_Signed =              0x00080000;
    
    // This isn't an indirect reference.
    static const CLR_UINT32 c_Direct =              0x00100000;

    // A value type that is kept in a single HeapBlock.
    static const CLR_UINT32 c_OptimizedValueType =  0x00200000; 


    // This DataType represents a managed type, or a pointer to a managed
    // type More specifically, TypeDescriptor::InitializeFromObject
    // will succeed when starting from an object of with this DataType
    static const CLR_UINT32 c_ManagedType =         0x00400000; 

    CLR_UINT32 m_flags;
    CLR_UINT8 m_sizeInBits;
    CLR_UINT8 m_sizeInBytes;
    CLR_UINT8 m_promoteTo;
    CLR_UINT8 m_convertToElementType;

    CLR_RT_TypeDef_Index *m_cls;
    CLR_RT_HeapBlockRelocate m_relocate;

#if defined(VIRTUAL_DEVICE) || defined(NANOCLR_TRACE_MEMORY_STATS)
    const char *m_name;
#endif
};

// clang-format on

extern const CLR_RT_DataTypeLookup c_CLR_RT_DataTypeLookup[];

//--//

struct CLR_RT_OpcodeLookup
{
    static const CLR_UINT16 COND_BRANCH_NEVER = 0x0000;
    static const CLR_UINT16 COND_BRANCH_ALWAYS = 0x0001;
    static const CLR_UINT16 COND_BRANCH_IFTRUE = 0x0002;
    static const CLR_UINT16 COND_BRANCH_IFFALSE = 0x0003;
    static const CLR_UINT16 COND_BRANCH_IFEQUAL = 0x0004;
    static const CLR_UINT16 COND_BRANCH_IFNOTEQUAL = 0x0005;
    static const CLR_UINT16 COND_BRANCH_IFGREATER = 0x0006;
    static const CLR_UINT16 COND_BRANCH_IFGREATEROREQUAL = 0x0007;
    static const CLR_UINT16 COND_BRANCH_IFLESS = 0x0008;
    static const CLR_UINT16 COND_BRANCH_IFLESSOREQUAL = 0x0009;
    static const CLR_UINT16 COND_BRANCH_IFMATCH = 0x000A;
    static const CLR_UINT16 COND_BRANCH_THROW = 0x000B;
    static const CLR_UINT16 COND_BRANCH_MASK = 0x000F;

    static const CLR_UINT16 COND_OVERFLOW = 0x0010;
    static const CLR_UINT16 COND_UNSIGNED = 0x0020;

    static const CLR_UINT16 STACK_RESET = 0x0080;

    static const CLR_UINT16 ATTRIB_HAS_TARGET = 0x0100;
    static const CLR_UINT16 ATTRIB_HAS_DT = 0x0200;
    static const CLR_UINT16 ATTRIB_HAS_INDEX = 0x0400;
    static const CLR_UINT16 ATTRIB_HAS_TOKEN = 0x0800;
    static const CLR_UINT16 ATTRIB_HAS_I4 = 0x1000;
    static const CLR_UINT16 ATTRIB_HAS_R4 = 0x2000;
    static const CLR_UINT16 ATTRIB_HAS_I8 = 0x4000;
    static const CLR_UINT16 ATTRIB_HAS_R8 = 0x8000;

#if defined(NANOCLR_OPCODE_NAMES)
    const char *m_name;
#endif

#if defined(NANOCLR_OPCODE_STACKCHANGES)
    CLR_UINT8 m_stackChanges;
#endif

    CLR_OpcodeParam m_opParam;

    //--//

#if defined(NANOCLR_OPCODE_PARSER)
    CLR_LOGICAL_OPCODE m_logicalOpcode;
    NanoCLRDataType m_dt;
    CLR_INT8 m_index;
    CLR_UINT16 m_flags;
#endif
#if defined(NANOCLR_OPCODE_STACKCHANGES)
    CLR_UINT32 StackPop() const
    {
        return m_stackChanges >> 4;
    }
    CLR_UINT32 StackPush() const
    {
        return m_stackChanges & 0xF;
    }
    CLR_INT32 StackChanges() const
    {
        return StackPush() - StackPop();
    }
#endif

#if defined(NANOCLR_OPCODE_NAMES)
    const char *Name() const
    {
        return m_name;
    }
#else
    const char *Name() const
    {
        return "";
    }
#endif
};

extern const CLR_RT_OpcodeLookup c_CLR_RT_OpcodeLookup[];

//--//

struct CLR_RT_LogicalOpcodeLookup
{
    static const CLR_UINT32 RESTARTPOINT_NEXT = 0x00000001;
    static const CLR_UINT32 EXCEPTION = 0x00000002;
    static const CLR_UINT32 EXCEPTION_IF_OVERFLOW = 0x00000010;
    static const CLR_UINT32 EXCEPTION_IF_ZERO = 0x00000020;
    static const CLR_UINT32 EXCEPTION_ON_CAST = 0x00000040;

#if defined(NANOCLR_OPCODE_NAMES)
    const char *m_name;
#endif

    CLR_UINT32 m_flags;

#if defined(NANOCLR_OPCODE_NAMES)
    const char *Name() const
    {
        return m_name;
    }
#else
    const char *Name() const
    {
        return "";
    }
#endif
};

extern const CLR_RT_LogicalOpcodeLookup c_CLR_RT_LogicalOpcodeLookup[];

//--//

// One canonical element of a closed instantiation, see CLAUDE.md "Runtime-closed instantiations".
struct CLR_RT_GenericInstanceNode
{
    CLR_RT_TypeDef_Index Class;
    CLR_UINT8 DataType;
    CLR_UINT8 Levels;
    CLR_UINT8 ArgCount;
    CLR_UINT8 Position;
};

CT_ASSERT(sizeof(CLR_RT_GenericInstanceNode) == 8)

struct CLR_RT_GenericInstance
{
    static const CLR_UINT8 c_Scheduled = 0x01;
    static const CLR_UINT8 c_Executed = 0x02;
    static const CLR_UINT8 c_Open = 0x04;

    static const int c_MaxNodes = 16;

    CLR_UINT32 m_hash;

    // closed row or runtime index
    CLR_RT_TypeSpec_Index m_self;

    // row it was first reached through
    CLR_RT_TypeSpec_Index m_origin;

    CLR_RT_HeapBlock *m_fields;
    CLR_RT_FieldDef_Index *m_fieldDefs;
    CLR_UINT16 m_count;

    CLR_UINT8 m_flags;
    CLR_UINT8 m_nodeCount;

    CLR_RT_GenericInstanceNode m_nodes[1];
};

struct CLR_RT_GenericTarget
{
    CLR_RT_GenericInstanceNode m_nodes[CLR_RT_GenericInstance::c_MaxNodes];
    int m_count;
};

enum CLR_RT_GenericMatch
{
    GenericMatch_Same,
    GenericMatch_Different,
    GenericMatch_NoTypeSpec,
    GenericMatch_Unresolved,
};

enum CLR_RT_GenericAssign
{
    GenericAssign_Fail,
    GenericAssign_Pass,
    GenericAssign_Unknown,
};

// A type in a node stream: the root of a pre-order subtree and the array levels still to peel.
struct CLR_RT_GenericRef
{
    const CLR_RT_GenericInstanceNode *node;
    const CLR_RT_GenericInstanceNode *end;
    int levels;
};

// Assignability between closed generic instances: variance of each argument, interface and base walks, array elements.
struct CLR_RT_GenericAssignability
{
    static int SubtreeSize(const CLR_RT_GenericInstanceNode *n, const CLR_RT_GenericInstanceNode *end);
    static int VarianceOf(const CLR_RT_TypeDef_Instance &def, int index);
    static CLR_RT_GenericInstance *RecordOfSubtree(const CLR_RT_GenericInstanceNode *n, int size);

    static bool SameClassAssignable(CLR_RT_GenericRef s, CLR_RT_GenericRef t, int depth);
    static CLR_RT_GenericAssign AncestorSearch(
        const CLR_RT_TypeDef_Instance &start,
        const CLR_RT_GenericInstance *context,
        CLR_RT_GenericRef t,
        int depth,
        bool &open);
    static CLR_RT_GenericAssign Assignable(CLR_RT_GenericRef s, CLR_RT_GenericRef t, bool element, int depth);

    static bool IsVariantAssignable(const CLR_RT_GenericInstance &source, const CLR_RT_GenericInstance &target);
    static bool IsVariantWord(const CLR_RT_ReflectionDef_Index &source, const CLR_RT_ReflectionDef_Index &target);

    static CLR_RT_GenericMatch MatchObjectNodes(
        const CLR_RT_HeapBlock &ref,
        const CLR_RT_GenericInstanceNode *nodes,
        int count);
};

struct CLR_RT_GenericDispatch
{
    static bool CollectElementNodes(CLR_RT_SignatureParser &parser, CLR_RT_GenericTarget &out, bool &isByRef);
    static bool SubstituteNodes(CLR_RT_GenericTarget &stream, const CLR_RT_GenericTarget *binding)
    {
        return binding == nullptr || SubstituteNodes(stream, binding->m_nodes, binding->m_count, nullptr, 0);
    }
    static bool SubstituteNodes(
        CLR_RT_GenericTarget &stream,
        const CLR_RT_GenericInstanceNode *binding,
        int bindingCount,
        const CLR_RT_GenericInstanceNode *methodBinding,
        int methodCount);
    static bool GetBaseContext(
        const CLR_RT_TypeDef_Instance &inst,
        const CLR_RT_GenericTarget *context,
        CLR_RT_GenericTarget &base);
    static HRESULT GetCalleeBinding(
        const CLR_RT_TypeDef_Index &cls,
        const CLR_RT_TypeDef_Instance &declaring,
        const CLR_RT_GenericInstance *site,
        const CLR_RT_GenericInstance *receiver,
        CLR_RT_GenericTarget &binding,
        bool &ambiguous);
    static int MatchSignatureInClass(
        CLR_RT_MethodDef_Instance &callee,
        const CLR_RT_GenericTarget *calleeBinding,
        CLR_RT_Assembly *assembly,
        const CLR_RECORD_METHODDEF *method,
        const CLR_RT_GenericTarget *context);
    static bool FindVirtualMethodInChain(
        const CLR_RT_TypeDef_Index &cls,
        CLR_RT_MethodDef_Instance &calleeInst,
        const char *calleeName,
        bool suffixMatchOnly,
        bool useNodes,
        const CLR_RT_GenericTarget *calleeBinding,
        CLR_RT_MethodDef_Index &index);
    static bool FindExplicitImplementation(
        const CLR_RT_TypeDef_Index &cls,
        CLR_RT_MethodDef_Instance &calleeInst,
        const CLR_RT_TypeDef_Instance &declaring,
        const char *calleeName,
        CLR_RT_MethodDef_Index &index);
};

#if CONFIG_NF_FEATURE_SUPPORT_REFLECTION

// Generic types and methods instantiated from Types (MakeGenericType, MakeGenericMethod, Delegate.Method).
struct CLR_RT_GenericInstantiation
{
    static HRESULT MakeGenericInstance(
        const CLR_RT_TypeDef_Instance &type,
        const CLR_RT_MethodDef_Instance *method,
        CLR_UINT16 ownerSlot,
        CLR_RT_HeapBlock_Array *arguments,
        CLR_RT_GenericInstance *&record);
    static CLR_UINT16 GetMethodInstanceSlot(const CLR_RT_MethodSpec_Index &methodSpec, CLR_UINT16 ownerSlot);
    static HRESULT AppendArgumentNodes(
        CLR_RT_HeapBlock_Array *arguments,
        CLR_UINT32 assembly,
        CLR_UINT32 first,
        int arity,
        CLR_RT_GenericTarget &built,
        CLR_RT_ReflectionDef_Index *words);
    static int GetNestingDepth(const CLR_RT_GenericInstanceNode *nodes, int count);
    static HRESULT CheckGenericConstraints(
        CLR_UINT32 assembly,
        CLR_UINT32 first,
        int arity,
        const CLR_RT_ReflectionDef_Index *words,
        const CLR_RT_GenericTarget &built,
        const CLR_RT_GenericInstance *owner,
        bool method);
    static HRESULT CloseConstraintWord(
        CLR_RT_ReflectionDef_Index &constraint,
        const CLR_RT_ReflectionDef_Index *words,
        const CLR_RT_GenericTarget &built,
        const CLR_RT_GenericInstance *owner,
        bool method);
    static bool HasPublicDefaultConstructor(const CLR_RT_TypeDef_Instance &td);
    static bool IsByRefLike(const CLR_RT_TypeDef_Instance &td);
};

#endif // CONFIG_NF_FEATURE_SUPPORT_REFLECTION

//--//

struct CLR_RT_TypeSystem // EVENT HEAP - NO RELOCATION -
{
    struct CompatibilityLookup
    {
        const char *name;
        CLR_RECORD_VERSION version;
    };

    //--//

    static const int c_MaxAssemblies = 64;

    //--//

    static const CLR_UINT32 TYPENAME_FLAGS_FULL = 0x1;
    static const CLR_UINT32 TYPENAME_NESTED_SEPARATOR_DOT = 0x2;

    //--//

    CLR_RT_Assembly *m_assemblies[c_MaxAssemblies]; // EVENT HEAP - NO RELOCATION - array of CLR_RT_Assembly
    size_t m_assembliesMax;
    CLR_RT_Assembly *m_assemblyMscorlib;
    CLR_RT_Assembly *m_assemblyNative;

    CLR_RT_MethodDef_Index m_entryPoint;

    // Closed generic instantiations: identity, static storage and .cctor state
    CLR_RT_GenericInstance **m_genericInstances;
    CLR_UINT32 m_genericInstancesCount;
    CLR_UINT32 m_genericInstancesMaxCount;

    //--//

    void TypeSystem_Initialize();
    void TypeSystem_Cleanup();

    void Relocate();

    void Link(CLR_RT_Assembly *assm);
    void PostLinkageProcessing(CLR_RT_Assembly *assm);

    HRESULT ResolveAll();
    HRESULT PrepareForExecution();
    HRESULT PrepareForExecutionHelper(const char *szAssembly);

    CLR_RT_Assembly *FindAssembly(const char *name, const CLR_RECORD_VERSION *ver, bool fExact);

    bool FindTypeDef(const char *name, const char *nameSpace, CLR_RT_Assembly *assm, CLR_RT_TypeDef_Index &res);
    bool FindTypeDef(const char *name, CLR_RT_Assembly *assm, CLR_RT_TypeDef_Index &res);
    bool FindTypeDef(const char *name, const char *nameSpace, CLR_RT_TypeDef_Index &res);
    bool FindTypeDef(CLR_UINT32 hash, CLR_RT_TypeDef_Index &res);
    bool FindTypeDef(const char *name, CLR_RT_TypeDef_Index &res);
    bool FindTypeDef(const char *name, CLR_RT_Assembly *assm, CLR_RT_ReflectionDef_Index &reflex);

    HRESULT LocateResourceFile(CLR_RT_Assembly_Instance assm, const char *name, CLR_INT32 &indexResourceFile);
    HRESULT LocateResource(
        CLR_RT_Assembly_Instance assm,
        CLR_INT32 indexResourceFile,
        CLR_INT16 id,
        const CLR_RECORD_RESOURCE *&res,
        CLR_UINT32 &size);

    HRESULT BuildTypeName(
        const CLR_RT_TypeSpec_Index &typeIndex,
        char *&szBuffer,
        size_t &iBuffer,
        CLR_UINT32 levels,
        const CLR_RT_TypeSpec_Index *contextTypeSpec = nullptr,
        const CLR_RT_MethodDef_Instance *contextMethodDef = nullptr);
    HRESULT BuildTypeName(
        const CLR_RT_TypeDef_Index &cls,
        char *&szBuffer,
        size_t &size,
        CLR_UINT32 flags,
        CLR_UINT32 levels);
    HRESULT BuildTypeName(const CLR_RT_TypeDef_Index &cls, char *&szBuffer, size_t &size);
    HRESULT BuildMethodName(
        const CLR_RT_MethodDef_Index &md,
        const CLR_RT_TypeSpec_Index *genericType,
        char *&szBuffer,
        size_t &size);
    HRESULT BuildMethodName(
        const CLR_RT_MethodDef_Instance &mdInst,
        const CLR_RT_TypeSpec_Index *genericType,
        char *&szBuffer,
        size_t &size);
    HRESULT BuildMethodName(
        const CLR_RT_MethodDef_Instance &mdInst,
        const CLR_RT_TypeSpec_Index *genericType,
        const CLR_RT_TypeSpec_Index *parentCtx,
        char *&szBuffer,
        size_t &size);
    HRESULT BuildFieldName(const CLR_RT_FieldDef_Index &fd, char *&szBuffer, size_t &size);
    HRESULT BuildMethodRefName(const CLR_RT_MethodRef_Index &method, char *&szBuffer, size_t &iBuffer);
    HRESULT BuildMethodRefName(
        const CLR_RT_MethodRef_Index &mri,
        const CLR_RT_TypeSpec_Index *callerGeneric, // may be nullptr if none
        char *&szBuffer,
        size_t &iBuffer);
    HRESULT BuildMethodSpecName(const CLR_RT_MethodSpec_Index &ms, char *&szBuffer, size_t &iBuffer);
    HRESULT BuildMethodSpecName(
        const CLR_RT_MethodSpec_Index &msi,
        const CLR_RT_TypeSpec_Index *callerGeneric, // may be nullptr if none
        char *&szBuffer,
        size_t &iBuffer);

    HRESULT QueueStringToBuffer(char *&szBuffer, size_t &size, const char *szText);

    bool FindVirtualMethodDef(
        const CLR_RT_TypeDef_Index &cls,
        const CLR_RT_MethodDef_Index &calleeMD,
        CLR_RT_MethodDef_Index &index,
        const CLR_RT_TypeSpec_Index *callSite = nullptr,
        bool *cacheable = nullptr,
        const CLR_RT_HeapBlock *receiver = nullptr);

    static bool MatchSignature(CLR_RT_SignatureParser &parserLeft, CLR_RT_SignatureParser &parserRight);
    static bool MatchSignatureDirect(
        CLR_RT_SignatureParser &parserLeft,
        CLR_RT_SignatureParser &parserRight,
        bool fIsInstanceOfOK);
    static bool MatchSignatureElement(
        CLR_RT_SignatureParser::Element &resLeft,
        CLR_RT_SignatureParser::Element &resRight,
        CLR_RT_SignatureParser &parserLeft,
        CLR_RT_SignatureParser &parserRight,
        bool fIsInstanceOfOK);

    static NanoCLRDataType MapElementTypeToDataType(CLR_UINT32 et);
    static CLR_UINT32 MapDataTypeToElementType(NanoCLRDataType dt);

#if defined(VIRTUAL_DEVICE)
    void Dump(const wchar_t *szFileName, bool fNoByteCode);
#endif

    static CLR_RT_GenericInstance *FindOrCreateGenericInstance(
        CLR_RT_TypeSpec_Instance &typeInstance,
        const CLR_RT_TypeSpec_Index *contextTypeSpec = nullptr,
        const CLR_RT_MethodDef_Instance *contextMethod = nullptr,
        HRESULT *result = nullptr,
        const CLR_RT_TypeDef_Index *mvarFallback = nullptr);

    static CLR_RT_GenericInstance *FindOrCreateGenericInstanceByNodes(
        const CLR_RT_GenericInstanceNode *nodes,
        int nodeCount,
        HRESULT *result = nullptr);

    static CLR_RT_GenericInstance *GetGenericInstance(const CLR_RT_TypeSpec_Index &index);

    static bool CloseMethodSpec(
        const CLR_RT_MethodDef_Instance &caller,
        CLR_RT_MethodSpec_Index &methodSpec,
        bool registerAlways = false);

    static bool GetArrayElementMethodSpec(const CLR_RT_HeapBlock_Array &array, CLR_RT_MethodSpec_Index &methodSpec);

    static CLR_UINT16 GetGenericOwnerSlot(const CLR_RT_TypeSpec_Index &typeSpec);
    static const CLR_RT_GenericInstance *GetMemberRecord(CLR_UINT16 slot, bool method);
    static bool PositionAtParameterArgument(
        const CLR_RT_SignatureParser::Element &element,
        const CLR_RT_TypeSpec_Index *owner,
        const CLR_RT_MethodSpec_Index *methodSpec,
        CLR_RT_SignatureParser &argument);
    static bool GetGenericOwnerRow(CLR_UINT16 slot, const CLR_RT_TypeDef_Index &declaring, CLR_RT_TypeSpec_Index &row);
    static CLR_RT_GenericInstance *FindOrCreateGenericBase(
        const CLR_RT_TypeDef_Instance &child,
        const CLR_RT_TypeSpec_Index *childContext);
    static bool IsSameGenericInstance(const CLR_RT_TypeSpec_Index &left, const CLR_RT_TypeSpec_Index &right);

    static bool IsSameTypeSpecIdentity(const CLR_RT_TypeSpec_Index &left, const CLR_RT_TypeSpec_Index &right);
    static bool GetTypeSpecIdentityHash(const CLR_RT_TypeSpec_Index &row, CLR_UINT32 &hash);
    static bool IsOpenInstance(const CLR_RT_TypeSpec_Index &row);
    static void SetGenericParamWord(
        CLR_RT_ReflectionDef_Index &word,
        CLR_UINT32 assembly,
        CLR_UINT32 row,
        CLR_UINT32 levels);
    static bool GetGenericParam(
        const CLR_RT_ReflectionDef_Index &word,
        CLR_RT_Assembly *&assembly,
        const CLR_RECORD_GENERICPARAM *&record);
    static HRESULT GetGenericParamOwner(
        const CLR_RT_ReflectionDef_Index &word,
        bool &isMethod,
        CLR_RT_TypeDef_Index &type,
        CLR_RT_MethodDef_Index &method);
    static HRESULT GetGenericParamConstraintWord(
        const CLR_RT_ReflectionDef_Index &param,
        int index,
        CLR_RT_ReflectionDef_Index &constraint);
    static HRESULT GetDefinitionArgumentWord(
        const CLR_RT_TypeDef_Instance &definition,
        int position,
        CLR_RT_ReflectionDef_Index &word);
    static HRESULT GetGenericArgumentWord(
        const CLR_RT_TypeSpec_Index &row,
        int argument,
        CLR_RT_ReflectionDef_Index &word);
    static HRESULT GetArgumentWord(
        const CLR_RT_GenericInstance &record,
        int argument,
        CLR_RT_ReflectionDef_Index &word);
    static HRESULT GetOpenGenericRecord(
        const CLR_RT_GenericInstanceNode *rowNodes,
        int rowCount,
        const CLR_RT_TypeSpec_Index &origin,
        const CLR_RT_TypeDef_Index &level,
        const CLR_RT_TypeSpec_Index *openContext,
        CLR_RT_TypeSpec_Index &row,
        const CLR_RT_MethodDef_Index *method = nullptr);
    static HRESULT GetOpenSignatureWord(
        const CLR_RT_SignatureParser &at,
        const CLR_RT_TypeSpec_Index *openOwner,
        const CLR_RT_TypeDef_Index &declaring,
        const CLR_RT_MethodDef_Index *method,
        CLR_RT_ReflectionDef_Index &word);
    static HRESULT GetOpenGenericRow(
        const CLR_RT_TypeSpec_Index &sourceRow,
        const CLR_RT_TypeDef_Index &level,
        const CLR_RT_TypeSpec_Index *openContext,
        CLR_RT_TypeSpec_Index &row);
    static HRESULT GetTypeBase(
        const CLR_RT_TypeDef_Instance &child,
        const CLR_RT_TypeSpec_Index *context,
        bool isDefinition,
        CLR_RT_TypeSpec_Index &row);
    static HRESULT GetInterfaceRow(
        const CLR_RT_TypeSpec_Index &entry,
        const CLR_RT_TypeDef_Index &level,
        const CLR_RT_TypeSpec_Index *context,
        bool isDefinition,
        CLR_RT_TypeSpec_Index &row);
    static bool IsSameTypeSpecWord(const CLR_RT_ReflectionDef_Index &left, const CLR_RT_ReflectionDef_Index &right);
    static bool IsSameTypeWord(const CLR_RT_ReflectionDef_Index &left, const CLR_RT_ReflectionDef_Index &right);
    static HRESULT GetBaseTypeWord(const CLR_RT_ReflectionDef_Index &reflex, CLR_RT_ReflectionDef_Index &word);
    static HRESULT CollectInterfaceWords(
        const CLR_RT_ReflectionDef_Index &reflex,
        CLR_RT_ReflectionDef_Index *words,
        int max,
        int &count);
    static HRESULT AppendInterfaceWords(
        const CLR_RT_ReflectionDef_Index &reflex,
        CLR_RT_ReflectionDef_Index *words,
        int max,
        int &count);
    static HRESULT IsAssignableFrom(
        const CLR_RT_ReflectionDef_Index &target,
        const CLR_RT_ReflectionDef_Index &source,
        bool &result);
    static int GetArrayInterfaceCount();
    static bool GetArrayInterfaceDefinition(int index, CLR_RT_TypeDef_Index &definition);
    static bool IsArrayGenericInterface(const CLR_RT_TypeDef_Instance &definition);
    static HRESULT GetArrayInterfaceRow(const CLR_RT_ReflectionDef_Index &array, int index, CLR_RT_TypeSpec_Index &row);

    static HRESULT GetClosedGenericBase(
        const CLR_RT_TypeDef_Instance &child,
        const CLR_RT_TypeSpec_Index *childContext,
        CLR_RT_TypeSpec_Index &row);
    static HRESULT GetClosedEnclosingType(
        const CLR_RT_TypeSpec_Index &nested,
        CLR_UINT32 enclosingArgCount,
        const CLR_RT_TypeDef_Index &enclosing,
        CLR_RT_TypeSpec_Index &row);

    static HRESULT CollectGenericTarget(
        const CLR_RT_SignatureParser &at,
        const CLR_RT_TypeSpec_Index *contextTypeSpec,
        const CLR_RT_MethodDef_Instance *contextMethod,
        CLR_RT_GenericTarget &target,
        bool allowLevels = false);

    static CLR_RT_GenericMatch MatchGenericArguments(const CLR_RT_HeapBlock &ref, const CLR_RT_GenericTarget &target);

    static int IntegralSize(CLR_UINT32 dataType);

    static HRESULT GetNullableInstance(
        CLR_RT_Assembly *assm,
        CLR_UINT32 tk,
        const CLR_RT_MethodDef_Instance *caller,
        const CLR_RT_GenericInstance *&nullable);

    // The closed instance of the element of an array TypeSpec, cleared when the element isn't a closed generic
    // instance.
    static HRESULT GetElementGenericInstance(
        CLR_RT_Assembly *assm,
        CLR_UINT32 tk,
        const CLR_RT_MethodDef_Instance *contextMethod,
        const CLR_RT_TypeSpec_Index *contextTypeSpec,
        CLR_RT_TypeSpec_Index &element);

    // A row that is a type parameter of an array of arguments (`T[]`, or `T` with an array argument): the innermost
    // TypeDef, the total levels and the closed element instance. Not handled leaves the TypeDef resolution to the
    // caller.
    static HRESULT ResolveArrayRow(
        CLR_RT_Assembly *assm,
        CLR_UINT32 tk,
        const CLR_RT_MethodDef_Instance *contextMethod,
        const CLR_RT_TypeSpec_Index *contextTypeSpec,
        bool &handled,
        CLR_RT_TypeDef_Index &innermost,
        int &levels,
        CLR_RT_TypeSpec_Index &element,
        bool claimWithoutLevels = false);

    // The same for a bare parameter: `start` carries its kind (VAR or MVAR), position and levels.
    static HRESULT ResolveParameterArgument(
        const CLR_RT_SignatureParser::Element &start,
        const CLR_RT_MethodDef_Instance *contextMethod,
        const CLR_RT_TypeSpec_Index *contextTypeSpec,
        bool &handled,
        CLR_RT_TypeDef_Index &innermost,
        int &levels,
        CLR_RT_TypeSpec_Index &element,
        bool claimWithoutLevels);

    // False only when the object is known to be of another instantiation than the element of the array.
    static bool ElementMatchesArraySpec(const CLR_RT_HeapBlock &object, const CLR_RT_TypeSpec_Index &element);

    // The element instance of an array is the requested one, or derives from it through generic base classes.
    static bool IsElementInstanceAssignable(
        const CLR_RT_TypeSpec_Index &actual,
        const CLR_RT_TypeSpec_Index &requested,
        int extraLevels = 0);

    static HRESULT AllocateGenericInstanceStatics(CLR_RT_GenericInstance &instance);

    void TruncateGenericInstances(CLR_UINT32 count);

    //--//

    PROHIBIT_COPY_CONSTRUCTORS(CLR_RT_TypeSystem);
};

extern CLR_RT_TypeSystem g_CLR_RT_TypeSystem;

//--//

struct CLR_RT_Assembly_Instance : public CLR_RT_Assembly_Index
{
    CLR_RT_Assembly *assembly;

    //--//

    bool InitializeFromIndex(const CLR_RT_Assembly_Index &index);
    void ClearInstance();
};

struct CLR_RT_TypeSpec_Instance : public CLR_RT_TypeSpec_Index
{
    CLR_RT_Assembly *assembly;
    const CLR_RECORD_TYPESPEC *target;

    CLR_RT_TypeDef_Index genericTypeDef;
    CLR_UINT32 levels;

    CLR_RT_TypeDef_Index cachedElementType;

    //--//

    bool InitializeFromIndex(const CLR_RT_TypeSpec_Index &index);
    void ClearInstance();

    bool ResolveToken(CLR_UINT32 tk, CLR_RT_Assembly *assm, const CLR_RT_MethodDef_Instance *caller = nullptr);
    bool IsClosedGenericType();

    bool GetGenericParam(CLR_INT32 parameterPosition, CLR_RT_SignatureParser::Element &element);
    bool PositionAtGenericParam(CLR_INT32 parameterPosition, CLR_RT_SignatureParser &parser);
};

//--//

struct CLR_RT_TypeDef_Instance : public CLR_RT_TypeDef_Index
{
    CLR_RT_Assembly *assembly;
    const CLR_RECORD_TYPEDEF *target;

#if defined(NANOCLR_INSTANCE_NAMES)
    const char *name;
#endif

    //--//

    bool InitializeFromReflection(const CLR_RT_ReflectionDef_Index &reflex, CLR_UINT32 *levels);
    bool InitializeFromIndex(const CLR_RT_TypeDef_Index &index);
    bool InitializeFromMethod(const CLR_RT_MethodDef_Instance &md);
    bool InitializeFromField(const CLR_RT_FieldDef_Instance &fd);
    bool InitializeFromMethod(const CLR_RT_MethodSpec_Instance &ms);

    void ClearInstance();

    bool ResolveToken(
        CLR_UINT32 tk,
        CLR_RT_Assembly *assm,
        const CLR_RT_MethodDef_Instance *caller = nullptr,
        const CLR_RT_TypeSpec_Index *contextTypeSpec = nullptr);
    bool ResolveNullableType(CLR_UINT32 tk, CLR_RT_Assembly *assm, const CLR_RT_MethodDef_Instance *caller = nullptr);

    //--//

    CLR_RT_TypeDef_CrossReference &CrossReference() const
    {
        return assembly->crossReferenceTypeDef[Type()];
    }

    bool SwitchToParent();
    bool GetExtendsTypeSpec(CLR_RT_TypeSpec_Index &typeSpec) const;
    bool HasFinalizer() const;

    bool IsATypeHandler();
};

//--//

struct CLR_RT_FieldDef_Instance : public CLR_RT_FieldDef_Index
{
    CLR_RT_Assembly *assembly;
    const CLR_RECORD_FIELDDEF *target;

    const CLR_RT_TypeSpec_Index *genericType;

#if defined(NANOCLR_INSTANCE_NAMES)
    const char *name;
#endif

    //--//

    bool InitializeFromIndex(const CLR_RT_FieldDef_Index &index);
    void ClearInstance();

    bool ResolveToken(CLR_UINT32 tk, CLR_RT_Assembly *assm, const CLR_RT_MethodDef_Instance *caller);

    //--//

    CLR_RT_FieldDef_CrossReference &CrossReference() const
    {
        return assembly->crossReferenceFieldDef[Field()];
    }
};

//--//

struct CLR_RT_MethodDef_Instance : public CLR_RT_MethodDef_Index
{
    CLR_RT_Assembly *assembly;
    const CLR_RECORD_METHODDEF *target;

    const CLR_RT_TypeSpec_Index *genericType;
    CLR_RT_MethodSpec_Index methodSpec;

    // Stable storage for the TypeSpec when set by InitializeFromIndex(md, typeSpec, caller).
    // Prevents genericType from pointing to a caller's stack-local parameter.
    CLR_RT_TypeSpec_Index m_typeSpecStorage;

    // For SZArrayHelper rebind: stores the array element TypeDef when dispatching from arrays
    CLR_RT_TypeDef_Index arrayElementType;

#if defined(NANOCLR_INSTANCE_NAMES)
    const char *name;
#endif

    //--//

    // After any plain by-value copy of a CLR_RT_MethodDef_Instance, call
    // Normalize(src) to re-anchor the self-referential genericType pointer.
    // InitializeFromIndex (typeSpec overload) sets genericType = &m_typeSpecStorage;
    // a plain copy leaves genericType pointing at the source's m_typeSpecStorage,
    // which dangles when the source goes out of scope.  Call Normalize(src)
    // immediately after every  dst = src  where src may have had
    // genericType == &src.m_typeSpecStorage.
    inline void Normalize(const CLR_RT_MethodDef_Instance &src)
    {
        if (src.genericType == &src.m_typeSpecStorage)
        {
            genericType = &m_typeSpecStorage;
        }
    }

    bool InitializeFromIndex(const CLR_RT_MethodDef_Index &index);
    bool InitializeFromIndex(
        const CLR_RT_MethodDef_Index &index,
        const CLR_RT_TypeSpec_Index &typeSpec,
        const CLR_RT_MethodDef_Instance *caller = nullptr);
    void ClearInstance();

    bool ResolveToken(
        CLR_UINT32 tk,
        CLR_RT_Assembly *assm,
        const CLR_RT_TypeSpec_Index *callerGeneric,
        const CLR_RT_MethodDef_Instance *caller = nullptr);

    bool GetDeclaringType(CLR_RT_TypeDef_Instance &declType) const;

    bool UsesArrayElementType(NanoCLRDataType parameterKind, CLR_INT32 position) const;

    //--//

    CLR_RT_MethodDef_CrossReference &CrossReference() const
    {
        return assembly->crossReferenceMethodDef[Method()];
    }
    CLR_UINT32 Hits() const
    {
        return 0;
    }

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    CLR_RT_MethodDef_DebuggingInfo &DebuggingInfo() const
    {
        return assembly->debuggingInfoMethodDef[Method()];
    }
#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
};

struct CLR_RT_MethodSpec_Instance : public CLR_RT_MethodSpec_Index
{
    CLR_RT_Assembly *assembly;
    const CLR_RECORD_METHODSPEC *target;

    //--//

    bool InitializeFromIndex(const CLR_RT_MethodSpec_Index &index);

    void ClearInstance();

    CLR_RT_MethodSpec_CrossReference &CrossReference() const
    {
        return assembly->crossReferenceMethodSpec[Method()];
    }

    CLR_EncodedMethodDefOrRef InstanceOfMethod;

    bool GetGenericArgument(CLR_INT32 argumentPosition, CLR_RT_SignatureParser::Element &element);
    bool PositionAtGenericArgument(CLR_INT32 argumentPosition, CLR_RT_SignatureParser &parser);
};

///////////////////////////////////////////////////////////////////////////////

struct CLR_RT_ProtectFromGC
{
    static const CLR_UINT32 c_Generic = 0x00000001;
    static const CLR_UINT32 c_HeapBlock = 0x00000002;
    static const CLR_UINT32 c_ResetKeepAlive = 0x00000004;

    typedef void (*Callback)(void *state);

    static CLR_RT_ProtectFromGC *s_first;

    CLR_RT_ProtectFromGC *m_next;
    void **m_data;
    Callback m_fpn;
    CLR_UINT32 m_flags;

    CLR_RT_ProtectFromGC(CLR_RT_HeapBlock &ref)
    {
        Initialize(ref);
    }
    CLR_RT_ProtectFromGC(void **data, Callback fpn)
    {
        Initialize(data, fpn);
    }
    ~CLR_RT_ProtectFromGC()
    {
        Cleanup();
    }

    static void InvokeAll();

  private:
    void Initialize(CLR_RT_HeapBlock &ref);
    void Initialize(void **data, Callback fpn);
    void Cleanup();

    // Cold recovery path for Cleanup(), kept out of line so that it isn't inlined into every
    // destruction site.
    NANOCLR_NOINLINE void UnlinkOutOfOrder();

    void Invoke();
};

////////////////////////////////////////////////////////////////////////////////////////////////////

struct CLR_RT_AttributeEnumerator
{
    CLR_RT_Assembly *m_assm;
    const CLR_RECORD_ATTRIBUTE *m_ptr;
    int m_num;
    CLR_RECORD_ATTRIBUTE m_data;

    CLR_RT_MethodDef_Index m_match;
    CLR_PMETADATA m_blob;

    void Initialize(const CLR_RT_TypeDef_Instance &inst);
    void Initialize(const CLR_RT_FieldDef_Instance &inst);
    void Initialize(const CLR_RT_MethodDef_Instance &inst);

    bool Advance();

    bool MatchNext(const CLR_RT_TypeDef_Instance *instTD, const CLR_RT_MethodDef_Instance *instMD);

    void GetCurrent(CLR_RT_TypeDef_Instance *instTD);

  private:
    void Initialize(CLR_RT_Assembly *assm);
};

// Developer note: Value::m_valueGC holds a live entry in the CLR_RT_ProtectFromGC chain for this object whole lifetime.
// Never memset/memcpy an instance (NANOCLR_CLEAR included) and never give one a lifetime that doesn't nest with the
// enclosing scope.
struct CLR_RT_AttributeParser
{
    struct Value
    {
        static const int c_ConstructorArgument = 1;
        static const int c_NamedField = 2;
        static const int c_NamedProperty = 3;
        static const int c_DefaultConstructor = 4;

        int m_mode{};
        // Declaration order below is load-bearing: CLR_RT_ProtectFromGC's constructor reads
        // m_value.IsForcedAlive(), so m_value has to be declared -- and zeroed -- before m_valueGC.
        CLR_RT_HeapBlock m_value{};
        CLR_RT_ProtectFromGC m_valueGC{m_value};

        int m_pos{};
        const char *m_name{};

        //--//

        // Required, not decorative: declaring the deleted copy constructor below suppresses the
        // implicit default constructor. It also has to stay defaulted *here*, in the class body --
        // an out of line "= default" would make it user provided, which drops the zero
        // initialization that m_valueGC's constructor depends on.
        Value() = default;

        // Prevent copying because shallow copies of CLR_RT_ProtectFromGC
        // can corrupt the GC protection list during destruction.

        // Delete copy constructor
        Value(const Value &) = delete;
        // Delete copy-assignment operator
        Value &operator=(const Value &) = delete;

        // Stack only: the CLR_RT_ProtectFromGC entry is released by popping the chain, not by
        // searching it, so this object's lifetime has to nest with the enclosing scope.
        static void *operator new(size_t) = delete;
        static void *operator new[](size_t) = delete;
    };

    //--//

    CLR_RT_Assembly *m_assm;
    CLR_PMETADATA m_blob;

    CLR_RT_MethodDef_Instance m_md;
    CLR_RT_MethodDef_Index m_mdIndex;
    CLR_RT_TypeDef_Instance m_td;
    CLR_RT_SignatureParser m_parser;
    CLR_RT_SignatureParser::Element m_res;

    int m_currentPos;
    int m_fixed_Count;
    int m_named_Count;
    Value m_lastValue;
    bool m_constructorParsed;

    //--//

    HRESULT Initialize(const CLR_RT_AttributeEnumerator &en);

    HRESULT Next(Value *&res);

    HRESULT ReadNumericValue(
        CLR_RT_HeapBlock *&value,
        const NanoCLRDataType dt,
        const CLR_RT_TypeDef_Index *m_cls,
        const CLR_UINT32 size);
    HRESULT ReadArrayValue(CLR_RT_HeapBlock *&value);
    HRESULT ReadEnumValue(CLR_RT_HeapBlock *&value);
    HRESULT ReadString(CLR_RT_HeapBlock *&value);

    // Stack only, for the same reason as CLR_RT_AttributeParser::Value above: this owns the
    // registration through m_lastValue.
    static void *operator new(size_t) = delete;
    static void *operator new[](size_t) = delete;

  private:
    const char *GetString();
};

////////////////////////////////////////////////////////////////////////////////

struct CLR_RT_TypeDescriptor
{
    CLR_UINT32 m_flags;
    CLR_RT_TypeDef_Instance m_handlerCls;
    CLR_RT_TypeSpec_Instance m_handlerGenericType;

    CLR_RT_ReflectionDef_Index m_reflex;

    NanoCLRDataType GetDataType() const
    {
        if (m_handlerCls.data != 0)
        {
            return (NanoCLRDataType)m_handlerCls.target->dataType;
        }
        else
        {
            return DATATYPE_GENERICINST;
        }
    }

    //--//

    void TypeDescriptor_Initialize();

    HRESULT InitializeFromDataType(NanoCLRDataType dt);
    HRESULT InitializeFromReflection(const CLR_RT_ReflectionDef_Index &reflex);
    HRESULT InitializeFromTypeSpec(
        const CLR_RT_TypeSpec_Index &sig,
        const CLR_RT_TypeSpec_Index *contextTypeSpec = nullptr);
    HRESULT InitializeFromType(const CLR_RT_TypeDef_Index &cls);
    HRESULT InitializeFromTypeDef(const CLR_RT_TypeDef_Index &cls);
    HRESULT InitializeFromGenericType(const CLR_RT_TypeSpec_Index &genericType);
    HRESULT InitializeFromFieldDefinition(
        const CLR_RT_FieldDef_Instance &fd,
        const CLR_RT_TypeSpec_Index *ownerTypeSpec = nullptr,
        CLR_RT_TypeSpec_Index *elementSpec = nullptr,
        const CLR_RT_TypeDef_Index *declaringType = nullptr);
    HRESULT InitializeFromClosedSignature(
        CLR_RT_SignatureParser &parser,
        const CLR_RT_TypeSpec_Index *ownerTypeSpec,
        CLR_RT_TypeSpec_Index *elementSpec = nullptr,
        const CLR_RT_TypeDef_Index *declaringType = nullptr,
        const CLR_RT_MethodDef_Index *declaringMethod = nullptr,
        const CLR_RT_MethodDef_Instance *context = nullptr);
    CLR_RT_ReflectionDef_Index GetTypeReflection(const CLR_RT_TypeSpec_Index &elementSpec) const;
    HRESULT InitializeFromSignatureParser(
        CLR_RT_SignatureParser &parser,
        const CLR_RT_TypeSpec_Index *contextTypeSpec = nullptr);
    HRESULT InitializeFromSignatureToken(
        CLR_RT_Assembly *assm,
        CLR_UINT32 token,
        const CLR_RT_MethodDef_Instance *caller);
    HRESULT InitializeFromObject(const CLR_RT_HeapBlock &ref);

    void ConvertToArray();
    bool ShouldEmitHash();

    bool GetElementType(CLR_RT_TypeDescriptor &sub);

    static HRESULT ExtractTypeIndexFromObject(const CLR_RT_HeapBlock &ref, CLR_RT_TypeDef_Index &res);
    static HRESULT ExtractObjectAndDataType(CLR_RT_HeapBlock *&ref, NanoCLRDataType &dt);
};

#include "nanoCLR_Runtime__Serialization.h"

////////////////////////////////////////////////////////////////////////////////////////////////////

#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif

struct CLR_RT_HeapCluster : public CLR_RT_HeapBlock_Node // EVENT HEAP - NO RELOCATION -
{
    CLR_RT_DblLinkedList m_freeList; // list of CLR_RT_HeapBlock_Node
    CLR_RT_HeapBlock_Node *m_payloadStart;
    CLR_RT_HeapBlock_Node *m_payloadEnd;

    //--//

    void HeapCluster_Initialize(CLR_UINT32 size, CLR_UINT32 blockSize); // Memory is not erased by the caller.

    CLR_RT_HeapBlock *ExtractBlocks(CLR_UINT32 dataType, CLR_UINT32 flags, CLR_UINT32 length);

    void RecoverFromGC();

    CLR_RT_HeapBlock_Node *InsertInOrder(CLR_RT_HeapBlock_Node *node, CLR_UINT32 size);

    //--//

#undef DECL_POSTFIX
#if NANOCLR_VALIDATE_HEAP >= NANOCLR_VALIDATE_HEAP_1_HeapBlocksAndUnlink
#define DECL_POSTFIX
#else
#define DECL_POSTFIX                                                                                                   \
    {                                                                                                                  \
    }
#endif
    void ValidateBlock(CLR_RT_HeapBlock *ptr) DECL_POSTFIX;

    //--//

    PROHIBIT_ALL_CONSTRUCTORS(CLR_RT_HeapCluster);
};

#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif

//--//

// maximum number of local allocations per stack frame
#define MAX_LOCALALLOC_COUNT 4

#ifndef NANOCLR_NO_IL_INLINE
struct CLR_RT_InlineFrame
{
    CLR_RT_HeapBlock *m_locals;
    CLR_RT_HeapBlock *m_args;
    CLR_RT_HeapBlock *m_evalStack;
    CLR_RT_HeapBlock *m_evalPos;
    CLR_RT_MethodDef_Instance m_call;
    CLR_PMETADATA m_IP;
    CLR_PMETADATA m_IPStart;
    CLR_UINT8 m_localAllocCount;
    uintptr_t m_localAllocs[MAX_LOCALALLOC_COUNT];
    CLR_RT_TypeSpec_Index m_genericTypeSpecStorage;
};

struct CLR_RT_InlineBuffer
{
    union {
        CLR_RT_InlineBuffer *m_pNext;

        CLR_RT_InlineFrame m_frame;
    };
};
#endif

#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif

struct CLR_RT_StackFrame : public CLR_RT_HeapBlock_Node // EVENT HEAP - NO RELOCATION -
{
    // We need to have more slots in the stack to process a 'newobj' opcode.
    static const int c_OverheadForNewObjOrInteropMethod = 2;
    static const int c_MinimumStack = 10;

    // max mumber of local allocations per stack frame
    static const int c_Max_Localloc_Count = MAX_LOCALALLOC_COUNT;

    static const CLR_UINT32 c_MethodKind_Native = 0x00000000;
    static const CLR_UINT32 c_MethodKind_Interpreted = 0x00000001;
    static const CLR_UINT32 c_UNUSED_00000002 = 0x00000002; // c_MethodKind_Jitted
    static const CLR_UINT32 c_MethodKind_Mask = 0x00000003;

    static const CLR_UINT32 c_NativeProfiled = 0x00000004;
    static const CLR_UINT32 c_MethodKind_Inlined = 0x00000008;

    static const CLR_UINT32 c_ExecutingConstructor = 0x00000010;
    static const CLR_UINT32 c_CompactAndRestartOnOutOfMemory = 0x00000020;
    static const CLR_UINT32 c_CallOnPop = 0x00000040;
    static const CLR_UINT32 c_CalledOnPop = 0x00000080;

    static const CLR_UINT32 c_NeedToSynchronize = 0x00000100;
    static const CLR_UINT32 c_PendingSynchronize = 0x00000200;
    static const CLR_UINT32 c_Synchronized = 0x00000400;
    static const CLR_UINT32 c_UNUSED_00000800 = 0x00000800;

    static const CLR_UINT32 c_NeedToSynchronizeGlobally = 0x00001000;
    static const CLR_UINT32 c_PendingSynchronizeGlobally = 0x00002000;
    static const CLR_UINT32 c_SynchronizedGlobally = 0x00004000;
    static const CLR_UINT32 c_UNUSED_00008000 = 0x00008000;

    static const CLR_UINT32 c_ExecutingIL = 0x00010000;
    static const CLR_UINT32 c_CallerIsCompatibleForCall = 0x00020000;
    static const CLR_UINT32 c_CallerIsCompatibleForRet = 0x00040000;
    static const CLR_UINT32 c_PseudoStackFrameForFilter = 0x00080000;

    static const CLR_UINT32 c_InlineMethodHasReturnValue = 0x00100000;
    static const CLR_UINT32 c_UNUSED_00200000 = 0x00200000;
    static const CLR_UINT32 c_UNUSED_00400000 = 0x00400000;
    static const CLR_UINT32 c_UNUSED_00800000 = 0x00800000;

    static const CLR_UINT32 c_UNUSED_01000000 = 0x01000000;
    static const CLR_UINT32 c_UNUSED_02000000 = 0x02000000;

    static const CLR_UINT32 c_AppDomainMethodInvoke = 0x04000000;
    static const CLR_UINT32 c_AppDomainInjectException = 0x08000000;
    static const CLR_UINT32 c_AppDomainTransition = 0x10000000;
    static const CLR_UINT32 c_InvalidIP = 0x20000000;
    static const CLR_UINT32 c_UNUSED_40000000 = 0x40000000;
    static const CLR_UINT32 c_HasBreakpoint = 0x80000000;

    static const CLR_UINT32 c_ProcessSynchronize =
        c_NeedToSynchronize | c_PendingSynchronize | c_NeedToSynchronizeGlobally | c_PendingSynchronizeGlobally;

    //--//

    ///////////////////////////////////////////////////////////////////////////////////////////
    //
    // These fields have to be aligned
    //
    CLR_RT_Thread *m_owningThread; // EVENT HEAP - NO RELOCATION -
    CLR_RT_HeapBlock *m_evalStack; // EVENT HEAP - NO RELOCATION -
    CLR_RT_HeapBlock *m_arguments; // EVENT HEAP - NO RELOCATION -
    CLR_RT_HeapBlock *m_locals;    // EVENT HEAP - NO RELOCATION -
    CLR_PMETADATA m_IP;            // ANY   HEAP - DO RELOCATION -
    //
    ///////////////////////////////////////////////////////////////////////////////////////////

    CLR_RT_SubThread *m_owningSubThread; // EVENT HEAP - NO RELOCATION -
    CLR_UINT32 m_flags;

    CLR_RT_MethodDef_Instance m_call;

    // Stable storage for generic type context (not GC-relocated)
    // Used when m_call.genericType needs to point to a value that would otherwise
    // be inside a GC-managed object (e.g., delegate's m_genericTypeSpec)
    CLR_RT_TypeSpec_Index m_genericTypeSpecStorage;

    CLR_RT_MethodHandler m_nativeMethod;
    CLR_PMETADATA m_IPstart; // ANY   HEAP - DO RELOCATION -

    CLR_RT_HeapBlock *m_evalStackPos; // EVENT HEAP - NO RELOCATION -
    CLR_RT_HeapBlock *m_evalStackEnd; // EVENT HEAP - NO RELOCATION -

    union {
        CLR_UINT32 m_customState;
        void *m_customPointer;
    };

#ifndef NANOCLR_NO_IL_INLINE
    CLR_RT_InlineBuffer *m_inlineFrame;
#endif

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    CLR_UINT32 m_depth;
#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

#if defined(NANOCLR_PROFILE_NEW_CALLS)
    CLR_PROF_CounterCallChain m_callchain;
#endif

#if defined(NANOCLR_APPDOMAINS)
    CLR_RT_AppDomain *m_appDomain;
#endif

#if defined(ENABLE_NATIVE_PROFILER)
    bool m_fNativeProfiled;
#endif

    CLR_UINT8 m_localAllocCount;
    uintptr_t m_localAllocs[c_Max_Localloc_Count];

    CLR_RT_HeapBlock m_extension[1];

    ////////////////////////////////////////

    static HRESULT Push(CLR_RT_Thread *th, const CLR_RT_MethodDef_Instance &callInst, CLR_INT32 extraBlocks);

    void Pop();

#ifndef NANOCLR_NO_IL_INLINE
    bool PushInline(
        CLR_PMETADATA &ip,
        CLR_RT_Assembly *&assm,
        CLR_RT_HeapBlock *&evalPos,
        CLR_RT_MethodDef_Instance &calleeInst,
        CLR_RT_HeapBlock *pThis);
    void PopInline();

    void RestoreFromInlineStack();
    void RestoreStack(CLR_RT_InlineFrame &frame);
    void SaveStack(CLR_RT_InlineFrame &frame);
#endif

#if defined(NANOCLR_APPDOMAINS)
    static HRESULT PushAppDomainTransition(
        CLR_RT_Thread *th,
        const CLR_RT_MethodDef_Instance &callInst,
        CLR_RT_HeapBlock *pThis,
        CLR_RT_HeapBlock *pArgs);
    HRESULT PopAppDomainTransition();
#endif

    HRESULT FixCall();
    HRESULT MakeCall(CLR_RT_MethodDef_Instance md, CLR_RT_HeapBlock *blkThis, CLR_RT_HeapBlock *blkArgs, int nArgs);

    HRESULT HandleSynchronized(bool fAcquire, bool fGlobal);

    void SetResult(CLR_INT32 val, NanoCLRDataType dataType);
    void SetResult_I1(CLR_UINT8 val);
    void SetResult_I2(CLR_INT16 val);
    void SetResult_I4(CLR_INT32 val);
    void SetResult_I8(const CLR_INT64 &val);
    void SetResult_U1(CLR_INT8 val);
    void SetResult_U2(CLR_UINT16 val);
    void SetResult_U4(CLR_UINT32 val);
    void SetResult_U8(const CLR_UINT64 &val);

#if !defined(NANOCLR_EMULATED_FLOATINGPOINT)
    void SetResult_R4(float val);
    void SetResult_R8(double val);
#else
    void SetResult_R4(CLR_INT32 val);
    void SetResult_R8(CLR_INT64 val);
#endif

    void SetResult_Boolean(bool val);
    void SetResult_Object(CLR_RT_HeapBlock *val);
    HRESULT SetResult_String(const char *val);

    HRESULT SetupTimeoutFromTicks(CLR_RT_HeapBlock &input, CLR_INT64 *&output);
    HRESULT SetupTimeoutFromTimeSpan(CLR_RT_HeapBlock &inputTimeSpan, CLR_INT64 *&output);

    void ConvertResultToBoolean();
    void NegateResult();

    HRESULT NotImplementedStub();

    void Relocate();

    ////////////////////////////////////////

    CLR_RT_HeapBlock &ThisRef() const
    {
        return m_arguments[0];
    }
    CLR_RT_HeapBlock *This() const
    {
        return ThisRef().Dereference();
    }

    CLR_RT_HeapBlock &Arg0() const
    {
        return m_arguments[0];
    }
    CLR_RT_HeapBlock &Arg1() const
    {
        return m_arguments[1];
    }
    CLR_RT_HeapBlock &Arg2() const
    {
        return m_arguments[2];
    }
    CLR_RT_HeapBlock &Arg3() const
    {
        return m_arguments[3];
    }
    CLR_RT_HeapBlock &Arg4() const
    {
        return m_arguments[4];
    }
    CLR_RT_HeapBlock &Arg5() const
    {
        return m_arguments[5];
    }
    CLR_RT_HeapBlock &Arg6() const
    {
        return m_arguments[6];
    }
    CLR_RT_HeapBlock &Arg7() const
    {
        return m_arguments[7];
    }

    CLR_RT_HeapBlock &ArgN(CLR_INT32 n) const
    {
        return m_arguments[n];
    }

    CLR_RT_HeapBlock &TopValue()
    {
        return m_evalStackPos[-1];
    }
    CLR_RT_HeapBlock &PushValue()
    {
        _ASSERTE(m_evalStackPos < m_evalStackEnd);
        return *m_evalStackPos++;
    }
    CLR_RT_HeapBlock &PopValue()
    {
        _ASSERTE(m_evalStackPos > m_evalStack);
        return *--m_evalStackPos;
    }
    void ResetStack()
    {
        m_evalStackPos = m_evalStack;
    }
    int TopValuePosition()
    {
        return (int)(m_evalStackPos - m_evalStack);
    }

    CLR_RT_MethodDef_Instance &MethodCall()
    {
        return m_call;
    }

    CLR_RT_HeapBlock &PushValueAndClear()
    {
        CLR_RT_HeapBlock &val = PushValue();

        val.SetObjectReference(nullptr);

        return val;
    }

    CLR_RT_HeapBlock &PushValueAndAssign(const CLR_RT_HeapBlock &value)
    {
        CLR_RT_HeapBlock &top = PushValue();

        top.Assign(value);

        return top;
    }

    inline void PushValueI4(CLR_INT32 val)
    {
        SetResult_I4(val);
    }

    inline void PushValueU4(CLR_UINT32 val)
    {
        SetResult_U4(val);
    }

    //--//

    CLR_RT_StackFrame *Caller()
    {
        return (CLR_RT_StackFrame *)Prev();
    }
    CLR_RT_StackFrame *Callee()
    {
        return (CLR_RT_StackFrame *)Next();
    }

    PROHIBIT_ALL_CONSTRUCTORS(CLR_RT_StackFrame);
};

#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif

//
// This CT_ASSERT macro generates a compiler error in case these fields get out of alignment.
//
// The use of offsetof below throwns an "invalid offset warning" because CLR_RT_StackFrame is not POD type
// C+17 is the first standard that allow this, so until we are using it we have to disable it to keep GCC happy

#if defined(_MSC_VER)

CT_ASSERT(
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_owningThread) + sizeof(CLR_RT_Thread *) ==
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_evalStack))
CT_ASSERT(
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_evalStack) + sizeof(CLR_RT_HeapBlock *) ==
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_arguments))
CT_ASSERT(
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_arguments) + sizeof(CLR_RT_HeapBlock *) ==
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_locals))
CT_ASSERT(
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_locals) + sizeof(CLR_RT_HeapBlock *) ==
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_IP))

#elif defined(__clang__) && defined(__APPLE__)

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"

CT_ASSERT(
    offsetof(CLR_RT_StackFrame, m_owningThread) + sizeof(CLR_RT_Thread *) == offsetof(CLR_RT_StackFrame, m_evalStack))
CT_ASSERT(
    offsetof(CLR_RT_StackFrame, m_evalStack) + sizeof(CLR_RT_HeapBlock *) == offsetof(CLR_RT_StackFrame, m_arguments))
CT_ASSERT(
    offsetof(CLR_RT_StackFrame, m_arguments) + sizeof(CLR_RT_HeapBlock *) == offsetof(CLR_RT_StackFrame, m_locals))
CT_ASSERT(offsetof(CLR_RT_StackFrame, m_locals) + sizeof(CLR_RT_HeapBlock *) == offsetof(CLR_RT_StackFrame, m_IP))

#pragma clang diagnostic pop

#else

#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
#endif

CT_ASSERT(
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_owningThread) + sizeof(CLR_RT_Thread *) ==
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_evalStack))
CT_ASSERT(
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_evalStack) + sizeof(CLR_RT_HeapBlock *) ==
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_arguments))
CT_ASSERT(
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_arguments) + sizeof(CLR_RT_HeapBlock *) ==
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_locals))
CT_ASSERT(
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_locals) + sizeof(CLR_RT_HeapBlock *) ==
    offsetof(CLR_RT_StackFrame, CLR_RT_StackFrame::m_IP))

#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif

#endif // _MSC_VER

////////////////////////////////////////

#if defined(NANOCLR_TRACE_EARLYCOLLECTION)

struct CLR_RT_AssertEarlyCollection
{
    static CLR_RT_AssertEarlyCollection *s_first;

    CLR_RT_AssertEarlyCollection *m_next;
    CLR_RT_HeapBlock *m_ptr;

    CLR_RT_AssertEarlyCollection(CLR_RT_HeapBlock *ptr);
    ~CLR_RT_AssertEarlyCollection();

    void Cancel();

    static void CheckAll(CLR_RT_HeapBlock *ptr);
};

#define NANOCLR_FAULT_ON_EARLY_COLLECTION(ptr) CLR_RT_AssertEarlyCollection aec##ptr(ptr)
#define NANOCLR_CANCEL_EARLY_COLLECTION(ptr)   aec##ptr.Cancel()
#define NANOCLR_CHECK_EARLY_COLLECTION(ptr)    CLR_RT_AssertEarlyCollection::CheckAll(ptr)

#else

#define NANOCLR_FAULT_ON_EARLY_COLLECTION(ptr)
#define NANOCLR_CANCEL_EARLY_COLLECTION(ptr)
#define NANOCLR_CHECK_EARLY_COLLECTION(ptr)

#endif

////////////////////////////////////////

#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#endif

struct CLR_RT_GarbageCollector
{
    typedef bool (*MarkSingleFtn)(CLR_RT_HeapBlock **ptr);
    typedef bool (*MarkMultipleFtn)(CLR_RT_HeapBlock *lstExt, CLR_UINT32 numExt);
    typedef bool (*RelocateFtn)(void **ref);

    struct MarkStackElement
    {
        CLR_RT_HeapBlock *ptr;
        CLR_UINT32 num;
#if defined(NANOCLR_VALIDATE_APPDOMAIN_ISOLATION)
        CLR_RT_AppDomain *appDomain;
#endif
    };

    struct MarkStack : CLR_RT_HeapBlock_Node
    {
        MarkStackElement *m_last;
        MarkStackElement *m_top;

        void Initialize(MarkStackElement *ptr, size_t num);
    };

    struct RelocationRegion
    {
        CLR_UINT8 *m_start;
        CLR_UINT8 *m_end;
        CLR_UINT8 *m_destination;
        ptrdiff_t m_offset;
    };

    //--//

    static const int c_minimumSpaceForGC = 128;
    static const int c_minimumSpaceForCompact = 128;
    static const CLR_UINT32 c_pressureThreshold = 10;

    static const CLR_UINT32 c_StartGraphEvent = 0x00000001;
    static const CLR_UINT32 c_StopGraphEvent = 0x00000002;
    static const CLR_UINT32 c_DumpGraphHeapEvent = 0x00000004;
    static const CLR_UINT32 c_DumpPerfCountersEvent = 0x00000008;

    CLR_UINT32 c_memoryThreshold;
    CLR_UINT32 c_memoryThreshold2;

    CLR_UINT32 m_numberOfGarbageCollections;
    CLR_UINT32 m_numberOfCompactions;

    // list of CLR_RT_HeapBlock_Delegate_List
    CLR_RT_DblLinkedList m_weakDelegates_Reachable;

    CLR_UINT32 m_totalBytes;
    CLR_UINT32 m_freeBytes;
    CLR_UINT32 m_pressureCounter;

    CLR_RT_DblLinkedList *m_markStackList;
    MarkStack *m_markStack;

    RelocationRegion *m_relocBlocks;
    size_t m_relocTotal;
    size_t m_relocCount;
    CLR_UINT8 *m_relocMinimum;
    CLR_UINT8 *m_relocMaximum;
#if NANOCLR_VALIDATE_HEAP > NANOCLR_VALIDATE_HEAP_0_None
    RelocateFtn m_relocWorker;
#endif

    MarkSingleFtn m_funcSingleBlock;
    MarkMultipleFtn m_funcMultipleBlocks;

    bool m_fOutOfStackSpaceForGC;

#if defined(VIRTUAL_DEVICE)
    CLR_UINT32 m_events;
#endif

    //--//

    CLR_UINT32 ExecuteGarbageCollection();
    CLR_UINT32 ExecuteCompaction();

    void Mark();
    void MarkWeak();
    void Sweep();
    void CheckMemoryPressure();

#if defined(NANOCLR_APPDOMAINS)
    void AppDomain_Mark();
#endif

    void Assembly_Mark();

    void Thread_Mark(CLR_RT_DblLinkedList &threads);
    void Thread_Mark(CLR_RT_Thread *thread);

    void Heap_Compact();
    CLR_UINT32 Heap_ComputeAliveVsDeadRatio();

    void RecoverEventsFromGC();

    void Heap_Relocate_Prepare(RelocationRegion *blocks, size_t total);
    void Heap_Relocate_AddBlock(CLR_UINT8 *dst, CLR_UINT8 *src, CLR_UINT32 length);
    void Heap_Relocate();

    //--//

    static void Heap_Relocate(CLR_RT_HeapBlock *lst, CLR_UINT32 len);
    static void Heap_Relocate(void **ref);

    //--//

    static void RelocateGenericStaticField(CLR_RT_GenericInstance *field)
    {
        if (field->m_fields)
        {
            // The slots sit inside an unmovable blob the heap walk steps over, so they are relocated
            // here and nowhere else. See CLAUDE.md "Static fields on generic types".
            CLR_RT_GarbageCollector::Heap_Relocate(field->m_fields, field->m_count);
        }
    }

    //--//

#if NANOCLR_VALIDATE_HEAP >= NANOCLR_VALIDATE_HEAP_3_Compaction

    static bool Relocation_JustCheck(void **ref);

    void ValidatePointers()
    {
#if defined(NANOCLR_TRACE_MEMORY_STATS)
        if (s_CLR_RT_fTrace_MemoryStats >= c_CLR_RT_Trace_Verbose)
        {
            CLR_Debug::Printf("\r\nGC: ValidatePointers\r\n");
        }
#endif
        Heap_Relocate_Pass(Relocation_JustCheck);
    }

    static void ValidateCluster(CLR_RT_HeapCluster *hc);
    static void ValidateHeap(CLR_RT_DblLinkedList &lst);
    static void ValidateBlockNotInFreeList(CLR_RT_DblLinkedList &lst, CLR_RT_HeapBlock_Node *dst);
    static bool IsBlockInFreeList(CLR_RT_DblLinkedList &lst, CLR_RT_HeapBlock_Node *dst, bool fExact);
    static bool IsBlockInHeap(CLR_RT_DblLinkedList &lst, CLR_RT_HeapBlock_Node *dst);

#else

    void ValidatePointers()
    {
    }

    static void ValidateCluster(CLR_RT_HeapCluster *hc)
    {
    }
    static void ValidateHeap(CLR_RT_DblLinkedList &lst)
    {
    }
    static void ValidateBlockNotInFreeList(CLR_RT_DblLinkedList &lst, CLR_RT_HeapBlock_Node *dst)
    {
    }

#endif

#if NANOCLR_VALIDATE_HEAP >= NANOCLR_VALIDATE_HEAP_4_CompactionPlus

    struct RelocationRecord
    {
        void **oldRef;
        CLR_UINT32 *oldPtr;

        void **newRef;
        CLR_UINT32 *newPtr;

        CLR_UINT32 data;
    };

    typedef std::list<RelocationRecord *> Rel_List;
    typedef Rel_List::iterator Rel_List_Iter;

    typedef std::map<void **, RelocationRecord *> Rel_Map;
    typedef Rel_Map::iterator Rel_Map_Iter;

    static Rel_List s_lstRecords;
    static Rel_Map s_mapOldToRecord;
    static Rel_Map s_mapNewToRecord;

    void Relocation_UpdatePointer(void **ref);

    static bool TestPointers_PopulateOld_Worker(void **ref);
    static bool TestPointers_PopulateNew_Worker(void **ref);

    void TestPointers_PopulateOld();
    void TestPointers_Remap();
    void TestPointers_PopulateNew();

#else

    void TestPointers_PopulateOld()
    {
    }
    void TestPointers_Remap()
    {
    }
    void TestPointers_PopulateNew()
    {
    }

#endif

    //--//

#if defined(NANOCLR_GC_VERBOSE)

    void GC_Stats(int &resNumberObjects, int &resSizeObjects, int &resNumberEvents, int &resSizeEvents);

    void DumpThreads();

#else

    void GC_Stats(int &resNumberObjects, int &resSizeObjects, int &resNumberEvents, int &resSizeEvents)
    {
        resNumberObjects = 0;
        resSizeObjects = 0;
        resNumberEvents = 0;
        resSizeEvents = 0;
    }

    void DumpThreads()
    {
    }

#endif

    //--//

    bool CheckSingleBlock(CLR_RT_HeapBlock **ptr)
    {
        return m_funcSingleBlock((CLR_RT_HeapBlock **)ptr);
    }
    bool CheckSingleBlock(CLR_RT_HeapBlock_Array **ptr)
    {
        return m_funcSingleBlock((CLR_RT_HeapBlock **)ptr);
    }
    bool CheckSingleBlock(CLR_RT_HeapBlock_Delegate **ptr)
    {
        return m_funcSingleBlock((CLR_RT_HeapBlock **)ptr);
    }

    bool CheckSingleBlock_Force(CLR_RT_HeapBlock *ptr)
    {
        return ptr ? m_funcMultipleBlocks(ptr, 1) : true;
    }
    bool CheckMultipleBlocks(CLR_RT_HeapBlock *lst, CLR_UINT32 num)
    {
        return lst ? m_funcMultipleBlocks(lst, num) : true;
    }

    //--//

    static bool ComputeReachabilityGraphForSingleBlock(CLR_RT_HeapBlock **ptr);
    static bool ComputeReachabilityGraphForMultipleBlocks(CLR_RT_HeapBlock *lst, CLR_UINT32 num);

    //--//

    PROHIBIT_COPY_CONSTRUCTORS(CLR_RT_GarbageCollector);

    //--//

  private:
    void Heap_Relocate_Pass(RelocateFtn ftn);

    void MarkSlow();
};

#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif

extern CLR_RT_GarbageCollector g_CLR_RT_GarbageCollector;

//--//

struct CLR_RT_SubThread : public CLR_RT_HeapBlock_Node // EVENT HEAP - NO RELOCATION -
{
    static const int MODE_IncludeSelf = 0x00000001;
    static const int MODE_CheckLocks = 0x00000002;

    static const int STATUS_Triggered = 0x00000001;

    CLR_RT_Thread *m_owningThread; // EVENT HEAP - NO RELOCATION -
    CLR_RT_StackFrame *m_owningStackFrame;
    CLR_UINT32 m_lockRequestsCount;

    int m_priority;
    CLR_INT64 m_timeConstraint;
    CLR_UINT32 m_status;

    //--//

    static HRESULT CreateInstance(CLR_RT_Thread *th, CLR_RT_StackFrame *stack, int priority, CLR_RT_SubThread *&sth);
    static void DestroyInstance(CLR_RT_Thread *th, CLR_RT_SubThread *sthBase, int flags);

    bool ChangeLockRequestCount(int diff);

    //--//

    PROHIBIT_ALL_CONSTRUCTORS(CLR_RT_SubThread);
};

//--//

struct CLR_RT_ExceptionHandler
{
    union {
        CLR_UINT32 m_typeToken; // catch type, in the assembly of the method
        CLR_PMETADATA m_userFilterStart;
    };
    CLR_PMETADATA m_tryStart;
    CLR_PMETADATA m_tryEnd;
    CLR_PMETADATA m_handlerStart;
    CLR_PMETADATA m_handlerEnd;

    CLR_UINT16 m_ehType;
    //--//

    bool ConvertFromEH(const CLR_RT_MethodDef_Instance &owner, CLR_PMETADATA ipStart, const CLR_RECORD_EH *ehPtr);

    bool IsCatch() const
    {
        return m_ehType == CLR_RECORD_EH::EH_Catch;
    }
    bool IsCatchAll() const
    {
        return m_ehType == CLR_RECORD_EH::EH_CatchAll;
    }
    bool IsFilter() const
    {
        return m_ehType == CLR_RECORD_EH::EH_Filter;
    }
    bool IsFinally() const
    {
        return m_ehType == CLR_RECORD_EH::EH_Finally;
    }
};

//
// Directly from the .NET enumerator.
//
struct ThreadPriority
{
    /*=========================================================================
    ** Constants for thread priorities.
    =========================================================================*/
    ///////////////////////////////////////////////////////////////////////////
    // !!! KEEP IN SYNC with System.Threading.ThreadPriority in mscorlib !!! //
    ///////////////////////////////////////////////////////////////////////////
    static const int Lowest = 0;
    static const int BelowNormal = 1;
    static const int Normal = 2;
    static const int AboveNormal = 3;
    static const int Highest = 4;
    // One more priority for internal creation of managed code threads.
    // We do not expose this priority to C# applications.
    static const int System_Highest = 5;
};

struct CLR_RT_Thread : public CLR_RT_ObjectToEvent_Destination // EVENT HEAP - NO RELOCATION -
{
    typedef void (*ThreadTerminationCallback)(void *arg);

    struct UnwindStack
    {
        CLR_RT_StackFrame *m_stack;
        CLR_RT_HeapBlock *m_exception;
        CLR_PMETADATA m_ip;

        CLR_PMETADATA m_currentBlockStart;
        CLR_PMETADATA m_currentBlockEnd;
        CLR_PMETADATA m_handlerBlockStart;
        CLR_PMETADATA m_handlerBlockEnd;

        CLR_RT_StackFrame *m_handlerStack;
        CLR_UINT8 m_flags;

        static const CLR_UINT8 p_Phase_Mask = 0x07;
        static const CLR_UINT8 p_1_SearchingForHandler_0 = 0x01;
        static const CLR_UINT8 p_1_SearchingForHandler_1_SentFirstChance = 0x02;
        static const CLR_UINT8 p_1_SearchingForHandler_2_SentUsersChance = 0x03;
        static const CLR_UINT8 p_2_RunningFinallys_0 = 0x04;
        static const CLR_UINT8 p_2_RunningFinallys_1_SentUnwindBegin = 0x05;
        static const CLR_UINT8 p_3_RunningHandler = 0x06;
        static const CLR_UINT8 p_4_NormalCleanup = 0x07;

        static const CLR_UINT8 c_MagicCatchForInline = 0x20;
        static const CLR_UINT8 c_MagicCatchForInteceptedException = 0x40;
        static const CLR_UINT8 c_ContinueExceptionHandler = 0x80;

        CLR_UINT8 inline GetPhase()
        {
            return m_flags & p_Phase_Mask;
        }
        void inline SetPhase(CLR_UINT8 phase)
        {
            _ASSERTE((phase & ~p_Phase_Mask) == 0);
            m_flags = (m_flags & ~p_Phase_Mask) | phase;
        }
    };

    static const CLR_UINT32 TH_S_Ready = 0x00000000;
    static const CLR_UINT32 TH_S_Waiting = 0x00000001;
    static const CLR_UINT32 TH_S_Terminated = 0x00000002;
    static const CLR_UINT32 TH_S_Unstarted = 0x00000003;

    static const CLR_UINT32 TH_F_Suspended = 0x00000001;
    static const CLR_UINT32 TH_F_Aborted = 0x00000002;
    static const CLR_UINT32 TH_F_System = 0x00000004;
    static const CLR_UINT32 TH_F_ContainsDoomedAppDomain = 0x00000008;

    static const CLR_INT32 TH_WAIT_RESULT_INIT = -1;
    static const CLR_INT32 TH_WAIT_RESULT_HANDLE_0 = 0;
    static const CLR_INT32 TH_WAIT_RESULT_TIMEOUT = 0x102; // WaitHandle.WaitTimeout
    static const CLR_INT32 TH_WAIT_RESULT_HANDLE_ALL = 0x103;

    static const CLR_UINT32 c_TimeQuantum_Milliseconds = 20;
    static const int c_MaxStackUnwindDepth = 6;

    int m_pid;
    CLR_UINT32 m_status;
    CLR_UINT32 m_flags;
    int m_executionCounter;
    volatile bool m_timeQuantumExpired;

    CLR_RT_HeapBlock_Delegate *m_dlg;    // OBJECT HEAP - DO RELOCATION -
    CLR_RT_HeapBlock m_currentException; // OBJECT HEAP - DO RELOCATION -
    CLR_RT_HeapBlock m_threadSlot;       // OBJECT HEAP - DO RELOCATION -
    UnwindStack m_nestedExceptions[c_MaxStackUnwindDepth];
    int m_nestedExceptionsPos;

    //--//

    //
    // For example, timers are implemented in terms of Threads. If not nullptr, this is a worker thread for a timer.
    //
    ThreadTerminationCallback m_terminationCallback;
    void *m_terminationParameter; // EVENT HEAP - NO RELOCATION -

    CLR_UINT32 m_waitForEvents;
    CLR_INT64 m_waitForEvents_Timeout;
    CLR_INT64 m_waitForEvents_IdleTimeWorkItem;

    CLR_RT_DblLinkedList m_locks; // EVENT HEAP - NO RELOCATION - list of CLR_RT_HeapBlock_Lock
    CLR_UINT32 m_lockRequestsCount;

    CLR_RT_HeapBlock_WaitForObject *m_waitForObject; // EVENT HEAP - NO RELOCATION, but the objects they point to do
    CLR_INT32 m_waitForObject_Result;

    CLR_RT_DblLinkedList m_stackFrames; // EVENT HEAP - NO RELOCATION - list of CLR_RT_StackFrame

    CLR_RT_DblLinkedList m_subThreads; // EVENT HEAP - NO RELOCATION - list of CLR_RT_SubThread

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    int m_scratchPad;
    bool m_fHasJMCStepper;

    CLR_RT_Thread *m_realThread; // Normally, this points to the CLR_RT_Thread object that contains it.
                                 // However, if this thread was spawned on behalf of the debugger to evaluate
                                 // a property or function call, it points to the object coresponding to the
                                 // thread that is currently selected in the debugger.
#endif                           // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

#if defined(ENABLE_NATIVE_PROFILER)
    bool m_fNativeProfiled;
#endif

    //--//

    static HRESULT CreateInstance(
        int pid,
        CLR_RT_HeapBlock_Delegate *pDelegate,
        int priority,
        CLR_RT_Thread *&th,
        CLR_UINT32 flags);
    static HRESULT CreateInstance(int pid, int priority, CLR_RT_Thread *&th, CLR_UINT32 flags);
    HRESULT PushThreadProcDelegate(CLR_RT_HeapBlock_Delegate *pDelegate);

    void DestroyInstance();

    HRESULT Execute();

    HRESULT Suspend();
    HRESULT Resume();
    HRESULT Terminate();
    HRESULT Abort();

    void Restart(bool fDeleteEvent);

    void Passivate();

    bool CouldBeActivated();

    void RecoverFromGC();

    void Relocate();

    UnwindStack *PushEH();
    void PopEH_Inner(CLR_RT_StackFrame *stack, CLR_PMETADATA ip);
    bool FindEhBlock(
        CLR_RT_StackFrame *stack,
        CLR_PMETADATA from,
        CLR_PMETADATA to,
        CLR_RT_ExceptionHandler &eh,
        bool onlyFinallys);

    HRESULT ProcessException();
    HRESULT ProcessException_EndFilter();
    HRESULT ProcessException_EndFinally();
    HRESULT ProcessException_Phase1();
    HRESULT ProcessException_Phase2();
    void ProcessException_FilterPseudoFrameCopyVars(CLR_RT_StackFrame *to, CLR_RT_StackFrame *from);

    static void ProtectFromGCCallback(void *state);

    static HRESULT Execute_DelegateInvoke(CLR_RT_StackFrame &stack);
    static HRESULT TryGetReceiverTypeSpec(
        const CLR_RT_HeapBlock *obj,
        const CLR_RT_TypeDef_Index *requiredDef,
        CLR_RT_TypeSpec_Index &receiverTypeSpec);
    static HRESULT Execute_IL(CLR_RT_StackFrame &stack);

    //--//

    CLR_RT_StackFrame *FirstFrame() const
    {
        return (CLR_RT_StackFrame *)m_stackFrames.FirstNode();
    }
    CLR_RT_StackFrame *CurrentFrame() const
    {
        return (CLR_RT_StackFrame *)m_stackFrames.LastNode();
    }

    CLR_RT_SubThread *CurrentSubThread() const
    {
        return (CLR_RT_SubThread *)m_subThreads.LastNode();
    }

#if defined(NANOCLR_APPDOMAINS)
    CLR_RT_AppDomain *CurrentAppDomain() const
    {
        CLR_RT_StackFrame *stack = CurrentFrame();
        return stack->Prev() ? stack->m_appDomain : nullptr;
    }
#endif

    // Just return priority, no way to set it through this function.
    int GetThreadPriority() const
    {
        return CurrentSubThread()->m_priority;
    }
    // Here we set it. This function is called if managed code changes thread priority.
    void SetThreadPriority(int threadPri)
    {
        CurrentSubThread()->m_priority = threadPri;
    }

    int GetExecutionCounter() const
    {
        return CurrentSubThread()->m_priority + m_executionCounter;
    }

    // QuantumDebit is update for execution counter for each quantum:
    // System_Highest       - 1
    // Highest              - 2
    // Above Normal         - 4
    // Normal               - 8
    // Below Normal         - 16
    // Lowest               - 32
    int GetQuantumDebit() const
    {
        return 1 << (ThreadPriority::System_Highest - GetThreadPriority());
    }

    // If thread was sleeping and get too far behind on updating of m_executionCounter
    // Then we make m_executionCounter 4 quantums above m_GlobalExecutionCounter;
    void BringExecCounterToDate(int iGlobalExecutionCounter);

    void PopEH(CLR_RT_StackFrame *stack, CLR_PMETADATA ip)
    {
        if (m_nestedExceptionsPos)
            PopEH_Inner(stack, ip);
    }

#if defined(NANOCLR_TRACE_CALLS)
    void DumpStack();
#else
    void DumpStack()
    {
    }
#endif

    bool IsFinalizerThread();
    bool ReleaseWhenDeadEx();
    void OnThreadTerminated();
    bool CanThreadBeReused();

    //--//

    PROHIBIT_ALL_CONSTRUCTORS(CLR_RT_Thread);

    //--//

  private:
    HRESULT Execute_Inner();
};

////////////////////////////////////////////////////////////////////////////////

extern uint32_t LinkArraySize();
extern uint32_t LinkMRUArraySize();
extern uint32_t PayloadArraySize();
extern uint32_t InterruptRecords();
#ifndef NANOCLR_NO_IL_INLINE
extern uint32_t InlineBufferCount();
#endif

extern CLR_UINT32 g_scratchVirtualMethodTableLink[];
extern CLR_UINT32 g_scratchVirtualMethodTableLinkMRU[];
extern CLR_UINT32 g_scratchVirtualMethodPayload[];
extern CLR_UINT32 g_scratchInterruptDispatchingStorage[];
#ifndef NANOCLR_NO_IL_INLINE
extern CLR_UINT32 g_scratchInlineBuffer[];
#endif

////////////////////////////////////////////////////////////////////////////////

struct CLR_RT_EventCache
{
    struct BoundedList
    {
        CLR_RT_DblLinkedList m_blocks;
    };

#if defined(NANOCLR_USE_AVLTREE_FOR_METHODLOOKUP)

    struct Payload
    {
        //
        // The first two fields compose the key, the last field is the value.
        //
        CLR_RT_MethodDef_Index m_mdVirtual; // The definition of the virtual method.
        CLR_RT_TypeDef_Index m_cls;         // The class of the instance we need to resolve.
        CLR_RT_MethodDef_Index m_md;        // The actual implementation of the virtual method.

        //--//

        int Compare(Payload &right)
        {
            if (m_mdVirtual.m_data == right.m_mdVirtual.m_data)
            {
                if (m_cls.m_data == right.m_cls.m_data)
                    return 0;

                return m_cls.m_data < right.m_cls.m_data ? -1 : 1;
            }

            return m_mdVirtual.m_data < right.m_mdVirtual.m_data ? -1 : 1;
        }
    };

    struct LookupEntry : public CLR_RT_AVLTree::Entry
    {
        Payload m_payload;

        //--//

        static int Callback_Compare(void *state, CLR_RT_AVLTree::Entry *left, CLR_RT_AVLTree::Entry *right);
    };

    struct VirtualMethodTable
    {
        CLR_RT_AVLTree m_tree;
        LookupEntry *m_entries;

        CLR_RT_DblLinkedList m_list_freeItems; // list of CLR_RT_EventCache::LookupEntry
        CLR_RT_DblLinkedList m_list_inUse;     // list of CLR_RT_EventCache::LookupEntry

        //--//

        void Initialize();

        bool FindVirtualMethod(
            const CLR_RT_TypeDef_Index &cls,
            const CLR_RT_MethodDef_Index &mdVirtual,
            CLR_RT_MethodDef_Index &md,
            const CLR_RT_TypeSpec_Index *callSite = nullptr,
            const CLR_RT_HeapBlock *receiver = nullptr);

        //--//

        static CLR_RT_AVLTree::Entry *Callback_NewNode(void *state, CLR_RT_AVLTree::Entry *payload);
        static void Callback_FreeNode(void *state, CLR_RT_AVLTree::Entry *node);
        static void Callback_Reassign(void *state, CLR_RT_AVLTree::Entry *from, CLR_RT_AVLTree::Entry *to);

        //--//

#if defined(VIRTUAL_DEVICE)
        void DumpTree();
        bool ConsistencyCheck();
        bool ConsistencyCheck(LookupEntry *node, int &depth);
#else
        void DumpTree()
        {
        }
        bool ConsistencyCheck()
        {
            return true;
        }
#endif
    };

#else

    struct Link
    {
        CLR_UINT16 m_next;
        CLR_UINT16 m_prev;
    };

    struct Payload
    {
        struct Key
        {
            CLR_RT_MethodDef_Index m_mdVirtual; // The definition of the virtual method.
            CLR_RT_TypeDef_Index m_cls;         // The class of the instance we need to resolve.
        };

        Key m_key;
        CLR_RT_MethodDef_Index m_md; // The actual implementation of the virtual method.
    };

    struct VirtualMethodTable
    {
        Link *m_entries;
        Link *m_entriesMRU;
        Payload *m_payloads;

        //--//

        void Initialize();

        bool FindVirtualMethod(
            const CLR_RT_TypeDef_Index &cls,
            const CLR_RT_MethodDef_Index &mdVirtual,
            CLR_RT_MethodDef_Index &md,
            const CLR_RT_TypeSpec_Index *callSite = nullptr,
            const CLR_RT_HeapBlock *receiver = nullptr);

      private:
        CLR_UINT32 GetNewEntry()
        {
            return m_entriesMRU[LinkMRUArraySize() - 1].m_prev;
        }

        static void MoveEntryToTop(Link *entries, CLR_UINT32 slot, CLR_UINT32 index);
    };
#endif

    //--//

    static const CLR_UINT16 c_maxFastLists = 40;

    // the scratch array is used to avoid bringing in arm ABI methods (for semihosting)
    // struct arrays require initialization with the v3.0 compiler and this is done with ABI methods,
    // unless of course you provide a work around lik this ;-)
    unsigned int m_scratch[(sizeof(BoundedList) * c_maxFastLists + 3) / sizeof(unsigned int)];
    BoundedList *m_events;

    VirtualMethodTable m_lookup_VirtualMethod;
#ifndef NANOCLR_NO_IL_INLINE
    CLR_RT_InlineBuffer *m_inlineBufferStart;
#endif

    //--//

    void EventCache_Initialize();
    CLR_UINT32 EventCache_Cleanup();

    void Append_Node(CLR_RT_HeapBlock *node);
    CLR_RT_HeapBlock *Extract_Node_Slow(CLR_UINT32 dataType, CLR_UINT32 flags, CLR_UINT32 blocks);
    CLR_RT_HeapBlock *Extract_Node_Fast(CLR_UINT32 dataType, CLR_UINT32 flags, CLR_UINT32 blocks);
    CLR_RT_HeapBlock *Extract_Node_Bytes(CLR_UINT32 dataType, CLR_UINT32 flags, CLR_UINT32 bytes);
    CLR_RT_HeapBlock *Extract_Node(CLR_UINT32 dataType, CLR_UINT32 flags, CLR_UINT32 blocks);

    bool FindVirtualMethod(
        const CLR_RT_TypeDef_Index &cls,
        const CLR_RT_MethodDef_Index &mdVirtual,
        CLR_RT_MethodDef_Index &md,
        const CLR_RT_TypeSpec_Index *callSite = nullptr,
        const CLR_RT_HeapBlock *receiver = nullptr);

#ifndef NANOCLR_NO_IL_INLINE
    bool GetInlineFrameBuffer(CLR_RT_InlineBuffer **ppBuffer);
    bool FreeInlineBuffer(CLR_RT_InlineBuffer *pBuffer);
#endif

    //--//

#define EVENTCACHE_EXTRACT_NODE_AS_BYTES(ev, cls, type, flags, size)  (cls *)((ev).Extract_Node_Bytes(type, flags, size))
#define EVENTCACHE_EXTRACT_NODE_AS_BLOCKS(ev, cls, type, flags, size) (cls *)((ev).Extract_Node(type, flags, size))
#define EVENTCACHE_EXTRACT_NODE(ev, cls, type)                                                                         \
    EVENTCACHE_EXTRACT_NODE_AS_BLOCKS(ev, cls, type, 0, CONVERTFROMSIZETOHEAPBLOCKS(sizeof(cls)))
#define EVENTCACHE_EXTRACT_NODE_NOALLOC(ev, cls, type)                                                                 \
    EVENTCACHE_EXTRACT_NODE_AS_BLOCKS(                                                                                 \
        ev,                                                                                                            \
        cls,                                                                                                           \
        type,                                                                                                          \
        CLR_RT_HeapBlock::HB_NoGcOnFailure,                                                                            \
        CONVERTFROMSIZETOHEAPBLOCKS(sizeof(cls)))
#define EVENTCACHE_EXTRACT_NODE_INITTOZERO(ev, cls, type)                                                              \
    EVENTCACHE_EXTRACT_NODE_AS_BLOCKS(                                                                                 \
        ev,                                                                                                            \
        cls,                                                                                                           \
        type,                                                                                                          \
        CLR_RT_HeapBlock::HB_InitializeToZero,                                                                         \
        CONVERTFROMSIZETOHEAPBLOCKS(sizeof(cls)))

    //--//

    PROHIBIT_COPY_CONSTRUCTORS(CLR_RT_EventCache);
};

extern CLR_RT_EventCache g_CLR_RT_EventCache;

//////////////////////////////////////////////////////////////////////////////////////
// keep under control the size of the Link and Payload, since we will use externally
// defined arrays to handle those data structures in the Virtual Method cache

#if defined(NANOCLR_USE_AVLTREE_FOR_METHODLOOKUP)
CT_ASSERT(sizeof(CLR_RT_EventCache::LookupEntry) == 12)
#else
CT_ASSERT(sizeof(CLR_RT_EventCache::Link) == 4)
CT_ASSERT(sizeof(CLR_RT_EventCache::Payload) == 12)
#endif

//////////////////////////////////////////////////////////////////////////////////////

//--//

#include <nanoCLR_Debugging.h>
#include <nanoCLR_Profiling.h>
#include <nanoCLR_Application.h>
// #include <nanoCLR_Messaging.h>

//--//

#if defined(NANOCLR_TRACE_STACK)

//
// If this is set, no memory allocation should be allowed, it could lead to a GC while in an inconsistent state!!
//
extern bool g_CLR_RT_fBadStack;

#endif

//--//

// clang-format off
typedef enum Events
{
    // this event is to be used when there is no event to actually wait for
    Event_NoEvent           = 0x00000001,

    Event_SerialPortIn      = 0x00000002,
    Event_SerialPortOut     = 0x00000004,
    Event_EndPoint          = 0x00000008,
    Event_StorageIo         = 0x00000020,
    Event_I2cMaster         = 0x00000080,
    Event_SpiMaster         = 0x00000100,
    Event_OneWireHost       = 0x00000200,
    Event_Radio             = 0x00000400,
    Event_Wifi_Station      = 0x00000800,
    Event_Bluetooth         = 0x00001000,
    Event_UsbIn             = 0x00002000,
    Event_UsbOut            = 0x00004000,
    Event_IO                = 0x00008000,
    Event_I2cSlave          = 0x00010000,
    Event_RmtRx             = 0x00020000,
    Event_EspNow            = 0x00040000,
    Event_Camera            = 0x00080000,
    Event_AppDomain         = 0x02000000,
    Event_Socket            = 0x20000000,
    Event_IdleCPU           = 0x40000000,
    Event_LowMemory         = 0x80000000,
} Events;

// clang-format on

struct CLR_RT_ExecutionEngine
{
    ////////////////////////////////////////////////////////////////////////////////////////////////

    static const CLR_UINT32 c_Compile_CPP = 0x00000001;
    static const CLR_UINT32 c_Compile_ARM = 0x00000002;

    ////////////////////////////////////////////////////////////////////////////////////////////////

    static const int c_HeapState_Normal = 0x00000000;
    static const int c_HeapState_UnderGC = 0x00000001;

    ///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
    // NEED TO KEEP THESE IN SYNC WITH Enum Commands.Debugging_Execution_ChangeConditions.. on debugger library code //
    ///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

    static const int c_fDebugger_StateInitialize = 0x00000000;
    static const int c_fDebugger_StateResolutionFailed = 0x00000001;
    static const int c_fDebugger_StateProgramRunning = 0x00000400;
    static const int c_fDebugger_StateProgramExited = 0x00000800;
    static const int c_fDebugger_StateMask = c_fDebugger_StateProgramRunning + c_fDebugger_StateProgramExited;
    //
    static const int c_fDebugger_BreakpointsDisabled = 0x00001000;
    // Do not spew debug text to the debugger
    static const int c_fDebugger_Quiet = 0x00010000;
    static const int c_fDebugger_ExitPending = 0x00020000;

    // Execution engine won't process stack trace when an exception occurs.
    static const int c_fDebugger_NoStackTraceInExceptions = 0x02000000;
    // Threads associated with timers are created in "suspended" mode.
    static const int c_fDebugger_PauseTimers = 0x04000000;
    // Don't perform compaction during execution.
    static const int c_fDebugger_NoCompaction = 0x08000000;
    //
    static const int c_fDebugger_SourceLevelDebugging = 0x10000000;
    static const int c_fDebugger_RebootPending = 0x20000000;
    static const int c_fDebugger_Enabled = 0x40000000;
    static const int c_fDebugger_Stopped = 0x80000000;

    volatile int m_iDebugger_Conditions;

    ////////////////////////////////////////////////////////////////////////////////////////////////

    static const int c_fExecution_GC_Pending = 0x00000001; // Not currently used
    static const int c_fExecution_Compaction_Pending = 0x00000002;
#if defined(NANOCLR_APPDOMAINS)
    static const int c_fExecution_UnloadingAppDomain = 0x00000004;
#endif

    int m_iExecution_Conditions;

    int m_iReboot_Options;

    ////////////////////////////////////////////////////////////////////////////////////////////////

    static const int c_fProfiling_Enabled = 0x00000001;
    static const int c_fProfiling_Allocations = 0x00000002;
    static const int c_fProfiling_Calls = 0x00000004;
    static const int c_fProfiling_CLRTypes =
        0x00000008; // Don't dump out certain types, like ASSEMBLY, or THREAD, or BINARY_BLOB, etc.
    int m_iProfiling_Conditions;

    enum
    {
        EXECUTION_COUNTER_MAXIMUM =
            0x70000000, // Threshold value when we increase all execution counters to avoid overflow
        EXECUTION_COUNTER_ADJUSTMENT =
            0x60000000 // The update ( increase ) value for all executioin counters after threshold is reached.
    };
    ////////////////////////////////////////////////////////////////////////////////////////////////

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    static const int c_MaxBreakpointsActive = 5;

    size_t m_breakpointsNum;
    CLR_DBG_Commands::Debugging_Execution_BreakpointDef *m_breakpoints;
    CLR_DBG_Commands::Debugging_Execution_BreakpointDef m_breakpointsActive[c_MaxBreakpointsActive];
    size_t m_breakpointsActiveNum;
#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

#if !defined(BUILD_RTM) || defined(VIRTUAL_DEVICE)
    bool m_fPerformGarbageCollection; // Should the EE do a GC every context switch
    bool m_fPerformHeapCompaction;    // Should the EE do a Compaction following every GC
#endif

#if defined(NANOCLR_APPDOMAINS)
    static const int c_AppDomainId_Invalid = 0;

    CLR_RT_DblLinkedList m_appDomains;
    CLR_RT_AppDomain *m_appDomainCurrent;
    int m_appDomainIdNext;

    CLR_RT_AppDomain *SetCurrentAppDomain(CLR_RT_AppDomain *appDomain);
    CLR_RT_AppDomain *GetCurrentAppDomain();

    HRESULT UnloadAppDomain(CLR_RT_AppDomain *appDomain, CLR_RT_Thread *th);
    void PrepareThreadsForAppDomainUnload(CLR_RT_AppDomain *appDomain, CLR_RT_DblLinkedList &threads);

    void TryToUnloadAppDomains_Helper_Threads(CLR_RT_DblLinkedList &threads);
    void TryToUnloadAppDomains_Helper_Finalizers(CLR_RT_DblLinkedList &finalizers, bool fAlive);
    bool TryToUnloadAppDomains();
#endif // NANOCLR_APPDOMAINS

#define CLR_EE_DBG_IS(Cond)                                                                                            \
    ((g_CLR_RT_ExecutionEngine.m_iDebugger_Conditions & CLR_RT_ExecutionEngine::c_fDebugger_##Cond) != 0)
#define CLR_EE_DBG_IS_NOT(Cond)                                                                                        \
    ((g_CLR_RT_ExecutionEngine.m_iDebugger_Conditions & CLR_RT_ExecutionEngine::c_fDebugger_##Cond) == 0)
#define CLR_EE_DBG_SET(Cond)                                                                                           \
    g_CLR_RT_ExecutionEngine.m_iDebugger_Conditions |= CLR_RT_ExecutionEngine::c_fDebugger_##Cond
#define CLR_EE_DBG_CLR(Cond)                                                                                           \
    g_CLR_RT_ExecutionEngine.m_iDebugger_Conditions &= ~CLR_RT_ExecutionEngine::c_fDebugger_##Cond
#define CLR_EE_DBG_SET_MASK(Cond, Mask)                                                                                \
    CLR_EE_DBG_CLR(Mask);                                                                                              \
    CLR_EE_DBG_SET(Cond);
#define CLR_EE_DBG_RESTORE(Cond, f) ((f) ? CLR_EE_DBG_SET(Cond) : CLR_EE_DBG_CLR(Cond))
#define CLR_EE_DBG_IS_MASK(Cond, Mask)                                                                                 \
    ((g_CLR_RT_ExecutionEngine.m_iDebugger_Conditions & CLR_RT_ExecutionEngine::c_fDebugger_##Mask) ==                 \
     CLR_RT_ExecutionEngine::c_fDebugger_##Cond)

#define CLR_EE_PRF_IS(Cond)                                                                                            \
    ((g_CLR_RT_ExecutionEngine.m_iProfiling_Conditions & CLR_RT_ExecutionEngine::c_fProfiling_##Cond) != 0)
#define CLR_EE_PRF_IS_NOT(Cond)                                                                                        \
    ((g_CLR_RT_ExecutionEngine.m_iProfiling_Conditions & CLR_RT_ExecutionEngine::c_fProfiling_##Cond) == 0)

#define CLR_EE_IS(Cond)                                                                                                \
    ((g_CLR_RT_ExecutionEngine.m_iExecution_Conditions & CLR_RT_ExecutionEngine::c_fExecution_##Cond) != 0)
#define CLR_EE_IS_NOT(Cond)                                                                                            \
    ((g_CLR_RT_ExecutionEngine.m_iExecution_Conditions & CLR_RT_ExecutionEngine::c_fExecution_##Cond) == 0)
#define CLR_EE_SET(Cond) g_CLR_RT_ExecutionEngine.m_iExecution_Conditions |= CLR_RT_ExecutionEngine::c_fExecution_##Cond
#define CLR_EE_CLR(Cond)                                                                                               \
    g_CLR_RT_ExecutionEngine.m_iExecution_Conditions &= ~CLR_RT_ExecutionEngine::c_fExecution_##Cond

#define CLR_EE_REBOOT_IS(Cond)                                                                                         \
    ((g_CLR_RT_ExecutionEngine.m_iReboot_Options & CLR_DBG_Commands::Monitor_Reboot::c_##Cond) ==                      \
     CLR_DBG_Commands::Monitor_Reboot::c_##Cond)
#define CLR_EE_REBOOT_CLR g_CLR_RT_ExecutionEngine.m_iReboot_Options = CLR_DBG_Commands::Monitor_Reboot::c_ClrOnly

#define CLR_EE_DBG_EVENT_SEND(cmd, size, payload, flags)                                                               \
    ((g_CLR_DBG_Debugger->m_messaging != nullptr)                                                                      \
         ? g_CLR_DBG_Debugger->m_messaging->SendEvent(cmd, size, (unsigned char *)payload, flags)                      \
         : false)

#define CLR_EE_DBG_EVENT_BROADCAST(cmd, size, payload, flags) CLR_EE_DBG_EVENT_SEND(cmd, size, payload, flags)

    ////////////////////////////////////////////////////////////////////////////////////////////////

    //
    // Used to subtract system time (GC, compaction, other) from ExecutionConstraint checks.
    //
    struct ExecutionConstraintCompensation
    {
        CLR_INT32 m_recursion;
        CLR_INT64 m_start;
        CLR_INT64 m_cumulative;

        void Suspend()
        {
            if (m_recursion++ == 0)
            {
                m_start = HAL_Time_CurrentSysTicks();
            }
        }

        void Resume()
        {
            if (m_recursion)
            {
                if (--m_recursion == 0)
                {
                    m_cumulative += (HAL_Time_CurrentSysTicks() - m_start);
                }
            }
        }

        CLR_INT64 Adjust(CLR_INT64 time) const
        {
            // FIXME: evaluate if the caller code can be adjusted to use SysTicks instead of 100ns ticks
            return time + ::HAL_Time_SysTicksToTime(m_cumulative);
        }
    };

    static ExecutionConstraintCompensation s_compensation;

    //--//

    CLR_INT64 m_maximumTimeToActive;

    //--//

    CLR_INT64 m_startTime;
    CLR_INT64 m_currentNextActivityTime;
    bool m_timerCache;
    CLR_UINT64 m_timerCacheNextTimeout;

    CLR_RT_DblLinkedList m_heap; // list of CLR_RT_HeapCluster
    CLR_RT_HeapCluster *m_lastHcUsed;
    int m_heapState;

    CLR_RT_DblLinkedList m_weakReferences; // OBJECT HEAP - DO RELOCATION - list of CLR_RT_HeapBlock_WeakReference

    CLR_RT_DblLinkedList m_timers; // EVENT HEAP - NO RELOCATION - list of CLR_RT_HeapBlock_Timer
    CLR_UINT32 m_raisedEvents;

    CLR_RT_DblLinkedList m_threadsReady;   // EVENT HEAP - NO RELOCATION - list of CLR_RT_Thread
    CLR_RT_DblLinkedList m_threadsWaiting; // EVENT HEAP - NO RELOCATION - list of CLR_RT_Thread
    CLR_RT_DblLinkedList m_threadsZombie;  // EVENT HEAP - NO RELOCATION - list of CLR_RT_Thread
    int m_lastPid;
    CLR_RT_Thread *m_currentThread;

    CLR_RT_DblLinkedList m_finalizersAlive;   // EVENT HEAP - NO RELOCATION - list of CLR_RT_HeapBlock_Finalizer
    CLR_RT_DblLinkedList m_finalizersPending; // EVENT HEAP - NO RELOCATION - list of CLR_RT_HeapBlock_Finalizer
    CLR_RT_Thread *m_finalizerThread;         // EVENT HEAP - NO RELOCATION -
    CLR_RT_Thread *m_cctorThread;             // EVENT HEAP - NO RELOCATION -

#if !defined(NANOCLR_APPDOMAINS)
    CLR_RT_HeapBlock *m_globalLock;           // OBJECT HEAP - DO RELOCATION -
    CLR_RT_HeapBlock *m_outOfMemoryException; // OBJECT HEAP - DO RELOCATION -
#endif

    CLR_RT_HeapBlock *m_currentUICulture; // OBJECT HEAP - DO RELOCATION -

    CLR_RT_HeapBlock *m_threadPoolQueue; // OBJECT HEAP - DO RELOCATION - object[] ring, two slots per work item
    CLR_UINT32 m_threadPoolHead;
    CLR_UINT32 m_threadPoolCount;
    CLR_UINT32 m_threadPoolMax;
    CLR_UINT32 m_threadPoolCompleted;
    CLR_RT_Thread *m_threadPoolThreads[NANOCLR_THREADPOOL_MAX_THREADS]; // EVENT HEAP - NO RELOCATION -

    //--//

    CLR_RT_Thread *m_interruptThread; // EVENT HEAP - NO RELOCATION
    CLR_RT_Thread *m_timerThread;     // EVENT HEAP - NO RELOCATION

    //--//

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    CLR_RT_HeapBlock_Array *m_scratchPadArray; // OBJECT HEAP - DO RELOCATION -
#endif

    bool m_fShuttingDown;

    //--//

#if defined(VIRTUAL_DEVICE)
    static HRESULT CreateInstance(CLR_SETTINGS params);
#else
    static HRESULT CreateInstance();
#endif

    HRESULT ExecutionEngine_Initialize();

    static HRESULT DeleteInstance();

    void ExecutionEngine_Cleanup();

    HRESULT StartHardware();

    static void Reboot(uint16_t rebootOptions);

    void JoinAllThreadsAndExecuteFinalizer();

    void LoadDownloadedAssemblies();

    static void ExecutionConstraint_Suspend();
    static void ExecutionConstraint_Resume();

    CLR_UINT32 PerformGarbageCollection();
    void PerformHeapCompaction();

    void Relocate();

    HRESULT ScheduleThreads(int maxContextSwitch);

    CLR_UINT32 WaitForActivity(CLR_UINT32 powerLevel, CLR_UINT32 events, CLR_INT64 timeout_ms);
    CLR_UINT32 WaitForActivity();

    HRESULT Execute(wchar_t *entryPointArgs, int maxContextSwitch);

    HRESULT WaitForDebugger();

    static CLR_RT_HeapBlock *AccessStaticField(const CLR_RT_FieldDef_Index &fd);

    void ProcessTimeEvent(CLR_UINT32 event);

    static void InvalidateTimerCache();

    static CLR_INT64 GetUptime();

    CLR_RT_HeapBlock *ExtractHeapBlocksForArray(
        CLR_RT_TypeDef_Instance &inst,
        CLR_UINT32 length,
        const CLR_RT_ReflectionDef_Index &reflex,
        CLR_UINT32 extraBytes = 0);
    CLR_RT_HeapBlock *ExtractHeapBlocksForClassOrValueTypes(
        CLR_UINT32 dataType,
        CLR_UINT32 flags,
        const CLR_RT_TypeDef_Index &cls,
        CLR_UINT32 length);
    CLR_RT_HeapBlock *ExtractHeapBytesForObjects(CLR_UINT32 dataType, CLR_UINT32 flags, CLR_UINT32 length);
    CLR_RT_HeapBlock *ExtractHeapBlocksForObjects(CLR_UINT32 dataType, CLR_UINT32 flags, CLR_UINT32 length);
    CLR_RT_HeapBlock_Node *ExtractHeapBlocksForEvents(CLR_UINT32 dataType, CLR_UINT32 flags, CLR_UINT32 length);

    HRESULT NewThread(
        CLR_RT_Thread *&th,
        CLR_RT_HeapBlock_Delegate *pDelegate,
        int priority,
        CLR_INT32 id,
        CLR_UINT32 flags = 0);
    void PutInProperList(CLR_RT_Thread *th);
    CLR_INT32 GetNextThreadId();

    HRESULT InitializeReference(
        CLR_RT_HeapBlock &ref,
        CLR_RT_SignatureParser &parser,
        const CLR_RT_TypeSpec_Instance *genericInstance = nullptr,
        bool allowUnresolvedVarFallback = false,
        const CLR_RT_TypeSpec_Index *contextTypeSpec = nullptr,
        const CLR_RT_MethodSpec_Index *contextMethodSpec = nullptr);
    HRESULT InitializeReference(
        CLR_RT_HeapBlock &ref,
        const CLR_RECORD_FIELDDEF *target,
        CLR_RT_Assembly *assm,
        const CLR_RT_TypeSpec_Instance *genericInstance = nullptr,
        bool allowUnresolvedVarFallback = false,
        const CLR_RT_TypeSpec_Index *contextTypeSpec = nullptr,
        const CLR_RT_MethodSpec_Index *contextMethodSpec = nullptr);

    HRESULT InitializeLocals(CLR_RT_HeapBlock *locals, const CLR_RT_MethodDef_Instance &methodDefInstance);

    HRESULT NewObjectFromIndex(
        CLR_RT_HeapBlock &reference,
        const CLR_RT_TypeDef_Index &cls,
        const CLR_RT_TypeSpec_Instance *genericInstance = nullptr);
    HRESULT NewObject(
        CLR_RT_HeapBlock &reference,
        const CLR_RT_TypeDef_Instance &inst,
        const CLR_RT_TypeSpec_Instance *genericInstance = nullptr);
    HRESULT NewObject(CLR_RT_HeapBlock &reference, CLR_UINT32 token, CLR_RT_Assembly *assm);

    HRESULT CloneObject(CLR_RT_HeapBlock &reference, const CLR_RT_HeapBlock &source);
    HRESULT CopyValueType(CLR_RT_HeapBlock *destination, const CLR_RT_HeapBlock *source);

    HRESULT NewArrayList(CLR_RT_HeapBlock &ref, int size, CLR_RT_HeapBlock_Array *&array);

    HRESULT FindFieldDef(CLR_RT_TypeDef_Instance &inst, const char *szText, CLR_RT_FieldDef_Index &res);
    HRESULT FindFieldDef(CLR_RT_HeapBlock &reference, const char *szText, CLR_RT_FieldDef_Index &res);
    HRESULT FindField(CLR_RT_HeapBlock &reference, const char *szText, CLR_RT_HeapBlock *&field);
    HRESULT SetField(CLR_RT_HeapBlock &reference, const char *szText, CLR_RT_HeapBlock &value);
    HRESULT GetField(CLR_RT_HeapBlock &reference, const char *szText, CLR_RT_HeapBlock &value);

    HRESULT LockObject(CLR_RT_HeapBlock &reference, CLR_RT_SubThread *sth, const CLR_INT64 &timeExpire, bool fForce);
    HRESULT UnlockObject(CLR_RT_HeapBlock &reference, CLR_RT_SubThread *sth);
    void DeleteLockRequests(CLR_RT_Thread *thTarget, CLR_RT_SubThread *sthTarget);

    HRESULT Sleep(CLR_RT_Thread *caller, const CLR_INT64 &timeExpire);

    HRESULT WaitEvents(CLR_RT_Thread *caller, const CLR_INT64 &timeExpire, CLR_UINT32 events, bool &fSuccess);
    void SignalEvents(CLR_RT_DblLinkedList &threads, CLR_UINT32 events);
    void SignalEvents(CLR_UINT32 events);

    HRESULT InitTimeout(CLR_INT64 &timeExpire, const CLR_INT64 &timeout);
    HRESULT InitTimeout(CLR_INT64 &timeExpire, CLR_INT32 timeout);

    static bool IsInstanceOf(CLR_RT_TypeDescriptor desc, CLR_RT_TypeDescriptor descTarget);
    static bool IsInstanceOf(const CLR_RT_TypeDef_Index &cls, const CLR_RT_TypeDef_Index &clsTarget);
    static bool IsInstanceOf(CLR_RT_HeapBlock &obj, const CLR_RT_TypeDef_Index &clsTarget);
    static bool IsInstanceOf(
        CLR_RT_HeapBlock &obj,
        CLR_RT_Assembly *assm,
        CLR_UINT32 token,
        const CLR_RT_MethodDef_Instance *caller = nullptr);
    bool IsInstanceOfToken(CLR_UINT32 token, CLR_RT_HeapBlock &obj, const CLR_RT_MethodDef_Instance &caller);

    static bool IsBoxedNullableValue(CLR_RT_HeapBlock &ref, const CLR_RT_GenericInstance &nullable);
    static HRESULT UnboxNullable(CLR_RT_HeapBlock &ref, const CLR_RT_GenericInstance &nullable);

    static HRESULT MatchTypeToken(
        CLR_RT_HeapBlock &ref,
        CLR_UINT32 tk,
        CLR_RT_Assembly *assm,
        const CLR_RT_MethodDef_Instance *caller,
        bool &isInstance,
        CLR_RT_GenericMatch &match);

    static HRESULT CastToType(
        CLR_RT_HeapBlock &ref,
        CLR_UINT32 tk,
        CLR_RT_Assembly *assm,
        bool isInstInstruction,
        const CLR_RT_MethodDef_Instance *caller);

    void DebuggerLoop();

#if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)
    void SetDebuggingInfoBreakpoints(bool fSet);
    void InstallBreakpoints(CLR_DBG_Commands::Debugging_Execution_BreakpointDef *data, size_t num);
    void StopOnBreakpoint(CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def, CLR_RT_Thread *th);
    void StopOnBreakpoint(
        CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def,
        CLR_RT_StackFrame *stack,
        CLR_PMETADATA ip);
    void Breakpoint_System_Event(
        CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def,
        CLR_UINT16 event,
        CLR_RT_Thread *th,
        CLR_RT_StackFrame *stack,
        CLR_PMETADATA ip);
    bool DequeueActiveBreakpoint(CLR_DBG_Commands::Debugging_Execution_BreakpointDef &def);

    void Breakpoint_Assemblies_Loaded();

    void Breakpoint_Threads_Prepare(CLR_RT_DblLinkedList &threads);
    void Breakpoint_Thread_Terminated(CLR_RT_Thread *th);
    void Breakpoint_Thread_Created(CLR_RT_Thread *th);

    void Breakpoint_StackFrame_Break(CLR_RT_StackFrame *stack);
    void Breakpoint_StackFrame_Push(CLR_RT_StackFrame *stack, CLR_UINT32 reason);
    void Breakpoint_StackFrame_Pop(CLR_RT_StackFrame *stack, bool stepEH);
    void Breakpoint_StackFrame_Step(CLR_RT_StackFrame *stack, CLR_PMETADATA ip);
    void Breakpoint_StackFrame_Hard(CLR_RT_StackFrame *stack, CLR_PMETADATA ip);

    void Breakpoint_Exception(CLR_RT_StackFrame *stack, CLR_UINT32 reason, CLR_PMETADATA ip);
    void Breakpoint_Exception_Intercepted(CLR_RT_StackFrame *stack);
    void Breakpoint_Exception_Uncaught(CLR_RT_Thread *th);
#endif // #if defined(NANOCLR_ENABLE_SOURCELEVELDEBUGGING)

    //--//

    bool IsTimeExpired(const CLR_INT64 &timeExpire, CLR_INT64 &timeoutMin);

    bool IsThereEnoughIdleTime(CLR_UINT32 expectedMsec);

    enum StaticConstructorState : CLR_UINT8
    {
        StaticConstructorNotStarted,
        StaticConstructorRunning,
        StaticConstructorCompleted,
        StaticConstructorFailed
    };

    void SpawnTimer();
    void SpawnFinalizer();
    void SpawnStaticConstructor(CLR_RT_Thread *&pCctorThread);
    HRESULT EnsureStaticConstructorCompleted(CLR_RT_TypeDef_Instance &type, CLR_RT_Thread *thread);
    HRESULT EnsureGenericStaticConstructorCompleted(const CLR_RT_TypeSpec_Index &typeSpec, CLR_RT_Thread *thread);
    void CompleteStaticConstructor(CLR_RT_MethodDef_Instance method, CLR_RT_Thread *thread);
    CLR_UINT8 GetStaticConstructorState(
        const CLR_RT_TypeDef_Instance &type,
        CLR_RT_Thread *thread
#if defined(NANOCLR_APPDOMAINS)
        ,
        CLR_RT_AppDomain *appDomain = nullptr
#endif
    );
    void SetStaticConstructorState(
        const CLR_RT_TypeDef_Instance &type,
        CLR_RT_Thread *thread,
        CLR_UINT8 state
#if defined(NANOCLR_APPDOMAINS)
        ,
        CLR_RT_AppDomain *appDomain = nullptr
#endif
    );
#if defined(NANOCLR_APPDOMAINS)
    bool SpawnStaticConstructorHelper(
        CLR_RT_AppDomain *appDomain,
        CLR_RT_AppDomainAssembly *appDomainAssembly,
        const CLR_RT_MethodDef_Index &index);
#else
    bool SpawnStaticConstructorHelper(CLR_RT_Assembly *assembly, const CLR_RT_MethodDef_Index &index);
    bool SpawnGenericTypeStaticConstructorsHelper(
        CLR_RT_Assembly *assembly,
        const CLR_RT_TypeSpec_Index &startTypeSpecIndex);
#endif
    static void FinalizerTerminationCallback(void *arg);
    static void StaticConstructorTerminationCallback(void *arg);
    bool EnsureSystemThread(CLR_RT_Thread *&thread, int priority);

    HRESULT EnqueueThreadPoolWork(CLR_RT_HeapBlock &callback, CLR_RT_HeapBlock &state);
    HRESULT SpawnThreadPoolWork();
    CLR_UINT32 CountBusyThreadPoolThreads();
    bool IsThreadPoolBusy();
    void DropThreadPoolHead();
    static void ThreadPoolTerminationCallback(void *param);
    CLR_UINT32 GetThreadPoolInfo(int what);

    CLR_INT64 ProcessTimer();

    //--//

    PROHIBIT_COPY_CONSTRUCTORS(CLR_RT_ExecutionEngine);

    //--//

  private:
    HRESULT AllocateHeaps();

    void DeleteLockRequests(CLR_RT_Thread *thTarget, CLR_RT_SubThread *sthTarget, CLR_RT_DblLinkedList &threads);

    CLR_RT_HeapBlock *ExtractHeapBlocks(
        CLR_RT_DblLinkedList &heap,
        CLR_UINT32 dataType,
        CLR_UINT32 flags,
        CLR_UINT32 length);

    CLR_RT_HeapBlock_Lock *FindLockObject(CLR_RT_DblLinkedList &threads, CLR_RT_HeapBlock &object);
    CLR_RT_HeapBlock_Lock *FindLockObject(CLR_RT_HeapBlock &object);

    void CheckTimers(CLR_INT64 &timeoutMin);
    void CheckThreads(CLR_INT64 &timeoutMin, CLR_RT_DblLinkedList &threads);

    void ProcessHardware();

    void ReleaseAllThreads(CLR_RT_DblLinkedList &threads);
    void AbortAllThreads(CLR_RT_DblLinkedList &threads);

    void InsertThreadRoundRobin(CLR_RT_DblLinkedList &threads, CLR_RT_Thread *th);

    CLR_UINT32 WaitSystemEvents(CLR_UINT32 powerLevel, CLR_UINT32 events, CLR_INT64 timeExpire);

#if defined(VIRTUAL_DEVICE)
    HRESULT CreateEntryPointArgs(CLR_RT_HeapBlock &args, wchar_t *szCommandLineArgs);
#endif

    // The lowest value for execution counter in threads.
    int m_GlobalExecutionCounter;

    // Increase the value of m_executionCounter for all threads by iUpdateValue.
    // This ensures that counter does not underflow.
    void AdjustExecutionCounter(CLR_RT_DblLinkedList &threadList, int iUpdateValue);

  public:
    // This function updates execution counter in pThread and makes it last to execute.
    // It is used to Thread.Sleep(0) imlementation. The thread is still ready, but is last to execute.
    void UpdateToLowestExecutionCounter(CLR_RT_Thread *pThread) const;

    void RetrieveCurrentMethod(CLR_UINT32 &assmIndex, CLR_UINT32 &methodIndex);
};

extern CLR_RT_ExecutionEngine g_CLR_RT_ExecutionEngine;
extern CLR_UINT32 g_buildCRC;

//
// CT_ASSERT macro generates a compiler error in case the size of any structure changes.
//

#if defined(_MSC_VER) && defined(NANOCLR_64BIT_POINTERS)
// packed to 4 bytes (see #pragma pack above)
CT_ASSERT(sizeof(struct CLR_RT_HeapBlock) == 20)
#elif defined(NANOCLR_64BIT_POINTERS)
CT_ASSERT(sizeof(struct CLR_RT_HeapBlock) == 24)
#else
CT_ASSERT(sizeof(struct CLR_RT_HeapBlock) == 12)
#endif

CT_ASSERT(sizeof(CLR_RT_HeapBlock_Raw) == sizeof(struct CLR_RT_HeapBlock))

#if defined(NANOCLR_TRACE_MEMORY_STATS)
#define NANOCLR_TRACE_MEMORY_STATS_EXTRA_SIZE sizeof(const char *)
#else
#define NANOCLR_TRACE_MEMORY_STATS_EXTRA_SIZE 0
#endif

// GCC and Clang use two pointers for a pointer to member function (m_relocate)
#if defined(__GNUC__) && defined(NANOCLR_64BIT_POINTERS)
CT_ASSERT(sizeof(CLR_RT_DataTypeLookup) == 32 + NANOCLR_TRACE_MEMORY_STATS_EXTRA_SIZE)

#elif defined(__GNUC__)
CT_ASSERT(sizeof(CLR_RT_DataTypeLookup) == 20 + NANOCLR_TRACE_MEMORY_STATS_EXTRA_SIZE)

#elif defined(VIRTUAL_DEVICE) && defined(NANOCLR_TRACE_MEMORY_STATS)

#ifdef _WIN64
CT_ASSERT(sizeof(CLR_RT_DataTypeLookup) == 24 + NANOCLR_TRACE_MEMORY_STATS_EXTRA_SIZE)
#else
CT_ASSERT(sizeof(CLR_RT_DataTypeLookup) == 16 + NANOCLR_TRACE_MEMORY_STATS_EXTRA_SIZE)
#endif // _WIN64

#elif defined(VIRTUAL_DEVICE) && !defined(NANOCLR_TRACE_MEMORY_STATS)

#ifdef _WIN64
CT_ASSERT(sizeof(CLR_RT_DataTypeLookup) == 32 + NANOCLR_TRACE_MEMORY_STATS_EXTRA_SIZE)
#else
CT_ASSERT(sizeof(CLR_RT_DataTypeLookup) == 16 + NANOCLR_TRACE_MEMORY_STATS_EXTRA_SIZE)
#endif // _WIN64

#else
!ERROR
#endif

//--//

#if defined(_MSC_VER)
#pragma pack(pop, __NANOCLR_RUNTIME_H__)
#endif

extern const CLR_RT_NativeAssemblyData *g_CLR_InteropAssembliesNativeData[];
extern const uint16_t g_CLR_InteropAssembliesCount;

#endif // NANOCLR_RUNTIME_H
