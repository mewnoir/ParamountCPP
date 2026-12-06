#include <Paramount/adapters/json.h>

#include <iostream>

int main()
{
    Paramount::Setting<int> WindowWidth{ "window.width", 1280 };

    Paramount::Registry Registry;
    auto Registration = Registry.Register(WindowWidth);

    Paramount::Adapters::Json::CodecRegistry Codecs;
    const auto Document = Paramount::Adapters::Json::Serialize(Registry, Codecs);

    WindowWidth.Set(1920);

    const auto Result = Paramount::Adapters::Json::Deserialize(
        Registry,
        Document,
        Codecs
    );

    if (!Result.Succeeded() || WindowWidth.Get() != 1280)
    {
        std::cerr
            << "Installed JSON adapter consumer failed. "
            << "Status: " << static_cast<int>(Result.Status)
            << ", restored count: " << Result.RestoredCount
            << ", current value: " << WindowWidth.Get()
            << ", message: " << Result.Message
            << ", document: " << Document.dump()
            << '\n';

        return 1;
    }

    return 0;
}
