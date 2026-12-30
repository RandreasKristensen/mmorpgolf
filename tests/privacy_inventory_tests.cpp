#include "doctest.h"

#include "game/content_files.h"
#include "game/json_util.h"

#include <filesystem>
#include <map>
#include <regex>
#include <set>
#include <string>

namespace {
const std::filesystem::path repository = std::filesystem::path(MMORPGOLF_SOURCE_DIR).parent_path();

std::string module_source() {
    std::string source;
    for (const auto& file : std::filesystem::directory_iterator(repository / "server/mmorpgolf_module/src")) {
        const std::string extension = file.path().extension().string();
        if (extension == ".h" || extension == ".cpp") {
            source += read_text_file(file.path()).value_or("") + "\n";
        }
    }
    return source;
}

nlohmann::json listed_tables() {
    const std::string text = read_text_file(repository / "tooling/privacy/tables.json").value_or("");
    return nlohmann::json::parse(text).at("tables");
}
}

// Exports and deletions follow tooling/privacy/tables.json, so a table missing
// there would be left out of both.
TEST_CASE("the privacy inventory lists every server table as the module declares it") {
    const std::string source = module_source();
    const nlohmann::json tables = listed_tables();
    const std::regex table(R"(SPACETIMEDB_TABLE\((\w+), (\w+), (Public|Private)(, true)?\))");
    std::set<std::string> declared;
    for (std::sregex_iterator each(source.begin(), source.end(), table), end; each != end; ++each) {
        const std::string row = (*each)[1];
        const std::string name = (*each)[2];
        declared.insert(name);
        CHECK((tables.contains(name) ? "" : name) == "");
        if (!tables.contains(name)) {
            continue;
        }
        const nlohmann::json& entry = tables.at(name);
        const std::string seen_by = entry.at("seen_by");
        CHECK(entry.value("event", false) == (*each)[4].matched);
        if ((*each)[3] == "Public") {
            CHECK(seen_by == "everyone");
        } else if (seen_by == "operator") {
            CHECK(!entry.contains("view"));
        } else {
            CHECK(source.find(", " + entry.at("view").get<std::string>() + ", Public, ") != std::string::npos);
        }

        std::smatch columns;
        REQUIRE(std::regex_search(source, columns, std::regex("SPACETIMEDB_STRUCT\\(" + row + ",([^)]*)\\)")));
        const std::string all = columns[1];
        const auto has_column = [&](const std::string& column) {
            return std::regex_search(all, std::regex("\\b" + column + "\\b"));
        };
        int owners = 0;
        for (const char* key : {"account", "golfer", "identity"}) {
            if (entry.contains(key)) {
                ++owners;
                CHECK(has_column(entry.at(key)));
            }
        }
        for (const char* list : {"others", "hide"}) {
            for (const std::string column : entry.value(list, nlohmann::json::array())) {
                CHECK(has_column(column));
            }
        }
        // A row is somebody's, or the entry says why it is nobody's.
        const bool nobody = entry.value("impersonal", false) || entry.value("unread", false) || entry.value("event", false);
        CHECK(owners == (nobody ? 0 : 1));
        if (entry.value("impersonal", false)) {
            CHECK(!has_column("account_id"));
            CHECK(!has_column("golfer_id"));
            CHECK(!has_column("identity"));
        }
    }
    CHECK(declared.size() > 50);
    CHECK(declared.size() == tables.size());
}