/*
* Copyright (C) 2010 - 2024 Eluna Lua Engine <https://elunaluaengine.github.io/>
* This program is free software licensed under GPL version 3
* Please see the included DOCS/LICENSE.md for more information
*/

#ifndef _ELUNA_SCRIPT_PATH_H
#define _ELUNA_SCRIPT_PATH_H

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string_view>
#include <system_error>

// Path of a script relative to the script folder root: the root prefix and the '/' after it removed.
// root must be the folder the scan started from, after any `~` expansion. Cut by length, not by
// comparing text: scanned paths use forward slashes while a configured Windows root may use backslashes.
inline std::string_view ElunaScriptRelativePath(std::string_view root, std::string_view fullpath)
{
    fullpath.remove_prefix(std::min(root.size(), fullpath.size()));
    while (!fullpath.empty() && fullpath.front() == '/')
        fullpath.remove_prefix(1);
    return fullpath;
}

// Map id for a script, from its path relative to the script folder ('/'-separated).
// A first-level folder named by a whole integer of -1 or more limits the script to that map;
// any other script, including one directly in the script folder, loads on all maps (-1).
inline int32_t ElunaScriptMapId(std::string_view relativePath)
{
    size_t slash = relativePath.find('/');
    if (slash == std::string_view::npos)
        return -1;

    const char* first = relativePath.data();
    const char* last = first + slash;
    int32_t mapId = -1;
    auto [ptr, ec] = std::from_chars(first, last, mapId);

    // from_chars stops at the first non-digit, so require it to consume the whole folder name
    if (ec != std::errc() || ptr != last || mapId < -1)
        return -1;

    return mapId;
}

#endif
