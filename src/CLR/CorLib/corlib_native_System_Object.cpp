//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//
#include "CorLib.h"

//--//

HRESULT Library_corlib_native_System_Object::Equals___BOOLEAN__OBJECT(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    stack.SetResult_Boolean(CLR_RT_HeapBlock::ObjectsEqual(stack.Arg0(), stack.Arg1(), true));

    NANOCLR_NOCLEANUP_NOLABEL();
}

HRESULT Library_corlib_native_System_Object::GetHashCode___I4(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    stack.SetResult_I4(CLR_RT_HeapBlock::GetHashCode(stack.This(), true, 0));

    NANOCLR_NOCLEANUP_NOLABEL();
}

#if CONFIG_NF_FEATURE_SUPPORT_REFLECTION

HRESULT Library_corlib_native_System_Object::GetType___SystemType(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    CLR_RT_TypeDescriptor desc{};
    CLR_RT_ReflectionDef_Index index;
    CLR_RT_HeapBlock &arg0 = stack.Arg0();
    CLR_RT_HeapBlock *pObj;

    NANOCLR_CHECK_HRESULT(desc.InitializeFromObject(arg0));

    pObj = arg0.Dereference();

    if (pObj && pObj->DataType() == DATATYPE_REFLECTION)
    {
        index.kind = REFLECTION_TYPE;
        index.levels = 0;
        index.data.type.data = desc.m_handlerCls.data;
    }
    else
    {
        index = desc.m_reflex;

        if (arg0.DataType() == DATATYPE_OBJECT && pObj && pObj->DataType() == DATATYPE_SZARRAY &&
            index.kind == REFLECTION_TYPE && index.levels > 0)
        {
            const CLR_RT_TypeSpec_Index *element = ((const CLR_RT_HeapBlock_Array *)pObj)->ElementTypeSpec();

            if (element != nullptr)
            {
                index.kind = REFLECTION_TYPESPEC;
                index.data.typeSpec = *element;
            }
        }

        if (arg0.DataType() == DATATYPE_OBJECT && pObj &&
            (pObj->DataType() == DATATYPE_CLASS || pObj->DataType() == DATATYPE_VALUETYPE) &&
            pObj->IsAGenericInstance())
        {
            CLR_RT_TypeSpec_Instance owner{};

            if (owner.InitializeFromIndex(pObj->ObjectGenericType()) && owner.levels == 0 &&
                owner.genericTypeDef.data == desc.m_handlerCls.data)
            {
                index.kind = REFLECTION_TYPESPEC;
                index.levels = 0;
                index.data.typeSpec = pObj->ObjectGenericType();
            }
        }
    }

    if (arg0.DataType() == DATATYPE_OBJECT && pObj &&
        (pObj->DataType() == DATATYPE_DELEGATE_HEAD || pObj->DataType() == DATATYPE_DELEGATELIST_HEAD))
    {
        const CLR_RT_HeapBlock_Delegate *carrier = CLR_RT_HeapBlock_Delegate::TypeCarrier(pObj);

        if (carrier != nullptr && carrier->m_delegateTypeSpec.data != 0)
        {
            index.kind = REFLECTION_TYPESPEC;
            index.levels = 0;
            index.data.typeSpec = carrier->m_delegateTypeSpec;
        }
    }

    {
        CLR_RT_HeapBlock &top = stack.PushValue();
        CLR_RT_HeapBlock *hbObj;

        NANOCLR_CHECK_HRESULT(g_CLR_RT_ExecutionEngine.NewObjectFromIndex(top, g_CLR_RT_WellKnownTypes.TypeStatic));

        hbObj = top.Dereference();
        hbObj->SetReflection(index);
    }

    NANOCLR_NOCLEANUP();
}

#endif // CONFIG_NF_FEATURE_SUPPORT_REFLECTION

HRESULT Library_corlib_native_System_Object::MemberwiseClone___OBJECT(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    NANOCLR_SET_AND_LEAVE(g_CLR_RT_ExecutionEngine.CloneObject(stack.PushValueAndClear(), stack.Arg0()));

    NANOCLR_NOCLEANUP();
}

HRESULT Library_corlib_native_System_Object::ReferenceEquals___STATIC__BOOLEAN__OBJECT__OBJECT(CLR_RT_StackFrame &stack)
{
    NATIVE_PROFILE_CLR_CORE();
    NANOCLR_HEADER();

    stack.SetResult_Boolean(CLR_RT_HeapBlock::ObjectsEqual(stack.Arg0(), stack.Arg1(), true));

    NANOCLR_NOCLEANUP_NOLABEL();
}
