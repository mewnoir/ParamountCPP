# Using ParamountCPP

This guide demonstrates namespace-scope Settings, instance-owned Settings, dynamic access, callbacks, and the lifetime relationship between Settings, Registries, and Registrations.

## Define Settings

Settings can be declared at namespace scope when they represent application-wide configuration:

\`\`\`cpp
namespace ApplicationSettings
{
    inline Paramount::Setting<int> WindowWidth{
        "window.width",
        1280
    };

    inline Paramount::Setting<bool> VSync{
        "graphics.vsync",
        true
    };
}
\`\`\`

They can also be members of an application-owned object:

\`\`\`cpp
class UserPreferences
{
public:
    Paramount::Setting<std::string> ProfileName{
        "profile.name",
        "Default"
    };
};
\`\`\`

A Setting owns its value, default value, and callbacks. The application owns the Setting object itself.

## Register Settings

A Registry provides dynamic lookup and bulk operations. Registering a Setting returns a move-only RAII object:

\`\`\`cpp
UserPreferences preferences;
Paramount::Registry registry;

auto widthRegistration = registry.Register(ApplicationSettings::WindowWidth);
auto vsyncRegistration = registry.Register(ApplicationSettings::VSync);
auto profileRegistration = registry.Register(preferences.ProfileName);
\`\`\`

The Setting must outlive every active Registration that refers to it. Declare the Setting before its Registry and declare Registration objects after the Registry when they are local variables. C++ destroys local variables in reverse declaration order, so the registrations are released before the Registry and Settings.

A Setting may be registered with multiple Registries. Each Registry has its own identifier namespace and category metadata, while all Registries observe the same Setting value and callbacks.

## Typed and Dynamic Access

Typed code accesses the Setting directly:

\`\`\`cpp
ApplicationSettings::WindowWidth.Set(1920);
const int width = ApplicationSettings::WindowWidth.Get();
\`\`\`

Dynamic code uses the Registry and an exact runtime type:

\`\`\`cpp
registry.Set("window.width", std::any{ 2560 });

const auto width = registry.Get<int>("window.width");
if (width)
{
    // Use the retrieved value.
}
\`\`\`

Dynamic reads return an empty \`std::optional\` when the identifier is missing or the requested type does not match. Dynamic writes return \`false\` when the identifier is missing or the supplied \`std::any\` contains a different type. No implicit type conversion is performed.

\`Registry::Set\` reports whether the identifier and value type were accepted. It returns \`true\` even when an equality-comparable Setting already contains the supplied value and no change notification is emitted.

## Change and Apply Callbacks

Change callbacks run synchronously after a value changes:

\`\`\`cpp
ApplicationSettings::WindowWidth.AddOnChanged(
    [](const int& previous, const int& current)
    {
        // React to the stored value changing.
    }
);
\`\`\`

Apply callbacks are separate. They run only when the application explicitly applies a Setting:

\`\`\`cpp
ApplicationSettings::WindowWidth.AddOnApply(
    [](const int& width)
    {
        // Update the application's effective window size.
    }
);

registry.Apply("window.width");
registry.ApplyAll();
\`\`\`

Callback lists are snapshotted before invocation. Adding or removing callbacks during an invocation affects later invocations, not the active snapshot. Re-entrant Setting modifications are permitted. Callback exceptions propagate to the caller; they do not roll back a value that has already changed.

## Persistence Boundary

ParamountCPP does not read or write configuration files. A consumer can enumerate identifiers with \`Registry::GetSettingIdentifiers\`, retrieve values through typed or dynamic access, and serialize them using its chosen format and storage system.

Restoring a value should use the normal Setting or Registry mutation path so that type checking and change callbacks remain consistent. Applying and persisting values remain explicit, independent consumer operations.

## Build the Installed-Package Example

The repository contains a complete example in \`examples/basic_usage\`. It is also built and executed by the \`ParamountCPPInstallConsumer\` CTest test, which installs the current build into a temporary prefix and configures the example through \`find_package(ParamountCPP CONFIG REQUIRED)\`.

To build it manually after installing ParamountCPP:

\`\`\`powershell
cmake -S examples/basic_usage -B out/example-build -DCMAKE_PREFIX_PATH="$PWD/out/install/x64-debug"
cmake --build out/example-build
ctest --test-dir out/example-build --output-on-failure
\`\`\`
