#include "pre_inc.h"
#include "kfx_memory.h"
#include "net_spectator.h"
#include "observer.h"

#include "bflib_datetm.h"
#include "bflib_inputctrl.h"
#include "bflib_sound.h"
#include "config_sounds.h"
#include "config_strings.h"
#include "game_legacy.h"
#include "front_network.h"
#include "frontend.h"
#include "gui_frontmenu.h"
#include "gui_msgs.h"
#include "gui_topmsg.h"
#include "kjm_input.h"
#include "local_camera.h"
#include "net_exchange_common.h"
#include "net_exchange_gameplay.h"
#include "net_game.h"
#include "net_input_lag.h"
#include "net_lobby.h"
#include "net_resync.h"
#include "packets.h"
#include "player_data.h"
#include "player_instances.h"
#include "player_utils.h"
#include "replay.h"
#include "local_hand.h"
#include "roomspace_input.h"
#include "sprites.h"
#include "keeperfx.hpp"
#include <stddef.h>
#include <SDL3/SDL.h>
#include "post_inc.h"

#ifdef __cplusplus
extern "C" {
#endif

struct SpectatorTurn {
    GameTurn turn;
    TbBigChecksum checksum;
    uint8_t input_lag_turns;
    uint16_t skip_initial_input_turns;
    uint8_t operation_flags;
    uint8_t chat_count;
    struct Packet packets[MAX_NET_USERS];
    struct QueuedGameplayChat chat[GAMEPLAY_CHAT_QUEUE_LEN];
};

#define SPECTATOR_TURN_BUFFER_SIZE 256
#define SPECTATOR_CONVERSION_REPLY_SIZE 2
#define SPECTATOR_SEAT_REPLY_SIZE 3
#define ALL_NET_CONNECTIONS_MASK ((UINT64_C(1) << MAX_NET_CONNECTIONS) - 1)

enum SpectatorNotice {
    SpectatorNotice_Left,
    SpectatorNotice_Joined,
    SpectatorNotice_BecameSpectator,
    SpectatorNotice_BecamePlayer,
    SpectatorNotice_Count,
};

static const TextStringId spectator_notice_strings[SpectatorNotice_Count] = {
    GUIStr_NetSpectatorLeft,
    GUIStr_NetSpectatorJoined,
    GUIStr_NetPlayerBecameSpectator,
    GUIStr_NetSpectatorBecamePlayer,
};

static struct SpectatorTurn spectator_turns[SPECTATOR_TURN_BUFFER_SIZE];
static int32_t spectator_turn_index;
static TbBool spectator_catching_up;
int32_t network_spectator_turn_count;
static struct SpectatorTurn spectator_send_turn;
static int32_t spectator_send_turn_pending;
static SDL_Thread *spectator_resync_thread;
static char *spectator_resync_message;
static size_t spectator_resync_size;
static struct SpectatorTurn spectator_resync_turns[SPECTATOR_TURN_BUFFER_SIZE];
static int32_t spectator_resync_turn_count;
TbBool network_spectator_desynced;
static uint64_t network_spectators;
TbBool network_spectator_resync_pending;
TbBool network_spectator_resync_requested;
TbBool network_spectator_chat_visible;
static TbBool seat_camera_pending;
static uint8_t seat_input_lag_turns;

#define SPECTATOR_ICON_COUNT ((GPS_creatr_icon_tentc_std - GPS_creatr_icon_wizrd_std) / 2 + 2)

static uint32_t spectator_icon_seed;
static char spectator_icon_names[SPECTATOR_ICON_COUNT][sizeof(netstate.users[0].name)];

void network_spectator_init_icons(uint32_t seed)
{
    if (!network_is_host()) {
        return;
    }
    memset(spectator_icon_names, 0, sizeof(spectator_icon_names));
    spectator_icon_seed = seed;
}

static void assign_spectator_icon(NetUserId sender)
{
    const char *name = netstate.users[sender].name;
    uint32_t used = 0;
    for (NetUserId id = MAX_NET_USERS; id < MAX_NET_CONNECTIONS; id++) {
        used |= UINT32_C(1) << netstate.users[id].spectator_icon;
    }
    int32_t available = 0;
    int32_t available_count = 0;
    for (int32_t icon = 1; icon <= SPECTATOR_ICON_COUNT; icon++) {
        if ((used & (UINT32_C(1) << icon)) != 0) {
            continue;
        }
        if (strcmp(spectator_icon_names[icon - 1], name) == 0) {
            available = icon;
            break;
        }
        if (spectator_icon_names[icon - 1][0] == '\0' && LB_RANDOM(++available_count, &spectator_icon_seed) == 0) {
            available = icon;
        }
    }
    netstate.users[sender].spectator_icon = available;
    if (available != 0) {
        snprintf(spectator_icon_names[available - 1], sizeof(spectator_icon_names[0]), "%s", name);
    }
}

TbBool network_user_is_spectator(NetUserId user_id)
{
    return user_id >= MAX_NET_USERS && user_id < MAX_NET_CONNECTIONS;
}

static void spectator_message_add(int32_t icon, const char *text)
{
    if (icon == 0) {
        message_add(MsgType_Blank, 0, text);
        return;
    }
    int32_t sprite = GPS_creatr_icon_wizrd_std + 2 * (icon - 1);
    if (icon == SPECTATOR_ICON_COUNT) {
        sprite = GPS_creatr_icon_orc_std;
    }
    message_add(MsgType_Spectator, sprite, text);
}

void show_spectator_chat_message(NetUserId sender, int32_t icon, const char *message)
{
    spectator_message_add(icon, message);
    play_non_3d_sample(snd_chat_message[sender == netstate.my_id]);
}

TbError process_network_spectator_notice(NetUserId source, const char *buffer, size_t size)
{
    if (source != SERVER_ID || size < 4 || size > 2 + sizeof(netstate.users[0].name)
     || (uint8_t)buffer[0] >= SpectatorNotice_Count || (uint8_t)buffer[1] > SPECTATOR_ICON_COUNT
     || buffer[size - 1] != '\0' || memchr(buffer + 2, '\0', size - 3) != NULL) {
        return Lb_FAIL;
    }
    replay_record_spectator_notice(buffer, size);
    char text[sizeof(game.messages[0].text)];
    snprintf(text, sizeof(text), get_string(spectator_notice_strings[(uint8_t)buffer[0]]), buffer + 2);
    spectator_message_add((uint8_t)buffer[1], text);
    return Lb_OK;
}

static void send_spectator_notice(NetUserId user, enum SpectatorNotice notice, uint64_t recipients)
{
    char *write_pos = begin_net_message(NETMSG_SPECTATOR_NOTICE);
    *write_pos++ = notice;
    *write_pos++ = netstate.users[user].spectator_icon;
    snprintf(write_pos, sizeof(netstate.users[user].name), "%s", netstate.users[user].name);
    write_pos += strlen(write_pos) + 1;
    process_network_spectator_notice(SERVER_ID, netstate.msg_buffer + 1, write_pos - netstate.msg_buffer - 1);
    send_to_active_peers(1, NetSend_Reliable, netstate.msg_buffer, write_pos - netstate.msg_buffer, recipients);
}

void network_spectator_notify(NetUserId user, TbBool joined)
{
    if (!network_is_host() || !network_user_is_spectator(user) || netstate.phase != NetPhase_InGame) {
        return;
    }
    enum SpectatorNotice notice = SpectatorNotice_Left;
    if (joined && netstate.users[user].spectator_conversion_requested) {
        notice = SpectatorNotice_BecameSpectator;
    } else if (joined) {
        notice = SpectatorNotice_Joined;
    }
    uint64_t recipients = ALL_NET_CONNECTIONS_MASK;
    if (!joined) {
        recipients &= ~(UINT64_C(1) << user);
    }
    send_spectator_notice(user, notice, recipients);
}

TbError process_network_spectator_chat(NetUserId source, const char *buffer, size_t size)
{
    if (size < 4) {
        return Lb_OK;
    }
    NetUserId sender = (uint8_t)buffer[0];
    if (sender < MAX_NET_USERS || sender >= MAX_NET_CONNECTIONS || (source != SERVER_ID && source != sender)) {
        return Lb_OK;
    }
    int32_t icon = (uint8_t)buffer[1];
    const char *message = buffer + 2;
    size_t remaining = size - 2;
    if (remaining < 2 || remaining > PLAYER_MP_MESSAGE_LEN || message[remaining - 1] != '\0' || memchr(message, '\0', remaining - 1) != NULL) {
        return Lb_OK;
    }
    if (network_is_host()) {
        if (!network_user_is_spectator(source) || netstate.users[source].spectator_state == NetSpectator_Loading) {
            return Lb_OK;
        }
        icon = netstate.users[source].spectator_icon;
        netstate.msg_buffer[2] = icon;
        uint64_t recipients = ALL_NET_CONNECTIONS_MASK & ~ALL_NET_USERS_MASK & ~(UINT64_C(1) << source);
        if (net_config_info.spectator_chat) {
            recipients |= ALL_NET_USERS_MASK;
        }
        send_to_active_peers(1, NetSend_Reliable, netstate.msg_buffer, size + 1, recipients);
    } else if (source != SERVER_ID) {
        return Lb_OK;
    }
    if (icon > SPECTATOR_ICON_COUNT) {
        return Lb_OK;
    }
    if (!network_is_host() || net_config_info.spectator_chat) {
        show_spectator_chat_message(sender, icon, message);
    }
    return Lb_OK;
}

void network_spectator_update_roles(void)
{
    network_spectators = 0;
    for (NetUserId id = MAX_NET_USERS; id < MAX_NET_CONNECTIONS; id++) {
        if (IsUserActive(id) && netstate.users[id].spectator_state == NetSpectator_Streaming) {
            network_spectators |= UINT64_C(1) << id;
        }
    }
}

void network_spectator_clear_roles(void)
{
    if (network_user_is_spectator(netstate.my_id)) {
        return_to_player_camera();
    }
    network_spectators = 0;
    spectator_send_turn_pending = 0;
}

static int compress_spectator_resync(void *data)
{
    spectator_resync_message = encode_resync_message(data, spectator_resync_size, &spectator_resync_size);
    KfxFree(data);
    return 0;
}

static void begin_spectator_resync(void)
{
    char *data = build_resync_game_data(&spectator_resync_size);
    if (data == NULL) {
        return;
    }
    spectator_resync_turn_count = 0;
    spectator_resync_thread = SDL_CreateThread(compress_spectator_resync, "spectator_resync", data);
    if (spectator_resync_thread == NULL) {
        KfxFree(data);
    }
}

static char *take_spectator_resync(void)
{
    SDL_WaitThread(spectator_resync_thread, NULL);
    spectator_resync_thread = NULL;
    char *message = spectator_resync_message;
    spectator_resync_message = NULL;
    return message;
}

void network_spectator_reset(void)
{
    network_spectator_desynced = false;
    network_spectator_resync_pending = false;
    network_spectator_resync_requested = false;
    spectator_turn_index = 0;
    spectator_catching_up = false;
    network_spectator_turn_count = 0;
    spectator_send_turn_pending = 0;
    KfxFree(take_spectator_resync());
}

static TbBool seat_is_open(PlayerNumber plyr_idx)
{
    struct PlayerInfo *player = get_player(plyr_idx);
    if (!player_exists(player) || player->victory_state != VicS_Undecided) {
        return false;
    }
    // archon
    return player_is_placeholder(player) || get_player_primary_user(player) >= 0;
}

static TbBool user_can_reconnect(NetUserId user, const struct NetUser *returning)
{
    const struct UserState *ustate = get_user_state(user);
    if (user_state_invalid(ustate) || netstate.reconnect_tokens[user] == 0) {
        return false;
    }
    if (returning != NULL && returning->reconnect_token != netstate.reconnect_tokens[user]) {
        return false;
    }
    if (netstate.users[user].progress != USER_UNUSED) {
        return is_waiting_on_user_packets(user);
    }
    return user_present(user) || (ustate->reconnect_player_id != PLAYER_NONE && seat_is_open(ustate->reconnect_player_id));
}

static NetUserId find_reconnecting_user(const struct NetUser *returning)
{
    for (NetUserId id = SERVER_ID + 1; id < (NetUserId)netstate.max_users; id++) {
        if (user_can_reconnect(id, returning)) {
            return id;
        }
    }
    return INVALID_USER_ID;
}

TbBool network_spectator_seat_open(const struct NetUser *returning)
{
    return find_reconnecting_user(returning) != INVALID_USER_ID;
}

void network_spectator_evict_stalled_user(const struct NetUser *returning)
{
    NetUserId user = find_reconnecting_user(returning);
    if (user == INVALID_USER_ID || netstate.users[user].progress == USER_UNUSED) {
        return;
    }
    NETLOG("User %d reconnected while stalled, dropping the stale connection", user);
    netstate.sp->drop_user(user, NetJoin_Accepted);
    netstate.users_timed_out[user] = true;
}

static void seat_spectator(NetUserId spectator_id, NetUserId player_id)
{
    PlayerNumber plyr_idx = get_user_state(player_id)->reconnect_player_id;
    NETLOG("Spectator %d takes over player %d as user %d", spectator_id, plyr_idx, player_id);
    netstate.users[spectator_id].spectator_icon = 0;
    send_spectator_notice(spectator_id, SpectatorNotice_BecamePlayer, ALL_NET_CONNECTIONS_MASK);
    struct NetUser *player = &netstate.users[player_id];
    *player = netstate.users[spectator_id];
    player->id = player_id;
    player->ack = -1;
    player->spectator_state = NetSpectator_Loading;
    player->seat_requested = false;
    netstate.users[spectator_id].spectator_state = NetSpectator_Loading;
    netstate.sp->reassign_user(spectator_id, player_id);
    char *write_pos = begin_net_message(NETMSG_SPECTATOR_SEAT);
    *write_pos++ = player_id;
    *write_pos++ = plyr_idx;
    *write_pos++ = game.input_lag_turns;
    send_message_buffer(player_id, write_pos);
    OnDroppedUser(spectator_id, NETDROP_MANUAL);
    SendNewUserUpdates(player_id);
    UpdateLocalPlayerInfo(player_id);
    seat_network_user(player_id, plyr_idx, player->seat_prefs);
    netstate.resync_pending = true;
}

void network_spectator_seat_users(void)
{
    if (!network_is_host()) {
        return;
    }
    for (NetUserId spectator_id = MAX_NET_USERS; spectator_id < MAX_NET_CONNECTIONS; spectator_id++) {
        struct NetUser *spectator = &netstate.users[spectator_id];
        if (!IsUserActive(spectator_id) || !spectator->seat_requested) {
            continue;
        }
        if (!user_can_reconnect(spectator->seat_user, spectator)) {
            spectator->seat_requested = false;
            enum NetJoinRejection reason = net_lobby_spectator_rejection(spectator_id);
            if (reason != NetJoin_Accepted) {
                netstate.sp->drop_user(spectator_id, reason);
            }
            continue;
        }
        if (!user_present(spectator->seat_user)) {
            spectator->seat_requested = false;
            seat_spectator(spectator_id, spectator->seat_user);
        }
    }
    net_lobby_refresh_rejoin_open();
}

static void join_seat(NetUserId player_id, PlayerNumber plyr_idx, uint8_t input_lag_turns)
{
    NETLOG("Joining the game as user %d, player %d", player_id, plyr_idx);
    NetUserId spectator_id = netstate.my_id;
    return_to_player_camera();
    netstate.users[player_id] = netstate.users[spectator_id];
    netstate.users[player_id].id = player_id;
    netstate.my_id = player_id;
    OnDroppedUser(spectator_id, NETDROP_MANUAL);
    UpdateLocalPlayerInfo(player_id);
    net_join_role = NetRole_Player;
    my_player_number = plyr_idx;
    seat_input_lag_turns = input_lag_turns;
    seat_camera_pending = true;
    turn_off_all_menus();
    local_state.show_gui = false;
    LbStopTextInput();
    network_spectator_reset();
    UserPreferences prefs;
    build_local_user_preferences(prefs);
    seat_network_user(player_id, plyr_idx, prefs);
    netstate.resync_pending = true;
}

TbError process_network_spectator_seat(NetUserId source, const char *buffer, size_t size)
{
    if (source != SERVER_ID || size != SPECTATOR_SEAT_REPLY_SIZE || !network_user_is_spectator(netstate.my_id)) {
        return Lb_OK;
    }
    NetUserId player_id = (uint8_t)buffer[0];
    PlayerNumber plyr_idx = (PlayerNumber)buffer[1];
    uint8_t input_lag_turns = (uint8_t)buffer[2];
    if (player_id <= SERVER_ID || player_id >= MAX_NET_USERS || plyr_idx < 0 || plyr_idx >= PLAYERS_COUNT || input_lag_turns > MAXIMUM_INPUT_LAG_TURNS) {
        return Lb_OK;
    }
    join_seat(player_id, plyr_idx, input_lag_turns);
    return Lb_OK;
}

void network_spectator_finish_seat(void)
{
    if (!seat_camera_pending) {
        return;
    }
    seat_camera_pending = false;
    game.input_lag_turns = seat_input_lag_turns;
    init_local_cameras(get_my_player());
    local_state.show_gui = true;
    local_state.show_panel = true;
    reinit_all_menus();
}

TbError process_network_spectator_ready(NetUserId source, const char *buffer, size_t size)
{
    if (netstate.my_id != SERVER_ID || !network_user_is_spectator(source) || !IsUserActive(source) || size != sizeof(UserPreferences)) {
        return Lb_OK;
    }
    struct NetUser *user = &netstate.users[source];
    if (user->spectator_state == NetSpectator_Streaming) {
        if (user->spectator_resync_requested_at != 0 && LbTimerClock() - user->spectator_resync_requested_at < RESYNC_COOLDOWN_MS) {
            NETLOG("Spectator %d desynced again within the resync cooldown, dropping", source);
            netstate.sp->drop_user(source, NetJoin_SpectatorDesynced);
            return Lb_OK;
        }
        NETLOG("Spectator %d requested a resync", source);
        user->spectator_resync_requested = true;
        user->spectator_resync_requested_at = LbTimerClock();
    } else if (user->spectator_state == NetSpectator_Loading) {
        enum NetJoinRejection reason = net_lobby_spectator_rejection(source);
        if (reason != NetJoin_Accepted) {
            netstate.sp->drop_user(source, reason);
            return Lb_OK;
        }
        user->spectator_state = NetSpectator_SnapshotPending;
        memcpy(user->seat_prefs, buffer, sizeof(user->seat_prefs));
        assign_spectator_icon(source);
        SendUserUpdate(source, source);
        user->seat_user = find_reconnecting_user(user);
        user->seat_requested = user->seat_user != INVALID_USER_ID;
    }
    return Lb_OK;
}

void network_spectator_request_resync(void)
{
    NETLOG("Spectator: requesting resync from host");
    UserPreferences prefs;
    build_local_user_preferences(prefs);
    char *write_pos = begin_net_message(NETMSG_SPECTATOR_READY);
    memcpy(write_pos, prefs, sizeof(prefs));
    write_pos += sizeof(prefs);
    send_message_buffer(SERVER_ID, write_pos);
    network_spectator_resync_requested = true;
}

static void spectator_mark_desynced(void)
{
    network_spectator_desynced = true;
    network_spectator_turn_count = 0;
    set_flag(local_system_flags, GSF_NetGameNoSync);
    clear_flag(local_system_flags, GSF_NetSeedNoSync);
}

void network_spectator_service(void)
{
    if (netstate.my_id != SERVER_ID) {
        return;
    }
    for (NetUserId id = 1; id < MAX_NET_CONNECTIONS; id++) {
        struct NetUser *user = &netstate.users[id];
        if (user->progress == USER_UNUSED || (user->progress == USER_LOGGEDIN && (id < MAX_NET_USERS || user->spectator_state == NetSpectator_Streaming))) {
            continue;
        }
        if (LbTimerClock() - user->connected_at >= PEER_TIMEOUT_MS) {
            netstate.sp->drop_user(id, NetJoin_Locked);
        }
    }
}

static void remove_spectator_turn(void)
{
    spectator_turn_index = (spectator_turn_index + 1) % SPECTATOR_TURN_BUFFER_SIZE;
    network_spectator_turn_count -= 1;
}

static void reset_local_spectator(void)
{
    my_player_number = PLAYER_NEUTRAL;
    memset(&local_observer_player, 0, sizeof(local_observer_player));
    memset(&local_observer_user_state, 0, sizeof(local_observer_user_state));
    init_local_player_state();
    local_observer_player.id_number = my_player_number;
    local_observer_player.allocflags = PlaF_Allocated;
    local_observer_user_state.teleport_destination = 19;
    local_observer_user_state.battleid = 1;
    memset(get_local_packet(), 0, sizeof(struct Packet));
    network_spectator_reset();
}

static void start_spectating(PlayerNumber camera_player_number)
{
    observer_init(camera_player_number);
    show_onscreen_msg(10 * turns_per_second, "%s", get_string(GUIStr_NetYouAreSpectating));
}

TbBool network_spectator_start(void)
{
    PlayerNumber camera_player_number = my_player_number;
    reset_local_spectator();
    network_spectator_request_resync();
    if (!network_spectator_wait(NETMSG_GAMEPLAY_UNSEQUENCED)) {
        return false;
    }
    if (network_user_is_spectator(netstate.my_id)) {
        start_spectating(camera_player_number);
    }
    return true;
}

static TbBool user_can_become_spectator(NetUserId user)
{
    return (!user_present(user) || (player_has_lost(get_net_user_player_number(user)) && network_human_contenders_remain()))
        && net_versions_match(&netstate.users[SERVER_ID].version, &net_current_version)
        && net_versions_match(&netstate.users[user].version, &net_current_version);
}

TbBool network_spectator_request_conversion(void)
{
    if (!network_is_active() || network_is_host() || !user_can_become_spectator(netstate.my_id)) {
        return false;
    }
    struct NetUser *user = &netstate.users[netstate.my_id];
    if (!user->spectator_conversion_requested) {
        NETLOG("Asking the host to spectate the rest of the game");
        send_message_buffer(SERVER_ID, begin_net_message(NETMSG_SPECTATOR_CONVERSION));
        user->spectator_conversion_requested = true;
    }
    return true;
}

void network_spectator_convert_requested_users(void)
{
    if (!network_is_host()) {
        return;
    }
    for (NetUserId player_id = SERVER_ID + 1; player_id < MAX_NET_USERS; player_id++) {
        if (!netstate.users[player_id].spectator_conversion_requested || !user_can_become_spectator(player_id)
         || (user_present(player_id) && !player_defeat_settled(get_net_user_player_number(player_id)))) {
            continue;
        }
        NetUserId spectator_id = find_unused_user_id(MAX_NET_USERS, MAX_NET_CONNECTIONS);
        if (spectator_id == INVALID_USER_ID) {
            return;
        }
        NETLOG("User %d is now spectator %d", player_id, spectator_id);
        struct NetUser *spectator = &netstate.users[spectator_id];
        *spectator = netstate.users[player_id];
        spectator->id = spectator_id;
        spectator->connected_at = LbTimerClock();
        spectator->spectator_state = NetSpectator_SnapshotPending;
        assign_spectator_icon(spectator_id);
        netstate.sp->reassign_user(player_id, spectator_id);
        char *write_pos = begin_net_message(NETMSG_SPECTATOR_CONVERSION);
        *write_pos++ = spectator_id;
        *write_pos++ = net_config_info.spectator_chat;
        send_message_buffer(spectator_id, write_pos);
        OnDroppedUser(player_id, NETDROP_MANUAL);
        SendNewUserUpdates(spectator_id);
    }
}

TbError process_network_spectator_conversion(NetUserId source, const char *buffer, size_t size)
{
    if (network_is_host()) {
        if (size == 0) {
            netstate.users[source].spectator_conversion_requested = true;
        }
        return Lb_OK;
    }
    if (source != SERVER_ID || size != SPECTATOR_CONVERSION_REPLY_SIZE || network_user_is_spectator(netstate.my_id)
     || !netstate.users[netstate.my_id].spectator_conversion_requested || !network_user_is_spectator((uint8_t)buffer[0])) {
        return Lb_OK;
    }
    netstate.pending_spectator_id = (uint8_t)buffer[0];
    network_spectator_chat_visible = buffer[1] != 0;
    return Lb_OK;
}

static void adopt_pending_spectator_id(void)
{
    NetUserId spectator_id = netstate.pending_spectator_id;
    NetUserId player_id = netstate.my_id;
    NETLOG("Spectating the rest of the game as user %d", spectator_id);
    netstate.pending_spectator_id = INVALID_USER_ID;
    netstate.users[spectator_id] = netstate.users[player_id];
    netstate.users[spectator_id].id = spectator_id;
    netstate.my_id = spectator_id;
    OnDroppedUser(player_id, NETDROP_MANUAL);
    net_join_role = NetRole_Spectator;
    my_player_number = PLAYER_NEUTRAL;
    netstate.phase = NetPhase_InGame;
}

TbBool network_spectator_convert_seatless_users(void)
{
    if (network_is_host()) {
        network_spectator_convert_requested_users();
        for (NetUserId player_id = SERVER_ID + 1; player_id < MAX_NET_USERS; player_id++) {
            if (network_user_active(player_id) && !user_present(player_id)) {
                netstate.sp->drop_user(player_id, NetJoin_Full);
            }
        }
        return true;
    }
    if (user_present(netstate.my_id)) {
        return true;
    }
    if (!network_spectator_wait(NETMSG_SPECTATOR_CONVERSION)) {
        return false;
    }
    adopt_pending_spectator_id();
    return true;
}

void network_spectator_finish_conversion(void)
{
    if (netstate.pending_spectator_id == INVALID_USER_ID) {
        return;
    }
    PlayerNumber camera_player_number = my_player_number;
    adopt_pending_spectator_id();
    stop_replay_recording("spectating the rest of the game");
    turn_off_all_menus();
    LbStopTextInput();
    reset_dig_prediction();
    reset_local_hand();
    reset_local_spectator();
    start_spectating(camera_player_number);
}

TbBool network_spectator_wait(enum NetMessageType message_type)
{
    TbClockMSec timeout = PEER_TIMEOUT_MS;
    if (message_type == NETMSG_SPECTATOR_BOOTSTRAP) {
        netstate.phase = NetPhase_Unknown;
        timeout = TIMEOUT_JOIN_LOBBY;
    }
    TbClockMSec started = LbTimerClock();
    while (LbTimerClock() - started < timeout && net_join_rejection == NetJoin_Accepted) {
        netstate.sp->update(NULL);
        if (!poll_inputs()) {
            exit_keeper = 1;
            return false;
        }
        if (attempting_to_join_cancel_requested() || netstate.users[SERVER_ID].progress == USER_UNUSED) {
            return false;
        }
        if (netstate.sp->msgready(SERVER_ID, 0)) {
            if (process_network_message(SERVER_ID, NULL, 0, message_type, NULL) != Lb_OK) {
                return false;
            }
        } else {
            SDL_Delay(1);
        }
        if ((message_type == NETMSG_SPECTATOR_BOOTSTRAP && netstate.phase == NetPhase_InGame)
         || (message_type == NETMSG_SPECTATOR_CONVERSION && netstate.pending_spectator_id != INVALID_USER_ID)
         || (message_type == NETMSG_GAMEPLAY_UNSEQUENCED && (network_spectator_resync_pending || !network_user_is_spectator(netstate.my_id)))) {
            return true;
        }
    }
    return false;
}

TbBool network_spectator_is_catching_up(void)
{
    if (network_spectator_turn_count > 100) {
        spectator_catching_up = true;
    } else if (network_spectator_turn_count == 0 && !network_spectator_resync_pending && !netstate.sp->msgready(SERVER_ID, 0)) {
        spectator_catching_up = false;
    }
    return spectator_catching_up;
}

enum PacketExchangeResult network_spectator_load_turn(TbBigChecksum checksum)
{
    if (network_spectator_resync_pending) {
        network_spectator_resync_pending = false;
        spectator_catching_up = true;
        clear_packets();
        return PExR_Advance;
    }
    while (network_spectator_turn_count > 0 && (GameTurnDelta)(spectator_turns[spectator_turn_index].turn - get_gameturn()) < 0) {
        remove_spectator_turn();
    }
    if (network_spectator_desynced || network_spectator_turn_count == 0) {
        return PExR_Wait;
    }
    const struct SpectatorTurn *snapshot = &spectator_turns[spectator_turn_index];
    if (snapshot->turn != get_gameturn() || snapshot->checksum != checksum) {
        ERRORLOG("Spectator desync: host turn=%u checksum=%08x local turn=%u checksum=%08x", (uint32_t)snapshot->turn, (uint32_t)snapshot->checksum, (uint32_t)get_gameturn(), (uint32_t)checksum);
        spectator_mark_desynced();
        return PExR_Wait;
    }
    if ((game.operation_flags & GOF_Paused) != (snapshot->operation_flags & GOF_Paused)) {
        process_pause_packet(snapshot->operation_flags & GOF_Paused, snapshot->operation_flags & GOF_WorldInfluence);
    }
    game.input_lag_turns = snapshot->input_lag_turns;
    game.skip_initial_input_turns = snapshot->skip_initial_input_turns;
    clear_packets();
    memcpy(game.packets, snapshot->packets, sizeof(snapshot->packets));
    load_gameplay_chat_messages(snapshot->chat, snapshot->chat_count);
    remove_spectator_turn();
    return PExR_Advance;
}

static void send_spectator_turn(const struct SpectatorTurn *snapshot, uint64_t recipients)
{
    char *write_pos = begin_net_message(NETMSG_SPECTATOR_TURN);
    size_t snapshot_size = offsetof(struct SpectatorTurn, chat) + snapshot->chat_count * sizeof(snapshot->chat[0]);
    memcpy(write_pos, snapshot, snapshot_size);
    write_pos += snapshot_size;
    send_to_active_peers(1, NetSend_Reliable, netstate.msg_buffer, write_pos - netstate.msg_buffer, recipients);
}

void network_spectator_send_pending_turn(const struct QueuedGameplayChat *messages, int32_t count)
{
    if (netstate.my_id != SERVER_ID || spectator_send_turn_pending == 0) {
        return;
    }
    struct SpectatorTurn *snapshot = &spectator_send_turn;
    snapshot->chat_count = count;
    memcpy(snapshot->chat, messages, count * sizeof(messages[0]));
    send_spectator_turn(snapshot, network_spectators);
    if (spectator_resync_thread != NULL && spectator_resync_turn_count < SPECTATOR_TURN_BUFFER_SIZE) {
        spectator_resync_turns[spectator_resync_turn_count++] = *snapshot;
    }
    spectator_send_turn_pending = 0;
}

void network_spectator_prepare_turn(TbBigChecksum checksum)
{
    if (netstate.my_id != SERVER_ID || (network_spectators == 0 && spectator_resync_thread == NULL)) {
        return;
    }
    struct SpectatorTurn *snapshot = &spectator_send_turn;
    memset(snapshot, 0, sizeof(*snapshot));
    snapshot->turn = get_gameturn();
    snapshot->checksum = checksum;
    snapshot->input_lag_turns = game.input_lag_turns;
    snapshot->skip_initial_input_turns = game.skip_initial_input_turns;
    snapshot->operation_flags = game.operation_flags;
    memcpy(snapshot->packets, game.packets, sizeof(snapshot->packets));
    spectator_send_turn_pending = 1;
}

void network_spectator_send_snapshots(void)
{
    if (netstate.my_id != SERVER_ID || SDL_GetThreadState(spectator_resync_thread) == SDL_THREAD_ALIVE) {
        return;
    }
    uint64_t recipients = 0;
    for (NetUserId id = MAX_NET_USERS; id < MAX_NET_CONNECTIONS; id++) {
        if (IsUserActive(id) && !netstate.users[id].seat_requested && (netstate.users[id].spectator_state == NetSpectator_SnapshotPending || netstate.users[id].spectator_resync_requested)) {
            recipients |= UINT64_C(1) << id;
        }
    }
    if (spectator_resync_thread == NULL) {
        if (recipients != 0) {
            begin_spectator_resync();
        }
        return;
    }
    char *message = take_spectator_resync();
    if (message != NULL) {
        send_to_active_peers(1, NetSend_Reliable, message, spectator_resync_size, recipients);
        for (int32_t i = 0; i < spectator_resync_turn_count; i++) {
            send_spectator_turn(&spectator_resync_turns[i], recipients);
        }
        for (NetUserId id = MAX_NET_USERS; id < MAX_NET_CONNECTIONS; id++) {
            if (recipients & (UINT64_C(1) << id)) {
                netstate.users[id].spectator_resync_requested = false;
                if (netstate.users[id].spectator_state == NetSpectator_SnapshotPending) {
                    netstate.users[id].spectator_state = NetSpectator_Streaming;
                    network_spectator_notify(id, true);
                }
            }
        }
        network_spectator_update_roles();
    }
    KfxFree(message);
}

void network_spectator_receive_turns(void *server_buf, size_t frame_size)
{
    for (int32_t messages = 0; messages < 32; messages++) {
        const char *message_buffer;
        size_t message_size = netstate.sp->peekmsg(SERVER_ID, &message_buffer);
        if (message_size == 0) {
            break;
        }
        if (message_buffer[0] == NETMSG_SPECTATOR_TURN && network_spectator_turn_count >= SPECTATOR_TURN_BUFFER_SIZE) {
            break;
        }
        if (process_network_message(SERVER_ID, server_buf, frame_size, NETMSG_GAMEPLAY_UNSEQUENCED, NULL) != Lb_OK) {
            break;
        }
        if (network_spectator_resync_pending || !network_user_is_spectator(netstate.my_id)) {
            break;
        }
    }
}

TbError process_network_spectator_turn_message(NetUserId source, const char *buffer, size_t buffer_size)
{
    if (source != SERVER_ID || netstate.phase != NetPhase_InGame || buffer_size == 0 || buffer_size >= sizeof(netstate.msg_buffer) || network_spectator_desynced) {
        return Lb_OK;
    }
    size_t header_size = offsetof(struct SpectatorTurn, chat);
    struct SpectatorTurn snapshot = {0};
    if (buffer_size < header_size || buffer_size > sizeof(snapshot)) {
        return Lb_OK;
    }
    memcpy(&snapshot, buffer, buffer_size);
    size_t snapshot_size = header_size + snapshot.chat_count * sizeof(snapshot.chat[0]);
    if (snapshot.input_lag_turns > MAXIMUM_INPUT_LAG_TURNS || snapshot.chat_count > GAMEPLAY_CHAT_QUEUE_LEN || snapshot_size != buffer_size) {
        return Lb_OK;
    }
    for (int32_t i = 0; i < snapshot.chat_count; i += 1) {
        const struct QueuedGameplayChat *chat = &snapshot.chat[i];
        if (chat->user < 0 || chat->user >= MAX_NET_USERS || memchr(chat->message, '\0', sizeof(chat->message)) == NULL) {
            return Lb_OK;
        }
    }
    if (network_spectator_turn_count >= SPECTATOR_TURN_BUFFER_SIZE) {
        ERRORLOG("Spectator fell %d turns behind the host", network_spectator_turn_count);
        spectator_mark_desynced();
        return Lb_OK;
    }
    int32_t index = (spectator_turn_index + network_spectator_turn_count) % SPECTATOR_TURN_BUFFER_SIZE;
    spectator_turns[index] = snapshot;
    network_spectator_turn_count += 1;
    for (NetUserId user = 0; user < MAX_NET_USERS; user += 1) {
        store_packet_history(user, &snapshot.packets[user]);
    }
    return Lb_OK;
}

#ifdef __cplusplus
}
#endif
