/*
* This file is part of Project SkyFire https://www.projectskyfire.org.
* See LICENSE.md file for Copyright information
*/

#include "ElunaScriptPath.h"
#include <iostream>

namespace
{
    int failures = 0;

    void Expect(std::string_view path, int32_t expected)
    {
        int32_t actual = ElunaScriptMapId(path);
        if (actual != expected)
        {
            std::cerr << "FAIL: " << path << " -> " << actual << ", expected " << expected << '\n';
            ++failures;
        }
    }
}

int main()
{
    // scripts directly in the script folder load on all maps, even with a leading number
    Expect("welcome.lua", -1);
    Expect("123_welcome.lua", -1);
    Expect("123", -1);

    // a first-level folder named by a map id limits its scripts to that map
    Expect("0/boss.lua", 0);
    Expect("123/boss.lua", 123);
    Expect("-1/any.lua", -1);
    Expect("530/sub/deeper.lua", 530);

    // any other folder name loads on all maps
    Expect("123_events/boss.lua", -1);
    Expect("1abc/boss.lua", -1);
    Expect("events/123/boss.lua", -1);
    Expect("-2/boss.lua", -1);
    Expect("99999999999/boss.lua", -1);
    Expect("/boss.lua", -1);

    if (failures)
        return 1;
    std::cout << "script map id tests passed\n";
    return 0;
}
