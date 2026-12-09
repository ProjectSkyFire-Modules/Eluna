# SkyFire hook acceptance fixture

Run `skyfire_hook_adapters.lua` only against disposable copies of the world,
character, and authentication databases, with test bots enabled. It changes
skills, spells, inventory, GM flags, and levels, and transfers bots to Deadmines.
Do not install it in a live server script directory.

Expected markers cover mutable skill values across two Lua handlers, item add
and removal, packet rejection, learned spells, spell mitigation, creature
addition/removal, and instance initialization. Start a game event through the
isolated server console to exercise the game-event marker. Reload Eluna and
repeat startup checks before accepting the build.

The companion core has `hook_adapter_tests` for dispatch defaults, veto
propagation, packet rewrites and rejection, and gossip source cleanup.
