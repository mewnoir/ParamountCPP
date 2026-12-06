#include <Paramount/adapters/json.h>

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

    return Result.Succeeded() && WindowWidth.Get() == 1280
        ? 0
        : 1;
}
