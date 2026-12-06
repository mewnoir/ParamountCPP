# ParamountCPP Architecture

## 1. Purpose

ParamountCPP is a C++20 library for defining, managing, accessing, and coordinating application settings.

The library is responsible for setting identity, type-aware values, lookup, change tracking, and lifecycle operations. The consuming application remains responsible for presentation, application-specific effects, and persistence.

The architecture must support two complementary access models:

- **Static access:** strongly typed settings exposed through C++ declarations or objects.
- **Dynamic access:** settings discovered and accessed at runtime through string identifiers.

Both access models should operate on the same underlying setting state. They must not create separate copies of a setting's value.

This document records the architectural boundaries and the implemented public API contract for the 0.1.0 preview. The API is available for evaluation, but this preview does not establish long-term API or ABI stability.

## 2. Design Goals

- Provide a small, reusable, cross-platform C++20 library.
- Support compile-time type safety where settings are known to the application.
- Support runtime lookup for tools, configuration interfaces, scripting bridges, and generic persistence code.
- Keep the static and dynamic access paths consistent.
- Allow consumers to decide when and how settings are applied or persisted.
- Avoid mandatory third-party dependencies.
- Keep the core independent of UI frameworks, application event loops, filesystem conventions, and serialization formats.
- Make ownership, lifetime, failure, and callback behavior explicit.

## 3. Non-Goals

The core library should not:

- Read or write configuration files automatically.
- Require JSON, XML, YAML, TOML, or a binary serialization library.
- Own a filesystem path or choose a storage location.
- Provide UI controls or depend on a UI framework.
- Apply application-specific behavior implicitly when a value changes.
- Introduce a global application architecture or event loop.
- Hide errors behind silent fallback behavior.

Optional integrations can be considered separately if a concrete use case justifies them. They must not compromise the independence of the core library.

## 4. Conceptual Components

The following are logical responsibilities, not a commitment to one class per component.

### 4.1 Setting

A setting represents one named, typed value.

A setting is expected to have:

- A stable string identifier.
- A value type known to the library.
- A current value.
- A default value or another explicitly defined initial-value policy.
- Optional metadata, if justified by real use cases.
- Optional change notification behavior.

The identifier is the runtime lookup key. Its uniqueness scope must be defined by the owning registry or manager.

Identifiers are case-sensitive. Invalid identifiers and duplicate registrations are rejected with std::invalid_argument. Identifier syntax is defined in the agreed decisions below.

### 4.2 Registry

A registry coordinates a collection of registered settings and provides dynamic access to them.

Its responsibilities include:

- Registering and unregistering settings.
- Enforcing identifier uniqueness within that registry.
- Finding settings by identifier.
- Enumerating registered settings.
- Providing a common state for dynamic access and bulk operations.

A registry does not own the Setting objects registered with it. It stores non-owning associations to externally owned settings.

A Setting may be registered with multiple independent registries at the same time. Each registry maintains its own identifier namespace and registration records. Registering the same Setting in multiple registries does not duplicate its value or callbacks.

Within one registry:

- Registering the same Setting more than once is rejected.
- Registering different settings with the same identifier is rejected.
- A registration in another registry is independent and does not conflict.

The final public name and exact lookup/error APIs remain subject to review.

### 4.2.1 Registration

Registering a Setting produces a separate RAII connection, provisionally named `Registration`.

The Registration represents one association between one Setting and one Registry. It does not own the Setting or the Registry.

The intended contract is:

- Registration is non-copyable and movable.
- Destroying an active Registration unregisters that association.
- Moving a Registration transfers its responsibility without duplicating the association.
- A Registration is associated with exactly one Registry and one Setting.
- A Registration that outlives its Registry becomes inactive and can subsequently be destroyed safely.
- A Registration does not become active again if another Registry is later created.

The consumer must ensure that each Setting remains alive while any Registration referring to it is active and while any operation is currently using it. This includes in-flight Registry calls and callback or validator dispatch, even if a callback resets the Registration during that operation. Unregistration does not cancel an operation already executing on the Setting. Destroying a Setting while a registration is active or an operation is using it violates the lifetime contract and is unsupported.

The registry's internal registration identity must be distinct from the Setting's public string identifier. This allows each connection to be removed independently and prevents an old connection from accidentally removing a later registration that reuses an identifier.

### 4.2.2 Registry lifetime

A Registry owns a small internal control state. Registration objects retain non-owning, weak references to that state.

When the Registry is destroyed, its control state is invalidated. Any Registration objects that outlive it become inactive. Their later destruction must not access the destroyed Registry.

The shared control mechanism protects the lifetime of the Registry's registration state only. It does not extend the lifetime of registered Setting objects and does not make Registry operations thread-safe. Once an operation has resolved a Setting, reentrant unregistration does not cancel that in-flight operation. It may complete normally after the registration is removed, provided the consumer keeps the Setting alive until the operation and any resulting callback or validator dispatch have returned.

Registry destruction is infrastructure cleanup only. It must not:

- Invoke Setting change callbacks.
- Apply settings to the consuming application.
- Save or serialize values.
- Destroy or modify registered Setting objects.

Concurrent destruction and use of a Registry are not guaranteed to be safe unless a future thread-safety contract explicitly provides that guarantee.

### 4.3 Static Access

The static API should let application code refer to a setting through a strongly typed C++ object or declaration rather than repeating string identifiers.

A candidate usage shape is:

```cpp
// Illustrative only; not a proposed finalized API.
Setting<int> WindowWidth{ "window.width", 1280 };
```

The declaration mechanism is an externally owned Setting object. It can be declared at namespace scope, exposed through a function-local static accessor, or stored as a member of an application-owned object. The same object can then be registered with one or more Registries.

The supported declaration patterns have distinct use cases:

- **Namespace-scope object:** use an `inline` variable for simple application-wide settings that can be initialized independently. This is suitable for declarations in public or shared headers.
- **Function-local static accessor:** use a function-local static when lazy initialization is useful or when initialization must not depend on cross-translation-unit dynamic initialization order. C++11 guarantees thread-safe initialization of function-local statics.
- **Instance member:** use an application-owned object when separate profiles, sessions, components, or application instances need independent Setting state.

These are standard C++ declaration patterns. ParamountCPP should not add declaration macros, a global Setting registry, or a singleton Registry merely to wrap them.

Consumers should avoid cross-translation-unit initialization dependencies between namespace-scope Settings and other global objects. In particular, constructing a Setting should not require accessing another dynamically initialized global object. A Registry should normally be created under explicit application ownership, such as in `main` or an application context, and Settings should be registered explicitly after both objects are available.

Static storage duration does not eliminate destruction-order hazards. The consumer must ensure that each Setting outlives all active Registrations referring to it and all in-flight operations using it. Callbacks that capture references to shorter-lived objects must be removed before those objects are destroyed. A function-local static remains alive until program shutdown, but its destruction order relative to other static objects still depends on initialization order.

Regardless of declaration pattern:

- The value type must be preserved.
- Static and dynamic access must resolve to the same underlying Setting state.
- Registration must remain explicit and independent of declaration syntax.
- The consumer remains responsible for the Setting lifetime contract.
- An unregistered Setting remains usable through its typed interface; it is simply unavailable through Registry lookup and bulk operations.

### 4.4 Dynamic Access

The dynamic API should allow consumers to locate settings by string identifier.

Expected capabilities include:

- Checking whether an identifier exists.
- Inspecting a setting's runtime type.
- Reading a value when the requested type matches.
- Updating a value when the supplied type matches.
- Enumerating settings for generic tools and persistence adapters.

Type mismatches, missing identifiers, and invalid values must be reported explicitly. The library should not silently coerce arbitrary types.

The initial runtime representation is std::any with exact type matching. Setting value types must be copy constructible and copy assignable. No implicit conversions are performed.

Typed reads copy the requested value and verify that the original registration identity remains active after the copy operation. If user-defined copy behavior unregisters or replaces that registration, the read reports no value. This protects Registry lookup consistency during reentrant value copies without extending Setting object lifetimes.

### 4.5 Registry Snapshots

A Registry can capture the current values of all registered Settings in a format-independent snapshot.

A snapshot contains one entry per registration that remains active while its value is captured. Each entry stores the Setting identifier and a copy of its current value in `std::any`. Entries are enumerated in deterministic, case-sensitive identifier order. The snapshot owns its copied values and does not retain references to the source Registry or Setting objects.

Snapshot enumeration first captures identifier and registration-identity pairs. It then reads each value without holding a Registry container iterator and verifies that the same registration remains active before adding the entry. This allows user-defined value copy constructors to unregister or replace registrations without invalidating the active enumeration. Registrations removed or replaced during their own value capture are omitted from the resulting snapshot.

Snapshots intentionally contain values only. They do not capture category metadata, callbacks, validators, default values, application state, or persistence metadata. The consumer chooses how to encode each identifier and value in its own serialization format.

A snapshot entry can be restored individually into any Registry that contains the same identifier with the exact same value type. Restoration uses the Setting's normal mutation path, so validators and change callbacks remain active. A missing identifier or type mismatch returns `false`; validator and callback exceptions propagate.

`RestoreSnapshot()` provides a convenience operation for restoring a complete snapshot. It first preflights every entry for a registered identifier, exact value type, and duplicate identifiers. A preflight failure returns a status and failed identifier without mutating any Setting. Once preflight succeeds, entries are restored in snapshot order. A successful result reports the number of restored entries. The snapshot entries are copied before preflight so callback-driven changes to the caller's snapshot cannot invalidate the active operation.

The Registry records each target's registration identity during preflight. Before mutating each entry, it verifies that the same registration is still active. If an earlier change callback removes or replaces a later registration, restoration stops and returns `SnapshotRestoreStatus::RegistrationChanged`, the affected identifier, and the number of entries already restored. A replacement Setting with the same identifier is never mutated by the in-progress snapshot operation.

Bulk restoration is deliberately not transactional. If a validator or callback throws during the mutation phase, the exception propagates and earlier entries remain restored. The Setting whose callback throws may also already contain its new value because mutation precedes change notification. ParamountCPP does not attempt rollback: callbacks may have external effects that cannot be reversed reliably. Consumers requiring all-or-nothing behavior must validate and stage data using application-specific mechanisms before invoking restoration.

Restoration does not invoke apply callbacks, save data, or update a saved-value baseline.

### 4.6 Modification and Saved-State Tracking

A Setting distinguishes modification relative to its default value from dirtiness relative to its last explicitly saved value.

- `IsModified()` compares the current value with the default value.
- `IsDirty()` compares the current value with the saved-value baseline.
- `MarkSaved()` prepares a replacement copy of the current value and then advances the baseline.

The saved-value baseline is initialized from the default value. `MarkSaved()` first constructs a replacement copy and swaps it into place, so a copy or allocation failure leaves the previous baseline intact. The baseline changes only when the consumer explicitly calls `MarkSaved()`; setting a value, resetting it, restoring a snapshot, or applying a Setting does not advance the baseline.

The two queries require equality-comparable value types. This avoids inventing an unreliable equality policy for non-comparable values. `MarkSaved()` remains available for every supported value type.

The consumer should call `MarkSaved()` only after successfully persisting the corresponding value. ParamountCPP does not infer successful persistence from snapshot creation or application.

A Registry exposes `GetDirtyStates()` to enumerate registered Settings in deterministic identifier order. Each result contains the identifier and an optional dirty flag. The flag is present for equality-comparable value types and absent for types that cannot support equality-based tracking. This prevents non-comparable values from being silently treated as clean.

Dirty-state enumeration captures registration identities before evaluating user-defined equality operators. It does not hold Registry iterators while those operators execute and rechecks each registration before adding its result. A Setting unregistered or replaced during its own dirty-state evaluation is omitted.

A Registry also exposes `MarkSaved(identifier)` to advance one registered Setting's saved baseline by identifier. It returns `false` for an unknown identifier and otherwise delegates to the Setting. It does not invoke callbacks or change the current value.

There is no Registry-wide `MarkAllSaved()` operation. Advancing multiple baselines requires copying arbitrary user-defined values and can therefore throw. A simple loop could leave only part of the Registry marked as saved, so a bulk operation would need a separately designed exception-safety and partial-commit contract. Consumers currently mark successfully persisted Settings individually.

### 4.7 Categories and Grouping

Settings should support logical categories and nested grouping so consumers can organize configuration interfaces and serialize values into hierarchical structures.

The core library must expose category information without depending on a serialization format. A consumer may use that information to produce nested JSON, XML, YAML, or another representation.

The agreed direction is a per-Setting hybrid category model. Each Setting may choose one of two grouping modes:

- **Automatic grouping:** derive its category path from its identifier when that behavior is useful.
- **Explicit grouping:** assign a category path independently of the Setting identifier.

Both modes may coexist within the same Registry. The choice is made per Setting rather than imposed globally by the Registry.

The Setting identifier remains the Setting's lookup identity. A category path is organizational information and must not replace or alter that identity. In automatic mode, changing an identifier may consequently change the derived category path; explicit grouping avoids that coupling.

For automatic grouping, the period (`.`) is the agreed hierarchy delimiter. Each period separates one identifier segment: all segments before the final segment form the category path, and the final segment identifies the Setting within that path.

For example, the identifier `graphics.display.width` derives the category path `graphics.display`, while `audio.master_volume` derives the category path `audio`. An identifier without a period has no derived category path and belongs at the Registry root unless an explicit category is assigned.

A Setting with identifier `window_width` may instead be explicitly assigned to `graphics.display`. Explicit grouping remains independent of the identifier and may coexist with automatic grouping in the same Registry.

Categories may optionally expose presentation metadata:

- **Display name:** a human-readable name for interfaces.
- **Description:** an optional explanation of the category.
- **Order:** an optional value that consumers can use to control presentation order.

This metadata is optional. Automatically derived categories do not require separate declarations or metadata before they can be used for grouping, enumeration, or serialization. Category metadata is descriptive and must not change category identity, Setting identifiers, or the underlying Setting values.

Category definitions and their presentation metadata belong to an individual Registry, not to the Setting. This is necessary because one externally owned Setting may be registered in multiple Registries, each of which may present and organize that Setting differently. For example, the same category path may have a different display name, description, or ordering in different Registries.

A Registry may therefore maintain metadata for a category path independently of other Registries. The same Setting can participate in multiple Registry-specific category contexts without duplicating its value or callbacks. Automatically derived category paths remain usable without explicit category declarations or metadata.

Explicit category paths use the same period-delimited hierarchy syntax as automatically derived paths. An explicit path must be non-empty and every segment must be non-empty. Leading periods, trailing periods, consecutive periods, and a period-only path are invalid. The empty path is not an explicit category; a Setting belongs to the Registry root by omitting an explicit category assignment.



Category presentation order is controlled by an optional integer `Order` value stored in Registry-scoped category metadata. Categories with an explicit order are presented before categories without one, in ascending numeric order. Equal order values are resolved by ordinal, case-sensitive comparison of the complete category path, providing deterministic results independent of registration order. Categories without an explicit order use that same path comparison. The `Order` value affects presentation only; it does not affect category identity or Setting lookup.



Category enumeration exposes a hierarchical tree. Each category node has its complete category path, its Registry-scoped metadata when present, its child categories, and the Settings assigned directly to that category. Settings assigned to a parent category are not duplicated in descendant nodes. Settings at the Registry root are enumerated separately from named category nodes. Sibling categories and Settings are enumerated deterministically; category ordering follows the metadata rules above, while Settings are ordered by ordinal, case-sensitive identifier comparison.



Explicit categories may exist without any Settings and remain enumerable until explicitly removed. Automatically derived categories exist only while at least one registered Setting requires them. Intermediate ancestors needed to represent a nested explicit category are included as structural nodes; they may have no direct Settings or metadata of their own. An ancestor remains present while it has a descendant category or direct Setting. When no longer needed and not explicitly declared, it disappears.



Automatic grouping requires a non-empty identifier whose period-delimited segments are all non-empty. Identifiers with a leading period, trailing period, or consecutive periods are invalid because they produce empty segments. A period by itself is invalid. Identifiers without periods remain valid and belong to the Registry root unless explicitly grouped. Invalid identifiers are rejected rather than silently normalized, trimmed, or repaired. Each segment accepts only ASCII letters, digits, underscores, and hyphens. Whitespace and other characters are rejected. Identifier and category comparisons are ordinal and case-sensitive.

## 5. Value and Type Model

The initial implementation accepts copy-constructible and copy-assignable value types. Runtime access uses `std::any` and requires an exact type match; no implicit conversion is performed. This permits application-defined copyable types without maintaining a closed built-in type list.

A Setting exposes its value through typed access and can be read or written dynamically through its Registry. Dynamic reads return an empty optional for a missing identifier or type mismatch. Dynamic writes return false for a missing identifier or type mismatch.

For equality-comparable values, assigning an equivalent value is a no-op and does not emit a change callback. For types without equality comparison, every accepted assignment is treated as a change. An optional Setting-owned validator runs before equality comparison and mutation; rejected values throw `std::invalid_argument`.

Before changing the stored value, Set prepares the previous-value copy, the callback argument snapshot, and a snapshot of shared callback references. If any of these preparation steps throws, the stored value remains unchanged and no callback runs. The value is then assigned before change callbacks are invoked. Callback execution is synchronous. Callback lists are snapshotted before invocation, so callback registration or removal during notification affects subsequent notifications. Callback exceptions propagate to the caller; the value remains modified and later callbacks in that notification are not invoked. An exception thrown by the value type's own assignment operator may still leave that value partially modified; ParamountCPP cannot strengthen arbitrary user-defined assignment semantics.

## 6. Modification, Application, and Persistence

These are separate operations and must remain separate in the architecture.

### 6.1 Modification

Modification changes the value stored by ParamountCPP.

A successful modification may produce a change notification. It must not implicitly apply application behavior or persist data.

The initial callback contract is deliberately synchronous. Change callbacks receive the previous and current values and run after the stored value has changed. Apply callbacks receive a snapshot of the current value and run only when the consumer explicitly requests application. Change and apply callbacks are separate.

For a change notification, the previous value, candidate value, and callback list are prepared before the stored value is assigned. Failures while preparing these notification arguments therefore occur before mutation. The value type's own assignment operator remains responsible for its exception guarantee. Callback lists are snapshotted by copying shared references rather than user-defined callable targets. This keeps active callables alive if they are removed or replaced and avoids invoking callable copy constructors while preparing a dispatch snapshot. Adding or removing callbacks during an invocation affects subsequent invocations, not the active snapshot. Re-entrant Setting modifications are permitted. Exceptions thrown by callbacks propagate to the caller; they do not roll back a successful value modification.

### 6.2 Application

Application transfers stored settings into the effective runtime state of the consuming application.

The library may provide explicit apply operations and application callbacks, but it cannot know how a consuming application should update its renderer, audio system, input system, or other services.

Application must be explicitly requested by the consumer. It must not be conflated with modification or persistence.

Application callbacks belong to individual Settings. A Registry provides Apply(identifier) and ApplyAll() as explicit dispatch operations. ApplyAll processes identifiers in ordinal, case-sensitive order. It snapshots identifier and registration-identity pairs, then rechecks the same registration before dispatch. Registrations removed by an earlier callback are skipped, and replacements or new registrations are not included in the active pass. An exception stops the bulk operation and propagates; settings applied earlier in the pass remain applied.

### 6.3 Persistence

Persistence transfers values between ParamountCPP and a representation owned by the consumer.

The core should expose enough information to let a consumer:

- Enumerate settings.
- Read values and their runtime types.
- Restore values through the normal validation and modification path.
- Decide which settings are included in a save or load operation.

The consumer chooses the serialization library, storage destination, format, and timing.

Saving must be explicitly requested by the consumer. A setting change must not trigger serialization automatically. An application may save on a button press, shutdown, an autosave schedule, or another policy of its choosing.

Loading should also be an explicit operation. The behavior of loading defaults, unknown identifiers, incompatible types, and partial failures needs a defined contract.

### 6.4 Operation Independence

The API must permit these cases independently:

- Modify without applying or saving.
- Apply without saving.
- Save without applying.
- Restore values without immediately applying them.
- Restore and then explicitly apply.

A convenience operation may combine steps only if its behavior is explicit and it does not remove access to the individual operations.

## 7. Ownership, Registration, Callbacks, and Lifetime

The currently agreed ownership direction is:

- A Setting object owns its value and setting-specific state, including its metadata and callbacks.
- The consumer owns each Setting object and controls its C++ lifetime.
- A Registry does not own registered Setting objects. It maintains non-owning associations.
- A Registry owns its internal registration control state.
- A Registration is an RAII connection representing one Setting-to-Registry association.

### 7.1 Registration contract

Registration is expected to be non-copyable and movable. Destroying an active Registration removes its association from its Registry. Moving it transfers that responsibility.

A Setting may be registered in multiple Registries simultaneously. Each association has an independent Registration and can be removed without affecting the other Registries.

The consumer must keep a Setting alive until all active Registrations referring to it have been destroyed and until every operation currently using it has completed. This includes in-flight Registry calls and callback or validator dispatch, even if a callback resets its Registration. Unregistration does not cancel an operation already executing on the Setting. The library does not extend the Setting's lifetime or automatically detect premature Setting destruction.

Duplicate registration of the same Setting within one Registry is rejected. Different Settings with the same identifier in one Registry are also rejected. Identifier uniqueness is scoped to an individual Registry.

### 7.2 Registry control-state lifetime

A Registry owns an internal control state. Registration objects hold weak references to that state rather than owning the Registry.

Destroying a Registry invalidates its control state. Registration objects that remain alive become inactive; destroying them later is harmless and must not access the destroyed Registry. A later Registry instance does not reactivate old Registration objects.

The shared control state exists only to make the Registry/Registration lifetime relationship safe. It does not own Setting objects and does not imply thread safety.

Registry destruction is cleanup only. It must not invoke setting callbacks, apply values, persist data, or destroy settings.

### 7.3 Callback contract

Callbacks are integration points, not a substitute for a defined lifecycle.

Callbacks are owned by their Setting and are registered through movable numeric callback identifiers. Change and apply callbacks are stored separately behind shared ownership. Invocation is synchronous and uses a snapshot of shared callback references, so removing a callback cannot destroy its callable while it is executing and snapshot creation does not copy user-defined callable targets. Re-entrant modifications are permitted. Exceptions propagate and are not swallowed. Callbacks must not retain references to callback arguments beyond the invocation.

The implementation is not internally synchronized. Callers must externally synchronize concurrent access and must preserve Setting lifetimes while callbacks or Registry operations can access them.

## 8. Bulk Operations and Change Tracking

The initial API defines explicit bulk application, snapshot capture, snapshot restoration, and Registry dirty-state enumeration.

### 8.1 Bulk application

`Registry::ApplyAll()` snapshots identifier and registration-identity pairs, then dispatches in ordinal identifier order. It skips registrations removed or replaced during the active pass and excludes newly registered entries. If a callback throws, the operation stops and propagates the exception; earlier applications are not rolled back.

### 8.2 Snapshot restoration

`Registry::RestoreSnapshot()` preflights identifiers, exact value types, and duplicate entries before mutation. It then restores entries in deterministic snapshot order and rechecks each registration identity before changing its Setting. If a registration changes during restoration, the operation reports the failure and the number of entries already restored.

The mutation phase is intentionally non-transactional. Validator or callback exceptions propagate, and earlier changes remain in place. Restoration updates stored values only; it does not invoke apply callbacks or advance saved-value baselines.

### 8.3 Change and saved-state tracking

The library exposes two distinct comparisons:

- `IsModified()` compares the current value with its default.
- `IsDirty()` compares the current value with its explicitly saved baseline.

The baseline starts with the default value and advances only through `MarkSaved()`. Registry consumers can enumerate these states with `GetDirtyStates()` and advance one registered Setting with `MarkSaved(identifier)`.

No Registry-wide mark-saved operation is provided. Advancing multiple arbitrary user-defined values could throw partway through and leave an ambiguous partial result. Consumers mark each Setting saved after its corresponding persistence operation succeeds.

These operations deliberately leave file I/O, storage formats, application effects, and cross-setting transactions under consumer control.

## 8.1 Setting Validation

Validation is an optional policy owned by each Setting. A Setting may store one validator with the following contract:

- The validator receives the candidate value by const reference.
- It returns `std::nullopt` to accept the value or an error message to reject it.
- A rejected candidate causes `std::invalid_argument` to be thrown before mutation or change notification.
- Exceptions thrown by the validator propagate unchanged.
- The same validator is used by typed Setting mutation, reset, and Registry dynamic mutation.
- Installing a validator checks both the current and default values before committing the validator. A failed installation leaves the previous validator unchanged.
- Clearing the validator restores unrestricted value assignment.

Validation runs before equality suppression. Therefore a candidate is subject to the Setting's policy even if it compares equal to the current value. The active validator is retained by shared ownership during invocation, so clearing or replacing it cannot destroy the callable while it is running. A validator should be deterministic for a given input, should not mutate the Setting it validates, and should not depend on unsynchronized mutable external state.

The validator does not belong to Registry because a Setting may be registered in multiple Registries and all access paths must enforce the same value policy. Registry remains responsible for identifier lookup and exact runtime type matching. Missing identifiers and type mismatches retain their existing boolean failure behavior; validation exceptions propagate to the caller.

The initial API uses a single validator per Setting rather than a chain of Registry-specific or global policies. Consumers that need multiple rules can compose them in their validator. Cross-setting constraints and transactional validation of multiple values remain outside the initial contract.

## 9. Error Handling

Public operations should make expected failure conditions observable.

Potential failure categories include:

- Unknown setting identifier.
- Duplicate identifier.
- Type mismatch.
- Invalid value.
- Registration or lifetime conflict.
- Callback failure.
- Unsupported value type.

The initial API uses exceptions for invalid identifiers, invalid category paths, duplicate identifiers, and duplicate registrations. Dynamic lookup and mutation use explicit optional or boolean results for missing identifiers and type mismatches. Callback exceptions propagate unchanged. No implicit type conversion or fallback value is performed.

## 10. Thread Safety

The initial implementation provides no internal thread synchronization. Concurrent reads, writes, registration changes, callback changes, and destruction require external synchronization. This contract includes callback execution and object lifetime; the presence of shared Registry control state does not imply thread safety.

## 11. C++ and CMake Integration

The public API should:

- Use the `Paramount` namespace.
- Remain compatible with the project's C++20 requirement.
- Expose only necessary public headers.
- Avoid leaking implementation details through public headers where practical.
- Preserve the installed CMake target `Paramount::ParamountCPP`.
- Avoid mandatory third-party dependencies.

Public naming and header organization should be reviewed as the API takes shape.

## 12. Candidate Lifecycle

The following sequence is a conceptual model, not a finalized API:

1. Define Setting objects and their identifiers, types, initial values, and optional metadata.
2. Create one or more Registries as needed by the consuming application.
3. Register externally owned Settings, receiving one RAII Registration per association.
4. Validate registration and identifier uniqueness within each Registry.
5. Read and modify values through static or dynamic access.
6. Notify consumers about successful modifications according to the callback contract.
7. Explicitly apply values when the application requests it.
8. Explicitly enumerate and persist values when the application requests it.
9. Restore values through a defined validation path when loading.
10. Explicitly apply restored values if required by the application.
11. Destroy Registration objects to unregister individual associations, or destroy a Registry to invalidate all of its remaining connections.
12. Destroy Setting objects only after all their active Registrations have been destroyed.

The same Setting state must be visible through every Registry in which it is registered. Registries remain independent: operations on one Registry do not implicitly operate on registrations in another Registry.

Registry destruction is not an application lifecycle event. It does not apply, save, or otherwise modify settings.

## 13. Agreed Design Decisions

The following decisions have been reviewed and selected. They define the initial implementation contract; public API refinements remain possible as real consumer use cases are validated.

1. **Hybrid declaration model:** support both statically accessible Setting objects and Settings owned by runtime instances. Both forms use the same underlying Setting model and state.
2. **External Setting ownership:** the consumer owns Setting objects. Registries do not own them.
3. **Non-owning registration:** a Registry stores non-owning associations to externally owned Settings.
4. **RAII registration:** registration returns a non-copyable, movable Registration object. Destroying it unregisters its association.
5. **Multiple Registries:** one Setting may be registered with multiple independent Registries simultaneously.
6. **Registry-local uniqueness:** duplicate Setting registrations and duplicate identifiers are rejected within one Registry. Different Registries have independent identifier namespaces.
7. **Explicit Setting lifetime contract:** the consumer must keep each Setting alive while any Registration referring to it remains active and until every in-flight operation using it has completed. Premature Setting destruction is unsupported.
8. **Shared Registry control state:** a Registry owns its internal control state; Registration objects retain weak references to it.
9. **Registry invalidation:** destroying a Registry invalidates its remaining Registration objects. Their later destruction is harmless. They do not reactivate against future Registries.
10. **Cleanup-only Registry destruction:** destroying a Registry does not invoke callbacks, apply settings, save values, or destroy Setting objects.
11. **Hybrid category assignment:** each Setting may derive its category path automatically from its identifier or receive an explicit category path independent of that identifier. Both modes may coexist in one Registry. The identifier remains the Setting's lookup identity; category assignment is organizational metadata.
12. **Automatic category delimiter:** periods (`.`) separate identifier segments for automatic grouping. All segments before the final segment form the category path; the final segment identifies the Setting within that path. An identifier without a period derives no category path and remains at the Registry root unless explicitly grouped.
13. **Optional category presentation metadata:** categories may optionally provide a display name, description, and ordering value. Automatically derived categories require no separate declaration or metadata. Category metadata is descriptive and does not alter category identity, Setting identifiers, or Setting values.
14. **Registry-scoped category metadata:** category definitions and presentation metadata belong to an individual Registry, not to a Setting. A Setting registered in multiple Registries may therefore have different category presentation metadata in each Registry without duplicating its underlying state.
15. **Explicit category path syntax:** explicit category paths use the period (`.`) as their hierarchy delimiter and must contain only non-empty segments. Empty paths are not explicit categories; root assignment is represented by omitting an explicit category.
16. **Category ordering:** Registry-scoped category metadata may provide an optional integer `Order`. Ordered categories appear first in ascending order; ties and unordered categories are resolved by ordinal, case-sensitive category-path comparison.
17. **Hierarchical category enumeration:** category enumeration exposes a tree with direct Settings and child categories. Settings are not duplicated into ancestor categories. Root Settings are enumerated separately. Enumeration order is deterministic.
18. **Explicit empty categories:** explicitly declared categories may exist without Settings until removed. Automatically derived categories exist only while required by registered Settings. Intermediate ancestors are represented as structural nodes and remain while needed by descendants or direct Settings.
19. **Strict identifier segment validation:** automatic grouping requires a non-empty identifier with no empty period-delimited segments. Leading periods, trailing periods, consecutive periods, and a period-only identifier are invalid. Identifiers without periods remain valid and belong to the Registry root unless explicitly grouped. Invalid identifiers are rejected without silent trimming, normalization, or repair.
20. **Identifier character set:** each identifier and category segment contains only ASCII letters, digits, underscores, or hyphens. Whitespace and all other characters are rejected.
21. **Identifier case sensitivity:** identifiers and category paths are case-sensitive and compared ordinally. Values that differ only by letter case are distinct.
22. **Initial dynamic value representation:** runtime values use `std::any` with exact type matching. Setting value types must be copy constructible and copy assignable; move construction and move assignment are optional optimizations, not requirements. Copy-only value types must remain supported by both typed and dynamic access.
23. **Change notification:** equivalent writes are suppressed when the value type supports equality comparison. Change callbacks run synchronously after mutation and receive previous and current values.
24. **Explicit application:** apply callbacks belong to Settings. Registry-level Apply and ApplyAll dispatch them explicitly; modification never applies a value automatically.
25. **Category metadata management:** SetCategoryMetadata creates or updates an explicit category and its Registry-scoped metadata. RemoveCategory removes the explicit declaration; a category still required by registered Settings or descendants remains as a structural category.
26. **Initial error model:** invalid paths and duplicate registrations throw std::invalid_argument. Dynamic missing-setting and type-mismatch operations report failure through optional or boolean return values.
27. **Initial thread-safety contract:** the library is not internally synchronized. Concurrent use requires external synchronization.
28. **Setting-owned validation:** each Setting may hold one optional validator shared by typed and dynamic mutation. The validator returns an optional error message; rejection throws std::invalid_argument before mutation or change notification. Installing a validator checks the current and default values, and clearing it restores unrestricted assignment. Registry does not own or override validation policy.
29. **Registry snapshots:** a Registry can capture a deterministic, identifier-ordered copy of its registered Setting values in a format-independent snapshot. Individual snapshot entries can be restored through the normal Setting mutation path, preserving exact type matching, validation, and change callbacks. Snapshot restoration does not apply values, persist data, or provide multi-entry transaction guarantees.
30. **Saved-state tracking:** each Setting maintains a saved-value baseline initialized from its default value. Equality-comparable values expose separate default-relative modification and saved-baseline-relative dirty queries. Consumers explicitly advance the baseline with `MarkSaved()` after successful persistence. Snapshot capture and restoration do not change this baseline.
31. **Registry dirty-state enumeration:** `GetDirtyStates()` reports each registered Setting's dirty state, using an absent optional value when equality comparison is unavailable. `MarkSaved(identifier)` advances one baseline. No bulk mark-saved operation is provided until its exception-safety and partial-commit behavior can be specified safely.

## 14. Future Design Areas

The initial API is implemented. Potential future work should be driven by concrete consumer requirements rather than added preemptively:

1. Cross-setting validation and transactional multi-setting constraints.
2. Optional thread-safe wrappers or synchronization policies.
3. Additional category query and mutation conveniences.
4. Static declaration conveniences that reduce cross-translation-unit initialization hazards.
5. Additional serialization adapters when a concrete consumer need justifies their dependencies and maintenance cost.
6. API/ABI stability and release compatibility guarantees after the public surface has matured.

These are possible extensions, not missing parts of the current implementation. The core remains intentionally independent of file I/O, UI frameworks, and application-specific persistence.

## 15. Implementation and Compatibility Status

The Setting, Registry, Registration, category, callback, snapshot, restoration, saved-state, and optional JSON adapter APIs described in this document are implemented.

The 0.1.0 preview has been built and tested on Windows x64 with MSVC in Debug and Release configurations. Linux and macOS presets are provided, but those platforms have not yet been validated.

The preview is suitable for consumer evaluation. It does not promise long-term API or ABI stability. Future changes should be guided by real usage, explicit design decisions, and focused regression tests.


## Optional JSON Adapter

The core remains independent of serialization libraries. Format integrations live in separate optional modules and depend on the core through its public Registry snapshot and restoration APIs.

The first integration is the optional nlohmann/json adapter:

- The adapter is exposed through `Paramount::Json` and `<Paramount/adapters/json.h>`.
- It is disabled by default and is enabled through `PARAMOUNTCPP_BUILD_JSON_ADAPTER`.
- The core target does not acquire a nlohmann/json dependency.
- The adapter serializes Setting identifiers and values only. Callbacks, validators, category metadata, defaults, dirty baselines, and application state are not serialized.
- A type-indexed codec registry provides built-in scalar conversions and explicit custom conversions.
- Deserialization accepts partial documents. Missing identifiers retain their current values; unknown identifiers are rejected by default and can optionally be ignored.
- All JSON values are decoded before Registry mutation begins. Restoration then uses `Registry::RestoreSnapshot()`, preserving normal validation and callback behavior and its documented non-transactional mutation semantics.
- Applying values and marking them saved remain explicit consumer operations. The adapter does not perform file I/O.

Additional format adapters may follow the same separation without adding their dependencies to the core.
