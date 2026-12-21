//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//
#include "CorLib.h"

static const CLR_UINT16 c_WhiteSpaces[] = {
    0x0009, 0x000A, 0x000B, 0x000C, 0x000D, 0x0020, 0x00A0, 0x2000, 0x2001, 0x2002, 0x2003,
    0x2004, 0x2005, 0x2006, 0x2007, 0x2008, 0x2009, 0x200A, 0x200B, 0x3000, 0xFEFF,
};

// matching declaration in Library_corlib_native_System_Number.cpp
#define FORMAT_RESULT_BUFFER_SIZE 128

//--//

HRESULT Library_corlib_native_System_String::CompareTo___I4__OBJECT(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(Library_corlib_native_System_String::CompareTo___I4__STRING(stack));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::get_Chars___CHAR__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    const char *szText;
    CLR_RT_UnicodeHelper uh;
    CLR_UINT16 buf[3];
    int len;
    int index;

    szText = stack.Arg0().RecoverString();
    FAULT_ON_NULL(szText);

    uh.SetInputUTF8(szText);

    len = uh.CountNumberOfCharacters();
    if (len < 0)
        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
    index = stack.Arg1().NumericByRef().s4;
    if (index < 0 || index >= len)
        NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);

    uh.m_outputUTF16 = buf;
    uh.m_outputUTF16_size = MAXSTRLEN(buf);

    //
    // First move to the character, then read it.
    //
    uh.ConvertFromUTF8(index, true);
    uh.ConvertFromUTF8(1, false);

    stack.SetResult(buf[0], DATATYPE_CHAR);

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::ToCharArray___SZARRAY_CHAR(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(ToCharArray(stack, 0, -1));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::ToCharArray___SZARRAY_CHAR__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(ToCharArray(stack, stack.Arg1().NumericByRef().s4, stack.Arg2().NumericByRef().s4));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::get_Length___I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    const char *szText = stack.Arg0().RecoverString();
    FAULT_ON_NULL(szText);

    CLR_RT_UnicodeHelper uh;
    uh.SetInputUTF8(szText);

    stack.SetResult_I4(uh.CountNumberOfCharacters());

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Split___SZARRAY_STRING__SZARRAY_CHAR(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(Split(stack, stack.Arg1(), 0x7FFFFFFF)); /// Sending INT_MAX instead of -1.

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Split___SZARRAY_STRING__SZARRAY_CHAR__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(Split(stack, stack.Arg1(), stack.Arg2().NumericByRef().s4));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Substring___STRING__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(Substring(stack, stack.Arg1().NumericByRef().s4, -1));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Substring___STRING__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_INT32 length = stack.Arg2().NumericByRef().s4;

    if (length < 0)
        NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);

    NANOCLR_SET_AND_LEAVE(Substring(stack, stack.Arg1().NumericByRef().s4, length));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Trim___STRING(CLR_RT_StackFrame &stack)
{
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(Trim(stack, nullptr, true, true));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Trim___STRING__SZARRAY_CHAR(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(Trim(stack, stack.Arg1().DereferenceArray(), true, true));

    NANOCLR_NOCLEANUP();
}

#if (CONFIG_NF_FEATURE_SUPPORT_REFLECTION == TRUE)

HRESULT Library_corlib_native_System_String::TrimStart___STRING(CLR_RT_StackFrame &stack)
{
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(Trim(stack, nullptr, true, false));

    NANOCLR_NOCLEANUP();
}

#endif

HRESULT Library_corlib_native_System_String::TrimStart___STRING__SZARRAY_CHAR(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(Trim(stack, stack.Arg1().DereferenceArray(), true, false));

    NANOCLR_NOCLEANUP();
}

#if (CONFIG_NF_FEATURE_SUPPORT_REFLECTION == TRUE)

HRESULT Library_corlib_native_System_String::TrimEnd___STRING(CLR_RT_StackFrame &stack)
{
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(Trim(stack, nullptr, false, true));

    NANOCLR_NOCLEANUP();
}

#endif

HRESULT Library_corlib_native_System_String::TrimEnd___STRING__SZARRAY_CHAR(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(Trim(stack, stack.Arg1().DereferenceArray(), false, true));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::_ctor___VOID__SZARRAY_CHAR__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(FromCharArray(stack, stack.Arg2().NumericByRef().s4, stack.Arg3().NumericByRef().s4));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::_ctor___VOID__SZARRAY_CHAR(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(FromCharArray(stack, 0, -1));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::_ctor___VOID__CHAR__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_UINT16 ch = stack.Arg1().NumericByRef().u2;
    int len = stack.Arg2().NumericByRef().s4;

    if (len < 0)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);
    }

    {
        CLR_RT_HeapBlock tmp;

        tmp.SetObjectReference(nullptr);
        CLR_RT_ProtectFromGC gc(tmp);

        NANOCLR_CHECK_HRESULT(CLR_RT_HeapBlock_Array::CreateInstance(tmp, len, g_CLR_RT_WellKnownTypes.Char));

        {
            CLR_RT_HeapBlock_Array *tmpArray = tmp.DereferenceArray();
            CLR_UINT16 *pTmp = (CLR_UINT16 *)tmpArray->GetFirstElement();
            CLR_UINT16 *p;

            p = pTmp;
            while (len--)
                *p++ = ch;

            NANOCLR_CHECK_HRESULT(
                CLR_RT_HeapBlock_String::CreateInstance(stack.Arg0(), pTmp, tmpArray->m_numOfElements));
        }
    }

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::CompareTo___I4__STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    // String references are special, they don't point to an object, they are
    // the object. So use stack.Arg0() instead of stack.This()
    CLR_RT_HeapBlock &pThis = stack.Arg0();

    CLR_RT_HeapBlock &pArg = stack.Arg1();

    stack.SetResult_I4(CLR_RT_HeapBlock::Compare_Unsigned_Values(pThis, pArg));

    NANOCLR_NOCLEANUP_NOLABEL();
}

HRESULT Library_corlib_native_System_String::IndexOf___I4__CHAR(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__SingleChar));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::IndexOf___I4__CHAR__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__SingleChar | c_IndexOf__StartIndex));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::IndexOf___I4__CHAR__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__SingleChar | c_IndexOf__StartIndex | c_IndexOf__Count));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::IndexOfAny___I4__SZARRAY_CHAR(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__MultipleChars));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::IndexOfAny___I4__SZARRAY_CHAR__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__MultipleChars | c_IndexOf__StartIndex));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::IndexOfAny___I4__SZARRAY_CHAR__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__MultipleChars | c_IndexOf__StartIndex | c_IndexOf__Count));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::IndexOf___I4__STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__String));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::IndexOf___I4__STRING__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__String | c_IndexOf__StartIndex));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::IndexOf___I4__STRING__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__String | c_IndexOf__StartIndex | c_IndexOf__Count));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::LastIndexOf___I4__CHAR(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__SingleChar | c_IndexOf__Last));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::LastIndexOf___I4__CHAR__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__SingleChar | c_IndexOf__Last | c_IndexOf__StartIndex));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::LastIndexOf___I4__CHAR__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(
        IndexOf(stack, c_IndexOf__SingleChar | c_IndexOf__Last | c_IndexOf__StartIndex | c_IndexOf__Count));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::LastIndexOfAny___I4__SZARRAY_CHAR(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__MultipleChars | c_IndexOf__Last));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::LastIndexOfAny___I4__SZARRAY_CHAR__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__MultipleChars | c_IndexOf__Last | c_IndexOf__StartIndex));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::LastIndexOfAny___I4__SZARRAY_CHAR__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(
        IndexOf(stack, c_IndexOf__MultipleChars | c_IndexOf__Last | c_IndexOf__StartIndex | c_IndexOf__Count));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::LastIndexOf___I4__STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__String | c_IndexOf__Last));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::LastIndexOf___I4__STRING__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(IndexOf(stack, c_IndexOf__String | c_IndexOf__Last | c_IndexOf__StartIndex));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::LastIndexOf___I4__STRING__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(
        IndexOf(stack, c_IndexOf__String | c_IndexOf__Last | c_IndexOf__StartIndex | c_IndexOf__Count));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::ToLower___STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(ChangeCase(stack, false));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::ToUpper___STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(ChangeCase(stack, true));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Equals___STATIC__BOOLEAN__STRING__STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    stack.SetResult_Boolean(CLR_RT_HeapBlock::Compare_Unsigned_Values(stack.Arg0(), stack.Arg1()) == 0);

    NANOCLR_NOCLEANUP_NOLABEL();
}

HRESULT Library_corlib_native_System_String::op_Equality___STATIC__BOOLEAN__STRING__STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(Library_corlib_native_System_String::Equals___STATIC__BOOLEAN__STRING__STRING(stack));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::op_Inequality___STATIC__BOOLEAN__STRING__STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_CHECK_HRESULT(Library_corlib_native_System_String::Equals___STATIC__BOOLEAN__STRING__STRING(stack));

    stack.NegateResult();

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Compare___STATIC__I4__STRING__STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    stack.SetResult_I4(CLR_RT_HeapBlock::Compare_Unsigned_Values(stack.Arg0(), stack.Arg1()));

    NANOCLR_NOCLEANUP_NOLABEL();
}

HRESULT Library_corlib_native_System_String::Concat___STATIC__STRING__STRING__STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(Concat(stack, &stack.Arg0(), 2));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Concat___STATIC__STRING__STRING__STRING__STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(Concat(stack, &stack.Arg0(), 3));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Concat___STATIC__STRING__STRING__STRING__STRING__STRING(
    CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(Concat(stack, &stack.Arg0(), 4));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Concat___STATIC__STRING__SZARRAY_STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock_Array *pArray = stack.Arg0().DereferenceArray();
    FAULT_ON_NULL(pArray);

    NANOCLR_SET_AND_LEAVE(Concat(stack, (CLR_RT_HeapBlock *)pArray->GetFirstElement(), pArray->m_numOfElements));

    NANOCLR_NOCLEANUP();
}

//--//

HRESULT Library_corlib_native_System_String::FromCharArray(CLR_RT_StackFrame &stack, int startIndex, int length)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock_Array *array;
    CLR_UINT32 len;

    array = stack.Arg1().DereferenceArray();
    if (!array || array->m_numOfElements == 0)
    {
        NANOCLR_SET_AND_LEAVE(CLR_RT_HeapBlock_String::CreateInstance(stack.Arg0(), ""));
    }
    else
    {
        len = array->m_numOfElements;

        if (length == -1)
            length = len - startIndex;

        if (CLR_RT_HeapBlock_Array::CheckRange(startIndex, length, len) == false)
            NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);

        NANOCLR_SET_AND_LEAVE(
            CLR_RT_HeapBlock_String::CreateInstance(stack.Arg0(), (CLR_UINT16 *)array->GetElement(startIndex), length));
    }

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::ToCharArray(CLR_RT_StackFrame &stack, int startIndex, int length)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock_Array *array;

    NANOCLR_SET_AND_LEAVE(ConvertToCharArray(stack, stack.PushValueAndClear(), array, startIndex, length));

    NANOCLR_NOCLEANUP();
}

// Helper function for comparing UTF-8 substrings
bool MatchString(CLR_RT_UnicodeHelper &inputIter, const char *searchStr, int searchCharLen)
{
    // Create copies to preserve original iterator state
    CLR_RT_UnicodeHelper inputCopy = inputIter;
    CLR_RT_UnicodeHelper searchIter{};
    searchIter.SetInputUTF8(searchStr);

    for (int i = 0; i < searchCharLen; i++)
    {
        CLR_UINT16 bufInput[3] = {0};
        CLR_UINT16 bufSearch[3] = {0};

        // Set up buffers for character conversion
        inputCopy.m_outputUTF16 = bufInput;
        inputCopy.m_outputUTF16_size = MAXSTRLEN(bufInput);
        searchIter.m_outputUTF16 = bufSearch;
        searchIter.m_outputUTF16_size = MAXSTRLEN(bufSearch);

        // Convert next character from input
        if (!inputCopy.ConvertFromUTF8(1, false))
        {
            // Input ended prematurely
            return false;
        }

        // Convert next character from search string
        if (!searchIter.ConvertFromUTF8(1, false))
        {
            // Shouldn't happen for valid search string
            return false;
        }

        // Compare first UTF-16 code unit
        if (bufInput[0] != bufSearch[0])
        {
            return false;
        }

        // Handle surrogate pairs (4-byte UTF-8 sequences)
        if (bufInput[0] >= 0xD800 && bufInput[0] <= 0xDBFF)
        {
            // High surrogate
            if (bufInput[1] != bufSearch[1])
            {
                // Low surrogate mismatch
                return false;
            }
        }
    }
    return true;
}

HRESULT Library_corlib_native_System_String::IndexOf(CLR_RT_StackFrame &stack, int mode)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    const char *szText;
    int startIndex;
    int count;
    int pos;
    const char *pString = nullptr;
    const CLR_UINT16 *pChars = nullptr;
    int iChars = 0;
    CLR_RT_UnicodeHelper inputIterator{};
    int inputLen;
    int searchLen = 1;

    szText = stack.Arg0().RecoverString();
    if (!szText)
        szText = "";
    pos = -1;

    if (mode & c_IndexOf__SingleChar)
    {
        pChars = (CLR_UINT16 *)&stack.Arg1().NumericByRefConst().u2;
        iChars = 1;
    }
    else if (mode & c_IndexOf__MultipleChars)
    {
        CLR_RT_HeapBlock_Array *array = stack.Arg1().DereferenceArray();
        FAULT_ON_NULL(array);
        pChars = (const CLR_UINT16 *)array->GetFirstElement();
        iChars = array->m_numOfElements;
    }
    else if (mode & c_IndexOf__String)
    {
        pString = stack.Arg1().RecoverString();
        FAULT_ON_NULL(pString);
        inputIterator.SetInputUTF8(pString);
        searchLen = inputIterator.CountNumberOfCharacters();
    }

    // Calculate input length
    inputIterator.SetInputUTF8(szText);
    inputLen = inputIterator.CountNumberOfCharacters();
    if (0 == inputLen)
    {
        pos = -1;
        goto Exit;
    }

    // calculate start index
    if (mode & c_IndexOf__StartIndex)
    {
        startIndex = stack.Arg2().NumericByRefConst().s4;
    }
    else
    {
        if (mode & c_IndexOf__Last)
        {
            startIndex = inputLen - 1;
        }
        else
        {
            startIndex = 0;
        }
    }

    // check the start index
    if (startIndex < 0 || startIndex > inputLen)
        NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);

    // for mode LastIndex... with string we move the start index back by the search string length -1
    // if we search forward
    if ((mode & c_IndexOf__String_Last) == c_IndexOf__String_Last)
    {
        startIndex -= searchLen - 1;
        // check the start index; if not in range, skip the search
        if (startIndex < 0 || startIndex > inputLen)
        {
            goto Exit;
        }
    }

    // calculate the iteration count
    if (mode & c_IndexOf__Count)
    {
        // count (from parameter)
        count = stack.Arg3().NumericByRefConst().s4;
    }
    else
    {
        // for mode LastIndex... we are searching from start index backwards toward the start of the string
        if (mode & c_IndexOf__Last)
        {
            // backwards until the start of the string
            // one position ahead of the startIndex because we should iterate until position zero
            count = startIndex + 1;
        }
        else
        {
            // move forward until reaching the end of the string
            count = inputLen - startIndex;
        }
    }

    // forward search with index of string mode: adjust the count by the search string length -1
    if ((mode & c_IndexOf__String_Last) == c_IndexOf__String)
    {
        count -= searchLen - 1;
    }

    // validate count
    if (mode & c_IndexOf__Last)
    {
        // check for backward mode; no exception; just exit
        if (count > startIndex + 1)
        {
            goto Exit;
        }
    }
    else
    {
        // check for forward mode
        if (startIndex + count > inputLen)
            NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);
    }

    // First move to the character, then read it.
    if (inputIterator.ConvertFromUTF8(startIndex, true))
    {
        // String search mode
        if (pString)
        {
            while (count-- > 0)
            {
                // Use helper for proper UTF-8 comparison
                if (MatchString(inputIterator, pString, searchLen))
                {
                    pos = startIndex;
                    break;
                }

                // Move to next candidate position (both forward or backward reading)
                if (mode & c_IndexOf__Last)
                {
                    startIndex--;
                    // move backwards one char
                    if (!inputIterator.MoveBackwardInUTF8(szText, 1))
                    {
                        break;
                    }
                }
                else
                {
                    startIndex++;
                    // move forward to the next char
                    if (!inputIterator.ConvertFromUTF8(1, true))
                    {
                        break;
                    }
                }
            }
        }

        // Character search mode
        else if (pChars)
        {
            // iterate through all positions
            while (count-- > 0)
            {
                CLR_UINT16 buf[3] = {0};

                inputIterator.m_outputUTF16 = buf;
                inputIterator.m_outputUTF16_size = MAXSTRLEN(buf);

                // read the next char from the input string; if no more chars to read (false)
                // the search chars weren't found in the input string
                if (!inputIterator.ConvertFromUTF8(1, false))
                {
                    break;
                }

                // test each search char for a match
                for (int i = 0; i < iChars; i++)
                {
                    if (buf[0] == pChars[i])
                    {
                        // found position for next char
                        pos = startIndex;
                        break;
                    }
                }

                // didn't find any, break
                if (pos != -1)
                {
                    break;
                }

                // for search mode LastIndex: we are searching from start index backwards toward the start of the string
                if (mode & c_IndexOf__Last)
                {
                    // backwards mode
                    startIndex--;
                    // have to move two chars backwards, because the current char is already read
                    if (!inputIterator.MoveBackwardInUTF8(szText, 2))
                        break;
                }
                else
                {
                    // forward mode: just advance the start index
                    startIndex++;
                }
            }
        }
    }

Exit:
    stack.SetResult_I4(pos);
    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::ChangeCase(CLR_RT_StackFrame &stack, bool fToUpper)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_UINT16 *ptr;
    CLR_RT_HeapBlock_Array *arrayTmp;
    CLR_RT_HeapBlock refTmp;

    refTmp.SetObjectReference(nullptr);
    CLR_RT_ProtectFromGC gc(refTmp);

    NANOCLR_CHECK_HRESULT(ConvertToCharArray(stack, refTmp, arrayTmp, 0, -1));

    ptr = (CLR_UINT16 *)arrayTmp->GetFirstElement();

    for (CLR_UINT32 i = 0; i < arrayTmp->m_numOfElements; i++)
    {
        CLR_UINT16 c = *ptr;

        if (fToUpper)
        {
            if (c >= 'a' && c <= 'z')
                c += 'A' - 'a';
        }
        else
        {
            if (c >= 'A' && c <= 'Z')
                c -= 'A' - 'a';
        }

        *ptr++ = c;
    }

    NANOCLR_CHECK_HRESULT(
        CLR_RT_HeapBlock_String::CreateInstance(
            stack.PushValue(),
            (CLR_UINT16 *)arrayTmp->GetFirstElement(),
            arrayTmp->m_numOfElements));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Substring(CLR_RT_StackFrame &stack, int startIndex, int length)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock_Array *arrayTmp;
    CLR_RT_HeapBlock refTmp;

    refTmp.SetObjectReference(nullptr);
    CLR_RT_ProtectFromGC gc(refTmp);

    NANOCLR_CHECK_HRESULT(ConvertToCharArray(stack, refTmp, arrayTmp, 0, -1));

    if (startIndex < 0 || startIndex > (int)arrayTmp->m_numOfElements)
        NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);

    if (length == -1)
    {
        length = arrayTmp->m_numOfElements - startIndex;
    }
    else
    {
        if (length < 0 || (startIndex + length) > (int)arrayTmp->m_numOfElements)
            NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);
    }

    NANOCLR_CHECK_HRESULT(
        CLR_RT_HeapBlock_String::CreateInstance(
            stack.PushValue(),
            (CLR_UINT16 *)arrayTmp->GetElement(startIndex),
            length));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Trim(
    CLR_RT_StackFrame &stack,
    CLR_RT_HeapBlock_Array *arrayTrimChars,
    bool fStart,
    bool fEnd)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_UINT16 *pSrcStart;
    CLR_UINT16 *pSrcEnd;

    CLR_RT_HeapBlock refTmp;
    CLR_RT_HeapBlock_Array *arrayTmp;

    refTmp.SetObjectReference(nullptr);
    CLR_RT_ProtectFromGC gc(refTmp);

    NANOCLR_CHECK_HRESULT(ConvertToCharArray(stack, refTmp, arrayTmp, 0, -1));

    pSrcStart = (CLR_UINT16 *)arrayTmp->GetFirstElement();
    pSrcEnd = &pSrcStart[arrayTmp->m_numOfElements];

    const CLR_UINT16 *pTrim;
    CLR_UINT32 iTrim;

    if (arrayTrimChars && arrayTrimChars->m_numOfElements)
    {
        pTrim = (const CLR_UINT16 *)arrayTrimChars->GetFirstElement();
        iTrim = arrayTrimChars->m_numOfElements;
    }
    else
    {
        pTrim = c_WhiteSpaces;
        iTrim = ARRAYSIZE(c_WhiteSpaces);
    }

    //--//

    if (fStart)
    {
        while (pSrcStart < pSrcEnd)
        {
            const CLR_UINT16 *p = pTrim;
            CLR_UINT32 i;

            for (i = 0; i < iTrim; i++, p++)
            {
                if (*p == pSrcStart[0])
                    break;
            }

            if (i == iTrim)
                break;

            pSrcStart++;
        }
    }

    if (fEnd)
    {
        while (pSrcStart < pSrcEnd)
        {
            const CLR_UINT16 *p = pTrim;
            CLR_UINT32 i;

            for (i = 0; i < iTrim; i++, p++)
            {
                if (*p == pSrcEnd[-1])
                    break;
            }

            if (i == iTrim)
                break;

            pSrcEnd--;
        }
    }

    NANOCLR_CHECK_HRESULT(
        CLR_RT_HeapBlock_String::CreateInstance(stack.PushValue(), pSrcStart, (CLR_UINT32)(pSrcEnd - pSrcStart)));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Split(CLR_RT_StackFrame &stack, CLR_RT_HeapBlock &chars, int maxStrings)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock_Array *arraySrc;
    CLR_RT_HeapBlock_Array *arrayChars;
    CLR_RT_HeapBlock_Array *arrayDst;
    const CLR_UINT16 *pChars;
    CLR_UINT32 cChars;

    if (maxStrings < 0)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE)
    }
    else if (maxStrings == 0)
    {
        CLR_RT_HeapBlock &refTarget = stack.PushValue();

        NANOCLR_CHECK_HRESULT(CLR_RT_HeapBlock_Array::CreateInstance(refTarget, 0, g_CLR_RT_WellKnownTypes.String));

        arrayDst = refTarget.DereferenceArray();
    }
    else
    {
        arrayChars = chars.DereferenceArray();

        if (arrayChars != nullptr && arrayChars->m_numOfElements > 0)
        {
            pChars = (CLR_UINT16 *)arrayChars->GetFirstElement();
            cChars = arrayChars->m_numOfElements;
        }
        else
        {
            pChars = &c_WhiteSpaces[0];
            cChars = ARRAYSIZE(c_WhiteSpaces);
        }

        arrayDst = nullptr;

        {
            CLR_RT_HeapBlock refSrc;

            refSrc.SetObjectReference(nullptr);
            CLR_RT_ProtectFromGC gc(refSrc);

            NANOCLR_CHECK_HRESULT(ConvertToCharArray(stack, refSrc, arraySrc, 0, -1));

            for (int pass = 0; pass < 2; pass++)
            {
                CLR_UINT16 *pSrcStart = (CLR_UINT16 *)arraySrc->GetFirstElement();
                CLR_UINT16 *pSrc = pSrcStart;
                int count = 0;
                bool fFound = false;
                bool fContinueSearching = true;

                for (CLR_UINT32 iSrc = 0; iSrc <= arraySrc->m_numOfElements; iSrc++, pSrc++)
                {
                    if (iSrc == arraySrc->m_numOfElements)
                    {
                        fFound = true;
                    }
                    else if ((count + 1) >= maxStrings)
                    {
                        fContinueSearching = false;
                    }
                    else if (fContinueSearching)
                    {
                        const CLR_UINT16 *pCharsT = pChars;

                        for (CLR_UINT32 iChars = 0; iChars < cChars; iChars++)
                        {
                            if (pSrc[0] == *pCharsT++)
                            {
                                fFound = true;
                                break;
                            }
                        }
                    }

                    if (fFound)
                    {
                        if (pass == 1)
                        {
                            CLR_RT_HeapBlock *str = (CLR_RT_HeapBlock *)arrayDst->GetElement(count);

                            NANOCLR_CHECK_HRESULT(
                                CLR_RT_HeapBlock_String::CreateInstance(
                                    *str,
                                    pSrcStart,
                                    (CLR_UINT32)(pSrc - pSrcStart)));

                            pSrcStart = pSrc + 1;
                        }

                        count++;
                        fFound = false;
                    }
                }

                if (pass == 0)
                {
                    CLR_RT_HeapBlock &refTarget = stack.PushValue();

                    NANOCLR_CHECK_HRESULT(
                        CLR_RT_HeapBlock_Array::CreateInstance(refTarget, count, g_CLR_RT_WellKnownTypes.String));

                    arrayDst = refTarget.DereferenceArray();
                }
            }
        }
    }

    NANOCLR_NOCLEANUP();
}

//--//

HRESULT Library_corlib_native_System_String::Concat(CLR_RT_StackFrame &stack, CLR_RT_HeapBlock *array, int num)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock *ptrSrc;
    const char *szTextSrc;
    char *szTextDst = nullptr;
    CLR_UINT32 totLen;
    CLR_UINT32 len;

    totLen = 0;

    for (int i = 0; i < 2; i++)
    {
        ptrSrc = array;

        for (int iStr = 0; iStr < num; iStr++)
        {
            if (ptrSrc->Dereference() != nullptr && ptrSrc->Dereference()->DataType() == DATATYPE_STRING)
            {
                szTextSrc = ptrSrc->RecoverString();

                if (szTextSrc)
                {
                    len = (CLR_UINT32)hal_strlen_s(szTextSrc);

                    if (i == 0)
                    {
                        totLen += len;
                    }
                    else
                    {
                        memcpy(szTextDst, szTextSrc, len);

                        szTextDst += len;
                    }
                }
            }

            ptrSrc++;
        }

        if (i == 0)
        {
            // push return value
            CLR_RT_HeapBlock &blkResult = stack.PushValue();
            CLR_RT_HeapBlock_String *str = CLR_RT_HeapBlock_String::CreateInstance(blkResult, totLen);
            CHECK_ALLOCATION(str);

            szTextDst = (char *)str->StringText();
            szTextDst[totLen] = 0;
        }
    }

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::ConvertToCharArray(
    const char *szText,
    CLR_RT_HeapBlock &ref,
    CLR_RT_HeapBlock_Array *&array,
    int startIndex,
    int length)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_UnicodeHelper uh{};
    int totLength;

    FAULT_ON_NULL(szText);

    uh.SetInputUTF8(szText);

    totLength = uh.CountNumberOfCharacters();
    if (totLength < 0)
        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);

    if (length == -1)
        length = totLength;

    if (CLR_RT_HeapBlock_Array::CheckRange(startIndex, length, totLength) == false)
        NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);

    NANOCLR_CHECK_HRESULT(CLR_RT_HeapBlock_Array::CreateInstance(ref, length, g_CLR_RT_WellKnownTypes.Char));

    array = ref.DereferenceArray();

    uh.m_outputUTF16 = (CLR_UINT16 *)array->GetFirstElement();
    uh.m_outputUTF16_size = array->m_numOfElements;

    //
    // First move to the character, then read it.
    //
    uh.ConvertFromUTF8(startIndex, true);
    uh.ConvertFromUTF8(array->m_numOfElements, false);

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::ConvertToCharArray(
    CLR_RT_StackFrame &stack,
    CLR_RT_HeapBlock &ref,
    CLR_RT_HeapBlock_Array *&array,
    int startIndex,
    int length)
{
    NATIVE_PROFILE_CLR_CORE();
    return ConvertToCharArray(stack.Arg0().RecoverString(), ref, array, startIndex, length);
}

static bool IsFormattedByToString(CLR_RT_HeapBlock &obj)
{
    NanoCLRDataType dt = obj.DataType();

    if (dt == DATATYPE_VALUETYPE)
    {
        CLR_RT_TypeDef_Instance inst{};

        if (!inst.InitializeFromIndex(obj.ObjectCls()))
        {
            return true;
        }

        // boxed DateTime and TimeSpan are stored as I8, only the type tells them apart from a number
        dt = (NanoCLRDataType)inst.target->dataType;
    }

    return dt != DATATYPE_STRING && (dt < DATATYPE_BOOLEAN || dt > DATATYPE_R8);
}

static const char *GetNonFiniteText(CLR_RT_HeapBlock &value)
{
#if !defined(NANOCLR_EMULATED_FLOATINGPOINT)
    CLR_UINT64 bits;
    CLR_UINT64 infinity;
    CLR_UINT64 sign;

    if (value.DataType() == DATATYPE_R4)
    {
        bits = value.NumericByRef().u4;
        infinity = 0x7F800000;
        sign = 0x80000000;
    }
    else if (value.DataType() == DATATYPE_R8)
    {
        bits = (CLR_UINT64)value.NumericByRef().u8;
        infinity = 0x7FF0000000000000ULL;
        sign = 0x8000000000000000ULL;
    }
    else
    {
        return nullptr;
    }

    if ((bits & infinity) == infinity)
    {
        if (bits & ~(infinity | sign))
        {
            return "NaN";
        }

        return (bits & sign) ? "-Infinity" : "Infinity";
    }
#else
    (void)value;
#endif

    return nullptr;
}

static TimeFormatter GetTimeFormatter(CLR_RT_HeapBlock &boxed, CLR_INT64 &ticks)
{
    TimeFormatter formatter = nullptr;

    if (boxed.DataType() == DATATYPE_VALUETYPE)
    {
        CLR_UINT32 cls = boxed.ObjectCls().data;

        if (cls == g_CLR_RT_WellKnownTypes.DateTime.data)
        {
            formatter = FormatDateTime;
        }
        else if (cls == g_CLR_RT_WellKnownTypes.TimeSpan.data)
        {
            formatter = FormatTimeSpan;
        }

        if (formatter != nullptr)
        {
            // both types keep their ticks in field 1
            ticks = (&boxed)[1].NumericByRef().s8;
        }
    }

    return formatter;
}

// CLR_E_RESTART_EXECUTION: managed call pending. S_OK: the text is already in result.
static HRESULT CallToString(
    CLR_RT_StackFrame &stack,
    CLR_RT_HeapBlock &arg,
    const char *formatSpec,
    int formatSpecLength,
    CLR_RT_HeapBlock &result)
{
    NANOCLR_HEADER();

    CLR_RT_TypeDef_Index ownerIndex = g_CLR_RT_WellKnownTypes.Object;
    CLR_RT_TypeDef_Instance owner{};
    CLR_RT_MethodDef_Index mdIndex;
    CLR_RT_MethodDef_Instance md{};
    const CLR_RECORD_METHODDEF *mdR;
    CLR_RT_HeapBlock callArgs[2];
    int numArgs = 0;
    int numMethods;

    callArgs[0].SetObjectReference(nullptr);
    callArgs[1].SetObjectReference(nullptr);
    CLR_RT_ProtectFromGC gc(callArgs[0]);

    mdIndex.Clear();

    if (NANOCLR_INDEX_IS_VALID(g_CLR_RT_WellKnownTypes.IFormattable) &&
        CLR_RT_ExecutionEngine::IsInstanceOf(arg, g_CLR_RT_WellKnownTypes.IFormattable))
    {
        ownerIndex = g_CLR_RT_WellKnownTypes.IFormattable;
        numArgs = 2;
    }

    if (!owner.InitializeFromIndex(ownerIndex))
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_WRONG_TYPE);
    }

    mdR = owner.assembly->GetMethodDef(owner.target->firstMethod);
    numMethods = owner.target->virtualMethodCount + owner.target->instanceMethodCount;

    for (int i = 0; i < numMethods; i++, mdR++)
    {
        if (mdR->argumentsCount == numArgs + 1 && !strcmp(owner.assembly->GetString(mdR->name), "ToString"))
        {
            mdIndex.Set(owner.Assembly(), owner.target->firstMethod + i);
            break;
        }
    }

    if (!NANOCLR_INDEX_IS_VALID(mdIndex) || !md.InitializeFromIndex(mdIndex))
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
    }

#if !CONFIG_NF_FEATURE_SUPPORT_REFLECTION
    if (numArgs == 0)
    {
        CLR_RT_TypeDef_Index cls;
        CLR_RT_MethodDef_Index mdReal;

        NANOCLR_CHECK_HRESULT(CLR_RT_TypeDescriptor::ExtractTypeIndexFromObject(arg, cls));

        if (g_CLR_RT_EventCache.FindVirtualMethod(cls, md, mdReal, nullptr, &arg) && mdReal.data == mdIndex.data)
        {
            char typeName[FORMAT_RESULT_BUFFER_SIZE];
            char *szBuffer = typeName;
            size_t iBuffer = FORMAT_RESULT_BUFFER_SIZE - 1;
            CLR_RT_TypeDescriptor desc{};

            NANOCLR_CHECK_HRESULT(desc.InitializeFromObject(arg));
            NANOCLR_CHECK_HRESULT(
                g_CLR_RT_TypeSystem
                    .BuildTypeName(desc.m_handlerCls, szBuffer, iBuffer, CLR_RT_TypeSystem::TYPENAME_FLAGS_FULL, 0));

            *szBuffer = '\0';

            NANOCLR_SET_AND_LEAVE(CLR_RT_HeapBlock_String::CreateInstance(result, typeName));
        }
    }
#else
    (void)result;
#endif

    if (formatSpecLength > 0 && numArgs > 0)
    {
        NANOCLR_CHECK_HRESULT(CLR_RT_HeapBlock_String::CreateInstance(callArgs[0], formatSpec, formatSpecLength));
    }

    NANOCLR_SET_AND_LEAVE(stack.MakeCall(md, &arg, callArgs, numArgs));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_String::Format___STATIC__STRING__STRING__SZARRAY_OBJECT(CLR_RT_StackFrame &stack)
{
    NANOCLR_HEADER();

    const char *format;
    CLR_RT_HeapBlock_Array *args;
    char *output = nullptr;
    const char *p;
    char negSign[] = "-";
    char decSep[] = ".";

    // Get format string
    format = stack.Arg0().RecoverString();
    FAULT_ON_NULL_ARG(format);

    // Get arguments array
    args = stack.Arg1().DereferenceArray();
    FAULT_ON_NULL_ARG(args);

    // A managed ToString has returned. m_customState is the number (from 1) of the item it was called for, and the
    // array at the bottom of the eval stack keeps the text of each item.
    if (stack.m_customState != 0)
    {
        CLR_RT_HeapBlock_Array *texts = stack.m_evalStack[0].DereferenceArray();
        CLR_RT_HeapBlock *text = (CLR_RT_HeapBlock *)texts->GetElement(stack.m_customState - 1);

        if (text->Dereference() == nullptr)
        {
            if (stack.TopValue().Dereference() != nullptr)
            {
                text->SetObjectReference(stack.TopValue().Dereference());
            }
            else
            {
                NANOCLR_CHECK_HRESULT(CLR_RT_HeapBlock_String::CreateInstance(*text, ""));
            }
        }

        stack.PopValue();
        stack.m_customState = 0;
    }

    // loop twice: first to calculate length, second to format
    for (int pass = 0; pass < 2; pass++)
    {
        int length = 0;
        int item = 0;
        p = format;

        while (*p)
        {
            if (*p == '{')
            {
                if (p[1] == '{')
                {
                    // Escaped brace
                    if (pass == 1)
                    {
                        output[length] = '{';
                    }

                    length++;
                    p += 2;

                    continue;
                }

                // Parse placeholder
                // Skip '{'
                p++;

                // Parse index
                int index = 0;
                bool hasIndex = false;
                while (*p >= '0' && *p <= '9')
                {
                    index = index * 10 + (*p - '0');
                    hasIndex = true;
                    p++;
                }

                if (!hasIndex)
                {
                    NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_PARAMETER);
                }

                if (index < 0 || index >= (int)args->m_numOfElements)
                {
                    NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);
                }

                // Parse optional alignment
                int alignment = 0;
                if (*p == ',')
                {
                    // Skip ','
                    p++;
                    bool negative = false;

                    if (*p == '-')
                    {
                        negative = true;
                        p++;
                    }

                    bool hasAlignmentDigits = false;
                    while (*p >= '0' && *p <= '9')
                    {
                        alignment = alignment * 10 + (*p - '0');
                        hasAlignmentDigits = true;
                        p++;
                    }

                    if (!hasAlignmentDigits)
                    {
                        NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_PARAMETER);
                    }

                    if (negative)
                    {
                        alignment = -alignment;
                    }
                }

                // Parse optional format specifier
                const char *formatSpecStart = nullptr;
                int formatSpecLength = 0;
                if (*p == ':')
                {
                    // Skip ':'
                    p++;
                    formatSpecStart = p;

                    while (*p && *p != '}')
                    {
                        p++;
                    }

                    formatSpecLength = (int)(p - formatSpecStart);

                    if (formatSpecLength == 0)
                    {
                        NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_PARAMETER);
                    }
                }

                if (*p != '}')
                {
                    NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_PARAMETER);
                }

                // Skip '}'
                p++;

                // Get and process the argument
                CLR_RT_HeapBlock *arg = (CLR_RT_HeapBlock *)args->GetElement(index);
                CLR_RT_HeapBlock *deref = arg->Dereference();

                if (deref == nullptr)
                {
                    // this is a NULL object, get the argument itself
                    deref = arg;
                }

                CLR_INT64 ticks = 0;
                int timeLength = 0;
                TimeFormatter formatTime = GetTimeFormatter(*deref, ticks);

                if (formatTime != nullptr)
                {
                    NANOCLR_CHECK_HRESULT(formatTime(ticks, formatSpecStart, formatSpecLength, nullptr, timeLength));
                }
                else if (deref != arg && IsFormattedByToString(*deref))
                {
                    if (stack.TopValuePosition() == 0)
                    {
                        stack.PushValueAndClear();
                    }

                    CLR_RT_HeapBlock &texts = stack.m_evalStack[0];

                    if (texts.Dereference() == nullptr)
                    {
                        int maxItems = 0;

                        for (const char *c = format; *c; c++)
                        {
                            if (*c == '{')
                            {
                                maxItems++;
                            }
                        }

                        NANOCLR_CHECK_HRESULT(
                            CLR_RT_HeapBlock_Array::CreateInstance(texts, maxItems, g_CLR_RT_WellKnownTypes.String));
                    }

                    CLR_RT_HeapBlock *text = (CLR_RT_HeapBlock *)texts.DereferenceArray()->GetElement(item);

                    if (text->Dereference() == nullptr)
                    {
                        hr = CallToString(stack, *arg, formatSpecStart, formatSpecLength, *text);

                        if (hr == CLR_E_RESTART_EXECUTION)
                        {
                            stack.m_customState = item + 1;
                        }

                        NANOCLR_CHECK_HRESULT(hr);
                    }

                    deref = text->Dereference();
                }
                else if (deref->DataType() == DATATYPE_VALUETYPE)
                {
                    deref = arg->FixBoxingReference();
                }

                item++;

                NanoCLRDataType dt = deref->DataType();

                if (pass == 0)
                {
                    // Pass 0: Calculate length
                    int argLength = timeLength;

                    if (dt == DATATYPE_STRING)
                    {
                        const char *str = deref->StringText();
                        argLength = str ? (int)hal_strlen_s(str) : 0;
                    }
                    else if (dt == DATATYPE_BOOLEAN)
                    {
                        // "False" is 5 chars
                        argLength = 5;
                    }
                    else if (dt == DATATYPE_CHAR)
                    {
                        // single char, up to 4 bytes in UTF-8
                        argLength = 4;
                    }
                    else if (dt >= DATATYPE_I1 && dt <= DATATYPE_R8)
                    {
                        // Conservative estimate
                        argLength = FORMAT_RESULT_BUFFER_SIZE / 2;
                    }

                    // Account for alignment
                    int absAlignment = (alignment < 0) ? -alignment : alignment;
                    if (absAlignment > argLength)
                    {
                        argLength = absAlignment;
                    }

                    length += argLength;
                }
                else
                {
                    // Pass 1: Format the argument
                    char argBuffer[FORMAT_RESULT_BUFFER_SIZE] = {0};
                    const char *argStr = nullptr;

                    if (dt == DATATYPE_STRING)
                    {
                        argStr = deref->StringText();
                        if (!argStr)
                        {
                            argStr = "";
                        }
                    }

                    if (argStr == nullptr && formatTime == nullptr)
                    {
                        if (dt == DATATYPE_BOOLEAN)
                        {
                            argStr = deref->NumericByRef().u1 ? "True" : "False";
                        }
                        else if (dt == DATATYPE_CHAR)
                        {
                            CLR_UINT16 ch = deref->NumericByRef().u2;
                            CLR_RT_UnicodeHelper uh{};
                            uh.m_outputUTF8 = (CLR_UINT8 *)argBuffer;
                            uh.m_outputUTF8_size = FORMAT_RESULT_BUFFER_SIZE - 1;
                            uh.m_inputUTF16 = &ch;
                            uh.ConvertToUTF8(1, false);
                            int chLen = (int)((CLR_UINT8 *)uh.m_outputUTF8 - (CLR_UINT8 *)argBuffer);
                            argBuffer[chLen] = '\0';
                            argStr = argBuffer;
                        }
                        else if ((argStr = GetNonFiniteText(*deref)) != nullptr)
                        {
                        }
                        else if (dt >= DATATYPE_I1 && dt <= DATATYPE_R8)
                        {
                            bool isInteger = (dt >= DATATYPE_I1 && dt <= DATATYPE_U8);
                            int len = -1;

                            if (formatSpecLength > 0)
                            {
                                char formatSpec[64] = {0};

                                if (formatSpecLength >= (int)sizeof(formatSpec))
                                {
                                    NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_PARAMETER);
                                }

                                memcpy(formatSpec, formatSpecStart, formatSpecLength);

                                char fmtChar;
                                int precision;

                                if (Library_corlib_native_System_Number::GetFormatSpec(
                                        formatSpec,
                                        isInteger,
                                        &fmtChar,
                                        &precision))
                                {
                                    switch (fmtChar)
                                    {
                                        case 'g':
                                        case 'G':
                                            len = Library_corlib_native_System_Number::Format_G(
                                                argBuffer,
                                                deref,
                                                fmtChar,
                                                precision,
                                                negSign,
                                                decSep);
                                            break;

                                        case 'x':
                                        case 'X':
                                            len = Library_corlib_native_System_Number::Format_X(
                                                argBuffer,
                                                deref,
                                                fmtChar,
                                                precision);
                                            break;

                                        case 'f':
                                        case 'F':
                                            len = Library_corlib_native_System_Number::Format_F(
                                                argBuffer,
                                                deref,
                                                precision,
                                                negSign,
                                                decSep);
                                            break;

                                        case 'n':
                                        case 'N':
                                            // N format is like F but with thousands separators
                                            len = Library_corlib_native_System_Number::Format_F(
                                                argBuffer,
                                                deref,
                                                precision,
                                                negSign,
                                                decSep);

                                            if (len > 0)
                                            {
                                                // Insert thousands separators into the integer part.
                                                // Strategy: build result in tempBuffer, then copy back.
                                                char tempBuffer[FORMAT_RESULT_BUFFER_SIZE] = {0};
                                                int srcIdx = 0;
                                                int dstIdx = 0;

                                                argBuffer[len] = '\0';

                                                // Preserve leading negative sign
                                                if (argBuffer[srcIdx] == '-')
                                                {
                                                    tempBuffer[dstIdx++] = argBuffer[srcIdx++];
                                                }

                                                // Locate end of integer part (decimal point or end of string)
                                                int intEnd = srcIdx;
                                                while (intEnd < len && argBuffer[intEnd] != '.')
                                                {
                                                    intEnd++;
                                                }

                                                // Copy integer digits, inserting ',' every 3 digits from the right
                                                for (int i = srcIdx; i < intEnd; i++)
                                                {
                                                    if (i > srcIdx && (intEnd - i) % 3 == 0)
                                                    {
                                                        tempBuffer[dstIdx++] = ',';
                                                    }
                                                    tempBuffer[dstIdx++] = argBuffer[i];
                                                }

                                                // Copy decimal part (decimal point and fractional digits)
                                                while (intEnd < len)
                                                {
                                                    tempBuffer[dstIdx++] = argBuffer[intEnd++];
                                                }

                                                tempBuffer[dstIdx] = '\0';
                                                memcpy(argBuffer, tempBuffer, dstIdx + 1);
                                                len = dstIdx;
                                            }
                                            break;

                                        case 'd':
                                        case 'D':
                                            len = Library_corlib_native_System_Number::Format_D(
                                                argBuffer,
                                                deref,
                                                precision,
                                                negSign,
                                                decSep);
                                            break;

                                        case 'e':
                                        case 'E':
                                            len = Library_corlib_native_System_Number::Format_E(
                                                argBuffer,
                                                deref,
                                                precision,
                                                fmtChar);
                                            break;
                                    }
                                }
                            }
                            else
                            {
                                len = Library_corlib_native_System_Number::Format_G(
                                    argBuffer,
                                    deref,
                                    'G',
                                    -1,
                                    negSign,
                                    decSep);
                            }

                            if (len > 0)
                            {
                                argBuffer[len] = '\0';
                                argStr = argBuffer;
                            }
                            else
                            {
                                argStr = "";
                            }
                        }
                        else
                        {
                            // null argument
                            argStr = "";
                        }
                    }

                    // apply alignment and write to output
                    int argLen = formatTime != nullptr ? timeLength : (int)hal_strlen_s(argStr);

                    int absAlignment = (alignment < 0) ? -alignment : alignment;
                    int padding = absAlignment > argLen ? absAlignment - argLen : 0;

                    // Right align - pad left
                    if (alignment > 0)
                    {
                        for (int i = 0; i < padding; i++)
                        {
                            output[length++] = ' ';
                        }
                    }

                    if (formatTime != nullptr)
                    {
                        NANOCLR_CHECK_HRESULT(
                            formatTime(ticks, formatSpecStart, formatSpecLength, &output[length], argLen));
                    }
                    else
                    {
                        memcpy(&output[length], argStr, argLen);
                    }

                    length += argLen;

                    // Left align - pad right
                    if (alignment < 0)
                    {
                        for (int i = 0; i < padding; i++)
                        {
                            output[length++] = ' ';
                        }
                    }
                }
            }
            else if (*p == '}')
            {
                if (p[1] == '}')
                {
                    // Escaped brace
                    if (pass == 1)
                    {
                        output[length] = '}';
                    }

                    length++;
                    p += 2;
                    continue;
                }
                else
                {
                    NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_PARAMETER);
                }
            }
            else
            {
                // Regular character
                if (pass == 1)
                {
                    output[length] = *p;
                }

                length++;
                p++;
            }
        }

        if (pass == 0)
        {
            // after pass 0: allocate string and get pointer
            CLR_RT_HeapBlock &blkResult = stack.PushValueAndClear();
            CLR_RT_HeapBlock_String *str = CLR_RT_HeapBlock_String::CreateInstance(blkResult, length);
            CHECK_ALLOCATION(str);
            output = (char *)str->StringText();
        }
        else
        {
            // after pass 1: null terminate the string
            output[length] = '\0';
        }
    }

    NANOCLR_NOCLEANUP();
}
