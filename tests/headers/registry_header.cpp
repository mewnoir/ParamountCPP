#include <Paramount/registry.h>

void CompileRegistryHeader()
{
    Paramount::Setting<int> setting{
        "header.registry",
        1
    };
    Paramount::Registry registry;
    auto registration = registry.Register(setting);

    if (!registration.IsActive())
        return;

    registry.Get<int>("header.registry");
}
