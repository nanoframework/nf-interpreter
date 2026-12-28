//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//

#ifndef NF_SYSTEM_COLLECTIONS_H
#define NF_SYSTEM_COLLECTIONS_H

#include <nanoCLR_Interop.h>
#include <nanoCLR_Runtime.h>
#include <nanoCLR_Runtime__HeapBlock.h>

struct Library_nf_system_collections_System_Collections_Bucket
{
    static const int FIELD___key = 1;
    static const int FIELD___value = 2;
    static const int FIELD___hash = 3;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_Comparer_1
{
    static const int FIELD_STATIC__s_default = 1;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_ComparisonComparer_1
{
    static const int FIELD___comparison = 1;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_DebugViewDictionaryItem_2
{
    // renamed backing field '<Key>k__BackingField'
    static const int FIELD__Key = 1;
    // renamed backing field '<Value>k__BackingField'
    static const int FIELD__Value = 2;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_Dictionary_2__KeyCollectionEnumerator
{
    static const int FIELD___dictionary = 1;
    static const int FIELD___version = 2;
    static const int FIELD___index = 3;
    static const int FIELD___current = 4;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_Dictionary_2__KeyCollection
{
    static const int FIELD___dictionary = 1;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_Dictionary_2__ValueCollectionEnumerator
{
    static const int FIELD___dictionary = 1;
    static const int FIELD___version = 2;
    static const int FIELD___index = 3;
    static const int FIELD___current = 4;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_Dictionary_2__ValueCollection
{
    static const int FIELD___dictionary = 1;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_Dictionary_2__Enumerator
{
    static const int FIELD___dictionary = 1;
    static const int FIELD___version = 2;
    static const int FIELD___index = 3;
    static const int FIELD___current = 4;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_Dictionary_2
{
    static const int FIELD___buckets = 1;
    static const int FIELD___entries = 2;
    static const int FIELD___count = 3;
    static const int FIELD___freeList = 4;
    static const int FIELD___freeCount = 5;
    static const int FIELD___version = 6;
    static const int FIELD___comparer = 7;
    static const int FIELD___keys = 8;
    static const int FIELD___values = 9;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_Dictionary_2__Entry
{
    static const int FIELD__hashCode = 1;
    static const int FIELD__next = 2;
    static const int FIELD__key = 3;
    static const int FIELD__value = 4;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_DictionaryKeyCollectionDebugView_2
{
    static const int FIELD___collection = 1;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_DictionaryValueCollectionDebugView_2
{
    static const int FIELD___collection = 1;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_EqualityComparer_1
{
    static const int FIELD_STATIC__s_default = 2;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_HashHelpers
{
    static const int FIELD_STATIC__s_primes = 3;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_KeyValuePair_2
{
    static const int FIELD__key = 1;
    static const int FIELD__value = 2;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_IDictionaryDebugView_2
{
    static const int FIELD___dict = 1;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_List_1__Enumerator
{
    static const int FIELD___list = 1;
    static const int FIELD___version = 2;
    static const int FIELD___index = 3;
    static const int FIELD___current = 4;

    //--//
};

struct Library_nf_system_collections_System_Collections_Generic_List_1
{
    static const int FIELD_STATIC__s_emptyArray = 4;

    static const int FIELD___items = 1;
    static const int FIELD___size = 2;
    static const int FIELD___version = 3;

    //--//
};

struct Library_nf_system_collections_System_Collections_Hashtable
{
    static const int FIELD___buckets = 1;
    static const int FIELD___loadsize = 2;
    static const int FIELD___loadFactor = 3;
    static const int FIELD___count = 4;
    static const int FIELD___version = 5;

    NANOCLR_NATIVE_DECLARE(Clear___VOID);
    NANOCLR_NATIVE_DECLARE(InsertNative___VOID__OBJECT__OBJECT__BOOLEAN__I4);
    NANOCLR_NATIVE_DECLARE(GetNative___OBJECT__OBJECT__I4);
    NANOCLR_NATIVE_DECLARE(ContainsNative___BOOLEAN__OBJECT__I4);
    NANOCLR_NATIVE_DECLARE(RemoveNative___VOID__OBJECT__I4);
    NANOCLR_NATIVE_DECLARE(GetPrimeNative___STATIC__I4__I4);

    //--//

    static HRESULT Expand(CLR_RT_StackFrame &stack);
    static uint32_t InitHash(const int32_t keyHashCode, int32_t hashsize, uint32_t *seed, uint32_t *incr);
};

struct Library_nf_system_collections_System_Collections_Hashtable__HashtableEnumerator
{
    static const int FIELD___hashtable = 1;
    static const int FIELD___bucket = 2;
    static const int FIELD___version = 3;
    static const int FIELD___current = 4;
    static const int FIELD___getObjectRetType = 5;
    static const int FIELD___currentKey = 6;
    static const int FIELD___currentValue = 7;

    NANOCLR_NATIVE_DECLARE(MoveNext___BOOLEAN);

    //--//
};

struct Library_nf_system_collections_System_Collections_Hashtable__KeyCollection
{
    static const int FIELD___hashtable = 1;

    //--//
};

struct Library_nf_system_collections_System_Collections_Hashtable__ValueCollection
{
    static const int FIELD___hashtable = 1;

    //--//
};

struct Library_nf_system_collections_System_Collections_Queue
{
    static const int FIELD___array = 1;
    static const int FIELD___head = 2;
    static const int FIELD___tail = 3;
    static const int FIELD___size = 4;
    static const int FIELD___version = 5;

    NANOCLR_NATIVE_DECLARE(Clear___VOID);
    NANOCLR_NATIVE_DECLARE(CopyTo___VOID__SystemArray__I4);
    NANOCLR_NATIVE_DECLARE(Enqueue___VOID__OBJECT);
    NANOCLR_NATIVE_DECLARE(Dequeue___OBJECT);
    NANOCLR_NATIVE_DECLARE(Peek___OBJECT);

    //--//
};

struct Library_nf_system_collections_System_Collections_Stack
{
    static const int FIELD___array = 1;
    static const int FIELD___size = 2;
    static const int FIELD___version = 3;

    NANOCLR_NATIVE_DECLARE(Clear___VOID);
    NANOCLR_NATIVE_DECLARE(Peek___OBJECT);
    NANOCLR_NATIVE_DECLARE(Pop___OBJECT);
    NANOCLR_NATIVE_DECLARE(Push___VOID__OBJECT);

    //--//
};

struct Library_nf_system_collections_System_Collections_VersionedArrayEnumerator
{
    static const int FIELD___collection = 1;
    static const int FIELD___array = 2;
    static const int FIELD___start = 3;
    static const int FIELD___count = 4;
    static const int FIELD___version = 5;
    static const int FIELD___index = 6;

    //--//
};

struct Library_nf_system_collections_System_Collections_DictionaryEntry
{
    static const int FIELD__Key = 1;
    static const int FIELD__Value = 2;

    //--//
};

extern const CLR_RT_NativeAssemblyData g_CLR_AssemblyNative_nanoFramework_System_Collections;

#endif // NF_SYSTEM_COLLECTIONS_H
