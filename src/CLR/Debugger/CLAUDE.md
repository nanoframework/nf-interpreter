# CLR debugger notes

## Generics

### Type of a stack slot (`GetStackSlotType`)

- Skip signature slots with `AdvanceParameter`, never `Advance`: a generic instance spans several elements. This
  applies to non-generic methods too (any slot after a `List<int>`).
- The return type is the first element of a method signature. `this` isn't in it and is never a primitive.
- Class `T` (VAR) is closed over the instance that declares the method (`GetFrameOwner`): from `this` for instance
  methods, so a generic base is found by walking up (`GetClosedOwner`). Static methods only have the frame's
  `genericType`, which can belong to another type, hence the same walk to the declaring type.
- For an inlined frame, `args` and `md` both come from `m_inlineFrame->m_frame`.
- Method `T` (MVAR) comes from the frame's `methodSpec`.
- Fail closed: if the type can't be resolved, the value is sent as it is on the stack, with no enum type.
- Arguments come from the eval stack, which isn't fixed up for each call and always promotes to 32 bits, so a smaller
  slot is narrowed to its declared type before it is sent.

### Frame type arguments (`Debugging_Stack_GenericContext`, 0x00020022)

- `nf-debugger` and the VS extension need matching support.
- Request: `m_pid`, `m_depth`. Reply: `m_typeNodes`, `m_methodArguments`, `m_methodNodes`, then
  `m_typeNodes + m_methodNodes` nodes of 8 bytes (TypeDef index, data type, array levels, argument count, position).
- Type nodes: one preorder tree rooted at the declaring type. Method nodes: one tree per method argument.
- Each part is complete or empty (count 0): non-generic, unresolved, or over 32 nodes in total.

### Fields (`Debugging_Value_GetField`)

- A `T` field is closed over the object's instance of the declaring type.
- Statics of generic types live with each closed instance, which the request (`m_fd` only) doesn't identify. The
  request fails; `AccessStaticField` would return the unused assembly slot. Use `Debugging_Value_GetGenericStaticField`.

### Function evaluation (`Debugging_Thread_Create_Helper`)

- `InitializeReference` doesn't consume a whole generic instance, so each argument is initialized from a copy of the
  parser, which then moves on with `AdvanceParameter`.

### Evaluation result (`CLR_RT_StackFrame::Pop`)

- The return type can be `T` or a generic instance, which has no TypeDef in the first signature element. The result
  is only boxed when the type resolves; before, an unresolved `T` return dereferenced a null TypeDef.
- An instance constructor leaves `this` in the scratch pad slot. Writing null (it returns void) dropped the only
  root of an object allocated into that slot, and a host reusing the slot as `this` then passed null.

### Generic evaluation and statics

- `Debugging_Thread_CreateGeneric` (0x00020019): `Thread_CreateEx` plus `m_typeNodes`, `m_methodArguments`,
  `m_methodNodes` and 32 nodes, as returned by `Debugging_Stack_GenericContext`. The closed type and method
  arguments go into the delegate, which `PushThreadProcDelegate` copies to the new frame.
- `Debugging_Value_GetGenericStaticField` (0x0002003C): `m_fd`, `m_typeNodes`, 32 nodes. The tree is rooted at the
  declaring type. It fails if the instantiation has no statics yet: reading must not schedule a `.cctor`.
- Host nodes are validated (`CheckTypeNodes`) before they are registered: only well formed, closed trees of
  existing types.
- Method arguments are registered as `CLR_RT_TypeSystem::CloseMethodSpec` builds them: a `DATATYPE_VOID` root with
  the argument count, then one tree per argument.
- `Thread_CreateGeneric` replies `m_pid` -1 on any failure, and NACKs a malformed request.
- Requests only need to carry the nodes they declare (`HasGenericNodes`). All 32 don't fit a 256 byte
  `WP_PACKET_SIZE`, so such targets need a host that trims the unused ones.
- Not covered: a generic struct as a `T` argument, nested array levels beyond what a node carries.

### Allocation and object context

- `Debugging_Value_AllocateGenericObject` (0x0002003E): `m_index`, `m_typeNodes`, 32 nodes; replies as
  `Debugging_Value_AllocateObject`, but NACKs when refused. The constructor is then run with `Debugging_Thread_CreateGeneric`.
- `Thread_Create*` can't derive the context from `this`: the host assigns the arguments after the thread exists.
- `Debugging_Value_GenericContext` (0x0002003D): `m_heapblock`, `m_md`. Replies with the closed declaring type of
  `m_md` for that object (type part of the `Stack_GenericContext` reply, empty if not generic). For an override
  inherited from a generic base: `Resolve_VirtualMethod`, this command, then `Thread_CreateGeneric`.

### Not supported

- Evaluating a method with a `T` parameter through `Thread_CreateEx`, which carries no type arguments.
- A method `T` passed on from an outer generic method (`Foo<T>` calling `Bar<T>`) may not resolve.
- The wire protocol sends no closed types for: type and method names, array allocation, element type
  arguments of arrays.
