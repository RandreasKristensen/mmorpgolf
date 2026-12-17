#include "audio/radio_feed.h"

#include "game/content_files.h"
#include "game/radio_index.h"

#include <utility>

radio_feed::radio_feed(radio_loader loader, const std::uint64_t seed)
    : loader_(std::move(loader)), playlist_(seed), worker_([this] { work(); }) {}

radio_feed::~radio_feed() {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        quit_ = true;
    }
    wake_.notify_all();
    worker_.join();
}

// One job at a time, listing before loading; a newer request replaces one
// the worker has not started.
void radio_feed::work() {
    std::unique_lock<std::mutex> lock(mutex_);
    while (true) {
        wake_.wait(lock, [this] { return quit_ || list_job_ || load_job_; });
        if (quit_) {
            return;
        }
        if (list_job_) {
            const list_job job = std::move(*list_job_);
            list_job_.reset();
            lock.unlock();
            listing found{job.generation, job.refresh, list_music_files(job.folder), {}};
            const std::optional<std::string> cached = read_text_file(job.hash_cache);
            const music_hash_cache index = index_music(job.folder, found.songs, read_music_hash_cache(cached.value_or("")));
            const std::string written = write_music_hash_cache(index);
            if (written != cached.value_or("")) { replace_text_file(job.hash_cache, written); }
            found.by_hash = songs_by_hash(job.folder, found.songs, index);
            lock.lock();
            listed_result_ = std::move(found);
        } else {
            const load_job job = std::move(*load_job_);
            load_job_.reset();
            lock.unlock();
            load_result result{job.ticket, nullptr, {}};
            if (const std::optional<read_song> read = read_music_file(job.path)) {
                result.hash = read->hash;
                if (job.expect.empty() || job.expect == read->hash) { result.song = loader_(read->bytes, job.path); }
            }
            lock.lock();
            loaded_result_ = std::move(result);
        }
    }
}

void radio_feed::list(const bool refresh) {
    indexing_ = true;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        list_job_ = list_job{++listing_generation_, folder_, hash_cache_, refresh};
        if (!refresh) {
            load_job_.reset();
            loaded_result_.reset();
        }
    }
    wake_.notify_all();
}

void radio_feed::set_folder(const std::filesystem::path& folder, const std::filesystem::path& hash_cache) {
    folder_ = folder;
    hash_cache_ = hash_cache;
    listed_ = false;
    playlist_.set_songs({});
    on_air_song_.reset();
    on_air_track_.clear();
    ready_.reset();
    requested_.reset();
    dismissed_ = true;
    if (following_) { following_ = followed{following_->track, {}, 0, nullptr, false}; }
    list(false);
}

void radio_feed::play() {
    playing_ = true;
}

void radio_feed::stop() {
    playing_ = false;
}

void radio_feed::next() {
    playlist_.next();
    dismissed_ = true;
}

void radio_feed::back() {
    playlist_.back();
    dismissed_ = true;
}

void radio_feed::set_mix(const bool mix) {
    playlist_.set_mix(mix);
}

void radio_feed::on_air_failed() {
    if (following_) {
        following_->failed = true;
        following_->song.reset();
        return;
    }
    if (on_air_) {
        playlist_.mark_failed(*on_air_);
        playlist_.next();
        on_air_.reset();
        on_air_song_.reset();
        on_air_track_.clear();
    }
}

void radio_feed::follow(const std::string& track) {
    if (following_ && following_->track == track) { return; }
    following_ = followed{track, {}, 0, nullptr, false};
    playing_ = false;
    find_followed();
}

void radio_feed::unfollow() {
    following_.reset();
    playing_ = false;
}

// Asks the worker for the followed song's file, read and checked against its hash.
void radio_feed::find_followed() {
    if (!following_ || following_->track.empty() || following_->ticket != 0 || following_->failed) { return; }
    const auto found = by_hash_.find(following_->track);
    if (found == by_hash_.end()) {
        // Perhaps added since the folder was indexed: look again, once a song.
        if (!indexing_ && listed_ && refreshed_for_ != following_->track) {
            refreshed_for_ = following_->track;
            list(true);
        }
        return;
    }
    following_->path = found->second;
    following_->ticket = ++next_ticket_;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        load_job_ = load_job{following_->ticket, found->second, following_->track};
    }
    wake_.notify_all();
}

radio_follow radio_feed::follow_state() const {
    if (!following_) { return radio_follow::none; }
    if (following_->track.empty() || following_->failed) { return radio_follow::missing; }
    if (following_->song) { return radio_follow::ready; }
    if (following_->ticket != 0) { return radio_follow::loading; }
    return indexing_ || !listed_ || refreshed_for_ != following_->track ? radio_follow::finding : radio_follow::missing;
}

radio_song radio_feed::followed_song() const {
    return following_ ? following_->song : nullptr;
}

std::string radio_feed::followed_name() const {
    return following_ && !following_->path.empty() ? song_display_name(following_->path) : std::string{};
}

std::string radio_feed::song_name() const {
    const std::optional<std::size_t> now = playlist_.current();
    return now ? song_display_name(playlist_.song(*now)) : std::string{};
}

void radio_feed::request(const std::size_t index) {
    if (requested_ == index) {
        return;
    }
    requested_ = index;
    requested_ticket_ = ++next_ticket_;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        load_job_ = load_job{requested_ticket_, playlist_.song(index), {}};
    }
    wake_.notify_all();
}

// Takes what the worker finished: the folder's songs and their hashes, or a
// loaded song (a failed one is skipped from now on).
void radio_feed::collect() {
    std::optional<listing> found;
    std::optional<load_result> loaded;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        found = std::move(listed_result_);
        listed_result_.reset();
        loaded = std::move(loaded_result_);
        loaded_result_.reset();
    }
    if (found && found->generation == listing_generation_) {
        indexing_ = false;
        by_hash_ = std::move(found->by_hash);
        if (!found->refresh) {
            playlist_.set_songs(std::move(found->songs));
            listed_ = true;
            dismissed_ = true;
        }
    }
    if (loaded && following_ && loaded->ticket == following_->ticket) {
        following_->song = loaded->song;
        following_->failed = !loaded->song;
    } else if (loaded && loaded->ticket == requested_ticket_ && requested_) {
        const std::size_t index = *requested_;
        requested_.reset();
        if (loaded->song) {
            ready_ = ready_song{index, std::move(loaded->song), std::move(loaded->hash)};
        } else {
            playlist_.mark_failed(index);
            if (playlist_.current() == index) {
                playlist_.next();
            }
        }
    }
}

radio_step radio_feed::update(const bool song_ended) {
    radio_step step;
    collect();
    if (following_) {
        find_followed();
        if (on_air_) {
            step.stop = true;
            on_air_.reset();
            on_air_song_.reset();
            on_air_track_.clear();
        }
        return step;
    }
    if (song_ended && on_air_) {
        on_air_.reset();
        on_air_song_.reset();
        on_air_track_.clear();
        playlist_.next();
    }

    const std::optional<std::size_t> now = playlist_.current();
    if (!playing_ || !playlist_.available() || !now) {
        if (on_air_) {
            step.stop = true;
            on_air_.reset();
            on_air_song_.reset();
            on_air_track_.clear();
        }
        return step;
    }

    const bool wanted_on_air = on_air_ == now && !dismissed_;
    if (!wanted_on_air) {
        if (ready_ && ready_->index == *now) {
            on_air_ = *now;
            on_air_song_ = ready_->song;
            on_air_track_ = ready_->hash;
            step.start = std::move(ready_->song);
            ready_.reset();
            dismissed_ = false;
        } else {
            if (on_air_) {
                step.stop = true;
                on_air_.reset();
                on_air_song_.reset();
                on_air_track_.clear();
            }
            request(*now);
            return step;
        }
    }

    // On the air: have the song after it loaded by the time this one ends.
    const std::optional<std::size_t> after = playlist_.upcoming();
    if (ready_ && ready_->index != after) {
        ready_.reset();
    }
    if (after && !ready_) {
        request(*after);
    }
    return step;
}
