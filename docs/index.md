<div class="hero" markdown>

# Settings that stay out of your way

ParamountCPP is a C++20 library being redesigned around direct, strongly typed settings members, optional categories, declarative callbacks, and format-independent serialization.

</div>

!!! warning "Development preview"
    The declarative API is under active development and is not ready for adoption. The previous 0.1.0 preview API is being superseded. No stable release is available.

## The essentials

- **Direct typed access:** use ordinary C++ member names instead of string keys.
- **Optional categories:** declare settings at the root or organize them into nested categories.
- **Declarative callbacks:** connect lambdas, function pointers, and compatible callables.
- **Type-aware serialization:** use built-in and user-defined converters.
- **Format independence:** keep the core independent from JSON and other serialization formats.

## Example

```cpp
class ApplicationSettings : public Paramount::Settings
{
public:
    PARAMOUNT_SETTING(int, WindowWidth, 1280);
    PARAMOUNT_SETTING(bool, VSync, true);

    PARAMOUNT_CATEGORY(Window,
    {
        PARAMOUNT_SETTING(int, Width, 1280);
        PARAMOUNT_SETTING(int, Height, 720);
    });
};
```

## Documentation

- [Getting Started](getting-started.md)
- [Usage Guide](USAGE.md)
- [Architecture](ARCHITECTURE.md)
- [JSON Adapter Design](JSON_ADAPTER.md)
- [C++ API Reference](api-reference.md)
