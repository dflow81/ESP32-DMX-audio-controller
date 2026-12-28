// Host tests for the fixed lamp ids (no ESP32 needed):
//   g++ -std=c++17 -Wall -Iinclude tools/fixture_ids_test.cpp src/fixture_ids.cpp -o fixture_ids_test && ./fixture_ids_test
#include <stdio.h>
#include <set>
#include "fixture_ids.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static bool uniqueNonZero(const std::vector<FixtureKey> &l) {
    std::set<uint16_t> s;
    for (auto &k : l) { if (!k.id || !s.insert(k.id).second) return false; }
    return true;
}

static void old_config_without_ids_gets_ids_in_order() {
    std::vector<FixtureKey> l = {{0, "A"}, {0, "B"}, {0, "C"}};
    uint16_t next = 1;
    assignFixtureIds(l, next);
    CHECK(l[0].id == 1 && l[1].id == 2 && l[2].id == 3);
    CHECK(next == 4);
}

static void saved_ids_are_kept_and_next_is_raised() {
    std::vector<FixtureKey> l = {{7, "A"}, {3, "B"}};
    uint16_t next = 1;   // e.g. "fxNext" missing
    assignFixtureIds(l, next);
    CHECK(l[0].id == 7 && l[1].id == 3);
    CHECK(next == 8);
}

static void duplicate_or_missing_ids_get_new_ones() {
    std::vector<FixtureKey> l = {{5, "A"}, {5, "B"}, {0, "C"}};
    uint16_t next = 9;
    assignFixtureIds(l, next);
    CHECK(l[0].id == 5);
    CHECK(uniqueNonZero(l));
    CHECK(l[1].id >= 9 && l[2].id >= 9);
}

static void rename_keeps_settings_by_id() {
    std::vector<FixtureKey> old = {{1, "MH 1"}, {2, "MH 2"}};
    std::vector<FixtureKey> neu = {{1, "Spot links"}, {2, "MH 2"}};
    uint16_t next = 3;
    auto m = matchFixtures(old, neu, next);
    CHECK(m.size() == 2 && m[0] == 0 && m[1] == 1);
    CHECK(neu[0].id == 1 && neu[1].id == 2);
}

static void reorder_keeps_settings_by_id() {
    std::vector<FixtureKey> old = {{1, "X"}, {2, "X"}};          // duplicate names
    std::vector<FixtureKey> neu = {{2, "X"}, {1, "X"}};
    uint16_t next = 3;
    auto m = matchFixtures(old, neu, next);
    CHECK(m[0] == 1 && m[1] == 0);
}

static void new_lamp_gets_new_id_and_no_settings() {
    std::vector<FixtureKey> old = {{1, "MH 1"}};
    std::vector<FixtureKey> neu = {{1, "MH 1"}, {0, "MH 2"}};
    uint16_t next = 2;
    auto m = matchFixtures(old, neu, next);
    CHECK(m[0] == 0 && m[1] == -1);
    CHECK(neu[1].id == 2 && next == 3);
}

static void deleted_ids_are_not_reused() {
    std::vector<FixtureKey> old = {{1, "A"}, {2, "B"}};
    std::vector<FixtureKey> neu = {{1, "A"}, {0, "C"}};        // B deleted, C new
    uint16_t next = 3;
    matchFixtures(old, neu, next);
    CHECK(neu[1].id == 3);
}

static void page_without_ids_matches_unique_names() {
    std::vector<FixtureKey> old = {{1, "A"}, {2, "B"}};
    std::vector<FixtureKey> neu = {{0, "B"}, {0, "A"}};
    uint16_t next = 3;
    auto m = matchFixtures(old, neu, next);
    CHECK(m[0] == 1 && m[1] == 0);
    CHECK(neu[0].id == 2 && neu[1].id == 1);
}

static void page_without_ids_duplicate_names_are_ambiguous() {
    std::vector<FixtureKey> old = {{1, "MH"}, {2, "MH"}};
    std::vector<FixtureKey> neu = {{0, "MH"}, {0, "MH"}};
    uint16_t next = 3;
    auto m = matchFixtures(old, neu, next);
    CHECK(m[0] == -1 && m[1] == -1);   // not guessed
    CHECK(uniqueNonZero(neu));
    CHECK(neu[0].id >= 3 && neu[1].id >= 3);
}

static void name_fallback_does_not_steal_a_lamp_taken_by_id() {
    // "MH 1" renamed to "Spot" (id 1) and a new lamp called "MH 1" added
    std::vector<FixtureKey> old = {{1, "MH 1"}};
    std::vector<FixtureKey> neu = {{0, "MH 1"}, {1, "Spot"}};
    uint16_t next = 2;
    auto m = matchFixtures(old, neu, next);
    CHECK(m[1] == 0 && neu[1].id == 1);
    CHECK(m[0] == -1 && neu[0].id == 2);
}

static void unknown_or_repeated_id_from_page_is_a_new_lamp() {
    std::vector<FixtureKey> old = {{1, "A"}};
    std::vector<FixtureKey> neu = {{1, "A"}, {1, "A copy"}, {42, "Z"}};
    uint16_t next = 2;
    auto m = matchFixtures(old, neu, next);
    CHECK(m[0] == 0 && m[1] == -1 && m[2] == -1);
    CHECK(uniqueNonZero(neu));
    CHECK(neu[0].id == 1);
}

static void next_skips_ids_already_in_the_new_list() {
    std::vector<FixtureKey> old = {{1, "A"}};
    std::vector<FixtureKey> neu = {{0, "N"}, {1, "A"}};
    uint16_t next = 1;   // stale counter
    matchFixtures(old, neu, next);
    CHECK(uniqueNonZero(neu));
    CHECK(next > neu[0].id && next > neu[1].id);
}

static void head_by_unique_name_is_found() {
    std::vector<FixtureKey> fx = {{1, "MH 1"}, {2, "MH 2"}};
    uint16_t id = 0;
    CHECK(matchHeadByName(fx, "MH 2", id) == HEAD_FOUND && id == 2);
}

static void head_with_duplicate_name_is_ambiguous() {
    std::vector<FixtureKey> fx = {{1, "MH"}, {2, "MH"}, {3, "PAR"}};
    uint16_t id = 99;
    CHECK(matchHeadByName(fx, "MH", id) == HEAD_AMBIGUOUS && id == 0);
}

static void head_of_deleted_lamp_is_missing() {
    std::vector<FixtureKey> fx = {{1, "MH 1"}};
    uint16_t id = 99;
    CHECK(matchHeadByName(fx, "weg", id) == HEAD_MISSING && id == 0);
}

int main() {
    old_config_without_ids_gets_ids_in_order();
    saved_ids_are_kept_and_next_is_raised();
    duplicate_or_missing_ids_get_new_ones();
    rename_keeps_settings_by_id();
    reorder_keeps_settings_by_id();
    new_lamp_gets_new_id_and_no_settings();
    deleted_ids_are_not_reused();
    page_without_ids_matches_unique_names();
    page_without_ids_duplicate_names_are_ambiguous();
    name_fallback_does_not_steal_a_lamp_taken_by_id();
    unknown_or_repeated_id_from_page_is_a_new_lamp();
    next_skips_ids_already_in_the_new_list();
    head_by_unique_name_is_found();
    head_with_duplicate_name_is_ambiguous();
    head_of_deleted_lamp_is_missing();
    if (fails) { printf("%d Fehler\n", fails); return 1; }
    printf("alle ok\n");
    return 0;
}
