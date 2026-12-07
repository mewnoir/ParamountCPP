<div class="hero" markdown>

# Settings that stay out of your way

ParamountCPP is being redesigned as a lightweight C++20 library built around direct, strongly typed settings members, optional categories, declarative callbacks, and format-independent serialization.

</div>

!!! warning "The 0.1.0 preview is being superseded"
    The current preview uses a string-identifier and Registry-centered API that is not the intended long-term interface. Do not adopt it for new projects. The replacement API is under development on the `redesign/declarative-settings-api` branch.

---

## Intended direction

- **Direct typed access**

  Access settings as ordinary C++ members without declaring or looking up string identifiers.

- **Optional categories**

  Organize settings into nested categories when useful, or declare them directly on the settings object.

- **Declarative callbacks**

  Attach change, apply, and validation callbacks using lambdas or existing callable functions.

- **Type-aware serialization**

  Support built-in C++ types and enums, with extensible converters for application-defined types.

- **Format independence**

  Keep the core independent of JSON, TOML, YAML, and other serialization formats.

## Development

The existing usage guides and API reference describe the previous preview implementation. They are retained temporarily for historical reference and will be replaced as the new API is implemented and validated.
