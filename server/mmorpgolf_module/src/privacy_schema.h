#pragma once
// The support code's tables; included in lib.cpp only.

// An account's one support code: what its player writes to support to prove
// the account is theirs (docs/privacy.md). Only its owner sees it
// (my_support_code); it does nothing in the game.
struct support_code_row {
    std::string code;
    std::uint64_t account_id;
    Timestamp expires_at;
};
SPACETIMEDB_STRUCT(support_code_row, code, account_id, expires_at)
SPACETIMEDB_TABLE(support_code_row, support_code, Private)
FIELD_PrimaryKey(support_code, code)
FIELD_Unique(support_code, account_id)

// Deletes a support code when it expires.
struct support_code_expiry_row {
    std::uint64_t scheduled_id;
    ScheduleAt scheduled_at;
    std::string code;
};
SPACETIMEDB_STRUCT(support_code_expiry_row, scheduled_id, scheduled_at, code)
SPACETIMEDB_TABLE(support_code_expiry_row, support_code_expiry, Private)
FIELD_PrimaryKeyAutoInc(support_code_expiry, scheduled_id)
FIELD_Index(support_code_expiry, code)
SPACETIMEDB_SCHEDULE(support_code_expiry, 1, expire_support_code)
