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

    void ExpectRelative(std::string_view root, std::string_view fullpath, std::string_view expected)
    {
        std::string_view actual = ElunaScriptRelativePath(root, fullpath);
        if (actual != expected)
        {
            std::cerr << "FAIL: " << root << " + " << fullpath << " -> " << actual << ", expected " << expected << '\n';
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

    // the scan root is the expanded folder, so a `~` in the configured path does not shift the cut
    ExpectRelative("/home/wow/lua_scripts", "/home/wow/lua_scripts/530/boss.lua", "530/boss.lua");
    ExpectRelative("/home/wow/lua_scripts", "/home/wow/lua_scripts/welcome.lua", "welcome.lua");
    ExpectRelative("lua_scripts", "lua_scripts/0/boss.lua", "0/boss.lua");
    ExpectRelative("lua_scripts/", "lua_scripts/0/boss.lua", "0/boss.lua");
    ExpectRelative("C:\\wow\\lua_scripts", "C:/wow/lua_scripts/0/boss.lua", "0/boss.lua");
    Expect(ElunaScriptRelativePath("/home/wow/lua_scripts", "/home/wow/lua_scripts/530/boss.lua"), 530);

    if (failures)
        return 1;
    std::cout << "script map id tests passed\n";
    return 0;
}
