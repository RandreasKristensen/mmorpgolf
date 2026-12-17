#pragma once
// SDK schema for shared cart radios (game/radio_share.h); included in lib.cpp only.
// A session is keyed by its cart's owner; its listeners point at that cart.
struct cart_radio_row {
    std::uint64_t cart_owner;
    std::uint64_t room_id;
    std::uint64_t controller;
    std::string track;
    bool playing;
    std::int64_t position_ms;
    std::int64_t anchored_at_ms;
    std::uint64_t revision;
};
SPACETIMEDB_STRUCT(cart_radio_row, cart_owner, room_id, controller, track, playing, position_ms, anchored_at_ms, revision)
SPACETIMEDB_TABLE(cart_radio_row, cart_radio, Public)
FIELD_PrimaryKey(cart_radio, cart_owner)
FIELD_Index(cart_radio, room_id)
FIELD_Index(cart_radio, controller)
struct radio_listener_row {
    std::uint64_t account_id;
    std::uint64_t room_id;
    std::uint64_t cart_owner;
    bool has_track;
};
SPACETIMEDB_STRUCT(radio_listener_row, account_id, room_id, cart_owner, has_track)
SPACETIMEDB_TABLE(radio_listener_row, radio_listener, Public)
FIELD_PrimaryKey(radio_listener, account_id)
FIELD_Index(radio_listener, room_id)
FIELD_Index(radio_listener, cart_owner)
