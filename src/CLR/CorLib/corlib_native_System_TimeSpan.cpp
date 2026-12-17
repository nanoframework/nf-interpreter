//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//
#include "CorLib.h"

#define MAX_TIMESPAN_MILLISECONDS 922337203685477LL
#define MAX_TIMESPAN_DAYS         10675199

HRESULT FormatTimeSpan(CLR_INT64 ticks, const char *format, int formatLength, char *dest, int &length)
{
    NANOCLR_HEADER();

    if (formatLength > 1 || (formatLength == 1 && *format != 'c' && *format != 't' && *format != 'T'))
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_NOT_SUPPORTED);
    }

    length = HAL_Time_TimeSpanToStringEx(ticks, dest);

    NANOCLR_NOCLEANUP();
}

// [-]d or [-][d.]hh:mm[:ss[.fffffff]]
static HRESULT ParseTimeSpan(const char *p, CLR_INT64 &ticks)
{
    NANOCLR_HEADER();

    CLR_UINT32 days = 0;
    CLR_UINT32 hours = 0;
    CLR_UINT32 minutes = 0;
    CLR_UINT32 seconds = 0;
    CLR_UINT32 fraction = 0;
    CLR_UINT32 first;
    CLR_UINT64 magnitude;
    int fractionDigits = 0;
    bool negative = false;
    bool hasDays = false;
    bool hasSeconds = false;

    SkipWhiteSpace(p);

    if (*p == '-')
    {
        negative = true;
        p++;
    }

    if (ReadNumber(p, first) == 0)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_FORMAT_EXCEPTION);
    }

    if (*p == '.')
    {
        p++;
        days = first;
        hasDays = true;

        if (ReadNumber(p, hours) == 0 || *p != ':')
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_FORMAT_EXCEPTION);
        }
    }
    else if (*p == ':')
    {
        hours = first;
    }
    else
    {
        days = first;
    }

    if (*p == ':')
    {
        p++;

        if (ReadNumber(p, minutes) == 0)
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_FORMAT_EXCEPTION);
        }

        if (*p == ':')
        {
            p++;
            hasSeconds = true;

            if (ReadNumber(p, seconds) == 0)
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_FORMAT_EXCEPTION);
            }

            if (*p == '.')
            {
                p++;
                fractionDigits = ReadFraction(p, fraction);

                if (fractionDigits == 0)
                {
                    NANOCLR_SET_AND_LEAVE(CLR_E_FORMAT_EXCEPTION);
                }
            }
        }
    }

    SkipWhiteSpace(p);

    if (*p != '\0')
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_FORMAT_EXCEPTION);
    }

    // .NET reads this one as d:hh:mm, which isn't supported
    if (!hasDays && hasSeconds && hours > 23 && minutes <= 23 && seconds <= 59)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_FORMAT_EXCEPTION);
    }

    if (days > MAX_TIMESPAN_DAYS || hours > 23 || minutes > 59 || seconds > 59 || fractionDigits > 7)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_OVERFLOW);
    }

    magnitude = ((CLR_UINT64)days * TIME_CONVERSION__ONEDAY + hours * TIME_CONVERSION__ONEHOUR +
                 minutes * TIME_CONVERSION__ONEMINUTE + seconds) *
                    TIME_CONVERSION__TO_SECONDS +
                fraction;

    // Int64.MinValue has one tick more than Int64.MaxValue
    if (magnitude > 0x7FFFFFFFFFFFFFFFULL + (negative ? 1 : 0))
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_OVERFLOW);
    }

    ticks = (CLR_INT64)(negative ? 0 - magnitude : magnitude);

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_TimeSpan::
    NativeParse___STATIC__VOID__STRING__BOOLEAN__BYREF_BOOLEAN__BYREF_SystemTimeSpan(CLR_RT_StackFrame &stack)
{
    return NativeParse(stack, ParseTimeSpan, GetValuePtr(stack.Arg3()));
}

HRESULT Library_corlib_native_System_TimeSpan::Equals___BOOLEAN__OBJECT(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return SetResult_Equals(stack, GetValuePtr(stack), g_CLR_RT_WellKnownTypes.TimeSpan, -1);
}

HRESULT Library_corlib_native_System_TimeSpan::ToString___STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return SetResult_Formatted(stack, FormatTimeSpan, GetValuePtr(stack), false);
}

HRESULT Library_corlib_native_System_TimeSpan::ToString___STRING__STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return SetResult_Formatted(stack, FormatTimeSpan, GetValuePtr(stack), true);
}

HRESULT Library_corlib_native_System_TimeSpan::_ctor___VOID__I4__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return ConstructTimeSpan(stack, 3);
}

HRESULT Library_corlib_native_System_TimeSpan::_ctor___VOID__I4__I4__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return ConstructTimeSpan(stack, 4);
}

HRESULT Library_corlib_native_System_TimeSpan::_ctor___VOID__I4__I4__I4__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return ConstructTimeSpan(stack, 5);
}

// (hours, minutes, seconds), (days, hours, minutes, seconds) or (days, hours, minutes, seconds, milliseconds)
HRESULT Library_corlib_native_System_TimeSpan::ConstructTimeSpan(CLR_RT_StackFrame &stack, int argCount)
{
    NANOCLR_HEADER();

    static const CLR_INT32 c_Multipliers[] =
        {TIME_CONVERSION__ONEDAY, TIME_CONVERSION__ONEHOUR, TIME_CONVERSION__ONEMINUTE, 1};

    CLR_RT_HeapBlock *pArgs = &stack.Arg1();
    CLR_INT64 milliseconds = 0;
    int first = argCount == 3 ? 1 : 0;

    CLR_INT64 *val = GetValuePtr(stack);
    FAULT_ON_NULL(val);

    for (int i = 0; i < 4 - first; i++)
    {
        milliseconds += (CLR_INT64)pArgs[i].NumericByRef().s4 * c_Multipliers[first + i];
    }

    milliseconds *= 1000;

    if (argCount == 5)
    {
        milliseconds += pArgs[4].NumericByRef().s4;
    }

    if (milliseconds > MAX_TIMESPAN_MILLISECONDS || milliseconds < -MAX_TIMESPAN_MILLISECONDS)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);
    }

    *val = milliseconds * TIME_CONVERSION__TICKUNITS;

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_TimeSpan::CompareTo___I4__OBJECT(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    if (stack.Arg1().Dereference())
    {
        if (!IsBoxedValueType(stack.Arg1(), g_CLR_RT_WellKnownTypes.TimeSpan))
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_PARAMETER);
        }

        NANOCLR_SET_AND_LEAVE(Compare___STATIC__I4__SystemTimeSpan__SystemTimeSpan(stack));
    }

    stack.SetResult_I4(1);

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_TimeSpan::Compare___STATIC__I4__SystemTimeSpan__SystemTimeSpan(
    CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_INT64 const *pLeft;
    CLR_INT64 const *pRight;
    CLR_RT_HeapBlock resLeft{};
    CLR_RT_HeapBlock resRight{};

    pLeft = Library_corlib_native_System_TimeSpan::GetValuePtr(stack);
    FAULT_ON_NULL(pLeft);

    pRight = Library_corlib_native_System_TimeSpan::GetValuePtr(stack.Arg1());
    FAULT_ON_NULL(pRight);

    resLeft.SetInteger(*pLeft);
    resRight.SetInteger(*pRight);

    stack.SetResult_I4(CLR_RT_HeapBlock::Compare_Signed_Values(resLeft, resRight));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_TimeSpan::Equals___STATIC__BOOLEAN__SystemTimeSpan__SystemTimeSpan(
    CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_CHECK_HRESULT(Compare___STATIC__I4__SystemTimeSpan__SystemTimeSpan(stack));

    stack.ConvertResultToBoolean();

    NANOCLR_NOCLEANUP();
}

//--//

CLR_INT64 *Library_corlib_native_System_TimeSpan::NewObject(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &ref = stack.PushValue();

    ref.SetDataId(CLR_RT_HEAPBLOCK_RAW_ID(DATATYPE_TIMESPAN, 0, 1));
    ref.ClearData();

    return (CLR_INT64 *)&ref.NumericByRef().s8;
}

CLR_INT64 *Library_corlib_native_System_TimeSpan::GetValuePtr(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return GetValuePtr(stack.Arg0());
}

CLR_INT64 *Library_corlib_native_System_TimeSpan::GetValuePtr(CLR_RT_HeapBlock &ref)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock *obj = &ref;
    NanoCLRDataType dt = obj->DataType();

    if (dt == DATATYPE_OBJECT || dt == DATATYPE_BYREF)
    {
        obj = obj->Dereference();

        if (!obj)
        {
            return nullptr;
        }

        dt = obj->DataType();
    }

    if (dt == DATATYPE_TIMESPAN)
    {
        return (CLR_INT64 *)&obj->NumericByRef().s8;
    }

    if (dt == DATATYPE_I8)
    {
        return (CLR_INT64 *)&obj->NumericByRef().s8;
    }

    if (dt == DATATYPE_VALUETYPE && obj->ObjectCls().data == g_CLR_RT_WellKnownTypes.TimeSpan.data)
    {
        return (CLR_INT64 *)&obj[FIELD___ticks].NumericByRef().s8;
    }

    return nullptr;
}
