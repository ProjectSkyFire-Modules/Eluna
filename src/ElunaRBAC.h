/* This file is part of Project SkyFire. See LICENSE.md for copyright information. */
#pragma once
#include "AccountMgr.h"
#include "Config.h"

namespace ElunaRBAC
{
    enum Permission : uint32
    {
        RELOAD = 10200,
    };

    inline void Register()
    {
        sAccountMgr->RegisterModulePermissions("mod-eluna", {
            {RELOAD, "Command: reload eluna (mod-eluna)", AccountMgr::GetModulePermissionSecurity("Eluna.RBAC.Reload", AccountMgr::GetModulePermissionSecurity("Eluna.ReloadSecurityLevel", 3))},
        });
    }
}
