# Eluna for Project SkyFire

This separate project owns the optional Eluna runtime: Lua engine sources,
Lua dependency, configuration, example scripts, extensions, and installation.
The core has no Eluna build definition or startup call. The module registers
its bridges through the normal generated module loader.

## Add to a core checkout

The module must occupy modules/mod-eluna because that directory name determines
its generated loader function. With a core checkout that includes the pinned
submodule, run:

```sh
git submodule update --init --recursive modules/mod-eluna
```

For a compatible core without that submodule, clone it manually:

```sh
git clone https://github.com/ProjectSkyFire-Modules/Eluna.git modules/mod-eluna
```

This requires the companion SkyFire integration for global script providers,
map lifecycle hooks, module-owned object data, and native query metadata. Older cores with built-in Eluna cannot use this as a drop-in module.
This is a compiled worldserver module, not a separate server daemon.

## Build and install

Configure with -DMODULES=ON -DMOD_ELUNA=ON, then build and INSTALL normally.
MOD_ELUNA defaults to OFF. MODULES=OFF, MOD_ELUNA=OFF, or removing this
module folder excludes the runtime and its Lua dependency. The old ELUNA
CMake option is accepted as a migration default; an explicit MOD_ELUNA wins.

INSTALL supplies eluna.conf.dist beside worldserver.conf.dist and stages
lua_scripts with the existing startup example and extensions. Windows builds
also stage these beside the server binaries. Existing eluna.conf is not
overwritten.

Copy eluna.conf.dist to eluna.conf beside the active worldserver.conf
(including a custom path selected with -c), then set Eluna.Enabled = 1.
The module loads this file during the normal configuration hook and starts Lua
after C++ script registration. Lua world events and timed events keep using the
existing WorldScript bridge.

Eluna.ScriptPath defaults to lua_scripts, relative to the worldserver
working directory. Linux INSTALL uses CONF_DIR/lua_scripts; set an absolute
script path if the process runs from another directory.

## Migration

Move Eluna.Enabled and Eluna.ScriptPath from worldserver.conf to
eluna.conf. Existing settings in worldserver.conf are still read when the
module config is absent. The shipped module config uses the same [worldserver]
section so its values override the old settings.

Restart worldserver to enable or disable the runtime. Config reload reloads the
module config and dispatches the existing Lua config event, but does not tear
down or create the Lua engine mid-session. Script-path changes take effect on
the next engine restart. The engine now follows the current upstream multistate architecture. World
and map callbacks run in their respective Lua states. See
[SkyFire API differences](SKYFIRE_API_LIMITATIONS.md) for MoP backend differences.
The upstream revision is recorded in UPSTREAM.json.

The upgrade is deployed on the test server. The Release build, 71 core tests,
and isolated Lua startup, GUID, query, timer, reload, and bot-login checks pass.
Native SkyFire hook adapters are included. Backend differences are documented
in SKYFIRE_API_LIMITATIONS.md.

## Validation

Ubuntu CI builds and installs the enabled module and checks its config and Lua
assets. For runtime acceptance, enable the module, confirm the startup smoke
message, exercise a timed/world event, reload configuration, and restart with
the module disabled. Run a separate core build with MODULES=OFF to verify the
standalone boundary.

## Command permissions

Commands register their own RBAC IDs at runtime; no auth SQL is needed. Defaults are set by the `Eluna.RBAC.*` options in this module's config. Each command can be granted or denied independently using the normal `.rbac account` commands. Overrides are saved in `mod-eluna.permissions` under `ModuleRBAC.StatePath` (default: `module_rbac` beside worldserver.conf). Keep this directory writable by worldserver, private, and backed up. Use one state directory per worldserver process. `.reload rbac` reloads these files; changing the state directory requires a restart.

- `10200`: `reload eluna` (default security 3).

IDs ending in 90-93 are module default-role bundles. Revoking an account override returns the command to its configured default. Explicit denies override default roles. Console remains controlled by each command's existing console setting. Never reuse IDs for different commands.
