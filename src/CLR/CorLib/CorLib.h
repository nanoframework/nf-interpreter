//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//
#ifndef NANOCLR_CORLIB_NATIVE_H
#define NANOCLR_CORLIB_NATIVE_H

#include <nanoCLR_Runtime.h>
#include <nanoCLR_Checks.h>
// #include <nanoCLR_Diagnostics.h>
// #include <nanoCLR_Hardware.h>

#include "corlib_native.h"
#include "nanoCRT.h"

#ifndef VIRTUAL_DEVICE
#include <nanoprintf.h>
#endif // VIRTUAL_DEVICE

// Writes the text of a DateTime or TimeSpan value, without a terminator. With a null destination it only measures.
typedef HRESULT (*TimeFormatter)(CLR_INT64 ticks, const char *format, int formatLength, char *dest, int &length);

HRESULT FormatDateTime(CLR_INT64 ticks, const char *format, int formatLength, char *dest, int &length);
HRESULT FormatTimeSpan(CLR_INT64 ticks, const char *format, int formatLength, char *dest, int &length);

HRESULT SetResult_Formatted(CLR_RT_StackFrame &stack, TimeFormatter formatter, const CLR_INT64 *value, bool hasFormat);

// Parses the text into ticks, which are left as they are on failure.
typedef HRESULT (*TimeParser)(const char *p, CLR_INT64 &ticks);

HRESULT ParseDateTime(const char *p, CLR_INT64 &ticks);

// NativeParse(string, bool throwOnFailure, out bool success, out T result), result is zero on failure
HRESULT NativeParse(CLR_RT_StackFrame &stack, TimeParser parser, CLR_INT64 *result);

bool IsBoxedValueType(CLR_RT_HeapBlock &ref, const CLR_RT_TypeDef_Index &type);

// Equals(object): true when Arg1 is a boxed value of the type, with the same ticks in the bits of the mask
HRESULT SetResult_Equals(
    CLR_RT_StackFrame &stack,
    const CLR_INT64 *value,
    const CLR_RT_TypeDef_Index &type,
    CLR_INT64 mask);

void SkipWhiteSpace(const char *&p);
int ReadNumber(const char *&p, CLR_UINT32 &value);
int ReadFraction(const char *&p, CLR_UINT32 &ticks);

#endif // NANOCLR_CORLIB_NATIVE_H
