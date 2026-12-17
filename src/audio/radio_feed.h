#pragma once

// The cart radio's brain, without any sound device: which song is on the
// air, which is loaded ahead, and the one worker thread that lists and
// indexes the music folder (game/radio_index.h) and reads songs so the frame
// never waits on the disk. The loader is injected (audio/radio_stream.h loads
// with SDL3_mixer) and given the bytes the worker read and hashed, so a
// song's hash is always that of what plays. The frame loop calls update()
// once a frame, which only picks up what the worker has finished and says
// what the track should do. Songs load ahead, so one follows another at
// once. A song the loader fails on is skipped.
//
// Listening along to a shared radio (game/radio_share.h), the feed follows a
// hash instead of its playlist: it finds the file with those bytes and loads
// it, checking the bytes again, or says there is none.

#include "game/radio_playlist.h"

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

// A loaded song, whatever the loader makes of it; null means it failed.
using radio_song = std::shared_ptr<void>;
// Runs on the worker thread with the song file's bytes.
using radio_loader = std::function<radio_song(const std::vector<std::uint8_t>& bytes, const std::filesystem::path& path)>;

// What the track should do now: play `start` (replacing whatever plays), or
// stop. Neither when nothing changes.
struct radio_step {
    radio_song start;
    bool stop = false;
};

// Following a shared radio's song: looking for it in the folder, not there
// (or its file no longer has those bytes), loading it, or loaded.
enum class radio_follow { none, finding, missing, loading, ready };

class radio_feed {
public:
    radio_feed(radio_loader loader, std::uint64_t seed);
    radio_feed(const radio_feed&) = delete;
    radio_feed& operator=(const radio_feed&) = delete;
    ~radio_feed();

    // Lists and indexes the folder on the worker, keeping hashes in
    // `hash_cache` (a file), and starts again with what is in it.
    void set_folder(const std::filesystem::path& folder, const std::filesystem::path& hash_cache);
    void play();
    void stop();
    void next();
    void back();
    void set_mix(bool mix);
    // The song on the air could not be played: skip it from now on.
    void on_air_failed();

    // Follows the song with this hash in place of the playlist, or (empty)
    // none; unfollow() returns to the playlist, stopped.
    void follow(const std::string& track);
    void unfollow();
    bool following() const { return following_.has_value(); }
    radio_follow follow_state() const;
    // The followed song once loaded.
    radio_song followed_song() const;
    std::string followed_name() const;

    // Once a frame; never blocks. `song_ended` is whether the song on the
    // track finished by itself since the last call. Following, it never
    // starts a song: the stream starts the followed one where the shared
    // timeline is.
    radio_step update(bool song_ended);

    bool playing() const { return playing_; }
    bool mix() const { return playlist_.mix(); }
    // The folder was listed and has nothing playable in it.
    bool no_songs() const { return listed_ && !playlist_.available(); }
    // The current song's name, empty when there is none.
    std::string song_name() const;
    // The hash of the playlist's song on the air, empty with none.
    const std::string& on_air_track() const { return on_air_track_; }

private:
    struct load_job {
        std::uint64_t ticket = 0;
        std::filesystem::path path;
        std::string expect;  // the hash the bytes must have, empty for any
    };
    struct list_job {
        std::uint64_t generation = 0;
        std::filesystem::path folder;
        std::filesystem::path hash_cache;
        bool refresh = false;  // only the index: the playlist keeps going
    };
    struct listing {
        std::uint64_t generation = 0;
        bool refresh = false;
        std::vector<std::filesystem::path> songs;
        std::map<std::string, std::filesystem::path> by_hash;
    };
    struct load_result {
        std::uint64_t ticket = 0;
        radio_song song;
        std::string hash;
    };
    struct ready_song {
        std::size_t index = 0;
        radio_song song;
        std::string hash;
    };
    struct followed {
        std::string track;
        std::filesystem::path path;
        std::uint64_t ticket = 0;
        radio_song song;
        bool failed = false;
    };

    void work();
    void collect();
    void request(std::size_t index);
    void list(bool refresh);
    void find_followed();

    radio_loader loader_;
    radio_playlist playlist_;
    bool playing_ = false;
    bool listed_ = false;
    bool dismissed_ = false;  // the song on the air is no longer the wanted one (next, back)
    std::optional<std::size_t> on_air_;
    radio_song on_air_song_;  // kept alive while it plays
    std::string on_air_track_;
    std::optional<ready_song> ready_;
    std::optional<std::size_t> requested_;  // index the worker has been asked for
    std::uint64_t listing_generation_ = 0;
    std::uint64_t next_ticket_ = 0;
    std::uint64_t requested_ticket_ = 0;
    std::filesystem::path folder_;
    std::filesystem::path hash_cache_;
    std::map<std::string, std::filesystem::path> by_hash_;
    bool indexing_ = false;
    std::optional<followed> following_;
    std::string refreshed_for_;  // the followed track a missing song last re-indexed the folder for

    std::mutex mutex_;
    std::condition_variable wake_;
    bool quit_ = false;
    std::optional<list_job> list_job_;
    std::optional<load_job> load_job_;
    std::optional<listing> listed_result_;
    std::optional<load_result> loaded_result_;
    std::thread worker_;
};
