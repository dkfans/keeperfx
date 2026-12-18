-- Events.lua
-- Provides helper functions to simplify trigger creation for specific events (e.g. RegisterPowerCastEvent).
-- Internally calls CreateTrigger and attaches conditions.

---
---@param action function|string the function to call when the event happens
---@param SpecialBoxId? integer
---@return Trigger
function RegisterSpecialActivatedEvent(action,SpecialBoxId)
    local trigData = {SpecialBoxId = SpecialBoxId}
    local trigger = CreateTrigger("SpecialActivated",action,trigData)
    if SpecialBoxId then
        TriggerAddCondition(trigger, function(eventData,triggerData) return eventData.SpecialBoxId == triggerData.SpecialBoxId end)
    end
    return trigger
end

---
---@param action function|string the function to call when the event happens
---@param time integer amount of game ticks (1/20 s)
---@param periodic boolean whether the trigger should activate once, or repeat every 'time' game ticks
---@return Trigger
function RegisterTimerEvent(action, time, periodic)
    local trigData = {creationTurn = PLAYER0.GAME_TURN, time = time}
    local trigger = CreateTrigger("GameTick",action,trigData)
    if periodic then
        TriggerAddCondition(trigger, function(eventData,triggerData) return ((eventData.CurrentTurn ~= triggerData.creationTurn) and (eventData.CurrentTurn - triggerData.creationTurn) % triggerData.time == 0) end)
    else
        TriggerAddCondition(trigger, function(eventData,triggerData) return (eventData.CurrentTurn == (triggerData.creationTurn + triggerData.time)) end)
        trigger.triggerData.destroyAfterUse = true
    end

    return trigger
end

---triggers once as soon as the given condition evaluates to true, checked once per gametick
---@param action function|string the function to call when the event happens
---@param condition function|string the condition that needs to be true for the action to be triggered
---@return Trigger
function RegisterOnConditionEvent(action, condition)
    local trigData = {destroyAfterUse = true}
    local trigger = CreateTrigger("GameTick",action,trigData)
    TriggerAddCondition(trigger, condition)
    return trigger
end

---@param action function|string the function to call when the event happens
---@param powerKind? power_kind the spell type that triggers the event
---@return Trigger
function RegisterPowerCastEvent(action,powerKind)
    local trigData = {PowerKind = powerKind}
    local trigger = CreateTrigger("PowerCast",action,trigData)
    if powerKind then
        TriggerAddCondition(trigger, function(eventData,triggerData) return eventData.PowerKind == triggerData.PowerKind end)
    end
    return trigger
end

---@param action function|string the function to call when the event happens
---@param player? Player the player who lost (nil for any player)
---@return Trigger
function RegisterDungeonDestroyedEvent(action, player)
    local trigData = {player = player}
    local trigger = CreateTrigger("DungeonDestroyed",action,trigData)
    if player then
        TriggerAddCondition(trigger, function(eventData,triggerData) return eventData.player == triggerData.player end)
    end
    return trigger
end

---triggers when a trap is placed
---@param action function|string the function to call when the event happens
---@param player? Player|nil the player who placed the trap (nil for any player)
---@param trapType? trap_type|nil the kind of trap that was placed (nil for any trap)
---@return table
function RegisterTrapPlacedEvent(action, player, trapType)
    local trigData = {Player = player, trapType = trapType}

    local trigger = CreateTrigger("TrapPlaced",action,trigData)
    if player then
        TriggerAddCondition(trigger, function(eventData,triggerData) return eventData.Trap.owner == triggerData.Player end)
    end
    if trapType then
        TriggerAddCondition(trigger, function(eventData,triggerData) return eventData.Trap.model == triggerData.trapType end)
    end
    return trigger
end

---Triggers when a unit dies
---@param action function|string the function to call when the event happens
---@param unit? Creature the unit that triggers the event
---@return table
function RegisterCreatureDeathEvent(action, unit)
    local trigData = {unit = unit}

    local trigger = CreateTrigger("Death",action,trigData)
    if unit then
        TriggerAddCondition(trigger, function(eventData,triggerData) return eventData.unit == triggerData.unit end)
    end
    return trigger
end

---Triggers when a unit resurrects
---@param action function|string the function to call when the event happens
---@param unit? Creature the unit that triggers the event
---@return table
function RegisterCreatureRebirthEvent(action, unit)
    local trigData = {unit = unit}

    local trigger = CreateTrigger("Rebirth",action,trigData)
    if unit then
        TriggerAddCondition(trigger, function(eventData,triggerData) return eventData.unit == triggerData.unit end)
    end
    return trigger
end

function RegisterCreatureFellIntoAbyssEvent(action, unit)
    local trigData = {unit = unit}

    local trigger = CreateTrigger("CreatureFellIntoAbyss",action,trigData)
    if unit then
        TriggerAddCondition(trigger, function(eventData,triggerData) return eventData.unit == triggerData.unit end)
    end
    return trigger
end

---Triggers when an object is destroyed
---@param action function|string the function to call when the event happens
---@param object? Object the object that triggers the event
---@return table
function RegisterObjectDestroyedEvent(action, object)
    local trigData = {object = object}

    local trigger = CreateTrigger("Destroyed",action,trigData)
    if object then
        TriggerAddCondition(trigger, function(eventData,triggerData) return eventData.object == triggerData.object end)
    end
    return trigger
end

---Triggers when a thing takes damage
---@param action function|string the function to call when the event happens
---@param thing? Thing the unit that triggers the event
---@return table
function RegisterThingDamageEvent(action, thing)
    local trigData = {thing = thing}

    local trigger = CreateTrigger("ApplyDamage",action,trigData)
    if thing then
        TriggerAddCondition(trigger, function(eventData,triggerData) return eventData.thing == triggerData.thing end)
    end
    return trigger
end


---functions like the IF_ACTION_POINT in dkscript
---can be reset with the resetActionPoint script
---@param action function|string the function to call when the event happens
---@param actionPoint actionpoint the action point that triggers the event
---@param player Player
---@return Trigger
function RegisterOnActionPointEvent(action, actionPoint, player)
    local trigData = {Player = player,actionPoint = actionPoint, triggered = false}

    local trigger = CreateTrigger("GameTick",action,trigData)
    TriggerAddCondition(trigger, function(eventData,triggerData)
                                        if triggerData.triggered == false then
                                            triggerData.triggered = IsActionpointActivatedByPlayer(triggerData.Player,triggerData.actionPoint)
                                            return triggerData.triggered
                                        -- make the trigger resettable
                                        elseif IsActionpointActivatedByPlayer(triggerData.Player,triggerData.actionPoint) == false then
                                            triggerData.triggered = false
                                            return false
                                        else
                                            return false
                                        end
                                  end )

    return trigger
end

---Triggers when a unit levels up
---@param action function|string the function to call when the event happens
---@param creature? Creature the unit that triggers the event
---@return table
function RegisterLevelUpEvent(action, creature)
    local trigData = { creature = creature }

    local trigger = CreateTrigger("LevelUp", action, trigData)
    if creature then
        TriggerAddCondition(trigger,
            function(eventData, triggerData) return eventData.creature == triggerData.creature end)
    end
    return trigger
end

---Triggers when a thing is slapped
---@param action function|string the function to call when the event happens
---@param thing? Thing the thing that got slapped
---@param player? Player the player doing the slap
---@return Trigger
function RegisterSlapEvent(action, thing, player)
    local trigData = { Thing = thing, Player = player }
    
    local trigger = CreateTrigger("Slap",action,trigData)
    if thing then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.thing == triggerData.Thing end)
    end
    if player then
        TriggerAddCondition(trigger, function(eventData,triggerData) return eventData.player == triggerData.Player end)
    end
    return trigger
end

---Triggers when a thing is about to be picked up, before it is in the hand
---set eventData.deny = true to leave the thing where it is
---@param action function|string the function to call when the event happens
---@param thing? Thing the thing that is being picked up
---@param player? Player the player picking up
---@return Trigger
function RegisterPickUpEvent(action, thing, player)
    local trigData = { Thing = thing, Player = player }
    
    local trigger = CreateTrigger("PickUp",action,trigData)
    if thing then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.thing == triggerData.Thing end)
    end
    if player then
        TriggerAddCondition(trigger, function(eventData,triggerData) return eventData.player == triggerData.Player end)
    end
    return trigger
end

---Triggers when a thing is about to be dropped from the hand
---eventData.pos contains the drop position; set eventData.deny = true to keep the thing in the hand
---forced drops (keeper defeated, Armageddon teleport, computer fallback to its heart) also trigger this, but ignore deny
---@param action function|string the function to call when the event happens
---@param thing? Thing the thing that is being dropped
---@param player? Player the player dropping
---@return Trigger
function RegisterCreatureDropEvent(action, thing, player)
    local trigData = { Thing = thing, Player = player }

    local trigger = CreateTrigger("CreatureDrop",action,trigData)
    if thing then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.thing == triggerData.Thing end)
    end
    if player then
        TriggerAddCondition(trigger, function(eventData,triggerData) return eventData.player == triggerData.Player end)
    end
    return trigger
end

---Triggers when a creature dropped from the hand touches the ground, after the engine has chosen its state and job
---setting eventData.unit.state overrides that choice
---@param action function|string the function to call when the event happens
---@param unit? Creature the creature that landed
---@param player? Player the player who dropped it
---@return Trigger
function RegisterCreatureLandedEvent(action, unit, player)
    local trigData = { unit = unit, Player = player }

    local trigger = CreateTrigger("CreatureLanded",action,trigData)
    if unit then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.unit == triggerData.unit end)
    end
    if player then
        TriggerAddCondition(trigger, function(eventData,triggerData) return eventData.player == triggerData.Player end)
    end
    return trigger
end

---Triggers when a slab changes
---eventData.Slab contains the changed slab and the new kind
---@param action function|string the function to call when the event happens
---@param old_slab_kind? slab_type the old slab kind to filter on (nil for any)
---@param slab_kind? slab_type the new slab kind to filter on (nil for any)
---@return table
function RegisterSlabKindChangeEvent(action, old_slab_kind, slab_kind)
    local trigData = {slab_kind = slab_kind, old_slab_kind = old_slab_kind}
    local trigger = CreateTrigger("SlabKindChange", action, trigData)
    if old_slab_kind then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.old_slab_kind == triggerData.old_slab_kind end)
    end
    if slab_kind then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.Slab.kind == triggerData.slab_kind end)
    end
    return trigger
end

---Triggers when a slab owner changes
---eventData.Slab contains the changed slab and its new owner
---@param action function|string the function to call when the event happens
---@param old_owner? Player the old owner to filter on (nil for any)
---@param owner? Player the new owner to filter on (nil for any)
---@return table
function RegisterSlabOwnerChangeEvent(action, old_owner, owner)
    local trigData = {owner = owner, old_owner = old_owner}
    local trigger = CreateTrigger("SlabOwnerChange", action, trigData)
    if old_owner then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.old_owner.playerId == triggerData.old_owner.playerId end)
    end
    if owner then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.Slab.owner.playerId == triggerData.owner.playerId end)
    end
    return trigger
end

---Triggers when a room changes owner
---eventData.Room contains the changed room and its new owner
---@param action function|string the function to call when the event happens
---@param room_type? room_type a roomtype (nil for any)
---@param old_owner? Player the old owner to filter on (nil for any)
---@param owner? Player the new owner to filter on (nil for any)
---@return table
function RegisterRoomOwnerChangeEvent(action, room_type, old_owner, owner)
    local trigData = {room_type = room_type,owner = owner, old_owner = old_owner}
    local trigger = CreateTrigger("RoomOwnerChange", action, trigData)
    if room_type then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.Room.type == triggerData.room_type end)
    end
    if old_owner then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.old_owner.playerId == triggerData.old_owner.playerId end)
    end
    if owner then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.Room.owner.playerId == triggerData.owner.playerId end)
    end
    return trigger
end

---Triggers when a shot hits something
---eventData.shot contains the shot
---eventData.shooter contains the object that fired the shot (can be nil)
---eventData.target contains the thing that was hit (can be nil)
---eventData.next_stl_x and eventData.next_stl_y contains the next subtile the shot would be if it didn't hit something.
---eventData.rebound_hit if the shot hit a creature with rebound (and the shot was not rebound_immune)
---@param action function|string the function to call when the event happens
---@param shooter_type? creature_type | trap_type filter on the type of creature/trap that fired the shot. (nil for any)
---@param target_type? creature_type | trap_type | string filter on the type of target (nil for any)
---@param shot_type? string filter on the type of shot (nil for any)
---@return table
function RegisterOnShotHitEvent(action, shooter_type, target_type, shot_type)
    local trigData = {shooter_type = shooter_type, target_type = target_type, shot_type = shot_type}
    local trigger = CreateTrigger("ShotHitThing", action, trigData)
    if shooter_type then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.shooter ~= nil  and eventData.shooter.model == triggerData.shooter_type end)
    end
    if target_type then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.target ~= nil and eventData.target.model == triggerData.target_type end)
    end
    if shot_type then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.shot.model == triggerData.shot_type end)
    end
    return trigger
end


---Triggers when a chat message is received
---eventData.Player contains the player who sent the message
---eventData.Message contains the message text
---@param action function|string the function to call when the event happens
---@param player? Player filter on the player who sent the message (nil for any)
---@param message? string filter on the message text (nil for any)
---@return table
function RegisterOnChatMsgEvent(action, player, message)
    local trigData = {player = player, message = message}
    local trigger = CreateTrigger("ChatMsg", action, trigData)
    if player then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.Player == triggerData.player end)
    end
    if message then
        TriggerAddCondition(trigger, function(eventData, triggerData) return eventData.Message == triggerData.message end)
    end
    return trigger
end

--- Called after the player performs a game save
---@param action function|string the function to call when the event happens
---@return table
function RegisterOnSaveGameEvent(action)
    local trigData = {}
    local trigger = CreateTrigger("GameSaved", action, trigData)
    return trigger
end

--- Called once a game save has fully loaded
---@param action function|string the function to call when the event happens
---@return table
function RegisterOnLoadGameEvent(action)
    local trigData = {}
    local trigger = CreateTrigger("GameLoaded", action, trigData)
    return trigger
end
