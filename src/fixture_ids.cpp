#include "fixture_ids.h"
#include <set>

// Next id that is neither 0 nor in "used"; raises next past it
static uint16_t takeFreeId(std::set<uint16_t> &used, uint16_t &next) {
    for (int tries = 0; tries < 65536; tries++) {
        uint16_t id = next ? next : 1;
        next = id + 1;   // wraps to 0 after 65535 → starts at 1 again
        if (!used.count(id)) {
            used.insert(id);
            return id;
        }
    }
    return 0;   // unreachable: at most 512 lamps
}

static void raiseNext(const std::vector<FixtureKey> &list, uint16_t &next) {
    for (auto &k : list)
        if (k.id && k.id != 65535 && k.id >= next) next = k.id + 1;
    if (!next) next = 1;
}

void assignFixtureIds(std::vector<FixtureKey> &list, uint16_t &next) {
    std::set<uint16_t> used;
    for (auto &k : list)
        if (k.id && !used.insert(k.id).second) k.id = 0;   // duplicate: the first keeps it
    raiseNext(list, next);
    for (auto &k : list)
        if (!k.id) k.id = takeFreeId(used, next);
}

std::vector<int> matchFixtures(const std::vector<FixtureKey> &oldList, std::vector<FixtureKey> &newList,
                               uint16_t &next) {
    std::vector<int> match(newList.size(), -1);
    std::vector<bool> taken(oldList.size(), false);

    // 1. By id: each old lamp at most once; an unknown or repeated id counts as a new lamp
    for (size_t n = 0; n < newList.size(); n++) {
        if (!newList[n].id) continue;
        for (size_t o = 0; o < oldList.size(); o++) {
            if (oldList[o].id == newList[n].id && !taken[o]) {
                match[n] = o;
                taken[o] = true;
                break;
            }
        }
        if (match[n] < 0) newList[n].id = 0;
    }

    // 2. Entries without an id: by name, only if exactly one old lamp has it (still free)
    for (size_t n = 0; n < newList.size(); n++) {
        if (newList[n].id || match[n] >= 0) continue;
        int found = -1, count = 0;
        for (size_t o = 0; o < oldList.size(); o++) {
            if (oldList[o].name != newList[n].name) continue;
            count++;
            found = o;
        }
        if (count == 1 && !taken[found]) {
            match[n] = found;
            taken[found] = true;
            newList[n].id = oldList[found].id;
        }
    }

    // 3. New ids for the rest; old ids of deleted lamps are not handed out again
    std::set<uint16_t> used;
    for (auto &k : newList) if (k.id) used.insert(k.id);
    for (auto &k : oldList) if (k.id) used.insert(k.id);
    raiseNext(oldList, next);
    raiseNext(newList, next);
    for (auto &k : newList)
        if (!k.id) k.id = takeFreeId(used, next);
    return match;
}

HeadMatch matchHeadByName(const std::vector<FixtureKey> &fixtures, const std::string &name, uint16_t &id) {
    id = 0;
    int count = 0;
    uint16_t found = 0;
    for (auto &k : fixtures) {
        if (k.name != name) continue;
        count++;
        found = k.id;
    }
    if (count == 0) return HEAD_MISSING;
    if (count > 1) return HEAD_AMBIGUOUS;
    id = found;
    return HEAD_FOUND;
}
