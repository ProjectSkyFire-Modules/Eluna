#ifndef ELUNA_SKYFIRE_BRIDGE_H
#define ELUNA_SKYFIRE_BRIDGE_H
class Eluna;
class LuaVal;
class ElunaEventProcessor;
class Map;
class WorldObject;
Eluna* SkyFireElunaFor(Map const* map);
Eluna* SkyFireElunaFor(WorldObject const* object);
Eluna* SkyFireWorldEluna();
void SkyFireReloadEluna(int mapId);
LuaVal const& SkyFireLuaDataFor(WorldObject* object);
LuaVal const& SkyFireLuaDataFor(Map* map);
ElunaEventProcessor* SkyFireObjectEvents(Eluna* engine, WorldObject* object);
#endif
