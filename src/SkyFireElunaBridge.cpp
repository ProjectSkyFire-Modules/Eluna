#include "ElunaRBAC.h"
#include "SkyFireElunaBridge.h"
#include "LuaEngine.h"
#include "ElunaConfig.h"
#include "ElunaLoader.h"
#include "ElunaMgr.h"
#include "ElunaIncludes.h"
#include "Config.h"
#include "ElunaEventMgr.h"
#include "GameObjectAI.h"
#include "BindingMap.h"
#include "LuaValue.h"
#include <filesystem>
#include <set>
#include <mutex>

namespace
{
    std::recursive_mutex stateMutex;
    std::set<ElunaInfoKey, bool(*)(ElunaInfoKey, ElunaInfoKey)> states(
        [](ElunaInfoKey a, ElunaInfoKey b) { return a.value < b.value; });
    ElunaInfoKey const globalKey = ElunaInfoKey::MakeGlobalKey(0);

    ElunaInfoKey Key(Map const* map)
    { return map ? ElunaInfoKey::MakeKey(map->GetId(), map->GetInstanceId()) : globalKey; }
    Eluna* Create(Map* map)
    {
        std::lock_guard<std::recursive_mutex> lock(stateMutex);
        if (!sElunaConfig->IsElunaEnabled() || (map && !sElunaConfig->ShouldMapLoadEluna(map->GetId()))) return nullptr;
        auto key = Key(map);
        sElunaMgr->Create(map, ElunaInfo(key));
        states.insert(key);
        return sElunaMgr->Get(key);
    }
}

Eluna* SkyFireWorldEluna()
{
    std::lock_guard<std::recursive_mutex> lock(stateMutex);
    return sElunaMgr->Get(globalKey);
}
Eluna* SkyFireElunaFor(Map const* map)
{
    std::lock_guard<std::recursive_mutex> lock(stateMutex);
    return sElunaMgr->Get(Key(map));
}
Eluna* SkyFireElunaFor(WorldObject const* object)
{ return object && object->FindMap() ? SkyFireElunaFor(object->FindMap()) : nullptr; }
void SkyFireReloadEluna(int mapId)
{
    std::lock_guard<std::recursive_mutex> lock(stateMutex);
    for (auto key : states)
        if (mapId == RELOAD_ALL_STATES || (mapId == RELOAD_GLOBAL_STATE && key.IsGlobal()) ||
            (mapId >= 0 && !key.IsGlobal() && key.GetMapId() == uint32(mapId)))
            if (Eluna* engine = sElunaMgr->Get(key)) engine->ReloadEluna();
}

class SkyFireElunaWorld : public WorldScript
{
public:
    SkyFireElunaWorld() : WorldScript("mod_eluna_world") { }
    void OnConfigLoad(bool reload) override
    {
        std::lock_guard<std::recursive_mutex> lock(stateMutex);
        auto path = std::filesystem::path(sConfigMgr->GetFilename()).parent_path() / "eluna.conf";
        sConfigMgr->LoadMore(path.string().c_str());
        ElunaRBAC::Register();
        bool wasEnabled = SkyFireWorldEluna() != nullptr;
        if (!reload)
        {
            sElunaConfig->Initialize();
            if (sElunaConfig->IsElunaEnabled()) { sElunaLoader->LoadScripts(); Create(nullptr); }
        }
        else if (wasEnabled != sConfigMgr->GetBoolDefault("Eluna.Enabled", false))
            SF_LOG_WARN("eluna", "Changing Eluna.Enabled requires a worldserver restart.");
        if (Eluna* engine = SkyFireWorldEluna()) engine->OnConfigLoad(reload);
    }
    void OnUpdate(uint32 diff) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* engine = SkyFireWorldEluna()) { engine->UpdateEluna(diff); engine->OnWorldUpdate(diff); } }
    void OnStartup() override { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnStartup(); }
    void OnShutdown() override { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnShutdown(); }
    void OnOpenStateChange(bool open) override { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnOpenStateChange(open); }
    void OnShutdownInitiate(ShutdownExitCode code, ShutdownMask mask) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnShutdownInitiate(code, mask); }
    void OnShutdownCancel() override { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnShutdownCancel(); }
};

class SkyFireElunaMaps : public GlobalScript
{
public:
    SkyFireElunaMaps() : GlobalScript("mod_eluna_maps") { }
    InstanceScript* GetInstanceScript(InstanceMap* map) override
    { if (Eluna* engine = SkyFireElunaFor(map)) return engine->GetInstanceData(map); return nullptr; }
    CreatureAI* GetCreatureAI(Creature* creature) override
    { if (Eluna* engine = SkyFireElunaFor(creature)) return engine->GetAI(creature); return nullptr; }
    GameObjectAI* GetGameObjectAI(GameObject* object) override
    { if (Eluna* engine = SkyFireElunaFor(object)) return engine->GetAI(object); return nullptr; }
    void OnMapCreate(Map* map) override
    { if (Eluna* engine = Create(map)) engine->OnCreate(map); }
    void OnMapDestroy(Map* map) override
    {
        if (Eluna* engine = SkyFireElunaFor(map)) engine->OnDestroy(map);
        std::lock_guard<std::recursive_mutex> lock(stateMutex);
        auto key = Key(map); states.erase(key); sElunaMgr->Destroy(key);
    }
    void OnMapUpdate(Map* map, uint32 diff) override
    { if (Eluna* engine = SkyFireElunaFor(map)) { engine->UpdateEluna(diff); engine->OnMapUpdate(map, diff); } }
};

class SkyFireElunaPlayers : public PlayerScript
{
public:
    SkyFireElunaPlayers() : PlayerScript("mod_eluna_players") { }
    void OnLogin(Player* player, bool firstLogin) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) { if (firstLogin) e->OnFirstLogin(player); e->OnLogin(player); } }
    void OnPVPKill(Player* killer, Player* killed) override
    { if (Eluna* e = SkyFireElunaFor(killer)) e->OnPVPKill(killer, killed); }
    void OnCreatureKill(Player* killer, Creature* killed) override
    { if (Eluna* e = SkyFireElunaFor(killer)) e->OnCreatureKill(killer, killed); }
    void OnPlayerKilledByCreature(Creature* killer, Player* killed) override
    { if (Eluna* e = SkyFireElunaFor(killed)) e->OnPlayerKilledByCreature(killer, killed); }
    void OnLevelChanged(Player* player, uint8 oldLevel) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnLevelChanged(player, oldLevel); }
    void OnTalentsReset(Player* player, bool noCost) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnTalentsReset(player, noCost); }
    void OnMoneyChanged(Player* player, int64& amount) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnMoneyChanged(player, amount); }
    void OnGiveXP(Player* player, uint32& amount, Unit* victim) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnGiveXP(player, amount, victim); }
    void OnReputationChange(Player* player, uint32 faction, int32& standing, bool incremental) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnReputationChange(player, faction, standing, incremental); }
    void OnDuelRequest(Player* target, Player* challenger) override
    { if (Eluna* e = SkyFireElunaFor(target)) e->OnDuelRequest(target, challenger); }
    void OnDuelStart(Player* first, Player* second) override
    { if (Eluna* e = SkyFireElunaFor(first)) e->OnDuelStart(first, second); }
    void OnDuelEnd(Player* winner, Player* loser, DuelCompleteType type) override
    { if (Eluna* e = SkyFireElunaFor(winner)) e->OnDuelEnd(winner, loser, type); }
    void OnEmote(Player* player, uint32 emote) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnEmote(player, emote); }
    void OnTextEmote(Player* player, uint32 text, uint32 number, uint64 guid) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnTextEmote(player, text, number, ElunaGuid(guid)); }
    void OnSpellCast(Player* player, Spell* spell, bool skipCheck) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnSpellCast(player, spell, skipCheck); }
    void OnLogout(Player* player) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnLogout(player); }
    void OnCreate(Player* player) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnCreate(player); }
    void OnDelete(uint64 guid) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnDelete(GUID_LOPART(guid)); }
    void OnSave(Player* player) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnSave(player); }
    void OnBindToInstance(Player* player, DifficultyID difficulty, uint32 map, bool permanent) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnBindToInstance(player, difficulty, map, permanent); }
    void OnUpdateZone(Player* player, uint32 zone, uint32 area) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnUpdateZone(player, zone, area); }
    void OnMapChanged(Player* player) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnMapChanged(player); }
};

class SkyFireElunaGuilds : public GuildScript
{
public:
    SkyFireElunaGuilds() : GuildScript("mod_eluna_guilds") { }
    void OnAddMember(Guild* guild, Player* player, uint8& plRank) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnAddMember(guild, player, plRank); }
    void OnRemoveMember(Guild* guild, Player* player, bool isDisbanding, bool isKicked) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnRemoveMember(guild, player, isDisbanding); }
    void OnMOTDChanged(Guild* guild, const std::string& newMotd) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnMOTDChanged(guild, newMotd); }
    void OnInfoChanged(Guild* guild, const std::string& newInfo) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnInfoChanged(guild, newInfo); }
    void OnCreate(Guild* guild, Player* leader, const std::string& name) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnCreate(guild, leader, name); }
    void OnDisband(Guild* guild) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnDisband(guild); }
    void OnMemberWitdrawMoney(Guild* guild, Player* player, uint64& amount, bool isRepair) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnMemberWitdrawMoney(guild, player, amount, isRepair); }
    void OnMemberDepositMoney(Guild* guild, Player* player, uint64& amount) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnMemberDepositMoney(guild, player, amount); }
    void OnItemMove(Guild* guild, Player* player, Item* pItem, bool isSrcBank, uint8 srcContainer, uint8 srcSlotId, bool isDestBank, uint8 destContainer, uint8 destSlotId) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnItemMove(guild, player, pItem, isSrcBank, srcContainer, srcSlotId, isDestBank, destContainer, destSlotId); }
    void OnEvent(Guild* guild, uint8 eventType, uint32 playerGuid1, uint32 playerGuid2, uint8 newRank) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnEvent(guild, eventType, playerGuid1, playerGuid2, newRank); }
    void OnBankEvent(Guild* guild, uint8 eventType, uint8 tabId, uint32 playerGuid, uint32 itemOrMoney, uint16 itemStackCount, uint8 destTabId) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnBankEvent(guild, eventType, tabId, playerGuid, itemOrMoney, itemStackCount, destTabId); }
};

class SkyFireElunaGroups : public GroupScript
{
public:
    SkyFireElunaGroups() : GroupScript("mod_eluna_groups") { }
    void OnAddMember(Group* group, uint64 guid) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnAddMember(group, guid); }
    void OnInviteMember(Group* group, uint64 guid) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnInviteMember(group, guid); }
    void OnRemoveMember(Group* group, uint64 guid, RemoveMethod method, uint64 kicker, const char* reason) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnRemoveMember(group, guid, uint8(method)); }
    void OnChangeLeader(Group* group, uint64 newLeaderGuid, uint64 oldLeaderGuid) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnChangeLeader(group, newLeaderGuid, oldLeaderGuid); }
    void OnDisband(Group* group) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnDisband(group); }
};

class SkyFireElunaVehicles : public VehicleScript
{
public:
    SkyFireElunaVehicles() : VehicleScript("mod_eluna_vehicles") { }
    void OnInstall(Vehicle* veh) override
    { if (Eluna* e = SkyFireElunaFor(veh->GetBase())) e->OnInstall(veh); }
    void OnUninstall(Vehicle* veh) override
    { if (Eluna* e = SkyFireElunaFor(veh->GetBase())) e->OnUninstall(veh); }
    void OnInstallAccessory(Vehicle* veh, Creature* accessory) override
    { if (Eluna* e = SkyFireElunaFor(veh->GetBase())) e->OnInstallAccessory(veh, accessory); }
    void OnAddPassenger(Vehicle* veh, Unit* passenger, int8 seatId) override
    { if (Eluna* e = SkyFireElunaFor(veh->GetBase())) e->OnAddPassenger(veh, passenger, seatId); }
    void OnRemovePassenger(Vehicle* veh, Unit* passenger) override
    { if (Eluna* e = SkyFireElunaFor(veh->GetBase())) e->OnRemovePassenger(veh, passenger); }
};

class SkyFireElunaInteractions : public GlobalScript
{
public:
    SkyFireElunaInteractions() : GlobalScript("mod_eluna_interactions") { }
    void OnGridUnload(Map* map) override
    { if (Eluna* e = SkyFireElunaFor(map)) e->OnGridUnload(map); }

    void OnGridLoad(Map* map) override
    { if (Eluna* e = SkyFireElunaFor(map)) e->OnGridLoad(map); }

    void OnGameEventStop(uint32 event) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnGameEventStop(event); }

    void OnGameEventStart(uint32 event) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnGameEventStart(event); }

    void OnPlayerGossipSelected(Player* player, uint32 menu, uint32 sender, uint32 action, std::string const& code) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->HandleGossipSelectOption(player, menu, sender, action, code); }

    void OnItemGossipSelected(Player* player, Item* item, uint32 sender, uint32 action, std::string const& code) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->HandleGossipSelectOption(player, item, sender, action, code); }

    void OnEffectCalcAbsorb(Spell* spell, DamageInfo const& info, uint32& resist, int32& absorb) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) e->OnEffectCalcAbsorb(spell, info, resist, absorb); }

    void OnGameObjectDialog(Player* player, GameObject* object) override
    { if (Eluna* e = SkyFireElunaFor(object)) e->GetDialogStatus(player, object); }

    void OnCreatureDialog(Player* player, Creature* object) override
    { if (Eluna* e = SkyFireElunaFor(object)) e->GetDialogStatus(player, object); }

    void OnWeatherChanged(Weather* weather, uint32 state, float grade) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnChange(weather, weather->GetZone(), WeatherState(state), grade); }

    void OnDummyGameObject(Unit* caster, uint32 spell, uint8 index, GameObject* target) override
    { if (Eluna* e = SkyFireElunaFor(caster)) e->OnDummyEffect(caster, spell, SpellEffIndex(index), target); }

    void OnDummyCreature(Unit* caster, uint32 spell, uint8 index, Creature* target) override
    { if (Eluna* e = SkyFireElunaFor(caster)) e->OnDummyEffect(caster, spell, SpellEffIndex(index), target); }

    void OnDummyItem(Unit* caster, uint32 spell, uint8 index, Item* target) override
    { if (Eluna* e = SkyFireElunaFor(caster)) e->OnDummyEffect(caster, spell, SpellEffIndex(index), target); }

    bool OnObjectUse(Player* player, GameObject* object) override
    { if (Eluna* e = SkyFireElunaFor(object)) return e->OnGameObjectUse(player, object); return false; }

    void OnObjectLootChanged(GameObject* object, uint32 state) override
    { if (Eluna* e = SkyFireElunaFor(object)) e->OnLootStateChanged(object, state); }

    void OnObjectStateChanged(GameObject* object, uint32 state) override
    { if (Eluna* e = SkyFireElunaFor(object)) e->OnGameObjectStateChanged(object, state); }

    void OnObjectDestroyed(GameObject* object, Player* player) override
    { if (Eluna* e = SkyFireElunaFor(object)) e->OnDestroyed(object, player); }

    void OnObjectDamaged(GameObject* object, Player* player) override
    { if (Eluna* e = SkyFireElunaFor(object)) e->OnDamaged(object, player); }

    void OnMapPlayerLeave(Map* map, Player* player) override
    { if (Eluna* e = SkyFireElunaFor(map)) e->OnPlayerLeave(map, player); }

    void OnMapPlayerEnter(Map* map, Player* player) override
    { if (Eluna* e = SkyFireElunaFor(map)) e->OnPlayerEnter(map, player); }

    void OnGameObjectDeleted(GameObject* object) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnRemove(object); }

    void OnGameObjectRemoved(GameObject* object) override
    { if (Eluna* e = SkyFireElunaFor(object)) e->OnRemoveFromWorld(object); }

    void OnGameObjectAdded(GameObject* object) override
    { if (Eluna* e = SkyFireElunaFor(object)) e->OnAddToWorld(object); }

    void OnCreatureDeleted(Creature* object) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnRemove(object); }

    void OnCreatureRemoved(Creature* object) override
    { if (Eluna* e = SkyFireElunaFor(object)) e->OnRemoveFromWorld(object); }

    void OnCreatureAdded(Creature* object) override
    { if (Eluna* e = SkyFireElunaFor(object)) e->OnAddToWorld(object); }

    void OnLootMoney(Player* player, uint32 amount) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnLootMoney(player, amount); }

    void OnLootReceived(Player* player, Item* item, uint32 count) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnLootItem(player, item, count, ElunaGuid(player->GetLootGUID())); }

    uint32 OnCanUseItem(Player const* player, uint32 item) override
    { if (Eluna* e = SkyFireElunaFor(player)) return uint32(e->OnCanUseItem(player, item)); return 0; }

    void OnItemUnequipped(Player* player, Item* item, uint8 slot) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnItemUnEquip(player, item, slot); }

    void OnItemEquipped(Player* player, Item* item, uint8 slot) override
    { if (Eluna* e = SkyFireElunaFor(player)) { e->OnItemEquip(player, item, slot); e->OnEquip(player, item, INVENTORY_SLOT_BAG_0, slot); } }

    void OnItemRemoved(Player* player, Item* item) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnRemove(player, item); }

    void OnItemAdded(Player* player, Item* item) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnAdd(player, item); }

    bool OnSendMail(Player* player, uint64 recipient) override
    { if (Eluna* e = SkyFireElunaFor(player)) return e->OnSendMail(player, ElunaGuid(recipient)); return true; }

    bool OnTradeAccept(Player* player, Player* target) override
    { if (Eluna* e = SkyFireElunaFor(player)) return e->OnTradeAccept(player, target); return true; }

    bool OnTradeInit(Player* player, Player* target) override
    { if (Eluna* e = SkyFireElunaFor(player)) return e->OnTradeInit(player, target); return true; }

    bool OnGroupAccept(Group* group, Player* player) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) return e->OnMemberAccept(group, player); return true; }

    void OnGroupCreate(Group* group, uint64 leader, uint8 type) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnCreate(group, ElunaGuid(leader), GroupType(type)); }

    void OnBGEnd(Battleground* bg, uint32 winner) override
    { if (Eluna* e = bg->FindBgMap() ? SkyFireElunaFor(static_cast<Map const*>(bg->FindBgMap())) : nullptr) e->OnBGEnd(bg, bg->GetTypeID(), bg->GetInstanceID(), Team(winner)); }

    void OnBGDestroy(Battleground* bg) override
    { if (Eluna* e = bg->FindBgMap() ? SkyFireElunaFor(static_cast<Map const*>(bg->FindBgMap())) : nullptr) e->OnBGDestroy(bg, bg->GetTypeID(), bg->GetInstanceID()); }

    void OnBGStart(Battleground* bg) override
    { if (Eluna* e = bg->FindBgMap() ? SkyFireElunaFor(static_cast<Map const*>(bg->FindBgMap())) : nullptr) e->OnBGStart(bg, bg->GetTypeID(), bg->GetInstanceID()); }

    void OnBGCreate(Battleground* bg) override
    { if (Eluna* e = bg->FindBgMap() ? SkyFireElunaFor(static_cast<Map const*>(bg->FindBgMap())) : nullptr) e->OnBGCreate(bg, bg->GetTypeID(), bg->GetInstanceID()); }

    bool OnPacketSendFilter(WorldSession* session, WorldPacket const& packet) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) return e->OnPacketSend(session, packet); return true; }

    bool OnPacketReceiveFilter(WorldSession* session, WorldPacket& packet) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) return e->OnPacketReceive(session, packet); return true; }

    void OnResurrected(Player* player) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnResurrect(player); }

    void OnQuestAbandon(Player* player, uint32 quest) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnQuestAbandon(player, quest); }

    void OnQuestStatusChanged(Player* player, uint32 quest, uint8 status) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnQuestStatusChanged(player, quest, status); }

    void OnDiscoverArea(Player* player, uint32 area) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnDiscoverArea(player, area); }

    void OnAchievementComplete(Player* player, uint32 achievement) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnAchievementComplete(player, achievement); }

    void OnPlayerKilledByEnvironment(Player* player, uint8 type) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnPlayerKilledByEnvironment(player, type); }

    void OnPlayerLeaveCombat(Player* player) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnPlayerLeaveCombat(player); }

    void OnPlayerEnterCombat(Player* player, Unit* enemy) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnPlayerEnterCombat(player, enemy); }

    void OnSkillChange(Player* player, uint32 skill, uint32& value) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnSkillChange(player, skill, value); }

    void OnUpdateArea(Player* player, uint32 oldArea, uint32 newArea) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnUpdateArea(player, oldArea, newArea); }

    void OnLearnTalents(Player* player, uint32 talent, uint32 rank, uint32 spell) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnLearnTalents(player, talent, rank, spell); }

    void OnLearnSpell(Player* player, uint32 spell) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnLearnSpell(player, spell); }

    void OnRepop(Player* player) override
    { if (Eluna* e = SkyFireElunaFor(player)) e->OnRepop(player); }

    bool OnChat(Player* player, ChatMsg type, Language lang, std::string& msg) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) return e->OnChat(player, uint32(type), uint32(lang), msg); return true; }
    bool OnChat(Player* player, ChatMsg type, Language lang, std::string& msg, Player* receiver) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) return e->OnChat(player, uint32(type), uint32(lang), msg, receiver); return true; }
    bool OnChat(Player* player, ChatMsg type, Language lang, std::string& msg, Group* group) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) return e->OnChat(player, uint32(type), uint32(lang), msg, group); return true; }
    bool OnChat(Player* player, ChatMsg type, Language lang, std::string& msg, Guild* guild) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) return e->OnChat(player, uint32(type), uint32(lang), msg, guild); return true; }
    bool OnChat(Player* player, ChatMsg type, Language lang, std::string& msg, Channel* channel) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) return e->OnChat(player, uint32(type), uint32(lang), msg, channel); return true; }

    bool OnCommand(Player* player, char const* text) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) return e->OnCommand(player, text); return true; }
    bool OnGossipHello(Player* player, Creature* creature) override
    { if (Eluna* e = SkyFireElunaFor(creature)) return e->OnGossipHello(player, creature); return false; }
    bool OnGossipSelect(Player* player, Creature* creature, uint32 sender, uint32 action) override
    { if (Eluna* e = SkyFireElunaFor(creature)) return e->OnGossipSelect(player, creature, sender, action); return false; }
    bool OnGossipSelectCode(Player* player, Creature* creature, uint32 sender, uint32 action, const char* code) override
    { if (Eluna* e = SkyFireElunaFor(creature)) return e->OnGossipSelectCode(player, creature, sender, action, code); return false; }
    bool OnQuestAccept(Player* player, Creature* creature, Quest const* quest) override
    { if (Eluna* e = SkyFireElunaFor(creature)) return e->OnQuestAccept(player, creature, quest); return false; }
    bool OnQuestReward(Player* player, Creature* creature, Quest const* quest, uint32 opt) override
    { if (Eluna* e = SkyFireElunaFor(creature)) return e->OnQuestReward(player, creature, quest, opt); return false; }
    bool OnQuestAccept(Player* player, Item* item, Quest const* quest) override
    { if (Eluna* e = SkyFireElunaFor(player)) return e->OnQuestAccept(player, item, quest); return false; }
    bool OnItemUse(Player* player, Item* item, SpellCastTargets const& targets) override
    { if (Eluna* e = SkyFireElunaFor(player)) return !e->OnUse(player, item, targets); return false; }
    bool OnItemExpire(Player* player, ItemTemplate const* proto) override
    { if (Eluna* e = SkyFireElunaFor(player)) return e->OnExpire(player, proto); return false; }
    bool OnAreaTrigger(Player* player, AreaTriggerEntry const* trigger) override
    { if (Eluna* e = SkyFireElunaFor(player)) return e->OnAreaTrigger(player, trigger); return false; }
};

class SkyFireElunaAuctions : public AuctionHouseScript
{
public:
    SkyFireElunaAuctions() : AuctionHouseScript("mod_eluna_auctions") { }
    void OnAuctionAdd(AuctionHouseObject* ah, AuctionEntry* entry) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnAdd(ah, entry); }
    void OnAuctionRemove(AuctionHouseObject* ah, AuctionEntry* entry) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnRemove(ah, entry); }
    void OnAuctionSuccessful(AuctionHouseObject* ah, AuctionEntry* entry) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnSuccessful(ah, entry); }
    void OnAuctionExpire(AuctionHouseObject* ah, AuctionEntry* entry) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnExpire(ah, entry); }
};

class SkyFireElunaSpells : public GlobalScript
{
public:
    SkyFireElunaSpells() : GlobalScript("mod_eluna_spells") { }
    void OnBeforeCast(Spell* spell) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) e->OnBeforeCast(spell); }
    void OnAfterCast(Spell* spell) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) e->OnAfterCast(spell); }
    uint32 OnCheckCast(Spell* spell) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) return e->OnCheckCast(spell); return uint32(SpellCastResult::SPELL_CAST_OK); }
    void OnSpellCast(Spell* spell, bool skipCheck) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) e->OnSpellCast(spell, skipCheck); }
    void OnObjectAreaTargetSelect(Spell* spell, uint8 index, std::list<WorldObject*>& targets) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) e->OnObjectAreaTargetSelect(spell, index, targets); }
    void OnObjectTargetSelect(Spell* spell, uint8 index, WorldObject*& target) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) e->OnObjectTargetSelect(spell, index, target); }
    void OnDestinationTargetSelect(Spell* spell, uint8 index, SpellDestination& target) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) e->OnDestinationTargetSelect(spell, index, target); }
    void OnBeforeSpellHit(Spell* spell, uint8 miss) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) e->OnBeforeSpellHit(spell, miss); }
    void OnSpellHit(Spell* spell) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) e->OnSpellHit(spell); }
    void OnAfterSpellHit(Spell* spell) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) e->OnAfterSpellHit(spell); }
    bool OnEffectLaunch(Spell* spell, uint8 index, uint8 mode, bool preventDefault) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) return e->OnEffectLaunch(spell, index, mode, preventDefault); return preventDefault; }
    bool OnEffectLaunchTarget(Spell* spell, uint8 index, uint8 mode, bool preventDefault) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) return e->OnEffectLaunchTarget(spell, index, mode, preventDefault); return preventDefault; }
    bool OnEffectHit(Spell* spell, uint8 index, uint8 mode, bool preventDefault) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) return e->OnEffectHit(spell, index, mode, preventDefault); return preventDefault; }
    bool OnEffectHitTarget(Spell* spell, uint8 index, uint8 mode, bool preventDefault) override
    { if (Eluna* e = SkyFireElunaFor(spell->GetCaster())) return e->OnEffectHitTarget(spell, index, mode, preventDefault); return preventDefault; }
};

class SkyFireElunaAuras : public GlobalScript
{
public:
    SkyFireElunaAuras() : GlobalScript("mod_eluna_auras") { }
    void OnAuraDispel(Aura* aura, DispelInfo* info) override
    { if (Eluna* e = SkyFireElunaFor(aura->GetOwner())) e->OnAuraDispel(aura, info); }
    bool OnAuraApplication(Aura* aura, AuraEffect const* effect, Unit* target, uint8 mode, bool apply) override
    { if (Eluna* e = SkyFireElunaFor(aura->GetOwner())) return e->OnAuraApplication(aura, effect, target, mode, apply); return false; }
    bool OnPeriodicTick(Aura* aura, AuraEffect const* effect, Unit* target) override
    { if (Eluna* e = SkyFireElunaFor(aura->GetOwner())) return e->OnPeriodicTick(aura, effect, target); return false; }
    void OnPeriodicUpdate(Aura* aura, AuraEffect const* effect) override
    { if (Eluna* e = SkyFireElunaFor(aura->GetOwner())) e->OnPeriodicUpdate(aura, effect); }
    void OnAuraCalcAmount(Aura* aura, AuraEffect const* effect, int32& amount, bool& recalculate) override
    { if (Eluna* e = SkyFireElunaFor(aura->GetOwner())) e->OnAuraCalcAmount(aura, effect, amount, recalculate); }
    void OnCalcPeriodic(Aura* aura, AuraEffect const* effect, bool& periodic, int32& amplitude) override
    { if (Eluna* e = SkyFireElunaFor(aura->GetOwner())) e->OnCalcPeriodic(aura, effect, periodic, amplitude); }
    bool OnAuraCanProc(Aura* aura, ProcEventInfo& info) override
    { if (Eluna* e = SkyFireElunaFor(aura->GetOwner())) return e->OnAuraCanProc(aura, info); return true; }
    bool OnAuraProc(Aura* aura, ProcEventInfo& info) override
    { if (Eluna* e = SkyFireElunaFor(aura->GetOwner())) return e->OnAuraProc(aura, info); return false; }
};

class SkyFireElunaNetwork : public ServerScript
{
public:
    SkyFireElunaNetwork() : ServerScript("mod_eluna_network") { }
    void OnNetworkStart() override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnNetworkStart(); }
    void OnNetworkStop() override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnNetworkStop(); }
    void OnSocketOpen(WorldSocket*) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnSocketOpen(); }
    void OnSocketClose(WorldSocket*, bool) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnSocketClose(); }
    void OnUnknownPacketReceive(WorldSocket*, WorldPacket& packet) override
    { std::lock_guard<std::recursive_mutex> lock(stateMutex); if (Eluna* e = SkyFireWorldEluna()) e->OnUnknownPacketReceive(packet); }
};

void Addmod_elunaScripts()
{
    new SkyFireElunaNetwork();
    new SkyFireElunaAuras();
    new SkyFireElunaSpells();
    new SkyFireElunaAuctions();
    new SkyFireElunaInteractions();
    new SkyFireElunaGuilds();
    new SkyFireElunaGroups();
    new SkyFireElunaVehicles();
    new SkyFireElunaPlayers();
    new SkyFireElunaWorld();
    new SkyFireElunaMaps();
}

namespace
{
    struct SkyFireLuaData
    {
        LuaVal data{LuaVal::MapType{}};
        std::set<ElunaInfoKey, bool(*)(ElunaInfoKey, ElunaInfoKey)> eventStates{
            [](ElunaInfoKey a, ElunaInfoKey b) { return a.value < b.value; }};
        uint64 guid = 0;
        ~SkyFireLuaData()
        {
            std::lock_guard<std::recursive_mutex> lock(stateMutex);
            for (auto key : eventStates)
                if (Eluna* engine = sElunaMgr->Get(key)) engine->eventMgr->FlagObjectProcessorForDeletion(guid);
        }
    };
    template<typename T> std::shared_ptr<SkyFireLuaData> DataFor(T* object)
    {
        auto& payload = object->scriptData["mod-eluna"];
        if (!payload) payload = std::make_shared<SkyFireLuaData>();
        return std::static_pointer_cast<SkyFireLuaData>(payload);
    }
}
LuaVal const& SkyFireLuaDataFor(WorldObject* object) { return DataFor(object)->data; }
LuaVal const& SkyFireLuaDataFor(Map* map) { return DataFor(map)->data; }
ElunaEventProcessor* SkyFireObjectEvents(Eluna* engine, WorldObject* object)
{
    auto data = DataFor(object); data->guid = object->GetGUID();
    auto key = Key(engine->GetBoundMap()); data->eventStates.insert(key);
    if (!engine->eventMgr->GetObjectProcessor(data->guid)) engine->eventMgr->CreateObjectProcessor(object);
    return engine->eventMgr->GetObjectProcessor(data->guid);
}

class SkyFireElunaGameObjectAI : public GameObjectAI
{
public:
    explicit SkyFireElunaGameObjectAI(GameObject* object) : GameObjectAI(object) { }
    void UpdateAI(uint32 diff) override
    { if (Eluna* e = SkyFireElunaFor(go)) e->UpdateAI(go, diff); }
    void Reset() override { if (Eluna* e = SkyFireElunaFor(go)) e->OnSpawn(go); }
    bool GossipHello(Player* player) override
    { if (Eluna* e = SkyFireElunaFor(go)) return e->OnGossipHello(player, go); return false; }
    bool GossipSelect(Player* player, uint32 sender, uint32 action) override
    { if (Eluna* e = SkyFireElunaFor(go)) return e->OnGossipSelect(player, go, sender, action); return false; }
    bool GossipSelectCode(Player* player, uint32 sender, uint32 action, char const* code) override
    { if (Eluna* e = SkyFireElunaFor(go)) return e->OnGossipSelectCode(player, go, sender, action, code); return false; }
    bool QuestAccept(Player* player, Quest const* quest) override
    { if (Eluna* e = SkyFireElunaFor(go)) return e->OnQuestAccept(player, go, quest); return false; }
    bool QuestReward(Player* player, Quest const* quest, uint32 option) override
    { if (Eluna* e = SkyFireElunaFor(go)) return e->OnQuestReward(player, go, quest, option); return false; }


};
GameObjectAI* Eluna::GetAI(GameObject* object)
{
    using Key = EntryKey<Hooks::GameObjectEvents>;
    auto bindings = GetBinding<Key>(Hooks::REGTYPE_GAMEOBJECT);
    for (uint32 i = 1; i < Hooks::GAMEOBJECT_EVENT_COUNT; ++i)
        if (bindings->HasBindingsFor(Key(Hooks::GameObjectEvents(i), object->GetEntry())))
            return new SkyFireElunaGameObjectAI(object);
    auto gossip = GetBinding<EntryKey<Hooks::GossipEvents>>(Hooks::REGTYPE_GAMEOBJECT_GOSSIP);
    for (uint32 i = 1; i < Hooks::GOSSIP_EVENT_COUNT; ++i)
        if (gossip->HasBindingsFor(EntryKey<Hooks::GossipEvents>(Hooks::GossipEvents(i), object->GetEntry())))
            return new SkyFireElunaGameObjectAI(object);
    return nullptr;
}
