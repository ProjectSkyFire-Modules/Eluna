-- Isolated database copies only: this fixture changes characters and teleports bots.
-- Never install in the live Lua script directory.
if GetStateMapId() == -1 then
 RegisterServerEvent(7,function(_,packet) if packet:GetOpcode()==0 then print('[ADAPTER_PACKET]');return false end end)
 RegisterServerEvent(34,function() print('[ADAPTER_EVENT]') end)
else
 RegisterMapEvent(36,1,function() print('[ADAPTER_INSTANCE]') end)
 RegisterSpellEvent(133,18,function() print('[ADAPTER_ABSORB]') end)
 local seen={}
 RegisterPlayerEvent(43,function(_,p,id,value) if id==164 then return value+1 end end)
 RegisterPlayerEvent(43,function(_,p,id,value) if id==164 then return value+1 end end)
 RegisterPlayerEvent(44,function() print('[ADAPTER_SPELL]') end)
 RegisterItemEvent(117,6,function() print('[ADAPTER_ITEM_ADD]') end)
 RegisterItemEvent(117,5,function() print('[ADAPTER_ITEM_REMOVE]') end)
 RegisterCreatureEvent(198,36,function() print('[ADAPTER_CREATURE_ADD]') end)
 RegisterCreatureEvent(198,37,function() print('[ADAPTER_CREATURE_REMOVE]') end)
 RegisterPlayerEvent(28,function(_,p)
  local id=p:GetGUIDLow();print("[ADAPTER_PLAYER_MAP]",GetStateMapId());if seen[id] then return end;seen[id]=true
  p:SetSkill(164,1,1,75);assert(p:GetSkillValue(164)==3,'skill propagation');print('[ADAPTER_SKILL]')
  p:RemoveSpell(133);p:LearnSpell(133)
  local item=p:AddItem(117,1);if item then p:RemoveItem(item,1) end
  p:SendPacket(CreatePacket(0,0))
  local c=p:SpawnCreature(198,p:GetX()+2,p:GetY(),p:GetZ(),0,3,3000);if c then p:CastSpell(c,133,true) end
  if GetStateMapId()~=36 then
   CreateLuaEvent(function() print("[ADAPTER_TIMER]",GetStateMapId());for _,q in pairs(GetStateMap():GetPlayers()) do if q:GetGUIDLow()==id then q:SetGameMaster(true);q:SetLevel(20);print("[ADAPTER_TELEPORT]",q:Teleport(36,-16,-383,62,0));break end end end,500,1)
  end
 end)
end

