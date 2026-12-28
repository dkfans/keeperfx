#include "pre_inc.h"
#include "VoiceMirror.h"
#include "bflib_basics.h"
#include "AudioLog.h"
#include "bflib_sndlib.h"
#include "game_legacy.h"
#include "game_merge.h"
#include "player_data.h"
#include <algorithm>
#include <cmath>
#include "post_inc.h"

namespace kfx::audio {

namespace {
// A candidate must be at least this much lower priority than the incoming sound to be stolen.
// Compared by subtraction on the incoming side so priorities near LONG_MAX can't overflow.
constexpr long VOICE_STEAL_PRIORITY_GAP = 2;
// Minimum ticks a voice must play before it can be stolen (~200ms), to prevent cascades.
constexpr uint32_t VOICE_STEAL_GRACE_TICKS = 4;

constexpr int VOICE_FLAG_BB_KING = 1;

// Ten copies sum to about +3 dB over one.
constexpr float kBudgetExponent = 0.35f;
// STACK=duck in a mod: equal loudness however many copies play.
constexpr float kEqualPowerExponent = 0.5f;

SoundVolume scaled_volume(const VoiceSlot & slot) {
    return static_cast<SoundVolume>(std::lround(float(slot.base_gain) * slot.duck_scale));
}
}

Command VoiceMirror::make_command(CommandType type, size_t slot_index) const {
    Command cmd{};
    cmd.type = type;
    cmd.slot = static_cast<uint32_t>(slot_index);
    cmd.generation = slots_[slot_index].generation;
    return cmd;
}

// Adopts the new generation only if the Start was queued.
bool VoiceMirror::push_start(size_t slot_index, Command start, CommandRing & commands) {
    start.generation = slots_[slot_index].generation + 1;
    if (!push_command(commands, start)) {
        return false;
    }
    auto & slot = slots_[slot_index];
    slot.generation = start.generation;
    slot.stop_requested = false; // a retried Stop would cut off the new sound
    slot.params_known = true;
    slot.last_volume = start.volume;
    slot.last_pan = start.pan;
    slot.last_pitch = start.pitch;
    return true;
}

// A Stop lost to a full ring is retried by process_events().
bool VoiceMirror::push_stop(size_t slot_index, CommandRing & commands) {
    const bool pushed = push_command(commands, make_command(CommandType::Stop, slot_index));
    slots_[slot_index].stop_requested = !pushed;
    return pushed;
}

// Skips values equal to the last queued; a dropped push isn't recorded, so it retries.
void VoiceMirror::push_volume(size_t slot_index, SoundVolume volume, CommandRing & commands) {
    auto & slot = slots_[slot_index];
    if (slot.params_known && slot.last_volume == volume) {
        return;
    }
    Command cmd = make_command(CommandType::UpdateVolume, slot_index);
    cmd.volume = volume;
    if (push_command(commands, cmd)) {
        slot.last_volume = volume;
    }
}

void VoiceMirror::push_pan(size_t slot_index, SoundPan pan, CommandRing & commands) {
    auto & slot = slots_[slot_index];
    if (slot.params_known && slot.last_pan == pan) {
        return;
    }
    Command cmd = make_command(CommandType::UpdatePan, slot_index);
    cmd.pan = pan;
    if (push_command(commands, cmd)) {
        slot.last_pan = pan;
    }
}

void VoiceMirror::push_pitch(size_t slot_index, SoundPitch pitch, CommandRing & commands) {
    auto & slot = slots_[slot_index];
    if (slot.params_known && slot.last_pitch == pitch) {
        return;
    }
    Command cmd = make_command(CommandType::UpdatePitch, slot_index);
    cmd.pitch = pitch;
    if (push_command(commands, cmd)) {
        slot.last_pitch = pitch;
    }
}

// Frees the slot without the Duck rebalance.
void VoiceMirror::release_slot(size_t slot_index) {
    auto & slot = slots_[slot_index];
    slot.emit_id = 0;
    slot.smptbl_id = 0;
    slot.priority = 0;
    slot.pending_free = false;
    slot.params_known = false;
}

void VoiceMirror::free_slot(size_t slot_index, CommandRing & commands) {
    const SoundSmplTblID finished_smptbl_id = slots_[slot_index].smptbl_id;
    release_slot(slot_index);
    lost_copies_.push_back(finished_smptbl_id); // the remaining copies get louder
}

void VoiceMirror::init(size_t voice_count) {
    slots_.assign(voice_count, VoiceSlot{});
    for (size_t i = 0; i < slots_.size(); ++i) {
        slots_[i].mss_id = static_cast<SoundMilesID>(i + 1);
    }
}

// A push that fails (ring full) is treated like the OpenAL call it replaces throwing.
bool VoiceMirror::push_command(CommandRing & commands, const Command & cmd) {
    if (commands.push(cmd)) {
        return true;
    }
    ++commands_dropped_;
    return false;
}

VoiceMirror::StackRule VoiceMirror::stack_rule(SoundSmplTblID smptbl_id) const {
    StackRule rule;
    StackPolicy policy{};
    if (stack_policy_lookup_ != nullptr && stack_policy_lookup_(smptbl_id, policy)
     && (!policy.stock || shared_budget_)) {
        rule.max_instances = policy.max_instances;
        rule.tick_gate = policy.stock; // a mod's STACK= replaces the gate, a stock cap adds to it
        if (policy.mode == SStack_Duck) {
            rule.duck_exponent = policy.stock ? kBudgetExponent : kEqualPowerExponent;
        }
    } else if (shared_budget_) {
        rule.duck_exponent = kBudgetExponent;
    }
    return rule;
}

// Recomputes the scaled gain of every active copy of a sample.
void VoiceMirror::apply_duck_gain(SoundSmplTblID smptbl_id, CommandRing & commands) {
    const float exponent = stack_rule(smptbl_id).duck_exponent;
    if (exponent <= 0.0f) {
        return;
    }
    // A stolen, fading voice isn't a real copy; touching its gain would undo the silencing.
    const auto is_copy = [smptbl_id](const VoiceSlot & slot) {
        return slot.emit_id != 0 && !slot.pending_free && slot.smptbl_id == smptbl_id;
    };
    const auto count = std::count_if(slots_.begin(), slots_.end(), is_copy);
    if (count == 0) {
        return;
    }
    const float scale = std::pow(float(count), -exponent);
    for (size_t i = 0; i < slots_.size(); ++i) {
        if (is_copy(slots_[i])) {
            slots_[i].duck_scale = scale;
            push_volume(i, scaled_volume(slots_[i]), commands);
        }
    }
}

SoundMilesID VoiceMirror::allocate(SoundEmitterID emit_id, uint32_t buffer_id, SoundSmplTblID smptbl_id,
        SoundVolume volume, SoundPan pan, SoundPitch pitch, char repeats, unsigned char ctype,
        long priority, bool is_positional, CommandRing & commands) {
    const StackRule rule = stack_rule(smptbl_id);

    // ctype 2/3: restart in place if this emitter already plays the sample.
    if (ctype == 2 || ctype == 3) {
        for (size_t i = 0; i < slots_.size(); ++i) {
            auto & slot = slots_[i];
            if (slot.emit_id == emit_id && slot.smptbl_id == smptbl_id) {
                if (!push_command(commands, make_command(CommandType::Stop, i))) {
                    return 0;
                }
                slot.base_gain = volume;
                Command start = make_command(CommandType::Start, i);
                start.buffer_id = buffer_id;
                start.volume = volume;
                start.pan = pan;
                start.pitch = pitch;
                start.repeat = (repeats == -1);
                start.spatialize = is_positional;
                if (!push_start(i, start, commands)) {
                    return 0;
                }
                slot.priority = priority;
                slot.tick_started = tick_counter_;
                slot.pending_free = false; // restarted; the steal-fade is moot
                apply_duck_gain(smptbl_id, commands); // the restart went out at full volume
                return slot.mss_id;
            }
        }
    }
    // Cross-emitter stacking rules; apply only to genuinely new voices.
    if (rule.tick_gate) {
        const auto tick_it = tick_samples_last_tick_.find(smptbl_id);
        if (tick_it != tick_samples_last_tick_.end() && tick_it->second == tick_counter_) {
            ++drops_tick_gate_;
            return 0; // dropped: already triggered this tick
        }
    }
    if (rule.max_instances > 0) {
        const auto copies = std::count_if(slots_.begin(), slots_.end(), [smptbl_id](const VoiceSlot & slot) {
            return slot.emit_id != 0 && slot.smptbl_id == smptbl_id;
        });
        if (copies >= rule.max_instances) {
            ++drops_stack_cap_;
            return 0; // dropped: at this sample's concurrency cap
        }
    }
    const size_t usable_slots = std::min(voice_limit_, slots_.size());
    for (int attempt = 0; attempt < 2; ++attempt) {
        for (size_t i = 0; i < usable_slots; ++i) {
            auto & slot = slots_[i];
            if (slot.emit_id == 0 && !slot.pending_free) {
                slot.base_gain = volume;
                slot.duck_scale = 1.0f;
                SoundPitch start_pitch = pitch;
                if (bb_king_mode_) {
                    // ben enjoyed dofi's stream so much I made random pitch an easter egg
                    if (SOUND_RANDOM(10000) <= 3) { // ~0.03% of the time
                        slot.flags |= VOICE_FLAG_BB_KING;
                        start_pitch = (NORMAL_PITCH / 2) + SOUND_RANDOM(NORMAL_PITCH);
                    } else {
                        slot.flags &= ~VOICE_FLAG_BB_KING;
                    }
                }
                Command start = make_command(CommandType::Start, i);
                start.buffer_id = buffer_id;
                start.volume = volume;
                start.pan = pan;
                start.pitch = start_pitch;
                start.repeat = (repeats == -1);
                start.spatialize = is_positional;
                if (!push_start(i, start, commands)) {
                    return 0;
                }
                slot.emit_id = emit_id;
                slot.smptbl_id = smptbl_id;
                slot.priority = priority;
                slot.tick_started = tick_counter_;
                if (rule.tick_gate) {
                    // Mark the tick only once a voice is secured, so a failed start doesn't block retries.
                    tick_samples_last_tick_[smptbl_id] = tick_counter_;
                }
                apply_duck_gain(smptbl_id, commands);
                return slot.mss_id;
            }
        }
        // Pool full: replace the lowest-priority voice (needs a priority gap and a grace period),
        // then start the new sound in its slot on the second pass.
        if (attempt == 1 || !stealing_) {
            break;
        }
        VoiceSlot * steal_candidate = nullptr;
        SoundVolume steal_candidate_gain = 0;
        for (auto & slot : slots_) {
            if (slot.emit_id == 0 || slot.pending_free) {
                continue; // already free, or already fading from an earlier steal
            }
            if (slot.priority > priority - VOICE_STEAL_PRIORITY_GAP) {
                continue; // not enough of a priority gap to steal
            }
            if (tick_counter_ - slot.tick_started < VOICE_STEAL_GRACE_TICKS) {
                continue; // too recently started/stolen; avoid cascading steals
            }
            if (steal_candidate == nullptr
             || slot.priority < steal_candidate->priority
             || (slot.priority == steal_candidate->priority && slot.base_gain < steal_candidate_gain)) {
                steal_candidate = &slot;
                steal_candidate_gain = slot.base_gain;
            }
        }
        if (steal_candidate == nullptr) {
            break;
        }
        const size_t victim = size_t(steal_candidate - slots_.data());
        if (!push_command(commands, make_command(CommandType::Stop, victim))) {
            break;
        }
        free_slot(victim, commands);
        ++voices_stolen_;
    }
    ++drops_no_voice_;
    if (local_state.fast_forward < 2) {
        AUDIOERR("Can't play sample %d, too many samples playing at once", smptbl_id);
    }
    return 0;
}

void VoiceMirror::set_volume(SoundEmitterID emit_id, SoundSmplTblID smptbl_id, SoundVolume volume,
        CommandRing & commands) {
    for (size_t i = 0; i < slots_.size(); ++i) {
        auto & slot = slots_[i];
        // Skip a stolen, fading voice; updating it would undo its silencing.
        if (slot.emit_id == emit_id && slot.smptbl_id == smptbl_id && !slot.pending_free) {
            slot.base_gain = volume;
            push_volume(i, scaled_volume(slot), commands);
        }
    }
}

void VoiceMirror::set_pan(SoundEmitterID emit_id, SoundSmplTblID smptbl_id, SoundPan pan,
        CommandRing & commands) {
    for (size_t i = 0; i < slots_.size(); ++i) {
        const auto & slot = slots_[i];
        if (slot.emit_id == emit_id && slot.smptbl_id == smptbl_id && !slot.pending_free) {
            push_pan(i, pan, commands);
        }
    }
}

void VoiceMirror::set_pitch(SoundEmitterID emit_id, SoundSmplTblID smptbl_id, SoundPitch pitch,
        CommandRing & commands) {
    for (size_t i = 0; i < slots_.size(); ++i) {
        const auto & slot = slots_[i];
        if (slot.emit_id == emit_id && slot.smptbl_id == smptbl_id && !slot.pending_free) {
            if (slot.flags & VOICE_FLAG_BB_KING) {
                continue; // ben enjoyed dofi's stream so much I made random pitch an easter egg
            }
            push_pitch(i, pitch, commands);
        }
    }
}

void VoiceMirror::stop(SoundEmitterID emit_id, SoundSmplTblID smptbl_id, CommandRing & commands) {
    for (size_t i = 0; i < slots_.size(); ++i) {
        auto & slot = slots_[i];
        if (emit_id == slot.emit_id && smptbl_id == slot.smptbl_id) {
            // If the Stop is dropped the slot stays assigned; the retry's finish event frees it.
            if (push_stop(i, commands)) {
                slot.emit_id = 0;
                slot.smptbl_id = 0;
                slot.pending_free = false; // explicitly stopped; not fading
            }
        }
    }
    lost_copies_.push_back(smptbl_id);
}

// emit_id stays set until the VoiceFinishedEvent arrives, like StopAllSamples; stolen voices are freed now
// (no finish event will follow), without the Duck rebalance so updates don't crowd out the Stops.
void VoiceMirror::stop_all(CommandRing & commands) {
    for (size_t i = 0; i < slots_.size(); ++i) {
        push_stop(i, commands);
        if (slots_[i].pending_free) {
            release_slot(i);
        }
    }
}

void VoiceMirror::stop_samples_from(SoundSmplTblID first_smptbl_id, CommandRing & commands) {
    for (size_t i = 0; i < slots_.size(); ++i) {
        auto & slot = slots_[i];
        if (slot.smptbl_id >= first_smptbl_id && push_stop(i, commands)) {
            slot.emit_id = 0;
            slot.smptbl_id = 0;
            slot.pending_free = false;
        }
    }
}

size_t VoiceMirror::active_count() const {
    size_t count = 0;
    for (const auto & slot : slots_) {
        if (slot.emit_id != 0) {
            ++count;
        }
    }
    return count;
}

void VoiceMirror::process_events(EventRing & events, CommandRing & commands) {
    for (size_t i = 0; i < slots_.size(); ++i) {
        auto & slot = slots_[i];
        if (slot.pending_free && tick_counter_ >= slot.steal_tick + 2) {
            // Held at gain 0 since the steal; stop now. If the Stop is dropped, retry next tick.
            if (!push_command(commands, make_command(CommandType::Stop, i))) {
                continue;
            }
            free_slot(i, commands);
        }
    }
    VoiceFinishedEvent event;
    while (events.pop(event)) {
        if (event.slot >= slots_.size()) {
            continue;
        }
        auto & slot = slots_[event.slot];
        if (event.generation != slot.generation) {
            continue; // stale: from a sound the slot has since been restarted/reallocated past
        }
        slot.stop_requested = false; // the sound has stopped; nothing left to retry
        // pending_free voices are left to the steal_tick gate above.
        if (!slot.pending_free && slot.emit_id > 0) {
            free_slot(event.slot, commands);
        }
    }
    for (size_t i = 0; i < slots_.size(); ++i) {
        if (slots_[i].stop_requested) {
            push_stop(i, commands);
        }
    }
    rebalance_stopped(commands); // last, so Stops are queued first
}

void VoiceMirror::rebalance_stopped(CommandRing & commands) {
    std::sort(lost_copies_.begin(), lost_copies_.end());
    const auto last = std::unique(lost_copies_.begin(), lost_copies_.end());
    for (auto it = lost_copies_.begin(); it != last; ++it) {
        apply_duck_gain(*it, commands);
    }
    lost_copies_.clear();
}

// The mirror can't query AL_SOURCE_STATE: a voice counts as playing until its
// VoiceFinishedEvent clears the slot, and not once it has been stolen (pending_free).
bool VoiceMirror::is_playing(SoundMilesID mss_id) const {
    if (mss_id < 1 || size_t(mss_id) > slots_.size()) {
        return false;
    }
    const auto & slot = slots_[size_t(mss_id) - 1];
    return slot.emit_id != 0 && !slot.pending_free;
}

uint32_t VoiceMirror::generation_of(SoundMilesID mss_id) const {
    if (mss_id < 1 || size_t(mss_id) > slots_.size()) {
        return 0;
    }
    return slots_[size_t(mss_id) - 1].generation;
}

} // namespace kfx::audio
