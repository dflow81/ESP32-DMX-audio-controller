#pragma once
// Fixed lamp ids: settings and positions belong to a lamp, not to its name.
// Pure logic without Arduino, so it can be tested on the PC (tools/fixture_ids_test.cpp).
#include <stdint.h>
#include <string>
#include <vector>

struct FixtureKey {
    uint16_t id;        // 0 = none yet
    std::string name;
};

// Loading: keeps valid, unique ids; lamps without an id or with a duplicate id get new
// ones. next = the next free id (never reused, also not after deleting); it is raised
// above every id in the list.
void assignFixtureIds(std::vector<FixtureKey> &list, uint16_t &next);

// Saving the lamp list from the page: for every new entry the index of the old lamp whose
// settings (moving head limits, auto movement, extra channels) it keeps, or -1.
//  - by id (each old lamp at most once),
//  - entries without an id (old pages, new lamps): by name, but only if exactly one old
//    lamp has that name and it was not taken yet – duplicate names are ambiguous.
// Entries without a match get a new id; newList ends up with unique ids.
std::vector<int> matchFixtures(const std::vector<FixtureKey> &oldList, std::vector<FixtureKey> &newList,
                               uint16_t &next);

// One-time migration of a saved position (heads by name) to ids.
enum HeadMatch { HEAD_FOUND, HEAD_MISSING, HEAD_AMBIGUOUS };
HeadMatch matchHeadByName(const std::vector<FixtureKey> &fixtures, const std::string &name, uint16_t &id);
