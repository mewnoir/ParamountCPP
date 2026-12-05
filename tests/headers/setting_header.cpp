#include <Paramount/setting.h>

void CompileSettingHeader()
{
    Paramount::Setting<int> setting{
        "header.setting",
        1
    };

    setting.Set(2);
}
