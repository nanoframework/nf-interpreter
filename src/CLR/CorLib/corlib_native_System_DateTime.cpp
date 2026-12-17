//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//

#include "CorLib.h"
#include <nanoCLR_Interop.h>

///////////////////////////////////////////////////////////////////////
// !!! KEEP IN SYNC WITH DateTime.DateTimePart (in managed code) !!! //
///////////////////////////////////////////////////////////////////////
enum DateTimePart
{
    DateTimePart_Year,
    DateTimePart_Month,
    DateTimePart_Day,
    DateTimePart_DayOfWeek,
    DateTimePart_DayOfYear,
    DateTimePart_Hour,
    DateTimePart_Minute,
    DateTimePart_Second,
    DateTimePart_Millisecond
};

////////////////////////////////////////////////////////////////////
// !!! KEEP IN SYNC WITH DateTime._UTCMask (in managed code)  !!! //
// !!! KEEP IN SYNC WITH DateTime._tickMask (in managed code) !!! //
////////////////////////////////////////////////////////////////////
CLR_INT64 s_UTCMask = ULONGLONGCONSTANT(0x8000000000000000);
CLR_INT64 s_TickMask = ULONGLONGCONSTANT(0x7FFFFFFFFFFFFFFF);

// 3000-12-31 23:59:59.9999999, as ticks since 1601
#define MAX_DATETIME_TICKS 441796895999999999LL

static const char c_DayNames[7][10] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};

static const char c_MonthNames[12][10] = {
    "January",
    "February",
    "March",
    "April",
    "May",
    "June",
    "July",
    "August",
    "September",
    "October",
    "November",
    "December"};

// standard formats of the invariant culture, for a UTC value
static const char c_Patterns[] = "dddd, dd MMMM yyyy HH:mm:ss"
                                 "MM/dd/yyyy HH:mm:ss"
                                 "yyyy-MM-ddTHH:mm:ss.fffffffZ"
                                 "yyyy-MM-dd HH:mm:ssZ"
                                 "ddd, dd MMM yyyy HH:mm:ss 'GMT'"
                                 "MMMM dd"
                                 "yyyy MMMM";

static const char c_StandardFormats[] = "dDfFUgGmMoOrRstTuyY";

// offset and length in c_Patterns, for each of c_StandardFormats
static const CLR_UINT8 c_StandardPatterns[][2] = {
    {27, 10},
    {0, 18},
    {0, 24},
    {0, 27},
    {0, 27},
    {27, 16},
    {27, 19},
    {125, 7},
    {125, 7},
    {46, 28},
    {46, 28},
    {94, 31},
    {94, 31},
    {46, 19},
    {19, 5},
    {19, 8},
    {74, 20},
    {132, 9},
    {132, 9}};

HRESULT FormatDateTime(CLR_INT64 ticks, const char *format, int formatLength, char *dest, int &length)
{
    NANOCLR_HEADER();

    nanoTextWriter writer = {dest, 0};
    SYSTEMTIME st;

    ticks &= s_TickMask;

    if (formatLength == 0)
    {
        format = "G";
        formatLength = 1;
    }

    if (formatLength == 1)
    {
        const char *standard = *format != '\0' ? strchr(c_StandardFormats, *format) : nullptr;

        if (standard == nullptr)
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_FORMAT_EXCEPTION);
        }

        const CLR_UINT8 *pattern = c_StandardPatterns[standard - c_StandardFormats];

        format = c_Patterns + pattern[0];
        formatLength = pattern[1];
    }

    HAL_Time_ToSystemTime(ticks, &st);

    for (int i = 0; i < formatLength;)
    {
        char token = format[i];
        int end = formatLength;
        int count = 1;

        if (token == '%')
        {
            // the next character, and only that one, is a custom format
            if (i + 1 >= formatLength || format[i + 1] == '%')
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_FORMAT_EXCEPTION);
            }

            token = format[++i];
            end = i + 1;
        }

        while (i + count < end && format[i + count] == token)
        {
            count++;
        }

        int digits = count > 1 ? 2 : 1;
        CLR_UINT32 number;

        if (token == 'h')
        {
            number = (st.wHour + 11) % 12 + 1;
        }
        else if (token == 'H')
        {
            number = st.wHour;
        }
        else if (token == 'm')
        {
            number = st.wMinute;
        }
        else if (token == 's')
        {
            number = st.wSecond;
        }
        else if ((token == 'd' || token == 'M') && count > 2)
        {
            const char *name = token == 'd' ? c_DayNames[st.wDayOfWeek] : c_MonthNames[st.wMonth - 1];

            for (int n = 0; name[n] != '\0' && !(count == 3 && n == 3); n++)
            {
                writer.Write(name[n]);
            }

            i += count;
            continue;
        }
        else if (token == 'd')
        {
            number = st.wDay;
        }
        else if (token == 'M')
        {
            number = st.wMonth;
        }
        else if (token == 'y')
        {
            number = count <= 2 ? st.wYear % 100 : st.wYear;
            digits = count;
        }
        else if (token == 'f')
        {
            if (count > 7)
            {
                NANOCLR_SET_AND_LEAVE(CLR_E_FORMAT_EXCEPTION);
            }

            number = st.wMilliseconds * TIME_CONVERSION__TICKUNITS + (CLR_UINT32)(ticks % TIME_CONVERSION__TICKUNITS);

            for (digits = 7; digits > count; digits--)
            {
                number /= 10;
            }
        }
        else
        {
            if (token == 't')
            {
                writer.Write(st.wHour < 12 ? 'A' : 'P');

                if (count > 1)
                {
                    writer.Write('M');
                }
            }
            else if (token == '\'' || token == '"')
            {
                for (count = 1;; count++)
                {
                    if (i + count >= end)
                    {
                        NANOCLR_SET_AND_LEAVE(CLR_E_FORMAT_EXCEPTION);
                    }

                    char quoted = format[i + count];

                    if (quoted == token)
                    {
                        break;
                    }

                    if (quoted == '\\')
                    {
                        if (i + ++count >= end)
                        {
                            NANOCLR_SET_AND_LEAVE(CLR_E_FORMAT_EXCEPTION);
                        }

                        quoted = format[i + count];
                    }

                    writer.Write(quoted);
                }

                count++;
            }
            else if (token == '\\')
            {
                if (i + 1 >= end)
                {
                    NANOCLR_SET_AND_LEAVE(CLR_E_FORMAT_EXCEPTION);
                }

                writer.Write(format[i + 1]);
                count = 2;
            }
            else if (token == 'F' || token == 'K' || token == 'z' || token == 'g')
            {
                // .NET tokens that aren't supported
                NANOCLR_SET_AND_LEAVE(CLR_E_FORMAT_EXCEPTION);
            }
            else
            {
                writer.Write(token);
                count = 1;
            }

            i += count;
            continue;
        }

        writer.Write(number, digits);

        i += count;
    }

    length = writer.m_length;

    NANOCLR_NOCLEANUP();
}

HRESULT SetResult_Formatted(CLR_RT_StackFrame &stack, TimeFormatter formatter, const CLR_INT64 *value, bool hasFormat)
{
    NANOCLR_HEADER();

    const char *format = hasFormat ? stack.Arg1().RecoverString() : nullptr;
    int formatLength = format ? (int)hal_strlen_s(format) : 0;
    int length = 0;
    CLR_INT64 ticks;
    CLR_RT_HeapBlock_String *str;

    FAULT_ON_NULL(value);
    ticks = *value;

    NANOCLR_CHECK_HRESULT(formatter(ticks, format, formatLength, nullptr, length));

    str = CLR_RT_HeapBlock_String::CreateInstance(stack.PushValueAndClear(), length);
    CHECK_ALLOCATION(str);

    NANOCLR_CHECK_HRESULT(formatter(ticks, format, formatLength, (char *)str->StringText(), length));

    NANOCLR_NOCLEANUP();
}

bool IsBoxedValueType(CLR_RT_HeapBlock &ref, const CLR_RT_TypeDef_Index &type)
{
    CLR_RT_HeapBlock *boxed = ref.Dereference();

    return boxed != nullptr && boxed->DataType() == DATATYPE_VALUETYPE && boxed->ObjectCls().data == type.data;
}

//--//

void SkipWhiteSpace(const char *&p)
{
    while (*p == ' ' || (*p >= '\t' && *p <= '\r'))
    {
        p++;
    }
}

// returns the number of digits, the value saturates
int ReadNumber(const char *&p, CLR_UINT32 &value)
{
    int count = 0;

    value = 0;

    for (; *p >= '0' && *p <= '9'; p++, count++)
    {
        CLR_UINT32 digit = *p - '0';

        value = value > (0xFFFFFFFF - digit) / 10 ? 0xFFFFFFFF : value * 10 + digit;
    }

    return count;
}

// digits after the decimal point, returns their number, ticks takes the first 7
int ReadFraction(const char *&p, CLR_UINT32 &ticks)
{
    int count = 0;
    CLR_UINT32 scale = TIME_CONVERSION__TO_SECONDS / 10;

    ticks = 0;

    for (; *p >= '0' && *p <= '9'; p++, count++)
    {
        ticks += (*p - '0') * scale;
        scale /= 10;
    }

    return count;
}

// ASCII case insensitive, text has only letters
static bool ReadText(const char *&p, const char *text, int length)
{
    for (int i = 0; i < length; i++)
    {
        if ((p[i] | 0x20) != (text[i] | 0x20))
        {
            return false;
        }
    }

    p += length;

    return true;
}

static bool ReadChar(const char *&p, char c)
{
    if (*p != c)
    {
        return false;
    }

    p++;

    return true;
}

// a number with exactly this many digits, followed by the separator when there is one
static bool ReadField(const char *&p, int digits, unsigned short &field, char separator = '\0')
{
    CLR_UINT32 value;

    if (ReadNumber(p, value) != digits)
    {
        return false;
    }

    field = (unsigned short)value;

    return separator == '\0' || ReadChar(p, separator);
}

// HH:mm[:ss]
static bool ReadTime(const char *&p, SYSTEMTIME &st, bool secondsRequired, bool &hasSeconds)
{
    hasSeconds = false;

    if (!ReadField(p, 2, st.wHour, ':') || !ReadField(p, 2, st.wMinute))
    {
        return false;
    }

    if (ReadChar(p, ':'))
    {
        hasSeconds = true;

        return ReadField(p, 2, st.wSecond);
    }

    return !secondsRequired;
}

// ddd, dd MMM yyyy HH:mm:ss GMT
static bool ParseRfc1123(const char *&p, SYSTEMTIME &st, int &dayOfWeek)
{
    bool hasSeconds;

    for (dayOfWeek = 0; dayOfWeek < 7 && !ReadText(p, c_DayNames[dayOfWeek], 3); dayOfWeek++)
    {
    }

    if (dayOfWeek == 7 || !ReadChar(p, ',') || !ReadChar(p, ' ') || !ReadField(p, 2, st.wDay, ' '))
    {
        return false;
    }

    for (st.wMonth = 1; st.wMonth <= 12 && !ReadText(p, c_MonthNames[st.wMonth - 1], 3); st.wMonth++)
    {
    }

    return st.wMonth <= 12 && ReadChar(p, ' ') && ReadField(p, 4, st.wYear, ' ') && ReadTime(p, st, true, hasSeconds) &&
           ReadChar(p, ' ') && ReadText(p, "GMT", 3);
}

// yyyy-MM-dd[(T| )HH:mm[:ss[.fffffff]][Z|(+|-)HH:mm]], from the month on
static bool ParseIso8601(const char *&p, SYSTEMTIME &st, CLR_UINT32 &fraction, int &offsetMinutes)
{
    bool hasSeconds;

    if (!ReadField(p, 2, st.wMonth, '-') || !ReadField(p, 2, st.wDay))
    {
        return false;
    }

    // a space not followed by a digit is trailing white space
    if (!(*p == 'T' || *p == 't' || (*p == ' ' && p[1] >= '0' && p[1] <= '9')))
    {
        return true;
    }

    p++;

    if (!ReadTime(p, st, false, hasSeconds))
    {
        return false;
    }

    if (hasSeconds && ReadChar(p, '.'))
    {
        int digits = ReadFraction(p, fraction);

        if (digits == 0 || digits > 7)
        {
            return false;
        }
    }

    if (*p == 'Z' || *p == 'z')
    {
        p++;
    }
    else if (*p == '+' || *p == '-')
    {
        bool negative = *p++ == '-';
        unsigned short hours;
        unsigned short minutes;

        if (!ReadField(p, 2, hours, ':') || !ReadField(p, 2, minutes) || minutes > 59 || hours * 60 + minutes > 14 * 60)
        {
            return false;
        }

        offsetMinutes = hours * 60 + minutes;

        if (negative)
        {
            offsetMinutes = -offsetMinutes;
        }
    }

    return true;
}

static bool IsValidCalendar(const SYSTEMTIME &st)
{
    signed int daysInMonth;

    if (st.wMonth < 1 || st.wMonth > 12 || st.wDay < 1 || st.wHour > 23 || st.wMinute > 59 || st.wSecond > 59 ||
        st.wMilliseconds > 999)
    {
        return false;
    }

    HAL_Time_DaysInMonth(st.wYear, st.wMonth, &daysInMonth);

    return st.wDay <= daysInMonth;
}

// The accepted formats are a subset of the ones .NET accepts with the invariant culture, the result is UTC.
static bool TryParseDateTime(const char *p, CLR_INT64 &ticks)
{
    SYSTEMTIME st;
    CLR_UINT32 fraction = 0;
    CLR_UINT32 first;
    int offsetMinutes = 0;
    int dayOfWeek = -1;
    bool hasSeconds;

    NANOCLR_CLEAR(st);
    SkipWhiteSpace(p);

    if (*p < '0' || *p > '9')
    {
        if (!ParseRfc1123(p, st, dayOfWeek))
        {
            return false;
        }
    }
    else
    {
        int digits = ReadNumber(p, first);

        if (digits == 4 && ReadChar(p, '-'))
        {
            st.wYear = (unsigned short)first;

            if (!ParseIso8601(p, st, fraction, offsetMinutes))
            {
                return false;
            }
        }
        else if (digits == 2 && ReadChar(p, '/'))
        {
            // MM/dd/yyyy [HH:mm:ss]
            st.wMonth = (unsigned short)first;

            if (!ReadField(p, 2, st.wDay, '/') || !ReadField(p, 4, st.wYear))
            {
                return false;
            }

            if (*p == ' ' && p[1] >= '0' && p[1] <= '9')
            {
                p++;

                if (!ReadTime(p, st, true, hasSeconds))
                {
                    return false;
                }
            }
        }
        else
        {
            return false;
        }
    }

    SkipWhiteSpace(p);

    if (*p != '\0' || !IsValidCalendar(st))
    {
        return false;
    }

    CLR_INT64 value = (CLR_INT64)HAL_Time_ConvertFromSystemTimeWithTicks(&st, fraction);

    value -= (CLR_INT64)offsetMinutes * TIME_CONVERSION__ONEMINUTE * TIME_CONVERSION__TO_SECONDS;

    // the range applies to the UTC value, the local year can be just outside of it
    if (value < 0 || value > MAX_DATETIME_TICKS)
    {
        return false;
    }

    // only RFC 1123 has a weekday, and it has no offset
    if (dayOfWeek >= 0)
    {
        SYSTEMTIME check;

        HAL_Time_ToSystemTime(value, &check);

        if (check.wDayOfWeek != dayOfWeek)
        {
            return false;
        }
    }

    ticks = value | s_UTCMask;

    return true;
}

HRESULT ParseDateTime(const char *p, CLR_INT64 &ticks)
{
    return TryParseDateTime(p, ticks) ? S_OK : CLR_E_FORMAT_EXCEPTION;
}

HRESULT NativeParse(CLR_RT_StackFrame &stack, TimeParser parser, CLR_INT64 *result)
{
    NANOCLR_HEADER();

    const char *str = stack.Arg0().RecoverString();

    FAULT_ON_NULL(result);
    *result = 0;

    FAULT_ON_NULL_ARG(str);

    NANOCLR_CHECK_HRESULT(parser(str, *result));

    NANOCLR_CLEANUP();

    stack.Arg2().Dereference()->NumericByRef().u1 = (hr == S_OK);

    if (hr != S_OK && stack.Arg1().NumericByRefConst().u1 == 0)
    {
        hr = S_OK;
    }

    NANOCLR_CLEANUP_END();
}

//--//

HRESULT Library_corlib_native_System_DateTime::ToString___STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return SetResult_Formatted(stack, FormatDateTime, GetValuePtr(stack), false);
}

HRESULT Library_corlib_native_System_DateTime::ToString___STRING__STRING(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return SetResult_Formatted(stack, FormatDateTime, GetValuePtr(stack), true);
}

HRESULT SetResult_Equals(
    CLR_RT_StackFrame &stack,
    const CLR_INT64 *value,
    const CLR_RT_TypeDef_Index &type,
    CLR_INT64 mask)
{
    NANOCLR_HEADER();

    CLR_RT_HeapBlock &other = stack.Arg1();

    FAULT_ON_NULL(value);

    // both types keep their ticks in field 1
    stack.SetResult_Boolean(
        IsBoxedValueType(other, type) && ((*value ^ other.Dereference()[1].NumericByRef().s8) & mask) == 0);

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_DateTime::Equals___BOOLEAN__OBJECT(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return SetResult_Equals(stack, GetValuePtr(stack), g_CLR_RT_WellKnownTypes.DateTime, s_TickMask);
}

HRESULT Library_corlib_native_System_DateTime::_ctor___VOID__I4__I4__I4__I4__I4__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_HeapBlock *pArg = &(stack.Arg1());
    SYSTEMTIME st;
    NANOCLR_CLEAR(st);

    for (int i = 0; i < 7; i++)
    {
        // negative components wrap to large unsigned values
        if (pArg[i].NumericByRef().u4 > 0xFFFF)
        {
            NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);
        }
    }

    st.wYear = pArg[0].NumericByRef().u2;
    st.wMonth = pArg[1].NumericByRef().u2;
    st.wDay = pArg[2].NumericByRef().u2;
    st.wHour = pArg[3].NumericByRef().u2;
    st.wMinute = pArg[4].NumericByRef().u2;
    st.wSecond = pArg[5].NumericByRef().u2;
    st.wMilliseconds = pArg[6].NumericByRef().u2;

    /// Our current supported range is between 1601 and 3000. Years before 1582 requires different calculation (see
    /// explanation in time_decl.h), same way years after 3000 will not hold the simple arithmetic which we are using.
    /// More complex calculations outside these range are not worth the CPU cycle and codesize.
    if (st.wYear < 1601 || st.wYear > 3000 || !IsValidCalendar(st))
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);
    }

    Compress(stack, st);

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_DateTime::GetDateTimePart___I4__SystemDateTimeDateTimePart(
    CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    signed int days;
    SYSTEMTIME st;

    DateTimePart dateTimePart = (DateTimePart)stack.Arg1().NumericByRef().s4;

    if (Expand(stack, st))
    {
        switch (dateTimePart)
        {
            case DateTimePart_Year:
                stack.SetResult_I4(st.wYear);
                break;

            case DateTimePart_Month:
                stack.SetResult_I4(st.wMonth);
                break;

            case DateTimePart_Day:
                stack.SetResult_I4(st.wDay);
                break;

            case DateTimePart_DayOfWeek:
                stack.SetResult_I4(st.wDayOfWeek);
                break;

            case DateTimePart_DayOfYear:
                NANOCLR_CHECK_HRESULT(HAL_Time_AccDaysInMonth(st.wYear, st.wMonth, &days));
                days += st.wDay;
                stack.SetResult_I4(days);
                break;

            case DateTimePart_Hour:
                stack.SetResult_I4(st.wHour);
                break;

            case DateTimePart_Minute:
                stack.SetResult_I4(st.wMinute);
                break;

            case DateTimePart_Second:
                stack.SetResult_I4(st.wSecond);
                break;

            case DateTimePart_Millisecond:
                stack.SetResult_I4(st.wMilliseconds);
                break;

            default:
                NANOCLR_SET_AND_LEAVE(CLR_E_INVALID_PARAMETER);
                break;
        }
    }
    else
    {
        // expand call failed for whatever reason
        NANOCLR_SET_AND_LEAVE(CLR_E_FAIL);
    }

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_DateTime::DaysInMonth___STATIC__I4__I4__I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_INT32 year = stack.Arg0().NumericByRef().s4;
    CLR_INT32 month = stack.Arg1().NumericByRef().s4;
    CLR_INT32 days = 0;

    if (month < 1 || month > 12)
    {
        NANOCLR_SET_AND_LEAVE(CLR_E_OUT_OF_RANGE);
    }

    NANOCLR_CHECK_HRESULT(HAL_Time_DaysInMonth(year, month, &days));

    stack.SetResult_I4(days);

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_DateTime::get_UtcNow___STATIC__SystemDateTime(CLR_RT_StackFrame &stack)
{
    NANOCLR_HEADER();

    *NewObject(stack) = HAL_Time_CurrentDateTime(false) | s_UTCMask;

    NANOCLR_NOCLEANUP_NOLABEL();
}

HRESULT Library_corlib_native_System_DateTime::get_Today___STATIC__SystemDateTime(CLR_RT_StackFrame &stack)
{
    NANOCLR_HEADER();

    *NewObject(stack) = HAL_Time_CurrentDateTime(true) | s_UTCMask;

    NANOCLR_NOCLEANUP_NOLABEL();
}

//--//

CLR_INT64 *Library_corlib_native_System_DateTime::NewObject(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_RT_HeapBlock &ref = stack.PushValue();

    ref.SetDataId(CLR_RT_HEAPBLOCK_RAW_ID(DATATYPE_DATETIME, 0, 1));
    ref.ClearData();

    return (CLR_INT64 *)&ref.NumericByRef().s8;
}

CLR_INT64 *Library_corlib_native_System_DateTime::GetValuePtr(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    return GetValuePtr(stack.Arg0());
}

CLR_INT64 *Library_corlib_native_System_DateTime::GetValuePtr(CLR_RT_HeapBlock &ref)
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

    // after dereferencing the object if it's pointing to another Object
    // need to do it again because this DateTime instance is most likely boxed
    if (dt == DATATYPE_OBJECT)
    {
        obj = obj->Dereference();

        if (!obj)
        {
            return nullptr;
        }

        dt = obj->DataType();
    }

    if (dt == DATATYPE_DATETIME)
    {
        return (CLR_INT64 *)&obj->NumericByRef().s8;
    }

    if (dt == DATATYPE_I8)
    {
        return (CLR_INT64 *)&obj->NumericByRef().s8;
    }

    if (dt == DATATYPE_VALUETYPE && obj->ObjectCls().data == g_CLR_RT_WellKnownTypes.DateTime.data)
    {
        return (CLR_INT64 *)&obj[FIELD___ticks].NumericByRef().s8;
    }

    return nullptr;
}

bool Library_corlib_native_System_DateTime::Expand(CLR_RT_StackFrame &stack, SYSTEMTIME &st)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_INT64 *val = GetValuePtr(stack);

    if (val)
    {
        CLR_INT64 ticks = *val & s_TickMask;
        HAL_Time_ToSystemTime(ticks, &st);

        return true;
    }

    return false;
}

// Compress function always creates UTC time.
void Library_corlib_native_System_DateTime::Compress(CLR_RT_StackFrame &stack, const SYSTEMTIME &st)
{
    NATIVE_PROFILE_CLR_CORE();
    CLR_INT64 *val = GetValuePtr(stack);

    if (val)
    {
        *val = HAL_Time_ConvertFromSystemTime(&st) | s_UTCMask;
    }
}
