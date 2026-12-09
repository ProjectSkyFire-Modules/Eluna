# SkyFire API differences

The current Eluna engine uses a SkyFire backend. These methods explicitly report that they are unavailable; they do not return placeholder results.

| Type | Method | Reason |
|---|---|---|
| Global | `AddTaxiPath` | SkyFire does not provide mutable DBC taxi storage. |
| Player | `IsInArenaTeam` | Arena teams were removed in MoP. |
| Player | `GetFreeTalentPoints` | MoP uses talent rows rather than spendable talent points. |
| Player | `SetFreeTalentPoints` | MoP uses talent rows rather than spendable talent points. |
| Player | `GetShieldBlockValue` | MoP uses percentage-based blocking rather than a flat shield block value. |
| Creature | `GetShieldBlockValue` | MoP uses percentage-based blocking rather than a flat shield block value. |
| SpellInfo | `GetPriority` | This field is not exposed by the SkyFire spell data model. |
| SpellInfo | `GetMaxTargetLevel` | This field is not present in the SkyFire spell data model. |
| SpellInfo | `GetAllowedMechanicMask` | SkyFire does not store this derived immunity metadata. |
| SpellInfo | `CanSpellProvideImmunityAgainstAura` | SkyFire does not expose the required precomputed immunity metadata. |
| SpellInfo | `SpellCancelsAuraEffect` | SkyFire does not expose the required precomputed immunity metadata. |

- `Player:SendShowMailBox` and `Player:SendAreaTriggerMessage`: the MoP backend has no corresponding server message implementation. Mailbox interaction and `SendNotification` remain available through their native paths.

## Hook behavior

SkyFire adapters connect the runtime's player, item, group, trade, mail,
packet, battleground, creature/gameobject, spell, network, grid, game-event,
and instance lifecycle hooks to native dispatch paths.

- Incoming packet filters may replace payloads or reject packets. Changing an
  opcode after native handler selection rejects the packet instead of rerouting it.
- Item removal is a notification; its return value does not cancel native storage
  operations, matching the upstream core integration.
- The free-talent-points event is inapplicable to MoP's talent rows. Use talent
  learning and reset events instead.
- Deletion notifications skip objects whose native creation never completed.

Automatic filesystem watching is unavailable in this backend; use the Eluna
reload command. SkyFire uses upstream callback-scoped userdata invalidation
rather than core weak-pointer tracking.
