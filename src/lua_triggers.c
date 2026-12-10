#include "pre_inc.h"

#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>


#include "lua_triggers.h"

#include "lua_base.h"
#include "lua_api.h"
#include "lua_params.h"

#include "bflib_basics.h"
#include "bflib_fileio.h"
#include "config.h"
#include "config_magic.h"
#include "config_terrain.h"
#include "globals.h"
#include "room_data.h"
#include "thing_data.h"
#include "config_mods.h"
#include "engine_redraw.h"

#include "post_inc.h"

void lua_on_dungeon_destroyed(PlayerNumber plyr_idx)
{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnDungeonDestroyed");
	if (lua_isfunction(Lvl_script, -1))
	{
		lua_pushPlayer(Lvl_script, plyr_idx);
		// the 1 there is the number of arguments, so the number of push lines above
		CheckLua(Lvl_script, lua_pcall(Lvl_script, 1, 0, 0),"OnDungeonDestroyed");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}
}

void lua_on_chatmsg(PlayerNumber plyr_idx, const char *msg)
{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnChatMsg");
	if (lua_isfunction(Lvl_script, -1))
	{
		lua_pushPlayer(Lvl_script, plyr_idx);
		lua_pushstring(Lvl_script, msg);

		CheckLua(Lvl_script, lua_pcall(Lvl_script, 2, 0, 0),"OnChatMsg");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}
}


static void lua_on_start_for_mod(lua_State* L, const struct ModConfigItem *mod_item)
{
    // The Lua of mod might have a function called OnModGameStart_modname.
    char call_name[256] = {0};
    sprintf(call_name, "OnModGameStart_%s", mod_item->name);

    // If the mod name contains characters that the identifier does not support, ignore it.
    if (strpbrk(mod_item->name, " -") != NULL)
        return;

    lua_getglobal(L, call_name);
    if (lua_isfunction(L, -1))
    {
        CheckLua(L, lua_pcall(L, 0, 0, 0), call_name);
    }
    else
    {
        lua_pop(L, 1);
    }
}

// If lua_on_start_for_mod_list has performance issues, state can be pre-recorded in open_lua_script_for_mod_list.
static void lua_on_start_for_mod_list(lua_State* L, const struct ModConfigItem *mod_items, long mod_cnt)
{
    for (long i=0; i<mod_cnt; i++)
    {
        const struct ModConfigItem *mod_item = mod_items + i;
        lua_on_start_for_mod(L, mod_item);
    }
}

void lua_on_game_start()
{
	SYNCDBG(6,"Starting");
	clear_custom_buff_icons();

	if (mods_conf.after_base_cnt > 0)
	{
		lua_on_start_for_mod_list(Lvl_script, mods_conf.after_base_item, mods_conf.after_base_cnt);
	}

	lua_getglobal(Lvl_script, "OnCampaignGameStart");
	if (lua_isfunction(Lvl_script, -1))
	{
		CheckLua(Lvl_script, lua_pcall(Lvl_script, 0, 0, 0),"OnCampaignGameStart");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}

	if (mods_conf.after_campaign_cnt > 0)
	{
		lua_on_start_for_mod_list(Lvl_script, mods_conf.after_campaign_item, mods_conf.after_campaign_cnt);
	}

	lua_getglobal(Lvl_script, "OnGameStart");
	if (lua_isfunction(Lvl_script, -1))
	{
		CheckLua(Lvl_script, lua_pcall(Lvl_script, 0, 0, 0),"OnGameStart");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}

	if (mods_conf.after_map_cnt > 0)
	{
		lua_on_start_for_mod_list(Lvl_script, mods_conf.after_map_item, mods_conf.after_map_cnt);
	}
}

void lua_on_game_save()
{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnGameSave");
	if (lua_isfunction(Lvl_script, -1))
	{
		CheckLua(Lvl_script, lua_pcall(Lvl_script, 0, 0, 0), "OnGameSave");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}
}

void lua_on_game_load()
{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnGameLoad");
	if (lua_isfunction(Lvl_script, -1))
	{
		CheckLua(Lvl_script, lua_pcall(Lvl_script, 0, 0, 0), "OnGameLoad");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}
}

void lua_on_game_tick()
{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnGameTick");
	if (lua_isfunction(Lvl_script, -1))
	{
		CheckLua(Lvl_script, lua_pcall(Lvl_script, 0, 0, 0), "OnGameTick");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}
}

void lua_on_power_cast(PlayerNumber plyr_idx, PowerKind pwkind,
    unsigned short splevel, MapSubtlCoord stl_x, MapSubtlCoord stl_y, struct Thing *thing)
	{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnPowerCast");
	if (lua_isfunction(Lvl_script, -1))
	{
		lua_pushstring(Lvl_script,get_conf_parameter_text(power_desc,pwkind));
		lua_pushPlayer(Lvl_script, plyr_idx);
		lua_pushThing(Lvl_script, thing);
		lua_pushinteger(Lvl_script, stl_x);
		lua_pushinteger(Lvl_script, stl_y);
		lua_pushinteger(Lvl_script, splevel + 1); // Lua is 1-based, so we add 1 to the level

		CheckLua(Lvl_script, lua_pcall(Lvl_script, 6, 0, 0),"OnPowerCast");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}
}

void lua_on_special_box_activate(PlayerNumber plyr_idx, struct Thing *cratetng)
{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnSpecialActivated");
	if (lua_isfunction(Lvl_script, -1))
	{
		lua_pushPlayer(Lvl_script, plyr_idx);
		lua_pushThing(Lvl_script, cratetng);
		lua_pushinteger(Lvl_script, cratetng->custom_box.box_kind);

		CheckLua(Lvl_script, lua_pcall(Lvl_script, 3, 0, 0),"OnSpecialActivated");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}
}

void lua_on_trap_placed(struct Thing *traptng)
{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnTrapPlaced");
	if (lua_isfunction(Lvl_script, -1))
	{
		lua_pushThing(Lvl_script, traptng);

		CheckLua(Lvl_script, lua_pcall(Lvl_script, 1, 0, 0),"OnTrapPlaced");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}
}

void lua_on_creature_death(struct Thing *crtng)
{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnCreatureDeath");
	if (lua_isfunction(Lvl_script, -1))
	{
		lua_pushThing(Lvl_script, crtng);

		CheckLua(Lvl_script, lua_pcall(Lvl_script, 1, 0, 0),"OnCreatureDeath");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}
}

void lua_on_object_destroyed(struct Thing* objtng)
{
    SYNCDBG(6, "Starting");
    lua_getglobal(Lvl_script, "OnObjectDestroyed");
    if (lua_isfunction(Lvl_script, -1))
    {
        lua_pushThing(Lvl_script, objtng);

        CheckLua(Lvl_script, lua_pcall(Lvl_script, 1, 0, 0), "OnObjectDestroyed");
    }
    else
    {
        lua_pop(Lvl_script, 1);
    }
}

void lua_on_creature_rebirth(struct Thing* crtng)
{
    SYNCDBG(6, "Starting");
    lua_getglobal(Lvl_script, "OnCreatureRebirth");
    if (lua_isfunction(Lvl_script, -1))
    {
        lua_pushThing(Lvl_script, crtng);
        CheckLua(Lvl_script, lua_pcall(Lvl_script, 1, 0, 0), "OnCreatureRebirth");
    }
    else
    {
        lua_pop(Lvl_script, 1);
    }
}

void lua_on_creature_fell_into_abyss(struct Thing *crtng)
{
    SYNCDBG(6, "Starting");
    lua_getglobal(Lvl_script, "OnCreatureFellIntoAbyss");
    if (lua_isfunction(Lvl_script, -1)) {
        lua_pushThing(Lvl_script, crtng);
        CheckLua(Lvl_script, lua_pcall(Lvl_script, 1, 0, 0), "OnCreatureFellIntoAbyss");
    } else {
        lua_pop(Lvl_script, 1);
    }
}


void lua_on_apply_damage_to_thing(struct Thing *thing, HitPoints dmg, PlayerNumber dealing_plyr_idx)
{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnApplyDamage");
	if (lua_isfunction(Lvl_script, -1))
	{
		lua_pushThing(Lvl_script, thing);
		lua_pushinteger(Lvl_script, dmg);
		lua_pushPlayer(Lvl_script, dealing_plyr_idx);

		CheckLua(Lvl_script, lua_pcall(Lvl_script, 3, 0, 0),"OnApplyDamage");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}
}

void lua_on_level_up(struct Thing *thing)
{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnLevelUp");
	if (lua_isfunction(Lvl_script, -1))
	{
		lua_pushThing(Lvl_script, thing);
		CheckLua(Lvl_script, lua_pcall(Lvl_script, 1, 0, 0),"OnLevelUp");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}
}

/**
 * Informs the level script that a thing is about to be picked up by the hand.
 * @return True if the pick up is allowed, false if a Lua handler denied it.
 */
TbBool lua_on_pick_up(struct Thing* thing, PlayerNumber plyr_idx)
{
    SYNCDBG(6, "Starting");
    lua_getglobal(Lvl_script, "OnPickUp");
    if (!lua_isfunction(Lvl_script, -1))
    {
        lua_pop(Lvl_script, 1);
        return true;
    }
    lua_pushThing(Lvl_script, thing);
    lua_pushPlayer(Lvl_script, plyr_idx);
    if (!CheckLua(Lvl_script, lua_pcall(Lvl_script, 2, 1, 0), "OnPickUp"))
    {
        // CheckLua already popped the error object; a broken script must not block the hand
        return true;
    }
    TbBool denied = lua_toboolean(Lvl_script, -1);
    lua_pop(Lvl_script, 1);
    return !denied;
}

/**
 * A thing is being about to be dropped from the hand.
 * Forced drops (keeper defeated, Armageddon teleport, computer fallback) call this too,
 * but ignore the result, so a denial has no effect there.
 * @return True if the drop is allowed, false if a Lua handler denied it.
 */
TbBool lua_on_creature_drop(struct Thing* thing, PlayerNumber plyr_idx, struct Coord3d *pos)
{
    SYNCDBG(6, "Starting");
    lua_getglobal(Lvl_script, "OnCreatureDrop");
    if (!lua_isfunction(Lvl_script, -1))
    {
        lua_pop(Lvl_script, 1);
        return true;
    }
    lua_pushThing(Lvl_script, thing);
    lua_pushPlayer(Lvl_script, plyr_idx);
    lua_pushPos(Lvl_script, pos);
    if (!CheckLua(Lvl_script, lua_pcall(Lvl_script, 3, 1, 0), "OnCreatureDrop"))
    {
        // CheckLua already popped the error object; a broken script must not lock things in the hand
        return true;
    }
    TbBool denied = lua_toboolean(Lvl_script, -1);
    lua_pop(Lvl_script, 1);
    return !denied;
}

void lua_on_creature_landed(struct Thing *crtng, PlayerNumber plyr_idx)
{
    SYNCDBG(6, "Starting");
    lua_getglobal(Lvl_script, "OnCreatureLanded");
    if (lua_isfunction(Lvl_script, -1))
    {
        lua_pushThing(Lvl_script, crtng);
        lua_pushPlayer(Lvl_script, plyr_idx);
        CheckLua(Lvl_script, lua_pcall(Lvl_script, 2, 0, 0), "OnCreatureLanded");
    }
    else
    {
        lua_pop(Lvl_script, 1);
    }
}

void lua_on_slap(struct Thing* thing,PlayerNumber plyr_idx)
{
    SYNCDBG(6, "Starting");
    lua_getglobal(Lvl_script, "OnSlap");
    if (lua_isfunction(Lvl_script, -1))
    {
        lua_pushThing(Lvl_script, thing);
        lua_pushPlayer(Lvl_script, plyr_idx);
        CheckLua(Lvl_script, lua_pcall(Lvl_script, 2, 0, 0), "OnSlap");
    }
    else
    {
        lua_pop(Lvl_script, 1);
    }
}

// Called when a slab type changes (e.g. pretty_path -> hatchery_area, path -> pretty_path)
void lua_on_slab_kind_change(MapSlabCoord slb_x, MapSlabCoord slb_y, SlabKind old_slab)
{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnSlabKindChange");
	if (lua_isfunction(Lvl_script, -1))
	{
		lua_pushSlab(Lvl_script, slb_x, slb_y);
		lua_pushstring(Lvl_script, get_conf_parameter_text(slab_desc, old_slab));  // "DIRT", "PRETTY_PATH", etc.
		CheckLua(Lvl_script, lua_pcall(Lvl_script, 2, 0, 0),"OnSlabKindChange");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}
}

// Called when a single slab changes owner (e.g. claiming a path tile).
void lua_on_slab_owner_change(MapSlabCoord slb_x, MapSlabCoord slb_y, PlayerNumber old_owner)
{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnSlabOwnerChange");
	if (lua_isfunction(Lvl_script, -1))
	{
		lua_pushSlab(Lvl_script, slb_x, slb_y);
		lua_pushPlayer(Lvl_script, old_owner);
		CheckLua(Lvl_script, lua_pcall(Lvl_script, 2, 0, 0),"OnSlabOwnerChange");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}
}

// Called once when an entire room changes owner
void lua_on_room_owner_change(struct Room *room, PlayerNumber old_owner)
{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnRoomOwnerChange");
	if (lua_isfunction(Lvl_script, -1))
	{
		lua_pushRoom(Lvl_script, room);
		lua_pushPlayer(Lvl_script, old_owner);
		CheckLua(Lvl_script, lua_pcall(Lvl_script, 2, 0, 0),"OnRoomOwnerChange");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	}
}

void lua_on_shot_hit(struct Thing *shot, struct Thing *shooter, struct Thing *target, MapSubtlCoord next_stl_x, MapSubtlCoord next_stl_y, bool rebound_hit)
{
	SYNCDBG(6,"Starting");
	lua_getglobal(Lvl_script, "OnShotHit");
	
	if (lua_isfunction(Lvl_script, -1))
	{
		lua_pushThing(Lvl_script, shot);
		lua_pushThing(Lvl_script, shooter);
		lua_pushThing(Lvl_script, target);
		lua_pushinteger(Lvl_script, next_stl_x);
		lua_pushinteger(Lvl_script, next_stl_y);
		lua_pushboolean(Lvl_script, rebound_hit);

		CheckLua(Lvl_script, lua_pcall(Lvl_script, 6, 0, 0),"OnShotHit");
	}
	else
	{
		lua_pop(Lvl_script, 1);
	} 
}
