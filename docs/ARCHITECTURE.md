# ParamountCPP Architecture

## 1. Purpose

ParamountCPP is a C++20 library for defining, managing, accessing, and coordinating application settings.

The library is responsible for setting identity, type-aware values, lookup, change tracking, and lifecycle operations. The consuming application remains responsible for presentation, application-specific effects, and persistence.

The architecture must support two complementary access models:

- **Static access:** strongly typed settings exposed through C++ declarations or objects.
- **Dynamic access:** settings discovered and accessed at runtime through string identifiers.

Both access models should operate on the same underlying setting state. They must not create separate copies of a setting's value.

This document defines architectural boundaries and candidate behavior. It is not a finalized public API specification. Names, signatures, ownership details, and unresolved policies must be reviewed before implementation.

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

The library must define whether identifiers are case-sensitive and how invalid or duplicate identifiers are reported. These details remain open.

### 4.2 Registry or Manager

A registry (the final public name is undecided) coordinates the collection of registered settings.

Its responsibilities may include:

- Registering and unregistering settings.
- Enforcing identifier uniqueness.
- Finding settings by identifier.
- Enumerating registered settings.
- Providing a common state for static and dynamic access.
- Coordinating bulk operations and lifecycle notifications.

The registry should not own unrelated application services.

A key design decision is whether the registry owns setting objects, observes externally owned setting declarations, or uses a hybrid model. The selected model must make destruction and registration lifetime safe and predictable.

### 4.3 Static Access

The static API should let application code refer to a setting through a strongly typed C++ object or declaration rather than repeating string identifiers.

A candidate usage shape is:

```cpp
// Illustrative only; not a proposed finalized API.
Setting<int> WindowWidth{ "window.width", 1280 };
```

The exact declaration mechanism is undecided. Possibilities include a setting object registered with a manager, a declaration helper, or a compile-time descriptor.

Regardless of syntax:

- The value type must be preserved.
- The setting must resolve to the same underlying state used by dynamic lookup.
- Registration and lifetime must not depend on fragile static initialization ordering.
- The API must clearly define what happens when a setting is not registered or its manager is unavailable.

### 4.4 Dynamic Access

The dynamic API should allow consumers to locate settings by string identifier.

Expected capabilities include:

- Checking whether an identifier exists.
- Inspecting a setting's runtime type.
- Reading a value when the requested type matches.
- Updating a value when the supplied type matches.
- Enumerating settings for generic tools and persistence adapters.

Type mismatches, missing identifiers, and invalid values must be reported explicitly. The library should not silently coerce arbitrary types.

The representation used for runtime values is open. Candidate approaches include type-erased values with checked typed access, a constrained value variant, or another mechanism. The choice should account for extensibility, ABI expectations, implementation complexity, and the set of supported value types.

## 5. Value and Type Model

The initial type model should be intentionally conservative.

Before implementation, define:

- Which built-in types are supported.
- Whether user-defined types can be registered.
- Whether containers such as vectors are supported directly or through user-defined types.
- Whether values must be copyable.
- How equality is determined for change detection.
- Whether validation is part of a setting or a separate policy.
- How invalid values and failed updates are represented.

A successful update should have a clearly defined point at which the stored value changes. A rejected update must leave the previous value intact.

The API should distinguish a value being different from its previous value from an update request that writes an equivalent value. Whether equivalent writes emit notifications is an explicit policy decision.

## 6. Modification, Application, and Persistence

These are separate operations and must remain separate in the architecture.

### 6.1 Modification

Modification changes the value stored by ParamountCPP.

A successful modification may produce a change notification. It must not implicitly apply application behavior or persist data.

The callback contract must define:

- Whether notification happens before or after the stored value changes.
- Whether callbacks receive old and new values.
- Whether callbacks run synchronously.
- What happens when a callback fails or throws.
- Whether callbacks may modify settings recursively.
- How callback registration and removal interact with an active notification.

### 6.2 Application

Application transfers stored settings into the effective runtime state of the consuming application.

The library may provide explicit apply operations and application callbacks, but it cannot know how a consuming application should update its renderer, audio system, input system, or other services.

Application must be explicitly requested by the consumer. It must not be conflated with modification or persistence.

The design must decide whether application callbacks belong to individual settings, a registry-level apply pass, or both. It must also define ordering and partial-failure behavior for bulk application.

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

## 7. Callbacks and Lifetime

Callbacks are integration points, not a substitute for a defined lifecycle.

Before implementation, specify:

- Callback ownership and storage.
- Registration and unregistration behavior.
- Whether callbacks are copied before invocation.
- Whether callbacks can unregister themselves.
- Whether callbacks can register other callbacks.
- Re-entrancy rules.
- Exception and error propagation.
- Destruction behavior when a setting or manager is removed.
- Whether callback invocation is synchronous.
- Thread-safety guarantees.

No callback should be allowed to retain an undocumented reference to a temporary value or an object whose lifetime is not guaranteed.

The initial implementation should prefer a simple, documented execution model over implicit asynchronous behavior.

## 8. Bulk Operations and Change Tracking

Bulk operations may be useful for loading, resetting, applying, or saving multiple settings.

Their semantics must be designed explicitly:

- Is the operation atomic, best-effort, or partially successful?
- Are notifications emitted per setting or as one batch?
- Is callback ordering deterministic?
- Can validation reject individual entries?
- Can a consumer inspect all failures?
- Does a bulk restore apply values immediately, or only update stored values?

Change tracking may also be useful for determining which settings differ from their defaults or last saved state. These are distinct comparisons and should not be conflated:

- Current value versus default value.
- Current value versus last persisted value.

The library should not add dirty-state tracking until its meaning and ownership are clear.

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

The public API should use a consistent error model. Whether that model uses result objects, error codes, exceptions, or a combination remains undecided.

Do not silently ignore failures in operations where the consumer needs to know whether a setting was read, changed, applied, or restored.

## 10. Thread Safety

Thread-safety guarantees are not yet defined.

The design must decide whether ParamountCPP is:

- Single-threaded by contract.
- Safe for concurrent reads but requires externally synchronized writes.
- Internally synchronized for selected operations.
- Fully synchronized, including callback execution.

Thread safety must account for callbacks and object lifetime, not only value storage. The library should not claim thread safety merely because individual value operations use a mutex.

A simple initial contract is preferable to broad guarantees that are difficult to uphold.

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

1. Define settings and their identifiers, types, and initial values.
2. Make settings available to a registry or manager.
3. Validate registration and identifier uniqueness.
4. Read and modify values through static or dynamic access.
5. Notify consumers about successful modifications according to the callback contract.
6. Explicitly apply values when the application requests it.
7. Explicitly enumerate and persist values when the application requests it.
8. Restore values through a defined validation path when loading.
9. Explicitly apply restored values if required by the application.
10. Unregister or destroy settings according to documented ownership rules.

The same setting state must be visible through both static and dynamic access throughout its lifetime.

## 13. Open Design Decisions

The following decisions must be resolved before substantial implementation:

1. **Ownership:** Does the registry own settings, do setting objects own their state, or is there a hybrid?
2. **Declaration model:** What is the ergonomic and safe way to declare statically accessible settings?
3. **Dynamic value representation:** How are runtime types and values represented?
4. **Supported types:** Which built-in and user-defined types are supported initially?
5. **Registration scope:** Is there one registry, multiple independent registries, or a default registry plus explicit instances?
6. **Identifier rules:** Are identifiers case-sensitive, and how are duplicates handled?
7. **Callbacks:** Are callbacks per setting, per registry, or both? What is their execution and error model?
8. **Application:** Is apply performed per setting, in bulk, or through both mechanisms?
9. **Persistence access:** What is the smallest API that supports enumeration, typed reads, and restoration without imposing a format?
10. **Validation:** How are constraints and rejected values represented?
11. **Change tracking:** Is dirty-state tracking needed, and relative to which baseline?
12. **Thread safety:** What guarantees are realistic for the first release?
13. **Error model:** How do public operations communicate failures?

These are design questions, not implied commitments. They should be resolved based on concrete usage examples before public signatures are fixed.

## 14. Recommended Design Review Sequence

To keep the API focused, review the architecture in this order:

1. Define representative usage scenarios for static and dynamic access.
2. Decide ownership, registry scope, and setting lifetime.
3. Decide the type-erasure and supported-type model.
4. Define modification, callback, and validation semantics.
5. Define explicit application behavior.
6. Define persistence enumeration and restoration.
7. Define bulk operations, errors, and thread-safety guarantees.
8. Derive public classes, templates, functions, and headers from the agreed behavior.
9. Add API examples and focused tests before expanding implementation.

No substantial settings implementation should begin until the central ownership, access, and lifecycle decisions have been reviewed.
