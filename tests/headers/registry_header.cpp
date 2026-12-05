#include <Paramount/registry.h>

void CompileRegistryHeader()
{
    Paramount::Setting<int> setting{
        "header.registry",
        1
    };
    Paramount::Registry registry;
    auto registration = registry.Register(setting);

    registry.Get<int>("header.registry");
}
