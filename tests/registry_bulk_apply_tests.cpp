#include <Paramount/paramount.h>

#include <stdexcept>
#include <string>
#include <vector>

namespace
{
    void Require(bool condition)
    {
        if (!condition)
            throw std::runtime_error{ "A ParamountCPP bulk application test assertion failed." };
    }

    template <typename Function>
    void RequireThrows(Function&& function)
    {
        bool threw = false;

        try
        {
            function();
        }
        catch (const std::exception&)
        {
            threw = true;
        }

        Require(threw);
    }

    void TestApplyAllPreservesCompletedEffectsAfterException()
    {
        Paramount::Setting<int> alpha{ "settings.alpha", 1 };
        Paramount::Setting<int> beta{ "settings.beta", 2 };
        Paramount::Setting<int> gamma{ "settings.gamma", 3 };

        Paramount::Registry registry;
        auto alphaRegistration = registry.Register(alpha);
        auto betaRegistration = registry.Register(beta);
        auto gammaRegistration = registry.Register(gamma);

        std::vector<std::string> applied;
        const std::uint64_t throwingCallbackId = beta.AddOnApply(
            [&](const int&)
            {
                applied.emplace_back("beta");
                throw std::runtime_error{ "Expected apply callback failure." };
            }
        );

        alpha.AddOnApply(
            [&](const int&)
            {
                applied.emplace_back("alpha");
            }
        );
        gamma.AddOnApply(
            [&](const int&)
            {
                applied.emplace_back("gamma");
            }
        );

        RequireThrows([&] { registry.ApplyAll(); });
        Require(applied.size() == 2);
        Require(applied[0] == "alpha");
        Require(applied[1] == "beta");

        Require(beta.RemoveOnApply(throwingCallbackId));

        applied.clear();
        registry.ApplyAll();

        Require(applied.size() == 3);
        Require(applied[0] == "alpha");
        Require(applied[1] == "gamma");
    }
}

int main()
{
    TestApplyAllPreservesCompletedEffectsAfterException();
    return 0;
}
