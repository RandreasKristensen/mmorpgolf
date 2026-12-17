#include "audio/radio_stream.h"

#include "game/radio_share.h"

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <algorithm>
#include <cstdint>
#include <random>
#include <utility>

namespace {
// On the mixing thread: no SDL3_mixer calls, only the flag.
void SDLCALL song_stopped(void* const ended, MIX_Track*) {
    static_cast<std::atomic<bool>*>(ended)->store(true);
}

// On the feed's worker thread, from the bytes it read and hashed. SDL3_mixer
// documents loading as thread safe; unlike predecoding, this keeps its own
// copy of the file's bytes and decodes while playing.
radio_song load_song(MIX_Mixer* const mixer, const std::vector<std::uint8_t>& bytes, const std::filesystem::path& path) {
    const std::string name = path.u8string();
    SDL_IOStream* const io = SDL_IOFromConstMem(bytes.data(), bytes.size());
    if (io == nullptr) {
        SDL_Log("radio song could not be opened: %s - %s", name.c_str(), SDL_GetError());
        return nullptr;
    }
    MIX_Audio* const audio = MIX_LoadAudio_IO(mixer, io, false, true);
    if (audio == nullptr) {
        SDL_Log("radio song could not be loaded: %s - %s", name.c_str(), SDL_GetError());
        return nullptr;
    }
    return radio_song(audio, [](MIX_Audio* const loaded) { MIX_DestroyAudio(loaded); });
}

std::uint64_t random_seed() {
    std::random_device device;
    return (static_cast<std::uint64_t>(device()) << 32) | device();
}
}

void radio_stream::track_deleter::operator()(MIX_Track* const track) const {
    MIX_DestroyTrack(track);
}

radio_stream::radio_stream() = default;

radio_stream::~radio_stream() {
    shutdown();
}

bool radio_stream::init(MIX_Mixer* const mixer, MIX_Group* const group, warn_function warn) {
    shutdown();
    warn_ = std::move(warn);
    track_.reset(MIX_CreateTrack(mixer));
    if (!track_) {
        warn_("radio_track", std::string("SDL3_mixer radio track failed: ") + SDL_GetError());
        return false;
    }
    if (group != nullptr) {
        MIX_SetTrackGroup(track_.get(), group);
    }
    feed_ = std::make_unique<radio_feed>(
        [mixer](const std::vector<std::uint8_t>& bytes, const std::filesystem::path& path) { return load_song(mixer, bytes, path); },
        random_seed());
    return true;
}

// The worker may be loading: it joins first, then the track and the songs go.
void radio_stream::shutdown() {
    if (track_) {
        MIX_SetTrackStoppedCallback(track_.get(), nullptr, nullptr);
        MIX_StopTrack(track_.get(), 0);
    }
    feed_.reset();
    track_.reset();
}

void radio_stream::configure(const sound_spread& spread, const radio_search& search) {
    spread_ = spread;
    search_ = search;
}

void radio_stream::set_listener(const sound_listener& listener, const float meters_per_world_unit) {
    listener_ = listener;
    meters_per_world_unit_ = meters_per_world_unit;
}

void radio_stream::set_level(const float level) {
    level_ = level;
}

void radio_stream::set_position(const std::optional<glm::vec3>& position) {
    position_ = position;
}

void radio_stream::set_folder(const std::filesystem::path& folder, const std::filesystem::path& hash_cache) {
    if (feed_) {
        feed_->set_folder(folder, hash_cache);
    }
}

void radio_stream::play() {
    if (feed_) {
        feed_->play();
    }
}

void radio_stream::stop() {
    if (feed_) {
        feed_->stop();
    }
}

void radio_stream::next() {
    if (feed_) {
        feed_->next();
    }
}

void radio_stream::back() {
    if (feed_) {
        feed_->back();
    }
}

void radio_stream::set_mix(const bool mix) {
    if (feed_) {
        feed_->set_mix(mix);
    }
}

// Stopping with the stopped callback still set ends the song as if it ran out.
void radio_stream::seek_by(const float seconds) {
    if (!feed_ || !track_ || !MIX_TrackPlaying(track_.get())) {
        return;
    }
    MIX_Track* const track = track_.get();
    const Sint64 target = std::max<Sint64>(
        0, MIX_GetTrackPlaybackPosition(track) + MIX_TrackMSToFrames(track, static_cast<Sint64>(seconds * 1000.0f)));
    MIX_Audio* const audio = MIX_GetTrackAudio(track);
    const Sint64 length = audio != nullptr ? MIX_GetAudioDuration(audio) : MIX_DURATION_UNKNOWN;
    if (length >= 0 && target >= length) {
        MIX_StopTrack(track, 0);
    } else if (!MIX_SetTrackPlaybackPosition(track, target)) {
        warn_("radio_seek", std::string("radio song could not be searched: ") + SDL_GetError());
    }
}

radio_state radio_stream::state() const {
    radio_state state;
    if (feed_ && feed_->following()) {
        state.following = true;
        state.playing = follow_wanted_.has_value();
        state.mix = feed_->mix();
        state.song_name = feed_->followed_name();
    } else if (feed_) {
        state.playing = feed_->playing();
        state.mix = feed_->mix();
        state.no_songs = feed_->no_songs();
        state.song_name = feed_->song_name();
    }
    if (track_ && MIX_TrackPlaying(track_.get())) {
        state.position_seconds =
            static_cast<float>(MIX_TrackFramesToMS(track_.get(), MIX_GetTrackPlaybackPosition(track_.get()))) / 1000.0f;
    }
    return state;
}

// The old song's callback is removed before it stops, so only the song's own
// end raises the flag.
void radio_stream::halt() {
    MIX_SetTrackStoppedCallback(track_.get(), nullptr, nullptr);
    MIX_StopTrack(track_.get(), 0);
    ended_.store(false);
    follow_on_track_ = nullptr;
}

radio_now radio_stream::now() const {
    radio_now now;
    if (!feed_ || feed_->following()) { return now; }
    now.track = feed_->on_air_track();
    now.on_air = !now.track.empty() && track_ && MIX_TrackPlaying(track_.get());
    if (now.on_air) {
        now.position_seconds =
            static_cast<float>(MIX_TrackFramesToMS(track_.get(), MIX_GetTrackPlaybackPosition(track_.get()))) / 1000.0f;
    }
    return now;
}

void radio_stream::follow(const std::optional<std::string>& track) {
    if (!feed_) { return; }
    if (!track) {
        if (feed_->following()) {
            feed_->unfollow();
            halt();
            follow_wanted_.reset();
        }
        return;
    }
    feed_->follow(*track);
}

void radio_stream::set_follow_position(const std::optional<float>& seconds, const float dt, const net_tuning& tuning) {
    follow_wanted_ = seconds;
    since_correction_ += dt;
    follow_tuning_ = tuning;
}

bool radio_stream::has_followed_track() const {
    if (!feed_) { return false; }
    const radio_follow state = feed_->follow_state();
    return state == radio_follow::loading || state == radio_follow::ready;
}

// Following: the followed song from where the shared timeline has it, searched
// back to it when it drifts too far, silent while paused or past its end.
void radio_stream::keep_with_timeline() {
    const radio_song song = feed_->followed_song();
    MIX_Track* const track = track_.get();
    if (follow_on_track_ != nullptr && follow_on_track_ == song.get() && !MIX_TrackPlaying(track)) {
        follow_ended_at_ = follow_wanted_;
        follow_on_track_ = nullptr;
    }
    if (follow_on_track_ != nullptr && follow_on_track_ != song.get()) { halt(); }
    if (!song || !follow_wanted_) {
        if (follow_on_track_ != nullptr) { halt(); }
        if (!song) { follow_ended_at_.reset(); }
        return;
    }
    auto* const audio = static_cast<MIX_Audio*>(song.get());
    const float wanted = *follow_wanted_;
    // Ended by itself: it starts again only when the timeline goes back into it.
    if (follow_ended_at_ && wanted >= *follow_ended_at_ - 1.0f) { return; }
    follow_ended_at_.reset();
    const Sint64 length = MIX_GetAudioDuration(audio);
    if (length >= 0 && wanted * 1000.0f >= static_cast<float>(MIX_AudioFramesToMS(audio, length))) {
        if (follow_on_track_ != nullptr) { halt(); }
        return;
    }
    if (follow_on_track_ == nullptr) {
        halt();
        apply_placement();
        const SDL_PropertiesID options = SDL_CreateProperties();
        SDL_SetNumberProperty(options, MIX_PROP_PLAY_START_MILLISECOND_NUMBER, static_cast<Sint64>(wanted * 1000.0f));
        const bool started = MIX_SetTrackAudio(track, audio) && MIX_SetTrackStoppedCallback(track, song_stopped, &ended_) &&
            MIX_PlayTrack(track, options);
        SDL_DestroyProperties(options);
        if (!started) {
            warn_("radio_follow", std::string("followed radio song could not be played: ") + SDL_GetError());
            feed_->on_air_failed();
            return;
        }
        follow_on_track_ = song.get();
        since_correction_ = 0.0f;
        return;
    }
    const float measured = static_cast<float>(MIX_TrackFramesToMS(track, MIX_GetTrackPlaybackPosition(track))) / 1000.0f;
    if (const std::optional<float> to = radio_correction(measured, wanted, since_correction_, follow_tuning_)) {
        if (!MIX_SetTrackPlaybackPosition(track, MIX_TrackMSToFrames(track, static_cast<Sint64>(*to * 1000.0f)))) {
            warn_("radio_seek", std::string("radio song could not be searched: ") + SDL_GetError());
        }
        since_correction_ = 0.0f;
    }
}

void radio_stream::start(const radio_song& song) {
    halt();
    apply_placement();
    if (!MIX_SetTrackAudio(track_.get(), static_cast<MIX_Audio*>(song.get())) ||
        !MIX_SetTrackStoppedCallback(track_.get(), song_stopped, &ended_) || !MIX_PlayTrack(track_.get(), 0)) {
        warn_("radio_start", std::string("radio song could not be played: ") + SDL_GetError());
        feed_->on_air_failed();
    }
}

// Heard from the radio's place by the listener's ears; silent with no radio in the world.
void radio_stream::apply_placement() {
    sound_mix mix;
    mix.gain = 0.0f;
    if (position_ && spread_) {
        mix = place_sound(*spread_, *position_, listener_, meters_per_world_unit_);
    }
    const stereo_gains sides = stereo_for(mix.pan);
    const MIX_StereoGains gains{sides.left, sides.right};
    MIX_SetTrackStereo(track_.get(), &gains);
    MIX_SetTrackGain(track_.get(), mix.gain * level_);
}

void radio_stream::update() {
    if (!feed_ || !track_) {
        return;
    }
    const radio_step step = feed_->update(ended_.exchange(false));
    if (step.stop) {
        halt();
    } else if (step.start) {
        start(step.start);
    }
    if (feed_->following()) { keep_with_timeline(); }
    apply_placement();
}
